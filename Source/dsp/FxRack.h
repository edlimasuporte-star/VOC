#pragma once

#include <array>
#include <vector>
#include <cstdint>
#include <algorithm>
#include "Biquad.h"
#include "Orbit.h"
#include "Eq.h"

namespace voc::dsp
{
/**
    FX RACK: efeitos de finalizacao em ordem fixa (estavel ao vivo):

      DOUBLER/CHORUS -> DRIVE -> FILTER -> DELAY -> REVERB      (processWet, no sinal processado)
      -> ORBIT                                                  (delays/reverbs espaciais)
      TONE (tilt) -> LIMITER (teto fixo ~0 dBFS)                (processMaster, fim da cadeia)

    Cada unidade liga/desliga com crossfade (sem cliques; caudas de delay/reverb
    somem em ~30 ms). FX AMOUNT escala o "wet" de todas as unidades.
    Toda a memoria e alocada em prepare().
*/
class FxRack
{
public:
    struct Settings
    {
        float amount = 1.0f;                 // macro FX AMOUNT (0..1)

        EqSettings eq;                       // EQ de 8 bandas, antes de todos os efeitos

        bool  chorusOn = false; int chorusMode = 0; // Doubler, Chorus, Wide
        float chorusDepth = 0.5f, chorusRate = 0.8f, chorusMix = 0.5f;

        bool  driveOn = false; int driveType = 0;   // Tape, Tube, Fuzz, Bitcrush
        float driveDb = 12.0f, driveTone = 0.7f, driveMix = 1.0f;

        bool  filterOn = false; int filterType = 0; // Low Pass, High Pass, Band Pass
        float filterCutoff = 2000.0f, filterResonance = 0.2f;

        bool  delayOn = false; bool pingPong = false;
        float delaySeconds = 0.375f, delayFeedback = 0.35f, delayHighCut = 8000.0f, delayLowCut = 150.0f, delayMix = 0.25f;

        bool  reverbOn = false; int reverbType = 0; // Room, Plate, Hall
        float reverbSize = 0.5f, reverbDecay = 2.0f, reverbPreDelayMs = 20.0f, reverbDamping = 0.5f, reverbMix = 0.2f;

        bool  orbitOn = false;               // ORBIT: delays/reverbs espaciais (depois do reverb)
        Orbit::Settings orbit;

        float tone = 0.0f;                   // -1 (escuro) .. +1 (brilhante)
        bool  limiter = true;
    };

    static constexpr float kCeiling = 0.989f; // -0.1 dBFS
    static constexpr double kMaxDelaySeconds = 4.1;

    void prepare (double sampleRate);
    void reset() noexcept;

    /** cutoffModOct: modulacao do cutoff (oitavas). */
    /** duckSource: voz (mono) para o ducking do ORBIT; pode ser nullptr. */
    void processWet (float* l, float* r, int n, const Settings& s, float cutoffModOct, const float* duckSource = nullptr) noexcept;
    void processMaster (float* l, float* r, int n, const Settings& s) noexcept;

    bool anyWetActive() const noexcept;
    const EqFx& getEq() const noexcept { return eq; }
    float limiterGain() const noexcept { return limGain; }

private:
    struct Fade
    {
        float g = 0.0f;
        bool step (bool on, float inc) noexcept { g = on ? std::min (1.0f, g + inc) : std::max (0.0f, g - inc); return g > 0.0f; }
    };

    void chorus (float* l, float* r, int n, const Settings& s) noexcept;
    void drive (float* l, float* r, int n, const Settings& s) noexcept;
    void filter (float* l, float* r, int n, const Settings& s, float modOct) noexcept;
    void delay (float* l, float* r, int n, const Settings& s) noexcept;
    void reverb (float* l, float* r, int n, const Settings& s) noexcept;
    void configureReverb (int type, float size, float decay, float damping) noexcept;

    static float readFrac (const std::vector<float>& buf, int mask, int64_t write, float delaySamples) noexcept;

    double sr = 48000.0;
    float fadeInc = 0.001f;
    Fade fChorus, fDrive, fFilter, fDelay, fReverb, fOrbit, fEq;
    EqFx eq;
    Orbit orbit;
    bool orbitClean = true;   // memoria do ORBIT ja limpa (limpeza aos poucos enquanto desligado)
    uint32_t rng = 0x2468ACEu;

    // Chorus / doubler
    std::vector<float> chBuf[2];
    int chMask = 0; int64_t chPos = 0;
    float chPhase = 0.0f, drift[2] {}, driftTarget[2] {}; int driftCount = 0;

    // Drive
    float driveLp[2] {}, crushHold[2] {}, crushCount = 0.0f, dcX[2] {}, dcY[2] {};

    // Filtro (SVF TPT)
    float svfIc1[2] {}, svfIc2[2] {}, svfG = 0.1f;

    // Delay
    std::vector<float> dlBuf[2];
    int dlMask = 0; int64_t dlPos = 0;
    float dlTime = 0.0f, dlLp[2] {}, dlHp[2] {};
    bool dlNeedsClear = false;

    // Reverb (FDN 8 linhas + difusores)
    static constexpr int kLines = 8, kDiffusers = 4;
    std::vector<float> rvLine[kLines], rvDiff[kDiffusers], rvPre;
    int rvLineMask[kLines] {}, rvDiffMask[kDiffusers] {}, rvPreMask = 0;
    int64_t rvPos = 0;
    int rvLen[kLines] {}, rvDiffLen[kDiffusers] {};
    float rvGain[kLines] {}, rvDamp = 0.3f, rvLp[kLines] {}, rvDiffG = 0.7f;
    int rvCfgType = -1; float rvCfgSize = -1.0f, rvCfgDecay = -1.0f, rvCfgDamp = -1.0f;
    bool rvNeedsClear = false;

    // Tone + limiter
    Biquad toneLow[2], toneHigh[2];
    float toneCfg = 0.0f;
    float limGain = 1.0f, limRelease = 0.001f;
};
} // namespace voc::dsp
