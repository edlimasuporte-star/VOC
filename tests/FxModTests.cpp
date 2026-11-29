#include "PluginProcessor.h"
#include "dsp/FxRack.h"
#include "dsp/Modulators.h"
#include <functional>
#include <chrono>
#include <random>

namespace
{
    constexpr double kSr = 48000.0;
    constexpr float kTwoPi = 6.28318530718f;
    using FX = voc::dsp::FxRack;

    float cents (float a, float b) { return 1200.0f * std::log2 (a / b); }
    float toDb (float x) { return 20.0f * std::log10 (std::max (x, 1.0e-12f)); }

    void setP (VOCAudioProcessor& p, const juce::String& id, float v)
    {
        auto* prm = p.getAPVTS().getParameter (id);
        jassert (prm != nullptr);
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    }

    float rms (const std::vector<float>& x, int start, int len)
    {
        double s = 0.0;
        for (int i = 0; i < len; ++i) s += (double) x[(size_t) (start + i)] * x[(size_t) (start + i)];
        return (float) std::sqrt (s / len);
    }

    float f0Of (const std::vector<float>& x, int start, int len, float minHz = 150.0f, float maxHz = 1000.0f)
    {
        const int minLag = (int) (kSr / maxHz), maxLag = (int) (kSr / minHz);
        const int w = len - maxLag - 1;
        std::vector<double> r ((size_t) maxLag + 2, 0.0);
        const float* d = x.data() + start;
        double e0 = 0.0;
        for (int j = 0; j < w; ++j) e0 += (double) d[j] * d[j];
        double maxR = 0.0;
        for (int lag = minLag; lag <= maxLag + 1; ++lag)
        {
            double acc = 0.0, e1 = 0.0;
            for (int j = 0; j < w; ++j) { acc += (double) d[j] * d[j + lag]; e1 += (double) d[j + lag] * d[j + lag]; }
            r[(size_t) lag] = acc / std::sqrt (e0 * e1 + 1e-12);
            if (lag <= maxLag) maxR = std::max (maxR, r[(size_t) lag]);
        }
        int best = minLag;
        for (int lag = minLag + 1; lag < maxLag; ++lag)
            if (r[(size_t) lag] > 0.85 * maxR && r[(size_t) lag] >= r[(size_t) lag - 1] && r[(size_t) lag] >= r[(size_t) lag + 1])
            { best = lag; break; }
        const double s0 = r[(size_t) best - 1], s1 = r[(size_t) best], s2 = r[(size_t) best + 1];
        const double den = s0 + s2 - 2.0 * s1;
        return (float) (kSr / (best + (std::abs (den) > 1e-12 ? 0.5 * (s0 - s2) / den : 0.0)));
    }

    /** Ganho (dB) de um seno de frequencia f atraves do FX (estado estacionario). */
    float sineGainDb (FX::Settings s, float f, bool master)
    {
        FX fx; fx.prepare (kSr);
        const int len = 24000;
        std::vector<float> l ((size_t) len), r ((size_t) len);
        for (int i = 0; i < len; ++i) l[(size_t) i] = r[(size_t) i] = 0.25f * std::sin (kTwoPi * f * (float) i / (float) kSr);
        for (int st = 0; st < len; st += 64)
        {
            if (master) fx.processMaster (l.data() + st, r.data() + st, 64, s);
            else        fx.processWet (l.data() + st, r.data() + st, 64, s, 0.0f);
        }
        return toDb (rms (l, 12000, 12000) / (0.25f / std::sqrt (2.0f)));
    }

    /** Roda o FX com um impulso no canal esquerdo e direito; devolve L e R. */
    void impulse (FX::Settings s, int len, std::vector<float>& l, std::vector<float>& r)
    {
        FX fx; fx.prepare (kSr);
        l.assign ((size_t) len, 0.0f); r.assign ((size_t) len, 0.0f);
        // liga as unidades antes do impulso (fade-in de 30 ms)
        std::vector<float> pre (4096, 0.0f), pre2 (4096, 0.0f);
        for (int st = 0; st < 4096; st += 64) fx.processWet (pre.data() + st, pre2.data() + st, 64, s, 0.0f);
        l[0] = r[0] = 1.0f;
        for (int st = 0; st < len; st += 64)
            fx.processWet (l.data() + st, r.data() + st, std::min (64, len - st), s, 0.0f);
    }

