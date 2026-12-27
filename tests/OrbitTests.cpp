#include <cstring>
#include "PluginProcessor.h"
#include "dsp/Orbit.h"

// v1.1: modulo ORBIT (delays/reverbs espaciais).
class OrbitTests final : public juce::UnitTest
{
public:
    OrbitTests() : juce::UnitTest ("ORBIT", "VOC") {}

    static constexpr double sr = 48000.0;
    using Orbit = voc::dsp::Orbit;

    /** Roda o ORBIT puro (so o efeito) com uma entrada gerada por amostra; devolve RMS por janela de 100 ms. */
    struct Run { std::vector<float> rms; float peak = 0.0f; bool finite = true; std::vector<float> l, r; };
    static Run run (Orbit& o, const Orbit::Settings& s, double seconds, std::function<float (int)> input,
                    std::function<void (int, Orbit::Settings&)> change = {}, bool keep = false, const float* duck = nullptr)
    {
        Run res;
        const int total = (int) (seconds * sr), block = 128;
        Orbit::Settings st = s;
        std::vector<float> l (block), r (block);
        double acc = 0.0; int accN = 0;
        for (int pos = 0; pos < total; pos += block)
        {
            if (change) change (pos, st);
            for (int i = 0; i < block; ++i) { l[(size_t) i] = r[(size_t) i] = 0.0f; }
            std::vector<float> in (block);
            for (int i = 0; i < block; ++i) in[(size_t) i] = input (pos + i);
            // o ORBIT soma o efeito: passa a entrada num buffer separado e remove depois
            std::vector<float> wl (in), wr (in);
            o.process (wl.data(), wr.data(), block, st, 1.0f, duck != nullptr ? duck + pos : nullptr);
            for (int i = 0; i < block; ++i)
            {
                const float yl = wl[(size_t) i] - in[(size_t) i], yr = wr[(size_t) i] - in[(size_t) i];
                res.finite = res.finite && std::isfinite (yl) && std::isfinite (yr);
                res.peak = juce::jmax (res.peak, std::abs (yl), std::abs (yr));
                acc += 0.5 * ((double) yl * yl + (double) yr * yr); ++accN;
                if (accN == (int) (0.1 * sr)) { res.rms.push_back ((float) std::sqrt (acc / accN)); acc = 0.0; accN = 0; }
                if (keep) { res.l.push_back (yl); res.r.push_back (yr); }
            }
        }
        return res;
    }

    static float burst (int i)   // 300 ms de ruido
    {
        static juce::Random rng (11);
        return i < (int) (0.3 * sr) ? 0.3f * (rng.nextFloat() * 2.0f - 1.0f) : 0.0f;
    }

    static float db (float x) { return 20.0f * std::log10 (juce::jmax (1.0e-9f, x)); }

