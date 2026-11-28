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
    inline constexpr const char* mix        = "mix";
    inline constexpr const char* outputGain = "output";
    inline constexpr const char* liveMode   = "liveMode";
    inline constexpr const char* bypass     = "bypass";
}

const juce::StringArray& keyNames();
const juce::StringArray& scaleNames();

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
} // namespace voc
