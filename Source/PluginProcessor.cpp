#include "PluginProcessor.h"
#include "PluginEditor.h"

VOCAudioProcessor::VOCAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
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

    sp.vocoder   = raw (voc::ParamIDs::vocoder);
    sp.style     = raw (vocoderStyle);
    sp.carrier   = raw (carrierSource);
    sp.notes     = raw (synthNotes);
    sp.bands     = raw (vocoderBands);
    sp.attack    = raw (vocoderAttack);
    sp.release   = raw (vocoderRelease);
    sp.emphasis  = raw (vocoderEmphasis);
    sp.dynamics  = raw (vocoderDynamics);
    sp.sibilance = raw (sibilance);
    sp.sibMode   = raw (sibilanceMode);
    sp.wave1 = raw (osc1Wave); sp.oct1 = raw (osc1Octave); sp.level1 = raw (osc1Level);
    sp.wave2 = raw (osc2Wave); sp.oct2 = raw (osc2Octave); sp.semi2 = raw (osc2Semi);
    sp.fine2 = raw (osc2Fine); sp.level2 = raw (osc2Level); sp.pw = raw (pulseWidth);
    sp.unison = raw (voc::ParamIDs::unison); sp.detune = raw (unisonDetune); sp.spread = raw (unisonSpread);
    sp.sub = raw (subLevel); sp.noise = raw (noiseLevel); sp.noiseColor = raw (noiseColor);
    sp.tone = raw (synthTone); sp.synthAttack = raw (synthAttack); sp.synthRelease = raw (synthRelease);
    sp.porta = raw (portamento); sp.portaMode = raw (portaMode); sp.bendRange = raw (bendRange);

    for (int l = 0; l < 2; ++l)
    {
        auto& lp = lfoParams[l];
        lp.shape    = raw (voc::lfoParamID (l + 1, "Shape"));
        lp.sync     = raw (voc::lfoParamID (l + 1, "Sync"));
        lp.rate     = raw (voc::lfoParamID (l + 1, "Rate"));
        lp.division = raw (voc::lfoParamID (l + 1, "Division"));
        lp.dest     = raw (voc::lfoParamID (l + 1, "Dest"));
        lp.amount   = raw (voc::lfoParamID (l + 1, "Amount"));
    }
    mp.envAttack = raw (envAttack); mp.envRelease = raw (envRelease);
    mp.envDest = raw (envDest); mp.envAmount = raw (envAmount);
    mp.modulation = raw (modulation);
    mp.vibRate = raw (vibratoRate); mp.vibDepth = raw (vibratoDepth); mp.vibDelay = raw (vibratoDelay);
    mp.fxAmount = raw (fxAmount);
    mp.chorusOn = raw (chorusOn); mp.chorusMode = raw (chorusMode); mp.chorusDepth = raw (chorusDepth);
    mp.chorusRate = raw (chorusRate); mp.chorusMix = raw (chorusMix);
    mp.driveOn = raw (driveOn); mp.driveType = raw (driveType); mp.driveAmount = raw (driveAmount);
    mp.driveTone = raw (driveTone); mp.driveMix = raw (driveMix);
    mp.filterOn = raw (filterOn); mp.filterType = raw (filterType); mp.filterCutoff = raw (filterCutoff);
    mp.filterRes = raw (filterResonance);
    mp.delayOn = raw (delayOn); mp.delaySync = raw (delaySync); mp.delayTime = raw (delayTime);
    mp.delayDiv = raw (delayDivision); mp.delayFb = raw (delayFeedback); mp.delayPing = raw (delayPingPong);
    mp.delayHigh = raw (delayHighCut); mp.delayLow = raw (delayLowCut); mp.delayMix = raw (delayMix);
    mp.reverbOn = raw (reverbOn); mp.reverbType = raw (reverbType); mp.reverbSize = raw (reverbSize);
    mp.reverbDecay = raw (reverbDecay); mp.reverbPre = raw (reverbPreDelay); mp.reverbDamp = raw (reverbDamping);
    mp.reverbMix = raw (reverbMix);
    mp.tone = raw (voc::ParamIDs::tone); mp.limiter = raw (voc::ParamIDs::limiter);
    mp.liveMode = raw (liveMode);
    mp.orbitOn = raw (orbitOn); mp.orbitMode = raw (orbitMode); mp.orbitSync = raw (orbitSync);
    mp.orbitTime = raw (orbitTime); mp.orbitDiv = raw (orbitDivision); mp.orbitFb = raw (orbitFeedback);
    mp.orbitDensity = raw (orbitDensity); mp.orbitWidth = raw (orbitWidth); mp.orbitLow = raw (orbitLowCut);
    mp.orbitHigh = raw (orbitHighCut); mp.orbitModRate = raw (orbitModRate); mp.orbitModDepth = raw (orbitModDepth);
    mp.orbitDuck = raw (orbitDuck); mp.orbitFreeze = raw (orbitFreeze); mp.orbitMix = raw (orbitMix);
    mp.eqOn = raw (eqOn); mp.eqOutput = raw (eqOutput);
    for (int b = 0; b < voc::eqNumBands; ++b)
        for (int f = 0; f < voc::EqBandParam::numFields; ++f)
            mp.eqBand[b][f] = raw (voc::EqBandParam::id (b, (voc::EqBandParam::Field) f));

    mixParam    = raw (mix);
    outputParam = raw (outputGain);
    bypassParam = dynamic_cast<juce::AudioParameterBool*> (apvts.getParameter (bypass));
    jassert (bypassParam != nullptr);

    for (auto* prm : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
            learnParams.add (r);
    for (auto& c : ccMap) c.store (-1);
    for (auto& c : pendingCC) c.store (-1);

    startTimerHz (30);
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
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo())
        return false;
    // Sidechain (carrier externo): opcional, mono ou estereo
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void VOCAudioProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    currentSampleRate = sampleRate;

    monoChunk.allocate (kChunk, true);
    for (auto* b : { &leadChunk[0], &leadChunk[1], &harmChunk[0], &harmChunk[1],
                     &vocChunk[0], &vocChunk[1], &carChunk[0], &carChunk[1], &modChunk,
                     &wetChunk[0], &wetChunk[1], &procChunk[0], &procChunk[1] })
        b->allocate (kChunk, true);

    detector.prepare (sampleRate);
    const auto range = voc::vocalRangeHz ((int) rangeParam->load());
    detector.setRange (range.first, range.second);
    lastRange = (int) rangeParam->load();

    // Capacidade para a latencia do STUDIO; o modo atual escolhe a latencia em uso.
    engineMode = juce::jlimit (0, 1, (int) mp.liveMode->load());
    const int latency = latencyForMode (sampleRate, engineMode);
    const int maxLatency = latencyForMode (sampleRate, 1);
    // Atraso extra maximo: humanize (~25 ms) + coro (ate 60 ms)
    analyzer.prepare (sampleRate, maxLatency, 40.0f, 0.1f);
    analyzer.setLatency (latency);
    engineLatency.store (latency);
    pendingHostLatency.store (-1);
    controlDelayChunks = juce::jmax (0, (latency - (int) std::lround (kDetectorDelaySec * sampleRate)) / kChunk);
    for (auto& d : detRing) d = {};
    detPos = 0;
    ctrlDet = {};
    engineFade.reset (sampleRate, 0.008);
    engineFade.setCurrentAndTargetValue (1.0f);

    fx.prepare (sampleRate);
    for (auto& o : lfo) o.reset();
    envFollower.reset();
    vibrato.reset();
    mod = {};
    volumeSmoothed.reset (sampleRate, 0.005);
    panSmoothed.reset (sampleRate, 0.005);
    volumeSmoothed.setCurrentAndTargetValue (1.0f);
    panSmoothed.setCurrentAndTargetValue (0.0f);
    leadVoice.prepare (sampleRate);
    for (auto& v : harmonyPool) v.prepare (sampleRate);
    for (auto& d : drift) d = {};

    synth.prepare (sampleRate);
    vocoder.prepare (sampleRate);
    int scSize = 1;
    while (scSize < maxLatency + kChunk + 8) scSize <<= 1;
    for (auto& r : scRing) r.assign ((size_t) scSize, 0.0f);
    scMask = scSize - 1;
    scPos = -1;
    pitchBend = 0.0f;
    currentSlots = nullptr;
    vocoderSmoothed.reset (sampleRate, 0.03);
    vocoderSmoothed.setCurrentAndTargetValue (sp.vocoder->load() * 0.01f);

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
    presetFade.reset (sampleRate, 0.010);
    presetFade.setCurrentAndTargetValue (1.0f);
    presetFadeAtZero.store (false);
    prepared = true;
    mixSmoothed.setCurrentAndTargetValue (mixParam->load() * 0.01f);
    gainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outputParam->load()));
    bypassFade.setCurrentAndTargetValue (bypassParam->get() ? 0.0f : 1.0f);

    setLatencySamples (latency);
}

