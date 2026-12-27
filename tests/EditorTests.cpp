#include "PluginEditor.h"

// Fase 6: UI Vintage Rack, MIDI Learn e preferencias de UI.
class EditorTests final : public juce::UnitTest
{
public:
    EditorTests() : juce::UnitTest ("Editor / UI", "VOC") {}

    static void sendCC (VOCAudioProcessor& p, int cc, int value)
    {
        juce::AudioBuffer<float> buf (2, 256);
        buf.clear();
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::controllerEvent (1, cc, value), 0);
        p.processBlock (buf, midi);
        p.runMessageThreadTasks();
    }

    void runTest() override
    {
        beginTest ("Editor opens at 960x560 and every parameter has a control");
        {
            VOCAudioProcessor p;
            p.setPlayConfigDetails (2, 2, 48000.0, 256);
            p.prepareToPlay (48000.0, 256);
            std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor());
            auto* ed = dynamic_cast<VOCAudioProcessorEditor*> (base.get());
            expect (ed != nullptr);
            expectEquals (ed->getWidth(), 960);
            expectEquals (ed->getHeight(), 560);

            juce::StringArray covered;
            for (auto* l : ed->getRack().getLearnables())
                covered.addIfNotAlreadyThere (l->getParamID());

            juce::StringArray missing;
            for (auto* prm : p.getParameters())
                if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
                    // bandas e saida do EQ sao editadas no grafico da aba EQ
                    if (! covered.contains (r->getParameterID()) && ! r->getParameterID().startsWith ("eqB") && r->getParameterID() != "eqOutput")
                        missing.add (r->getParameterID());
            expect (missing.isEmpty(), "parameters without a UI control: " + missing.joinIntoString (", "));

            // escala 75% .. 200% mantendo a proporcao
            for (float s : { 0.75f, 1.5f, 2.0f })
            {
                ed->setSize (juce::roundToInt (960 * s), juce::roundToInt (560 * s));
                expectWithinAbsoluteError (ed->getRack().getTransform().mat00, s, 0.01f);
            }
            for (int i = 0; i < 30; ++i) ed->getRack().tick (1.0f / 30.0f);
        }

        beginTest ("UI scale and animation preference are restored with the project");
        {
            juce::MemoryBlock state;
            {
                VOCAudioProcessor p;
                std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
                ed->setSize (1440, 840);
                p.getAPVTS().state.setProperty (VOCAudioProcessor::kUiAnimation, false, nullptr);
                p.getStateInformation (state);
            }
            VOCAudioProcessor p2;
            p2.setStateInformation (state.getData(), (int) state.getSize());
            std::unique_ptr<juce::AudioProcessorEditor> ed2 (p2.createEditor());
            expectEquals (ed2->getWidth(), 1440);
            expect (! (bool) p2.getAPVTS().state.getProperty (VOCAudioProcessor::kUiAnimation, true));
        }

        beginTest ("MIDI Learn maps a CC to a parameter and is saved with the project");
        {
            juce::MemoryBlock state;
            {
                VOCAudioProcessor p;
                p.setPlayConfigDetails (2, 2, 48000.0, 256);
                p.prepareToPlay (48000.0, 256);

                p.startMidiLearn ("mix");
                expect (p.isMidiLearning ("mix"));
                sendCC (p, 21, 64);
                expect (! p.isMidiLearning ("mix"));
                expectEquals (p.getMidiLearnCC ("mix"), 21);

                sendCC (p, 21, 0);
                expectWithinAbsoluteError (p.getAPVTS().getParameter ("mix")->getValue(), 0.0f, 1.0e-4f);
                sendCC (p, 21, 127);
                expectWithinAbsoluteError (p.getAPVTS().getParameter ("mix")->getValue(), 1.0f, 1.0e-4f);

                // KEY por CC respeita os 12 passos
                p.startMidiLearn ("key");
                sendCC (p, 22, 1);
                sendCC (p, 22, 64);
                auto* key = p.getAPVTS().getParameter ("key");
                expectEquals (key->getCurrentValueAsText(), juce::String ("F#"));

                // outro CC nao mexe no parametro
                sendCC (p, 30, 0);
                expectWithinAbsoluteError (p.getAPVTS().getParameter ("mix")->getValue(), 1.0f, 1.0e-4f);

                // reaprender move o mapeamento (um CC por parametro)
                p.startMidiLearn ("mix");
                sendCC (p, 23, 10);
                expectEquals (p.getMidiLearnCC ("mix"), 23);
                sendCC (p, 21, 0);
                expect (p.getAPVTS().getParameter ("mix")->getValue() > 0.5f);

                p.getStateInformation (state);
            }
            VOCAudioProcessor p2;
            p2.setStateInformation (state.getData(), (int) state.getSize());
            expectEquals (p2.getMidiLearnCC ("mix"), 23);
            expectEquals (p2.getMidiLearnCC ("key"), 22);
            expect (! p2.getAPVTS().state.getChildWithName ("MIDI_LEARN").isValid(), "mapping must not leak into the parameter tree");

            p2.clearMidiLearn ("mix");
            expectEquals (p2.getMidiLearnCC ("mix"), -1);
        }

        beginTest ("Peak meter is lock-free and resets when read");
        {
            VOCAudioProcessor p;
            p.setPlayConfigDetails (2, 2, 48000.0, 256);
            p.prepareToPlay (48000.0, 256);
            juce::AudioBuffer<float> buf (2, 256);
            for (int i = 0; i < 256; ++i) { buf.setSample (0, i, 0.5f); buf.setSample (1, i, 0.5f); }
            juce::MidiBuffer midi;
            p.processBlock (buf, midi);
            expect (p.takeInputPeak() > 0.4f);
            expectEquals (p.takeInputPeak(), 0.0f);
        }
    }
};

static EditorTests editorTests;
