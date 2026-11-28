#pragma once

#include <vector>
#include <cstdint>
#include "Biquad.h"

namespace voc::dsp
{
/**
    Pitch shifter TD-PSOLA de baixa latencia (modo LIVE).

    - Marcas de analise sincronas com o periodo (picos do sinal filtrado),
      grains Hann de 2 periodos re-espacados no periodo de sintese T/ratio.
    - Os grains sao lidos amostra a amostra direto do buffer de entrada, entao
      a latencia nao precisa cobrir o grain inteiro: so um pequeno lookahead
      (configuravel; ~9 ms por padrao) para localizar as marcas.
    - PSOLA preserva os formantes naturalmente (o envelope espectral de cada
      grain nao e esticado), evitando o efeito "esquilo".
    - Em trechos unvoiced (consoantes, respiracao) faz crossfade para o sinal
      seco atrasado, que e reproduzido sem artefatos.

    Saida: sinal processado e sinal seco, ambos atrasados de getLatency() amostras.
*/
class PsolaShifter
{
public:
    static constexpr int kMaxChannels = 2;
    static constexpr int kMaxGrains   = 24;
    static constexpr int kMaxMarks    = 512;

    void prepare (double sampleRate, int latencySamples, float minHz);
    void reset();

    int getLatency() const noexcept { return latency; }

    /** Periodo atual da voz (em amostras) e estado voiced. Chamar a cada sub-bloco. */
    void setPeriod (float periodSamples, bool isVoiced) noexcept;
    /** Razao de pitch alvo (2.0 = uma oitava acima). Suavizada internamente. */
    void setRatio (float ratio) noexcept { targetRatio = ratio; }

    /**
        Processa in-place. `io` recebe a saida processada; `dryOut` recebe o seco
        atrasado (para mix/bypass alinhados). `mono` e a soma usada para as marcas.
    */
    void process (float* const* io, float* const* dryOut, int numChannels,
                  const float* mono, int numSamples) noexcept;

private:
    struct Mark  { int64_t pos; float period; };
    struct Grain { int64_t a, s; float radius, invRadius; bool active; };

    void detectMarks() noexcept;
    const Mark* chooseMark (int64_t s) const noexcept;
    void spawnGrain (int64_t u) noexcept;

    inline float readIn (int ch, int64_t idx) const noexcept
    {
        return in[(size_t) ch][(size_t) (idx & ringMask)];
    }

    double sr = 48000.0;
    int latency = 432;
    float maxPeriod = 600.0f, defaultPeriod = 240.0f;

    std::vector<float> in[kMaxChannels];
    std::vector<float> lpRing;
    int64_t ringMask = 0;
    int64_t t = -1;            // indice absoluto da ultima amostra escrita

    Biquad markLp1, markLp2;

    Mark marks[kMaxMarks] {};
    int markHead = 0, markCount = 0;
    int64_t lastMarkPos = 0;

    Grain grains[kMaxGrains] {};
    double nextSynth = 0.0;    // proxima marca de sintese (tempo de saida)

    float period = 240.0f, smoothedPeriod = 240.0f;
    bool voiced = false;
    float voicedGain = 0.0f, voicedStep = 0.001f;
    float targetRatio = 1.0f, ratio = 1.0f, ratioCoef = 0.01f;
};
} // namespace voc::dsp
