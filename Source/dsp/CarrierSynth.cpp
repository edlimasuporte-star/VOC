#include "CarrierSynth.h"
#include <algorithm>
#include <cmath>

namespace voc::dsp
{
namespace
{
    constexpr float kTwoPi = 6.28318530718f;
    inline float midiToHz (float m) noexcept { return 440.0f * std::exp2 ((m - 69.0f) / 12.0f); }
    inline float wrap (float p) noexcept { return p - std::floor (p); }
}

float CarrierSynth::polyBlep (float t, float dt) noexcept
{
    if (t < dt)
    {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt)
    {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

float CarrierSynth::oscSample (Wave w, float p, float dt, float pw) noexcept
{
    switch (w)
    {
        case Wave::Saw:
        case Wave::Supersaw:
            return 2.0f * p - 1.0f - polyBlep (p, dt);

        case Wave::Square:
        {
            float v = p < 0.5f ? 1.0f : -1.0f;
            v += polyBlep (p, dt);
            v -= polyBlep (wrap (p + 0.5f), dt);
            return v;
        }
        case Wave::Pulse:
        {
            float v = p < pw ? 1.0f : -1.0f;
            v += polyBlep (p, dt);
            v -= polyBlep (wrap (p + 1.0f - pw), dt);
            return v - (2.0f * pw - 1.0f); // remove o DC
        }
        case Wave::Triangle:
            return 1.0f - 4.0f * std::abs (p - 0.5f);

        case Wave::Sine:
        default:
            return std::sin (kTwoPi * p);
    }
}

void CarrierSynth::prepare (double sampleRate) noexcept
{
    sr = sampleRate;
    reset();
}

void CarrierSynth::reset() noexcept
{
    for (auto& v : voices) v = {};
    lastMidi = 60.0f;
    ageCounter = 0;
    noiseLp = toneL = toneR = noiseEnv = 0.0f;
}

float CarrierSynth::nextNoise() noexcept
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return (float) (rng & 0xFFFFFF) / (float) 0x7FFFFF - 1.0f;
}

int CarrierSynth::activeVoices() const noexcept
{
    int c = 0;
    for (const auto& v : voices) c += v.active ? 1 : 0;
    return c;
}

void CarrierSynth::startVoice (Voice& v, const Note& n, bool glideFromLast) noexcept
{
    const bool wasActive = v.active;
    v.active = true;
    v.gate = true;
    v.key = n.key;
    v.targetMidi = n.midi;
    v.midi = glideFromLast ? lastMidi : n.midi;
    v.targetGain = n.gain;
    if (! wasActive)
    {
        v.gain = n.gain;
        v.env = 0.0f;
        // Fases aleatorias no unison (evita o "phasing" estatico entre vozes)
        for (int i = 0; i < kMaxUnison; ++i)
        {
            v.ph1[i] = i == 0 ? 0.0f : 0.5f + 0.5f * nextNoise();
            v.ph2[i] = 0.5f + 0.5f * nextNoise();
        }
        v.sub = 0.0f;
    }
    v.age = ++ageCounter;
    lastMidi = n.midi;
}

void CarrierSynth::setNotes (const Note* notes, int count, const Settings& s) noexcept
{
    count = std::min (count, kMaxVoices);
    bool matched[kMaxVoices] {};
    bool noteDone[kMaxVoices] {};
    bool anyGatedBefore = false;
    for (const auto& v : voices) anyGatedBefore |= v.active && v.gate;

    // 1) chaves que ja tocam: so atualizam alvo
    for (int i = 0; i < count; ++i)
        for (int k = 0; k < kMaxVoices; ++k)
        {
            auto& v = voices[(size_t) k];
            if (v.active && v.key == notes[i].key && ! matched[k])
            {
                v.targetMidi = notes[i].midi;
                v.targetGain = notes[i].gain;
                v.gate = true;
                matched[k] = noteDone[i] = true;
                break;
            }
        }

    // 2) chaves novas: voz livre, depois a mais silenciosa em release, depois a mais antiga
    for (int i = 0; i < count; ++i)
    {
        if (noteDone[i]) continue;
        int best = -1;
        for (int k = 0; k < kMaxVoices && best < 0; ++k)
            if (! voices[(size_t) k].active) best = k;
        if (best < 0)
        {
            float lowest = 1e9f;
            for (int k = 0; k < kMaxVoices; ++k)
                if (! matched[k] && ! voices[(size_t) k].gate && voices[(size_t) k].env < lowest)
                { lowest = voices[(size_t) k].env; best = k; }
        }
        if (best < 0)
        {
            int oldest = 1 << 30;
            for (int k = 0; k < kMaxVoices; ++k)
                if (! matched[k] && voices[(size_t) k].age < oldest)
                { oldest = voices[(size_t) k].age; best = k; }
        }
        if (best < 0) continue;

        const bool glide = s.portamentoMs > 0.0f && (! s.portaLegato || anyGatedBefore);
        startVoice (voices[(size_t) best], notes[i], glide);
        matched[best] = true;
    }

    // 3) vozes sem nota: release
    for (int k = 0; k < kMaxVoices; ++k)
        if (! matched[k]) voices[(size_t) k].gate = false;
}

void CarrierSynth::render (float* outL, float* outR, int n, const Settings& s) noexcept
{
    if (n <= 0) return;
    const float fs = (float) sr;
    const float chunkSec = (float) n / fs;
    const float attackC  = 1.0f - std::exp (-1.0f / (std::max (0.5f, s.attackMs) * 0.001f * fs));
    const float releaseC = 1.0f - std::exp (-1.0f / (std::max (1.0f, s.releaseMs) * 0.001f * fs));
    const float glideC   = s.portamentoMs <= 0.0f ? 1.0f : 1.0f - std::exp (-chunkSec * 3.0f / (s.portamentoMs * 0.001f)); // ~95% do caminho no tempo de portamento
    const float pw = std::clamp (s.pulseWidth, 0.05f, 0.95f);
    const float nyq = 0.45f * fs;

    auto unisonFor = [&] (Wave w) { return w == Wave::Supersaw ? kMaxUnison : std::clamp (s.unison, 1, kMaxUnison); };
    const int u1 = s.level1 > 0.0f ? unisonFor (s.wave1) : 0;
    const int u2 = s.level2 > 0.0f ? unisonFor (s.wave2) : 0;

    // Desafinacao / pan de cada voz do unison (iguais para todas as vozes do synth)
    float det1[kMaxUnison], det2[kMaxUnison], gl1[kMaxUnison], gr1[kMaxUnison], gl2[kMaxUnison], gr2[kMaxUnison];
    auto spreadTable = [&] (int u, Wave w, float* det, float* gl, float* gr)
    {
        const float detune = w == Wave::Supersaw ? std::max (s.unisonDetune, 15.0f) : s.unisonDetune;
        const float norm = 1.0f / std::sqrt ((float) std::max (1, u));
        for (int i = 0; i < u; ++i)
        {
            const float pos = u > 1 ? 2.0f * (float) i / (float) (u - 1) - 1.0f : 0.0f;
            det[i] = std::exp2 (detune * pos / 1200.0f);
            const float pan = std::clamp (s.unisonSpread * pos, -1.0f, 1.0f);
            gl[i] = norm * std::sqrt (0.5f * (1.0f - pan)) * 1.41421356f;
            gr[i] = norm * std::sqrt (0.5f * (1.0f + pan)) * 1.41421356f;
        }
    };
    spreadTable (u1, s.wave1, det1, gl1, gr1);
    spreadTable (u2, s.wave2, det2, gl2, gr2);

    const float oct1 = std::exp2 ((float) s.oct1);
    const float ratio2 = std::exp2 ((float) s.oct2 + ((float) s.semi2 + s.fine2 * 0.01f) / 12.0f);
    constexpr float kOut = 0.25f;

    float maxEnv = 0.0f;
    for (auto& v : voices)
    {
        if (! v.active) continue;

        const float m0 = v.midi;
        v.midi += (v.targetMidi - v.midi) * glideC;
        const float g0 = v.gain;
        v.gain += (v.targetGain - v.gain) * 0.3f;

        const float f0 = midiToHz (m0 + s.bendSemitones), f1 = midiToHz (v.midi + s.bendSemitones);
        const float inc0 = f0 / fs, inc1 = f1 / fs;
        const float incStep = (inc1 - inc0) / (float) n;
        const float gStep = (v.gain - g0) / (float) n;
        float inc = inc0, g = g0;

        for (int i = 0; i < n; ++i, inc += incStep, g += gStep)
        {
            v.env += ((v.gate ? 1.0f : 0.0f) - v.env) * (v.gate ? attackC : releaseC);
            float l = 0.0f, r = 0.0f;

            const float base1 = inc * oct1;
            for (int k = 0; k < u1; ++k)
            {
                const float dt = std::min (base1 * det1[k], nyq / fs);
                const float x = oscSample (s.wave1, v.ph1[k], dt, pw) * s.level1;
                l += x * gl1[k]; r += x * gr1[k];
                v.ph1[k] = wrap (v.ph1[k] + dt);
            }
            const float base2 = inc * ratio2;
            for (int k = 0; k < u2; ++k)
            {
                const float dt = std::min (base2 * det2[k], nyq / fs);
                const float x = oscSample (s.wave2, v.ph2[k], dt, pw) * s.level2;
                l += x * gl2[k]; r += x * gr2[k];
                v.ph2[k] = wrap (v.ph2[k] + dt);
            }
            if (s.subLevel > 0.0f)
            {
                const float dt = base1 * 0.5f;
                const float x = oscSample (Wave::Square, v.sub, dt, 0.5f) * s.subLevel;
                l += x; r += x;
                v.sub = wrap (v.sub + dt);
            }

            const float a = v.env * g * kOut;
            outL[i] += l * a;
            outR[i] += r * a;
        }

        maxEnv = std::max (maxEnv, v.env * v.gain);
        if (! v.gate && v.env < 1.0e-4f)
            v.active = false;
    }

    // Ruido com cor, seguindo o envelope das vozes
    if (s.noiseLevel > 0.0f || noiseEnv > 1.0e-5f)
    {
        const float lpC = 1.0f - std::exp (-kTwoPi * 2000.0f / fs);
        const float envStep = (maxEnv - noiseEnv) / (float) n;
        const float c = std::clamp (s.noiseColor, -1.0f, 1.0f);
        for (int i = 0; i < n; ++i)
        {
            noiseEnv += envStep;
            const float w = nextNoise();
            noiseLp += lpC * (w - noiseLp);
            const float colored = c < 0.0f ? w + (noiseLp * 1.8f - w) * (-c)
                                           : w + ((w - noiseLp) * 1.2f - w) * c;
            const float x = colored * s.noiseLevel * noiseEnv * kOut;
            outL[i] += x;
            outR[i] += x;
        }
    }

    // Tone: passa-baixa de 1 polo (aberto em 1.0)
    if (s.tone < 0.999f)
    {
        const float fc = 200.0f * std::pow (100.0f, std::clamp (s.tone, 0.0f, 1.0f));
        const float c = 1.0f - std::exp (-kTwoPi * std::min (fc, nyq) / fs);
        for (int i = 0; i < n; ++i)
        {
            toneL += c * (outL[i] - toneL); outL[i] = toneL;
            toneR += c * (outR[i] - toneR); outR[i] = toneR;
        }
    }
}
} // namespace voc::dsp
