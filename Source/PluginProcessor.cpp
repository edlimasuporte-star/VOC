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
                     &vocChunk[0], &vocChunk[1], &carChunk[0], &carChunk[1], &modChunk })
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

    synth.prepare (sampleRate);
    vocoder.prepare (sampleRate);
    int scSize = 1;
    while (scSize < latency + kChunk + 8) scSize <<= 1;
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
    currentSlots = &slots;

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

static float midiToHzF (float m) noexcept { return 440.0f * std::exp2 ((m - 69.0f) / 12.0f); }

void VOCAudioProcessor::updateSynthNotes()
{
    using CS = voc::dsp::CarrierSynth;
    CS::Note notes[CS::kMaxVoices];
    int count = 0;
    synthSettings.bendSemitones = pitchBend * bendRangeSt;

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
    float* mod = modChunk.get();
    const int64_t u0 = analyzer.chunkStart() - analyzer.latency();
    for (int i = 0; i < n; ++i)
        mod[i] = u0 + i >= 0 ? analyzer.readMono (u0 + i) : 0.0f;

    vocoderSettings.voiceHz = midiToHzF (lastDetectedMidi);
    vocoder.process (mod, cl, cr, analyzer.voicedGains(), vl, vr, n, vocoderSettings);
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
    analyzer.analyse (src, 2, mono, n);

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

    // ---- Vocoder (carrier synth ou sidechain)
    renderVocoder (buffer, start, n, scOffset, scChannels);

    // ---- Mix final (o seco vem do historico do analisador: ja alinhado com a latencia)
    const int64_t u0 = analyzer.chunkStart() - analyzer.latency();
    const int outChannels = juce::jmin (2, buffer.getNumChannels());
    float* out[2] { buffer.getWritePointer (0, start), buffer.getWritePointer (outChannels - 1, start) };
    const float* lead[2] { leadL, leadR };
    const float* harm[2] { harmL, harmR };
    const float* voc[2] { vocChunk[0].get(), vocChunk[1].get() };

    for (int i = 0; i < n; ++i)
    {
        const float mixV = mixSmoothed.getNextValue();
        const float gain = gainSmoothed.getNextValue();
        const float proc = bypassFade.getNextValue();
        const float vocA = vocoderSmoothed.getNextValue();
        const float vg   = analyzer.voicedGainAt (i);
        const int64_t u  = u0 + i;

        for (int ch = 0; ch < outChannels; ++ch)
        {
            const float dry = u >= 0 ? analyzer.readChannel (ch, u) : 0.0f;
            const float leadSig = dry + (lead[ch][i] - dry) * vg;
            const float wet = leadSig * leadGain + harm[ch][i] + voc[ch][i] * vocA;
            const float processed = (dry * (1.0f - mixV) + wet * mixV) * gain;
            out[ch][i] = dry + (processed - dry) * proc;
        }
    }
}

void VOCAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int mainInputs = juce::jlimit (1, 2, getChannelCountOfBus (true, 0));
    const int scOffset = mainInputs;
    int scChannels = 0;
    if (getBusCount (true) > 1)
        if (auto* scBus = getBus (true, 1); scBus != nullptr && scBus->isEnabled())
            scChannels = juce::jlimit (0, juce::jmax (0, buffer.getNumChannels() - scOffset), scBus->getNumberOfChannels());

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
    vocoderSmoothed.setTargetValue (vocoderAmount);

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
