#include "Vocoder.h"
#include <algorithm>
#include <cmath>

namespace voc::dsp
{
namespace
{
    constexpr float kTwoPi = 6.28318530718f;
    // Calibracao de nivel (saida ~ nivel da voz com carrier na mesma nota). Ver VocoderTests.
    constexpr float kBandNorm   = 0.97f;
    constexpr float kSmoothNorm = 1.80f; // bandas largas se sobrepoem mais (compensa)
    constexpr float kTalkNorm   = 0.49f;

    inline float follow (float env, float x, float att, float rel) noexcept
    {
        return env + (x - env) * (x > env ? att : rel);
    }
    inline float coeffMs (double sr, float ms) noexcept
    {
        return 1.0f - std::exp (-1.0f / (std::max (0.05f, ms) * 0.001f * (float) sr));
    }
}

//==============================================================================
float Vocoder::levinson (const float* R, int order, float* k) noexcept
{
    float a[kMaxOrder + 1] {}, tmp[kMaxOrder + 1] {};
    a[0] = 1.0f;
    float err = R[0];
    if (err <= 0.0f) return 0.0f;

    for (int i = 1; i <= order; ++i)
    {
        double acc = R[i];
        for (int j = 1; j < i; ++j) acc += (double) a[j] * R[i - j];
        float ki = (float) (-acc / err);
        ki = std::clamp (ki, -0.9995f, 0.9995f);
        k[i] = ki;
        for (int j = 1; j < i; ++j) tmp[j] = a[j] + ki * a[i - j];
        for (int j = 1; j < i; ++j) a[j] = tmp[j];
        a[i] = ki;
        err *= (1.0f - ki * ki);
        if (err <= 0.0f) return 0.0f;
    }
    return err;
}

float Vocoder::latticeSynth (float x, const float* k, int order, float* state) noexcept
{
    float f = x;
    for (int m = order; m >= 1; --m)
    {
        f -= k[m] * state[m - 1];
        state[m] = state[m - 1] + k[m] * f;
    }
    state[0] = f;
    return f;
}

//==============================================================================
void Vocoder::prepare (double sampleRate)
{
    sr = sampleRate;

    frameLen = std::clamp ((int) std::lround (0.02 * sr), 256, kMaxFrame);
    lpcOrder = std::clamp ((int) std::lround (sr / 2000.0), 12, kMaxOrder);
    hop = 64 * std::max (1, (int) std::lround (sr / 48000.0));

    // Historico: quadro mais longo (formant +12 le 2x) + folga
    int size = 1;
    while (size < frameLen * 2 + 256) size <<= 1;
    history.assign ((size_t) size, 0.0f);
    historyMask = size - 1;
    frame.assign ((size_t) frameLen, 0.0f);
    window.resize ((size_t) frameLen);
    windowEnergy = 0.0f;
    for (int i = 0; i < frameLen; ++i)
    {
        const float w = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / (float) (frameLen - 1));
        window[(size_t) i] = w;
        windowEnergy += w * w;
    }
    for (int k = 0; k <= kMaxOrder; ++k)
    {
        const float x = kTwoPi * 50.0f * (float) k / (float) sr; // expansao de banda (~50 Hz)
        lagWindow[k] = std::exp (-0.5f * x * x);
    }

    sibDetect.setHighPass (sr, 4500.0, 0.707);
    sibPass1.setHighPass (sr, 2500.0, 0.541);
    sibPass2.setHighPass (sr, 2500.0, 1.307);

    numBandsCfg = 0; // forca reconfiguracao
    reset();
}

void Vocoder::reset() noexcept
{
    for (int b = 0; b < kMaxBands; ++b)
    {
        modF1[(size_t) b].reset(); modF2[(size_t) b].reset();
        for (int ch = 0; ch < 2; ++ch) { carF1[ch][(size_t) b].reset(); carF2[ch][(size_t) b].reset(); carEnv[ch][(size_t) b] = 0.0f; }
        modEnv[(size_t) b] = 0.0f;
    }
    std::fill (history.begin(), history.end(), 0.0f);
    histPos = -1;
    hopCounter = 0;
    for (int k = 0; k <= kMaxOrder; ++k) kCur[k] = kTarget[k] = kStep[k] = 0.0f;
    gCur = gTarget = gStep = 0.0f;
    for (auto& st : lattice) std::fill (std::begin (st), std::end (st), 0.0f);
    carPrev[0] = carPrev[1] = carRms[0] = carRms[1] = deemph[0] = deemph[1] = 0.0f;
    sibDetect.reset(); sibPass1.reset(); sibPass2.reset();
    envAll = envHi = sibGain = globalEnv = 0.0f;
    dynGain = 1.0f;
}