void VOCAudioProcessor::releaseResources() { prepared = false; }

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

    if (m.isProgramChange())
    {
        pendingProgram.store (m.getProgramChangeNumber(), std::memory_order_relaxed);
        return;
    }

    if (m.isController())
    {
        const int cc = m.getControllerNumber();
        if (cc >= 0 && cc < kNumCC)
        {
            if (learnTarget.load (std::memory_order_relaxed) >= 0)
                learnedCC.store (cc, std::memory_order_relaxed);
            else if (ccMap[(size_t) cc].load (std::memory_order_relaxed) >= 0)
                pendingCC[(size_t) cc].store (m.getControllerValue(), std::memory_order_relaxed);
        }
    }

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
        vibrato.noteStart();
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
    else if (m.isPitchWheel())
    {
        if (! isKeyFollowChannel)
            pitchBend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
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

    // ---- Vocoder / carrier synth
    auto dbToGain = [] (float db) { return db <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (db); };
    vocoderAmount = sp.vocoder->load() * 0.01f;
    synthNoteSource = (SynthNoteSource) juce::jlimit (0, 3, (int) sp.notes->load());
    carrierFromSidechain = (int) sp.carrier->load() == 1;
    auto& vs = vocoderSettings;
    vs.style      = (voc::dsp::Vocoder::Style) juce::jlimit (0, 3, (int) sp.style->load());
    vs.bands      = voc::vocoderBandCount ((int) sp.bands->load());
    vs.attackMs   = sp.attack->load();
    vs.releaseMs  = sp.release->load();
    vs.emphasis   = sp.emphasis->load() * 0.01f;
    vs.dynamics   = sp.dynamics->load() * 0.01f;
    vs.formantRatio = leadFormantRatio; // o macro FORMANT tambem move os formantes do vocoder
    vs.sibilance  = sp.sibilance->load() * 0.01f;
    vs.sibilanceExclusive = (int) sp.sibMode->load() == 1;

    auto& ss = synthSettings;
    ss.wave1  = (voc::dsp::CarrierSynth::Wave) juce::jlimit (0, 5, (int) sp.wave1->load());
    ss.oct1   = (int) sp.oct1->load();
    ss.level1 = dbToGain (sp.level1->load());
    ss.wave2  = (voc::dsp::CarrierSynth::Wave) juce::jlimit (0, 5, (int) sp.wave2->load());
    ss.oct2   = (int) sp.oct2->load();
    ss.semi2  = (int) sp.semi2->load();
    ss.fine2  = sp.fine2->load();
    ss.level2 = dbToGain (sp.level2->load());
    ss.pulseWidth   = sp.pw->load() * 0.01f;
    ss.unison       = (int) sp.unison->load();
    ss.unisonDetune = sp.detune->load();
    ss.unisonSpread = sp.spread->load() * 0.01f;
    ss.subLevel     = dbToGain (sp.sub->load());
    ss.noiseLevel   = dbToGain (sp.noise->load());
    ss.noiseColor   = sp.noiseColor->load() * 0.01f;
    ss.tone         = sp.tone->load() * 0.01f;
    ss.attackMs     = sp.synthAttack->load();
    ss.releaseMs    = sp.synthRelease->load();
    ss.portamentoMs = sp.porta->load();
    ss.portaLegato  = (int) sp.portaMode->load() == 1;
    bendRangeSt     = sp.bendRange->load();

    pulseWidthBase = ss.pulseWidth;

    // ---- Moduladores
    for (int l = 0; l < 2; ++l)
    {
        const auto& lp = lfoParams[l];
        lfoSettings[l].shape    = (voc::dsp::Lfo::Shape) juce::jlimit (0, 5, (int) lp.shape->load());
        lfoSettings[l].sync     = lp.sync->load() > 0.5f;
        lfoSettings[l].rateHz   = lp.rate->load();
        lfoSettings[l].division = (int) lp.division->load();
        lfoDest[l]   = (int) lp.dest->load();
        lfoAmount[l] = lp.amount->load() * 0.01f;
    }
    envAttackMs  = mp.envAttack->load();
    envReleaseMs = mp.envRelease->load();
    envDestIdx   = (int) mp.envDest->load();
    envAmountV   = mp.envAmount->load() * 0.01f;
    modMacro     = mp.modulation->load() * 0.01f;
    vibRate  = mp.vibRate->load();
    vibDepth = mp.vibDepth->load();
    vibDelay = mp.vibDelay->load();

    // ---- FX RACK
    auto& fs = fxSettings;
    auto on = [] (std::atomic<float>* p) { return p->load() > 0.5f; };
    fs.amount = mp.fxAmount->load() * 0.01f;
    fs.chorusOn = on (mp.chorusOn); fs.chorusMode = (int) mp.chorusMode->load();
    fs.chorusDepth = mp.chorusDepth->load() * 0.01f; fs.chorusRate = mp.chorusRate->load(); fs.chorusMix = mp.chorusMix->load() * 0.01f;
    fs.driveOn = on (mp.driveOn); fs.driveType = (int) mp.driveType->load();
    fs.driveDb = mp.driveAmount->load(); fs.driveTone = mp.driveTone->load() * 0.01f; fs.driveMix = mp.driveMix->load() * 0.01f;
    fs.filterOn = on (mp.filterOn); fs.filterType = (int) mp.filterType->load();
    fs.filterCutoff = mp.filterCutoff->load(); fs.filterResonance = mp.filterRes->load() * 0.01f;
    fs.delayOn = on (mp.delayOn); fs.pingPong = on (mp.delayPing);
    delaySyncOn = on (mp.delaySync); delayMsParam = mp.delayTime->load(); delayDivIdx = (int) mp.delayDiv->load();
    fs.delayFeedback = mp.delayFb->load() * 0.01f; fs.delayHighCut = mp.delayHigh->load(); fs.delayLowCut = mp.delayLow->load();
    fs.delayMix = mp.delayMix->load() * 0.01f;
    fs.reverbOn = on (mp.reverbOn); fs.reverbType = (int) mp.reverbType->load();
    fs.reverbSize = mp.reverbSize->load() * 0.01f; fs.reverbDecay = mp.reverbDecay->load();
    fs.reverbPreDelayMs = mp.reverbPre->load(); fs.reverbDamping = mp.reverbDamp->load() * 0.01f;
    fs.reverbMix = mp.reverbMix->load() * 0.01f;
    fs.tone = mp.tone->load() * 0.01f; fs.limiter = on (mp.limiter);
    fs.eq.eqOn = on (mp.eqOn); fs.eq.eqOutputDb = mp.eqOutput->load();
    for (int b = 0; b < voc::eqNumBands; ++b)
    {
        using F = voc::EqBandParam::Field;
        auto v = [this, b] (F f) { return mp.eqBand[b][(int) f]->load(); };
        auto& e = fs.eq.eq[(size_t) b];
        e.on = v (F::on) > 0.5f; e.type = (int) v (F::type); e.freq = v (F::freq); e.gainDb = v (F::gain); e.q = v (F::q);
        e.slope = (int) v (F::slope); e.stereo = (int) v (F::stereo); e.dynRangeDb = v (F::dynRange); e.dynThresholdDb = v (F::dynThreshold);
    }
    fs.orbitOn = on (mp.orbitOn);
    fs.orbit.mode = (int) mp.orbitMode->load();
    orbitSyncOn = on (mp.orbitSync); orbitMsParam = mp.orbitTime->load(); orbitDivIdx = (int) mp.orbitDiv->load();
    fs.orbit.feedback = mp.orbitFb->load() * 0.01f; fs.orbit.density = mp.orbitDensity->load() * 0.01f;
    fs.orbit.width = mp.orbitWidth->load() * 0.01f; fs.orbit.lowCutHz = mp.orbitLow->load(); fs.orbit.highCutHz = mp.orbitHigh->load();
    fs.orbit.modRateHz = mp.orbitModRate->load(); fs.orbit.modDepth = mp.orbitModDepth->load() * 0.01f;
    fs.orbit.duck = mp.orbitDuck->load() * 0.01f; fs.orbit.freeze = on (mp.orbitFreeze); fs.orbit.mix = mp.orbitMix->load() * 0.01f;

    arpOctaves = (int) arpModeParam->load();
    arpDir     = (voc::dsp::Arpeggiator::Direction) (int) arpDirParam->load();
    arpRateIdx = (int) arpRateParam->load();
}