    std::vector<float> runPlugin (VOCAudioProcessor& p, float inHz, double seconds, int block = 128,
                                  std::function<void (int, VOCAudioProcessor&)> perBlock = {},
                                  std::vector<float>* right = nullptr,
                                  std::function<float (int)> hzAt = {})
    {
        p.setPlayConfigDetails (2, 2, kSr, block);
        p.prepareToPlay (kSr, block);
        const int total = (int) (kSr * seconds);
        std::vector<float> out ((size_t) total);
        if (right) right->assign ((size_t) total, 0.0f);
        juce::AudioBuffer<float> buf (2, block);
        double ph = 0.0;
        int b = 0;
        for (int start = 0; start < total; start += block, ++b)
        {
            if (perBlock) perBlock (b, p);
            const int n = juce::jmin (block, total - start);
            juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), 2, n);
            for (int i = 0; i < n; ++i)
            {
                float v = 0.0f;
                for (int h = 1; h <= 20; ++h) v += std::sin ((float) (ph * h)) / (float) h;
                view.setSample (0, i, 0.3f * v);
                view.setSample (1, i, 0.3f * v);
                const float hz = hzAt ? hzAt (start + i) : inHz;
                ph += kTwoPi * hz / kSr;
                if (ph > kTwoPi * 1000.0) ph -= kTwoPi * 1000.0;
            }
            juce::MidiBuffer midi;
            p.processBlock (view, midi);
            std::copy (view.getReadPointer (0), view.getReadPointer (0) + n, out.data() + start);
            if (right) std::copy (view.getReadPointer (1), view.getReadPointer (1) + n, right->data() + start);
        }
        return out;
    }
}

//==============================================================================
class FxRackTests final : public juce::UnitTest
{
public:
    FxRackTests() : juce::UnitTest ("FX rack", "VOC") {}

