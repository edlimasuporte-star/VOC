#include "PluginProcessor.h"

// Fase 8: criterios de aceite da versao 1.0.0 (robustez, latencia, estado completo, MIDI, cliques).
class ReleaseTests final : public juce::UnitTest
{
public:
    ReleaseTests() : juce::UnitTest ("Release 1.0 acceptance", "VOC") {}

    static void set (VOCAudioProcessor& p, const char* id, float v)
    {
        auto* q = p.getAPVTS().getParameter (id);
        q->setValueNotifyingHost (q->convertTo0to1 (v));
    }

    /** Tudo ligado (pior caso). */
    static void everythingOn (VOCAudioProcessor& p)
    {
        set (p, "harmony", 80); set (p, "v3On", 1); set (p, "v4On", 1); set (p, "choirSize", 4);
        set (p, "vocoder", 60); set (p, "vocoderBands", 4); set (p, "synthNotes", 3);
        set (p, "osc1Wave", 5); set (p, "osc2Wave", 5); set (p, "unison", 7);
        for (auto* id : { "chorusOn", "driveOn", "filterOn", "delayOn", "reverbOn" }) set (p, id, 1);
        set (p, "reverbType", 2); set (p, "lfo1Dest", 3); set (p, "lfo1Amount", 30); set (p, "vibratoDepth", 20);
        set (p, "output", 6);   // empurra o limiter
    }

    struct Result { bool finite = true; float peak = 0.0f, maxStep = 0.0f; double cpu = 0.0; };

    /** Voz sintetica (vogal com vibrato e pausas) em blocos de tamanho fixo ou aleatorio. */
    static Result run (VOCAudioProcessor& p, double sr, int block, double seconds, bool randomBlocks = false,
                       std::function<void (int64_t)> onBlock = {})
    {
        Result r;
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        juce::Random rng (7);
        double phase = 0.0;
        int64_t pos = 0;
        const auto total = (int64_t) (seconds * sr);
        float last = 0.0f;
        const auto t0 = std::chrono::steady_clock::now();
        while (pos < total)
        {
            const int n = randomBlocks ? 1 + rng.nextInt (block) : block;
            buf.setSize (2, n, false, false, true);
            for (int i = 0; i < n; ++i)
            {
                const double t = (double) (pos + i) / sr;
                const bool on = std::fmod (t, 1.0) < 0.75;
                const double f = 220.0 * std::pow (2.0, 0.3 * std::sin (2.0 * juce::MathConstants<double>::pi * 5.0 * t) / 12.0);
                phase += 2.0 * juce::MathConstants<double>::pi * f / sr;
                const float s = on ? 0.3f * (float) (std::sin (phase) + 0.5 * std::sin (2.0 * phase) + 0.25 * std::sin (3.0 * phase)) / 1.75f : 0.0f;
                buf.setSample (0, i, s); buf.setSample (1, i, s);
            }
            if (onBlock) onBlock (pos);
            p.processBlock (buf, midi);
            for (int i = 0; i < n; ++i)
            {
                const float y = buf.getSample (0, i);
                r.finite = r.finite && std::isfinite (y) && std::isfinite (buf.getSample (1, i));
                r.peak = juce::jmax (r.peak, std::abs (y), std::abs (buf.getSample (1, i)));
                r.maxStep = juce::jmax (r.maxStep, std::abs (y - last));
                last = y;
            }
            pos += n;
        }
        r.cpu = 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / seconds;
        return r;
    }