void VOCAudioProcessor::updateHarmonyVoices (int n)
{
    using voc::dsp::HarmonyEngine;
    const float dt = (float) n / (float) currentSampleRate;
    const auto& det = ctrlDet;
    if (det.voiced) lastDetectedMidi = det.midiNote;

    const auto& corr = corrector.getOutput();
    const float leadOutMidi = lastDetectedMidi + corr.shiftSemitones;

    const auto& slots = harmonyEngine.update (harmonySettings, det.voiced, corr.targetNote, leadOutMidi,
                                              midiNotes, channelNote, channelVel, arpNote, dt);
    currentSlots = &slots;

    int activeSlots = 0;
    for (const auto& sl : slots) activeSlots += (sl.active && sl.gain > 0.0f) ? 1 : 0;
    const int maxVoices = engineMode == 1 ? kPoolSize : kMaxActiveVoices; // STUDIO: coro completo (8 x 8)
    const int choirCount = harmonyEff <= 0.0f ? 0
                         : juce::jmax (1, juce::jmin (choirSize, maxVoices / juce::jmax (1, activeSlots)));
    const float choirNorm = 1.0f / std::sqrt ((float) juce::jmax (1, choirCount));
    const float samplesPerMs = (float) currentSampleRate * 0.001f;

    for (int k = 0; k < HarmonyEngine::kSlots; ++k)
    {
        const auto& sl = slots[(size_t) k];
        for (int j = 0; j < kChoirMax; ++j)
        {
            auto& voice = harmonyPool[k * kChoirMax + j];
            auto& d = drift[k * kChoirMax + j];

            if (! sl.active || sl.gain <= 0.0f || j >= choirCount || harmonyEff <= 0.0f)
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

            const float midi = sl.midi + (sl.detuneCents + choirCents + humanCents) * 0.01f + mod.pitchSt;
            const float ratio = juce::jlimit (0.25f, 4.0f, std::exp2 ((midi - lastDetectedMidi) / 12.0f));
            const float formantRatio = std::exp2 ((sl.formantSt + mod.formantSt) / 12.0f);

            const float pan = juce::jlimit (-1.0f, 1.0f, sl.pan + (j == 0 ? 0.0f : choirSpread * spreadPos * 0.8f));
            const float angle = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f; // pan de potencia constante
            const float g = sl.gain * harmonyEff * choirNorm;
            voice.setTargets (ratio, formantRatio, delayMs * samplesPerMs, g * std::cos (angle), g * std::sin (angle));
        }
    }
}

