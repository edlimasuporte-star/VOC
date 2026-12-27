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
#include "dsp/Modulators.h"
#include "dsp/FxRack.h"
#include "presets/PresetManager.h"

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

    // Programas do host = presets de fabrica (lista fixa)
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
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
        std::atomic<float> inputPeak   { 0.0f };  // maximo desde a ultima leitura da UI (exchange)
        std::atomic<float> outputPeak  { 0.0f };
    };
    /** Le e zera o pico (chamado pela UI). */
    float takeInputPeak() noexcept  { return meters.inputPeak.exchange (0.0f, std::memory_order_relaxed); }
    float takeOutputPeak() noexcept { return meters.outputPeak.exchange (0.0f, std::memory_order_relaxed); }

    //==============================================================================
    // MIDI Learn (clique direito em qualquer controle). O audio thread so grava
    // atomics; os parametros sao alterados no message thread (timer).
    void startMidiLearn (const juce::String& paramID);
    void cancelMidiLearn() noexcept { learnTarget.store (-1); }
    void clearMidiLearn (const juce::String& paramID);
    /** CC mapeado para o parametro, ou -1. */
    int getMidiLearnCC (const juce::String& paramID) const;
    bool isMidiLearning (const juce::String& paramID) const;
    /** ID do parametro aguardando um CC (vazio se nenhum). */
    juce::String getMidiLearnTargetID() const;

    // Preferencias de UI salvas no projeto
    static constexpr const char* kUiAnimation = "uiAnimation";
    static constexpr const char* kUiScale     = "uiScale";

    //==============================================================================
    // Presets e MIND (message thread)
    voc::presets::PresetManager& getPresetManager() noexcept { return presetManager; }
    /** Carrega um preset da lista com crossfade (Program Change, UI, host). */
    void loadPreset (int index);
    void stepPreset (int delta);
    /** Aplica uma arvore de preset: fade de 10 ms, troca os valores, fade de volta. */
    void applyPresetTree (const juce::ValueTree& tree, int index, bool fade = true);
    bool isPresetChangePending() const noexcept { return pendingPreset.isValid(); }

    voc::presets::MindEngine::Settings getMindSettings() const;
    void setMindSettings (const voc::presets::MindEngine::Settings&);
    bool isKeyLocked() const { return (getMindSettings().locks & (1u << voc::presets::LockKey)) != 0; }
    /** Gera um preset novo (MIND). fade=false aplica na hora (testes). */
    void mindGenerate (bool fade = true);
    bool mindUndo();
    bool mindRedo();
    voc::presets::KeyDetector::Result getKeySuggestion() const { return keyDetector.estimate(); }
    float getKeyListenSeconds() const { return keyDetector.heardSeconds(); }
    bool applyKeySuggestion();
    /** Testes: alimenta o detector de tonalidade diretamente. */
    voc::presets::KeyDetector& getKeyDetector() noexcept { return keyDetector; }

    /** Tarefas do message thread (latencia, Key Follow, MIDI Learn). Chamado pelo timer; publico para testes. */
    void runMessageThreadTasks() { timerCallback(); }
    const Meters& getMeters() const noexcept { return meters; }
    float getOutputLevel() const noexcept { return meters.outputLevel.load (std::memory_order_relaxed); }

    /** Latencia do modo LIVE (9 ms). */
    static int latencyForSampleRate (double sr) noexcept { return (int) std::lround (sr * 0.009); }
    /** mode 0 = LIVE (9 ms), 1 = STUDIO (29 ms, dentro do limite de 30 ms). */
    static int latencyForMode (double sr, int mode) noexcept { return (int) std::lround (sr * (mode == 1 ? 0.029 : 0.009)); }
    /** Latencia em uso no audio thread (muda na troca LIVE/STUDIO, antes de o host ser avisado). */
    int getEngineLatencySamples() const noexcept { return engineLatency.load (std::memory_order_relaxed); }
    const voc::dsp::EqFx& getEq() const noexcept { return fx.getEq(); }
    float getLimiterGain() const noexcept { return fx.limiterGain(); }

