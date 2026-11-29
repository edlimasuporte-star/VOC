#include "PsolaAnalyzer.h"
#include <cmath>
#include <algorithm>

namespace voc::dsp
{
namespace
{
    int64_t nextPow2 (int64_t v) { int64_t p = 1; while (p < v) p <<= 1; return p; }
}

void PsolaAnalyzer::prepare (double sampleRate, int latency, float minHz, float maxExtraDelaySeconds)
{
    sr = sampleRate;
    latencySamples = latencyCapacity = std::max (16, latency);
    maxPeriodSamples = (float) (sr / std::max (30.0f, minHz));
    defaultPeriod = (float) (sr * 0.005); // 200 Hz em trechos unvoiced

    const auto extra = (int64_t) (sr * std::max (0.0f, maxExtraDelaySeconds));
    const auto size = nextPow2 ((int64_t) (maxPeriodSamples * 6.0f) + latencySamples + extra + 2048);
    for (auto& ch : in) ch.assign ((size_t) size, 0.0f);
    monoRing.assign ((size_t) size, 0.0f);
    lpRing.assign ((size_t) size, 0.0f);
    ringMask = size - 1;

    markLp1.setLowPass (sr, 900.0, 0.5412);
    markLp2.setLowPass (sr, 900.0, 1.3066);
    voicedStep = (float) (1.0 / (0.012 * sr)); // crossfade voiced/unvoiced ~12 ms
    reset();
}

void PsolaAnalyzer::reset()
{
    for (auto& ch : in) std::fill (ch.begin(), ch.end(), 0.0f);
    std::fill (monoRing.begin(), monoRing.end(), 0.0f);
    std::fill (lpRing.begin(), lpRing.end(), 0.0f);
    markLp1.reset(); markLp2.reset();
    t = -1; lastChunk = 1;
    markHead = 0; markCount = 0; lastMarkPos = 0;
    period = smoothedPeriod = defaultPeriod;
    voiced = false; voicedGain = 0.0f;
    std::fill (std::begin (periodChunk), std::end (periodChunk), defaultPeriod);
    std::fill (std::begin (voicedChunk), std::end (voicedChunk), 0.0f);
}

void PsolaAnalyzer::setLatency (int latency) noexcept
{
    latencySamples = std::clamp (latency, 16, latencyCapacity);
    reset();
}

void PsolaAnalyzer::setPeriod (float p, bool isVoiced) noexcept
{
    voiced = isVoiced;
    if (isVoiced && p > 2.0f) period = std::min (p, maxPeriodSamples);
    else if (! isVoiced)      period = defaultPeriod;
}

void PsolaAnalyzer::detectMarks() noexcept
{
    const float T = smoothedPeriod;
    const auto searchRadius = std::max<int64_t> (1, (int64_t) (T * 0.25f));

    if (t - lastMarkPos > (int64_t) (maxPeriodSamples * 3.0f))
        lastMarkPos = t - (int64_t) (maxPeriodSamples * 2.0f);

    for (;;)
    {
        const int64_t predicted = lastMarkPos + (int64_t) std::lround (T);
        int64_t pos = predicted;

        if (voiced)
        {
            if (predicted + searchRadius > t) break;
            float best = -1.0e9f;
            for (int64_t k = predicted - searchRadius; k <= predicted + searchRadius; ++k)
            {
                const float v = lpRing[(size_t) (k & ringMask)];
                if (v > best) { best = v; pos = k; }
            }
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

void PsolaAnalyzer::analyse (const float* const* src, int numChannels, const float* mono, int n) noexcept
{
    numChannels = std::min (numChannels, kMaxChannels);
    n = std::min (n, kMaxChunk);
    lastChunk = n;

    for (int i = 0; i < n; ++i)
    {
        ++t;
        const auto w = (size_t) (t & ringMask);
        for (int ch = 0; ch < numChannels; ++ch)
            in[(size_t) ch][w] = src[ch][i];
        for (int ch = numChannels; ch < kMaxChannels; ++ch)
            in[(size_t) ch][w] = src[0][i];
        monoRing[w] = mono[i];
        lpRing[w] = markLp2.process (markLp1.process (mono[i]));

        smoothedPeriod += (period - smoothedPeriod) * 0.01f;
        voicedGain = voiced ? std::min (1.0f, voicedGain + voicedStep)
                            : std::max (0.0f, voicedGain - voicedStep);
        periodChunk[i] = smoothedPeriod;
        voicedChunk[i] = voicedGain;

        detectMarks();
    }
}

const PsolaAnalyzer::Mark* PsolaAnalyzer::chooseMark (int64_t s, int64_t maxPos) const noexcept
{
    const Mark* best = nullptr;
    int64_t bestDist = INT64_MAX;
    const auto oldest = s - (int64_t) (maxPeriodSamples * 2.0f);
    for (int i = 0; i < markCount; ++i)
    {
        const auto& m = marks[(markHead - 1 - i + kMaxMarks) % kMaxMarks];
        if (m.pos > maxPos) continue;
        const int64_t d = std::llabs (m.pos - s);
        if (d < bestDist) { bestDist = d; best = &m; }
        if (m.pos < oldest) break;
    }
    return best;
}
} // namespace voc::dsp