static float midiToHzF (float m) noexcept { return 440.0f * std::exp2 ((m - 69.0f) / 12.0f); }

void VOCAudioProcessor::updateSynthNotes()
{
    using CS = voc::dsp::CarrierSynth;
    CS::Note notes[CS::kMaxVoices];
    int count = 0;
    synthSettings.bendSemitones = pitchBend * bendRangeSt + mod.pitchSt;
    synthSettings.pulseWidth = juce::jlimit (0.05f, 0.95f, pulseWidthBase + mod.pw);

    const bool midiHeld = midiNotes.hasNotes() || arpNote >= 0;
    const bool useMidi = synthNoteSource == SynthNoteSource::Midi
                      || (synthNoteSource == SynthNoteSource::Auto && midiHeld);
    if (useMidi)
    {
        if (arpNote >= 0)
            notes[count++] = { arpNote, (float) arpNote, 1.0f };
        else
        {
            const int total = midiNotes.numNotes();
            for (int i = juce::jmax (0, total - CS::kMaxVoices); i < total; ++i)
            {
                const int nn = midiNotes.noteAt (i);
                const float g = 1.0f - harmonySettings.velocitySens * (1.0f - midiNotes.velocityAt (i));
                notes[count++] = { nn, (float) nn, g };
            }
        }
    }
    else
    {
        // Segue a voz ja afinada (hard tune => carrier "quantizado", efeito robo classico)
        const float leadOut = lastDetectedMidi + corrector.getOutput().shiftSemitones;
        notes[count++] = { -1, leadOut, 1.0f };
        if (synthNoteSource == SynthNoteSource::VoiceHarmony && currentSlots != nullptr)
            for (int k = 0; k < voc::dsp::HarmonyEngine::kSlots && count < CS::kMaxVoices; ++k)
            {
                const auto& sl = (*currentSlots)[(size_t) k];
                if (sl.active && sl.gain > 0.0f)
                    notes[count++] = { -10 - k, sl.midi + sl.detuneCents * 0.01f, sl.gain };
            }
    }
    synth.setNotes (notes, count, synthSettings);
}

void VOCAudioProcessor::renderVocoder (const juce::AudioBuffer<float>&, int /*start*/, int n, int /*scOffset*/, int scChannels)
{
    float* vl = vocChunk[0].get(); float* vr = vocChunk[1].get();
    if (vocoderSmoothed.getCurrentValue() <= 0.0f && vocoderSmoothed.getTargetValue() <= 0.0f)
    {
        std::fill (vl, vl + n, 0.0f);
        std::fill (vr, vr + n, 0.0f);
        return;
    }

    float* cl = carChunk[0].get(); float* cr = carChunk[1].get();
    if (carrierFromSidechain && scChannels > 0)
    {
        // Carrier externo atrasado pela latencia (fica alinhado com a voz)
        const int64_t first = scPos - n + 1 - analyzer.latency();
        for (int i = 0; i < n; ++i)
        {
            const int64_t idx = first + i;
            cl[i] = idx >= 0 ? scRing[0][(size_t) (idx & scMask)] : 0.0f;
            cr[i] = idx >= 0 ? scRing[1][(size_t) (idx & scMask)] : 0.0f;
        }
    }
    else
    {
        std::fill (cl, cl + n, 0.0f);
        std::fill (cr, cr + n, 0.0f);
        updateSynthNotes();
        synth.render (cl, cr, n, synthSettings);
    }

    // Modulador = voz seca alinhada com a saida (u = t - latencia)
    float* modSig = modChunk.get();
    const int64_t u0 = analyzer.chunkStart() - analyzer.latency();
    for (int i = 0; i < n; ++i)
        modSig[i] = u0 + i >= 0 ? analyzer.readMono (u0 + i) : 0.0f;

    vocoderSettings.voiceHz = midiToHzF (lastDetectedMidi);
    vocoder.process (modSig, cl, cr, analyzer.voicedGains(), vl, vr, n, vocoderSettings);
}