void Vocoder::configureBands (Style st, int bands) noexcept
{
    styleCfg = st;
    numBandsCfg = std::clamp (bands, 8, kMaxBands);
    const float fmin = 90.0f;
    const float fmax = std::min (11000.0f, 0.42f * (float) sr);
    bandSpacing = std::pow (fmax / fmin, 1.0f / (float) (numBandsCfg - 1));
    const float qMul = st == Style::Bright ? 1.6f : st == Style::Smooth ? 0.6f : 1.0f;
    // Duas secoes identicas em cascata estreitam a banda (~0.64x): compensa no Q
    const float q = std::sqrt (bandSpacing) / (bandSpacing - 1.0f) * qMul * 0.64f;

    for (int b = 0; b < numBandsCfg; ++b)
    {
        const float fc = fmin * std::pow (bandSpacing, (float) b);
        centre[(size_t) b] = fc;
        modF1[(size_t) b].setBandPass (sr, fc, q);
        modF2[(size_t) b] = modF1[(size_t) b];
        for (int ch = 0; ch < 2; ++ch)
        {
            carF1[ch][(size_t) b] = modF1[(size_t) b];
            carF2[ch][(size_t) b] = modF1[(size_t) b];
        }
    }
    for (int b = 0; b < kMaxBands; ++b)
    {
        modF1[(size_t) b].reset(); modF2[(size_t) b].reset();
        for (int ch = 0; ch < 2; ++ch) { carF1[ch][(size_t) b].reset(); carF2[ch][(size_t) b].reset(); }
    }
    lastEmphasis = -1.0f;
}

//==============================================================================
void Vocoder::process (const float* mod, const float* carL, const float* carR, const float* voiced,
                       float* outL, float* outR, int n, const Settings& s) noexcept
{
    if (s.style != Style::TalkBox && (s.style != styleCfg || std::clamp (s.bands, 8, kMaxBands) != numBandsCfg))
        configureBands (s.style, s.bands);
    if (s.style == Style::TalkBox) styleCfg = Style::TalkBox;

    if (s.style == Style::TalkBox)
        processTalkBox (mod, carL, carR, outL, outR, n, s);
    else
        processBands (mod, carL, carR, outL, outR, n, s);

    // ---- Dinamica global + sibilancia
    float dynTarget = 1.0f;
    if (std::abs (s.dynamics - 1.0f) > 1.0e-3f)
        dynTarget = std::clamp (std::pow (std::max (globalEnv, 1.0e-5f) / 0.05f, s.dynamics - 1.0f), 0.0f, 4.0f);
    const float dynStep = (dynTarget - dynGain) / (float) n;

    const float att1 = coeffMs (sr, 1.0f), rel30 = coeffMs (sr, 30.0f);
    const float gAtt = coeffMs (sr, 5.0f), gRel = coeffMs (sr, 80.0f);
    const float sAtt = coeffMs (sr, 2.0f), sRel = coeffMs (sr, 40.0f);

    for (int i = 0; i < n; ++i)
    {
        const float m = mod[i];
        const float a = std::abs (m);
        envAll = follow (envAll, a, att1, rel30);
        envHi  = follow (envHi, std::abs (sibDetect.process (m)), att1, rel30);
        globalEnv = follow (globalEnv, a, gAtt, gRel);

        const float unvoiced = voiced != nullptr ? 1.0f - voiced[i] : 1.0f;
        const float target = (envHi > 0.3f * envAll && envAll > 3.0e-4f) ? unvoiced : 0.0f;
        sibGain = follow (sibGain, target, sAtt, sRel);

        dynGain += dynStep;
        const float duck = s.sibilanceExclusive ? 1.0f - sibGain : 1.0f;
        const float pass = sibPass2.process (sibPass1.process (m)) * sibGain * s.sibilance * 2.0f;
        outL[i] = outL[i] * dynGain * duck + pass;
        outR[i] = outR[i] * dynGain * duck + pass;
    }
}

