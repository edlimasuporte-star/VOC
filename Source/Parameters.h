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

/** Faixa de busca do detector (Hz) para cada opcao de vocalRange. */
std::pair<float, float> vocalRangeHz (int index);

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
} // namespace voc