void VOCAudioProcessor::computeModulation (int n, double chunkPpq, const float* mono)
{
    const double sec = (double) n / currentSampleRate;
    ModState m;

    auto apply = [&m] (int dest, float v, float amt, bool bipolar)
    {
        if (dest <= 0 || amt == 0.0f) return;
        const float x = v * amt;
        switch (dest)
        {
            case 1: m.pitchSt   += x * 12.0f; break;
            case 2: m.formantSt += x * 12.0f; break;
            case 3: m.cutoffOct += x * 4.0f; break;
            case 4: m.vocoder   += x; break;
            case 5: m.harmony   += x; break;
            case 6:
            {
                float u = bipolar ? 0.5f * (v + 1.0f) : v;   // 0..1
                if (amt < 0.0f) u = 1.0f - u;                // negativo: inverte (ducking)
                m.volume *= 1.0f - std::abs (amt) * (1.0f - u);
                break;
            }
            case 7: m.pan += x; break;
            case 8: m.pw  += x * 0.45f; break;
            default: break;
        }
    };

    for (int l = 0; l < 2; ++l)
    {
        const float v = lfo[l].advance (lfoSettings[l], sec, hostPlaying, chunkPpq, hostBpm);
        apply (lfoDest[l], v, lfoAmount[l] * modMacro, true);
    }
    const float e = envFollower.process (mono, n, currentSampleRate, envAttackMs, envReleaseMs);
    apply (envDestIdx, e, envAmountV * modMacro, false);

    // Vibrato (fora do macro MODULATION): comeca a cada nota cantada ou tocada
    const bool sounding = ctrlDet.voiced || midiNotes.hasNotes();
    m.pitchSt += vibrato.advance (sec, vibRate, vibDepth, vibDelay, sounding);

    m.pan = juce::jlimit (-1.0f, 1.0f, m.pan);
    mod = m;

    harmonyEff     = juce::jlimit (0.0f, 1.0f, harmonyAmount + m.harmony);
    leadFormantEff = leadFormantRatio * std::exp2 (m.formantSt / 12.0f);
    vocoderSettings.formantRatio = juce::jlimit (0.5f, 2.0f, leadFormantEff);
    vocoderSmoothed.setTargetValue (juce::jlimit (0.0f, 1.0f, vocoderAmount + m.vocoder));
    volumeSmoothed.setTargetValue (m.volume);
    panSmoothed.setTargetValue (m.pan);
}

void VOCAudioProcessor::applyEngineMode (int newMode)
{
    engineMode = newMode;
    const int latency = latencyForMode (currentSampleRate, newMode);
    analyzer.setLatency (latency);
    leadVoice.reset();
    for (auto& v : harmonyPool) v.reset();
    vocoder.reset();
    corrector.reset();
    for (auto& d : detRing) d = {};
    detPos = 0;
    ctrlDet = {};
    controlDelayChunks = juce::jmax (0, (latency - (int) std::lround (kDetectorDelaySec * currentSampleRate)) / kChunk);
    engineLatency.store (latency, std::memory_order_relaxed);
    pendingHostLatency.store (latency, std::memory_order_relaxed);
}

