#include "PluginEditor.h"

VOCAudioProcessorEditor::VOCAudioProcessorEditor (VOCAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    auto& apvts = processorRef.getAPVTS();

    keyBox.addItemList (voc::keyNames(), 1);
    scaleBox.addItemList (voc::scaleNames(), 1);

    for (auto* s : { &mixSlider, &gainSlider })
    {
        s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);
    }

    for (auto* c : std::initializer_list<juce::Component*> { &keyBox, &scaleBox, &mixSlider, &gainSlider, &bypassButton })
        addAndMakeVisible (c);

    keyAttachment    = std::make_unique<ChoiceAttachment> (apvts, voc::ParamIDs::key, keyBox);
    scaleAttachment  = std::make_unique<ChoiceAttachment> (apvts, voc::ParamIDs::scale, scaleBox);
    mixAttachment    = std::make_unique<SliderAttachment> (apvts, voc::ParamIDs::mix, mixSlider);
    gainAttachment   = std::make_unique<SliderAttachment> (apvts, voc::ParamIDs::outputGain, gainSlider);
    bypassAttachment = std::make_unique<ButtonAttachment> (apvts, voc::ParamIDs::bypass, bypassButton);

    setResizable (true, true);
    setResizeLimits (720, 420, 1920, 1120); // 75% a 200% de 960x560
    setSize (960, 560);
    startTimerHz (30);
}

void VOCAudioProcessorEditor::timerCallback()
{
    displayLevel = juce::jmax (processorRef.getOutputLevel(), displayLevel * 0.85f);
    repaint (getLocalBounds().removeFromBottom (40));
}

void VOCAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xffeee3c8)); // creme envelhecido (provisorio)

    g.setColour (juce::Colour (0xff2b1a10));
    g.setFont (juce::FontOptions (34.0f, juce::Font::bold));
    g.drawText ("VOC", getLocalBounds().removeFromTop (70).reduced (24, 0), juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (14.0f));
    g.drawText ("by THEEDLIMA  -  v" JucePlugin_VersionString " (phase 1 build)",
                getLocalBounds().removeFromTop (70).reduced (24, 0), juce::Justification::centredRight);

    auto meter = getLocalBounds().removeFromBottom (40).reduced (24, 12);
    g.setColour (juce::Colour (0xff3a2a1e));
    g.fillRect (meter);
    g.setColour (juce::Colour (0xffe8792b));
    g.fillRect (meter.withWidth ((int) ((float) meter.getWidth() * juce::jlimit (0.0f, 1.0f, displayLevel * 2.0f))));
}

void VOCAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (24);
    area.removeFromTop (60);
    area.removeFromBottom (40);

    auto top = area.removeFromTop (44);
    keyBox.setBounds (top.removeFromLeft (140));
    top.removeFromLeft (16);
    scaleBox.setBounds (top.removeFromLeft (200));
    top.removeFromLeft (16);
    bypassButton.setBounds (top.removeFromLeft (140));

    area.removeFromTop (20);
    const int w = area.getWidth() / 2;
    mixSlider.setBounds (area.removeFromLeft (w).reduced (20));
    gainSlider.setBounds (area.reduced (20));
}
