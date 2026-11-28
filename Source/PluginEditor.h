#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

// Editor provisorio (fases 1-5). A UI "Vintage Rack" definitiva entra na fase 6.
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

    struct LabeledKnob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    struct LabeledChoice
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };

    void setupKnob (LabeledKnob&, const char* paramID, const juce::String& text);
    void setupChoice (LabeledChoice&, const char* paramID, const juce::String& text);

    VOCAudioProcessor& processorRef;

    LabeledChoice keyBox, scaleBox, modeBox, rangeBox;
    LabeledKnob retune, humanize, transpose, mix, output;
    juce::ToggleButton bypassButton { "BYPASS" }, keyFollowButton { "KEY FOLLOW MIDI" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment, keyFollowAttachment;

    float displayLevel = 0.0f;
    juce::String pitchText { "-" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VOCAudioProcessorEditor)
};
