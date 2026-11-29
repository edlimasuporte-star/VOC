#pragma once

#include <array>
#include <vector>
#include <cstdint>

namespace voc::dsp
{
/**
    ORBIT: delays e reverbs "espaciais" de cauda longa (motor independente, sem JUCE,
    para ser reaproveitado num plugin separado).

    Estrutura: entrada -> pre-difusao (modo Bloom) -> rede de realimentacao de 16
    linhas longas (FDN) com difusor allpass, modulacao aleatoria suave, low/high cut
    e saturacao de seguranca em cada linha; matriz de mistura entre "identidade"
    (ecos ritmicos) e Householder (reverb denso); shimmer opcional (oitava acima
    no laco); freeze; ducking pela voz; largura M/S. Toda a memoria e alocada em prepare().
*/
class Orbit
{
public:
    enum Mode { WideEcho, DenseHall, Bloom, Shimmer, DarkTail, Cloud, NumModes };

    struct Settings
    {
        int   mode = DenseHall;
        float timeSeconds = 0.45f;   // tempo base (eco / tamanho)
        float feedback = 0.6f;       // 0..1
        float density = 0.6f;        // 0 = ecos limpos .. 1 = nevoa continua
        float width = 1.0f;          // 0 = mono .. 1 = largo
        float lowCutHz = 120.0f, highCutHz = 9000.0f;
        float modRateHz = 0.4f, modDepth = 0.4f;   // 0..1
        float duck = 0.0f;           // 0..1 (abaixa enquanto a voz soa)
        bool  freeze = false;
        float mix = 0.25f;           // nivel do efeito somado ao sinal
    };

    static constexpr int kLines = 16;
    static constexpr double kMaxTimeSeconds = 2.0;

    void prepare (double sampleRate);
    void reset() noexcept;
    /** Limpa a memoria aos poucos (ate maxSamples por chamada); true quando terminou. */
    bool clearStep (int maxSamples) noexcept;

    /** Soma o efeito em l/r. duckSource: nivel de referencia da voz (mono), pode ser nullptr. */
    void process (float* l, float* r, int n, const Settings&, float gain, const float* duckSource) noexcept;

private:
    struct Line
    {
        std::vector<float> buf;
        int size = 0, pos = 0;
        float lenTarget = 0.0f, len = 0.0f;   // em amostras (suavizado)
        // allpass interno
        std::vector<float> ap;
        int apSize = 0, apPos = 0, apLen = 1;
        // filtros
        float lp = 0.0f, hp = 0.0f;
        // modulacao (ruido interpolado)
        float modA = 0.0f, modB = 0.0f, modPhase = 0.0f;
        uint32_t rng = 1;
    };

    void configure (const Settings&) noexcept;
    float readHermite (const Line&, float delay) const noexcept;
    float shimmerProcess (float x, float ratio) noexcept;

    double sr = 48000.0;
    std::array<Line, kLines> lines;
    std::array<float, kLines> outSignL {}, outSignR {}, inSign {};

    // pre-difusao (Bloom/Cloud): 4 allpass longos em serie
    struct Ap { std::vector<float> buf; int size = 0, pos = 0, len = 1; float g = 0.0f; };
    std::array<Ap, 4> pre;

    // shimmer: deslocador de pitch por duas cabecas com crossfade
    std::vector<float> shBuf;
    int shSize = 0, shPos = 0;
    float shPhase = 0.0f;

    // estado de controle
    int cfgMode = -1;
    float cfgTime = -1.0f, cfgDensity = -1.0f;
    float mixMatrix = 1.0f, apGain = 0.5f, shimmerAmount = 0.0f, preGain = 0.0f, darkMul = 1.0f, modMulMs = 1.0f;
    size_t clearLine = 0, clearPos = 0;
    float duckEnv = 0.0f, duckGain = 1.0f;
};
} // namespace voc::dsp
