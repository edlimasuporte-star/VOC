#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

#include "PluginEditor.h"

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
    const char* pages[] { "pitch", "harmony", "voices", "synth", "vocoder", "mod", "fx", "setup", "mind" };
    for (int pg = 0; pg < 9; ++pg)
    {
        rack.openDrawer (pg);
        for (int i = 0; i < 40; ++i) rack.tick (1.0f / 30.0f);
        save (juce::String ("editor_drawer_") + pages[pg] + ".png");
    }
    base.reset();
    return 0;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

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
