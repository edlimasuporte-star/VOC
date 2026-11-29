#include "MindPanel.h"
#include "../PluginProcessor.h"

namespace voc::ui
{
namespace
{
    using voc::presets::MindEngine;

    /** Knob sem parametro (intensidade do MIND), no mesmo estilo dos knobs da gaveta. */
    class PlainKnob final : public juce::Slider
    {
    public:
        PlainKnob()
        {
            setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            setRange (0.0, 100.0, 1.0);
            setMouseDragSensitivity (180);
            setDoubleClickReturnValue (true, 60.0);
        }

        void paint (juce::Graphics& g) override
        {
            const float prop = (float) valueToProportionOfLength (getValue());
            const auto w = (float) getWidth();
            g.setColour (Colours::inkSoft);
            g.setFont (monoFont (10.0f, 1.0f, true));
            g.drawText ("INTENSITY", juce::Rectangle<int> (0, 0, getWidth(), 14), juce::Justification::centred, false);
            const juce::Point<float> c (w * 0.5f, 39.0f);
            const float a0 = juce::degreesToRadians (-150.0f), a1 = juce::degreesToRadians (150.0f);
            juce::Path track, fill;
            track.addCentredArc (c.x, c.y, 24.0f, 24.0f, 0.0f, a0, a1, true);
            g.setColour (Colours::ink.withAlpha (0.18f));
            g.strokePath (track, juce::PathStrokeType (2.5f));
            if (prop > 0.001f)
            {
                fill.addCentredArc (c.x, c.y, 24.0f, 24.0f, 0.0f, a0, a0 + (a1 - a0) * prop, true);
                g.setColour (Colours::accent);
                g.strokePath (fill, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            drawVintageKnob (g, juce::Rectangle<float> (40.0f, 40.0f).withCentre (c), juce::degreesToRadians (-150.0f + prop * 300.0f),
                             juce::Colour (0xfff4efe6), false);
            g.setColour (Colours::ink);
            g.setFont (monoFont (11.0f));
            const int v = juce::roundToInt (getValue());
            g.drawText (juce::String (v) + "%  " + (v < 25 ? "SUBTLE" : v < 70 ? "VARIATION" : "NEW"),
                        juce::Rectangle<int> (0, 66, getWidth(), 14), juce::Justification::centred, false);
        }
    };

    void setupButton (juce::TextButton& b, double fontSize = 11.0)
    {
        b.getProperties().set ("fontSize", fontSize);
        b.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
}

MindPanel::MindPanel (VOCAudioProcessor& p) : proc (p)
{
    const auto settings = proc.getMindSettings();

    for (int i = 0; i < MindEngine::NumCategories; ++i)
    {
        auto* b = styleButtons.add (new juce::TextButton (MindEngine::categoryNames()[i]));
        setupButton (*b);
        b->setClickingTogglesState (true);
        b->setRadioGroupId (0x31d);
        b->setToggleState (i == settings.category, juce::dontSendNotification);
        b->onClick = [this] { storeSettings(); };
        addAndMakeVisible (b);
    }

    intensity = std::make_unique<PlainKnob>();
    intensity->setValue (settings.intensity * 100.0, juce::dontSendNotification);
    intensity->onValueChange = [this] { storeSettings(); };
    intensity->setTooltip ("Low: subtle variation of the current sound. High: a completely new preset.");
    addAndMakeVisible (*intensity);

    static const char* lockTips[] {
        "KEY and SCALE (also kept when you change presets)", "Tune speed, humanize, transpose", "Harmony voices, choir and arpeggiator",
        "Lead formant", "Mix, output and lead level", "Vocoder and carrier synth", "FX RACK", "LFOs, envelope and vibrato" };
    for (int g = 0; g < voc::presets::NumLockGroups; ++g)
    {
        auto* b = lockButtons.add (new juce::TextButton (voc::presets::lockGroupNames()[g]));
        setupButton (*b);
        b->setClickingTogglesState (true);
        b->setToggleState ((settings.locks & (1u << g)) != 0, juce::dontSendNotification);
        b->setTooltip ("Lock: " + juce::String (lockTips[g]));
        b->onClick = [this] { storeSettings(); };
        addAndMakeVisible (b);
    }

    autoKeyButton.setClickingTogglesState (true);
    autoKeyButton.setToggleState (settings.autoKey, juce::dontSendNotification);
    autoKeyButton.setTooltip ("Use the detected key when generating (only if KEY is unlocked)");
    autoKeyButton.onClick = [this] { storeSettings(); };
    applyKeyButton.setTooltip ("Set KEY and SCALE to the key detected from your voice");
    applyKeyButton.onClick = [this] { proc.applyKeySuggestion(); refresh(); };

    generateButton.getProperties().set ("accent", true);
    generateButton.setTooltip ("Generate a new preset (same as the MIND button)");
    generateButton.onClick = [this] { proc.mindGenerate(); refresh(); };
    undoButton.onClick = [this] { proc.mindUndo(); refresh(); };
    redoButton.onClick = [this] { proc.mindRedo(); refresh(); };
    saveButton.setTooltip ("Save the current sound as a preset");
    saveButton.onClick = [this] { if (onSaveRequested) onSaveRequested(); };

    for (auto* b : { &generateButton, &undoButton, &redoButton, &saveButton, &applyKeyButton, &autoKeyButton })
    {
        setupButton (*b);
        addAndMakeVisible (b);
    }
    refresh();
}

MindPanel::~MindPanel()
{
    stopTimer();
}

void MindPanel::visibilityChanged()
{
    if (isShowing()) { refresh(); startTimerHz (4); }
    else stopTimer();
}

void MindPanel::timerCallback()
{
    refresh();
}

void MindPanel::storeSettings()
{
    MindEngine::Settings s = proc.getMindSettings();
    for (int i = 0; i < styleButtons.size(); ++i)
        if (styleButtons[i]->getToggleState()) s.category = i;
    s.intensity = (float) intensity->getValue() * 0.01f;
    s.locks = 0;
    for (int g = 0; g < lockButtons.size(); ++g)
        if (lockButtons[g]->getToggleState()) s.locks |= (1u << g);
    s.autoKey = autoKeyButton.getToggleState();
    proc.setMindSettings (s);
}

void MindPanel::refresh()
{
    const auto r = proc.getKeySuggestion();
    juce::String t;
    if (r.valid)
        t = "Heard: " + voc::keyNames()[r.key] + " " + (r.scale == 0 ? "MAJOR" : "MINOR")
          + "  (" + juce::String (juce::roundToInt (r.confidence * 100.0f)) + "%)";
    else
        t = proc.getKeyListenSeconds() > 0.2f ? "Listening... keep singing" : "Sing a few phrases to detect the key";
    applyKeyButton.setEnabled (r.valid);

    auto& pm = proc.getPresetManager();
    undoButton.setEnabled (pm.canUndo());
    redoButton.setEnabled (pm.canRedo());
    const auto h = pm.getHistorySize() > 0
                 ? juce::String (pm.getHistoryPos()) + " / " + juce::String (pm.getHistorySize() - 1)
                 : juce::String ("no history yet");

    if (t != keyText || h != historyText)
    {
        keyText = t;
        historyText = h;
        repaint();
    }
}

void MindPanel::paint (juce::Graphics& g)
{
    auto box = [&] (juce::Rectangle<int> r, const juce::String& title)
    {
        g.setColour (Colours::ink.withAlpha (0.05f));
        g.fillRoundedRectangle (r.toFloat(), 6.0f);
        g.setColour (Colours::ink.withAlpha (0.28f));
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 6.0f, 1.0f);
        g.setColour (Colours::ink);
        g.setFont (displayFont (12.0f, 2.0f));
        g.drawText (title, r.withHeight (24).withTrimmedLeft (8), juce::Justification::centredLeft, false);
    };
    box (styleBox, "STYLE");
    box (intensityBox, "AMOUNT");
    box (lockBox, "LOCKS");
    box (keyBox, "KEY DETECT");
    box (historyBox, "HISTORY");

    g.setColour (Colours::ink);
    g.setFont (monoFont (12.0f));
    g.drawFittedText (keyText, keyBox.withTrimmedTop (28).withTrimmedBottom (48).reduced (10, 0), juce::Justification::centredLeft, 2);
    g.setColour (Colours::inkSoft);
    g.setFont (monoFont (11.0f, 1.0f));
    g.drawText (historyText, historyBox.withTrimmedTop (28).withHeight (40).withTrimmedLeft (8 + 2 * 78 + 8),
                juce::Justification::centredLeft, false);
    g.drawText ("Locked groups never change. KEY lock also applies to preset changes and Program Change.",
                lockBox.withTrimmedTop (74).reduced (10, 0), juce::Justification::centredLeft, true);
}

void MindPanel::layoutForWidth (int width)
{
    const int gap = 10, rowH = 116;
    intensityBox = { width - 150, 0, 150, rowH };
    styleBox = { 0, 0, width - 150 - gap, rowH };
    lockBox = { 0, rowH + gap, width, 96 };
    const int y3 = lockBox.getBottom() + gap;
    keyBox = { 0, y3, (width - gap) / 2, rowH };
    historyBox = { keyBox.getRight() + gap, y3, width - keyBox.getWidth() - gap, rowH };

    auto sr = styleBox.withTrimmedTop (34).reduced (8, 0).withHeight (44);
    const int sw = sr.getWidth() / styleButtons.size();
    for (auto* b : styleButtons) b->setBounds (sr.removeFromLeft (sw).reduced (3, 0));

    intensity->setBounds (intensityBox.withTrimmedTop (24).withSizeKeepingCentre (130, 84));

    auto lr = lockBox.withTrimmedTop (28).reduced (8, 0).withHeight (40);
    const int lw = lr.getWidth() / lockButtons.size();
    for (auto* b : lockButtons) b->setBounds (lr.removeFromLeft (lw).reduced (3, 0));

    auto kb = keyBox.withTrimmedTop (keyBox.getHeight() - 50).reduced (10, 0).withHeight (40);
    applyKeyButton.setBounds (kb.removeFromLeft (120));
    kb.removeFromLeft (8);
    autoKeyButton.setBounds (kb.removeFromLeft (110));

    auto hb = historyBox.withTrimmedTop (28).reduced (8, 0);
    auto top = hb.removeFromTop (40);
    undoButton.setBounds (top.removeFromLeft (74));
    top.removeFromLeft (4);
    redoButton.setBounds (top.removeFromLeft (74));
    hb.removeFromTop (8);
    auto bottom = hb.removeFromTop (40);
    generateButton.setBounds (bottom.removeFromRight (juce::jmin (150, bottom.getWidth() / 2)).withHeight (43));
    bottom.removeFromRight (8);
    saveButton.setBounds (bottom.removeFromRight (110));

    setSize (width, historyBox.getBottom() + 4);
}
} // namespace voc::ui
