#include "PluginProcessor.h"
#include "PluginEditor.h"

VOCAudioProcessor::VOCAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VOC", voc::createParameterLayout())
{
    using namespace voc::ParamIDs;
    auto raw = [this] (const juce::String& id) { auto* p = apvts.getRawParameterValue (id); jassert (p != nullptr); return p; };

    keyParam         = raw (key);
    scaleParam       = raw (scale);
    modeParam        = raw (mode);
    retuneParam      = raw (retune);
    humanizeParam    = raw (humanize);
    transposeParam   = raw (transpose);
    rangeParam       = raw (vocalRange);
    gateParam        = raw (inputGate);
    keyFollowParam   = raw (keyFollow);
    keyFollowChParam = raw (keyFollowChannel);
    for (int pc = 0; pc < 12; ++pc)
        customParams[pc] = raw (voc::customNoteID (pc));

    harmonyParam       = raw (harmony);
    formantParam       = raw (formant);
    leadLevelParam     = raw (leadLevel);
    harmonyModeParam   = raw (harmonyMode);
    chordRootParam     = raw (chordRoot);
    chordTypeParam     = raw (chordType);
    chordVoicingParam  = raw (chordVoicing);
    chordRegisterParam = raw (chordRegister);
    glideParam         = raw (harmonyGlide);
    freezeParam        = raw (harmonyFreeze);
    velSensParam       = raw (velocitySens);
    choirSizeParam     = raw (voc::ParamIDs::choirSize);
    choirDetuneParam   = raw (voc::ParamIDs::choirDetune);
    choirTimingParam   = raw (voc::ParamIDs::choirTiming);
    choirSpreadParam   = raw (voc::ParamIDs::choirSpread);
    arpModeParam       = raw (arpMode);
    arpDirParam        = raw (arpDirection);
    arpRateParam       = raw (arpRate);
    for (int v = 0; v < voc::kNumHarmonyVoices; ++v)
    {
        auto& vp = voiceParams[v];
        vp.on       = raw (voc::voiceParamID (v + 1, "On"));
        vp.interval = raw (voc::voiceParamID (v + 1, "Interval"));
        vp.level    = raw (voc::voiceParamID (v + 1, "Level"));
        vp.pan      = raw (voc::voiceParamID (v + 1, "Pan"));
        vp.octave   = raw (voc::voiceParamID (v + 1, "Octave"));
        vp.detune   = raw (voc::voiceParamID (v + 1, "Detune"));
        vp.formant  = raw (voc::voiceParamID (v + 1, "Formant"));
        vp.humanize = raw (voc::voiceParamID (v + 1, "Humanize"));
    }

    mixParam    = raw (mix);
    outputParam = raw (outputGain);
    bypassParam = dynamic_cast<juce::AudioParameterBool*> (apvts.getParameter (bypass));
    jassert (bypassParam != nullptr);

    startTimerHz (20);
}

VOCAudioProcessor::~VOCAudioProcessor()
{
    stopTimer();
}

//==============================================================================
bool VOCAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    const auto in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void VOCAudioProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    currentSampleRate = sampleRate;

    monoChunk.allocate (kChunk, true);
    for (auto* b : { &leadChunk[0], &leadChunk[1], &harmChunk[0], &harmChunk[1] })
        b->allocate (kChunk, true);

    detector.prepare (sampleRate);
    const auto range = voc::vocalRangeHz ((int) rangeParam->load());
    detector.setRange (range.first, range.second);
    lastRange = (int) rangeParam->load();

    const int latency = latencyForSampleRate (sampleRate);
    // Atraso extra maximo: humanize (~25 ms) + coro (ate 60 ms)
    analyzer.prepare (sampleRate, latency, 40.0f, 0.1f);
    leadVoice.prepare (sampleRate);
    for (auto& v : harmonyPool) v.prepare (sampleRate);
    for (auto& d : drift) d = {};

    corrector.reset();
    harmonyEngine.reset();
    arp.reset();
    midiNotes.allNotesOff();
    channelNote.fill (-1);
    channelVel.fill (1.0f);
    keyOverride = -1;
    arpNote = -1;

    mixSmoothed.reset (sampleRate, 0.03);
    gainSmoothed.reset (sampleRate, 0.03);
    bypassFade.reset (sampleRate, 0.010); // crossfade de bypass de 10 ms
    mixSmoothed.setCurrentAndTargetValue (mixParam->load() * 0.01f);
    gainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outputParam->load()));
    bypassFade.setCurrentAndTargetValue (bypassParam->get() ? 0.0f : 1.0f);

    setLatencySamples (latency);
}

