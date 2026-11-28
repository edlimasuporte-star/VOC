#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

// Fase 1: editor provisorio. A UI "Vintage Rack" definitiva entra na fase 6.
class VOCAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
public:
    explicit VOCAudioProcessorEditor (VOCAudioProcessor&);
    ~VOCAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    VOCAudioProcessor& processorRef;

    juce::ComboBox keyBox, scaleBox;
    juce::Slider mixSlider, gainSlider;
    juce::ToggleButton bypassButton { "BYPASS" };

    using ChoiceAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<ChoiceAttachment> keyAttachment, scaleAttachment;
    std::unique_ptr<SliderAttachment> mixAttachment, gainAttachment;
    std::unique_ptr<ButtonAttachment> bypassAttachment;

    float displayLevel = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VOCAudioProcessorEditor)
};