void VOCAudioProcessor::processChunk (juce::AudioBuffer<float>& buffer, int start, int n, int mainInputs,
                                      int scOffset, int scChannels, double chunkPpq)
{
    auto* mono = monoChunk.get();
    const float* l = buffer.getReadPointer (0, start);
    const float* r = mainInputs > 1 ? buffer.getReadPointer (1, start) : l;

    // Sidechain: lido antes de qualquer escrita (com entrada mono, o canal 1 do buffer e o sidechain)
    for (int i = 0; i < n; ++i)
    {
        ++scPos;
        const float a = scChannels > 0 ? buffer.getSample (scOffset, start + i) : 0.0f;
        const float b = scChannels > 1 ? buffer.getSample (scOffset + 1, start + i) : a;
        scRing[0][(size_t) (scPos & scMask)] = a;
        scRing[1][(size_t) (scPos & scMask)] = b;
    }
    for (int i = 0; i < n; ++i)
        mono[i] = 0.5f * (l[i] + r[i]);

    // ---- Analise
    detector.process (mono, n);
    const auto& det = detector.getResult();

    // Alinhamento das decisoes de afinacao com a saida: o detector "ve" a voz com ~33 ms
    // de atraso; com mais latencia (STUDIO) a decisao chega quase junto com o audio.
    detRing[detPos] = det;
    ctrlDet = detRing[(detPos - controlDelayChunks + kDetRing) % kDetRing];
    detPos = (detPos + 1) % kDetRing;

    computeModulation (n, chunkPpq, mono);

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
    const bool harmonyUsesMidi = voc::dsp::HarmonyEngine::isMidiMode (harmonySettings.mode) && harmonyEff > 0.0f;
    const int heldNote = arpNote >= 0 ? arpNote : midiNotes.lastNote();
    const int leadMidi = (correctorSettings.mode == voc::dsp::PitchCorrector::Mode::Midi || ! harmonyUsesMidi) ? heldNote : -1;
    const auto& corr = corrector.update (ctrlDet.voiced, ctrlDet.midiNote, leadMidi, correctorSettings,
                                         (float) n / (float) currentSampleRate);

    const float period = det.voiced && det.frequency > 0.0f ? (float) (currentSampleRate / det.frequency) : 0.0f;
    analyzer.setPeriod (period, det.voiced);
    const float* src[2] { l, r };
    analyzer.analyse (src, 2, mono, n);

    // ---- Voz principal (estereo, crossfade para o seco em trechos unvoiced)
    float* leadL = leadChunk[0].get(); float* leadR = leadChunk[1].get();
    std::fill (leadL, leadL + n, 0.0f);
    std::fill (leadR, leadR + n, 0.0f);
    leadVoice.setTargets (std::exp2 ((corr.shiftSemitones + mod.pitchSt) / 12.0f), leadFormantEff, 0.0f, 1.0f, 1.0f);
    leadVoice.render (analyzer, leadL, leadR, n, true, false);

    // ---- Harmonias (mono -> pan, so em trechos voiced)
    float* harmL = harmChunk[0].get(); float* harmR = harmChunk[1].get();
    std::fill (harmL, harmL + n, 0.0f);
    std::fill (harmR, harmR + n, 0.0f);
    updateHarmonyVoices (n);
    for (auto& v : harmonyPool)
        v.render (analyzer, harmL, harmR, n, false, true);

    // ---- Vocoder (carrier synth ou sidechain)
    renderVocoder (buffer, start, n, scOffset, scChannels);

    // ---- Mix final (o seco vem do historico do analisador: ja alinhado com a latencia)
    const int64_t u0 = analyzer.chunkStart() - analyzer.latency();
    const int outChannels = juce::jmin (2, buffer.getNumChannels());
    float* out[2] { buffer.getWritePointer (0, start), buffer.getWritePointer (outChannels - 1, start) };
    const float* lead[2] { leadL, leadR };
    const float* harm[2] { harmL, harmR };
    const float* voc[2] { vocChunk[0].get(), vocChunk[1].get() };

    float* wet[2]  { wetChunk[0].get(), wetChunk[1].get() };
    float* procB[2] { procChunk[0].get(), procChunk[1].get() };

    // 1) sinal processado (voz afinada + harmonias + vocoder) com volume/pan modulados
    for (int i = 0; i < n; ++i)
    {
        const float vocA = vocoderSmoothed.getNextValue();
        const float vol  = volumeSmoothed.getNextValue();
        const float pan  = panSmoothed.getNextValue();
        const float vg   = analyzer.voicedGainAt (i);
        const int64_t u  = u0 + i;
        for (int ch = 0; ch < 2; ++ch)
        {
            const float dry = u >= 0 ? analyzer.readChannel (ch, u) : 0.0f;
            const float leadSig = dry + (lead[ch][i] - dry) * vg;
            const float panG = ch == 0 ? juce::jmin (1.0f, 1.0f - pan) : juce::jmin (1.0f, 1.0f + pan);
            wet[ch][i] = (leadSig * leadGain + harm[ch][i] + voc[ch][i] * vocA) * vol * panG;
        }
    }

    // 2) FX RACK (chorus -> drive -> filtro -> delay -> reverb) no sinal processado
    fx.processWet (wet[0], wet[1], n, fxSettings, mod.cutoffOct, monoChunk.get());

    // 3) mix seco/processado + ganho de saida
    for (int i = 0; i < n; ++i)
    {
        const float mixV = mixSmoothed.getNextValue();
        const float gain = gainSmoothed.getNextValue();
        const int64_t u  = u0 + i;
        for (int ch = 0; ch < 2; ++ch)
        {
            const float dry = u >= 0 ? analyzer.readChannel (ch, u) : 0.0f;
            procB[ch][i] = (dry * (1.0f - mixV) + wet[ch][i] * mixV) * gain;
        }
    }

    // 4) tone + limiter (fim da cadeia)
    fx.processMaster (procB[0], procB[1], n, fxSettings);

    // 5) bypass sem clique + fade da troca LIVE/STUDIO
    for (int i = 0; i < n; ++i)
    {
        const float proc = bypassFade.getNextValue();
        const float eng  = engineFade.getNextValue() * presetFade.getNextValue();
        const int64_t u  = u0 + i;
        for (int ch = 0; ch < outChannels; ++ch)
        {
            const float dry = u >= 0 ? analyzer.readChannel (ch, u) : 0.0f;
            out[ch][i] = (dry + (procB[ch][i] - dry) * proc) * eng;
        }
    }
}

void VOCAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    if (! prepared)   // host chamou sem prepareToPlay: silencio em vez de crash
    {
        buffer.clear();
        return;
    }

    const int numSamples = buffer.getNumSamples();
    const int mainInputs = juce::jlimit (1, 2, getChannelCountOfBus (true, 0));
    const int scOffset = mainInputs;
    int scChannels = 0;
    if (getBusCount (true) > 1)
        if (auto* scBus = getBus (true, 1); scBus != nullptr && scBus->isEnabled())
            scChannels = juce::jlimit (0, juce::jmax (0, buffer.getNumChannels() - scOffset), scBus->getNumberOfChannels());

    readBlockParameters();

    // Troca LIVE/STUDIO: fade-out de 8 ms, troca a latencia, fade-in (o host e avisado pelo timer)
    const int wantedMode = juce::jlimit (0, 1, (int) mp.liveMode->load());
    if (wantedMode != engineMode)
    {
        if (engineFade.getCurrentValue() <= 0.0f)
        {
            applyEngineMode (wantedMode);
            engineFade.setTargetValue (1.0f);
        }
        else
            engineFade.setTargetValue (0.0f);
    }

    // Troca de preset: fade-out de 10 ms; o message thread aplica os valores no silencio
    const bool presetMute = presetFadeRequest.load (std::memory_order_acquire);
    presetFade.setTargetValue (presetMute ? 0.0f : 1.0f);
    if (presetMute && presetFade.getCurrentValue() <= 0.0f && ! presetFadeAtZero.load())
    {
        fx.reset();                 // caudas do preset anterior nao vazam para o novo
        presetFadeAtZero.store (true, std::memory_order_release);
    }
    else if (! presetMute)
        presetFadeAtZero.store (false);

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
    fxSettings.orbit.timeSeconds = orbitSyncOn ? (float) juce::jmin (2.0, voc::dsp::divisionBeats (orbitDivIdx) * 60.0 / juce::jmax (20.0, hostBpm))
                                               : orbitMsParam * 0.001f;
    fxSettings.delaySeconds = delaySyncOn ? (float) (voc::dsp::divisionBeats (delayDivIdx) * 60.0 / juce::jmax (20.0, hostBpm))
                                          : delayMsParam * 0.001f;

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
        processChunk (buffer, start, n, mainInputs, scOffset, scChannels, chunkPpq);
    }

    const auto& det = detector.getResult();
    const float outRms = buffer.getRMSLevel (0, 0, numSamples);
    meters.inputLevel.store (inRms, std::memory_order_relaxed);
    meters.outputLevel.store (outRms, std::memory_order_relaxed);
    storeMax (meters.inputPeak, inRms);
    storeMax (meters.outputPeak, outRms);

    // notas cantadas para o detector de tonalidade (a cada ~20 ms)
    noteClock += numSamples;
    const int notePeriod = (int) (currentSampleRate * 0.02);
    if (noteClock >= notePeriod)
    {
        noteClock %= juce::jmax (1, notePeriod);
        if (det.voiced)
        {
            int s1, n1, s2, n2;
            noteFifo.prepareToWrite (1, s1, n1, s2, n2);
            if (n1 > 0) noteBuffer[(size_t) s1] = det.midiNote;
            noteFifo.finishedWrite (n1 + n2);
        }
    }
    meters.voiced.store (det.voiced, std::memory_order_relaxed);
    meters.detectedHz.store (det.voiced ? det.frequency : 0.0f, std::memory_order_relaxed);
    meters.detectedMidi.store (det.midiNote, std::memory_order_relaxed);
    meters.targetNote.store (corrector.getOutput().targetNote, std::memory_order_relaxed);
    meters.shiftSemitones.store (corrector.getOutput().shiftSemitones, std::memory_order_relaxed);
}

