#include "VintageControls.h"
#include "../PluginProcessor.h"
#include <cmath>

namespace voc::ui
{
namespace
{
    juce::RangedAudioParameter* findParam (VOCAudioProcessor& p, const juce::String& id)
    {
        auto* prm = p.getAPVTS().getParameter (id);
        jassert (prm != nullptr);
        return prm;
    }
}

//==============================================================================
bool Learnable::handleLearnClick (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        return false;

    auto* prm = findParam (proc, paramID);
    const int cc = proc.getMidiLearnCC (paramID);

    juce::PopupMenu menu;
    menu.addSectionHeader (prm != nullptr ? prm->getName (40).toUpperCase() : paramID);
    if (learning)
        menu.addItem (1, "Cancel MIDI Learn");
    else
        menu.addItem (1, cc >= 0 ? "MIDI Learn (now CC " + juce::String (cc) + ")" : "MIDI Learn");
    menu.addItem (2, "Clear MIDI Mapping", cc >= 0);
    menu.addSeparator();
    menu.addItem (3, "Reset to Default", prm != nullptr);

    juce::Component::SafePointer<juce::Component> safe (&asComponent());
    auto& p = proc;
    const auto id = paramID;
    const bool wasLearning = learning;
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&asComponent()),
                        [safe, &p, id, wasLearning] (int result)
                        {
                            if (result == 1)
                            {
                                if (wasLearning) p.cancelMidiLearn();
                                else             p.startMidiLearn (id);
                            }
                            else if (result == 2)
                            {
                                p.clearMidiLearn (id);
                            }
                            else if (result == 3)
                            {
                                if (auto* prm2 = p.getAPVTS().getParameter (id))
                                {
                                    prm2->beginChangeGesture();
                                    prm2->setValueNotifyingHost (prm2->getDefaultValue());
                                    prm2->endChangeGesture();
                                }
                            }
                            if (safe != nullptr) safe->repaint();
                        });
    return true;
}

void Learnable::drawLearnHalo (juce::Graphics& g, juce::Rectangle<float> area) const
{
    if (! learning) return;
    const auto t = (float) (juce::Time::getMillisecondCounter() % 800) / 800.0f;
    g.setColour (Colours::accent.withAlpha (0.45f + 0.45f * std::sin (t * juce::MathConstants<float>::twoPi)));
    g.drawRoundedRectangle (area.reduced (1.0f), 6.0f, 2.0f);
}

//==============================================================================
VintageKnob::VintageKnob (VOCAudioProcessor& p, const juce::String& id, const juce::String& text, Style s)
    : Learnable (p, id), param (findParam (p, id)), label (text), style (s)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setMouseDragSensitivity (style == Style::Big ? 220 : 180);
    setVelocityBasedMode (false);
    setPopupMenuEnabled (false);
    attachment = std::make_unique<juce::SliderParameterAttachment> (*param, *this);
    setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    setTitle (label);
    setTooltip (param->getName (60) + "  (double-click: default, right-click: MIDI Learn)");
}

juce::String VintageKnob::valueText() const
{
    if (formatValue) return formatValue (*param);
    auto unit = param->getLabel();
    juce::String text;
    if (dynamic_cast<juce::AudioParameterFloat*> (param) != nullptr)
    {
        // formatacao compacta: 8000 Hz -> 8.0 kHz, 2000.000 -> 2000, 0.800 -> 0.80
        float v = param->convertFrom0to1 (param->getValue());
        const float a = std::abs (v);
        if (unit == "Hz" && a >= 1000.0f) { v /= 1000.0f; unit = "kHz"; text = juce::String (v, 1); }
        else if (a >= 100.0f) text = juce::String (juce::roundToInt (v));
        else if (a >= 10.0f)  text = juce::String (v, 1);
        else                  text = juce::String (v, 2);
        if (text.startsWithChar ('-') && text.removeCharacters ("-0.").isEmpty())
            text = text.substring (1);                       // evita "-0.0"
    }
    else
        text = param->getCurrentValueAsText();
    if (unit.isNotEmpty()) text << " " << unit;
    return text;
}

