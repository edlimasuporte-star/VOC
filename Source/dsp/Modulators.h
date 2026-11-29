#pragma once

#include <cmath>
#include <cstdint>
#include <algorithm>

namespace voc::dsp
{
/** Divisoes ritmicas (em tempos de seminima). Ordem = voc::divisionNames(). */
inline double divisionBeats (int index) noexcept
{
    static constexpr double beats[] { 16.0, 8.0, 4.0, 2.0, 1.0, 0.5, 0.25, 0.125,
                                      2.0 / 3.0, 1.0 / 3.0, 1.0 / 6.0, 1.5, 0.75, 0.375 };
    return beats[std::clamp (index, 0, (int) (sizeof (beats) / sizeof (beats[0])) - 1)];
}

/**
    LFO de controle (atualizado a cada sub-bloco). Livre em Hz ou sincronizado ao
    host: com o transporte tocando, a fase vem direto da posicao (ppq), entao o LFO
    fica travado no compasso; parado, avanca pelo BPM.
*/
class Lfo
{
public:
    enum class Shape { Sine = 0, Triangle, SawUp, SawDown, Square, Random };

    struct Settings
    {
        Shape  shape = Shape::Sine;
        bool   sync = false;
        float  rateHz = 1.0f;
        int    division = 4; // 1/4
    };

    void reset() noexcept { phase = 0.0; held = 0.0f; value = 0.0f; }

    /** Avanca `seconds` e devolve o valor (-1..1). */
    float advance (const Settings& s, double seconds, bool hostPlaying, double ppq, double bpm) noexcept
    {
        const double prev = phase;
        if (s.sync)
        {
            const double beats = divisionBeats (s.division);
            if (hostPlaying)
                phase = ppq / beats - std::floor (ppq / beats);
            else
                phase += seconds * (bpm / 60.0) / beats;
        }
        else
            phase += seconds * (double) std::max (0.0f, s.rateHz);

        phase -= std::floor (phase);
        const bool wrapped = phase < prev;
        const float p = (float) phase;

        switch (s.shape)
        {
            case Shape::Sine:     value = std::sin (6.28318530718f * p); break;
            case Shape::Triangle: value = 1.0f - 4.0f * std::abs (p - 0.5f); break;
            case Shape::SawUp:    value = 2.0f * p - 1.0f; break;
            case Shape::SawDown:  value = 1.0f - 2.0f * p; break;
            case Shape::Square:   value = p < 0.5f ? 1.0f : -1.0f; break;
            case Shape::Random:
            default:
                if (wrapped || ! seeded) { held = nextRandom(); seeded = true; }
                value = held;
                break;
        }
        return value;
    }

    float current() const noexcept { return value; }

private:
    float nextRandom() noexcept
    {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        return (float) (rng & 0xFFFFFF) / (float) 0x7FFFFF - 1.0f;
    }

    double phase = 0.0;
    float value = 0.0f, held = 0.0f;
    bool seeded = false;
    uint32_t rng = 0xA5A5A5u;
};

/** Seguidor de envelope da voz (0..1, escala de -60 a 0 dBFS). */
class EnvelopeFollower
{
public:
    void reset() noexcept { env = 0.0f; }

    float process (const float* x, int n, double sr, float attackMs, float releaseMs) noexcept
    {
        double sum = 0.0;
        for (int i = 0; i < n; ++i) sum += (double) x[i] * x[i];
        const float rms = (float) std::sqrt (sum / std::max (1, n));
        const float db = 20.0f * std::log10 (std::max (rms, 1.0e-6f));
        const float target = std::clamp ((db + 60.0f) / 60.0f, 0.0f, 1.0f);
        const float sec = (float) n / (float) sr;
        const float ms = target > env ? attackMs : releaseMs;
        env += (target - env) * (1.0f - std::exp (-sec / (std::max (0.5f, ms) * 0.001f)));
        return env;
    }

    float current() const noexcept { return env; }

private:
    float env = 0.0f;
};

/** Vibrato com atraso e entrada suave a partir do inicio de cada nota. */
class Vibrato
{
public:
    void reset() noexcept { phase = 0.0f; onsetSec = 0.0f; }
    void noteStart() noexcept { onsetSec = 0.0f; }

    /** Devolve o desvio em semitons. */
    float advance (double seconds, float rateHz, float depthCents, float delayMs, bool sounding) noexcept
    {
        phase += (float) seconds * rateHz;
        phase -= std::floor (phase);
        if (! sounding) { onsetSec = 0.0f; return 0.0f; }
        onsetSec += (float) seconds;
        const float fadeIn = std::clamp ((onsetSec - delayMs * 0.001f) / 0.15f, 0.0f, 1.0f);
        return std::sin (6.28318530718f * phase) * depthCents * 0.01f * fadeIn;
    }

private:
    float phase = 0.0f, onsetSec = 0.0f;
};
} // namespace voc::dsp
