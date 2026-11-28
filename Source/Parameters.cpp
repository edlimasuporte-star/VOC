#include "Parameters.h"

namespace voc
{
const juce::StringArray& keyNames()
{
    static const juce::StringArray names { "C", "C#", "D", "D#", "E", "F",
                                           "F#", "G", "G#", "A", "A#", "B" };
    return names;
}

const juce::StringArray& scaleNames()
{
    static const juce::StringArray names { "Major", "Minor", "Harmonic Minor", "Chromatic",
                                           "Major Pentatonic", "Minor Pentatonic",
                                           "Dorian", "Phrygian", "Lydian", "Mixolydian",
                                           "Locrian", "Custom" };
    return names;
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto pid = [] (const char* id) { return ParameterID { id, kParamVersion }; };

    // Ordem importa: KEY e SCALE primeiro.
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::key), "Key", keyNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::scale), "Scale", scaleNames(), 0));

    layout.add (std::make_unique<AudioParameterFloat> (
        pid (ParamIDs::mix), "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        AudioParameterFloatAttributes().withLabel ("%")));

    layout.add (std::make_unique<AudioParameterFloat> (
        pid (ParamIDs::outputGain), "Output Gain", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));

    layout.add (std::make_unique<AudioParameterChoice> (
        pid (ParamIDs::liveMode), "Engine Mode", StringArray { "Live", "Studio" }, 0));

    layout.add (std::make_unique<AudioParameterBool> (pid (ParamIDs::bypass), "Bypass", false));

    return layout;
}
} // namespace voc