void VintageKnob::paint (juce::Graphics& g)
{
    const float prop = (float) valueToProportionOfLength (getValue());
    const auto w = (float) getWidth();

    if (style == Style::Big)
    {
        const juce::Point<float> c (w * 0.5f, 60.0f);
        static const juce::StringArray nums { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10" };
        drawDialLabels (g, c, 53.0f, nums, -150.0f, 30.0f, juce::roundToInt (prop * 10.0f), monoFont (11.0f, 0.0f, true), 18.0f);
        drawVintageKnob (g, juce::Rectangle<float> (84.0f, 84.0f).withCentre (c),
                         juce::degreesToRadians (-150.0f + prop * 300.0f), juce::Colour (0xfff4efe6), true);

        g.setColour (Colours::ink);
        g.setFont (monoFont (12.0f, 2.0f, true));
        g.drawText (label, juce::Rectangle<float> (0.0f, 124.0f, w, 15.0f), juce::Justification::centred, false);
        g.setColour (Colours::inkSoft);
        g.setFont (monoFont (11.0f));
        g.drawText (valueText(), juce::Rectangle<float> (0.0f, 143.0f, w, 14.0f), juce::Justification::centred, false);
        drawLearnHalo (g, juce::Rectangle<float> (w * 0.5f - 52.0f, 8.0f, 104.0f, 104.0f));
        return;
    }

    // Mini: legenda em cima, knob, valor embaixo
    g.setColour (Colours::inkSoft);
    g.setFont (monoFont (10.0f, 1.0f, true));
    g.drawFittedText (label, juce::Rectangle<int> (0, 0, getWidth(), 14), juce::Justification::centred, 1, 0.8f);

    const juce::Point<float> c (w * 0.5f, 39.0f);
    const float arcR = 24.0f;
    const float a0 = juce::degreesToRadians (-150.0f), a1 = juce::degreesToRadians (150.0f);
    juce::Path track, fill;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0, a1, true);
    g.setColour (Colours::ink.withAlpha (0.18f));
    g.strokePath (track, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const bool bipolar = param->getNormalisableRange().start < 0.0f && param->getNormalisableRange().end > 0.0f;
    const float zero = bipolar ? param->convertTo0to1 (0.0f) : 0.0f;
    const float from = juce::jmin (zero, prop), to = juce::jmax (zero, prop);
    if (to - from > 0.001f)
    {
        fill.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0 + (a1 - a0) * from, a0 + (a1 - a0) * to, true);
        g.setColour (Colours::accent);
        g.strokePath (fill, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    drawVintageKnob (g, juce::Rectangle<float> (40.0f, 40.0f).withCentre (c),
                     juce::degreesToRadians (-150.0f + prop * 300.0f), juce::Colour (0xfff4efe6), false);

    g.setColour (Colours::ink);
    g.setFont (monoFont (11.0f));
    g.drawFittedText (valueText(), juce::Rectangle<int> (0, 66, getWidth(), 14), juce::Justification::centred, 1, 0.75f);
    drawLearnHalo (g, getLocalBounds().toFloat());
}

void VintageKnob::mouseDown (const juce::MouseEvent& e)
{
    menuShown = handleLearnClick (e);
    if (! menuShown) Slider::mouseDown (e);
}

void VintageKnob::mouseDrag (const juce::MouseEvent& e)
{
    if (! menuShown) Slider::mouseDrag (e);
}

void VintageKnob::mouseUp (const juce::MouseEvent& e)
{
    if (! menuShown) Slider::mouseUp (e);
    menuShown = false;
}

//==============================================================================
ParamToggle::ParamToggle (VOCAudioProcessor& p, const juce::String& id, const juce::String& text)
    : TextButton (text), Learnable (p, id)
{
    setClickingTogglesState (true);
    attachment = std::make_unique<juce::ButtonParameterAttachment> (*findParam (p, id), *this);
    setTooltip (findParam (p, id)->getName (60) + "  (right-click: MIDI Learn)");
}

void ParamToggle::mouseDown (const juce::MouseEvent& e)
{
    menuShown = handleLearnClick (e);
    if (! menuShown) TextButton::mouseDown (e);
}

void ParamToggle::mouseUp (const juce::MouseEvent& e)
{
    if (! menuShown) TextButton::mouseUp (e);
    menuShown = false;
}

void ParamToggle::paintButton (juce::Graphics& g, bool over, bool down)
{
    if (! lampStyle)
    {
        TextButton::paintButton (g, over, down);
        drawLearnHalo (g, getLocalBounds().toFloat());
        return;
    }
    auto r = getLocalBounds().toFloat();
    drawPilotLamp (g, juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ 13.0f, r.getCentreY() }), getToggleState());
    g.setColour (Colours::ink.withAlpha (over ? 1.0f : 0.9f));
    g.setFont (displayFont (13.0f, 2.0f));
    g.drawText (getButtonText(), r.withTrimmedLeft (28.0f), juce::Justification::centredLeft, false);
    drawLearnHalo (g, r);
}