void Vocoder::processBands (const float* mod, const float* carL, const float* carR,
                            float* outL, float* outR, int n, const Settings& s) noexcept
{
    const int N = numBandsCfg;

    if (std::abs (s.emphasis - lastEmphasis) > 1.0e-4f)
    {
        lastEmphasis = s.emphasis;
        const float tiltDb = s.emphasis * 12.0f + (styleCfg == Style::Bright ? 4.0f : 0.0f);
        for (int b = 0; b < N; ++b)
            bandGain[(size_t) b] = kBandNorm * (styleCfg == Style::Smooth ? kSmoothNorm : 1.0f)
                                 * ((b & 1) ? -1.0f : 1.0f) // polaridade alternada: evita cancelamento de fase entre bandas vizinhas
                                 * std::pow (10.0f, tiltDb * (float) b / (float) (N - 1) / 20.0f);
    }

    const float envMul = styleCfg == Style::Smooth ? 2.0f : 1.0f;
    const float att = coeffMs (sr, s.attackMs * envMul), rel = coeffMs (sr, s.releaseMs * envMul);
    const float shift = std::log (std::max (0.1f, s.formantRatio)) / std::log (bandSpacing);

    // Suavizacao entre bandas: nas bandas graves, mais estreitas que o espacamento entre
    // harmonicos da voz, o envelope teria "buracos" entre os harmonicos e as notas do
    // carrier que caem ali sumiriam. Usa o maximo numa janela de +-f0/2 Hz.
    for (int b = 0; b < N; ++b)
    {
        int hw = 0;
        if (s.voiceHz > 40.0f)
        {
            const float fc = centre[(size_t) b];
            hw = (int) std::floor (std::log ((fc + 0.5f * s.voiceHz) / fc) / std::log (bandSpacing));
        }
        smoothHalfWidth[(size_t) b] = std::clamp (hw, 0, 6);
    }

    // Mapeamento do formant: banda de saida b le o envelope da banda b - shift
    int   srcIdx[kMaxBands];
    float srcFrac[kMaxBands], srcGain[kMaxBands];
    for (int b = 0; b < N; ++b)
    {
        const float src = (float) b - shift;
        float g = 1.0f;
        float c = src;
        if (src < 0.0f)               { g = std::max (0.0f, 1.0f + src); c = 0.0f; }
        else if (src > (float) (N - 1)) { g = std::max (0.0f, (float) N - src); c = (float) (N - 1); }
        int i0 = std::min ((int) c, N - 2);
        srcIdx[b] = i0;
        srcFrac[b] = c - (float) i0;
        srcGain[b] = g * bandGain[(size_t) b];
    }

    for (int i = 0; i < n; ++i)
    {
        const float m = mod[i];
        for (int b = 0; b < N; ++b)
        {
            const float y = modF2[(size_t) b].process (modF1[(size_t) b].process (m));
            modEnv[(size_t) b] = follow (modEnv[(size_t) b], std::abs (y), att, rel);
        }

        float env[kMaxBands];
        for (int b = 0; b < N; ++b)
        {
            const int hw = smoothHalfWidth[(size_t) b];
            float e = modEnv[(size_t) b];
            for (int k = 1; k <= hw; ++k)
            {
                if (b - k >= 0) e = std::max (e, modEnv[(size_t) (b - k)]);
                if (b + k < N)  e = std::max (e, modEnv[(size_t) (b + k)]);
            }
            env[b] = e;
        }

        float l = 0.0f, r = 0.0f;
        const float cl = carL[i], cr = carR[i];
        for (int b = 0; b < N; ++b)
        {
            const int j = srcIdx[b];
            const float me = (env[j] + (env[j + 1] - env[j]) * srcFrac[b]) * srcGain[b];

            const float yl = carF2[0][(size_t) b].process (carF1[0][(size_t) b].process (cl));
            const float yr = carF2[1][(size_t) b].process (carF1[1][(size_t) b].process (cr));
            float& el = carEnv[0][(size_t) b];
            float& er = carEnv[1][(size_t) b];
            // mesmo detector da voz: a razao voz/carrier nao depende do "crest factor" da banda
            el = follow (el, std::abs (yl), att, rel);
            er = follow (er, std::abs (yr), att, rel);
            l += yl * me / (el + 1.0e-4f);
            r += yr * me / (er + 1.0e-4f);
        }
        outL[i] = l;
        outR[i] = r;
    }
}

