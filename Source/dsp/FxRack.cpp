#include "FxRack.h"
#include <algorithm>
#include <cmath>

namespace voc::dsp
{
namespace
{
    constexpr float kPi = 3.14159265358979f;
    int nextPow2 (int v) { int p = 1; while (p < v) p <<= 1; return p; }
    inline float onePoleCoef (double sr, float hz) noexcept
    {
        return 1.0f - std::exp (-2.0f * kPi * std::min (hz, 0.45f * (float) sr) / (float) sr);
    }

    // Reverb: tamanhos base das 8 linhas (ms) e dos difusores (ms)
    constexpr float kLineMs[8] { 29.7f, 37.1f, 41.1f, 43.7f, 53.9f, 59.3f, 67.1f, 73.3f };
    constexpr float kDiffMs[4] { 4.77f, 3.59f, 12.73f, 9.31f };
    constexpr float kTypeScale[3] { 0.45f, 0.7f, 1.3f };  // Room, Plate, Hall
    constexpr float kTypeDiff[3]  { 0.6f, 0.75f, 0.7f };
    constexpr float kSignL[8] { 1, -1, 1, -1, 1, -1, 1, -1 };
    constexpr float kSignR[8] { 1, 1, -1, -1, 1, 1, -1, -1 };
}

float FxRack::readFrac (const std::vector<float>& buf, int mask, int64_t write, float d) noexcept
{
    const double pos = (double) write - (double) d;
    const auto i0 = (int64_t) std::floor (pos);
    const float fr = (float) (pos - (double) i0);
    const float a = buf[(size_t) (i0 & mask)];
    const float b = buf[(size_t) ((i0 + 1) & mask)];
    return a + (b - a) * fr;
}

void FxRack::prepare (double sampleRate)
{
    sr = sampleRate;
    fadeInc = (float) (1.0 / (0.03 * sr)); // liga/desliga em 30 ms
    orbit.prepare (sr);
    eq.prepare (sr);

    const int chSize = nextPow2 ((int) (0.07 * sr) + 4);
    for (auto& b : chBuf) b.assign ((size_t) chSize, 0.0f);
    chMask = chSize - 1;

    const int dlSize = nextPow2 ((int) (kMaxDelaySeconds * sr) + 4);
    for (auto& b : dlBuf) b.assign ((size_t) dlSize, 0.0f);
    dlMask = dlSize - 1;

    const float maxScale = kTypeScale[2] * 1.5f;
    for (int i = 0; i < kLines; ++i)
    {
        const int sz = nextPow2 ((int) (kLineMs[i] * 0.001f * maxScale * sr) + 8);
        rvLine[i].assign ((size_t) sz, 0.0f);
        rvLineMask[i] = sz - 1;
    }
    for (int i = 0; i < kDiffusers; ++i)
    {
        const int sz = nextPow2 ((int) (kDiffMs[i] * 0.001f * 1.5f * sr) + 8);
        rvDiff[i].assign ((size_t) sz, 0.0f);
        rvDiffMask[i] = sz - 1;
        rvDiffLen[i] = std::max (1, (int) std::lround (kDiffMs[i] * 0.001 * sr));
    }
    const int preSize = nextPow2 ((int) (0.26 * sr) + 8);
    rvPre.assign ((size_t) preSize, 0.0f);
    rvPreMask = preSize - 1;
    rvCfgType = -1;

    limRelease = 1.0f - std::exp (-1.0f / (0.1f * (float) sr)); // release de 100 ms
    toneCfg = 0.0f;
    reset();
}

void FxRack::reset() noexcept
{
    fChorus = fDrive = fFilter = fDelay = fReverb = fOrbit = fEq = {};
    eq.reset();
    orbitClean = false;   // a memoria grande do ORBIT e limpa aos poucos (sem pico no audio thread)
    for (auto& b : chBuf) std::fill (b.begin(), b.end(), 0.0f);
    for (auto& b : dlBuf) std::fill (b.begin(), b.end(), 0.0f);
    for (auto& b : rvLine) std::fill (b.begin(), b.end(), 0.0f);
    for (auto& b : rvDiff) std::fill (b.begin(), b.end(), 0.0f);
    std::fill (rvPre.begin(), rvPre.end(), 0.0f);
    chPos = dlPos = rvPos = 0;
    chPhase = 0.0f; driftCount = 0;
    for (int c = 0; c < 2; ++c)
    {
        drift[c] = driftTarget[c] = 0.0f;
        driveLp[c] = crushHold[c] = dcX[c] = dcY[c] = 0.0f;
        svfIc1[c] = svfIc2[c] = 0.0f;
        dlLp[c] = dlHp[c] = 0.0f;
        toneLow[c].reset(); toneHigh[c].reset();
    }
    crushCount = 0.0f;
    dlTime = 0.0f;
    std::fill (std::begin (rvLp), std::end (rvLp), 0.0f);
    dlNeedsClear = rvNeedsClear = false;
    limGain = 1.0f;
}

bool FxRack::anyWetActive() const noexcept
{
    return fChorus.g > 0.0f || fDrive.g > 0.0f || fFilter.g > 0.0f || fDelay.g > 0.0f || fReverb.g > 0.0f || fOrbit.g > 0.0f || fEq.g > 0.0f;
}

void FxRack::processWet (float* l, float* r, int n, const Settings& s, float cutoffModOct, const float* duckSource) noexcept
{
    // EQ (desligado = nenhum calculo). O fade de 30 ms evita clique ao ligar/desligar.
    if (s.eq.eqOn || fEq.g > 0.0f)
    {
        if (fEq.g <= 0.0f) eq.reset();
        constexpr int kBlock = 64;
        float dl[kBlock], dr[kBlock];
        for (int start = 0; start < n; start += kBlock)
        {
            const int len = std::min (kBlock, n - start);
            float* bl = l + start; float* br = r + start;
            std::copy (bl, bl + len, dl);
            std::copy (br, br + len, dr);
            eq.process (bl, br, len, s.eq);
            for (int i = 0; i < len; ++i)
            {
                fEq.step (s.eq.eqOn, fadeInc);
                if (fEq.g >= 1.0f) continue;
                bl[i] = dl[i] + (bl[i] - dl[i]) * fEq.g;
                br[i] = dr[i] + (br[i] - dr[i]) * fEq.g;
            }
        }
    }

    if (s.chorusOn || fChorus.g > 0.0f) chorus (l, r, n, s);
    if (s.driveOn  || fDrive.g  > 0.0f) drive (l, r, n, s);
    if (s.filterOn || fFilter.g > 0.0f) filter (l, r, n, s, cutoffModOct);

    if (s.delayOn || fDelay.g > 0.0f) delay (l, r, n, s);
    else dlNeedsClear = true;
    if (s.reverbOn || fReverb.g > 0.0f) reverb (l, r, n, s);
    else rvNeedsClear = true;

    // ORBIT (desligado = nenhum calculo: o som dos outros efeitos fica identico)
    if (s.orbitOn || fOrbit.g > 0.0f)
    {
        if (! orbitClean && fOrbit.g <= 0.0f)
            while (! orbit.clearStep (1 << 20)) {}      // religado antes de terminar a limpeza
        orbitClean = false;
        const float g0 = fOrbit.g;
        fOrbit.g = std::clamp (g0 + (s.orbitOn ? 1.0f : -1.0f) * fadeInc * (float) n, 0.0f, 1.0f);
        const float mix = std::clamp (s.orbit.mix, 0.0f, 1.0f) * s.amount;
        orbit.process (l, r, n, s.orbit, mix * 0.5f * (g0 + fOrbit.g), duckSource);
    }
    else if (! orbitClean)
        orbitClean = orbit.clearStep (16384);           // limpa aos poucos, sem pico de CPU
}

//==============================================================================
void FxRack::chorus (float* l, float* r, int n, const Settings& s) noexcept
{
    const float ms = (float) sr * 0.001f;
    const float depth = std::clamp (s.chorusDepth, 0.0f, 1.0f);
    const float mix = std::clamp (s.chorusMix, 0.0f, 1.0f) * s.amount;
    const float phInc = s.chorusRate / (float) sr;

    for (int i = 0; i < n; ++i)
    {
        fChorus.step (s.chorusOn, fadeInc);
        const float mono = 0.5f * (l[i] + r[i]);
        chBuf[0][(size_t) (chPos & chMask)] = mono;
        chBuf[1][(size_t) (chPos & chMask)] = mono;

        chPhase += phInc; chPhase -= std::floor (chPhase);
        if (--driftCount <= 0)
        {
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            driftTarget[0] = (float) (rng & 0xFFFF) / 32768.0f - 1.0f;
            driftTarget[1] = (float) ((rng >> 16) & 0xFFFF) / 32768.0f - 1.0f;
            driftCount = (int) (0.15 * sr);
        }
        drift[0] += (driftTarget[0] - drift[0]) * 0.0002f;
        drift[1] += (driftTarget[1] - drift[1]) * 0.0002f;

        float wl = 0.0f, wr = 0.0f;
        const float s0 = std::sin (2.0f * kPi * chPhase);
        const float s1 = std::cos (2.0f * kPi * chPhase);
        switch (s.chorusMode)
        {
            case 0: // Doubler: duas copias com deriva lenta de tempo/pitch (dobra de gravacao)
                wl = readFrac (chBuf[0], chMask, chPos, (19.0f + drift[0] * depth * 4.0f) * ms);
                wr = readFrac (chBuf[1], chMask, chPos, (29.0f + drift[1] * depth * 4.0f) * ms);
                break;
            case 1: // Chorus: 2 vozes moduladas em quadratura
                wl = readFrac (chBuf[0], chMask, chPos, (12.0f + depth * 6.0f * s0) * ms);
                wr = readFrac (chBuf[1], chMask, chPos, (12.0f + depth * 6.0f * s1) * ms);
                break;
            default: // Wide: realce de lateral (some no mono)
            {
                const float a = readFrac (chBuf[0], chMask, chPos, (7.0f + depth * 1.5f * s0) * ms);
                const float b = readFrac (chBuf[1], chMask, chPos, (13.0f - depth * 1.5f * s0) * ms);
                const float side = (a - b) * (0.5f + depth);
                wl = side; wr = -side;
                break;
            }
        }
        const float g = mix * fChorus.g * 0.8f;
        l[i] += wl * g;
        r[i] += wr * g;
        ++chPos;
    }
}

void FxRack::drive (float* l, float* r, int n, const Settings& s) noexcept
{
    const float g = std::pow (10.0f, std::clamp (s.driveDb, 0.0f, 48.0f) / 20.0f);
    const float mix = std::clamp (s.driveMix, 0.0f, 1.0f) * s.amount;
    const float lpC = onePoleCoef (sr, 1000.0f * std::pow (20.0f, std::clamp (s.driveTone, 0.0f, 1.0f)));
    const float dcC = 1.0f - 2.0f * kPi * 20.0f / (float) sr;
    // Compensacao: sinal de ~-10 dBFS sai com nivel parecido
    const float ref = 0.3f;
    float comp = 1.0f;
    switch (s.driveType)
    {
        case 0: comp = ref / std::tanh (g * ref); break;
        case 1: comp = ref / (std::tanh (g * ref + 0.25f) - std::tanh (0.25f)); break;
        case 2: comp = ref / std::min (1.0f, g * ref); break;
        default: comp = 1.0f; break;
    }
    const float bits = 16.0f - std::clamp (s.driveDb, 0.0f, 36.0f) / 36.0f * 13.0f;
    const float levels = std::exp2 (bits - 1.0f);
    const float holdLen = 1.0f + std::clamp (s.driveDb, 0.0f, 36.0f) / 36.0f * 15.0f;

    float* io[2] { l, r };
    for (int i = 0; i < n; ++i)
    {
        fDrive.step (s.driveOn, fadeInc);
        const bool crushTick = (crushCount += 1.0f) >= holdLen;
        if (crushTick) crushCount -= holdLen;
        for (int c = 0; c < 2; ++c)
        {
            const float x = io[c][i];
            float y;
            switch (s.driveType)
            {
                case 0: y = std::tanh (g * x) * comp; break;
                case 1:
                {
                    const float t = std::tanh (g * x + 0.25f) - std::tanh (0.25f);
                    // bloqueio de DC (a assimetria gera DC)
                    const float d = t - dcX[c] + dcC * dcY[c];
                    dcX[c] = t; dcY[c] = d;
                    y = d * comp;
                    break;
                }
                case 2: y = std::clamp (g * x, -1.0f, 1.0f) * comp; break;
                default:
                    if (crushTick) crushHold[c] = std::round (x * levels) / levels;
                    y = crushHold[c];
                    break;
            }
            driveLp[c] += lpC * (y - driveLp[c]);
            io[c][i] = x + (driveLp[c] - x) * mix * fDrive.g;
        }
    }
}

void FxRack::filter (float* l, float* r, int n, const Settings& s, float modOct) noexcept
{
    const float fc = std::clamp (s.filterCutoff * std::exp2 (modOct), 20.0f, 0.45f * (float) sr);
    const float gTarget = std::tan (kPi * fc / (float) sr);
    const float gStep = (gTarget - svfG) / (float) n;
    const float k = 2.0f - 1.96f * std::clamp (s.filterResonance, 0.0f, 1.0f);
    const float amt = s.amount;

    float* io[2] { l, r };
    for (int i = 0; i < n; ++i)
    {
        fFilter.step (s.filterOn, fadeInc);
        svfG += gStep;
        const float a1 = 1.0f / (1.0f + svfG * (svfG + k));
        const float a2 = svfG * a1, a3 = svfG * a2;
        for (int c = 0; c < 2; ++c)
        {
            const float x = io[c][i];
            const float v3 = x - svfIc2[c];
            const float v1 = a1 * svfIc1[c] + a2 * v3;
            const float v2 = svfIc2[c] + a2 * svfIc1[c] + a3 * v3;
            svfIc1[c] = 2.0f * v1 - svfIc1[c];
            svfIc2[c] = 2.0f * v2 - svfIc2[c];
            const float y = s.filterType == 0 ? v2 : s.filterType == 1 ? x - k * v1 - v2 : v1 * k;
            io[c][i] = x + (y - x) * fFilter.g * amt;
        }
    }
    svfG = gTarget;
}

void FxRack::delay (float* l, float* r, int n, const Settings& s) noexcept
{
    if (dlNeedsClear && fDelay.g <= 0.0f)
    {
        for (auto& b : dlBuf) std::fill (b.begin(), b.end(), 0.0f);
        dlLp[0] = dlLp[1] = dlHp[0] = dlHp[1] = 0.0f;
    }
    dlNeedsClear = false;

    const float maxD = (float) (kMaxDelaySeconds * sr) - 4.0f;
    const float target = std::clamp (s.delaySeconds * (float) sr, 1.0f, maxD);
    if (dlTime <= 0.0f) dlTime = target;
    const float timeC = 1.0f - std::exp (-1.0f / (0.05f * (float) sr));
    const float fb = std::clamp (s.delayFeedback, 0.0f, 0.95f);
    const float lpC = onePoleCoef (sr, s.delayHighCut);
    const float hpC = onePoleCoef (sr, s.delayLowCut);
    const float mix = std::clamp (s.delayMix, 0.0f, 1.0f) * s.amount;

    for (int i = 0; i < n; ++i)
    {
        fDelay.step (s.delayOn, fadeInc);
        dlTime += (target - dlTime) * timeC;
        float o[2];
        for (int c = 0; c < 2; ++c)
        {
            float y = readFrac (dlBuf[c], dlMask, dlPos, dlTime);
            dlLp[c] += lpC * (y - dlLp[c]);           // corta agudos no retorno
            dlHp[c] += hpC * (dlLp[c] - dlHp[c]);     // corta graves no retorno
            o[c] = dlLp[c] - dlHp[c];
        }
        const float inL = s.delayOn ? l[i] : 0.0f, inR = s.delayOn ? r[i] : 0.0f;
        if (s.pingPong)
        {
            dlBuf[0][(size_t) (dlPos & dlMask)] = 0.5f * (inL + inR) + fb * o[1];
            dlBuf[1][(size_t) (dlPos & dlMask)] = fb * o[0];
        }
        else
        {
            dlBuf[0][(size_t) (dlPos & dlMask)] = inL + fb * o[0];
            dlBuf[1][(size_t) (dlPos & dlMask)] = inR + fb * o[1];
        }
        ++dlPos;
        const float g = mix * fDelay.g;
        l[i] += o[0] * g;
        r[i] += o[1] * g;
    }
}

void FxRack::configureReverb (int type, float size, float decay, float damping) noexcept
{
    type = std::clamp (type, 0, 2);
    const float scale = kTypeScale[type] * (0.5f + std::clamp (size, 0.0f, 1.0f));
    for (int i = 0; i < kLines; ++i)
    {
        rvLen[i] = std::clamp ((int) std::lround (kLineMs[i] * 0.001f * scale * sr), 8, rvLineMask[i] - 2);
        rvGain[i] = std::pow (10.0f, -3.0f * (float) rvLen[i] / (std::max (0.1f, decay) * (float) sr));
    }
    rvDiffG = kTypeDiff[type];
    const float cutoff = 20000.0f * std::pow (0.06f, std::clamp (damping, 0.0f, 1.0f)); // 20 kHz .. 1.2 kHz
    rvDamp = onePoleCoef (sr, cutoff);
    rvCfgType = type; rvCfgSize = size; rvCfgDecay = decay; rvCfgDamp = damping;
}

void FxRack::reverb (float* l, float* r, int n, const Settings& s) noexcept
{
    if (rvNeedsClear && fReverb.g <= 0.0f)
    {
        for (auto& b : rvLine) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& b : rvDiff) std::fill (b.begin(), b.end(), 0.0f);
        std::fill (rvPre.begin(), rvPre.end(), 0.0f);
        std::fill (std::begin (rvLp), std::end (rvLp), 0.0f);
    }
    rvNeedsClear = false;

