#include "Orbit.h"
#include <algorithm>
#include <cmath>

namespace voc::dsp
{
namespace
{
    constexpr float kPi = 3.14159265358979f;

    // razoes de comprimento das linhas (espalhadas, sem divisores comuns) para os modos de reverb
    constexpr float kHallRatio[Orbit::kLines] { 1.000f, 0.913f, 0.837f, 0.771f, 0.703f, 0.649f, 0.593f, 0.541f,
                                                0.497f, 0.449f, 0.409f, 0.367f, 0.331f, 0.293f, 0.261f, 0.229f };
    // difusores internos (ms) e pre-difusores (ms)
    constexpr float kApMs[Orbit::kLines] { 3.1f, 4.3f, 5.9f, 7.7f, 9.1f, 11.3f, 13.7f, 15.1f,
                                           17.3f, 19.9f, 6.7f, 8.3f, 10.7f, 12.1f, 14.3f, 16.9f };
    constexpr float kPreMs[4] { 47.0f, 73.0f, 109.0f, 157.0f };

    inline float onePole (double sr, float hz) noexcept
    {
        return 1.0f - std::exp (-2.0f * kPi * std::clamp (hz, 5.0f, 0.45f * (float) sr) / (float) sr);
    }

    inline float softLimit (float x) noexcept
    {
        // transparente ate |x| = 1; acima comprime suavemente (seguranca com feedback alto)
        const float a = std::abs (x);
        if (a <= 1.0f) return x;
        const float e = a - 1.0f;
        return std::copysign (1.0f + e / (1.0f + e), x);
    }