//==============================================================================
void VOCAudioProcessor::timerCallback()
{
    const int lat = pendingHostLatency.exchange (-1, std::memory_order_relaxed);
    if (lat >= 0)
        setLatencySamples (lat);

    const int k = pendingHostKey.exchange (-1, std::memory_order_relaxed);
    if (k >= 0)
        if (auto* p = apvts.getParameter (voc::ParamIDs::key))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 ((float) k));
            p->endChangeGesture();
        }

    // Program Change -> preset da lista
    const int pc = pendingProgram.exchange (-1, std::memory_order_relaxed);
    if (pc >= 0 && pc < presetManager.getPresets().size())
        loadPreset (pc);

    // troca de preset: aplica quando o audio chegou ao silencio (ou sem audio rodando)
    if (pendingPreset.isValid() && (presetFadeAtZero.load (std::memory_order_acquire) || ++pendingTicks > 5))
    {
        const auto tree = pendingPreset;
        pendingPreset = {};
        presetManager.applyTree (tree, isKeyLocked());
        presetManager.setCurrent (pendingIndex, tree.getProperty ("name").toString(), tree.getProperty ("category").toString());
        presetFadeRequest.store (false, std::memory_order_release);
    }

    // detector de tonalidade
    {
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        if (lastKeyDecay > 0.0)
            keyDetector.decay ((float) juce::jlimit (0.0, 1.0, now - lastKeyDecay));
        lastKeyDecay = now;
        int s1, n1, s2, n2;
        const int ready = noteFifo.getNumReady();
        noteFifo.prepareToRead (ready, s1, n1, s2, n2);
        for (int i = 0; i < n1; ++i) keyDetector.addNote (noteBuffer[(size_t) (s1 + i)], 0.02f);
        for (int i = 0; i < n2; ++i) keyDetector.addNote (noteBuffer[(size_t) (s2 + i)], 0.02f);
        noteFifo.finishedRead (n1 + n2);
    }

    // MIDI Learn: associa o CC recebido ao parametro em aprendizado
    const int learned = learnedCC.exchange (-1, std::memory_order_relaxed);
    const int target = learnTarget.load();
    if (learned >= 0 && target >= 0)
    {
        for (auto& c : ccMap)               // um parametro = um CC
            if (c.load() == target) c.store (-1);
        ccMap[(size_t) learned].store (target);
        learnTarget.store (-1);
    }

    for (int cc = 0; cc < kNumCC; ++cc)
    {
        const int v = pendingCC[(size_t) cc].exchange (-1, std::memory_order_relaxed);
        const int idx = ccMap[(size_t) cc].load();
        if (v >= 0 && idx >= 0 && idx < learnParams.size())
        {
            auto* prm = learnParams[idx];
            prm->beginChangeGesture();
            prm->setValueNotifyingHost ((float) v / 127.0f);
            prm->endChangeGesture();
        }
    }
}

int VOCAudioProcessor::indexOfParam (const juce::String& paramID) const
{
    for (int i = 0; i < learnParams.size(); ++i)
        if (learnParams[i]->getParameterID() == paramID)
            return i;
    return -1;
}

void VOCAudioProcessor::startMidiLearn (const juce::String& paramID)
{
    learnedCC.store (-1);
    learnTarget.store (indexOfParam (paramID));
}

void VOCAudioProcessor::clearMidiLearn (const juce::String& paramID)
{
    const int idx = indexOfParam (paramID);
    for (auto& c : ccMap)
        if (idx >= 0 && c.load() == idx) c.store (-1);
}

int VOCAudioProcessor::getMidiLearnCC (const juce::String& paramID) const
{
    const int idx = indexOfParam (paramID);
    for (int cc = 0; cc < kNumCC; ++cc)
        if (idx >= 0 && ccMap[(size_t) cc].load() == idx) return cc;
    return -1;
}

juce::String VOCAudioProcessor::getMidiLearnTargetID() const
{
    const int t = learnTarget.load();
    return (t >= 0 && t < learnParams.size()) ? learnParams[t]->getParameterID() : juce::String();
}

bool VOCAudioProcessor::isMidiLearning (const juce::String& paramID) const
{
    const int t = learnTarget.load();
    return t >= 0 && t == indexOfParam (paramID);
}

juce::AudioProcessorEditor* VOCAudioProcessor::createEditor()
{
    return new VOCAudioProcessorEditor (*this);
}

void VOCAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("pluginVersion", JucePlugin_VersionString, nullptr);

    juce::ValueTree learn ("MIDI_LEARN");
    for (int cc = 0; cc < kNumCC; ++cc)
    {
        const int idx = ccMap[(size_t) cc].load();
        if (idx >= 0 && idx < learnParams.size())
            learn.appendChild (juce::ValueTree ("MAP", { { "cc", cc }, { "param", learnParams[idx]->getParameterID() } }), nullptr);
    }
    state.removeChild (state.getChildWithName ("MIDI_LEARN"), nullptr);
    state.appendChild (learn, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VOCAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            const auto learn = tree.getChildWithName ("MIDI_LEARN");
            for (auto& c : ccMap) c.store (-1);
            for (const auto& m : learn)
            {
                const int cc = m.getProperty ("cc", -1);
                const int idx = indexOfParam (m.getProperty ("param").toString());
                if (cc >= 0 && cc < kNumCC && idx >= 0)
                    ccMap[(size_t) cc].store (idx);
            }
            tree.removeChild (learn, nullptr);
            apvts.replaceState (tree);
            // Botoes liga/desliga guardam o valor cru do host (ex.: 0.36 = desligado) e o APVTS nao os
            // reescreve quando a posicao ja coincide: deixa o valor exatamente em 0 ou 1.
            for (auto* prm : getParameters())
                if (auto* b = dynamic_cast<juce::AudioParameterBool*> (prm))
                {
                    const float exact = b->get() ? 1.0f : 0.0f;
                    if (! juce::exactlyEqual (prm->getValue(), exact)) prm->setValueNotifyingHost (exact);
                }
            presetManager.syncFromState();
        }
}

//==============================================================================
int VOCAudioProcessor::getNumPrograms()
{
    return juce::jmax (1, presetManager.getNumFactoryPresets());
}

int VOCAudioProcessor::getCurrentProgram()
{
    const int i = presetManager.getCurrentIndex();
    return juce::isPositiveAndBelow (i, presetManager.getNumFactoryPresets()) ? i : 0;
}

void VOCAudioProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, presetManager.getNumFactoryPresets())) return;
    // alguns hosts (VST3) trocam o programa pelo thread de audio: enfileira para o message thread
    if (juce::MessageManager::existsAndIsCurrentThread()) loadPreset (index);
    else pendingProgram.store (index, std::memory_order_relaxed);
}

const juce::String VOCAudioProcessor::getProgramName (int index)
{
    const auto& list = presetManager.getPresets();
    return juce::isPositiveAndBelow (index, list.size()) ? list[index].category + " - " + list[index].name : juce::String ("Default");
}

void VOCAudioProcessor::loadPreset (int index)
{
    auto tree = presetManager.loadTree (index);
    if (tree.isValid())
        applyPresetTree (tree, index);
}

void VOCAudioProcessor::stepPreset (int delta)
{
    const int n = presetManager.getPresets().size();
    if (n == 0) return;
    int i = presetManager.getCurrentIndex();
    i = i < 0 ? (delta > 0 ? 0 : n - 1) : ((i + delta) % n + n) % n;
    loadPreset (i);
}

void VOCAudioProcessor::applyPresetTree (const juce::ValueTree& tree, int index, bool fade)
{
    if (! fade || ! prepared)
    {
        pendingPreset = {};
        presetManager.applyTree (tree, isKeyLocked());
        presetManager.setCurrent (index, tree.getProperty ("name").toString(), tree.getProperty ("category").toString());
        presetFadeRequest.store (false);
        return;
    }
    pendingPreset = tree;
    pendingIndex = index;
    pendingTicks = 0;
    presetFadeRequest.store (true, std::memory_order_release);
}

voc::presets::MindEngine::Settings VOCAudioProcessor::getMindSettings() const
{
    voc::presets::MindEngine::Settings s;
    const auto& st = apvts.state;
    s.category  = juce::jlimit (0, (int) voc::presets::MindEngine::NumCategories - 1,
                                (int) st.getProperty ("mindCategory", (int) voc::presets::MindEngine::Surprise));
    s.intensity = juce::jlimit (0.0f, 1.0f, (float) (double) st.getProperty ("mindIntensity", 0.6));
    s.locks     = (juce::uint32) (int) st.getProperty ("mindLocks", 1 << voc::presets::LockKey);
    s.autoKey   = (bool) st.getProperty ("mindAutoKey", true);
    return s;
}

void VOCAudioProcessor::setMindSettings (const voc::presets::MindEngine::Settings& s)
{
    auto& st = apvts.state;
    st.setProperty ("mindCategory", s.category, nullptr);
    st.setProperty ("mindIntensity", s.intensity, nullptr);
    st.setProperty ("mindLocks", (int) s.locks, nullptr);
    st.setProperty ("mindAutoKey", s.autoKey, nullptr);
}

void VOCAudioProcessor::mindGenerate (bool fade)
{
    const auto current = presetManager.currentParams();
    const auto result = mind.generate (current, presetManager.factoryTemplates(), getMindSettings(), keyDetector.estimate(), mindRandom);
    const auto origin = presetManager.makeTree (current, presetManager.getCurrentName(), presetManager.getCurrentCategory());
    auto tree = presetManager.makeTree (result, voc::presets::MindEngine::randomName (mindRandom), voc::presets::PresetManager::kMindCategory);
    presetManager.pushHistory (origin, tree);
    applyPresetTree (tree, -1, fade);
}

bool VOCAudioProcessor::mindUndo()
{
    auto t = presetManager.historyStep (-1);
    if (! t.isValid()) return false;
    applyPresetTree (t, presetManager.indexOf (t.getProperty ("category"), t.getProperty ("name")));
    return true;
}

bool VOCAudioProcessor::mindRedo()
{
    auto t = presetManager.historyStep (1);
    if (! t.isValid()) return false;
    applyPresetTree (t, -1);
    return true;
}

bool VOCAudioProcessor::applyKeySuggestion()
{
    const auto r = keyDetector.estimate();
    if (! r.valid) return false;
    for (auto [id, v] : { std::pair<const char*, float> { voc::ParamIDs::key, (float) r.key }, { voc::ParamIDs::scale, (float) r.scale } })
        if (auto* p = apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
    return true;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VOCAudioProcessor();
}
