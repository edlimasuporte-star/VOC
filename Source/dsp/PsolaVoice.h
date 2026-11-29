#pragma once

#include <cstdint>
#include "PsolaAnalyzer.h"

namespace voc::dsp
{
/**
    Uma voz de sintese PSOLA lendo de um PsolaAnalyzer compartilhado.

    - ratio: pitch (2.0 = +1 oitava)
    - formant: desloca o envelope espectral (grains lidos mais rapido/devagar),
      independente do pitch (voz de crianca / gigante)
    - delay: atraso extra de leitura (humanize de tempo, coro)
    - gainL/gainR: pan e nivel

    Tudo suavizado por amostra; sem alocacao.
*/
class PsolaVoice
{
public:
    static constexpr int kMaxGrains = 16;

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    void setTargets (float ratio, float formantRatio, float delaySamples, float gainL, float gainR) noexcept
    {
        targetRatio = ratio; targetFormant = formantRatio; targetDelay = delaySamples;
        targetGainL = gainL; targetGainR = gainR;
    }

    /** true se a voz esta soando ou vai soar (ganho atual ou alvo > 0). */
    bool isActive() const noexcept;

    /**
        Renderiza n amostras (o mesmo n do ultimo analyse()) e SOMA em outL/outR.
        stereoSource: le cada canal da entrada (lead); senao le o mono e aplica pan.
        Se applyGate, multiplica pelo ganho voiced do analisador.
    */
    void render (const PsolaAnalyzer& an, float* outL, float* outR, int n,
                 bool stereoSource, bool applyGate) noexcept;

private:
    struct Grain { double a; int64_t s; float radius, invRadius, formant; };

    void spawn (const PsolaAnalyzer& an, int64_t u, float period) noexcept;

    double sr = 48000.0;
    Grain grains[kMaxGrains] {};   // grains[0..numGrains) = ativos (lista compacta)
    int numGrains = 0;
    double nextSynth = 0.0;
    bool needsResync = true;

    float ratio = 1.0f, targetRatio = 1.0f;
    float formant = 1.0f, targetFormant = 1.0f;
    float delay = 0.0f, targetDelay = 0.0f;
    float gainL = 0.0f, gainR = 0.0f, targetGainL = 0.0f, targetGainR = 0.0f;
    float ratioCoef = 0.01f, gainCoef = 0.001f, delayCoef = 0.0001f;
};
} // namespace voc::dsp
