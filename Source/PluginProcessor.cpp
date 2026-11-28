#include "PluginProcessor.h"
#include "PluginEditor.h"

VOCAudioProcessor::VOCAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VOC", voc::createParameterLayout())
{
    using namespace voc::ParamIDs;
    keyParam         = apvts.getRawParameterValue (key);
    scaleParam       = apvts.getRawParameterValue (scale);
    modeParam        = apvts.getRawParameterValue (mode);
    retuneParam      = apvts.getRawParameterValue (retune);
    humanizeParam    = apvts.getRawParameterValue (humanize);
    transposeParam   = apvts.getRawParameterValue (transpose);
    rangeParam       = apvts.getRawParameterValue (vocalRange);
    gateParam        = apvts.getRawParameterValue (inputGate);
    keyFollowParam   = apvts.getRawParameterValue (keyFollow);
    keyFollowChParam = apvts.getRawParameterValue (keyFollowChannel);
    for (int pc = 0; pc < 12; ++pc)
        customParams[pc] = apvts.getRawParameterValue (voc::customNoteID (pc));
    mixParam    = apvts.getRawParameterValue (mix);
    outputParam = apvts.getRawParameterValue (outputGain);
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
    // Entrada mono ou estereo, saida sempre estereo.
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    const auto in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void VOCAudioProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    currentSampleRate = sampleRate;

    monoChunk.allocate (kChunk, true);
    for (auto& d : dryChunk)
        d.allocate (kChunk, true);

    detector.prepare (sampleRate);
    const auto range = voc::vocalRangeHz ((int) rangeParam->load());
    detector.setRange (range.first, range.second);
    lastRange = (int) rangeParam->load();

    const int latency = latencyForSampleRate (sampleRate);
    shifter.prepare (sampleRate, latency, 40.0f);
    corrector.reset();
    midiNotes.allNotesOff();
    keyOverride = -1;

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
void VOCAudioProcessor::handleMidi (const juce::MidiMessage& m) noexcept
{
    if (m.isNoteOn())
    {
        if (keyFollowEnabledCache && m.getChannel() == keyFollowChannelCache)
        {
            keyOverride = m.getNoteNumber() % 12;
            keyOverrideAgeSamples = 0;
            pendingHostKey.store (keyOverride, std::memory_order_relaxed);
            return; // notas do canal de Key Follow nao viram alvo de afinacao
        }
        midiNotes.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    }
    else if (m.isNoteOff())
    {
        if (keyFollowEnabledCache && m.getChannel() == keyFollowChannelCache)
            return;
        midiNotes.noteOff (m.getNoteNumber());
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        midiNotes.allNotesOff();
    }
}

void VOCAudioProcessor::processChunk (juce::AudioBuffer<float>& buffer, int start, int n, int channels)
{
    // Soma mono para analise
    auto* mono = monoChunk.get();
    const float* l = buffer.getReadPointer (0, start);
    const float* r = channels > 1 ? buffer.getReadPointer (1, start) : l;
    for (int i = 0; i < n; ++i)
        mono[i] = 0.5f * (l[i] + r[i]);

    detector.process (mono, n);
    const auto& det = detector.getResult();

    const auto& corr = corrector.update (det.voiced, det.midiNote, midiNotes.lastNote(),
                                         correctorSettings, (float) n / (float) currentSampleRate);

    const float period = det.voiced && det.frequency > 0.0f ? (float) (currentSampleRate / det.frequency) : 0.0f;
    shifter.setPeriod (period, det.voiced);
    shifter.setRatio (std::exp2 (corr.shiftSemitones / 12.0f));

    float* io[2]  { buffer.getWritePointer (0, start), buffer.getWritePointer (juce::jmin (1, channels - 1), start) };
    float* dry[2] { dryChunk[0].get(), dryChunk[1].get() };
    shifter.process (io, dry, channels, mono, n);

    // Mix / ganho / bypass (o seco ja vem atrasado = alinhado com o processado)
    for (int i = 0; i < n; ++i)
    {
        const float mixV = mixSmoothed.getNextValue();
        const float gain = gainSmoothed.getNextValue();
        const float proc = bypassFade.getNextValue();

        for (int ch = 0; ch < channels; ++ch)
        {
            const float d = dry[ch][i];
            const float processed = (d * (1.0f - mixV) + io[ch][i] * mixV) * gain;
            io[ch][i] = d + (processed - d) * proc;
        }
    }
}

void VOCAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();

    // Entrada mono -> duplica para os dois canais de saida.
    if (numIn == 1 && numOut > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);
    for (int ch = juce::jmax (numIn, 1); ch < numOut; ++ch)
        if (! (numIn == 1 && ch == 1))
            buffer.clear (ch, 0, numSamples);

    const int channels = juce::jmin (numOut, 2);

    // ---- Parametros do bloco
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

    const int paramKey = (int) keyParam->load();
    if (keyOverride >= 0)
    {
        keyOverrideAgeSamples += numSamples;
        // Libera o override quando o host ja refletiu o valor (ou apos 1 s)
        if (paramKey == keyOverride || keyOverrideAgeSamples > (int) currentSampleRate)
            keyOverride = -1;
    }
    const int effectiveKey = keyOverride >= 0 ? keyOverride : paramKey;

    uint16_t customMask = 0;
    for (int pc = 0; pc < 12; ++pc)
        if (customParams[pc]->load() > 0.5f)
            customMask = (uint16_t) (customMask | (1u << pc));

    correctorSettings.mode = (int) modeParam->load() == 1 ? voc::dsp::PitchCorrector::Mode::Midi
                                                         : voc::dsp::PitchCorrector::Mode::Auto;
    correctorSettings.retuneMs  = retuneParam->load();
    correctorSettings.humanize  = humanizeParam->load() * 0.01f;
    correctorSettings.transpose = transposeParam->load();
    // pitchClassMask e recalculado depois do MIDI (Key Follow pode mudar a key no bloco)

    mixSmoothed.setTargetValue (mixParam->load() * 0.01f);
    gainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (outputParam->load()));
    bypassFade.setTargetValue (bypassParam->get() ? 0.0f : 1.0f);

    const float inRms = buffer.getRMSLevel (0, 0, numSamples);

    // ---- Processa em sub-blocos de 64 amostras, aplicando MIDI na posicao certa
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

        const int key = keyOverride >= 0 ? keyOverride : effectiveKey;
        correctorSettings.pitchClassMask = voc::dsp::pitchClassMask (key, scaleType, customMask);

        processChunk (buffer, start, n, channels);
    }

    // ---- Medidores para a UI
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
    // Key Follow MIDI: reflete a tonalidade recebida no parametro (visivel e gravavel no host).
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

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VOCAudioProcessor();
}
