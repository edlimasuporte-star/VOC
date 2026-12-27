#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "EqSettings.h"

#include <array>
#include <atomic>
#include <cstdint>

namespace voc::dsp
{
/** Seção de 2ª ordem em double: cortes de até 96 dB/oct em graves precisam dessa precisão. */
struct EqSection
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    /** |H| na frequência angular digital w (rad/amostra). */
    double magnitude (double w) const noexcept;
};

/** Estado de uma seção (TDF-II). */
struct EqSectionState
{
    double z1 = 0, z2 = 0;
    void reset() noexcept { z1 = z2 = 0; }
    double process (const EqSection& c, double x) noexcept
    {
        const double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return y;
    }
};

/**
    Coeficientes de uma banda (até 8 seções em cascata).
    - Bell: 1 seção (RBJ). Low/High Shelf: 6 dB/oct = 1ª ordem; 12 dB/oct ou mais = 2ª ordem com Q (ressonância).
    - Low/High Cut: Butterworth de ordem slope/6 (6..96 dB/oct); Q acima de 0,71 dá ressonância no corte.
    - Notch: 1 seção. Band Pass: 0 dB no centro, mais seções = mais estreito/íngreme.
    - Tilt Shelf: 1ª ordem, -ganho/2 nos graves e +ganho/2 nos agudos, 0 dB na frequência.
*/
struct EqBandDesign
{
    static constexpr int maxSections = 8;
    std::array<EqSection, maxSections> s {};
    int count = 0;

    static EqBandDesign make (int type, int slope, double sampleRate, double freq, double gainDb, double q) noexcept;
    double magnitude (double w) const noexcept;
};

/**
    Amostras recentes (mono) para o analisador de espectro da interface.
    Escritor único (áudio, sem bloqueio); o leitor (interface) copia as últimas N — um rasgo eventual só afeta o desenho.
*/
class EqAnalyzerTap
{
public:
    static constexpr int size = 8192;   // potência de 2

    void push (const float* L, const float* R, int n) noexcept;
    /** Copia as últimas n amostras (n ≤ size), da mais antiga para a mais nova. */
    void read (float* dest, int n) const noexcept;
    /** Contador de amostras escritas (muda = chegou áudio novo). */
    std::uint32_t getWritePosition() const noexcept { return write.load (std::memory_order_acquire); }

private:
    std::array<float, size> buffer {};
    std::atomic<std::uint32_t> write { 0 };
};

/**
    EQ paramétrico de 8 bandas (estilo "clique na curva cria banda").
    - Cada banda: formato, frequência, ganho, Q, inclinação, atuação (Stereo/Mid/Side/Left/Right) e modo dinâmico.
    - Dinâmico: um detector filtrado na própria banda move o ganho até ±range quando passa do limiar
      (2 dB de ação por dB acima, ataque ~5 ms, release ~120 ms).
    - Frequência/ganho/Q suavizados (~30 ms); trocar formato, inclinação ou atuação faz fade de 10 ms (sem clique).
    - Bandas desligadas não custam nada. Latência zero.
*/
class EqFx
{
public:
    static constexpr int numBands = eqNumBands;

    void prepare (double sampleRate);
    void reset() noexcept;
    void process (float* L, float* R, int n, const EqSettings&) noexcept;

    /** Resposta estática do EQ inteiro em dB (todas as bandas ligadas + saída), para o gráfico. */
    static float responseDb (const EqSettings&, double sampleRate, double hz) noexcept;
    /** Resposta de uma banda em dB (extraGainDb = ação dinâmica somada ao ganho). */
    static float bandResponseDb (const EqBand&, double sampleRate, double hz, float extraGainDb = 0.0f) noexcept;

    /** Ação dinâmica atual da banda em dB (0 = parada). Thread da interface. */
    float getDynamicGainDb (int band) const noexcept { return dynGain[(size_t) juce::jlimit (0, numBands - 1, band)].load (std::memory_order_relaxed); }
    double getSampleRate() const noexcept { return sr; }
    const EqAnalyzerTap& getPreTap() const noexcept { return preTap; }
    const EqAnalyzerTap& getPostTap() const noexcept { return postTap; }

private:
    struct Band
    {
        bool active = false;
        int type = 0, slope = 1, stereo = 0;   // configuração em uso (trocar = fade out → troca → fade in)
        float freq = 1000.0f, gain = 0.0f, q = 1.0f;
        float mix = 0.0f;
        bool dirty = true;
        EqBandDesign design;
        std::array<std::array<EqSectionState, EqBandDesign::maxSections>, 2> st {};
        EqSection detector;      // filtro do detector dinâmico
        EqSectionState detState;
        float env = 0.0f, dynDb = 0.0f;
    };

    void processBand (Band&, const EqBand&, float* L, float* R, int n) noexcept;

    double sr = 44100.0;
    float coef = 0.0f, fadeStep = 0.01f, envAttack = 0.0f, envRelease = 0.0f;
    std::array<Band, numBands> bands;
    std::array<std::atomic<float>, numBands> dynGain {};
    float outGain = 1.0f;
    EqAnalyzerTap preTap, postTap;
};

} // namespace voc::dsp