    void runTest() override
    {
        beginTest ("All units off: signal untouched (bit-exact), limiter idle below the ceiling");
        {
            FX fx; fx.prepare (kSr);
            FX::Settings s;
            std::mt19937 rng (1); std::uniform_real_distribution<float> u (-0.9f, 0.9f);
            std::vector<float> l (4096), r (4096);
            for (auto& x : l) x = u (rng);
            for (auto& x : r) x = u (rng);
            auto l0 = l, r0 = r;
            for (int st = 0; st < 4096; st += 64)
            {
                fx.processWet (l.data() + st, r.data() + st, 64, s, 0.0f);
                fx.processMaster (l.data() + st, r.data() + st, 64, s);
            }
            expect (l == l0 && r == r0);
        }

        beginTest ("Limiter: never exceeds the ceiling");
        {
            FX fx; fx.prepare (kSr);
            FX::Settings s;
            std::vector<float> l (48000), r (48000);
            for (int i = 0; i < 48000; ++i) l[(size_t) i] = r[(size_t) i] = 2.5f * std::sin (kTwoPi * 220.0f * (float) i / (float) kSr);
            float peak = 0.0f;
            for (int st = 0; st < 48000; st += 64) fx.processMaster (l.data() + st, r.data() + st, 64, s);
            for (auto v : l) peak = std::max (peak, std::abs (v));
            logMessage ("   peak in 2.5 -> out " + juce::String (peak, 4));
            expectLessOrEqual (peak, FX::kCeiling + 1.0e-6f);
            expectGreaterThan (peak, 0.9f);
        }

        beginTest ("Tone tilt: +100 brightens, -100 darkens");
        {
            FX::Settings s; s.tone = 1.0f;
            const float hi = sineGainDb (s, 8000.0f, true), lo = sineGainDb (s, 80.0f, true);
            s.tone = -1.0f;
            const float hi2 = sineGainDb (s, 8000.0f, true), lo2 = sineGainDb (s, 80.0f, true);
            logMessage ("   +100: 80 Hz " + juce::String (lo, 1) + " dB, 8 kHz " + juce::String (hi, 1) + " dB;  -100: "
                        + juce::String (lo2, 1) + " / " + juce::String (hi2, 1) + " dB");
            expect (hi > 4.0f && lo < -4.0f && hi2 < -4.0f && lo2 > 4.0f);
        }

        beginTest ("Filter: low/high/band pass at 1 kHz");
        {
            FX::Settings s; s.filterOn = true; s.filterCutoff = 1000.0f; s.filterResonance = 0.0f;
            s.filterType = 0;
            const float lp200 = sineGainDb (s, 200.0f, false), lp8k = sineGainDb (s, 8000.0f, false);
            s.filterType = 1;
            const float hp200 = sineGainDb (s, 200.0f, false), hp8k = sineGainDb (s, 8000.0f, false);
            s.filterType = 2;
            const float bp1k = sineGainDb (s, 1000.0f, false), bp8k = sineGainDb (s, 8000.0f, false);
            logMessage ("   LP 200/8k: " + juce::String (lp200, 1) + "/" + juce::String (lp8k, 1) + "  HP: " + juce::String (hp200, 1)
                        + "/" + juce::String (hp8k, 1) + "  BP 1k/8k: " + juce::String (bp1k, 1) + "/" + juce::String (bp8k, 1));
            expect (std::abs (lp200) < 1.0f && lp8k < -30.0f);
            expect (std::abs (hp8k) < 1.0f && hp200 < -24.0f);
            expect (std::abs (bp1k) < 1.0f && bp8k < -10.0f);
        }

        beginTest ("Delay: echo time, feedback and ping-pong");
        {
            FX::Settings s; s.delayOn = true; s.delaySeconds = 0.25f; s.delayFeedback = 0.5f; s.delayMix = 1.0f;
            s.delayHighCut = 20000.0f; s.delayLowCut = 20.0f;
            std::vector<float> l, r;
            impulse (s, 30000, l, r);
            auto peakNear = [] (const std::vector<float>& x, int c) { float p = 0; for (int i = c - 40; i < c + 40; ++i) p = std::max (p, std::abs (x[(size_t) i])); return p; };
            const float e1 = peakNear (l, 12000), e2 = peakNear (l, 24000), between = peakNear (l, 18000);
            logMessage ("   echo 1: " + juce::String (e1, 3) + ", echo 2: " + juce::String (e2, 3) + ", between: " + juce::String (between, 5));
            expect (e1 > 0.7f && std::abs (e2 / e1 - 0.5f) < 0.1f && between < 0.01f);

            s.pingPong = true;
            impulse (s, 30000, l, r);
            const float l1 = peakNear (l, 12000), r1 = peakNear (r, 12000), l2 = peakNear (l, 24000), r2 = peakNear (r, 24000);
            logMessage ("   ping-pong: echo 1 L/R " + juce::String (l1, 3) + "/" + juce::String (r1, 3) + ", echo 2 L/R "
                        + juce::String (l2, 3) + "/" + juce::String (r2, 3));
            expect (l1 > 0.5f && r1 < 0.01f && r2 > 0.2f && l2 < 0.01f);
        }

        beginTest ("Reverb: decays at the set time, stable at max decay, stereo");
        {
            for (int type = 0; type < 3; ++type)
            {
                FX::Settings s; s.reverbOn = true; s.reverbType = type; s.reverbDecay = 2.0f; s.reverbMix = 1.0f; s.reverbPreDelayMs = 0.0f;
                std::vector<float> l, r;
                impulse (s, 96000, l, r);
                const float a = rms (l, 9600, 4800), b = rms (l, 57600, 4800); // 0.2 s e 1.2 s
                const float drop = toDb (a) - toDb (b);
                double corr = 0, el = 0, er = 0;
                for (int i = 4800; i < 48000; ++i) { corr += l[(size_t) i] * r[(size_t) i]; el += l[(size_t) i] * l[(size_t) i]; er += r[(size_t) i] * r[(size_t) i]; }
                const float c = (float) (corr / std::sqrt (el * er + 1e-20));
                logMessage ("   type " + juce::String (type) + ": drop 0.2->1.2 s = " + juce::String (drop, 1) + " dB (ideal 30), L/R corr " + juce::String (c, 2));
                expect (drop > 20.0f && drop < 40.0f);
                expect (std::abs (c) < 0.5f);
            }
            FX fx; fx.prepare (kSr);
            FX::Settings s; s.reverbOn = true; s.reverbType = 2; s.reverbDecay = 12.0f; s.reverbSize = 1.0f; s.reverbDamping = 0.0f; s.reverbMix = 1.0f;
            std::mt19937 rng (5); std::normal_distribution<float> nd (0.0f, 0.3f);
            std::vector<float> l (64), r (64);
            float peak = 0.0f; bool finite = true;
            for (int blk = 0; blk < (int) (10.0 * kSr / 64); ++blk)
            {
                for (int i = 0; i < 64; ++i) l[(size_t) i] = r[(size_t) i] = blk < 1500 ? nd (rng) : 0.0f;
                fx.processWet (l.data(), r.data(), 64, s, 0.0f);
                for (auto v : l) { peak = std::max (peak, std::abs (v)); finite &= std::isfinite (v); }
            }
            logMessage ("   Hall 12 s, 10 s run: peak " + juce::String (peak, 2));
            expect (finite && peak < 10.0f);
        }

        beginTest ("Chorus modes: finite; Wide disappears in mono");
        {
            for (int mode = 0; mode < 3; ++mode)
            {
                FX fx; fx.prepare (kSr);
                FX::Settings s; s.chorusOn = true; s.chorusMode = mode; s.chorusMix = 1.0f; s.chorusDepth = 1.0f;
                const int len = 24000;
                std::vector<float> l ((size_t) len), r ((size_t) len);
                for (int i = 0; i < len; ++i) l[(size_t) i] = r[(size_t) i] = 0.3f * std::sin (kTwoPi * 330.0f * (float) i / (float) kSr);
                auto in = l;
                for (int st = 0; st < len; st += 64) fx.processWet (l.data() + st, r.data() + st, 64, s, 0.0f);
                double diffLR = 0, monoErr = 0;
                bool finite = true;
                for (int i = 12000; i < len; ++i)
                {
                    diffLR += std::abs (l[(size_t) i] - r[(size_t) i]);
                    monoErr = std::max (monoErr, (double) std::abs (0.5f * (l[(size_t) i] + r[(size_t) i]) - in[(size_t) i]));
                    finite &= std::isfinite (l[(size_t) i]);
                }
                logMessage ("   mode " + juce::String (mode) + ": mean |L-R| " + juce::String (diffLR / 12000.0, 4) + ", mono error " + juce::String (monoErr, 6));
                expect (finite && diffLR > 1.0);
                if (mode == 2) expectLessThan ((float) monoErr, 1.0e-5f);
            }
        }

        beginTest ("Drive: adds harmonics at a similar level; bitcrush quantizes");
        for (int type = 0; type < 4; ++type)
        {
            FX fx; fx.prepare (kSr);
            FX::Settings s; s.driveOn = true; s.driveType = type; s.driveDb = 24.0f; s.driveTone = 1.0f;
            const int len = 24000;
            std::vector<float> l ((size_t) len), r ((size_t) len);
            for (int i = 0; i < len; ++i) l[(size_t) i] = r[(size_t) i] = 0.3f * std::sin (kTwoPi * 200.0f * (float) i / (float) kSr);
            for (int st = 0; st < len; st += 64) fx.processWet (l.data() + st, r.data() + st, 64, s, 0.0f);
            // energia fora da fundamental = distorcao
            double fund = 0, tot = 0;
            for (int i = 12000; i < len; ++i)
            {
                const double ref = std::sin (kTwoPi * 200.0f * (float) i / (float) kSr);
                fund += l[(size_t) i] * ref; tot += (double) l[(size_t) i] * l[(size_t) i];
            }
            const double a1 = 2.0 * fund / 12000.0;
            const double thd = std::sqrt (std::max (0.0, tot / 12000.0 - a1 * a1 * 0.5)) / (std::abs (a1) / std::sqrt (2.0));
            const float lvl = toDb (rms (l, 12000, 12000) / (0.3f / std::sqrt (2.0f)));
            logMessage ("   type " + juce::String (type) + ": THD " + juce::String (100.0 * thd, 1) + " %, level " + juce::String (lvl, 1) + " dB");
            expect (thd > 0.02 && std::abs (lvl) < 6.0f);
        }
    }
};

