#include "PsolaShifter.h"
#include <cmath>
#include <algorithm>

namespace voc::dsp
{
namespace
{
    int64_t nextPow2 (int64_t v) { int64_t p = 1; while (p < v) p <<= 1; return p; }
    constexpr float kPi = 3.14159265358979f;
}

void PsolaShifter::prepare (double sampleRate, int latencySamples, float minHz)
{
    sr = sampleRate;
    latency = std::max (16, latencySamples);
    maxPeriod = (float) (sr / std::max (30.0f, minHz));
    defaultPeriod = (float) (sr * 0.005); // 200 Hz para trechos unvoiced

    // Historico suficiente para grains de ate 2 periodos maximos atras + lookahead.
    const auto size = nextPow2 ((int64_t) (maxPeriod * 6.0f) + latency + 1024);
    for (auto& ch : in)
        ch.assign ((size_t) size, 0.0f);
    lpRing.assign ((size_t) size, 0.0f);
    ringMask = size - 1;

    markLp1.setLowPass (sr, 900.0, 0.5412);
    markLp2.setLowPass (sr, 900.0, 1.3066);

    voicedStep = (float) (1.0 / (0.012 * sr));        // crossfade voiced/unvoiced ~12 ms
    ratioCoef  = (float) (1.0 - std::exp (-1.0 / (0.002 * sr))); // anti-zipper ~2 ms
    reset();
}

void PsolaShifter::reset()
{
    for (auto& ch : in) std::fill (ch.begin(), ch.end(), 0.0f);
    std::fill (lpRing.begin(), lpRing.end(), 0.0f);
    markLp1.reset(); markLp2.reset();
    t = -1;
    markHead = 0; markCount = 0; lastMarkPos = 0;
    for (auto& g : grains) g.active = false;
    nextSynth = 0.0;
    period = smoothedPeriod = defaultPeriod;
    voiced = false; voicedGain = 0.0f;
    ratio = targetRatio = 1.0f;
}

void PsolaShifter::setPeriod (float p, bool isVoiced) noexcept
{
    voiced = isVoiced;
    if (isVoiced && p > 2.0f)
        period = std::min (p, maxPeriod);
    else if (! isVoiced)
        period = defaultPeriod;
}

void PsolaShifter::detectMarks() noexcept
{
    const float T = smoothedPeriod;
    const int64_t searchRadius = std::max<int64_t> (1, (int64_t) (T * 0.25f));

    // Se ficou muito para tras (ex.: depois de reset/silencio), realinha.
    if (t - lastMarkPos > (int64_t) (maxPeriod * 3.0f))
        lastMarkPos = t - (int64_t) (maxPeriod * 2.0f);

    for (;;)
    {
        const int64_t predicted = lastMarkPos + (int64_t) std::lround (T);
        int64_t pos = predicted;

        if (voiced)
        {
            if (predicted + searchRadius > t) break; // falta lookahead
            float best = -1.0e9f;
            for (int64_t k = predicted - searchRadius; k <= predicted + searchRadius; ++k)
            {
                const float v = lpRing[(size_t) (k & ringMask)];
                if (v > best) { best = v; pos = k; }
            }
            // Nunca deixa duas marcas proximas demais
            pos = std::max (pos, lastMarkPos + (int64_t) (T * 0.5f));
        }
        else if (predicted > t)
        {
            break;
        }

        marks[markHead] = { pos, T };
        markHead = (markHead + 1) % kMaxMarks;
        markCount = std::min (markCount + 1, kMaxMarks);
        lastMarkPos = pos;
    }
}

const PsolaShifter::Mark* PsolaShifter::chooseMark (int64_t s) const noexcept
{
    // Marca mais proxima de s que ja possa ser lida (a <= s + latency).
    const Mark* best = nullptr;
    int64_t bestDist = INT64_MAX;
    for (int i = 0; i < markCount; ++i)
    {
        const auto& m = marks[(markHead - 1 - i + kMaxMarks) % kMaxMarks];
        if (m.pos > s + latency) continue;
        const int64_t d = std::llabs (m.pos - s);
        if (d < bestDist) { bestDist = d; best = &m; }
        if (m.pos < s - (int64_t) (maxPeriod * 2.0f)) break; // marcas ficam cada vez mais antigas
    }
    return best;
}

void PsolaShifter::spawnGrain (int64_t u) noexcept
{
    const auto s = (int64_t) std::llround (nextSynth);
    const Mark* m = chooseMark (s);
    float synthPeriod = smoothedPeriod / ratio;

    if (m != nullptr)
    {
        // O raio nao pode comecar no passado ja emitido nem ler alem do historico.
        float radius = std::min (m->period, (float) (s - u));
        radius = std::min (radius, (float) ((m->pos - (t - ringMask + 8))));
        radius = std::max (radius, 2.0f);

        for (auto& g : grains)
        {
            if (! g.active)
            {
                g = { m->pos, s, radius, 1.0f / radius, true };
                break;
            }
        }
        synthPeriod = m->period / ratio;
    }

    nextSynth += std::max (2.0f, synthPeriod);
}

void PsolaShifter::process (float* const* io, float* const* dryOut, int numChannels,
                            const float* mono, int numSamples) noexcept
{
    numChannels = std::min (numChannels, kMaxChannels);

    for (int i = 0; i < numSamples; ++i)
    {
        // 1) Escreve a entrada
        ++t;
        const auto w = (size_t) (t & ringMask);
        for (int ch = 0; ch < numChannels; ++ch)
            in[(size_t) ch][w] = io[ch][i];
        lpRing[w] = markLp2.process (markLp1.process (mono[i]));

        // 2) Parametros suavizados
        smoothedPeriod += (period - smoothedPeriod) * 0.01f;
        ratio += (targetRatio - ratio) * ratioCoef;
        voicedGain = voiced ? std::min (1.0f, voicedGain + voicedStep)
                            : std::max (0.0f, voicedGain - voicedStep);

        detectMarks();

        // 3) Tempo de saida (atrasado de 'latency')
        const int64_t u = t - latency;

        if (nextSynth < (double) (u - (int64_t) maxPeriod))
            nextSynth = (double) u; // recupera apos silencio/reset

        // Cria o proximo grain um periodo antes do seu centro (nextSynth avanca >= 2 por volta).
        while ((int64_t) std::llround (nextSynth) - (int64_t) smoothedPeriod <= u)
            spawnGrain (u);

        // 4) Overlap-add amostra a amostra
        float wet[kMaxChannels] {};
        for (auto& g : grains)
        {
            if (! g.active) continue;
            const float x = (float) (u - g.s);
            if (x >= g.radius) { g.active = false; continue; }
            if (x <= -g.radius) continue;
            const float win = 0.5f + 0.5f * std::cos (kPi * x * g.invRadius);
            const int64_t idx = g.a + (u - g.s);
            for (int ch = 0; ch < numChannels; ++ch)
                wet[ch] += readIn (ch, idx) * win;
        }

        const auto r = (size_t) (u & ringMask);
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float dry = u >= 0 ? in[(size_t) ch][r] : 0.0f;
            dryOut[ch][i] = dry;
            io[ch][i] = dry + (wet[ch] - dry) * voicedGain;
        }
    }
}
} // namespace voc::dsp