private:
    void timerCallback() override;
    void handleMidi (const juce::MidiMessage& m) noexcept;
    void processChunk (juce::AudioBuffer<float>& buffer, int start, int n, int mainInputs, int scOffset, int scChannels, double chunkPpq);
    void readBlockParameters();
    void updateHarmonyVoices (int n);
    void renderVocoder (const juce::AudioBuffer<float>& buffer, int start, int n, int scOffset, int scChannels);
    void updateSynthNotes();
    void computeModulation (int n, double chunkPpq, const float* mono);
    void applyEngineMode (int mode);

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
    struct LfoParams { std::atomic<float>* shape = nullptr; std::atomic<float>* sync = nullptr; std::atomic<float>* rate = nullptr;
                       std::atomic<float>* division = nullptr; std::atomic<float>* dest = nullptr; std::atomic<float>* amount = nullptr; };
    LfoParams lfoParams[2];
    struct ModFxParams
    {
        std::atomic<float>* envAttack = nullptr; std::atomic<float>* envRelease = nullptr;
        std::atomic<float>* envDest = nullptr; std::atomic<float>* envAmount = nullptr;
        std::atomic<float>* modulation = nullptr;
        std::atomic<float>* vibRate = nullptr; std::atomic<float>* vibDepth = nullptr; std::atomic<float>* vibDelay = nullptr;
        std::atomic<float>* fxAmount = nullptr;
        std::atomic<float>* chorusOn = nullptr; std::atomic<float>* chorusMode = nullptr; std::atomic<float>* chorusDepth = nullptr;
        std::atomic<float>* chorusRate = nullptr; std::atomic<float>* chorusMix = nullptr;
        std::atomic<float>* driveOn = nullptr; std::atomic<float>* driveType = nullptr; std::atomic<float>* driveAmount = nullptr;
        std::atomic<float>* driveTone = nullptr; std::atomic<float>* driveMix = nullptr;
        std::atomic<float>* filterOn = nullptr; std::atomic<float>* filterType = nullptr; std::atomic<float>* filterCutoff = nullptr;
        std::atomic<float>* filterRes = nullptr;
        std::atomic<float>* delayOn = nullptr; std::atomic<float>* delaySync = nullptr; std::atomic<float>* delayTime = nullptr;
        std::atomic<float>* delayDiv = nullptr; std::atomic<float>* delayFb = nullptr; std::atomic<float>* delayPing = nullptr;
        std::atomic<float>* delayHigh = nullptr; std::atomic<float>* delayLow = nullptr; std::atomic<float>* delayMix = nullptr;
        std::atomic<float>* reverbOn = nullptr; std::atomic<float>* reverbType = nullptr; std::atomic<float>* reverbSize = nullptr;
        std::atomic<float>* reverbDecay = nullptr; std::atomic<float>* reverbPre = nullptr; std::atomic<float>* reverbDamp = nullptr;
        std::atomic<float>* reverbMix = nullptr;
        std::atomic<float>* tone = nullptr; std::atomic<float>* limiter = nullptr;
        std::atomic<float>* liveMode = nullptr;
        std::atomic<float>* orbitOn = nullptr; std::atomic<float>* orbitMode = nullptr; std::atomic<float>* orbitSync = nullptr;
        std::atomic<float>* orbitTime = nullptr; std::atomic<float>* orbitDiv = nullptr; std::atomic<float>* orbitFb = nullptr;
        std::atomic<float>* orbitDensity = nullptr; std::atomic<float>* orbitWidth = nullptr; std::atomic<float>* orbitLow = nullptr;
        std::atomic<float>* orbitHigh = nullptr; std::atomic<float>* orbitModRate = nullptr; std::atomic<float>* orbitModDepth = nullptr;
        std::atomic<float>* orbitDuck = nullptr; std::atomic<float>* orbitFreeze = nullptr; std::atomic<float>* orbitMix = nullptr;
        std::atomic<float>* eqOn = nullptr; std::atomic<float>* eqOutput = nullptr;
        std::atomic<float>* eqBand[voc::eqNumBands][voc::EqBandParam::numFields] {};
    } mp;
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

    // Moduladores (fase 5)
    voc::dsp::Lfo lfo[2];
    voc::dsp::Lfo::Settings lfoSettings[2];
    int lfoDest[2] {}; float lfoAmount[2] {};
    voc::dsp::EnvelopeFollower envFollower;
    float envAttackMs = 10.0f, envReleaseMs = 150.0f, envAmountV = 0.0f, modMacro = 1.0f;
    int envDestIdx = 0;
    voc::dsp::Vibrato vibrato;
    float vibRate = 5.5f, vibDepth = 0.0f, vibDelay = 300.0f;
    struct ModState { float pitchSt = 0, formantSt = 0, cutoffOct = 0, vocoder = 0, harmony = 0, volume = 1, pan = 0, pw = 0; } mod;
    juce::SmoothedValue<float> volumeSmoothed, panSmoothed;
    float harmonyEff = 0.0f, leadFormantEff = 1.0f, pulseWidthBase = 0.5f;

    // FX RACK
    voc::dsp::FxRack fx;
    voc::dsp::FxRack::Settings fxSettings;
    bool delaySyncOn = true; float delayMsParam = 375.0f; int delayDivIdx = 12;
    bool orbitSyncOn = false; float orbitMsParam = 450.0f; int orbitDivIdx = 4;

    // Modo LIVE/STUDIO
    int engineMode = 0;
    std::atomic<int> engineLatency { 432 };
    std::atomic<int> pendingHostLatency { -1 };
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> engineFade;
    static constexpr int kDetRing = 256;
    static constexpr double kDetectorDelaySec = 0.033; // atraso medido do detector numa troca de nota
    voc::dsp::PitchDetector::Result detRing[kDetRing] {};
    int detPos = 0, controlDelayChunks = 0;
    voc::dsp::PitchDetector::Result ctrlDet; // resultado do detector alinhado com a saida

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
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> presetFade; // troca de preset sem estalo

    static constexpr int kChunk = 64;
    juce::HeapBlock<float> monoChunk, leadChunk[2], harmChunk[2], vocChunk[2], carChunk[2], modChunk, wetChunk[2], procChunk[2];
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

    // Presets / MIND
    voc::presets::PresetManager presetManager { apvts };
    voc::presets::MindEngine mind { apvts };
    voc::presets::KeyDetector keyDetector;
    juce::Random mindRandom;
    juce::ValueTree pendingPreset;
    int pendingIndex = -1, pendingTicks = 0;
    std::atomic<bool> presetFadeRequest { false }, presetFadeAtZero { false };
    std::atomic<int> pendingProgram { -1 };
    bool prepared = false;
    // notas cantadas -> detector de tonalidade (FIFO lock-free, ~50 por segundo)
    static constexpr int kNoteFifoSize = 512;
    juce::AbstractFifo noteFifo { kNoteFifoSize };
    std::array<float, kNoteFifoSize> noteBuffer {};
    int noteClock = 0;
    double lastKeyDecay = 0.0;

    static constexpr int kNumCC = 128;
    juce::Array<juce::RangedAudioParameter*> learnParams;   // indice -> parametro
    std::array<std::atomic<int>, kNumCC> ccMap;             // cc -> indice, -1 = livre
    std::array<std::atomic<int>, kNumCC> pendingCC;         // valor 0..127, -1 = nada
    std::atomic<int> learnTarget { -1 }, learnedCC { -1 };
    int indexOfParam (const juce::String& paramID) const;
    static void storeMax (std::atomic<float>& a, float v) noexcept
    {
        auto cur = a.load (std::memory_order_relaxed);
        while (v > cur && ! a.compare_exchange_weak (cur, v, std::memory_order_relaxed)) {}
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VOCAudioProcessor)
};
