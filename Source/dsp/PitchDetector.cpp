#include "PitchDetector.h"
#include <cmath>
#include <algorithm>

namespace voc::dsp
{
namespace
{
    constexpr float kAbsoluteGateDb  = -80.0f;
    constexpr float kYinThreshold    = 0.15f;  // limiar classico do YIN
    constexpr float kVoicedMaxAperio = 0.35f;  // acima disso: unvoiced
    constexpr float kAnalysisMinHz   = 40.0f;  // limite usado para dimensionar buffers

    int nextPow2 (int v) { int p = 1; while (p < v) p <<= 1; return p; }

    float median3 (float a, float b, float c)
    {
        return std::max (std::min (a, b), std::min (std::max (a, b), c));
    }
}

void PitchDetector::prepare (double sampleRate)
{
    sr = sampleRate;
    decim = std::max (1, (int) std::floor (sr / 10000.0)); // 44.1/48k -> 4, 96k -> 9, 192k -> 19
    dsr = sr / decim;

    hp.setHighPass (sr, 50.0, 0.707);
    // Butterworth de 4a ordem (2 biquads) em ~0.4 * Nyquist decimado
    const double fc = 0.2 * dsr; // 0.4 x Nyquist do sinal decimado
    lp1.setLowPass (sr, fc, 0.5412);
    lp2.setLowPass (sr, fc, 1.3066);

    tauMaxAlloc = (int) std::ceil (dsr / kAnalysisMinHz) + 2;
    window = std::max ((int) std::ceil (dsr * 0.020), tauMaxAlloc); // >= tauMax
    hop = std::max (8, (int) std::round (dsr * 0.004));

    ring.assign ((size_t) nextPow2 (window + tauMaxAlloc + 16), 0.0f);
    ringMask = (int) ring.size() - 1;
    frame.assign ((size_t) (window + tauMaxAlloc + 2), 0.0f);
    diff.assign ((size_t) (tauMaxAlloc + 2), 0.0f);

    setRange (minHz, maxHz);
    reset();
}

void PitchDetector::reset()
{
    hp.reset(); lp1.reset(); lp2.reset();
    std::fill (ring.begin(), ring.end(), 0.0f);
    ringPos = 0; decimCounter = 0; hopCounter = 0;
    sumSq = 0.0; sumCount = 0;
    historyCount = 0; unvoicedHold = 0;
    result = {};
}

void PitchDetector::setRange (float lo, float hi) noexcept
{
    minHz = std::max (lo, kAnalysisMinHz);
    maxHz = std::max (hi, minHz * 2.0f);
    tauMin = std::max (2, (int) std::floor (dsr / maxHz));
    tauMax = std::min (tauMaxAlloc - 1, (int) std::ceil (dsr / minHz));
}

void PitchDetector::process (const float* mono, int numSamples) noexcept
{
    for (int i = 0; i < numSamples; ++i)
    {
        const float x = mono[i];
        sumSq += (double) x * x;
        ++sumCount;

        const float y = lp2.process (lp1.process (hp.process (x)));

        if (++decimCounter >= decim)
        {
            decimCounter = 0;
            ring[(size_t) ringPos] = y;
            ringPos = (ringPos + 1) & ringMask;

            if (++hopCounter >= hop)
            {
                hopCounter = 0;
                analyse();
            }
        }
    }
}

void PitchDetector::analyse() noexcept
{
    // Nivel RMS desde a ultima analise
    const float rms = sumCount > 0 ? (float) std::sqrt (sumSq / sumCount) : 0.0f;
    sumSq = 0.0; sumCount = 0;
    result.rmsDb = rms > 1.0e-7f ? 20.0f * std::log10 (rms) : -140.0f;

    auto setUnvoiced = [this]
    {
        // Pequena histerese: segura 2 hops antes de declarar unvoiced (evita "piscar").
        if (unvoicedHold > 0) { --unvoicedHold; return; }
        result.voiced = false;
        result.confidence = 0.0f;
        historyCount = 0;
    };

    if (result.rmsDb < std::max (gateDb, kAbsoluteGateDb))
    {
        unvoicedHold = 0;
        setUnvoiced();
        return;
    }

    // Copia a janela mais recente (window + tauMax amostras) para um frame linear.
    const int len = window + tauMax;
    int start = (ringPos - len) & ringMask;
    for (int i = 0; i < len; ++i)
        frame[(size_t) i] = ring[(size_t) ((start + i) & ringMask)];

    // Funcao diferenca + CMNDF (YIN passos 2 e 3)
    diff[0] = 1.0f;
    double running = 0.0;
    for (int tau = 1; tau <= tauMax; ++tau)
    {
        double d = 0.0;
        const float* a = frame.data();
        const float* b = frame.data() + tau;
        for (int j = 0; j < window; ++j)
        {
            const float delta = a[j] - b[j];
            d += (double) delta * delta;
        }
        running += d;
        diff[(size_t) tau] = running > 0.0 ? (float) (d * tau / running) : 1.0f;
    }

    // Passo 4: primeiro minimo abaixo do limiar (dentro da faixa)
    int best = -1;
    for (int tau = tauMin; tau <= tauMax; ++tau)
    {
        if (diff[(size_t) tau] < kYinThreshold)
        {
            while (tau + 1 <= tauMax && diff[(size_t) tau + 1] < diff[(size_t) tau])
                ++tau;
            best = tau;
            break;
        }
    }

    if (best < 0) // nenhum abaixo do limiar: usa minimo global
    {
        float minVal = 2.0f;
        for (int tau = tauMin; tau <= tauMax; ++tau)
            if (diff[(size_t) tau] < minVal) { minVal = diff[(size_t) tau]; best = tau; }
    }

    if (best < 0 || diff[(size_t) best] > kVoicedMaxAperio)
    {
        setUnvoiced();
        return;
    }

    // Passo 5: interpolacao parabolica
    float tauRefined = (float) best;
    if (best > 1 && best < tauMax)
    {
        const float s0 = diff[(size_t) best - 1], s1 = diff[(size_t) best], s2 = diff[(size_t) best + 1];
        const float den = s0 + s2 - 2.0f * s1;
        if (std::abs (den) > 1.0e-9f)
            tauRefined += std::clamp (0.5f * (s0 - s2) / den, -1.0f, 1.0f);
    }

    const float f = (float) (dsr / tauRefined);

    // Mediana das 3 ultimas estimativas (remove saltos de oitava isolados)
    history[0] = history[1]; history[1] = history[2]; history[2] = f;
    historyCount = std::min (historyCount + 1, 3);
    const float fMed = historyCount < 3 ? f : median3 (history[0], history[1], history[2]);

    result.frequency  = fMed;
    result.confidence = 1.0f - diff[(size_t) best];
    result.midiNote   = 69.0f + 12.0f * std::log2 (fMed / 440.0f);
    result.voiced     = true;
    unvoicedHold      = 2;
}
} // namespace voc::dsp
