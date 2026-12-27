#include "PluginProcessor.h"

// Fase 7: presets de fabrica, gerenciador, Program Change, troca sem estalo e MIND.
class PresetTests final : public juce::UnitTest
{
public:
    PresetTests() : juce::UnitTest ("Presets / MIND", "VOC") {}

    using ParamMap = voc::presets::ParamMap;
    static constexpr double sr = 48000.0;

    static void setParam (VOCAudioProcessor& p, const char* id, float value)
    {
        auto* prm = p.getAPVTS().getParameter (id);
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
    }
    static float getParam (VOCAudioProcessor& p, const juce::String& id)
    {
        auto* prm = p.getAPVTS().getParameter (id);
        return prm->convertFrom0to1 (prm->getValue());
    }

    /** Processa uma "voz" sintetica (220 Hz com harmonicos); devolve pico e RMS da saida e o maior salto entre amostras. */
    struct Stats { float peak = 0.0f, rms = 0.0f, maxStep = 0.0f; bool finite = true; };
    static Stats run (VOCAudioProcessor& p, double seconds, double& phase, float amp = 0.3f, bool tasks = false)
    {
        Stats st;
        juce::AudioBuffer<float> buf (2, 256);
        juce::MidiBuffer midi;
        double sum = 0.0; int64_t count = 0;
        float last = 0.0f;
        const int blocks = (int) (seconds * sr / 256.0);
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < 256; ++i)
            {
                phase += 2.0 * juce::MathConstants<double>::pi * 220.0 / sr;
                const float s = amp * (float) (std::sin (phase) + 0.4 * std::sin (2.0 * phase) + 0.2 * std::sin (3.0 * phase)) / 1.6f;
                buf.setSample (0, i, s); buf.setSample (1, i, s);
            }
            p.processBlock (buf, midi);
            for (int i = 0; i < 256; ++i)
            {
                const float y = buf.getSample (0, i);
                if (! std::isfinite (y)) st.finite = false;
                st.peak = juce::jmax (st.peak, std::abs (y));
                st.maxStep = juce::jmax (st.maxStep, std::abs (y - last));
                last = y;
                sum += (double) y * y; ++count;
            }
            if (tasks && b % 8 == 0) p.runMessageThreadTasks();
        }
        st.rms = (float) std::sqrt (sum / (double) juce::jmax<int64_t> (1, count));
        return st;
    }

    void runTest() override
    {
        auto tempRoot = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("VOCPresetTests_" + juce::String (juce::Random::getSystemRandom().nextInt()));

        beginTest ("Factory presets: 6 categories x 8, valid parameters, unique names, original numbering kept");
        {
            VOCAudioProcessor p;
            auto& pm = p.getPresetManager();
            expectEquals (pm.getNumFactoryPresets(), 48);
            // numeros de Program Change das categorias originais nao mudam com a categoria SPACE (v1.1)
            expectEquals (pm.getPresets()[0].name, juce::String ("Glass Choir"));
            expectEquals (pm.getPresets()[8].name, juce::String ("Timber Stack"));
            expectEquals (pm.getPresets()[16].name, juce::String ("Folk Ghost"));
            expectEquals (pm.getPresets()[24].name, juce::String ("Robot Gospel"));
            expectEquals (pm.getPresets()[31].name, juce::String ("Night Runner"));
            expectEquals (pm.getPresets()[32].category, juce::String ("SPACE"));
            expectEquals (pm.getPresets()[39].name, juce::String ("Solar Wind"));
            expectEquals (pm.getPresets()[40].category, juce::String ("HARMONY LAB"));
            std::map<juce::String, int> perCat;
            juce::StringArray names;
            for (int i = 0; i < pm.getNumFactoryPresets(); ++i)
            {
                const auto& info = pm.getPresets()[i];
                ++perCat[info.category];
                expect (! names.contains (info.name), "duplicate name " + info.name);
                names.add (info.name);
                auto tree = pm.loadTree (i);
                expect (tree.isValid(), info.name);
                for (const auto& c : tree)
                {
                    const auto id = c.getProperty ("id").toString();
                    auto* prm = p.getAPVTS().getParameter (id);
                    expect (prm != nullptr, info.name + ": unknown parameter " + id);
                    expect (! voc::presets::isSetupParam (id) && ! voc::presets::isKeyParam (id), info.name + ": must not store " + id);
                    if (prm != nullptr)
                    {
                        const float v = (float) (double) c.getProperty ("value");
                        const auto& r = prm->getNormalisableRange();
                        expect (v >= r.start - 1.0e-4f && v <= r.end + 1.0e-4f, info.name + ": " + id + " out of range");
                    }
                }
            }
            for (auto* cat : { "POP", "ALTERNATIVE", "INDIE", "ELECTRONIC", "SPACE", "HARMONY LAB" })
                expect (perCat[cat] >= 8, juce::String ("category ") + cat);
            expectEquals (p.getNumPrograms(), 48);
            expect (p.getProgramName (0).startsWith ("POP"));
        }

        beginTest ("Every factory preset sounds: finite, below the limiter ceiling, not silent");
        {
            VOCAudioProcessor p;
            p.setPlayConfigDetails (2, 2, sr, 256);
            p.prepareToPlay (sr, 256);
            double phase = 0.0;
            for (int i = 0; i < p.getPresetManager().getNumFactoryPresets(); ++i)
            {
                p.applyPresetTree (p.getPresetManager().loadTree (i), i, false);
                const auto st = run (p, 0.6, phase);
                const auto name = p.getPresetManager().getPresets()[i].name;
                expect (st.finite, name + ": non-finite output");
                expect (st.peak <= 0.99f, name + ": peak " + juce::String (st.peak));
                expect (st.rms > 0.003f, name + ": too quiet " + juce::String (st.rms));
            }
        }

        beginTest ("Key lock: presets keep KEY/SCALE; missing parameters go back to default");
        {
            VOCAudioProcessor p;
            auto& pm = p.getPresetManager();
            setParam (p, "key", 5); setParam (p, "scale", 1);
            setParam (p, "reverbMix", 80); setParam (p, "delayOn", 1);

            ParamMap m = pm.currentParams();
            m["key"] = 2; m["scale"] = 0;
            auto withKey = pm.makeTree (m, "Keyed", "USER");

            auto st = p.getMindSettings();
            st.locks = 1u << voc::presets::LockKey;
            p.setMindSettings (st);
            p.applyPresetTree (withKey, -1, false);
            expectEquals ((int) getParam (p, "key"), 5);
            expectEquals ((int) getParam (p, "scale"), 1);

            st.locks = 0;
            p.setMindSettings (st);
            p.applyPresetTree (withKey, -1, false);
            expectEquals ((int) getParam (p, "key"), 2);

            // fabrica nao tem tonalidade: nunca mexe nela, mesmo destravado
            setParam (p, "key", 9);
            p.loadPreset (0);   // sem audio preparado: aplica na hora
            expectEquals ((int) getParam (p, "key"), 9);
            expectWithinAbsoluteError (getParam (p, "reverbMix"), 18.0f, 0.01f);
            expectEquals ((int) getParam (p, "delayOn"), 0);   // ausente -> padrao
            expectEquals (pm.getCurrentName(), juce::String ("Glass Choir"));
            expect (! pm.isModified());
            setParam (p, "harmony", 10);
            expect (pm.isModified());
        }

        beginTest ("User presets: save, categories, favorites, rename, delete");
        {
            VOCAudioProcessor p;
            auto& pm = p.getPresetManager();
            pm.useTrash = false;
            pm.setRootFolder (tempRoot);
            setParam (p, "harmony", 42);
            expect (pm.save ("My Stack", "LIVE SET"));
            expect (tempRoot.getChildFile ("LIVE SET").getChildFile ("My Stack.vocpreset").existsAsFile());
            expect (pm.getCategories().contains ("LIVE SET"));
            expect (pm.createCategory ("DEMOS"));
            expect (pm.getCategories().contains ("DEMOS"));
            const int idx = pm.indexOf ("LIVE SET", "My Stack");
            expect (idx >= pm.getNumFactoryPresets());
            expectEquals (pm.getCurrentName(), juce::String ("My Stack"));

            pm.toggleFavorite (idx);
            pm.toggleFavorite (3);   // fabrica tambem pode ser favorito
            {
                VOCAudioProcessor p2;
                auto& pm2 = p2.getPresetManager();
                pm2.setRootFolder (tempRoot);
                const int i2 = pm2.indexOf ("LIVE SET", "My Stack");
                expect (i2 >= 0 && pm2.getPresets()[i2].favorite);
                expect (pm2.getPresets()[3].favorite);
                setParam (p2, "harmony", 0);
                p2.loadPreset (i2);
                expectWithinAbsoluteError (getParam (p2, "harmony"), 42.0f, 0.01f);
            }

            expect (pm.rename (idx, "Stack Two"));
            const int renamed = pm.indexOf ("LIVE SET", "Stack Two");
            expect (renamed >= 0 && pm.getPresets()[renamed].favorite, "favorite survives rename");
            expect (! tempRoot.getChildFile ("LIVE SET").getChildFile ("My Stack.vocpreset").exists());
            expect (! pm.rename (0, "Nope"), "factory presets cannot be renamed");
            expect (pm.remove (renamed));
            expectEquals (pm.indexOf ("LIVE SET", "Stack Two"), -1);
            expect (! pm.remove (0), "factory presets cannot be deleted");
            expect (! pm.save ("   ", "X"));
        }

        beginTest ("Program Change loads presets with a click-free crossfade");
        {
            VOCAudioProcessor p;
            p.setPlayConfigDetails (2, 2, sr, 256);
            p.prepareToPlay (sr, 256);
            double phase = 0.0;
            run (p, 0.5, phase);
            const float naturalStep = run (p, 0.2, phase).maxStep;

            juce::AudioBuffer<float> buf (2, 256);
            buf.clear();
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::programChange (1, 26), 0);   // ELECTRONIC
            p.processBlock (buf, midi);
            p.runMessageThreadTasks();
            expect (p.isPresetChangePending(), "waits for the fade-out");

            const auto st = run (p, 0.6, phase, 0.3f, true);
            expect (! p.isPresetChangePending());
            expectEquals (p.getPresetManager().getCurrentIndex(), 26);
            expectEquals (p.getPresetManager().getCurrentCategory(), juce::String ("ELECTRONIC"));
            expectEquals (p.getCurrentProgram(), 26);
            // sem estalo: nenhum salto entre amostras maior que o do proprio sinal (com folga)
            expect (st.maxStep < juce::jmax (0.08f, naturalStep * 3.0f), "step " + juce::String (st.maxStep) + " vs " + juce::String (naturalStep));
            expect (st.finite);
        }

        beginTest ("Preset name survives save/restore of the project");
        {
            juce::MemoryBlock block;
            {
                VOCAudioProcessor p;
                p.loadPreset (10);
                p.getStateInformation (block);
            }
            VOCAudioProcessor p2;
            p2.setStateInformation (block.getData(), (int) block.getSize());
            expectEquals (p2.getPresetManager().getCurrentIndex(), 10);
            expect (! p2.getPresetManager().isModified());
        }

        // ====================================================================== MIND
        beginTest ("MIND: 400 generations stay inside safe ranges and respect locks");
        {
            VOCAudioProcessor p;
            auto& pm = p.getPresetManager();
            voc::presets::MindEngine engine (p.getAPVTS());
            const auto templates = pm.factoryTemplates();
            juce::Random rng (1234);
            voc::presets::KeyDetector::Result noKey;

            int failures = 0;
            for (int n = 0; n < 400 && failures < 10; ++n)
            {
                if (n % 20 == 0) p.loadPreset (rng.nextInt (48));
                const auto current = pm.currentParams();
                voc::presets::MindEngine::Settings s;
                s.category = rng.nextInt (5);
                s.intensity = rng.nextFloat();
                s.locks = (juce::uint32) rng.nextInt (1 << voc::presets::NumLockGroups);
                const auto out = engine.generate (current, templates, s, noKey, rng);

                for (auto& [id, v] : out)
                {
                    auto* prm = p.getAPVTS().getParameter (id);
                    const auto& r = prm->getNormalisableRange();
                    if (! (v >= r.start - 1.0e-4f && v <= r.end + 1.0e-4f && std::isfinite (v))) { ++failures; expect (false, id + " out of range"); }
                    const int g = voc::presets::lockGroupFor (id);
                    const bool locked = g < 0 || g == voc::presets::LockKey || (s.locks & (1u << g)) != 0;
                    if (locked && std::abs (prm->convertTo0to1 (v) - prm->convertTo0to1 (current.at (id))) > 1.0e-4f)
                    { ++failures; expect (false, id + " changed although locked"); }
                }
                auto unlocked = [&] (int g) { return (s.locks & (1u << g)) == 0 && s.intensity > 0.0f; };
                if (unlocked (voc::presets::LockMix))
                    expect (out.at ("output") <= 1.5f && out.at ("leadLevel") <= 0.001f && out.at ("mix") >= 50.0f, "mix safety");
                if (unlocked (voc::presets::LockFx))
                    expect (out.at ("limiter") > 0.5f && out.at ("reverbMix") <= 40.0f && out.at ("delayFeedback") <= 60.0f
                            && out.at ("driveAmount") <= 18.0f && out.at ("orbitMix") <= 45.0f && out.at ("orbitFeedback") <= 88.0f
                            && out.at ("orbitFreeze") < 0.5f, "fx safety");
                if (unlocked (voc::presets::LockHarmony))
                {
                    const int hm = (int) out.at ("harmonyMode");
                    expect (hm == 0 || hm == 2 || hm == 3, "harmony mode stays in key");
                    if (hm == 0)
                        for (int v = 1; v <= 4; ++v)
                            expect (voc::presets::MindEngine::isSafeInterval ((int) out.at ("v" + juce::String (v) + "Interval")), "consonant interval");
                }
                if (unlocked (voc::presets::LockMod))
                    for (auto* d : { "lfo1Dest", "lfo2Dest", "envDest" })
                        expect ((int) out.at (d) != 1 && (int) out.at (d) != 2, "no pitch/formant modulation");
            }
            expectEquals (failures, 0);
        }

        beginTest ("MIND: intensity 0 changes nothing, higher intensity changes more; categories are respected");
        {
            VOCAudioProcessor p;
            auto& pm = p.getPresetManager();
            voc::presets::MindEngine engine (p.getAPVTS());
            const auto templates = pm.factoryTemplates();
            juce::Random rng (99);
            voc::presets::KeyDetector::Result noKey;
            p.loadPreset (16);   // INDIE
            const auto current = pm.currentParams();

            auto distance = [&] (const ParamMap& a)
            {
                double d = 0.0;
                for (auto& [id, v] : a)
                {
                    auto* prm = p.getAPVTS().getParameter (id);
                    d += std::abs (prm->convertTo0to1 (v) - prm->convertTo0to1 (current.at (id)));
                }
                return d;
            };
            voc::presets::MindEngine::Settings s;
            s.locks = 0;
            s.intensity = 0.0f;
            expectWithinAbsoluteError (distance (engine.generate (current, templates, s, noKey, rng)), 0.0, 1.0e-3);

            double low = 0.0, high = 0.0;
            for (int n = 0; n < 30; ++n)
            {
                s.intensity = 0.15f; low += distance (engine.generate (current, templates, s, noKey, rng));
                s.intensity = 1.0f;  high += distance (engine.generate (current, templates, s, noKey, rng));
            }
            expect (low * 2.5 < high, "low " + juce::String (low) + " high " + juce::String (high));

            s.intensity = 1.0f;
            for (int n = 0; n < 20; ++n)
            {
                s.category = voc::presets::MindEngine::Electronic;
                expect (engine.generate (current, templates, s, noKey, rng).at ("retune") <= 2.01f, "electronic = hard tune");
                s.category = voc::presets::MindEngine::Indie;
                expect (engine.generate (current, templates, s, noKey, rng).at ("retune") >= 49.9f, "indie = natural");
                s.category = voc::presets::MindEngine::Alternative;
                expect (engine.generate (current, templates, s, noKey, rng).at ("formant") <= -1.99f, "alt = low formant");
            }
        }

        beginTest ("Key detection from the voice suggests KEY/SCALE; MIND uses it only when KEY is unlocked");
        {
            auto feed = [] (voc::presets::KeyDetector& kd, std::initializer_list<std::pair<int, float>> melody, int repeats)
            {
                for (int r = 0; r < repeats; ++r)
                    for (auto [note, sec] : melody)
                        kd.addNote ((float) note, sec);
            };
            {
                voc::presets::KeyDetector kd;
                expect (! kd.estimate().valid, "needs time");
                // A menor: A C E | G F E D | C B A
                feed (kd, { { 57, 0.6f }, { 60, 0.3f }, { 64, 0.4f }, { 67, 0.2f }, { 65, 0.2f }, { 64, 0.3f }, { 62, 0.2f },
                            { 60, 0.3f }, { 59, 0.2f }, { 57, 0.8f } }, 2);
                const auto r = kd.estimate();
                expect (r.valid);
                expectEquals (r.key, 9);
                expectEquals (r.scale, 1);
            }
            {
                voc::presets::KeyDetector kd;
                // G maior: G B D | C B A | F# G
                feed (kd, { { 67, 0.6f }, { 71, 0.4f }, { 74, 0.5f }, { 72, 0.2f }, { 71, 0.3f }, { 69, 0.2f }, { 66, 0.2f }, { 67, 0.8f } }, 2);
                const auto r = kd.estimate();
                expect (r.valid);
                expectEquals (r.key, 7);
                expectEquals (r.scale, 0);
            }

            VOCAudioProcessor p;
            setParam (p, "key", 0); setParam (p, "scale", 0);
            feed (p.getKeyDetector(), { { 57, 0.6f }, { 60, 0.3f }, { 64, 0.4f }, { 62, 0.2f }, { 57, 0.8f } }, 3);
            auto s = p.getMindSettings();
            s.intensity = 1.0f;
            s.locks = 1u << voc::presets::LockKey;
            p.setMindSettings (s);
            p.mindGenerate (false);
            expectEquals ((int) getParam (p, "key"), 0, "KEY locked");
            s.locks = 0; s.autoKey = true;
            p.setMindSettings (s);
            p.mindGenerate (false);
            expectEquals ((int) getParam (p, "key"), 9);
            expectEquals ((int) getParam (p, "scale"), 1);
            expectEquals (p.getPresetManager().getCurrentCategory(), juce::String ("MIND"));
            setParam (p, "key", 2);
            expect (p.applyKeySuggestion());
            expectEquals ((int) getParam (p, "key"), 9);
        }

        beginTest ("MIND history: undo/redo through the last 16 generated presets");
        {
            VOCAudioProcessor p;
            auto& pm = p.getPresetManager();
            p.loadPreset (0);
            const float originHarmony = getParam (p, "harmony");
            std::vector<juce::String> names;
            for (int i = 0; i < 20; ++i)
            {
                p.mindGenerate (false);
                names.push_back (pm.getCurrentName());
            }
            expectEquals (pm.getHistorySize(), 17);
            expect (! pm.canRedo());
            int undos = 0;
            while (p.mindUndo()) ++undos;
            p.runMessageThreadTasks();
            expectEquals (undos, 16);
            expectEquals (pm.getCurrentName(), names[3], "oldest kept = 4th generation");
            expect (p.mindRedo());
            p.runMessageThreadTasks();
            expectEquals (pm.getCurrentName(), names[4]);
            p.mindGenerate (false);
            expect (! pm.canRedo(), "new generation drops the redo branch");
            juce::ignoreUnused (originHarmony);
        }

        beginTest ("MIND results sound safe (finite, under the ceiling)");
        {
            VOCAudioProcessor p;
            p.setPlayConfigDetails (2, 2, sr, 256);
            p.prepareToPlay (sr, 256);
            auto s = p.getMindSettings();
            s.intensity = 1.0f;
            s.locks = 1u << voc::presets::LockKey;
            p.setMindSettings (s);
            double phase = 0.0;
            for (int i = 0; i < 16; ++i)
            {
                p.mindGenerate (false);
                const auto st = run (p, 0.4, phase);
                expect (st.finite && st.peak <= 0.99f, p.getPresetManager().getCurrentName() + " peak " + juce::String (st.peak));
            }
        }

        tempRoot.deleteRecursively();
    }
};

static PresetTests presetTests;