    void runTest() override
    {
        beginTest ("Sample rates 44.1-192 kHz x buffers 32-2048, everything on: finite, under the ceiling, latency limits");
        for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
            for (int block : { 32, 128, 1024, 2048 })
            {
                VOCAudioProcessor p;
                everythingOn (p);
                p.setPlayConfigDetails (2, 2, sr, block);
                p.prepareToPlay (sr, block);
                const auto r = run (p, sr, block, 0.8);
                const auto tag = juce::String (sr / 1000.0, 1) + " kHz / " + juce::String (block);
                expect (r.finite, tag + ": non-finite output");
                expect (r.peak <= 0.99f, tag + ": peak " + juce::String (r.peak));
                expectLessOrEqual ((double) p.getLatencySamples() / sr, 0.0101, tag + ": LIVE latency");
                if (block == 128) logMessage ("   " + tag + ": CPU " + juce::String (r.cpu, 2) + " % of one core");
            }

        beginTest ("Acceptance: LIVE latency <= 10 ms and STUDIO <= 30 ms at 48 kHz / 128");
        {
            VOCAudioProcessor p;
            p.setPlayConfigDetails (2, 2, 48000.0, 128);
            p.prepareToPlay (48000.0, 128);
            expectLessOrEqual (p.getLatencySamples(), 480);
            set (p, "liveMode", 1);
            run (p, 48000.0, 128, 0.2);
            p.runMessageThreadTasks();
            expectLessOrEqual (p.getLatencySamples(), 1440);
            expectGreaterThan (p.getLatencySamples(), 480);
        }

        beginTest ("Irregular host blocks (1..512 samples), everything on");
        {
            VOCAudioProcessor p;
            everythingOn (p);
            p.setPlayConfigDetails (2, 2, 48000.0, 512);
            p.prepareToPlay (48000.0, 512);
            const auto r = run (p, 48000.0, 512, 2.0, true);
            expect (r.finite);
            expect (r.peak <= 0.99f);
        }

        beginTest ("MIDI harmony follows the keyboard quickly (note on -> harmony in < latency + 25 ms)");
        {
            constexpr double sr = 48000.0;
            VOCAudioProcessor p;
            set (p, "harmonyMode", 2);   // MIDI Poly
            set (p, "harmony", 100);
            set (p, "leadLevel", -60);   // so a harmonia
            set (p, "v1Humanize", 0); set (p, "choirTiming", 0); set (p, "harmonyGlide", 0);
            p.setPlayConfigDetails (2, 2, sr, 128);
            p.prepareToPlay (sr, 128);

            // voz em A3 (220 Hz); no instante 0,5 s chega um C5 (523,25 Hz) pelo MIDI
            const int noteAt = (int) (0.5 * sr);
            std::vector<float> out;
            juce::AudioBuffer<float> buf (2, 128);
            double phase = 0.0;
            for (int pos = 0; pos < (int) (1.0 * sr); pos += 128)
            {
                for (int i = 0; i < 128; ++i)
                {
                    phase += 2.0 * juce::MathConstants<double>::pi * 220.0 / sr;
                    const float s = 0.3f * (float) (std::sin (phase) + 0.5 * std::sin (2.0 * phase));
                    buf.setSample (0, i, s); buf.setSample (1, i, s);
                }
                juce::MidiBuffer midi;
                if (noteAt >= pos && noteAt < pos + 128)
                    midi.addEvent (juce::MidiMessage::noteOn (1, 72, (juce::uint8) 100), noteAt - pos);
                p.processBlock (buf, midi);
                for (int i = 0; i < 128; ++i) out.push_back (buf.getSample (0, i));
            }

            // energia em 523 Hz numa janela de 10 ms deslizante (Goertzel)
            auto power = [&] (int start, int len)
            {
                const double w = 2.0 * juce::MathConstants<double>::pi * 523.25 / sr;
                double s1 = 0.0, s2 = 0.0;
                for (int i = 0; i < len; ++i)
                {
                    const double s0 = out[(size_t) (start + i)] + 2.0 * std::cos (w) * s1 - s2;
                    s2 = s1; s1 = s0;
                }
                return std::sqrt (s1 * s1 + s2 * s2 - 2.0 * std::cos (w) * s1 * s2) / len;
            };
            const int win = (int) (0.010 * sr);
            const double steady = power ((int) (0.85 * sr), win);
            int arrival = -1;
            for (int s = noteAt; s + win < (int) out.size(); s += 48)
                if (power (s, win) > 0.5 * steady) { arrival = s + win / 2 - noteAt; break; }
            expect (steady > 1.0e-3, "harmony audible");
            expect (arrival >= 0, "harmony arrives");
            const double ms = 1000.0 * arrival / sr;
            logMessage ("   MIDI note -> harmony: " + juce::String (ms, 1) + " ms (latency " + juce::String (1000.0 * p.getLatencySamples() / sr, 1) + " ms)");
            expectLessThan (ms, 1000.0 * p.getLatencySamples() / sr + 25.0);
        }

        beginTest ("Complete state round trip: every parameter, MIDI Learn, preset, MIND and UI settings");
        {
            juce::MemoryBlock block;
            std::map<juce::String, float> expected;
            {
                VOCAudioProcessor p;
                p.setPlayConfigDetails (2, 2, 48000.0, 64);
                p.prepareToPlay (48000.0, 64);
                juce::Random rng (2024);
                for (auto* prm : p.getParameters())
                    if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
                    {
                        // valores legais (bool/escolha/inteiro arredondados), como um host os enviaria
                        r->setValueNotifyingHost (r->convertTo0to1 (r->convertFrom0to1 (rng.nextFloat())));
                        expected[r->getParameterID()] = r->getValue();
                    }
                p.startMidiLearn ("formant");
                juce::AudioBuffer<float> b (2, 64); b.clear();
                juce::MidiBuffer m; m.addEvent (juce::MidiMessage::controllerEvent (1, 74, 10), 0);
                p.processBlock (b, m);
                p.runMessageThreadTasks();
                for (auto& [id, v] : expected) v = p.getAPVTS().getParameter (id)->getValue();   // CC 74 moveu o formant
                auto ms = p.getMindSettings();
                ms.category = 2; ms.intensity = 0.33f; ms.locks = 0x15; ms.autoKey = false;
                p.setMindSettings (ms);
                p.getAPVTS().state.setProperty ("presetName", "Live Opener", nullptr);
                p.getAPVTS().state.setProperty ("presetCategory", "SETLIST", nullptr);
                p.getAPVTS().state.setProperty (VOCAudioProcessor::kUiAnimation, false, nullptr);
                p.getStateInformation (block);
            }
            VOCAudioProcessor p2;
            p2.setStateInformation (block.getData(), (int) block.getSize());
            int mismatches = 0;
            for (auto& [id, v] : expected)
                if (std::abs (p2.getAPVTS().getParameter (id)->getValue() - v) > 1.0e-5f)
                {
                    if (++mismatches < 5) expect (false, "parameter " + id + " not restored");
                }
            expectEquals (mismatches, 0);
            expectEquals (p2.getMidiLearnCC ("formant"), 74);
            const auto ms = p2.getMindSettings();
            expectEquals (ms.category, 2);
            expectWithinAbsoluteError (ms.intensity, 0.33f, 1.0e-4f);
            expectEquals ((int) ms.locks, 0x15);
            expect (! ms.autoKey);
            expectEquals (p2.getPresetManager().getCurrentName(), juce::String ("Live Opener"));
            expect (! (bool) p2.getAPVTS().state.getProperty (VOCAudioProcessor::kUiAnimation, true));
        }

        beginTest ("Bypass on a heavy preset is click-free");
        {
            // mesma entrada em 3 instancias: processado fixo, bypass fixo e alternando a cada 0,2 s
            auto make = [&] (float bypassValue)
            {
                auto p = std::make_unique<VOCAudioProcessor>();
                p->setPlayConfigDetails (2, 2, 48000.0, 128);
                p->prepareToPlay (48000.0, 128);
                p->applyPresetTree (p->getPresetManager().loadTree (24), 24, false);   // Robot Gospel
                set (*p, "bypass", bypassValue);
                return p;
            };
            auto wet = make (0.0f), dry = make (1.0f), toggled = make (0.0f);
            const float wetStep = run (*wet, 48000.0, 128, 1.5).maxStep;
            const float dryStep = run (*dry, 48000.0, 128, 1.5).maxStep;
            int toggles = 0;
            const auto r = run (*toggled, 48000.0, 128, 1.5, false, [&] (int64_t pos)
            {
                if (pos > 0 && pos % 9600 < 128) set (*toggled, "bypass", (float) (++toggles & 1));
            });
            expect (toggles >= 5);
            expect (r.finite);
            const float reference = juce::jmax (wetStep, dryStep);
            logMessage ("   max step: toggling " + juce::String (r.maxStep, 3) + ", processed " + juce::String (wetStep, 3) + ", dry " + juce::String (dryStep, 3));
            expect (r.maxStep < reference * 1.25f + 0.01f, "bypass adds a click");
        }

        beginTest ("Silence after singing: output decays to digital silence (no noise, no denormals)");
        {
            VOCAudioProcessor p;
            set (p, "harmony", 80); set (p, "vocoder", 50);
            p.setPlayConfigDetails (2, 2, 48000.0, 256);
            p.prepareToPlay (48000.0, 256);
            run (p, 48000.0, 256, 1.0);
            juce::AudioBuffer<float> buf (2, 256);
            juce::MidiBuffer midi;
            float tail = 0.0f;
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < (int) (3.0 * 48000.0 / 256.0); ++b)
            {
                buf.clear();
                p.processBlock (buf, midi);
                if (b > (int) (2.0 * 48000.0 / 256.0))
                    tail = juce::jmax (tail, buf.getMagnitude (0, 0, 256));
            }
            const double cpu = 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 3.0;
            expectLessThan (tail, 1.0e-5f);
            expectLessThan (cpu, 15.0);
        }
    }
};

static ReleaseTests releaseTests;