void VOCAudioProcessor::releaseResources() {}

//==============================================================================
float VOCAudioProcessor::nextRandom() noexcept
{
    // xorshift32 (sem alocacao, deterministico)
    rngState ^= rngState << 13;
    rngState ^= rngState >> 17;
    rngState ^= rngState << 5;
    return (float) (rngState & 0xFFFFFF) / (float) 0x7FFFFF - 1.0f;
}

void VOCAudioProcessor::handleMidi (const juce::MidiMessage& m) noexcept
{
    const int ch = m.getChannel();
    const bool isKeyFollowChannel = keyFollowEnabledCache && ch == keyFollowChannelCache;

    if (m.isNoteOn())
    {
        if (isKeyFollowChannel)
        {
            keyOverride = m.getNoteNumber() % 12;
            keyOverrideAgeSamples = 0;
            pendingHostKey.store (keyOverride, std::memory_order_relaxed);
            return; // notas do canal de Key Follow nao viram alvo
        }
        midiNotes.noteOn (m.getNoteNumber(), m.getFloatVelocity());
        if (ch >= 1 && ch <= voc::dsp::HarmonyEngine::kStrips)
        {
            channelNote[(size_t) ch - 1] = m.getNoteNumber();
            channelVel[(size_t) ch - 1] = m.getFloatVelocity();
        }
    }
    else if (m.isNoteOff())
    {
        if (isKeyFollowChannel) return;
        midiNotes.noteOff (m.getNoteNumber());
        if (ch >= 1 && ch <= voc::dsp::HarmonyEngine::kStrips && channelNote[(size_t) ch - 1] == m.getNoteNumber())
            channelNote[(size_t) ch - 1] = -1;
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        midiNotes.allNotesOff();
        channelNote.fill (-1);
    }
}

void VOCAudioProcessor::readBlockParameters()
{
    keyFollowEnabledCache = keyFollowParam->load() > 0.5f;
    keyFollowChannelCache = (int) keyFollowChParam->load();

    const int rangeIdx = (int) rangeParam->load();
    if (rangeIdx != lastRange)
    {
        const auto range = voc::vocalRangeHz (rangeIdx);
        detector.setRange (range.first, range.second);
        lastRange = rangeIdx;
    }
    detector.setGateDb (gateParam->load());

    correctorSettings.mode = (int) modeParam->load() == 1 ? voc::dsp::PitchCorrector::Mode::Midi
                                                         : voc::dsp::PitchCorrector::Mode::Auto;
    correctorSettings.retuneMs  = retuneParam->load();
    correctorSettings.humanize  = humanizeParam->load() * 0.01f;
    correctorSettings.transpose = transposeParam->load();

    harmonyAmount    = harmonyParam->load() * 0.01f;
    leadFormantRatio = std::exp2 (formantParam->load() / 12.0f);
    const float leadDb = leadLevelParam->load();
    leadGain = leadDb <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (leadDb);

    auto& hs = harmonySettings;
    hs.mode          = (voc::dsp::HarmonyEngine::Mode) juce::jlimit (0, 5, (int) harmonyModeParam->load());
    hs.chordRoot     = (int) chordRootParam->load();
    hs.chordType     = (voc::dsp::ChordType) (int) chordTypeParam->load();
    hs.openVoicing   = (int) chordVoicingParam->load() == 1;
    hs.registerOffset= (int) chordRegisterParam->load();
    hs.glideMs       = glideParam->load();
    hs.freeze        = freezeParam->load() > 0.5f;
    hs.velocitySens  = velSensParam->load() * 0.01f;
    for (int v = 0; v < voc::kNumHarmonyVoices; ++v)
    {
        auto& st = hs.strips[(size_t) v];
        const auto& vp = voiceParams[v];
        st.on          = vp.on->load() > 0.5f;
        st.interval    = (int) vp.interval->load();
        const float db = vp.level->load();
        st.gain        = db <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (db);
        st.pan         = vp.pan->load() * 0.01f;
        st.octave      = (int) vp.octave->load();
        st.detuneCents = vp.detune->load();
        st.formantSt   = vp.formant->load();
        st.humanize    = vp.humanize->load() * 0.01f;
    }

    choirSize     = juce::jlimit (1, kChoirMax, (int) choirSizeParam->load());
    choirDetune   = choirDetuneParam->load();
    choirTimingMs = choirTimingParam->load();
    choirSpread   = choirSpreadParam->load() * 0.01f;

    arpOctaves = (int) arpModeParam->load();
    arpDir     = (voc::dsp::Arpeggiator::Direction) (int) arpDirParam->load();
    arpRateIdx = (int) arpRateParam->load();
}

