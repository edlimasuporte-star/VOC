#include "Parameters.h"

namespace voc
{
juce::String customNoteID (int pitchClass)
{
    return juce::String (ParamIDs::customPrefix) + juce::String (pitchClass);
}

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

const juce::StringArray& vocalRangeNames()
{
    static const juce::StringArray names { "Soprano", "Alto / Tenor", "Baritone / Bass", "Instrument" };
    return names;
}

std::pair<float, float> vocalRangeHz (int index)
{
    switch (index)
    {
        case 0:  return { 160.0f, 1100.0f };
        case 2:  return { 55.0f, 520.0f };
        case 3:  return { 40.0f, 1500.0f };
        case 1:
        default: return { 85.0f, 900.0f };
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto pid = [] (const juce::String& id) { return ParameterID { id, kParamVersion }; };

    // Ordem importa: KEY e SCALE primeiro.
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::key), "Key", keyNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::scale), "Scale", scaleNames(), 0));

    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::mode), "Mode", StringArray { "Auto", "MIDI" }, 0));

    NormalisableRange<float> retuneRange (0.0f, 400.0f, 0.1f);
    retuneRange.setSkewForCentre (60.0f);
    layout.add (std::make_unique<AudioParameterFloat> (
        pid (ParamIDs::retune), "Retune Speed", retuneRange, 20.0f,
        AudioParameterFloatAttributes().withLabel ("ms")));

    layout.add (std::make_unique<AudioParameterFloat> (
        pid (ParamIDs::humanize), "Humanize", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("%")));

    layout.add (std::make_unique<AudioParameterInt> (pid (ParamIDs::transpose), "Transpose", -24, 24, 0,
                                                    AudioParameterIntAttributes().withLabel ("st")));

    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::vocalRange), "Vocal Range", vocalRangeNames(), 1));

    layout.add (std::make_unique<AudioParameterFloat> (
        pid (ParamIDs::inputGate), "Input Gate", NormalisableRange<float> (-80.0f, -10.0f, 0.1f), -55.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));

    layout.add (std::make_unique<AudioParameterBool> (pid (ParamIDs::keyFollow), "Key Follow MIDI", false));
    layout.add (std::make_unique<AudioParameterInt> (pid (ParamIDs::keyFollowChannel), "Key Follow Channel", 1, 16, 16));

    // Escala personalizada: teclas C..B (padrao = C maior)
    constexpr bool cMajor[12] { true, false, true, false, true, true, false, true, false, true, false, true };
    for (int pc = 0; pc < 12; ++pc)
        layout.add (std::make_unique<AudioParameterBool> (pid (customNoteID (pc)),
                                                         "Custom " + keyNames()[pc], cMajor[pc]));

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