    void runTest() override
    {
        beginTest ("Every mode: stable at maximum feedback/density/modulation, bounded output");
        for (int mode = 0; mode < Orbit::NumModes; ++mode)
        {
            Orbit o; o.prepare (sr);
            Orbit::Settings s; s.mode = mode; s.feedback = 1.0f; s.density = 1.0f; s.modDepth = 1.0f; s.modRateHz = 3.0f;
            s.timeSeconds = 0.9f;
            const auto r = run (o, s, 12.0, burst);
            expect (r.finite, voc::orbitModeNames()[mode] + ": non-finite");
            expectLessThan (r.peak, 4.0f, voc::orbitModeNames()[mode] + ": runaway");
        }

        beginTest ("Feedback sets the tail length: the tail decays and lower feedback decays faster");
        for (int mode = 0; mode < Orbit::NumModes; ++mode)
        {
            float tail[2];
            int fi = 0;
            for (float fb : { 0.4f, 0.8f })
            {
                Orbit o; o.prepare (sr);
                Orbit::Settings s; s.mode = mode; s.feedback = fb; s.timeSeconds = 0.4f;
                const auto r = run (o, s, 8.0, burst);
                const float early = r.rms[5], late = r.rms[60];
                tail[fi++] = db (late) - db (early);
                expect (late < early, voc::orbitModeNames()[mode] + ": tail must decay");
            }
            expectLessThan (tail[0], tail[1], voc::orbitModeNames()[mode] + ": feedback 0.4 decays faster than 0.8");
        }

        beginTest ("Freeze holds the cloud and ignores new input");
        {
            Orbit o; o.prepare (sr);
            Orbit::Settings s; s.mode = Orbit::Cloud; s.feedback = 0.7f; s.timeSeconds = 0.6f;
            const auto r = run (o, s, 10.0, [] (int i) { return i < (int) (2.0 * sr) ? burst (i % (int) (0.3 * sr)) : (i > (int) (6.0 * sr) ? 0.3f : 0.0f); },
                                [] (int pos, Orbit::Settings& st) { st.freeze = pos >= (int) (2.0 * sr); });
            const float at3 = r.rms[30], at6 = r.rms[59], at9 = r.rms[95];
            logMessage ("   freeze level: 3 s " + juce::String (db (at3), 1) + " dB, 6 s " + juce::String (db (at6), 1) + " dB, 9 s (with new input) " + juce::String (db (at9), 1) + " dB");
            expect (at3 > 1.0e-3f, "frozen cloud audible");
            expectWithinAbsoluteError (db (at6) - db (at3), 0.0f, 4.0f);
            expectWithinAbsoluteError (db (at9) - db (at6), 0.0f, 4.0f);
            expect (r.finite);
        }

        beginTest ("Wide Echo: left repeats at TIME, right at 3/4 of TIME");
        {
            Orbit o; o.prepare (sr);
            Orbit::Settings s; s.mode = Orbit::WideEcho; s.feedback = 0.5f; s.density = 0.0f; s.modDepth = 0.0f; s.timeSeconds = 0.4f;
            s.lowCutHz = 20.0f; s.highCutHz = 20000.0f;
            const auto r = run (o, s, 1.0, [] (int i) { return i == 0 ? 1.0f : 0.0f; }, {}, true);
            auto peakAt = [] (const std::vector<float>& x, int from, int to)
            {
                int best = from; float bv = 0.0f;
                for (int i = from; i < to; ++i) if (std::abs (x[(size_t) i]) > bv) { bv = std::abs (x[(size_t) i]); best = i; }
                return best;
            };
            const int pl = peakAt (r.l, 100, (int) (0.6 * sr)), pr = peakAt (r.r, 100, (int) (0.6 * sr));
            logMessage ("   first echo: L " + juce::String (1000.0 * pl / sr, 1) + " ms, R " + juce::String (1000.0 * pr / sr, 1) + " ms");
            expectWithinAbsoluteError ((double) pl / sr, 0.4, 0.01);
            expectWithinAbsoluteError ((double) pr / sr, 0.3, 0.01);
        }

        beginTest ("Duck: the effect drops while the voice sings and comes back in the gaps");
        {
            std::vector<float> voice ((size_t) (6.0 * sr));
            for (size_t i = 0; i < voice.size(); ++i) voice[i] = (i < (size_t) (4.0 * sr)) ? 0.3f : 0.0f;
            auto level = [&] (float duck)
            {
                Orbit o; o.prepare (sr);
                Orbit::Settings s; s.mode = Orbit::DenseHall; s.feedback = 0.85f; s.duck = duck; s.timeSeconds = 0.5f;
                return run (o, s, 6.0, [] (int i) { return i < (int) (4.0 * sr) ? burst (i % (int) (0.3 * sr)) : 0.0f; }, {}, false, voice.data());
            };
            const auto off = level (0.0f), on = level (1.0f);
            const float duringDb = db (on.rms[35]) - db (off.rms[35]);
            const float afterDb = db (on.rms[48]) - db (off.rms[48]);
            logMessage ("   duck 100%: " + juce::String (duringDb, 1) + " dB while singing, " + juce::String (afterDb, 1) + " dB in the gap");
            expectLessThan (duringDb, -12.0f);
            expectGreaterThan (afterDb, -3.0f);
        }

        beginTest ("Shimmer adds the octave above to the tail");
        {
            auto octaveRatio = [&] (int mode)
            {
                Orbit o; o.prepare (sr);
                Orbit::Settings s; s.mode = mode; s.feedback = 0.8f; s.timeSeconds = 0.5f; s.highCutHz = 16000.0f;
                const auto r = run (o, s, 4.0, [] (int i) { return i < (int) (1.0 * sr) ? 0.3f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 440.0 * i / sr) : 0.0f; },
                                    {}, true);
                auto goertzel = [&] (double f)
                {
                    const int start = (int) (2.0 * sr), len = (int) (1.0 * sr);
                    const double w = 2.0 * juce::MathConstants<double>::pi * f / sr, c = 2.0 * std::cos (w);
                    double s1 = 0.0, s2 = 0.0;
                    for (int i = 0; i < len; ++i) { const double s0 = r.l[(size_t) (start + i)] + c * s1 - s2; s2 = s1; s1 = s0; }
                    return std::sqrt (juce::jmax (0.0, s1 * s1 + s2 * s2 - c * s1 * s2));
                };
                return db ((float) goertzel (880.0)) - db ((float) goertzel (440.0));
            };
            const float hall = octaveRatio (Orbit::DenseHall), shimmer = octaveRatio (Orbit::Shimmer);
            logMessage ("   880/440 Hz in the tail: Dense Hall " + juce::String (hall, 1) + " dB, Shimmer " + juce::String (shimmer, 1) + " dB");
            expectGreaterThan (shimmer, hall + 10.0f);
        }

