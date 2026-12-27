#include "Eq.h"

#include <cmath>
#include <complex>

namespace voc::dsp
{
namespace
{
    constexpr double pi = juce::MathConstants<double>::pi;

    double clampFreq (double sr, double f) noexcept { return juce::jlimit (10.0, sr * 0.49, f); }

    EqSection normalised (double b0, double b1, double b2, double a0, double a1, double a2) noexcept
    {
        return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
    }

    /** 1ª ordem: G·(s + a)/(s + b), com s normalizado (ω = 1 na frequência), bilinear com pré-distorção. */
    EqSection firstOrder (double K, double G, double a, double b) noexcept
    {
        const double d = 1.0 + b * K;
        return { G * (1.0 + a * K) / d, G * (a * K - 1.0) / d, 0.0, (b * K - 1.0) / d, 0.0 };
    }

    EqSection firstOrderLowPass (double K) noexcept
    {
        return { K / (1.0 + K), K / (1.0 + K), 0.0, (K - 1.0) / (K + 1.0), 0.0 };
    }

    struct Rbj
    {
        double c, s, alpha;
        Rbj (double w, double q) noexcept : c (std::cos (w)), s (std::sin (w)), alpha (std::sin (w) / (2.0 * juce::jmax (0.01, q))) {}
    };

    EqSection peak (double w, double gainDb, double q) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const Rbj r (w, q);
        return normalised (1 + r.alpha * A, -2 * r.c, 1 - r.alpha * A, 1 + r.alpha / A, -2 * r.c, 1 - r.alpha / A);
    }

    EqSection shelf (double w, double gainDb, double q, bool high) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const Rbj r (w, q);
        const double c = r.c, k = 2.0 * std::sqrt (A) * r.alpha;
        if (high)
            return normalised (A * ((A + 1) + (A - 1) * c + k), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - k),
                               (A + 1) - (A - 1) * c + k, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - k);
        return normalised (A * ((A + 1) - (A - 1) * c + k), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - k),
                           (A + 1) + (A - 1) * c + k, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - k);
    }

    EqSection lowPass (double w, double q) noexcept
    {
        const Rbj r (w, q);
        return normalised ((1 - r.c) / 2, 1 - r.c, (1 - r.c) / 2, 1 + r.alpha, -2 * r.c, 1 - r.alpha);
    }

    EqSection highPass (double w, double q) noexcept
    {
        const Rbj r (w, q);
        return normalised ((1 + r.c) / 2, -(1 + r.c), (1 + r.c) / 2, 1 + r.alpha, -2 * r.c, 1 - r.alpha);
    }

    EqSection bandPass (double w, double q) noexcept
    {
        const Rbj r (w, q);
        return normalised (r.alpha, 0, -r.alpha, 1 + r.alpha, -2 * r.c, 1 - r.alpha);
    }

    EqSection notch (double w, double q) noexcept
    {
        const Rbj r (w, q);
        return normalised (1, -2 * r.c, 1, 1 + r.alpha, -2 * r.c, 1 - r.alpha);
    }

    float dbOf (double mag) noexcept { return (float) (20.0 * std::log10 (juce::jmax (1.0e-9, mag))); }
} // namespace

//==============================================================================
double EqSection::magnitude (double w) const noexcept
{
    const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
    return std::abs ((b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2));
}

double EqBandDesign::magnitude (double w) const noexcept
{
    double m = 1.0;
    for (int i = 0; i < count; ++i)
        m *= s[(size_t) i].magnitude (w);
    return m;
}

EqBandDesign EqBandDesign::make (int type, int slope, double sampleRate, double freq, double gainDb, double q) noexcept
{
    EqBandDesign d;
    const double w = 2.0 * pi * clampFreq (sampleRate, freq) / sampleRate;
    const double K = std::tan (w * 0.5);
    const int order = juce::jlimit (1, 16, eqSlopeDb[juce::jlimit (0, eqNumSlopes - 1, slope)] / 6);
    q = juce::jlimit (0.025, 40.0, q);
    auto add = [&d] (const EqSection& sec) { if (d.count < maxSections) d.s[(size_t) d.count++] = sec; };

    switch ((EqType) type)
    {
        case EqType::bell:
            add (peak (w, gainDb, q));
            break;

        case EqType::lowShelf:
        case EqType::highShelf:
        {
            const bool high = (EqType) type == EqType::highShelf;
            if (order == 1)
            {
                const double A = std::pow (10.0, gainDb / 20.0), r = std::sqrt (A);
                add (high ? firstOrder (K, A, 1.0 / r, r) : firstOrder (K, 1.0, r, 1.0 / r));
            }
            else
                add (shelf (w, gainDb, q * (0.7071 / 1.0), high));   // Q 1 (padrão) ≈ shelf sem ressonância
            break;
        }

        case EqType::lowCut:
        case EqType::highCut:
        {
            // Butterworth de ordem N: polo real (N ímpar) + pares com Q_k = 1 / (2 cos φ_k)
            const bool high = (EqType) type == EqType::highCut;   // high cut = passa-baixas
            if (order % 2 == 1)
                add (high ? firstOrderLowPass (K) : firstOrder (K, 1.0, 0.0, 1.0));
            const int pairs = order / 2;
            const double resonance = q / 1.0;   // Q 1 (padrão) = Butterworth puro
            for (int k = 1; k <= pairs; ++k)
            {
                const double phi = (2 * k - 1 + order % 2) * pi / (2.0 * order);
                double qk = 1.0 / (2.0 * std::cos (phi));
                if (k == pairs)
                    qk *= resonance;   // a seção mais aguda recebe a ressonância
                add (high ? lowPass (w, qk) : highPass (w, qk));
            }
            break;
        }

        case EqType::notch:
            add (notch (w, q));
            break;

        case EqType::bandPass:
            for (int i = 0; i < juce::jmax (1, order / 2); ++i)
                add (bandPass (w, q));
            break;

        case EqType::tiltShelf:
        {
            const double r = std::sqrt (std::pow (10.0, gainDb / 20.0));
            add (firstOrder (K, r, 1.0 / r, r));
            break;
        }
    }
    return d;
}

