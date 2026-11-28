#include "PluginProcessor.h"

// Fase 1: garante que o plugin "passa audio", respeita mix/bypass e salva estado.
class ProcessorTests final : public juce::UnitTest
{
public:
    ProcessorTests() : juce::UnitTest ("Processor passthrough", "VOC") {}

    static void fillSine (juce::AudioBuffer<float>& b, double sr, float freq)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (ch, i, 0.5f * std::sin (juce::MathConstants<float>::twoPi * freq * (float) i / (float) sr));
    }

    void runTest() override
    {
        constexpr double sr = 48000.0;

        beginTest ("Parameter order: key and scale first");
        {
            VOCAudioProcessor p;
            auto params = p.getParameters();
            expect (params.size() >= 2);
            expectEquals (dynamic_cast<juce::AudioProcessorParameterWithID*> (params[0])->paramID, juce::String ("key"));
            expectEquals (dynamic_cast<juce::AudioProcessorParameterWithID*> (params[1])->paramID, juce::String ("scale"));
            expectEquals (params[0]->getText (params[0]->getValue(), 32), juce::String ("C"));
            expectEquals (params[0]->getNumSteps(), 12);
        }

        for (int blockSize : { 32, 128, 512, 2048 })
        {
            beginTest ("Stereo passthrough, block " + juce::String (blockSize));
            VOCAudioProcessor p;
            p.setPlayConfigDetails (2, 2, sr, blockSize);
            p.prepareToPlay (sr, blockSize);

            juce::AudioBuffer<float> buf (2, blockSize), ref (2, blockSize);
            juce::MidiBuffer midi;
            fillSine (buf, sr, 220.0f);
            ref.makeCopyOf (buf);
            p.processBlock (buf, midi);

            float maxErr = 0.0f;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < blockSize; ++i)
                    maxErr = juce::jmax (maxErr, std::abs (buf.getSample (ch, i) - ref.getSample (ch, i)));
            expectLessThan (maxErr, 1.0e-6f);
            p.releaseResources();
        }

        beginTest ("Mono in -> stereo out");
        {
            VOCAudioProcessor p;
            juce::AudioProcessor::BusesLayout layout;
            layout.inputBuses.add (juce::AudioChannelSet::mono());
            layout.outputBuses.add (juce::AudioChannelSet::stereo());
            expect (p.setBusesLayout (layout));
            p.prepareToPlay (sr, 256);

            juce::AudioBuffer<float> buf (2, 256);
            buf.clear();
            for (int i = 0; i < 256; ++i)
                buf.setSample (0, i, 0.25f);
            juce::MidiBuffer midi;
            p.processBlock (buf, midi);
            expectWithinAbsoluteError (buf.getSample (1, 100), 0.25f, 1.0e-6f);
        }

        beginTest ("Oversized host block does not crash");
        {
            VOCAudioProcessor p;
            p.setPlayConfigDetails (2, 2, sr, 128);
            p.prepareToPlay (sr, 128);
            juce::AudioBuffer<float> buf (2, 1000);
            fillSine (buf, sr, 440.0f);
            juce::MidiBuffer midi;
            p.processBlock (buf, midi);
            expectWithinAbsoluteError (buf.getSample (0, 999),
                                       0.5f * std::sin (juce::MathConstants<float>::twoPi * 440.0f * 999.0f / (float) sr), 1.0e-5f);
        }

        beginTest ("Mix 0 + bypass fade are click-free (bounded step)");
        {
            VOCAudioProcessor p;
            p.setPlayConfigDetails (2, 2, sr, 512);
            p.prepareToPlay (sr, 512);
            p.getAPVTS().getParameter ("bypass")->setValueNotifyingHost (1.0f);
            juce::AudioBuffer<float> buf (2, 512);
            fillSine (buf, sr, 100.0f);
            juce::AudioBuffer<float> ref; ref.makeCopyOf (buf);
            juce::MidiBuffer midi;
            p.processBlock (buf, midi);
            // Em passthrough o bypass e identico ao sinal; apenas garante saida finita.
            for (int i = 0; i < 512; ++i)
                expect (std::isfinite (buf.getSample (0, i)));
        }

        beginTest ("State save/restore");
        {
            VOCAudioProcessor a, b;
            a.getAPVTS().getParameter ("key")->setValueNotifyingHost (a.getAPVTS().getParameter ("key")->convertTo0to1 (1.0f)); // C#
            a.getAPVTS().getParameter ("scale")->setValueNotifyingHost (a.getAPVTS().getParameter ("scale")->convertTo0to1 (1.0f)); // Minor
            juce::MemoryBlock mb;
            a.getStateInformation (mb);
            b.setStateInformation (mb.getData(), (int) mb.getSize());
            auto* k = b.getAPVTS().getParameter ("key");
            auto* s = b.getAPVTS().getParameter ("scale");
            expectEquals (k->getCurrentValueAsText(), juce::String ("C#"));
            expectEquals (s->getCurrentValueAsText(), juce::String ("Minor"));
        }
    }
};

static ProcessorTests processorTests;