    auto differs = [] (float a, float b) { return std::abs (a - b) > 1.0e-6f; };
    if (s.reverbType != rvCfgType || differs (s.reverbSize, rvCfgSize) || differs (s.reverbDecay, rvCfgDecay) || differs (s.reverbDamping, rvCfgDamp))
        configureReverb (s.reverbType, s.reverbSize, s.reverbDecay, s.reverbDamping);

    const int pre = std::clamp ((int) (s.reverbPreDelayMs * 0.001f * (float) sr), 0, rvPreMask - 2);
    const float mix = std::clamp (s.reverbMix, 0.0f, 1.0f) * s.amount;
    constexpr float kHouse = 2.0f / (float) kLines;

    for (int i = 0; i < n; ++i)
    {
        fReverb.step (s.reverbOn, fadeInc);
        const float in = s.reverbOn ? 0.5f * (l[i] + r[i]) : 0.0f;
        rvPre[(size_t) (rvPos & rvPreMask)] = in;
        float x = rvPre[(size_t) ((rvPos - pre) & rvPreMask)];

        // Difusores (all-pass de Schroeder)
        for (int d = 0; d < kDiffusers; ++d)
        {
            const float del = rvDiff[d][(size_t) ((rvPos - rvDiffLen[d]) & rvDiffMask[d])];
            const float y = -rvDiffG * x + del;
            rvDiff[d][(size_t) (rvPos & rvDiffMask[d])] = x + rvDiffG * y;
            x = y;
        }

        float o[kLines], sum = 0.0f, outL = 0.0f, outR = 0.0f;
        for (int k = 0; k < kLines; ++k)
        {
            o[k] = rvLine[k][(size_t) ((rvPos - rvLen[k]) & rvLineMask[k])];
            rvLp[k] += rvDamp * (o[k] - rvLp[k]);
            o[k] = rvLp[k] * rvGain[k];
            sum += o[k];
            outL += o[k] * kSignL[k];
            outR += o[k] * kSignR[k];
        }
        // Matriz de Householder (sem perdas) + entrada em todas as linhas
        for (int k = 0; k < kLines; ++k)
            rvLine[k][(size_t) (rvPos & rvLineMask[k])] = o[k] - kHouse * sum + x * kSignL[k] * 0.5f;
        ++rvPos;

        const float g = mix * fReverb.g * 0.5f;
        l[i] += outL * g;
        r[i] += outR * g;
    }
}