//==============================================================================
void EqAnalyzerTap::push (const float* L, const float* R, int n) noexcept
{
    auto w = write.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i, ++w)
        buffer[(size_t) (w & (size - 1))] = R != nullptr ? 0.5f * (L[i] + R[i]) : L[i];
    write.store (w, std::memory_order_release);
}

void EqAnalyzerTap::read (float* dest, int n) const noexcept
{
    n = juce::jmin (n, size);
    const auto end = write.load (std::memory_order_acquire);
    for (int i = 0; i < n; ++i)
        dest[i] = buffer[(size_t) ((end - (std::uint32_t) n + (std::uint32_t) i) & (size - 1))];
}

//==============================================================================
void EqFx::prepare (double sampleRate)
{
    sr = sampleRate;
    coef = (float) (1.0 - std::exp (-32.0 / (0.03 * sr)));   // ~30 ms, passo de 32 amostras
    fadeStep = (float) (1.0 / (0.01 * sr));
    envAttack = (float) (1.0 - std::exp (-1.0 / (0.005 * sr)));
    envRelease = (float) (1.0 - std::exp (-1.0 / (0.12 * sr)));
    reset();
}

void EqFx::reset() noexcept
{
    for (auto& b : bands)
        b = Band {};
    for (auto& d : dynGain)
        d.store (0.0f);
    outGain = -1.0f;   // primeiro bloco: pula direto para o alvo
}