void VOCAudioProcessor::updateHarmonyVoices (int n)
{
    using voc::dsp::HarmonyEngine;
    const float dt = (float) n / (float) currentSampleRate;
    const auto& det = detector.getResult();
    if (det.voiced) lastDetectedMidi = det.midiNote;

    const auto& corr = corrector.getOutput();
    const float leadOutMidi = lastDetectedMidi + corr.shiftSemitones;

    const auto& slots = harmonyEngine.update (harmonySettings, det.voiced, corr.targetNote, leadOutMidi,
                                              midiNotes, channelNote, channelVel, arpNote, dt);

    int activeSlots = 0;
    for (const auto& sl : slots) activeSlots += (sl.active && sl.gain > 0.0f) ? 1 : 0;
    const int choirCount = harmonyAmount <= 0.0f ? 0
                         : juce::jmax (1, juce::jmin (choirSize, kMaxActiveVoices / juce::jmax (1, activeSlots)));
    const float choirNorm = 1.0f / std::sqrt ((float) juce::jmax (1, choirCount));
    const float samplesPerMs = (float) currentSampleRate * 0.001f;

    for (int k = 0; k < HarmonyEngine::kSlots; ++k)
    {
        const auto& sl = slots[(size_t) k];
        for (int j = 0; j < kChoirMax; ++j)
        {
            auto& voice = harmonyPool[k * kChoirMax + j];
            auto& d = drift[k * kChoirMax + j];

            if (! sl.active || sl.gain <= 0.0f || j >= choirCount || harmonyAmount <= 0.0f)
            {
                voice.setTargets (1.0f, 1.0f, 0.0f, 0.0f, 0.0f);
                continue;
            }

            // Deriva aleatoria suave: humanize da voz + variacao do coro
            if (--d.countdown <= 0)
            {
                d.pitchTarget = nextRandom();
                d.timeTarget  = 0.5f + 0.5f * nextRandom();
                d.countdown   = (int) ((0.15f + 0.25f * (0.5f + 0.5f * nextRandom())) / dt);
            }
            d.pitch += (d.pitchTarget - d.pitch) * 0.05f;
            d.time  += (d.timeTarget - d.time) * 0.05f;

            // Espalhamento fixo de cada voz do coro (-1..1)
            const float spreadPos = choirCount > 1 ? (float) j / (float) (choirCount - 1) * 2.0f - 1.0f : 0.0f;
            const float choirCents = j == 0 ? 0.0f : choirDetune * (spreadPos + 0.35f * d.pitch);
            const float humanCents = sl.humanize * 12.0f * d.pitch;
            const float delayMs = sl.humanize * 18.0f * d.time
                                + (j == 0 ? 0.0f : choirTimingMs * (0.3f + 0.7f * d.time));

            const float midi = sl.midi + (sl.detuneCents + choirCents + humanCents) * 0.01f;
            const float ratio = juce::jlimit (0.25f, 4.0f, std::exp2 ((midi - lastDetectedMidi) / 12.0f));
            const float formantRatio = std::exp2 (sl.formantSt / 12.0f);

            const float pan = juce::jlimit (-1.0f, 1.0f, sl.pan + (j == 0 ? 0.0f : choirSpread * spreadPos * 0.8f));
            const float angle = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f; // pan de potencia constante
            const float g = sl.gain * harmonyAmount * choirNorm;
            voice.setTargets (ratio, formantRatio, delayMs * samplesPerMs, g * std::cos (angle), g * std::sin (angle));
        }
    }
}

