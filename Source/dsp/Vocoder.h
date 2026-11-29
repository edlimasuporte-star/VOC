#pragma once

#include <array>
#include <vector>
#include <cstdint>
#include "Biquad.h"

namespace voc::dsp
{
/**
    Vocoder: aplica o envelope espectral da voz (modulador) sobre o carrier (synth
    ou sidechain), em estereo.

    Estilos:
      Classic  - banco de 16 a 40 filtros passa-banda (4a ordem), envelope por banda
      Bright   - bandas mais estreitas e mais agudos (som "moderno", mais inteligivel)
      Smooth   - bandas largas e envelopes mais lentos (pad suave)
      Talk Box - filtro de formantes por predicao linear (LPC): som de talk box,
                 muito mais "falado" que o banco de bandas

    O carrier e "branqueado" por banda (cada banda do carrier e normalizada pelo seu
    proprio envelope), para que o timbre final venha da voz e o volume acompanhe o
    cantor qualquer que seja a onda do synth.

    Formant: desloca o envelope da voz no eixo de frequencia (voz de crianca <-> gigante)
    sem mudar as notas do carrier.

    Sibilancia: detecta "s"/"ch" (energia aguda em trechos sem pitch) e deixa passar
    os agudos da voz original; no modo Exclusive o vocoder e cortado nesses trechos.

    Todo o buffer e alocado em prepare(); process() nao aloca.
*/
class Vocoder
{
public:
    static constexpr int kMaxBands = 40;
    static constexpr int kMaxOrder = 32;
    static constexpr int kMaxFrame = 2048;

    enum class Style { Classic = 0, Bright, Smooth, TalkBox };

    struct Settings
    {
        Style style = Style::Classic;
        int   bands = 32;            // 16..40
        float attackMs = 4.0f;
        float releaseMs = 40.0f;
        float emphasis = 0.3f;       // 0..1 (ate +12 dB nos agudos)
        float dynamics = 1.0f;       // 0..2 (1 = segue a voz; <1 comprime; >1 expande)
        float formantRatio = 1.0f;   // 2^(st/12)
        float sibilance = 0.5f;      // 0..1
        bool  sibilanceExclusive = false;
        float voiceHz = 0.0f;        // pitch da voz (0 = desconhecido): suaviza o envelope entre bandas
    };

    void prepare (double sampleRate);
    void reset() noexcept;

    /**
        mod: modulador mono (voz, ja alinhada com a saida)
        carL/carR: carrier estereo
        voiced: ganho voiced/unvoiced por amostra (0..1), ou nullptr
        outL/outR: saida (sobrescrita)
    */
    void process (const float* mod, const float* carL, const float* carR, const float* voiced,
                  float* outL, float* outR, int n, const Settings& s) noexcept;

    float sibilanceGain() const noexcept { return sibGain; }
    int numBands() const noexcept { return numBandsCfg; }
    float bandCentre (int b) const noexcept { return centre[(size_t) b]; }

    // ---- LPC (publico para testes)
    /** Levinson-Durbin: R[0..order] -> reflexoes k[1..order]; retorna o erro final (<= 0 se invalido). */
    static float levinson (const float* R, int order, float* k) noexcept;
    /** Filtro all-pole em treliça (1/A(z)); state tem order+1 posicoes. */
    static float latticeSynth (float x, const float* k, int order, float* state) noexcept;

private:
    void configureBands (Style st, int bands) noexcept;
    void processBands (const float* mod, const float* carL, const float* carR,
                       float* outL, float* outR, int n, const Settings& s) noexcept;
    void processTalkBox (const float* mod, const float* carL, const float* carR,
                         float* outL, float* outR, int n, const Settings& s) noexcept;
    void analyseLpc (float formantRatio) noexcept;

    double sr = 48000.0;

    // ---- Banco de bandas
    Style styleCfg = Style::Classic;
    int numBandsCfg = 0;
    float bandSpacing = 1.1f; // razao de frequencia entre bandas
    std::array<float, kMaxBands> centre {}, bandGain {};
    // Filtros das bandas em arrays continuos (SoA): todas as bandas sao processadas
    // juntas a cada amostra, o que permite ao compilador usar SIMD (NEON/SSE).
    // As 6 cascatas (voz x2, carrier L x2, carrier R x2) tem os mesmos coeficientes.
    struct BandCoeffs { alignas (16) float b0[kMaxBands] {}, b1[kMaxBands] {}, b2[kMaxBands] {}, a1[kMaxBands] {}, a2[kMaxBands] {}; };
    struct BandState  { alignas (16) float z1[kMaxBands] {}, z2[kMaxBands] {}; };
    BandCoeffs bandCoeffs;
    BandState modS1, modS2, carS1[2], carS2[2];
    alignas (16) std::array<float, kMaxBands> modEnv {}, carEnv[2] {};
    std::array<int, kMaxBands> smoothHalfWidth {};
    float lastEmphasis = -1.0f;

    // ---- Talk box (LPC)
    std::vector<float> history, window;
    int64_t histPos = -1;
    int historyMask = 0;
    int frameLen = 960, lpcOrder = 24, hop = 64, hopCounter = 0;
    float windowEnergy = 1.0f;
    std::vector<float> frame;
    float lagWindow[kMaxOrder + 1] {};
    float kCur[kMaxOrder + 1] {}, kTarget[kMaxOrder + 1] {}, kStep[kMaxOrder + 1] {};
    float gCur = 0.0f, gTarget = 0.0f, gStep = 0.0f;
    float lattice[2][kMaxOrder + 1] {};
    float carPrev[2] {}, carRms[2] {}, deemph[2] {};

    // ---- Comum
    Biquad sibDetect, sibPass1, sibPass2;
    float envAll = 0.0f, envHi = 0.0f, sibGain = 0.0f;
    float globalEnv = 0.0f, dynGain = 1.0f;
};
} // namespace voc::dsp
