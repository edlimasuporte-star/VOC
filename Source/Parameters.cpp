#include "Parameters.h"
#include "dsp/EqSettings.h"
#include <string>
#include <vector>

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

const juce::StringArray& waveNames()
{
    static const juce::StringArray names { "Saw", "Square", "Pulse", "Triangle", "Sine", "Supersaw" };
    return names;
}

const juce::StringArray& vocoderStyleNames()
{
    static const juce::StringArray names { "Classic", "Bright", "Smooth", "Talk Box" };
    return names;
}

const juce::StringArray& synthNotesNames()
{
    static const juce::StringArray names { "Auto", "Voice", "MIDI", "Voice + Harmony" };
    return names;
}

const juce::StringArray& vocoderBandNames()
{
    static const juce::StringArray names { "16", "20", "24", "32", "40" };
    return names;
}

int vocoderBandCount (int index)
{
    static constexpr int counts[] { 16, 20, 24, 32, 40 };
    return counts[juce::jlimit (0, 4, index)];
}

const juce::StringArray& lfoShapeNames()
{
    static const juce::StringArray names { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Random" };
    return names;
}

const juce::StringArray& modDestNames()
{
    static const juce::StringArray names { "Off", "Pitch", "Formant", "Filter Cutoff", "Vocoder Level",
                                           "Harmony Level", "Volume", "Pan", "Pulse Width" };
    return names;
}

const juce::StringArray& divisionNames()
{
    static const juce::StringArray names { "4/1", "2/1", "1/1", "1/2", "1/4", "1/8", "1/16", "1/32",
                                           "1/4T", "1/8T", "1/16T", "1/4D", "1/8D", "1/16D" };
    return names;
}

juce::String lfoParamID (int lfo, const char* suffix)
{
    return "lfo" + juce::String (lfo) + suffix;
}

const juce::StringArray& eqTypeNames()
{
    static const juce::StringArray n { "Bell", "Low Shelf", "Low Cut", "High Shelf", "High Cut", "Notch", "Band Pass", "Tilt Shelf" };
    return n;
}

const juce::StringArray& eqStereoNames()
{
    static const juce::StringArray n { "Stereo", "Mid", "Side", "Left", "Right" };
    return n;
}

const char* EqBandParam::id (int band, Field f)
{
    static const auto table = []
    {
        static const char* const suffix[] = { "On", "Type", "Freq", "Gain", "Q", "Slope", "Stereo", "DynRange", "DynThreshold" };
        std::vector<std::string> t;
        for (int b = 0; b < eqNumBands; ++b)
            for (int i = 0; i < numFields; ++i)
                t.push_back ("eqB" + std::to_string (b + 1) + suffix[i]);
        return t;
    }();
    return table[(size_t) (juce::jlimit (0, eqNumBands - 1, band) * numFields + (int) f)].c_str();
}

const juce::StringArray& orbitModeNames()
{
    static const juce::StringArray names { "Wide Echo", "Dense Hall", "Bloom", "Shimmer", "Dark Tail", "Cloud" };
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

    // ---- Vocoder / carrier synth
    auto pct = [&] (const char* id, const String& name, float def)
    {
        layout.add (std::make_unique<AudioParameterFloat> (pid (id), name, NormalisableRange<float> (0.0f, 100.0f, 0.1f), def,
                                                          AudioParameterFloatAttributes().withLabel ("%")));
    };
    auto db = [&] (const char* id, const String& name, float lo, float hi, float def)
    {
        layout.add (std::make_unique<AudioParameterFloat> (pid (id), name, NormalisableRange<float> (lo, hi, 0.1f), def,
                                                          AudioParameterFloatAttributes().withLabel ("dB")));
    };
    auto ms = [&] (const char* id, const String& name, float lo, float hi, float centre, float def)
    {
        NormalisableRange<float> r (lo, hi, 0.01f);
        r.setSkewForCentre (centre);
        layout.add (std::make_unique<AudioParameterFloat> (pid (id), name, r, def,
                                                          AudioParameterFloatAttributes().withLabel ("ms")));
    };

    pct (ParamIDs::vocoder, "Vocoder", 0.0f);
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::vocoderStyle), "Vocoder Style", vocoderStyleNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::carrierSource), "Carrier Source", StringArray { "Synth", "Sidechain" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::synthNotes), "Synth Notes", synthNotesNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::vocoderBands), "Vocoder Bands", vocoderBandNames(), 3));
    ms (ParamIDs::vocoderAttack, "Vocoder Attack", 0.5f, 50.0f, 6.0f, 4.0f);
    ms (ParamIDs::vocoderRelease, "Vocoder Release", 5.0f, 500.0f, 60.0f, 40.0f);
    pct (ParamIDs::vocoderEmphasis, "Vocoder Emphasis", 30.0f);
    layout.add (std::make_unique<AudioParameterFloat> (pid (ParamIDs::vocoderDynamics), "Vocoder Dynamics",
                                                      NormalisableRange<float> (0.0f, 200.0f, 0.1f), 100.0f,
                                                      AudioParameterFloatAttributes().withLabel ("%")));
    pct (ParamIDs::sibilance, "Sibilance", 50.0f);
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::sibilanceMode), "Sibilance Mode", StringArray { "Blend", "Exclusive" }, 0));

    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::osc1Wave), "Osc 1 Wave", waveNames(), 0));
    layout.add (std::make_unique<AudioParameterInt> (pid (ParamIDs::osc1Octave), "Osc 1 Octave", -2, 2, 0));
    db (ParamIDs::osc1Level, "Osc 1 Level", -60.0f, 0.0f, 0.0f);
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::osc2Wave), "Osc 2 Wave", waveNames(), 0));
    layout.add (std::make_unique<AudioParameterInt> (pid (ParamIDs::osc2Octave), "Osc 2 Octave", -2, 2, 0));
    layout.add (std::make_unique<AudioParameterInt> (pid (ParamIDs::osc2Semi), "Osc 2 Semitone", -12, 12, 0,
                                                    AudioParameterIntAttributes().withLabel ("st")));
    layout.add (std::make_unique<AudioParameterFloat> (pid (ParamIDs::osc2Fine), "Osc 2 Fine",
                                                      NormalisableRange<float> (-50.0f, 50.0f, 0.1f), 8.0f,
                                                      AudioParameterFloatAttributes().withLabel ("ct")));
    db (ParamIDs::osc2Level, "Osc 2 Level", -60.0f, 0.0f, -6.0f);
    layout.add (std::make_unique<AudioParameterFloat> (pid (ParamIDs::pulseWidth), "Pulse Width",
                                                      NormalisableRange<float> (5.0f, 95.0f, 0.1f), 50.0f,
                                                      AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterInt> (pid (ParamIDs::unison), "Unison", 1, 7, 1));
    layout.add (std::make_unique<AudioParameterFloat> (pid (ParamIDs::unisonDetune), "Unison Detune",
                                                      NormalisableRange<float> (0.0f, 100.0f, 0.1f), 20.0f,
                                                      AudioParameterFloatAttributes().withLabel ("ct")));
    pct (ParamIDs::unisonSpread, "Unison Spread", 50.0f);
    db (ParamIDs::subLevel, "Sub Level", -60.0f, 0.0f, -60.0f);
    db (ParamIDs::noiseLevel, "Noise Level", -60.0f, 0.0f, -24.0f);
    layout.add (std::make_unique<AudioParameterFloat> (pid (ParamIDs::noiseColor), "Noise Color",
                                                      NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 30.0f));
    pct (ParamIDs::synthTone, "Synth Tone", 100.0f);
    ms (ParamIDs::synthAttack, "Synth Attack", 0.5f, 500.0f, 30.0f, 5.0f);
    ms (ParamIDs::synthRelease, "Synth Release", 5.0f, 2000.0f, 200.0f, 80.0f);
    ms (ParamIDs::portamento, "Portamento", 0.0f, 1000.0f, 120.0f, 0.0f);
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::portaMode), "Portamento Mode", StringArray { "Always", "Legato" }, 0));
    layout.add (std::make_unique<AudioParameterInt> (pid (ParamIDs::bendRange), "Pitch Bend Range", 0, 24, 2,
                                                    AudioParameterIntAttributes().withLabel ("st")));

    // ---- Moduladores
    auto bip = [&] (const juce::String& id, const String& name, float def)
    {
        layout.add (std::make_unique<AudioParameterFloat> (pid (id), name, NormalisableRange<float> (-100.0f, 100.0f, 0.1f), def,
                                                          AudioParameterFloatAttributes().withLabel ("%")));
    };
    auto hz = [&] (const char* id, const String& name, float lo, float hi, float centre, float def)
    {
        NormalisableRange<float> r (lo, hi, 0.001f);
        r.setSkewForCentre (centre);
        layout.add (std::make_unique<AudioParameterFloat> (pid (id), name, r, def,
                                                          AudioParameterFloatAttributes().withLabel ("Hz")));
    };
    for (int l = 1; l <= 2; ++l)
    {
        const String n = "LFO " + String (l) + " ";
        layout.add (std::make_unique<AudioParameterChoice> (pid (lfoParamID (l, "Shape")), n + "Shape", lfoShapeNames(), l == 1 ? 0 : 1));
        layout.add (std::make_unique<AudioParameterBool> (pid (lfoParamID (l, "Sync")), n + "Sync", l == 2));
        NormalisableRange<float> r (0.01f, 20.0f, 0.001f);
        r.setSkewForCentre (2.0f);
        layout.add (std::make_unique<AudioParameterFloat> (pid (lfoParamID (l, "Rate")), n + "Rate", r, l == 1 ? 1.0f : 0.25f,
                                                          AudioParameterFloatAttributes().withLabel ("Hz")));
        layout.add (std::make_unique<AudioParameterChoice> (pid (lfoParamID (l, "Division")), n + "Division", divisionNames(), 4));
        layout.add (std::make_unique<AudioParameterChoice> (pid (lfoParamID (l, "Dest")), n + "Destination", modDestNames(), 0));
        bip (lfoParamID (l, "Amount"), n + "Amount", 0.0f);
    }
    ms (ParamIDs::envAttack, "Envelope Attack", 1.0f, 200.0f, 20.0f, 10.0f);
    ms (ParamIDs::envRelease, "Envelope Release", 10.0f, 2000.0f, 200.0f, 150.0f);
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::envDest), "Envelope Destination", modDestNames(), 0));
    bip (ParamIDs::envAmount, "Envelope Amount", 0.0f);
    pct (ParamIDs::modulation, "Modulation", 100.0f);
    hz (ParamIDs::vibratoRate, "Vibrato Rate", 0.1f, 12.0f, 5.0f, 5.5f);
    layout.add (std::make_unique<AudioParameterFloat> (pid (ParamIDs::vibratoDepth), "Vibrato Depth",
                                                      NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
                                                      AudioParameterFloatAttributes().withLabel ("ct")));
    ms (ParamIDs::vibratoDelay, "Vibrato Delay", 0.0f, 2000.0f, 300.0f, 300.0f);

    // ---- FX RACK
    pct (ParamIDs::fxAmount, "FX Amount", 100.0f);
    layout.add (std::make_unique<AudioParameterBool> (pid (ParamIDs::chorusOn), "Chorus On", false));
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::chorusMode), "Chorus Mode", StringArray { "Doubler", "Chorus", "Wide" }, 0));
    pct (ParamIDs::chorusDepth, "Chorus Depth", 50.0f);
    hz (ParamIDs::chorusRate, "Chorus Rate", 0.05f, 5.0f, 0.8f, 0.8f);
    pct (ParamIDs::chorusMix, "Chorus Mix", 50.0f);
    layout.add (std::make_unique<AudioParameterBool> (pid (ParamIDs::driveOn), "Drive On", false));
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::driveType), "Drive Type", StringArray { "Tape", "Tube", "Fuzz", "Bitcrush" }, 0));
    db (ParamIDs::driveAmount, "Drive Amount", 0.0f, 36.0f, 12.0f);
    pct (ParamIDs::driveTone, "Drive Tone", 70.0f);
    pct (ParamIDs::driveMix, "Drive Mix", 100.0f);
    layout.add (std::make_unique<AudioParameterBool> (pid (ParamIDs::filterOn), "Filter On", false));
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::filterType), "Filter Type", StringArray { "Low Pass", "High Pass", "Band Pass" }, 0));
    hz (ParamIDs::filterCutoff, "Filter Cutoff", 20.0f, 20000.0f, 1000.0f, 2000.0f);
    pct (ParamIDs::filterResonance, "Filter Resonance", 20.0f);
    layout.add (std::make_unique<AudioParameterBool> (pid (ParamIDs::delayOn), "Delay On", false));
    layout.add (std::make_unique<AudioParameterBool> (pid (ParamIDs::delaySync), "Delay Sync", true));
    ms (ParamIDs::delayTime, "Delay Time", 1.0f, 2000.0f, 300.0f, 375.0f);
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::delayDivision), "Delay Division", divisionNames(), 12)); // 1/8D
    layout.add (std::make_unique<AudioParameterFloat> (pid (ParamIDs::delayFeedback), "Delay Feedback",
                                                      NormalisableRange<float> (0.0f, 95.0f, 0.1f), 35.0f,
                                                      AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterBool> (pid (ParamIDs::delayPingPong), "Delay Ping-Pong", false));
    hz (ParamIDs::delayHighCut, "Delay High Cut", 1000.0f, 20000.0f, 6000.0f, 8000.0f);
    hz (ParamIDs::delayLowCut, "Delay Low Cut", 20.0f, 2000.0f, 200.0f, 150.0f);
    pct (ParamIDs::delayMix, "Delay Mix", 25.0f);
    layout.add (std::make_unique<AudioParameterBool> (pid (ParamIDs::reverbOn), "Reverb On", false));
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::reverbType), "Reverb Type", StringArray { "Room", "Plate", "Hall" }, 1));
    pct (ParamIDs::reverbSize, "Reverb Size", 50.0f);
    {
        NormalisableRange<float> r (0.2f, 12.0f, 0.01f);
        r.setSkewForCentre (2.0f);
        layout.add (std::make_unique<AudioParameterFloat> (pid (ParamIDs::reverbDecay), "Reverb Decay", r, 2.0f,
                                                          AudioParameterFloatAttributes().withLabel ("s")));
    }
    ms (ParamIDs::reverbPreDelay, "Reverb Pre-Delay", 0.0f, 200.0f, 30.0f, 20.0f);
    pct (ParamIDs::reverbDamping, "Reverb Damping", 50.0f);
    pct (ParamIDs::reverbMix, "Reverb Mix", 20.0f);
    layout.add (std::make_unique<AudioParameterFloat> (pid (ParamIDs::tone), "Tone",
                                                      NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f));
    layout.add (std::make_unique<AudioParameterBool> (pid (ParamIDs::limiter), "Limiter", true));

    layout.add (std::make_unique<AudioParameterFloat> (
        pid (ParamIDs::mix), "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        AudioParameterFloatAttributes().withLabel ("%")));

    layout.add (std::make_unique<AudioParameterFloat> (
        pid (ParamIDs::outputGain), "Output Gain", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));

    layout.add (std::make_unique<AudioParameterChoice> (
        pid (ParamIDs::liveMode), "Engine Mode", StringArray { "Live", "Studio" }, 0));

    layout.add (std::make_unique<AudioParameterBool> (pid (ParamIDs::bypass), "Bypass", false));

    // ---- ORBIT (v1.1, no fim da lista: nao muda a ordem dos parametros existentes)
    layout.add (std::make_unique<AudioParameterBool> (pid (ParamIDs::orbitOn), "Orbit On", false));
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::orbitMode), "Orbit Mode", orbitModeNames(), 1));
    layout.add (std::make_unique<AudioParameterBool> (pid (ParamIDs::orbitSync), "Orbit Sync", false));
    ms (ParamIDs::orbitTime, "Orbit Time", 20.0f, 2000.0f, 300.0f, 450.0f);
    layout.add (std::make_unique<AudioParameterChoice> (pid (ParamIDs::orbitDivision), "Orbit Division", divisionNames(), 4)); // 1/4
    pct (ParamIDs::orbitFeedback, "Orbit Feedback", 60.0f);
    pct (ParamIDs::orbitDensity, "Orbit Density", 60.0f);
    pct (ParamIDs::orbitWidth, "Orbit Width", 100.0f);
    hz (ParamIDs::orbitLowCut, "Orbit Low Cut", 20.0f, 1000.0f, 150.0f, 120.0f);
    hz (ParamIDs::orbitHighCut, "Orbit High Cut", 1000.0f, 20000.0f, 6000.0f, 9000.0f);
    hz (ParamIDs::orbitModRate, "Orbit Mod Rate", 0.01f, 5.0f, 0.5f, 0.4f);
    pct (ParamIDs::orbitModDepth, "Orbit Mod Depth", 40.0f);
    pct (ParamIDs::orbitDuck, "Orbit Duck", 0.0f);
    layout.add (std::make_unique<AudioParameterBool> (pid (ParamIDs::orbitFreeze), "Orbit Freeze", false));
    pct (ParamIDs::orbitMix, "Orbit Mix", 30.0f);

    // ---- EQ parametrico de 8 bandas (v1.2)
    layout.add (std::make_unique<AudioParameterBool> (juce::ParameterID { ParamIDs::eqOn, kParamVersionEq }, "EQ On", false));
    {
        auto v4Float = [] (const char* id, const juce::String& name, juce::NormalisableRange<float> r, float def,
                           std::function<juce::String (float)> text)
        {
            return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, kParamVersionEq }, name, r, def,
                juce::AudioParameterFloatAttributes()
                    .withStringFromValueFunction ([text] (float v, int) { return text (v); })
                    .withValueFromStringFunction ([] (const juce::String& t)
                    {
                        const auto u = t.trim().toLowerCase();
                        return u.endsWith ("k") || u.endsWith ("khz") ? u.getFloatValue() * 1000.0f : u.getFloatValue();
                    }));
        };
        auto v4Choice = [] (const char* id, const juce::String& name, const juce::StringArray& c, int def)
        {
            return std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, kParamVersionEq }, name, c, def);
        };
        auto logRange = [] (float lo, float hi)
        {
            const float skew = std::log (0.5f) / std::log ((std::sqrt (lo * hi) - lo) / (hi - lo));
            return juce::NormalisableRange<float> { lo, hi, 0.0f, skew };
        };
        auto dbText = [] (float v) { return juce::String (v, 1) + " dB"; };
        auto hzText = [] (float v) { return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; };

        layout.add (v4Float (ParamIDs::eqOutput, "EQ Output", { -24.0f, 24.0f, 0.0f }, 0.0f, dbText));

        juce::StringArray slopes;
        for (int db : eqSlopeDb)
            slopes.add (juce::String (db) + " dB/oct");
        for (int b = 0; b < eqNumBands; ++b)
        {
            using F = EqBandParam::Field;
            auto id = [b] (F f) { return EqBandParam::id (b, f); };
            const auto n = "EQ " + juce::String (b + 1) + " ";
            layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id (F::on), kParamVersionEq }, n + "On", false),
                 v4Choice (id (F::type), n + "Type", eqTypeNames(), 0),
                 v4Float (id (F::freq), n + "Freq", logRange (10.0f, 30000.0f), eqDefaultFreq[b], hzText),
                 v4Float (id (F::gain), n + "Gain", { -30.0f, 30.0f, 0.0f }, 0.0f, dbText),
                 v4Float (id (F::q), n + "Q", logRange (0.025f, 40.0f), 1.0f, [] (float v) { return juce::String (v, v < 10.0f ? 2 : 1); }),
                 v4Choice (id (F::slope), n + "Slope", slopes, 1),
                 v4Choice (id (F::stereo), n + "Stereo", eqStereoNames(), 0),
                 v4Float (id (F::dynRange), n + "Dynamic Range", { -30.0f, 30.0f, 0.0f }, 0.0f, dbText),
                 v4Float (id (F::dynThreshold), n + "Threshold", { -80.0f, 0.0f, 0.0f }, -30.0f, dbText));
        }
    }


    return layout;
}
} // namespace voc
