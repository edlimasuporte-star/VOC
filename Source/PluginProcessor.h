#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Parameters.h"
#include "dsp/PitchDetector.h"
#include "dsp/PsolaShifter.h"
#include "dsp/PitchCorrector.h"
#include "dsp/MidiNoteTracker.h"

class VOCAudioProcessor final : public juce::AudioProcessor,
                                private juce::Timer
{
public:
    VOCAudioProcessor();
    ~VOCAudioProcessor() override;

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

    //==============================================================================
    // Estado para a UI (leitura lock-free, escrito pelo thread de audio)
    struct Meters
    {
        std::atomic<float> outputLevel { 0.0f };
        std::atomic<float> inputLevel  { 0.0f };
        std::atomic<float> detectedHz  { 0.0f };
        std::atomic<float> detectedMidi{ 0.0f };
        std::atomic<int>   targetNote  { -1 };
        std::atomic<float> shiftSemitones { 0.0f };
        std::atomic<bool>  voiced      { false };
    };
    const Meters& getMeters() const noexcept { return meters; }
    float getOutputLevel() const noexcept { return meters.outputLevel.load (std::memory_order_relaxed); }

    static int latencyForSampleRate (double sr) noexcept { return (int) std::lround (sr * 0.009); }

private:
    void timerCallback() override;
    void handleMidi (const juce::MidiMessage& m) noexcept;
    void processChunk (juce::AudioBuffer<float>& buffer, int start, int n, int channels);

    juce::AudioProcessorValueTreeState apvts;

    // Parametros (ponteiros brutos, leitura atomica no audio thread)
    std::atomic<float>* keyParam = nullptr;
    std::atomic<float>* scaleParam = nullptr;
    std::atomic<float>* modeParam = nullptr;
    std::atomic<float>* retuneParam = nullptr;
    std::atomic<float>* humanizeParam = nullptr;
    std::atomic<float>* transposeParam = nullptr;
    std::atomic<float>* rangeParam = nullptr;
    std::atomic<float>* gateParam = nullptr;
    std::atomic<float>* keyFollowParam = nullptr;
    std::atomic<float>* keyFollowChParam = nullptr;
    std::atomic<float>* customParams[12] {};
    std::atomic<float>* mixParam    = nullptr;
    std::atomic<float>* outputParam = nullptr;
    juce::AudioParameterBool* bypassParam = nullptr;

    // DSP
    voc::dsp::PitchDetector detector;
    voc::dsp::PsolaShifter shifter;
    voc::dsp::PitchCorrector corrector;
    voc::dsp::MidiNoteTracker midiNotes;
    voc::dsp::PitchCorrector::Settings correctorSettings;

    juce::SmoothedValue<float> mixSmoothed, gainSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> bypassFade; // 1 = processado, 0 = bypass

    static constexpr int kChunk = 64;
    juce::HeapBlock<float> monoChunk, dryChunk[2];
    double currentSampleRate = 48000.0;
    int lastRange = -1;

    // Key Follow MIDI: o audio thread define a tonalidade na hora; o timer
    // (message thread) sincroniza o parametro para o host ver/automatizar.
    int keyOverride = -1;
    int keyOverrideAgeSamples = 0;
    int keyFollowChannelCache = 16;
    bool keyFollowEnabledCache = false;
    std::atomic<int> pendingHostKey { -1 };

    Meters meters;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VOCAudioProcessor)
};