        beginTest ("ORBIT off: the sound is bit-exact whatever the ORBIT settings");
        {
            auto render = [] (bool tweak)
            {
                VOCAudioProcessor p;
                auto set = [&p] (const char* id, float v) { auto* q = p.getAPVTS().getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
                set ("reverbOn", 1); set ("delayOn", 1); set ("harmony", 60);
                if (tweak) { set ("orbitMode", 5); set ("orbitFeedback", 95); set ("orbitMix", 100); set ("orbitFreeze", 1); set ("orbitTime", 1500); }
                p.setPlayConfigDetails (2, 2, sr, 256);
                p.prepareToPlay (sr, 256);
                juce::AudioBuffer<float> buf (2, 256);
                juce::MidiBuffer midi;
                std::vector<float> out;
                double ph = 0.0;
                for (int b = 0; b < 200; ++b)
                {
                    for (int i = 0; i < 256; ++i) { ph += 2.0 * juce::MathConstants<double>::pi * 220.0 / sr; buf.setSample (0, i, 0.3f * (float) std::sin (ph)); buf.setSample (1, i, 0.3f * (float) std::sin (ph)); }
                    p.processBlock (buf, midi);
                    for (int i = 0; i < 256; ++i) out.push_back (buf.getSample (0, i));
                }
                return out;
            };
            const auto a = render (false), b = render (true);
            int diffs = 0;
            for (size_t i = 0; i < a.size(); ++i) diffs += std::memcmp (&a[i], &b[i], sizeof (float)) != 0 ? 1 : 0;
            expectEquals (diffs, 0);
        }

        beginTest ("Changing the sample rate halfway through the gradual clean-up restarts it (no out-of-range writes)");
        {
            auto stepsToClean = [] (Orbit& o) { int n = 1; while (! o.clearStep (64)) ++n; return n; };
            Orbit fresh;
            fresh.prepare (44100.0);
            const int expected = stepsToClean (fresh);

            Orbit o;
            o.prepare (96000.0);
            for (int i = 0; i < 2900; ++i) o.clearStep (64);   // para perto do fim de uma linha de 96 kHz
            o.prepare (44100.0);
            expectEquals (stepsToClean (o), expected);
        }

        beginTest ("Switching ORBIT on/off while singing is click-free; CPU with everything + ORBIT");
        {
            VOCAudioProcessor p;
            auto set = [&p] (const char* id, float v) { auto* q = p.getAPVTS().getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
            set ("harmony", 80); set ("v3On", 1); set ("v4On", 1); set ("choirSize", 4);
            set ("vocoder", 60); set ("vocoderBands", 4); set ("synthNotes", 3); set ("osc1Wave", 5); set ("osc2Wave", 5);
            for (auto* id : { "chorusOn", "driveOn", "filterOn", "delayOn", "reverbOn" }) set (id, 1);
            set ("orbitMode", 5); set ("orbitFeedback", 85); set ("orbitMix", 40); set ("orbitModDepth", 80);
            p.setPlayConfigDetails (2, 2, sr, 128);
            p.prepareToPlay (sr, 128);
            juce::AudioBuffer<float> buf (2, 128);
            juce::MidiBuffer midi;
            double ph = 0.0;
            float last = 0.0f, maxStep = 0.0f, peak = 0.0f;
            const int blocks = (int) (6.0 * sr / 128);
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < blocks; ++b)
            {
                if (b % (int) (0.5 * sr / 128) == 0) set ("orbitOn", (float) ((b / (int) (0.5 * sr / 128)) & 1));
                for (int i = 0; i < 128; ++i) { ph += 2.0 * juce::MathConstants<double>::pi * 220.0 / sr; const float s = 0.25f * (float) std::sin (ph); buf.setSample (0, i, s); buf.setSample (1, i, s); }
                p.processBlock (buf, midi);
                for (int i = 0; i < 128; ++i)
                {
                    const float y = buf.getSample (0, i);
                    maxStep = juce::jmax (maxStep, std::abs (y - last)); last = y;
                    peak = juce::jmax (peak, std::abs (y));
                }
            }
            const double cpu = 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 6.0;
            logMessage ("   everything on + ORBIT Cloud (toggling): CPU " + juce::String (cpu, 2) + " % of one core, max step " + juce::String (maxStep, 3));
            expectLessThan (cpu, 15.0);
            expect (peak <= 0.99f);
            expectLessThan (maxStep, 0.25f);
        }
    }
};

static OrbitTests orbitTests;