void EqFx::processBand (Band& b, const EqBand& t, float* L, float* R, int n) noexcept
{
    const bool sameConfig = t.type == b.type && t.slope == b.slope && t.stereo == b.stereo;

    if (! b.active)
    {
        if (! t.on)
            return;
        // nasce já no alvo, em silêncio, e entra com fade
        b = Band {};
        b.active = true;
        b.type = t.type; b.slope = t.slope; b.stereo = t.stereo;
        b.freq = t.freq; b.gain = t.gainDb; b.q = t.q;
    }

    const float targetMix = (t.on && sameConfig) ? 1.0f : 0.0f;

    // suavização (freq e Q em escala log)
    if (sameConfig)
    {
        const float f0 = b.freq, g0 = b.gain, q0 = b.q;
        b.freq *= std::pow (juce::jmax (1.0f, t.freq) / juce::jmax (1.0f, b.freq), coef);
        b.gain += coef * (t.gainDb - b.gain);
        b.q *= std::pow (juce::jmax (0.01f, t.q) / juce::jmax (0.01f, b.q), coef);
        if (std::abs (b.freq / t.freq - 1.0f) < 1.0e-4f) b.freq = t.freq;
        if (std::abs (b.gain - t.gainDb) < 1.0e-4f) b.gain = t.gainDb;
        if (std::abs (b.q / t.q - 1.0f) < 1.0e-4f) b.q = t.q;
        b.dirty = b.dirty || f0 != b.freq || g0 != b.gain || q0 != b.q;
    }

    // dinâmico: ganho extra a partir do envelope do detector
    const bool dynamic = t.isDynamic() && sameConfig;
    float dynTarget = 0.0f;
    if (dynamic)
    {
        const float over = juce::Decibels::gainToDecibels (b.env, -120.0f) - t.dynThresholdDb;
        if (over > 0.0f)
            dynTarget = (t.dynRangeDb > 0.0f ? 1.0f : -1.0f) * juce::jmin (std::abs (t.dynRangeDb), over * 2.0f);
    }
    if (std::abs (dynTarget - b.dynDb) > 1.0e-3f || (dynTarget == 0.0f && b.dynDb != 0.0f))
    {
        b.dynDb = std::abs (dynTarget - b.dynDb) < 1.0e-3f ? dynTarget : b.dynDb + 0.5f * (dynTarget - b.dynDb);
        b.dirty = true;
    }

    if (b.dirty)
    {
        b.design = EqBandDesign::make (b.type, b.slope, sr, b.freq, b.gain + b.dynDb, b.q);
        const double w = 2.0 * pi * clampFreq (sr, b.freq) / sr;
        switch ((EqType) b.type)
        {
            case EqType::lowShelf:  b.detector = lowPass (w, 0.7071); break;
            case EqType::highShelf: b.detector = highPass (w, 0.7071); break;
            case EqType::tiltShelf: b.detector = {}; break;
            case EqType::bell:
            case EqType::lowCut:
            case EqType::highCut:
            case EqType::notch:
            case EqType::bandPass:
            default:                b.detector = bandPass (w, juce::jmax (0.3, (double) b.q)); break;
        }
        b.dirty = false;
    }

    auto run = [&b] (int ch, double x) noexcept
    {
        auto& st = b.st[(size_t) ch];
        for (int k = 0; k < b.design.count; ++k)
            x = st[(size_t) k].process (b.design.s[(size_t) k], x);
        return x;
    };

    const auto mode = (EqStereo) b.stereo;
    for (int i = 0; i < n; ++i)
    {
        if (b.mix < targetMix)      b.mix = juce::jmin (targetMix, b.mix + fadeStep);
        else if (b.mix > targetMix) b.mix = juce::jmax (targetMix, b.mix - fadeStep);
        const double mix = b.mix;
        const double l = L[i], r = R[i];
        double key = 0.0;

        switch (mode)
        {
            case EqStereo::stereo:
                L[i] = (float) (l + mix * (run (0, l) - l));
                R[i] = (float) (r + mix * (run (1, r) - r));
                key = 0.5 * (l + r);
                break;
            case EqStereo::mid:
            case EqStereo::side:
            {
                double m = 0.5 * (l + r), s = 0.5 * (l - r);
                double& x = mode == EqStereo::mid ? m : s;
                key = x;
                x = x + mix * (run (0, x) - x);
                L[i] = (float) (m + s);
                R[i] = (float) (m - s);
                break;
            }
            case EqStereo::left:
                key = l;
                L[i] = (float) (l + mix * (run (0, l) - l));
                break;
            case EqStereo::right:
                key = r;
                R[i] = (float) (r + mix * (run (1, r) - r));
                break;
        }

        if (dynamic)
        {
            const float d = (float) std::abs (b.detState.process (b.detector, key));
            b.env += (d > b.env ? envAttack : envRelease) * (d - b.env);
        }
    }

    if (! dynamic)
        b.env = 0.0f;

    // fade terminou em zero: banda desligada ou trocando de configuração (renasce no próximo bloco)
    if (b.mix <= 0.0f && targetMix <= 0.0f)
    {
        b.active = false;
        b.dynDb = 0.0f;
    }
}

void EqFx::process (float* L, float* R, int n, const EqSettings& s) noexcept
{
    preTap.push (L, R, n);

    const float targetOut = juce::Decibels::decibelsToGain (s.eqOutputDb);
    if (outGain < 0.0f)
        outGain = targetOut;

    for (int start = 0; start < n; start += 32)
    {
        const int len = juce::jmin (32, n - start);
        for (int i = 0; i < numBands; ++i)
            processBand (bands[(size_t) i], s.eq[(size_t) i], L + start, R + start, len);

        const float g0 = outGain;
        outGain += coef * (targetOut - outGain);
        if (std::abs (outGain - targetOut) < 1.0e-5f)
            outGain = targetOut;
        if (g0 != 1.0f || outGain != 1.0f)
            for (int i = 0; i < len; ++i)
            {
                const float g = g0 + (outGain - g0) * (float) (i + 1) / (float) len;
                L[start + i] *= g;
                R[start + i] *= g;
            }
    }

    for (int i = 0; i < numBands; ++i)
        dynGain[(size_t) i].store (bands[(size_t) i].active ? bands[(size_t) i].dynDb : 0.0f, std::memory_order_relaxed);

    postTap.push (L, R, n);
}

float EqFx::bandResponseDb (const EqBand& b, double sampleRate, double hz, float extraGainDb) noexcept
{
    const auto d = EqBandDesign::make (b.type, b.slope, sampleRate, b.freq, b.gainDb + extraGainDb, b.q);
    const double w = 2.0 * pi * juce::jlimit (1.0, sampleRate * 0.499, hz) / sampleRate;
    return dbOf (d.magnitude (w));
}

float EqFx::responseDb (const EqSettings& s, double sampleRate, double hz) noexcept
{
    float db = s.eqOutputDb;
    for (const auto& b : s.eq)
        if (b.on)
            db += bandResponseDb (b, sampleRate, hz);
    return db;
}

} // namespace voc::dsp
