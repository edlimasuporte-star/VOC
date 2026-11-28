#pragma once

#include <vector>
#include <atomic>
#include "Biquad.h"

namespace voc::dsp
{
/**
    Detector de pitch YIN em tempo real.

    - O sinal e filtrado (HP 50 Hz + LP anti-alias) e decimado para ~10-12 kHz,
      o que reduz o custo do YIN em ~16x sem perder precisao util para voz.
    - A analise roda a cada "hop" (~4 ms) sobre a janela mais recente; nao
      adiciona latencia ao audio (usa so o passado).
    - Gate de voiced/unvoiced: nivel RMS (gate em dB) + aperiodicidade do YIN,
      o que rejeita respiracao, ruido e consoantes surdas.

    Toda a memoria e alocada em prepare(); process() e livre de alocacao/locks.
*/
class PitchDetector
{
public:
    struct Result
    {
        float frequency  = 0.0f;  // Hz (0 quando unvoiced)
        float confidence = 0.0f;  // 0..1 (1 - aperiodicidade)
        float midiNote   = 0.0f;  // nota MIDI fracionaria
        float rmsDb      = -120.0f;
        bool  voiced     = false;
    };

    void prepare (double sampleRate);
    void reset();

    /** Faixa de busca (Hz). Pode ser chamada a qualquer momento (sem alocar). */
    void setRange (float minHz, float maxHz) noexcept;
    /** Gate de nivel em dBFS: abaixo disso o sinal e considerado silencio. */
    void setGateDb (float db) noexcept { gateDb = db; }

    /** Alimenta amostras mono. Atualiza o resultado a cada hop. */
    void process (const float* mono, int numSamples) noexcept;

    const Result& getResult() const noexcept { return result; }
    int getDecimationFactor() const noexcept { return decim; }

private:
    void analyse() noexcept;

    double sr = 48000.0, dsr = 12000.0;
    int decim = 4, decimCounter = 0;

    Biquad hp, lp1, lp2;

    std::vector<float> ring;     // sinal decimado
    int ringMask = 0, ringPos = 0;
    std::vector<float> frame, diff;

    int window = 256, tauMin = 10, tauMax = 200, tauMaxAlloc = 200;
    int hop = 48, hopCounter = 0;

    float minHz = 80.0f, maxHz = 1000.0f;
    float gateDb = -50.0f;
    double sumSq = 0.0; int sumCount = 0;

    float history[3] {};  // filtro de mediana nas estimativas
    int historyCount = 0;
    int unvoicedHold = 0;

    Result result;
};
} // namespace voc::dsp
