#include <cstring>
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

#include "PluginEditor.h"
#include "ui/EqGraph.h"

static voc::ui::EqGraph* findEq (juce::Component& c)
{
    for (auto* k : c.getChildren())
    {
        if (auto* e = dynamic_cast<voc::ui::EqGraph*> (k)) return e;
        if (auto* e = findEq (*k)) return e;
    }
    return nullptr;
}

// Renderiza o editor em PNG (usado para revisar a UI sem abrir uma DAW).
static int snapshot (const juce::File& dir, float scale)
{
    VOCAudioProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 256);
    p.prepareToPlay (48000.0, 256);
    p.getAPVTS().getParameter ("key")->setValueNotifyingHost (p.getAPVTS().getParameter ("key")->convertTo0to1 (1.0f));
    p.getAPVTS().getParameter ("scale")->setValueNotifyingHost (p.getAPVTS().getParameter ("scale")->convertTo0to1 (1.0f));
    p.applyPresetTree (p.getPresetManager().loadTree (0), 0, false);
    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor());
    auto* ed = dynamic_cast<VOCAudioProcessorEditor*> (base.get());
    ed->setSize (juce::roundToInt (960 * scale), juce::roundToInt (560 * scale));
    auto& rack = ed->getRack();

    // "canta" uma frase sintetica (vogal com vibrato e pausas) para animar o capacete
    juce::AudioBuffer<float> buf (2, 256);
    juce::MidiBuffer midi;
    double phase = 0.0;
    for (int frame = 0; frame < 100; ++frame)
    {
        const bool sing = (frame / 8) % 5 != 0;
        const float amp = sing ? 0.05f + 0.25f * std::abs (std::sin ((float) frame * 0.37f)) : 0.0f;
        for (int b = 0; b < 6; ++b)
        {
            for (int i = 0; i < 256; ++i)
            {
                phase += 2.0 * juce::MathConstants<double>::pi * 220.0 / 48000.0;
                const float s = amp * (float) (std::sin (phase) + 0.5 * std::sin (2.0 * phase) + 0.25 * std::sin (3.0 * phase));
                buf.setSample (0, i, s); buf.setSample (1, i, s);
            }
            p.processBlock (buf, midi);
        }
        rack.tick (1.0f / 30.0f);
    }

    auto save = [&] (const juce::String& name)
    {
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        auto f = dir.getChildFile (name);
        f.deleteFile();
        juce::FileOutputStream os (f);
        png.writeImageToStream (img, os);
        std::printf ("saved %s\n", f.getFullPathName().toRawUTF8());
    };

    save ("editor_main.png");
    const char* pages[] { "pitch", "harmony", "voices", "synth", "vocoder", "mod", "fx", "eq", "setup", "mind" };
    for (int pg = 0; pg < 10; ++pg)
    {
        if (juce::String (pages[pg]) == "eq")   // exemplo de EQ de voz
        {
            auto set = [&p] (const char* id, float v) { auto* q = p.getAPVTS().getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
            set ("eqOn", 1);
            set ("eqB1On", 1); set ("eqB1Type", 2); set ("eqB1Freq", 90); set ("eqB1Slope", 3);
            set ("eqB2On", 1); set ("eqB2Freq", 320); set ("eqB2Gain", -4); set ("eqB2Q", 1.2f);
            set ("eqB3On", 1); set ("eqB3Freq", 3200); set ("eqB3Gain", 3.5f);
            set ("eqB4On", 1); set ("eqB4Type", 3); set ("eqB4Freq", 10000); set ("eqB4Gain", 5);
        }
        rack.openDrawer (pg);
        if (juce::String (pages[pg]) == "eq")
            if (auto* eq = findEq (rack)) eq->selectBand (2);
        for (int i = 0; i < 40; ++i) rack.tick (1.0f / 30.0f);
        save (juce::String ("editor_drawer_") + pages[pg] + ".png");
        if (juce::String (pages[pg]) == "fx")
        {
            rack.scrollDrawerToEnd();
            save ("editor_drawer_fx_end.png");
        }
    }
    base.reset();
    return 0;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    if (argc >= 2 && juce::String (argv[1]) == "--bench")
    {
        // pior caso (tudo ligado), 48 kHz / 128 amostras: para perfilar com "sample"/Instruments
        const double seconds = argc >= 3 ? juce::String (argv[2]).getDoubleValue() : 10.0;
        const int mode = argc >= 4 ? juce::String (argv[3]).getIntValue() : 0;
        VOCAudioProcessor p;
        auto set = [&p] (const char* id, float v) { auto* q = p.getAPVTS().getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
        set ("liveMode", (float) mode);
        set ("harmony", 80); set ("v3On", 1); set ("v4On", 1); set ("choirSize", 4);
        set ("vocoder", 60); set ("vocoderBands", 4); set ("synthNotes", 3); set ("osc1Wave", 5); set ("osc2Wave", 5);
        for (auto* id : { "chorusOn", "driveOn", "filterOn", "delayOn", "reverbOn" }) set (id, 1);
        set ("reverbType", 2); set ("lfo1Dest", 3); set ("lfo1Amount", 30); set ("vibratoDepth", 20);
        p.setPlayConfigDetails (2, 2, 48000.0, 128);
        p.prepareToPlay (48000.0, 128);
        juce::AudioBuffer<float> buf (2, 128);
        juce::MidiBuffer midi;
        double phase = 0.0;
        const int blocks = (int) (seconds * 48000.0 / 128.0);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < 128; ++i)
            {
                phase += 2.0 * juce::MathConstants<double>::pi * 220.0 / 48000.0;
                const float s = 0.3f * (float) (std::sin (phase) + 0.4 * std::sin (2.0 * phase));
                buf.setSample (0, i, s); buf.setSample (1, i, s);
            }
            p.processBlock (buf, midi);
        }
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        std::printf ("bench: %.2f %% of one core (mode %d)\n", 100.0 * ms / (seconds * 1000.0), mode);
        return 0;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--preset-hashes")
    {
        // "impressao digital" do som de cada preset de fabrica (para provar que uma mudanca nao altera presets)
        VOCAudioProcessor probe;
        const int count = probe.getPresetManager().getPresets().size();
        for (int idx = 0; idx < count; ++idx)
        {
            VOCAudioProcessor p;
            p.setPlayConfigDetails (2, 2, 48000.0, 256);
            p.prepareToPlay (48000.0, 256);
            p.applyPresetTree (p.getPresetManager().loadTree (idx), idx, false);
            juce::AudioBuffer<float> buf (2, 256);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100), 0);   // para presets MIDI Poly / MIDI notes
            uint64_t h = 1469598103934665603ull;
            double phase = 0.0, sum = 0.0;
            for (int b = 0; b < 375; ++b)   // 2 s
            {
                for (int i = 0; i < 256; ++i)
                {
                    const double t = (b * 256 + i) / 48000.0;
                    const double f = 220.0 * std::pow (2.0, 0.25 * std::sin (2.0 * juce::MathConstants<double>::pi * 5.0 * t) / 12.0);
                    phase += 2.0 * juce::MathConstants<double>::pi * f / 48000.0;
                    const float s = (std::fmod (t, 1.0) < 0.7 ? 0.25f : 0.0f) * (float) (std::sin (phase) + 0.5 * std::sin (2.0 * phase));
                    buf.setSample (0, i, s); buf.setSample (1, i, s);
                }
                p.processBlock (buf, midi);
                midi.clear();
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 256; ++i)
                    {
                        const float y = buf.getSample (c, i);
                        uint32_t bits; std::memcpy (&bits, &y, 4);
                        h = (h ^ bits) * 1099511628211ull;
                        sum += (double) y * y;
                    }
            }
            const auto& info = p.getPresetManager().getPresets()[idx];
            std::printf ("%02d %-12s %-18s rms=%.6f hash=%016llx\n", idx, info.category.toRawUTF8(), info.name.toRawUTF8(),
                         std::sqrt (sum / (375.0 * 512.0)), (unsigned long long) h);
        }
        return 0;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--dump-params")
    {
        VOCAudioProcessor p;
        for (auto* prm : p.getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
            {
                const auto& range = r->getNormalisableRange();
                juce::String extra;
                if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (r)) extra = c->choices.joinIntoString ("|");
                std::printf ("%s\t%g..%g\tdef=%g\t%s\t%s\n", r->getParameterID().toRawUTF8(), range.start, range.end,
                             r->convertFrom0to1 (r->getDefaultValue()), r->getLabel().toRawUTF8(), extra.toRawUTF8());
            }
        return 0;
    }
    if (argc >= 3 && juce::String (argv[1]) == "--snapshot")
        return snapshot (juce::File (juce::String (argv[2])), argc >= 4 ? (float) juce::String (argv[3]).getDoubleValue() : 1.0f);

    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    runner.runTestsInCategory ("VOC");

    int failures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
        failures += runner.getResult (i)->failures;

    std::printf ("\nVOC tests: %s (%d failure(s))\n", failures == 0 ? "PASSED" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
