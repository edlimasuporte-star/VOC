#include "PsolaVoice.h"
#include <cmath>
#include <algorithm>

namespace voc::dsp
{
namespace
{
    // Tabela de Hann (meia janela, 0..1) com interpolacao linear: evita cos() por amostra.
    struct HannTable
    {
        static constexpr int kSize = 1024;
        float v[kSize + 2];
        HannTable()
        {
            for (int i = 0; i <= kSize + 1; ++i)
                v[i] = 0.5f + 0.5f * std::cos (3.14159265358979f * (float) std::min (i, kSize) / (float) kSize);
        }
        inline float operator() (float absX01) const noexcept // |x| em 0..1
        {
            const float p = absX01 * (float) kSize;
            const int i = (int) p;
            return v[i] + (v[i + 1] - v[i]) * (p - (float) i);
        }
    };
    const HannTable hann;
}

void PsolaVoice::prepare (double sampleRate) noexcept
{
    sr = sampleRate;
    ratioCoef = (float) (1.0 - std::exp (-1.0 / (0.002 * sr)));  // ~2 ms
    gainCoef  = (float) (1.0 - std::exp (-1.0 / (0.010 * sr)));  // ~10 ms
    delayCoef = (float) (1.0 - std::exp (-1.0 / (0.080 * sr)));  // ~80 ms (sem "warble")
    reset();
}

void PsolaVoice::reset() noexcept
{
    for (auto& g : grains) g.active = false;
    needsResync = true;
    ratio = targetRatio; formant = targetFormant; delay = targetDelay;
    gainL = gainR = 0.0f;
}

bool PsolaVoice::isActive() const noexcept
{
    return targetGainL + targetGainR > 1.0e-5f || gainL + gainR > 1.0e-5f;
}

void PsolaVoice::spawn (const PsolaAnalyzer& an, int64_t u, float period) noexcept
{
    const auto s = (int64_t) std::llround (nextSynth);
    const auto sRead = s - (int64_t) delay;
    const auto* m = an.chooseMark (sRead, sRead + an.latency());
    float synthPeriod = period / ratio;

    if (m != nullptr)
    {
        // Raio na saida = raio de analise / formant (grain lido mais rapido = formantes acima).
        float radiusOut = m->period / formant;
        radiusOut = std::min (radiusOut, (float) (s - u));                         // nao comeca no passado
        radiusOut = std::min (radiusOut, (float) (m->pos - an.oldestReadable()) / formant);
        radiusOut = std::max (radiusOut, 2.0f);

        for (auto& g : grains)
            if (! g.active)
            {
                g = { (double) m->pos, s, radiusOut, 1.0f / radiusOut, formant, true };
                break;
            }
        // Espacamento de sintese pelo periodo atual do detector (mais novo que o da marca):
        // com a latencia do STUDIO ele ja descreve o trecho que esta saindo.
        synthPeriod = period / ratio;
    }

    nextSynth += std::max (2.0f, synthPeriod);
}

void PsolaVoice::render (const PsolaAnalyzer& an, float* outL, float* outR, int n,
                         bool stereoSource, bool applyGate) noexcept
{
    const int64_t t0 = an.chunkStart();
    const int latency = an.latency();

    if (! isActive())
    {
        needsResync = true;
        return;
    }

    if (needsResync)
    {
        for (auto& g : grains) g.active = false;
        nextSynth = (double) (t0 - latency);
        ratio = targetRatio; formant = targetFormant; delay = targetDelay;
        needsResync = false;
    }

    for (int i = 0; i < n; ++i)
    {
        const int64_t u = t0 + i - latency;
        const float period = an.periodAt (i);

        ratio   += (targetRatio - ratio) * ratioCoef;
        formant += (targetFormant - formant) * ratioCoef;
        delay   += (targetDelay - delay) * delayCoef;
        gainL   += (targetGainL - gainL) * gainCoef;
        gainR   += (targetGainR - gainR) * gainCoef;

        if (nextSynth < (double) (u - (int64_t) an.maxPeriod()))
            nextSynth = (double) u;

        while ((int64_t) std::llround (nextSynth) - (int64_t) period <= u)
            spawn (an, u, period);

        float l = 0.0f, r = 0.0f;
        for (auto& g : grains)
        {
            if (! g.active) continue;
            const float x = (float) (u - g.s);
            if (x >= g.radius) { g.active = false; continue; }
            if (x <= -g.radius) continue;
            // Grains mais curtos (formant acima) se sobrepoem menos: compensa o nivel
            const float w = hann (std::abs (x) * g.invRadius) * std::clamp (g.formant, 0.5f, 2.0f);
            const double idx = g.a + (double) x * g.formant;
            if (stereoSource)
            {
                l += an.readInterp (0, idx) * w;
                r += an.readInterp (1, idx) * w;
            }
            else
            {
                const float v = an.readInterp (-1, idx) * w;
                l += v; r += v;
            }
        }

        const float gate = applyGate ? an.voicedGainAt (i) : 1.0f;
        outL[i] += l * gainL * gate;
        outR[i] += r * gainR * gate;
    }
}
} // namespace voc::dsp
