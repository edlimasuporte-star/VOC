#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace voc
{
// Versao dos parametros: incremente quando a semantica de um ID mudar,
// para que automacoes antigas continuem validas nos hosts (VST3/AU).
constexpr int kParamVersion = 1;
constexpr int kParamVersionEq = 2;   // parametros criados na v1.2 (mantem a ordem dos antigos no AU)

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

    // Moduladores (fase 5): lfo1*/lfo2* = Shape, Sync, Rate, Division, Dest, Amount
    inline constexpr const char* envAttack    = "envAttack";
    inline constexpr const char* envRelease   = "envRelease";
    inline constexpr const char* envDest      = "envDest";
    inline constexpr const char* envAmount    = "envAmount";
    inline constexpr const char* modulation   = "modulation";   // macro MODULATION
    inline constexpr const char* vibratoRate  = "vibratoRate";
    inline constexpr const char* vibratoDepth = "vibratoDepth";
    inline constexpr const char* vibratoDelay = "vibratoDelay";

    // FX RACK (fase 5)
    inline constexpr const char* fxAmount      = "fxAmount";     // macro FX AMOUNT
    inline constexpr const char* chorusOn      = "chorusOn";
    inline constexpr const char* chorusMode    = "chorusMode";
    inline constexpr const char* chorusDepth   = "chorusDepth";
    inline constexpr const char* chorusRate    = "chorusRate";
    inline constexpr const char* chorusMix     = "chorusMix";
    inline constexpr const char* driveOn       = "driveOn";
    inline constexpr const char* driveType     = "driveType";
    inline constexpr const char* driveAmount   = "driveAmount";
    inline constexpr const char* driveTone     = "driveTone";
    inline constexpr const char* driveMix      = "driveMix";
    inline constexpr const char* filterOn      = "filterOn";
    inline constexpr const char* filterType    = "filterType";
    inline constexpr const char* filterCutoff  = "filterCutoff";
    inline constexpr const char* filterResonance = "filterResonance";
    inline constexpr const char* delayOn       = "delayOn";
    inline constexpr const char* delaySync     = "delaySync";
    inline constexpr const char* delayTime     = "delayTime";
    inline constexpr const char* delayDivision = "delayDivision";
    inline constexpr const char* delayFeedback = "delayFeedback";
    inline constexpr const char* delayPingPong = "delayPingPong";
    inline constexpr const char* delayHighCut  = "delayHighCut";
    inline constexpr const char* delayLowCut   = "delayLowCut";
    inline constexpr const char* delayMix      = "delayMix";
    inline constexpr const char* reverbOn      = "reverbOn";
    inline constexpr const char* reverbType    = "reverbType";
    inline constexpr const char* reverbSize    = "reverbSize";
    inline constexpr const char* reverbDecay   = "reverbDecay";
    inline constexpr const char* reverbPreDelay = "reverbPreDelay";
    inline constexpr const char* reverbDamping = "reverbDamping";
    inline constexpr const char* reverbMix     = "reverbMix";
    // ORBIT (v1.1): delays e reverbs espaciais, depois do reverb no FX RACK
    inline constexpr const char* orbitOn       = "orbitOn";
    inline constexpr const char* orbitMode     = "orbitMode";
    inline constexpr const char* orbitSync     = "orbitSync";
    inline constexpr const char* orbitTime     = "orbitTime";
    inline constexpr const char* orbitDivision = "orbitDivision";
    inline constexpr const char* orbitFeedback = "orbitFeedback";
    inline constexpr const char* orbitDensity  = "orbitDensity";
    inline constexpr const char* orbitWidth    = "orbitWidth";
    inline constexpr const char* orbitLowCut   = "orbitLowCut";
    inline constexpr const char* orbitHighCut  = "orbitHighCut";
    inline constexpr const char* orbitModRate  = "orbitModRate";
    inline constexpr const char* orbitModDepth = "orbitModDepth";
    inline constexpr const char* orbitDuck     = "orbitDuck";
    inline constexpr const char* orbitFreeze   = "orbitFreeze";
    inline constexpr const char* orbitMix      = "orbitMix";
    inline constexpr const char* tone          = "tone";
    inline constexpr const char* limiter       = "limiter";

    // EQ parametrico (v1.2): bandas em EqBandParam
    inline constexpr const char* eqOn     = "eqOn";
    inline constexpr const char* eqOutput = "eqOutput";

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
const juce::StringArray& lfoShapeNames();
const juce::StringArray& modDestNames();
const juce::StringArray& divisionNames();
const juce::StringArray& orbitModeNames();
const juce::StringArray& eqTypeNames();
const juce::StringArray& eqStereoNames();

/** IDs das bandas do EQ: eqB1On, eqB1Type, eqB1Freq... (band = 0..7). */
namespace EqBandParam
{
    enum Field { on, type, freq, gain, q, slope, stereo, dynRange, dynThreshold, numFields };
    const char* id (int band, Field);
}

// Parametros dos LFOs (lfo = 1..2): lfo1Shape, lfo1Sync, lfo1Rate, lfo1Division, lfo1Dest, lfo1Amount
juce::String lfoParamID (int lfo, const char* suffix);

/** Faixa de busca do detector (Hz) para cada opcao de vocalRange. */
std::pair<float, float> vocalRangeHz (int index);

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
} // namespace voc