//==============================================================================
void FxRack::processMaster (float* l, float* r, int n, const Settings& s) noexcept
{
    const float tone = std::clamp (s.tone, -1.0f, 1.0f);
    if (std::abs (tone - toneCfg) > 1.0e-6f)
    {
        if (std::abs (toneCfg) < 1.0e-6f)
            for (int c = 0; c < 2; ++c) { toneLow[c].reset(); toneHigh[c].reset(); }
        toneCfg = std::abs (tone) < 1.0e-6f ? 0.0f : tone;
        for (int c = 0; c < 2; ++c)
        {
            toneLow[c].setLowShelf (sr, 800.0, -6.0 * tone);
            toneHigh[c].setHighShelf (sr, 800.0, 6.0 * tone);
        }
    }
    if (std::abs (toneCfg) > 1.0e-6f)
        for (int i = 0; i < n; ++i)
        {
            l[i] = toneHigh[0].process (toneLow[0].process (l[i]));
            r[i] = toneHigh[1].process (toneLow[1].process (r[i]));
        }

    if (! s.limiter) { limGain = 1.0f; return; }
    // Limiter de pico: ataque instantaneo (sem passar do teto), release de 100 ms
    for (int i = 0; i < n; ++i)
    {
        const float peak = std::max (std::abs (l[i]), std::abs (r[i]));
        const float target = peak > kCeiling ? kCeiling / peak : 1.0f;
        if (target < limGain) limGain = target;
        else limGain = std::min (1.0f, limGain + (target - limGain) * limRelease + 1.0e-7f);
        if (limGain < 1.0f)
        {
            l[i] *= limGain;
            r[i] *= limGain;
        }
    }
}
} // namespace voc::dsp