//==============================================================================
void Vocoder::analyseLpc (float formantRatio) noexcept
{
    const int N = frameLen;
    const double step = std::clamp ((double) formantRatio, 0.5, 2.0);
    const double end = (double) histPos;

    float prev = 0.0f;
    for (int i = 0; i < N; ++i)
    {
        const double idx = end - (double) (N - 1 - i) * step;
        const auto i0 = (int64_t) std::floor (idx);
        const float fr = (float) (idx - (double) i0);
        const float a = history[(size_t) (i0 & historyMask)];
        const float b = history[(size_t) ((i0 + 1) & historyMask)];
        const float x = a + (b - a) * fr;
        frame[(size_t) i] = (x - 0.9f * prev) * window[(size_t) i]; // pre-enfase
        prev = x;
    }

    float R[kMaxOrder + 1];
    const int p = lpcOrder;
    for (int k = 0; k <= p; ++k)
    {
        double acc = 0.0;
        for (int i = 0; i + k < N; ++i) acc += (double) frame[(size_t) i] * frame[(size_t) (i + k)];
        R[k] = (float) acc * lagWindow[k];
    }

    float kNew[kMaxOrder + 1] {};
    float err = 0.0f;
    if (R[0] > 1.0e-9f)
    {
        R[0] = R[0] * 1.0001f + 1.0e-10f; // correcao de ruido branco (estabilidade)
        err = levinson (R, p, kNew);
    }
    const float gNew = err > 0.0f ? std::sqrt (err / windowEnergy) : 0.0f;
    if (err <= 0.0f)
        std::fill (std::begin (kNew), std::end (kNew), 0.0f);

    const float inv = 1.0f / (float) hop;
    for (int k = 1; k <= p; ++k)
    {
        kTarget[k] = kNew[k];
        kStep[k] = (kTarget[k] - kCur[k]) * inv;
    }
    gTarget = gNew;
    gStep = (gTarget - gCur) * inv;
}

void Vocoder::processTalkBox (const float* mod, const float* carL, const float* carR,
                              float* outL, float* outR, int n, const Settings& s) noexcept
{
    const int p = lpcOrder;
    const float rmsC = coeffMs (sr, 10.0f);
    const float* car[2] { carL, carR };
    float* out[2] { outL, outR };

    for (int i = 0; i < n; ++i)
    {
        ++histPos;
        history[(size_t) (histPos & historyMask)] = mod[i];

        if (--hopCounter <= 0)
        {
            analyseLpc (s.formantRatio);
            hopCounter = hop;
        }
        for (int k = 1; k <= p; ++k) kCur[k] += kStep[k];
        gCur = std::max (0.0f, gCur + gStep);
        if (hopCounter == 1) // fim da interpolacao: evita deriva numerica
        {
            for (int k = 1; k <= p; ++k) kCur[k] = kTarget[k];
            gCur = gTarget;
        }

        for (int ch = 0; ch < 2; ++ch)
        {
            const float c = car[ch][i];
            const float pe = c - 0.95f * carPrev[ch]; // carrier "branqueado"
            carPrev[ch] = c;
            carRms[ch] += (pe * pe - carRms[ch]) * rmsC;
            const float exc = pe / std::sqrt (carRms[ch] + 1.0e-8f);
            const float y = latticeSynth (exc * gCur, kCur, p, lattice[ch]);
            deemph[ch] = y + 0.9f * deemph[ch];
            out[ch][i] = deemph[ch] * kTalkNorm;
        }
    }
}
} // namespace voc::dsp
