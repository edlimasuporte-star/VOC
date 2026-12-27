#pragma once

#include <array>
#include <cmath>

// EQ parametrico de 8 bandas, trazido do START PIANO (mesmo autor, THEEDLIMA).
namespace voc
{
/** EQ paramétrico (estilo "clique na curva para criar banda"): número fixo de bandas, cada uma ligável. */
inline constexpr int eqNumBands = 8;

/** Formato da banda (a ordem é a do parâmetro "Type"; não reordenar). */
enum class EqType { bell, lowShelf, lowCut, highShelf, highCut, notch, bandPass, tiltShelf };
inline constexpr int eqNumTypes = 8;

/** Inclinações de corte/shelf em dB/oitava (índice do parâmetro "Slope"). */
inline constexpr int eqSlopeDb[] = { 6, 12, 18, 24, 30, 36, 48, 72, 96 };
inline constexpr int eqNumSlopes = 9;

/** Onde a banda atua: os dois canais, só o meio, só os lados, só o esquerdo ou só o direito. */
enum class EqStereo { stereo, mid, side, left, right };
inline constexpr int eqNumStereo = 5;

/** Uma banda do EQ. dynRangeDb = 0 → estática; ≠ 0 → dinâmica (o ganho anda até ±range acima do limiar). */
struct EqBand
{
    bool on = false;
    int type = 0;                 // EqType
    float freq = 1000.0f;
    float gainDb = 0.0f;
    float q = 1.0f;
    int slope = 1;                // índice em eqSlopeDb
    int stereo = 0;               // EqStereo
    float dynRangeDb = 0.0f;
    float dynThresholdDb = -30.0f;

    bool hasGain() const noexcept
    {
        const auto t = (EqType) type;
        return t == EqType::bell || t == EqType::lowShelf || t == EqType::highShelf || t == EqType::tiltShelf;
    }
    bool isDynamic() const noexcept { return hasGain() && std::abs (dynRangeDb) > 0.05f; }
};

/** Frequência padrão de cada banda (onde ela nasce se for ligada sem clique na curva). */
inline constexpr float eqDefaultFreq[eqNumBands] = { 60.0f, 150.0f, 400.0f, 1000.0f, 2500.0f, 5000.0f, 9000.0f, 15000.0f };

struct EqSettings
{
    bool eqOn = false;
    float eqOutputDb = 0.0f;
    std::array<EqBand, eqNumBands> eq {};
};
} // namespace voc