    inline float nextNoise (uint32_t& s) noexcept
    {
        s = s * 1664525u + 1013904223u;
        return (float) (s >> 8) / 8388608.0f - 1.0f;   // -1..1
    }
}

void Orbit::prepare (double sampleRate)
{
    sr = sampleRate;
    const int lineSize = (int) (kMaxTimeSeconds * sr + 0.012 * sr) + 16;
    const int apSize = (int) (0.03 * sr) + 4;
    for (int k = 0; k < kLines; ++k)
    {
        auto& ln = lines[(size_t) k];
        ln.buf.assign ((size_t) lineSize, 0.0f);
        ln.size = lineSize;
        ln.ap.assign ((size_t) apSize, 0.0f);
        ln.apSize = apSize;
        ln.rng = 0x9E3779B9u * (uint32_t) (k + 1);
        // saidas: grupos com sinais diferentes em L e R (descorrelacao)
        outSignL[(size_t) k] = (k & 1) ? -1.0f : 1.0f;
        outSignR[(size_t) k] = (k & 2) ? -1.0f : 1.0f;
        inSign[(size_t) k] = (k & 4) ? -1.0f : 1.0f;
    }
    for (int i = 0; i < 4; ++i)
    {
        pre[(size_t) i].size = (int) (0.2 * sr) + 4;
        pre[(size_t) i].buf.assign ((size_t) pre[(size_t) i].size, 0.0f);
    }
    shSize = (int) (0.12 * sr) + 4;
    shBuf.assign ((size_t) shSize, 0.0f);
    cfgMode = -1;
    reset();
}

void Orbit::reset() noexcept
{
    for (auto& ln : lines)
    {
        std::fill (ln.buf.begin(), ln.buf.end(), 0.0f);
        std::fill (ln.ap.begin(), ln.ap.end(), 0.0f);
        ln.pos = ln.apPos = 0;
        ln.lp = ln.hp = 0.0f;
        ln.modA = ln.modB = ln.modPhase = 0.0f;
        ln.len = ln.lenTarget;
    }
    for (auto& a : pre) { std::fill (a.buf.begin(), a.buf.end(), 0.0f); a.pos = 0; }
    std::fill (shBuf.begin(), shBuf.end(), 0.0f);
    shPos = 0; shPhase = 0.0f;
    duckEnv = 0.0f; duckGain = 1.0f;
    // a limpeza gradual recomeca: a posicao antiga pode nao caber nas linhas (ex.: 96 kHz -> 44,1 kHz)
    clearLine = clearPos = 0;
}

bool Orbit::clearStep (int maxSamples) noexcept
{
    int budget = maxSamples;
    while (clearLine < (size_t) kLines && budget > 0)
    {
        auto& b = lines[clearLine].buf;
        const size_t count = std::min ((size_t) budget, b.size() - clearPos);
        std::fill (b.begin() + (std::ptrdiff_t) clearPos, b.begin() + (std::ptrdiff_t) (clearPos + count), 0.0f);
        clearPos += count; budget -= (int) count;
        if (clearPos >= b.size()) { clearPos = 0; ++clearLine; }
    }
    if (clearLine < (size_t) kLines) return false;
    // linhas limpas: zera o resto (pequeno) e recomeca
    for (auto& ln : lines)
    {
        std::fill (ln.ap.begin(), ln.ap.end(), 0.0f);
        ln.pos = ln.apPos = 0; ln.lp = ln.hp = 0.0f; ln.len = ln.lenTarget;
    }
    for (auto& a : pre) { std::fill (a.buf.begin(), a.buf.end(), 0.0f); a.pos = 0; }
    std::fill (shBuf.begin(), shBuf.end(), 0.0f);
    shPos = 0; shPhase = 0.0f; duckEnv = 0.0f; duckGain = 1.0f;
    clearLine = 0;
    return true;
}

void Orbit::configure (const Settings& s) noexcept
{
    const int mode = std::clamp (s.mode, 0, NumModes - 1);
    const float T = std::clamp (s.timeSeconds, 0.02f, (float) kMaxTimeSeconds);
    const float dens = std::clamp (s.density, 0.0f, 1.0f);
    const bool first = cfgMode < 0;

    for (int k = 0; k < kLines; ++k)
    {
        auto& ln = lines[(size_t) k];
        float ratio;
        if (mode == WideEcho)
        {
            // 8 linhas no tempo (L) e 8 em 3/4 (R), levemente espalhadas: eco largo e ritmico
            const float spread = 1.0f + 0.0016f * (float) (k & 7);
            ratio = (k < 8 ? 1.0f : 0.75f) * spread;
            outSignL[(size_t) k] = k < 8 ? 1.0f : 0.0f;
            outSignR[(size_t) k] = k < 8 ? 0.0f : 1.0f;
        }
        else
        {
            ratio = kHallRatio[k];
            outSignL[(size_t) k] = (k & 1) ? -1.0f : 1.0f;
            outSignR[(size_t) k] = (k & 2) ? -1.0f : 1.0f;
        }
        ln.lenTarget = std::max (8.0f, T * ratio * (float) sr);
        if (first) ln.len = ln.lenTarget;
        ln.apLen = std::clamp ((int) (kApMs[k] * 0.001f * (0.4f + 0.6f * dens) * (float) sr), 1, ln.apSize - 2);
    }

    switch (mode)
    {
        case WideEcho:  mixMatrix = 0.12f; apGain = 0.35f * dens;         preGain = 0.0f;               shimmerAmount = 0.0f;  darkMul = 1.0f;  modMulMs = 1.0f; break;
        case DenseHall: mixMatrix = 1.0f;  apGain = 0.3f + 0.4f * dens;   preGain = 0.0f;               shimmerAmount = 0.0f;  darkMul = 1.0f;  modMulMs = 2.0f; break;
        case Bloom:     mixMatrix = 1.0f;  apGain = 0.3f + 0.4f * dens;   preGain = 0.45f + 0.25f * dens; shimmerAmount = 0.0f; darkMul = 1.0f; modMulMs = 3.0f; break;
        case Shimmer:   mixMatrix = 1.0f;  apGain = 0.3f + 0.35f * dens;  preGain = 0.0f;               shimmerAmount = 0.4f;  darkMul = 1.0f;  modMulMs = 2.0f; break;
        case DarkTail:  mixMatrix = 1.0f;  apGain = 0.35f + 0.35f * dens; preGain = 0.0f;               shimmerAmount = 0.0f;  darkMul = 0.35f; modMulMs = 2.5f; break;
        default:        mixMatrix = 1.0f;  apGain = 0.45f + 0.3f * dens;  preGain = 0.55f + 0.2f * dens; shimmerAmount = 0.0f; darkMul = 0.8f; modMulMs = 6.0f; break; // Cloud
    }
    for (int i = 0; i < 4; ++i)
    {
        pre[(size_t) i].len = std::clamp ((int) (kPreMs[i] * 0.001f * (0.5f + 0.5f * dens) * (float) sr), 1, pre[(size_t) i].size - 2);
        pre[(size_t) i].g = preGain;
    }
    cfgMode = mode; cfgTime = T; cfgDensity = dens;
}

float Orbit::readHermite (const Line& ln, float delay) const noexcept
{
    float rp = (float) ln.pos - delay;
    while (rp < 0.0f) rp += (float) ln.size;
    const int i1 = (int) rp;
    const float f = rp - (float) i1;
    auto at = [&ln] (int i) { i %= ln.size; if (i < 0) i += ln.size; return ln.buf[(size_t) i]; };
    const float y0 = at (i1 - 1), y1 = at (i1), y2 = at (i1 + 1), y3 = at (i1 + 2);
    // interpolacao de Hermite (4 pontos): preserva os agudos em leituras moduladas
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + y1;
}

float Orbit::shimmerProcess (float x, float ratio) noexcept
{
    // deslocador de pitch "fita rotativa": duas cabecas defasadas com crossfade senoidal
    shBuf[(size_t) shPos] = x;
    const float win = 0.05f * (float) sr;
    shPhase += (ratio - 1.0f) / win;
    if (shPhase >= 1.0f) shPhase -= 1.0f;
    float out = 0.0f;
    for (int h = 0; h < 2; ++h)
    {
        float ph = shPhase + 0.5f * (float) h;
        if (ph >= 1.0f) ph -= 1.0f;
        const float d = 2.0f + (1.0f - ph) * win;
        float rp = (float) shPos - d;
        while (rp < 0.0f) rp += (float) shSize;
        const int i0 = (int) rp % shSize;
        const float f = rp - std::floor (rp);
        const float a = shBuf[(size_t) i0], b = shBuf[(size_t) ((i0 + 1) % shSize)];
        const float w = std::sin (kPi * ph);
        out += (a + (b - a) * f) * w * w;
    }
    shPos = (shPos + 1) % shSize;
    return out;
}

void Orbit::process (float* l, float* r, int n, const Settings& s, float gain, const float* duckSource) noexcept
{
    if (s.mode != cfgMode || std::abs (s.timeSeconds - cfgTime) > 1.0e-5f || std::abs (s.density - cfgDensity) > 1.0e-5f)
        configure (s);

    const bool freeze = s.freeze;
    const float fb = std::clamp (s.feedback, 0.0f, 0.985f);
    const float T = std::max (1.0f, cfgTime * (float) sr);
    float g[kLines];
    for (int k = 0; k < kLines; ++k)
        g[k] = freeze ? 1.0f : std::pow (fb, lines[(size_t) k].lenTarget / T);   // decaimento igual em todas as linhas

    const float cLp = onePole (sr, s.highCutHz * darkMul);
    const float cHp = onePole (sr, s.lowCutHz);
    const float modRate = std::clamp (s.modRateHz, 0.01f, 10.0f) / (float) sr;
    const float modSamples = std::clamp (s.modDepth, 0.0f, 1.0f) * modMulMs * 0.001f * (float) sr;
    const float m = mixMatrix * 2.0f / (float) kLines;
    const float inScale = freeze ? 0.0f : 0.25f;   // 1/sqrt(16)
    const float outScale = 0.25f;
    const float width = std::clamp (s.width, 0.0f, 1.0f);
    const float duckAtt = 1.0f - std::exp (-1.0f / (0.01f * (float) sr));
    const float duckRel = 1.0f - std::exp (-1.0f / (0.25f * (float) sr));
    const float duckSmooth = 1.0f - std::exp (-1.0f / (0.03f * (float) sr));
    const float lenSmooth = 1.0f - std::exp (-1.0f / (0.08f * (float) sr));

    for (int i = 0; i < n; ++i)
    {
        // ducking: o efeito abaixa enquanto a voz soa e volta nas pausas
        if (duckSource != nullptr && s.duck > 0.0f)
        {
            const float a = std::abs (duckSource[i]);
            duckEnv += (a - duckEnv) * (a > duckEnv ? duckAtt : duckRel);
        }
        else duckEnv = 0.0f;
        const float duckTarget = 1.0f - std::clamp (s.duck, 0.0f, 1.0f) * std::min (1.0f, duckEnv * 10.0f) * 0.9f;
        duckGain += (duckTarget - duckGain) * duckSmooth;

        // entrada (mid/side): a pre-difusao espalha so o mid
        float mid = 0.5f * (l[i] + r[i]);
        const float side = 0.5f * (l[i] - r[i]);
        if (preGain > 0.0f)
            for (auto& a : pre)
            {
                int rd = a.pos - a.len; if (rd < 0) rd += a.size;
                const float v = a.buf[(size_t) rd];
                const float y = -a.g * mid + v;
                a.buf[(size_t) a.pos] = mid + a.g * y;
                if (++a.pos >= a.size) a.pos = 0;
                mid = y;
            }
        const float inL = (mid + side) * inScale, inR = (mid - side) * inScale;

        float o[kLines], sum = 0.0f;
        for (int k = 0; k < kLines; ++k)
        {
            auto& ln = lines[(size_t) k];
            ln.len += (ln.lenTarget - ln.len) * lenSmooth;
            ln.modPhase += modRate;
            if (ln.modPhase >= 1.0f) { ln.modPhase -= 1.0f; ln.modA = ln.modB; ln.modB = nextNoise (ln.rng); }
            const float t = ln.modPhase * ln.modPhase * (3.0f - 2.0f * ln.modPhase);
            const float d = std::max (4.0f, ln.len + modSamples * (ln.modA + (ln.modB - ln.modA) * t));
            float y = readHermite (ln, d);

            // difusor allpass interno
            if (apGain > 0.0f)
            {
                int rd = ln.apPos - ln.apLen; if (rd < 0) rd += ln.apSize;
                const float v = ln.ap[(size_t) rd];
                const float ya = -apGain * y + v;
                ln.ap[(size_t) ln.apPos] = y + apGain * ya;
                if (++ln.apPos >= ln.apSize) ln.apPos = 0;
                y = ya;
            }
            if (! freeze)
            {
                ln.lp += cLp * (y - ln.lp);
                ln.hp += cHp * (ln.lp - ln.hp);
                y = ln.lp - ln.hp;
            }
            o[k] = y * g[k];
            sum += o[k];
        }

        const float sh = shimmerAmount > 0.0f && ! freeze ? shimmerProcess (sum * (1.0f / (float) kLines), 2.0f) : 0.0f;

        float outL = 0.0f, outR = 0.0f;
        for (int k = 0; k < kLines; ++k)
        {
            auto& ln = lines[(size_t) k];
            float v = o[k] - m * sum;                          // mistura identidade <-> Householder
            if (shimmerAmount > 0.0f)
                v = (1.0f - shimmerAmount) * v + shimmerAmount * sh * inSign[(size_t) k] * 2.0f;
            const float in = (cfgMode == WideEcho ? (k < 8 ? inL : inR) : ((k & 1) ? inR : inL) * inSign[(size_t) k]);
            ln.buf[(size_t) ln.pos] = softLimit (v + in);
            if (++ln.pos >= ln.size) ln.pos = 0;
            outL += o[k] * outSignL[(size_t) k];
            outR += o[k] * outSignR[(size_t) k];
        }
        outL *= outScale; outR *= outScale;
        const float om = 0.5f * (outL + outR), os = 0.5f * (outL - outR) * width;
        const float gg = gain * duckGain;
        l[i] += (om + os) * gg;
        r[i] += (om - os) * gg;
    }
}
} // namespace voc::dsp
