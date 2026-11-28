#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Parameters.h"

class VOCAudioProcessor final : public juce::AudioProcessor
{
public:
    VOCAudioProcessor();
    ~VOCAudioProcessor() override = default;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Init"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }

    // Nivel RMS de saida para a UI (leitura lock-free).
    float getOutputLevel() const noexcept { return outputLevel.load (std::memory_order_relaxed); }

private:
    juce::AudioProcessorValueTreeState apvts;

    std::atomic<float>* mixParam    = nullptr;
    std::atomic<float>* outputParam = nullptr;
    juce::AudioParameterBool* bypassParam = nullptr;

    juce::SmoothedValue<float> mixSmoothed, gainSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> bypassFade; // 1 = processado, 0 = bypass

    juce::AudioBuffer<float> dryBuffer; // pre-alocado em prepareToPlay
    std::atomic<float> outputLevel { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VOCAudioProcessor)
};
