#include "PluginProcessor.h"
#include "PluginEditor.h"

VOCAudioProcessor::VOCAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VOC", voc::createParameterLayout())
{
    mixParam    = apvts.getRawParameterValue (voc::ParamIDs::mix);
    outputParam = apvts.getRawParameterValue (voc::ParamIDs::outputGain);
    bypassParam = dynamic_cast<juce::AudioParameterBool*> (apvts.getParameter (voc::ParamIDs::bypass));
    jassert (mixParam != nullptr && outputParam != nullptr && bypassParam != nullptr);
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

void VOCAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto maxBlock = juce::jmax (samplesPerBlock, 32);
    dryBuffer.setSize (2, maxBlock, false, true, false);

    mixSmoothed.reset (sampleRate, 0.03);
    gainSmoothed.reset (sampleRate, 0.03);
    bypassFade.reset (sampleRate, 0.010); // crossfade de bypass de 10 ms

    mixSmoothed.setCurrentAndTargetValue (mixParam->load() * 0.01f);
    gainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outputParam->load()));
    bypassFade.setCurrentAndTargetValue (bypassParam->get() ? 0.0f : 1.0f);

    setLatencySamples (0); // Fase 1: passagem direta, sem latencia
}

void VOCAudioProcessor::releaseResources() {}

void VOCAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    juce::ignoreUnused (midi);

    const int numSamples = buffer.getNumSamples();
    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();

    // Entrada mono -> duplica para os dois canais de saida.
    if (numIn == 1 && numOut > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);
    for (int ch = juce::jmax (numIn, 1); ch < numOut; ++ch)
        if (! (numIn == 1 && ch == 1))
            buffer.clear (ch, 0, numSamples);

    // Seguranca: host pode mandar bloco maior que o anunciado. Sem alocar, processa em pedacos.
    const int chunkMax = dryBuffer.getNumSamples();
    const int channels = juce::jmin (numOut, 2);

    mixSmoothed.setTargetValue (mixParam->load() * 0.01f);
    gainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (outputParam->load()));
    bypassFade.setTargetValue (bypassParam->get() ? 0.0f : 1.0f);

    float sumSq = 0.0f;

    for (int start = 0; start < numSamples; start += chunkMax)
    {
        const int n = juce::jmin (chunkMax, numSamples - start);

        for (int ch = 0; ch < channels; ++ch)
            dryBuffer.copyFrom (ch, 0, buffer, ch, start, n);

        // ---- Fase 1: "wet" = sinal original. O motor vocal entra nas fases 2-5.

        for (int i = 0; i < n; ++i)
        {
            const float mix  = mixSmoothed.getNextValue();
            const float gain = gainSmoothed.getNextValue();
            const float proc = bypassFade.getNextValue();

            for (int ch = 0; ch < channels; ++ch)
            {
                auto* out = buffer.getWritePointer (ch, start);
                const float dry = dryBuffer.getSample (ch, i);
                const float wet = out[i];
                const float processed = (dry * (1.0f - mix) + wet * mix) * gain;
                out[i] = dry + (processed - dry) * proc;
                sumSq += out[i] * out[i];
            }
        }
    }

    const float rms = std::sqrt (sumSq / (float) juce::jmax (1, numSamples * channels));
    outputLevel.store (rms, std::memory_order_relaxed);
}

//==============================================================================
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
