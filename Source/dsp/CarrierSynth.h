#pragma once

#include <array>
#include <cstdint>

namespace voc::dsp
{
/**
    Sintetizador "carrier" do vocoder (polifonico, ate kMaxVoices vozes).

    Cada voz: OSC1 + OSC2 (Saw, Square, Pulse/PWM, Triangle, Sine, Supersaw) com
    unison ate 7 vozes, sub-oscilador (quadrada uma oitava abaixo) e envelope AR.
    Um gerador de ruido com cor (LP <-> HP) segue o envelope das vozes, para
    consoantes e sibilancia passarem pelo vocoder.

    As notas chegam por "chaves" (setNotes): uma chave estavel por nota (ex.: nota MIDI,
    voz principal, slot de harmonia). Chaves que somem entram em release; chaves novas
    pegam uma voz livre (ou roubam a mais silenciosa). Portamento por voz.

    Sem alocacao no audio thread. Osciladores com PolyBLEP (anti-aliasing).
*/
class CarrierSynth
{
public:
    static constexpr int kMaxVoices  = 10;
    static constexpr int kMaxUnison  = 7;

    enum class Wave { Saw = 0, Square, Pulse, Triangle, Sine, Supersaw };

    struct Settings
    {
        Wave  wave1 = Wave::Saw;     int oct1 = 0;  float level1 = 1.0f;
        Wave  wave2 = Wave::Saw;     int oct2 = 0;  int semi2 = 0; float fine2 = 8.0f; float level2 = 0.5f;
        float pulseWidth = 0.5f;     // 0.05..0.95
        int   unison = 1;            // 1..7
        float unisonDetune = 20.0f;  // cents (afastamento maximo)
        float unisonSpread = 0.5f;   // 0..1 (abertura estereo)
        float subLevel = 0.0f;       // linear
        float noiseLevel = 0.0f;     // linear
        float noiseColor = 0.0f;     // -1 (escuro) .. +1 (brilhante)
        float tone = 1.0f;           // 0..1 (1 = filtro aberto)
        float attackMs = 5.0f, releaseMs = 80.0f;
        float portamentoMs = 0.0f;
        bool  portaLegato = false;   // true = glide so com notas ligadas
        float bendSemitones = 0.0f;  // pitch bend ja escalado pelo range
    };

    struct Note
    {
        int   key = 0;        // identificador estavel da nota
        float midi = 60.0f;   // pitch (MIDI fracionario)
        float gain = 1.0f;
    };

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    /** Define as notas que devem soar neste sub-bloco (count <= kMaxVoices). */
    void setNotes (const Note* notes, int count, const Settings& s) noexcept;

    /** Escreve n amostras em outL/outR (os buffers devem chegar zerados). */
    void render (float* outL, float* outR, int n, const Settings& s) noexcept;

    int activeVoices() const noexcept;

    // ---- Osciladores (publicos para testes)
    static float polyBlep (float t, float dt) noexcept;
    static float oscSample (Wave w, float phase, float dt, float pw) noexcept;

private:
    struct Voice
    {
        bool  active = false, gate = false;
        int   key = -1;
        float midi = 60.0f, targetMidi = 60.0f;
        float gain = 1.0f, targetGain = 1.0f;
        float env = 0.0f;
        int   age = 0;
        float ph1[kMaxUnison] {}, ph2[kMaxUnison] {};
        float sub = 0.0f;
    };

    float nextNoise() noexcept;
    void startVoice (Voice& v, const Note& n, bool glideFromLast) noexcept;

    double sr = 48000.0;
    std::array<Voice, kMaxVoices> voices {};
    float lastMidi = 60.0f;
    int   ageCounter = 0;
    uint32_t rng = 0x1234567u;
    float noiseLp = 0.0f, toneL = 0.0f, toneR = 0.0f;
    float noiseEnv = 0.0f;
};
} // namespace voc::dsp
