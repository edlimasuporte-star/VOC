#include "PluginEditor.h"

namespace
{
    const juce::Colour kCream  (0xffeee3c8);
    const juce::Colour kInk    (0xff2b1a10);
    const juce::Colour kOrange (0xffe8792b);

    juce::String noteName (int midi)
    {
        if (midi < 0) return "-";
        return voc::keyNames()[midi % 12] + juce::String (midi / 12 - 1);
    }
}

void VOCAudioProcessorEditor::setupKnob (LabeledKnob& k, const char* paramID, const juce::String& text)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 20);
    k.label.setText (text, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);
    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processorRef.getAPVTS(), paramID, k.slider);
}

void VOCAudioProcessorEditor::setupChoice (LabeledChoice& c, const char* paramID, const juce::String& text)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (processorRef.getAPVTS().getParameter (paramID)))
        c.box.addItemList (p->choices, 1);
    c.label.setText (text, juce::dontSendNotification);
    addAndMakeVisible (c.box);
    addAndMakeVisible (c.label);
    c.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processorRef.getAPVTS(), paramID, c.box);
}

VOCAudioProcessorEditor::VOCAudioProcessorEditor (VOCAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    using namespace voc::ParamIDs;

    mainLnf.setColour (juce::Label::textColourId, kInk);
    mainLnf.setColour (juce::ToggleButton::textColourId, kInk);
    mainLnf.setColour (juce::ToggleButton::tickColourId, kOrange);
    mainLnf.setColour (juce::ToggleButton::tickDisabledColourId, kInk);
    mainLnf.setColour (juce::Slider::textBoxTextColourId, kInk);
    mainLnf.setColour (juce::Slider::rotarySliderFillColourId, kOrange);
    setLookAndFeel (&mainLnf);

    setupChoice (keyBox, key, "KEY");
    setupChoice (scaleBox, scale, "SCALE");
    setupChoice (modeBox, mode, "MODE");
    setupChoice (harmonyModeBox, harmonyMode, "HARMONY MODE");
    setupChoice (vocoderStyleBox, vocoderStyle, "VOCODER STYLE");
    setupChoice (engineBox, liveMode, "ENGINE");

    setupKnob (retune, voc::ParamIDs::retune, "TUNE");
    setupKnob (harmony, voc::ParamIDs::harmony, "HARMONY");
    setupKnob (formant, voc::ParamIDs::formant, "FORMANT");
    setupKnob (vocoderKnob, voc::ParamIDs::vocoder, "VOCODER");
    setupKnob (fxKnob, voc::ParamIDs::fxAmount, "FX AMOUNT");
    setupKnob (mix, voc::ParamIDs::mix, "MIX");
    setupKnob (output, outputGain, "OUTPUT");

    addAndMakeVisible (bypassButton);
    addAndMakeVisible (keyFollowButton);
    bypassAttachment    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processorRef.getAPVTS(), bypass, bypassButton);
    keyFollowAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processorRef.getAPVTS(), keyFollow, keyFollowButton);

    // EDIT: lista provisoria de todos os parametros (a gaveta definitiva vem na fase 6)
    advanced = std::make_unique<juce::GenericAudioProcessorEditor> (processorRef);
    advanced->setLookAndFeel (&advancedLnf);
    advancedView.setViewedComponent (advanced.get(), false);
    advancedView.setScrollBarsShown (true, false);
    addChildComponent (advancedView);
    editButton.setClickingTogglesState (true);
    editButton.onClick = [this] { advancedView.setVisible (editButton.getToggleState()); resized(); };
    addAndMakeVisible (editButton);

    setResizable (true, true);
    setResizeLimits (720, 420, 1920, 1120); // 75% a 200% de 960x560
    setSize (960, 560);
    startTimerHz (30);
}

VOCAudioProcessorEditor::~VOCAudioProcessorEditor()
{
    advanced->setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void VOCAudioProcessorEditor::timerCallback()
{
    const auto& m = processorRef.getMeters();
    displayLevel = juce::jmax (m.outputLevel.load(), displayLevel * 0.85f);

    if (m.voiced.load())
        pitchText = juce::String (m.detectedHz.load(), 1) + " Hz   in: " + noteName ((int) std::lround (m.detectedMidi.load()))
                  + "   target: " + noteName (m.targetNote.load())
                  + "   shift: " + juce::String (m.shiftSemitones.load(), 2) + " st";
    else
        pitchText = "(no voice detected)";

    repaint();
}

void VOCAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (kCream); // creme envelhecido (provisorio)

    auto header = getLocalBounds().removeFromTop (64).reduced (24, 0);
    g.setColour (kInk);
    g.setFont (juce::FontOptions (34.0f, juce::Font::bold));
    g.drawText ("VOC", header, juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (14.0f));
    g.drawText ("by THEEDLIMA  -  v" JucePlugin_VersionString " (phase 5 build)", header, juce::Justification::centredRight);

    auto status = getLocalBounds().removeFromBottom (78).reduced (24, 6);
    g.setFont (juce::FontOptions (16.0f));
    g.drawText (pitchText, status.removeFromTop (28), juce::Justification::centredLeft);

    auto meter = status.reduced (0, 10);
    g.setColour (juce::Colour (0xff3a2a1e));
    g.fillRect (meter);
    g.setColour (kOrange);
    g.fillRect (meter.withWidth ((int) ((float) meter.getWidth() * juce::jlimit (0.0f, 1.0f, displayLevel * 2.0f))));
}

void VOCAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (24);
    area.removeFromTop (48);
    area.removeFromBottom (70);

    auto choices = area.removeFromTop (64);
    const int cw = choices.getWidth() / 6;
    for (auto* c : { &keyBox, &scaleBox, &modeBox, &harmonyModeBox, &vocoderStyleBox, &engineBox })
    {
        auto cell = choices.removeFromLeft (cw).reduced (8, 0);
        c->label.setBounds (cell.removeFromTop (22));
        c->box.setBounds (cell.removeFromTop (34));
    }

    auto toggles = area.removeFromTop (44);
    keyFollowButton.setBounds (toggles.removeFromLeft (220).reduced (8, 6));
    bypassButton.setBounds (toggles.removeFromLeft (140).reduced (8, 6));
    editButton.setBounds (toggles.removeFromRight (120).reduced (8, 4));

    if (advancedView.isVisible())
    {
        advancedView.setBounds (area);
        advanced->setSize (area.getWidth() - advancedView.getScrollBarThickness(), advanced->getHeight());
        return;
    }

    const int kw = area.getWidth() / 7;
    for (auto* k : { &retune, &harmony, &formant, &vocoderKnob, &fxKnob, &mix, &output })
    {
        auto cell = area.removeFromLeft (kw).reduced (8);
        k->label.setBounds (cell.removeFromTop (22));
        k->slider.setBounds (cell);
    }
}
