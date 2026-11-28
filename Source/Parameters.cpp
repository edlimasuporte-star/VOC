#include "Parameters.h"

namespace voc
{
juce::String customNoteID (int pitchClass)
{
    return juce::String (ParamIDs::customPrefix) + juce::String (pitchClass);
}

juce::String voiceParamID (int voice, const char* suffix)
{
    return "v" + juce::String (voice) + suffix;
}

const juce::StringArray& harmonyModeNames()
{
    static const juce::StringArray names { "Scale", "Fixed", "MIDI Poly", "MIDI Channels", "Chord", "Chord MIDI" };
    return names;
}

const juce::StringArray& chordTypeNames()
{
    static const juce::StringArray names { "Major", "Minor", "7", "Maj7", "Min7", "Sus2", "Sus4",
                                           "Dim", "Aug", "Add9", "Min9", "Power" };
    return names;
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

    // ---- Macros principais
    layout.add (std::make_unique<AudioParameterFloat> (
        pid (ParamIDs::harmony), "Harmony", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterFloat> (
        pid (ParamIDs::formant), "Formant", NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("st")));
    layout.add (std::make_unique<AudioParameterFloat> (
        pid (ParamIDs::leadLevel), "Lead Level", NormalisableRange<float> (-60.0f, 6.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));

    // ---- Harmonizador
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::harmonyMode), "Harmony Mode", harmonyModeNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::chordRoot), "Chord Root", keyNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::chordType), "Chord Type", chordTypeNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::chordVoicing), "Chord Voicing", StringArray { "Closed", "Open" }, 0));
    layout.add (std::make_unique<AudioParameterInt> (pid (ParamIDs::chordRegister), "Chord Register", -12, 12, 0,
                                                    AudioParameterIntAttributes().withLabel ("st")));
    NormalisableRange<float> glideRange (0.0f, 1000.0f, 0.1f);
    glideRange.setSkewForCentre (120.0f);
    layout.add (std::make_unique<AudioParameterFloat> (pid (ParamIDs::harmonyGlide), "Harmony Glide", glideRange, 30.0f,
                                                      AudioParameterFloatAttributes().withLabel ("ms")));
    layout.add (std::make_unique<AudioParameterBool> (pid (ParamIDs::harmonyFreeze), "Harmony Freeze", false));
    layout.add (std::make_unique<AudioParameterFloat> (pid (ParamIDs::velocitySens), "Velocity Sensitivity",
                                                      NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
                                                      AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterInt> (pid (ParamIDs::choirSize), "Choir Size", 1, 8, 1));
    layout.add (std::make_unique<AudioParameterFloat> (pid (ParamIDs::choirDetune), "Choir Detune",
                                                      NormalisableRange<float> (0.0f, 50.0f, 0.1f), 12.0f,
                                                      AudioParameterFloatAttributes().withLabel ("ct")));
    layout.add (std::make_unique<AudioParameterFloat> (pid (ParamIDs::choirTiming), "Choir Timing",
                                                      NormalisableRange<float> (0.0f, 60.0f, 0.1f), 20.0f,
                                                      AudioParameterFloatAttributes().withLabel ("ms")));
    layout.add (std::make_unique<AudioParameterFloat> (pid (ParamIDs::choirSpread), "Choir Spread",
                                                      NormalisableRange<float> (0.0f, 100.0f, 0.1f), 70.0f,
                                                      AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::arpMode), "Arp",
                                                       StringArray { "Off", "1 Oct", "2 Oct", "3 Oct", "4 Oct" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::arpDirection), "Arp Direction",
                                                       StringArray { "Up", "Down", "Up Down", "Down Up" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::arpRate), "Arp Rate",
                                                       StringArray { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 3));

    // ---- Vozes de harmonia 1..4
    struct VoiceDefault { bool on; int interval; float levelDb; float pan; };
    constexpr VoiceDefault defaults[kNumHarmonyVoices] {
        { true,  2, -4.0f, -35.0f },  // 3a acima
        { true,  4, -6.0f,  35.0f },  // 5a acima
        { false, -3, -8.0f, -70.0f }, // 4a abaixo
        { false, 7, -9.0f,  70.0f },  // oitava acima
    };
    for (int v = 1; v <= kNumHarmonyVoices; ++v)
    {
        const auto& d = defaults[v - 1];
        const String n = "Voice " + String (v) + " ";
        layout.add (std::make_unique<AudioParameterBool> (pid (voiceParamID (v, "On")), n + "On", d.on));
        layout.add (std::make_unique<AudioParameterInt> (pid (voiceParamID (v, "Interval")), n + "Interval", -12, 12, d.interval));
        layout.add (std::make_unique<AudioParameterFloat> (pid (voiceParamID (v, "Level")), n + "Level",
                                                          NormalisableRange<float> (-60.0f, 6.0f, 0.1f), d.levelDb,
                                                          AudioParameterFloatAttributes().withLabel ("dB")));
        layout.add (std::make_unique<AudioParameterFloat> (pid (voiceParamID (v, "Pan")), n + "Pan",
                                                          NormalisableRange<float> (-100.0f, 100.0f, 1.0f), d.pan));
        layout.add (std::make_unique<AudioParameterInt> (pid (voiceParamID (v, "Octave")), n + "Octave", -2, 2, 0));
        layout.add (std::make_unique<AudioParameterFloat> (pid (voiceParamID (v, "Detune")), n + "Detune",
                                                          NormalisableRange<float> (-50.0f, 50.0f, 0.1f), 0.0f,
                                                          AudioParameterFloatAttributes().withLabel ("ct")));
        layout.add (std::make_unique<AudioParameterFloat> (pid (voiceParamID (v, "Formant")), n + "Formant",
                                                          NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f,
                                                          AudioParameterFloatAttributes().withLabel ("st")));
        layout.add (std::make_unique<AudioParameterFloat> (pid (voiceParamID (v, "Humanize")), n + "Humanize",
                                                          NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f,
                                                          AudioParameterFloatAttributes().withLabel ("%")));
    }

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