//==============================================================================
ParamCombo::ParamCombo (VOCAudioProcessor& p, const juce::String& id)
    : Learnable (p, id)
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (findParam (p, id)))
        addItemList (c->choices, 1);
    attachment = std::make_unique<juce::ComboBoxParameterAttachment> (*findParam (p, id), *this);
    setTooltip (findParam (p, id)->getName (60) + "  (right-click: MIDI Learn)");
}

void ParamCombo::mouseDown (const juce::MouseEvent& e)
{
    if (! handleLearnClick (e)) ComboBox::mouseDown (e);
}

void ParamCombo::paint (juce::Graphics& g)
{
    ComboBox::paint (g);
    drawLearnHalo (g, getLocalBounds().toFloat());
}

//==============================================================================
ChoiceButton::ChoiceButton (VOCAudioProcessor& p, const juce::String& id, int idx, const juce::String& text)
    : TextButton (text), Learnable (p, id), index (idx)
{
    attachment = std::make_unique<juce::ParameterAttachment> (*findParam (p, id),
        [this] (float v) { setToggleState (juce::roundToInt (v) == index, juce::dontSendNotification); });
    attachment->sendInitialUpdate();
    onClick = [this] { attachment->setValueAsCompleteGesture ((float) index); };
}

void ChoiceButton::mouseDown (const juce::MouseEvent& e)
{
    menuShown = handleLearnClick (e);
    if (! menuShown) TextButton::mouseDown (e);
}

void ChoiceButton::mouseUp (const juce::MouseEvent& e)
{
    if (! menuShown) TextButton::mouseUp (e);
    menuShown = false;
}

void ChoiceButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    TextButton::paintButton (g, over, down);
    drawLearnHalo (g, getLocalBounds().toFloat());
}

