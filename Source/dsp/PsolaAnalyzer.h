#pragma once

#include <vector>
#include <cstdint>
#include "Biquad.h"

namespace voc::dsp
{
/**
    Parte de analise do PSOLA, compartilhada por todas as vozes (lead, harmonias, coro).

    Guarda o historico da entrada (por canal + mono), encontra as marcas de periodo
    (picos sincronos com o pitch) e calcula, por amostra, o periodo suavizado e o
    ganho de crossfade voiced/unvoiced. As vozes (PsolaVoice) leem daqui.

    Tempo: `t` e o indice absoluto da ultima amostra escrita. As vozes produzem a
    saida no tempo u = t - latency (lookahead para localizar as marcas).
*/
class PsolaAnalyzer
{
public:
    static constexpr int kMaxChannels = 2;
    static constexpr int kMaxChunk    = 64;
    static constexpr int kMaxMarks    = 512;

    struct Mark { int64_t pos; float period; };

    void prepare (double sampleRate, int latencySamples, float minHz, float maxExtraDelaySeconds);
    void reset();

    /** Troca a latencia (ate a capacidade de prepare()) e reinicia o estado. Sem alocar. */
    void setLatency (int latency) noexcept;

    void setPeriod (float periodSamples, bool isVoiced) noexcept;

    /** Escreve um bloco (n <= kMaxChunk) e atualiza marcas/periodo/ganho voiced. */
    void analyse (const float* const* in, int numChannels, const float* mono, int n) noexcept;

    // ---- Leitura pelas vozes
    int64_t latestIndex() const noexcept { return t; }
    int64_t chunkStart() const noexcept { return t - lastChunk + 1; }
    int latency() const noexcept { return latencySamples; }
    float maxPeriod() const noexcept { return maxPeriodSamples; }
    float periodAt (int i) const noexcept { return periodChunk[i]; }
    float voicedGainAt (int i) const noexcept { return voicedChunk[i]; }
    const float* voicedGains() const noexcept { return voicedChunk; }
    int64_t oldestReadable() const noexcept { return t - ringMask + 8; }

    /** Marca mais proxima de `s` com pos <= maxPos. nullptr se nao houver. */
    const Mark* chooseMark (int64_t s, int64_t maxPos) const noexcept;

    inline float readChannel (int ch, int64_t idx) const noexcept
    {
        return in[(size_t) ch][(size_t) (idx & ringMask)];
    }
    inline float readMono (int64_t idx) const noexcept
    {
        return monoRing[(size_t) (idx & ringMask)];
    }
    /** Leitura fracionaria (interpolacao linear). ch = -1 le o mono. */
    inline float readInterp (int ch, double idx) const noexcept
    {
        const auto i0 = (int64_t) idx - (idx < 0.0 ? 1 : 0);
        const float frac = (float) (idx - (double) i0);
        const auto& r = ch < 0 ? monoRing : in[(size_t) ch];
        const float a = r[(size_t) (i0 & ringMask)];
        const float b = r[(size_t) ((i0 + 1) & ringMask)];
        return a + (b - a) * frac;
    }

private:
    void detectMarks() noexcept;

    double sr = 48000.0;
    int latencySamples = 432, latencyCapacity = 432;
    float maxPeriodSamples = 1200.0f, defaultPeriod = 240.0f;

    std::vector<float> in[kMaxChannels], monoRing, lpRing;
    int64_t ringMask = 0;
    int64_t t = -1;
    int lastChunk = 1;

    Biquad markLp1, markLp2;

    Mark marks[kMaxMarks] {};
    int markHead = 0, markCount = 0;
    int64_t lastMarkPos = 0;

    float period = 240.0f, smoothedPeriod = 240.0f;
    bool voiced = false;
    float voicedGain = 0.0f, voicedStep = 0.001f;

    float periodChunk[kMaxChunk] {};
    float voicedChunk[kMaxChunk] {};
};
} // namespace voc::dsp
