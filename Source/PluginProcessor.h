#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Parameters.h"
#include "dsp/PitchDetector.h"
#include "dsp/PsolaAnalyzer.h"
#include "dsp/PsolaVoice.h"
#include "dsp/HarmonyEngine.h"
#include "dsp/Arpeggiator.h"
#include "dsp/PitchCorrector.h"
#include "dsp/MidiNoteTracker.h"
#include "dsp/CarrierSynth.h"
#include "dsp/Vocoder.h"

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
    void processChunk (juce::AudioBuffer<float>& buffer, int start, int n, int mainInputs, int scOffset, int scChannels, double chunkPpq);
    void readBlockParameters();
    void updateHarmonyVoices (int n);
    void renderVocoder (const juce::AudioBuffer<float>& buffer, int start, int n, int scOffset, int scChannels);
    void updateSynthNotes();

    // Deriva aleatoria suave (humanize/coro), uma por voz do pool
    struct Drift
    {
        float pitch = 0.0f, pitchTarget = 0.0f, time = 0.0f, timeTarget = 0.0f;
        int countdown = 0;
    };
    float nextRandom() noexcept; // -1..1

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
    std::atomic<float>* harmonyParam = nullptr;
    std::atomic<float>* formantParam = nullptr;
    std::atomic<float>* leadLevelParam = nullptr;
    std::atomic<float>* harmonyModeParam = nullptr;
    std::atomic<float>* chordRootParam = nullptr;
    std::atomic<float>* chordTypeParam = nullptr;
    std::atomic<float>* chordVoicingParam = nullptr;
    std::atomic<float>* chordRegisterParam = nullptr;
    std::atomic<float>* glideParam = nullptr;
    std::atomic<float>* freezeParam = nullptr;
    std::atomic<float>* velSensParam = nullptr;
    std::atomic<float>* choirSizeParam = nullptr;
    std::atomic<float>* choirDetuneParam = nullptr;
    std::atomic<float>* choirTimingParam = nullptr;
    std::atomic<float>* choirSpreadParam = nullptr;
    std::atomic<float>* arpModeParam = nullptr;
    std::atomic<float>* arpDirParam = nullptr;
    std::atomic<float>* arpRateParam = nullptr;
    struct VoiceParams
    {
        std::atomic<float>* on = nullptr; std::atomic<float>* interval = nullptr;
        std::atomic<float>* level = nullptr; std::atomic<float>* pan = nullptr;
        std::atomic<float>* octave = nullptr; std::atomic<float>* detune = nullptr;
        std::atomic<float>* formant = nullptr; std::atomic<float>* humanize = nullptr;
    };
    VoiceParams voiceParams[voc::kNumHarmonyVoices];
    struct SynthParams
    {
        std::atomic<float>* vocoder = nullptr; std::atomic<float>* style = nullptr;
        std::atomic<float>* carrier = nullptr; std::atomic<float>* notes = nullptr;
        std::atomic<float>* bands = nullptr; std::atomic<float>* attack = nullptr;
        std::atomic<float>* release = nullptr; std::atomic<float>* emphasis = nullptr;
        std::atomic<float>* dynamics = nullptr; std::atomic<float>* sibilance = nullptr;
        std::atomic<float>* sibMode = nullptr;
        std::atomic<float>* wave1 = nullptr; std::atomic<float>* oct1 = nullptr; std::atomic<float>* level1 = nullptr;
        std::atomic<float>* wave2 = nullptr; std::atomic<float>* oct2 = nullptr; std::atomic<float>* semi2 = nullptr;
        std::atomic<float>* fine2 = nullptr; std::atomic<float>* level2 = nullptr; std::atomic<float>* pw = nullptr;
        std::atomic<float>* unison = nullptr; std::atomic<float>* detune = nullptr; std::atomic<float>* spread = nullptr;
        std::atomic<float>* sub = nullptr; std::atomic<float>* noise = nullptr; std::atomic<float>* noiseColor = nullptr;
        std::atomic<float>* tone = nullptr; std::atomic<float>* synthAttack = nullptr; std::atomic<float>* synthRelease = nullptr;
        std::atomic<float>* porta = nullptr; std::atomic<float>* portaMode = nullptr; std::atomic<float>* bendRange = nullptr;
    } sp;
    std::atomic<float>* mixParam    = nullptr;
    std::atomic<float>* outputParam = nullptr;
    juce::AudioParameterBool* bypassParam = nullptr;

    // DSP
    voc::dsp::PitchDetector detector;
    voc::dsp::PsolaAnalyzer analyzer;
    voc::dsp::PsolaVoice leadVoice;
    static constexpr int kChoirMax = 8;
    static constexpr int kPoolSize = voc::dsp::HarmonyEngine::kSlots * kChoirMax;
    static constexpr int kMaxActiveVoices = 32; // limite de CPU (harmonias x coro)
    voc::dsp::PsolaVoice harmonyPool[kPoolSize];
    Drift drift[kPoolSize];
    uint32_t rngState = 0x9E3779B9u;

    voc::dsp::HarmonyEngine harmonyEngine;
    voc::dsp::HarmonyEngine::Settings harmonySettings;
    voc::dsp::Arpeggiator arp;
    std::array<int, voc::dsp::HarmonyEngine::kStrips> channelNote {};
    std::array<float, voc::dsp::HarmonyEngine::kStrips> channelVel {};

    // Vocoder / carrier synth
    voc::dsp::CarrierSynth synth;
    voc::dsp::CarrierSynth::Settings synthSettings;
    voc::dsp::Vocoder vocoder;
    voc::dsp::Vocoder::Settings vocoderSettings;
    enum class SynthNoteSource { Auto = 0, Voice, Midi, VoiceHarmony };
    SynthNoteSource synthNoteSource = SynthNoteSource::Auto;
    bool carrierFromSidechain = false;
    float vocoderAmount = 0.0f, pitchBend = 0.0f, bendRangeSt = 2.0f;
    juce::SmoothedValue<float> vocoderSmoothed;
    const std::array<voc::dsp::HarmonyEngine::Slot, voc::dsp::HarmonyEngine::kSlots>* currentSlots = nullptr;
    std::vector<float> scRing[2];
    int64_t scPos = -1;
    int scMask = 0;

    // Valores do bloco
    float harmonyAmount = 0.0f, leadGain = 1.0f, leadFormantRatio = 1.0f;
    int choirSize = 1; float choirDetune = 0.0f, choirTimingMs = 0.0f, choirSpread = 0.0f;
    int arpOctaves = 0, arpRateIdx = 3; voc::dsp::Arpeggiator::Direction arpDir {};
    bool hostPlaying = false; double hostBpm = 120.0;
    int arpNote = -1;
    float lastDetectedMidi = 60.0f;
    voc::dsp::PitchCorrector corrector;
    voc::dsp::MidiNoteTracker midiNotes;
    voc::dsp::PitchCorrector::Settings correctorSettings;

    juce::SmoothedValue<float> mixSmoothed, gainSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> bypassFade; // 1 = processado, 0 = bypass

    static constexpr int kChunk = 64;
    juce::HeapBlock<float> monoChunk, leadChunk[2], harmChunk[2], vocChunk[2], carChunk[2], modChunk;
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