void VOCAudioProcessor::processChunk (juce::AudioBuffer<float>& buffer, int start, int n, int channels, double chunkPpq)
{
    auto* mono = monoChunk.get();
    const float* l = buffer.getReadPointer (0, start);
    const float* r = channels > 1 ? buffer.getReadPointer (1, start) : l;
    for (int i = 0; i < n; ++i)
        mono[i] = 0.5f * (l[i] + r[i]);

    // ---- Analise
    detector.process (mono, n);
    const auto& det = detector.getResult();

    // ---- Arpejador (sobre as notas seguradas)
    if (arpOctaves > 0)
    {
        int held[voc::dsp::MidiNoteTracker::kMaxNotes];
        for (int i = 0; i < midiNotes.numNotes(); ++i) held[i] = midiNotes.noteAt (i);
        arpNote = arp.process (held, midiNotes.numNotes(), arpOctaves, arpDir, arpRateIdx,
                               hostPlaying, chunkPpq, hostBpm, (double) n / currentSampleRate);
    }
    else
        arpNote = -1;

    // ---- Correcao da voz principal
    // O MIDI so assume a voz principal se a harmonia nao estiver usando o MIDI (ou no modo MIDI).
    const bool harmonyUsesMidi = voc::dsp::HarmonyEngine::isMidiMode (harmonySettings.mode) && harmonyAmount > 0.0f;
    const int heldNote = arpNote >= 0 ? arpNote : midiNotes.lastNote();
    const int leadMidi = (correctorSettings.mode == voc::dsp::PitchCorrector::Mode::Midi || ! harmonyUsesMidi) ? heldNote : -1;
    const auto& corr = corrector.update (det.voiced, det.midiNote, leadMidi, correctorSettings,
                                         (float) n / (float) currentSampleRate);

    const float period = det.voiced && det.frequency > 0.0f ? (float) (currentSampleRate / det.frequency) : 0.0f;
    analyzer.setPeriod (period, det.voiced);
    const float* src[2] { l, r };
    analyzer.analyse (src, channels, mono, n);

    // ---- Voz principal (estereo, crossfade para o seco em trechos unvoiced)
    float* leadL = leadChunk[0].get(); float* leadR = leadChunk[1].get();
    std::fill (leadL, leadL + n, 0.0f);
    std::fill (leadR, leadR + n, 0.0f);
    leadVoice.setTargets (std::exp2 (corr.shiftSemitones / 12.0f), leadFormantRatio, 0.0f, 1.0f, 1.0f);
    leadVoice.render (analyzer, leadL, leadR, n, true, false);

    // ---- Harmonias (mono -> pan, so em trechos voiced)
    float* harmL = harmChunk[0].get(); float* harmR = harmChunk[1].get();
    std::fill (harmL, harmL + n, 0.0f);
    std::fill (harmR, harmR + n, 0.0f);
    updateHarmonyVoices (n);
    for (auto& v : harmonyPool)
        v.render (analyzer, harmL, harmR, n, false, true);

    // ---- Mix final (o seco vem do historico do analisador: ja alinhado com a latencia)
    const int64_t u0 = analyzer.chunkStart() - analyzer.latency();
    float* out[2] { buffer.getWritePointer (0, start), buffer.getWritePointer (juce::jmin (1, channels - 1), start) };
    const float* lead[2] { leadL, leadR };
    const float* harm[2] { harmL, harmR };

    for (int i = 0; i < n; ++i)
    {
        const float mixV = mixSmoothed.getNextValue();
        const float gain = gainSmoothed.getNextValue();
        const float proc = bypassFade.getNextValue();
        const float vg   = analyzer.voicedGainAt (i);
        const int64_t u  = u0 + i;

        for (int ch = 0; ch < channels; ++ch)
        {
            const float dry = u >= 0 ? analyzer.readChannel (ch, u) : 0.0f;
            const float leadSig = dry + (lead[ch][i] - dry) * vg;
            const float wet = leadSig * leadGain + harm[ch][i];
            const float processed = (dry * (1.0f - mixV) + wet * mixV) * gain;
            out[ch][i] = dry + (processed - dry) * proc;
        }
    }
}

void VOCAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();

    if (numIn == 1 && numOut > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);
    for (int ch = juce::jmax (numIn, 1); ch < numOut; ++ch)
        if (! (numIn == 1 && ch == 1))
            buffer.clear (ch, 0, numSamples);

    const int channels = juce::jmin (numOut, 2);

    readBlockParameters();

    // Transporte do host (arpejador sincronizado)
    double blockPpq = 0.0;
    hostPlaying = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) hostBpm = *bpm;
            if (auto ppq = pos->getPpqPosition()) blockPpq = *ppq;
            hostPlaying = pos->getIsPlaying();
        }

    const int paramKey = (int) keyParam->load();
    if (keyOverride >= 0)
    {
        keyOverrideAgeSamples += numSamples;
        if (paramKey == keyOverride || keyOverrideAgeSamples > (int) currentSampleRate)
            keyOverride = -1;
    }

    uint16_t customMask = 0;
    for (int pc = 0; pc < 12; ++pc)
        if (customParams[pc]->load() > 0.5f)
            customMask = (uint16_t) (customMask | (1u << pc));

    mixSmoothed.setTargetValue (mixParam->load() * 0.01f);
    gainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (outputParam->load()));
    bypassFade.setTargetValue (bypassParam->get() ? 0.0f : 1.0f);

    const float inRms = buffer.getRMSLevel (0, 0, numSamples);

    auto midiIt = midi.cbegin();
    const auto midiEnd = midi.cend();
    const auto scaleType = (voc::dsp::ScaleType) (int) scaleParam->load();

    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);

        while (midiIt != midiEnd && (*midiIt).samplePosition < start + n)
        {
            handleMidi ((*midiIt).getMessage());
            ++midiIt;
        }

        const int key = keyOverride >= 0 ? keyOverride : paramKey;
        correctorSettings.pitchClassMask = voc::dsp::pitchClassMask (key, scaleType, customMask);
        harmonySettings.scaleMask = correctorSettings.pitchClassMask;

        const double chunkPpq = blockPpq + (double) start / currentSampleRate * hostBpm / 60.0;
        processChunk (buffer, start, n, channels, chunkPpq);
    }

    const auto& det = detector.getResult();
    meters.inputLevel.store (inRms, std::memory_order_relaxed);
    meters.outputLevel.store (buffer.getRMSLevel (0, 0, numSamples), std::memory_order_relaxed);
    meters.voiced.store (det.voiced, std::memory_order_relaxed);
    meters.detectedHz.store (det.voiced ? det.frequency : 0.0f, std::memory_order_relaxed);
    meters.detectedMidi.store (det.midiNote, std::memory_order_relaxed);
    meters.targetNote.store (corrector.getOutput().targetNote, std::memory_order_relaxed);
    meters.shiftSemitones.store (corrector.getOutput().shiftSemitones, std::memory_order_relaxed);
}

//==============================================================================
void VOCAudioProcessor::timerCallback()
{
    const int k = pendingHostKey.exchange (-1, std::memory_order_relaxed);
    if (k >= 0)
        if (auto* p = apvts.getParameter (voc::ParamIDs::key))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 ((float) k));
            p->endChangeGesture();
        }
}

juce::AudioProcessorEditor* VOCAudioProcessor::createEditor()
{
    return new VOCAudioProcessorEditor (*this);
}

void VOCAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("pluginVersion", JucePlugin_VersionString, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VOCAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VOCAudioProcessor();
}