//==============================================================================
KeyKnob::KeyKnob (VOCAudioProcessor& p, const juce::String& id)
    : Learnable (p, id)
{
    attachment = std::make_unique<juce::ParameterAttachment> (*findParam (p, id), [this] (float v)
    {
        key = juce::jlimit (0, 11, juce::roundToInt (v));
        startTimerHz (60);
        repaint();
    });
    attachment->sendInitialUpdate();
    shownAngle = (float) key * 30.0f;
    setTitle ("Key");
    setTooltip ("Key: click for next, drag or scroll to turn (right-click: MIDI Learn)");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void KeyKnob::timerCallback()
{
    // caminho mais curto ate o alvo (B -> C gira para frente)
    float target = (float) key * 30.0f;
    float diff = std::fmod (target - shownAngle + 540.0f, 360.0f) - 180.0f;
    if (std::abs (diff) < 0.5f) { shownAngle = target; stopTimer(); }
    else shownAngle += diff * 0.28f;
    shownAngle = std::fmod (shownAngle + 360.0f, 360.0f);
    repaint();
}

void KeyKnob::paint (juce::Graphics& g)
{
    const juce::Point<float> c (60.0f, 60.0f);
    drawDialLabels (g, c, 52.0f, voc::keyNames(), 0.0f, 30.0f, key, monoFont (10.0f, 0.0f, true), 22.0f);
    drawVintageKnob (g, juce::Rectangle<float> (70.0f, 70.0f).withCentre (c), juce::degreesToRadians (shownAngle), Colours::amber, false);
    g.setColour (Colours::ink);
    g.setFont (monoFont (12.0f, 2.0f, true));
    g.drawText ("KEY", juce::Rectangle<float> (0.0f, 122.0f, 120.0f, 15.0f), juce::Justification::centred, false);
    drawLearnHalo (g, juce::Rectangle<float> (4.0f, 4.0f, 112.0f, 112.0f));
}

void KeyKnob::setKey (int k)
{
    k = ((k % 12) + 12) % 12;
    if (gesture) attachment->setValueAsPartOfGesture ((float) k);
    else         attachment->setValueAsCompleteGesture ((float) k);
}

void KeyKnob::mouseDown (const juce::MouseEvent& e)
{
    menuShown = handleLearnClick (e);
    if (menuShown) return;
    dragged = false;
    dragStartKey = key;
}

void KeyKnob::mouseDrag (const juce::MouseEvent& e)
{
    if (menuShown) return;
    const int steps = (int) std::trunc ((float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / 14.0f);
    if (! dragged && e.getDistanceFromDragStart() > 3)
    {
        dragged = true;
        gesture = true;
        attachment->beginGesture();
    }
    if (dragged && ((dragStartKey + steps) % 12 + 12) % 12 != key)
        setKey (dragStartKey + steps);
}

void KeyKnob::mouseUp (const juce::MouseEvent&)
{
    if (menuShown) { menuShown = false; return; }
    if (gesture) { attachment->endGesture(); gesture = false; }
    else if (! dragged) setKey (key + 1);   // clique avanca uma tonalidade
}

void KeyKnob::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    wheelAccum += (w.deltaY != 0.0f ? w.deltaY : -w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
    if (std::abs (wheelAccum) >= 0.12f)
    {
        setKey (key + (wheelAccum > 0.0f ? 1 : -1));
        wheelAccum = 0.0f;
    }
}

//==============================================================================
BypassLever::BypassLever (VOCAudioProcessor& p, const juce::String& id)
    : Learnable (p, id)
{
    attachment = std::make_unique<juce::ParameterAttachment> (*findParam (p, id), [this] (float v)
    {
        bypassed = v > 0.5f;
        repaint();
        if (auto* parent = getParentComponent()) parent->repaint();
    });
    attachment->sendInitialUpdate();
    setTitle ("Bypass");
    setTooltip ("Power / bypass (right-click: MIDI Learn)");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void BypassLever::paint (juce::Graphics& g)
{
    // base metalica
    const juce::Rectangle<float> base (3.0f, 14.0f, 24.0f, 24.0f);
    juce::ColourGradient grad (juce::Colour (0xffe8e4dc), base.getX() + 8.4f, base.getY() + 8.4f,
                               juce::Colour (0xff7d776c), base.getRight(), base.getBottom(), true);
    g.setGradientFill (grad);
    g.fillEllipse (base);
    g.setColour (juce::Colour (0xff5a544a));
    g.drawEllipse (base.reduced (1.0f), 2.0f);

    // alavanca: para cima = ligado
    const juce::Rectangle<float> lever (12.0f, bypassed ? 22.0f : 6.0f, 6.0f, 18.0f);
    juce::ColourGradient metal (juce::Colour (0xff8a8478), lever.getX(), 0.0f, juce::Colour (0xff8a8478), lever.getRight(), 0.0f, false);
    metal.addColour (0.5, juce::Colour (0xfff4f1ea));
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRoundedRectangle (lever.translated (1.0f, 2.0f), 3.0f);
    g.setGradientFill (metal);
    g.fillRoundedRectangle (lever, 3.0f);

    drawPilotLamp (g, juce::Rectangle<float> (42.0f, 15.0f, 14.0f, 14.0f), ! bypassed);
    drawLearnHalo (g, getLocalBounds().toFloat());
}

void BypassLever::mouseDown (const juce::MouseEvent& e)
{
    if (handleLearnClick (e)) return;
    attachment->setValueAsCompleteGesture (bypassed ? 0.0f : 1.0f);
}

//==============================================================================
NoteMapper::NoteMapper (VOCAudioProcessor& p)
{
    for (int pc = 0; pc < 12; ++pc)
    {
        auto* k = keys.add (new ParamToggle (p, voc::customNoteID (pc), voc::keyNames()[pc]));
        k->getProperties().set ("fontSize", 11.0);
        addAndMakeVisible (k);
    }
}

NoteMapper::~NoteMapper() = default;

void NoteMapper::paint (juce::Graphics& g)
{
    g.setColour (Colours::inkSoft);
    g.setFont (monoFont (10.0f, 1.0f, true));
    g.drawText ("CUSTOM SCALE NOTES", getLocalBounds().removeFromTop (14), juce::Justification::centredLeft, false);
}

void NoteMapper::resized()
{
    // layout de piano: naturais embaixo, acidentes em cima
    auto area = getLocalBounds().withTrimmedTop (16);
    const int whiteW = area.getWidth() / 7;
    const int rowH = (area.getHeight() - 4) / 2;
    static constexpr int whiteIdx[] { 0, 2, 4, 5, 7, 9, 11 };
    static constexpr int blackIdx[] { 1, 3, 6, 8, 10 };
    static constexpr float blackPos[] { 1.0f, 2.0f, 4.0f, 5.0f, 6.0f };
    for (int i = 0; i < 7; ++i)
        keys[whiteIdx[i]]->setBounds (area.getX() + i * whiteW + 2, area.getY() + rowH + 4, whiteW - 4, rowH);
    for (int i = 0; i < 5; ++i)
        keys[blackIdx[i]]->setBounds (area.getX() + (int) ((blackPos[i] - 0.5f) * (float) whiteW) + 2, area.getY(), whiteW - 4, rowH);
}
} // namespace voc::ui
