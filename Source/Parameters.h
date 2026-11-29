#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace voc
{
// Versao dos parametros: incremente quando a semantica de um ID mudar,
// para que automacoes antigas continuem validas nos hosts (VST3/AU).
constexpr int kParamVersion = 1;

namespace ParamIDs
{
    // KEY e SCALE precisam ser os primeiros parametros (topo do device no Ableton).
    inline constexpr const char* key        = "key";
    inline constexpr const char* scale      = "scale";

    // Afinacao (fase 2)
    inline constexpr const char* mode       = "mode";       // Auto / MIDI
    inline constexpr const char* retune     = "retune";     // macro TUNE (ms)
    inline constexpr const char* humanize   = "humanize";
    inline constexpr const char* transpose  = "transpose";
    inline constexpr const char* vocalRange = "vocalRange";
    inline constexpr const char* inputGate  = "inputGate";
    inline constexpr const char* keyFollow        = "keyFollow";
    inline constexpr const char* keyFollowChannel = "keyFollowChannel";
    inline constexpr const char* customPrefix     = "custom"; // custom0..custom11 (C..B)

    // Macros principais
    inline constexpr const char* harmony    = "harmony";    // macro HARMONY (volume das vozes)
    inline constexpr const char* formant    = "formant";    // macro FORMANT (voz principal)
    inline constexpr const char* leadLevel  = "leadLevel";

    // Harmonizador (fase 3)
    inline constexpr const char* harmonyMode   = "harmonyMode";
    inline constexpr const char* chordRoot     = "chordRoot";
    inline constexpr const char* chordType     = "chordType";
    inline constexpr const char* chordVoicing  = "chordVoicing";
    inline constexpr const char* chordRegister = "chordRegister";
    inline constexpr const char* harmonyGlide  = "harmonyGlide";
    inline constexpr const char* harmonyFreeze = "harmonyFreeze";
    inline constexpr const char* velocitySens  = "velocitySens";
    inline constexpr const char* choirSize     = "choirSize";
    inline constexpr const char* choirDetune   = "choirDetune";
    inline constexpr const char* choirTiming   = "choirTiming";
    inline constexpr const char* choirSpread   = "choirSpread";
    inline constexpr const char* arpMode       = "arpMode";
    inline constexpr const char* arpDirection  = "arpDirection";
    inline constexpr const char* arpRate       = "arpRate";

    // Vocoder / carrier synth (fase 4)
    inline constexpr const char* vocoder         = "vocoder";        // quantidade do vocoder na mistura
    inline constexpr const char* vocoderStyle    = "vocoderStyle";   // Classic, Bright, Smooth, Talk Box
    inline constexpr const char* carrierSource   = "carrierSource";  // Synth / Sidechain
    inline constexpr const char* synthNotes      = "synthNotes";     // Auto, Voice, MIDI, Voice + Harmony
    inline constexpr const char* vocoderBands    = "vocoderBands";
    inline constexpr const char* vocoderAttack   = "vocoderAttack";
    inline constexpr const char* vocoderRelease  = "vocoderRelease";
    inline constexpr const char* vocoderEmphasis = "vocoderEmphasis";
    inline constexpr const char* vocoderDynamics = "vocoderDynamics";
    inline constexpr const char* sibilance       = "sibilance";
    inline constexpr const char* sibilanceMode   = "sibilanceMode";  // Blend / Exclusive
    inline constexpr const char* osc1Wave   = "osc1Wave";
    inline constexpr const char* osc1Octave = "osc1Octave";
    inline constexpr const char* osc1Level  = "osc1Level";
    inline constexpr const char* osc2Wave   = "osc2Wave";
    inline constexpr const char* osc2Octave = "osc2Octave";
    inline constexpr const char* osc2Semi   = "osc2Semi";
    inline constexpr const char* osc2Fine   = "osc2Fine";
    inline constexpr const char* osc2Level  = "osc2Level";
    inline constexpr const char* pulseWidth = "pulseWidth";
    inline constexpr const char* unison       = "unison";
    inline constexpr const char* unisonDetune = "unisonDetune";
    inline constexpr const char* unisonSpread = "unisonSpread";
    inline constexpr const char* subLevel   = "subLevel";
    inline constexpr const char* noiseLevel = "noiseLevel";
    inline constexpr const char* noiseColor = "noiseColor";
    inline constexpr const char* synthTone    = "synthTone";
    inline constexpr const char* synthAttack  = "synthAttack";
    inline constexpr const char* synthRelease = "synthRelease";
    inline constexpr const char* portamento   = "portamento";
    inline constexpr const char* portaMode    = "portaMode";      // Always / Legato
    inline constexpr const char* bendRange    = "bendRange";

    // Saida
    inline constexpr const char* mix        = "mix";
    inline constexpr const char* outputGain = "output";
    inline constexpr const char* liveMode   = "liveMode";
    inline constexpr const char* bypass     = "bypass";
}

juce::String customNoteID (int pitchClass);

// Parametros por voz de harmonia (voice = 1..4): v1On, v1Interval, v1Level, v1Pan,
// v1Octave, v1Detune, v1Formant, v1Humanize
juce::String voiceParamID (int voice, const char* suffix);
constexpr int kNumHarmonyVoices = 4;

const juce::StringArray& keyNames();
const juce::StringArray& scaleNames();
const juce::StringArray& vocalRangeNames();
const juce::StringArray& harmonyModeNames();
const juce::StringArray& chordTypeNames();
const juce::StringArray& waveNames();
const juce::StringArray& vocoderStyleNames();
const juce::StringArray& synthNotesNames();
const juce::StringArray& vocoderBandNames();
int vocoderBandCount (int index);

/** Faixa de busca do detector (Hz) para cada opcao de vocalRange. */
std::pair<float, float> vocalRangeHz (int index);

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
} // namespace voc
