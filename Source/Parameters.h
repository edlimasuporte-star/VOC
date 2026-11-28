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

    // Saida
    inline constexpr const char* mix        = "mix";
    inline constexpr const char* outputGain = "output";
    inline constexpr const char* liveMode   = "liveMode";
    inline constexpr const char* bypass     = "bypass";
}

juce::String customNoteID (int pitchClass);

const juce::StringArray& keyNames();
const juce::StringArray& scaleNames();
const juce::StringArray& vocalRangeNames();

/** Faixa de busca do detector (Hz) para cada opcao de vocalRange. */
std::pair<float, float> vocalRangeHz (int index);

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
} // namespace voc