//==============================================================================
class ModulationTests final : public juce::UnitTest
{
public:
    ModulationTests() : juce::UnitTest ("Modulators and engine modes", "VOC") {}

    void runTest() override
    {
        beginTest ("LFO: free rate period and host-locked phase");
        {
            voc::dsp::Lfo lfo;
            voc::dsp::Lfo::Settings s; s.shape = voc::dsp::Lfo::Shape::SawUp; s.rateHz = 2.0f;
            float v = 0.0f;
            for (int i = 0; i < 100; ++i) v = lfo.advance (s, 0.0025, false, 0.0, 120.0); // 0.25 s = meio ciclo
            expectWithinAbsoluteError (v, 0.0f, 1.0e-3f);
            s.sync = true; s.division = 4; // 1/4
            v = lfo.advance (s, 0.001, true, 10.25, 120.0);
            expectWithinAbsoluteError (v, -0.5f, 1.0e-4f); // 1/4 de ciclo depois do tempo
            s.division = 2; // 1/1 = 4 tempos
            v = lfo.advance (s, 0.001, true, 6.0, 120.0);
            expectWithinAbsoluteError (v, 0.0f, 1.0e-4f);
        }

        beginTest ("LFO 1 -> Pitch (square, +-1 st): output alternates 466 / 415 Hz");
        {
            VOCAudioProcessor p;
            setP (p, "scale", 3.0f); // Chromatic
            setP (p, "retune", 0.0f);
            setP (p, "lfo1Shape", 4.0f); setP (p, "lfo1Rate", 2.0f);
            setP (p, "lfo1Dest", 1.0f);  setP (p, "lfo1Amount", 100.0f / 12.0f);
            const auto out = runPlugin (p, 440.0f, 1.2);
            // quadrada de 2 Hz: 1a metade do ciclo em +1 st (0.0-0.25 s), 2a em -1 st
            const int lat = VOCAudioProcessor::latencyForSampleRate (kSr);
            const float up = f0Of (out, 24000 + lat + 1200, 6000), down = f0Of (out, 36000 + lat + 1200, 6000);
            logMessage ("   up " + juce::String (up, 1) + " Hz, down " + juce::String (down, 1) + " Hz");
            expectLessThan (std::abs (cents (up, 466.16f)), 15.0f);
            expectLessThan (std::abs (cents (down, 415.30f)), 15.0f);

            // macro MODULATION em 0: sem efeito
            setP (p, "modulation", 0.0f);
            const auto flat = runPlugin (p, 440.0f, 1.2);
            const float f = f0Of (flat, 36000 + lat + 1200, 6000);
            expectLessThan (std::abs (cents (f, 440.0f)), 10.0f);
        }

        beginTest ("Vibrato: +-50 ct at 5 Hz after the delay");
        {
            VOCAudioProcessor p;
            setP (p, "scale", 3.0f);
            setP (p, "retune", 0.0f);
            setP (p, "vibratoDepth", 50.0f); setP (p, "vibratoRate", 5.0f); setP (p, "vibratoDelay", 200.0f);
            const auto out = runPlugin (p, 440.0f, 1.5);
            float lo = 1e9f, hi = 0.0f, earlyLo = 1e9f, earlyHi = 0.0f;
            for (int st = 4800; st < 9600; st += 480)
            { const float f = f0Of (out, st, 1600); earlyLo = std::min (earlyLo, f); earlyHi = std::max (earlyHi, f); }
            for (int st = 36000; st < 70000; st += 480)
            { const float f = f0Of (out, st, 1600); lo = std::min (lo, f); hi = std::max (hi, f); }
            logMessage ("   before delay: " + juce::String (cents (earlyHi, earlyLo), 0) + " ct p-p; after: " + juce::String (cents (hi, lo), 0) + " ct p-p");
            expect (cents (hi, lo) > 70.0f && cents (hi, lo) < 130.0f);
            expectLessThan (cents (earlyHi, earlyLo), 25.0f);
        }

        beginTest ("LFO -> Volume (tremolo) and Envelope -> Filter cutoff");
        {
            VOCAudioProcessor p;
            setP (p, "lfo1Shape", 0.0f); setP (p, "lfo1Rate", 4.0f); setP (p, "lfo1Dest", 6.0f); setP (p, "lfo1Amount", 100.0f);
            const auto out = runPlugin (p, 300.0f, 1.0);
            float lo = 1e9f, hi = 0.0f;
            for (int st = 24000; st < 47000; st += 480) { const float r = rms (out, st, 480); lo = std::min (lo, r); hi = std::max (hi, r); }
            logMessage ("   tremolo depth " + juce::String (toDb (hi) - toDb (lo), 1) + " dB");
            expectGreaterThan (toDb (hi) - toDb (lo), 15.0f);

            VOCAudioProcessor q;
            setP (q, "filterOn", 1.0f); setP (q, "filterCutoff", 300.0f);
            const auto closed = runPlugin (q, 300.0f, 0.6);
            setP (q, "envDest", 3.0f); setP (q, "envAmount", 100.0f); // envelope alto -> abre ate +4 oitavas
            const auto opened = runPlugin (q, 300.0f, 0.6);
            const float b1 = rms (closed, 19200, 9600), b2 = rms (opened, 19200, 9600);
            logMessage ("   envelope -> cutoff: " + juce::String (toDb (b2) - toDb (b1), 1) + " dB brighter");
            expectGreaterThan (toDb (b2) - toDb (b1), 2.0f);
        }

        beginTest ("FX are on the processed signal: MIX 0 stays dry (bit-exact)");
        {
            VOCAudioProcessor a, b;
            for (auto* p : { &a, &b }) setP (*p, "mix", 0.0f);
            setP (b, "reverbOn", 1.0f); setP (b, "delayOn", 1.0f); setP (b, "chorusOn", 1.0f); setP (b, "driveOn", 1.0f);
            const auto oa = runPlugin (a, 300.0f, 0.5), ob = runPlugin (b, 300.0f, 0.5);
            float d = 0.0f;
            for (size_t i = 0; i < oa.size(); ++i) d = std::max (d, std::abs (oa[i] - ob[i]));
            expectEquals (d, 0.0f);
        }

        beginTest ("STUDIO mode: 29 ms latency, dry path aligned");
        {
            VOCAudioProcessor p;
            setP (p, "liveMode", 1.0f);
            setP (p, "mix", 0.0f);
            p.setPlayConfigDetails (2, 2, kSr, 256);
            p.prepareToPlay (kSr, 256);
            const int lat = p.getLatencySamples();
            expectEquals (lat, (int) std::lround (kSr * 0.029));
            juce::AudioBuffer<float> buf (2, 4096);
            for (int i = 0; i < 4096; ++i) { const float v = std::sin (kTwoPi * 300.0f * (float) i / (float) kSr) * 0.5f; buf.setSample (0, i, v); buf.setSample (1, i, v); }
            auto in = buf;
            for (int st = 0; st < 4096; st += 256)
            {
                juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), 2, st, 256);
                juce::MidiBuffer m;
                p.processBlock (view, m);
            }
            float err = 0.0f;
            for (int i = lat; i < 4096; ++i) err = std::max (err, std::abs (buf.getSample (0, i) - in.getSample (0, i - lat)));
            expectLessThan (err, 1.0e-5f);
        }

        beginTest ("LIVE <-> STUDIO switch at runtime: latency changes, output stays clean");
        {
            VOCAudioProcessor p;
            setP (p, "retune", 0.0f);
            std::vector<float> out = runPlugin (p, 430.0f, 1.5, 128, [] (int b, VOCAudioProcessor& proc)
            {
                if (b == 150) setP (proc, "liveMode", 1.0f);
            });
            expectEquals (p.getEngineLatencySamples(), VOCAudioProcessor::latencyForMode (kSr, 1));
            float maxStep = 0.0f; bool finite = true;
            for (size_t i = 1; i < out.size(); ++i) { maxStep = std::max (maxStep, std::abs (out[i] - out[i - 1])); finite &= std::isfinite (out[i]); }
            const float f = f0Of (out, 60000, 8000);
            logMessage ("   after switch: f0 " + juce::String (f, 1) + " Hz, max sample step " + juce::String (maxStep, 3));
            expect (finite);
            expectLessThan (std::abs (cents (f, 440.0f)), 10.0f);
            expectLessThan (maxStep, 0.5f);
        }

        beginTest ("STUDIO aligns pitch decisions: shorter glitch on a note change");
        {
            // 430 Hz (A -40 ct) salta para 535 Hz (C +38 ct) em t = 0.5 s; hard tune em C maior.
            auto glitchMs = [this] (int mode)
            {
                VOCAudioProcessor p;
                setP (p, "retune", 0.0f);
                setP (p, "liveMode", (float) mode);
                const int jump = 24000;
                const auto out = runPlugin (p, 0.0f, 1.0, 64, {}, nullptr, [jump] (int i) { return i < jump ? 430.0f : 535.0f; });
                const int lat = VOCAudioProcessor::latencyForMode (kSr, mode);
                int bad = 0;
                for (int st = jump + lat - 2400; st < jump + lat + 4800; st += 96)
                {
                    const float f = f0Of (out, st - 300, 600, 300.0f, 700.0f);
                    const float target = st < jump + lat ? 440.0f : 523.25f;
                    if (std::abs (cents (f, target)) > 30.0f) ++bad;
                }
                return (float) bad * 96.0f * 1000.0f / (float) kSr;
            };
            const float live = glitchMs (0), studio = glitchMs (1);
            logMessage ("   time off-target around the change: LIVE " + juce::String (live, 1) + " ms, STUDIO " + juce::String (studio, 1) + " ms");
            expectLessThan (studio, live);
        }

        beginTest ("CPU: everything on (4 harmonies x choir 4, vocoder 40 bands, all FX), LIVE and STUDIO");
        for (int mode : { 0, 1 })
        {
            VOCAudioProcessor p;
            setP (p, "liveMode", (float) mode);
            setP (p, "harmony", 80.0f); setP (p, "v3On", 1.0f); setP (p, "v4On", 1.0f); setP (p, "choirSize", 4.0f);
            setP (p, "vocoder", 60.0f); setP (p, "vocoderBands", 4.0f); setP (p, "synthNotes", 3.0f);
            setP (p, "osc1Wave", 5.0f); setP (p, "osc2Wave", 5.0f);
            for (auto* id : { "chorusOn", "driveOn", "filterOn", "delayOn", "reverbOn" }) setP (p, id, 1.0f);
            setP (p, "reverbType", 2.0f); setP (p, "tone", 30.0f);
            setP (p, "lfo1Dest", 3.0f); setP (p, "lfo1Amount", 30.0f); setP (p, "vibratoDepth", 20.0f);
            const double seconds = 4.0;
            const auto t0 = std::chrono::steady_clock::now();
            runPlugin (p, 220.0f, seconds, 256);
            const double pct = 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / seconds;
            logMessage (juce::String ("   ") + (mode == 0 ? "LIVE" : "STUDIO") + ": CPU " + juce::String (pct, 2) + " % of one core");
            expectLessThan (pct, 15.0);
        }
    }
};

static FxRackTests fxRackTests;
static ModulationTests modulationTests;
