#include "PluginEditor.h"

using namespace voc::ui;

namespace
{
    // Geometria do mockup (coordenadas de projeto 960 x 560)
    const juce::Rectangle<float> kPanel   { 30.0f, 20.0f, 900.0f, 520.0f };
    constexpr int kContentX = 60, kContentR = 900, kHeaderY = 42, kHeaderH = 44;
    constexpr int kBodyY = 102, kBodyH = 416;
    constexpr int kRightX = 402, kRightW = 498;
    constexpr int kBottomY = kBodyY + kBodyH - voc::ui::KeyKnob::kHeight;   // linha do KEY
    constexpr int kRowTop = kBottomY + voc::ui::KeyKnob::kHeight / 2 - 44;  // grade SCALE/MODE (2 x 40 + 8)
    const juce::Rectangle<int> kDisplay { 514, kHeaderY, 240, kHeaderH };

    juce::String formatTune (const juce::RangedAudioParameter& p)
    {
        return "SPEED " + juce::String (juce::roundToInt (p.convertFrom0to1 (p.getValue()))) + " ms";
    }
    juce::String formatPercent (const juce::RangedAudioParameter& p)
    {
        return juce::String (juce::roundToInt (p.convertFrom0to1 (p.getValue()))) + "%";
    }
    juce::String formatSemis (const juce::RangedAudioParameter& p)
    {
        const float v = std::round (p.convertFrom0to1 (p.getValue()) * 10.0f) / 10.0f;
        if (std::abs (v) < 0.05f) return "0 ST";
        return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " ST";
    }

    void setupRackButton (juce::TextButton& b, float fontSize = 12.0f)
    {
        b.getProperties().set ("fontSize", (double) fontSize);
        b.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
}

//==============================================================================
VOCRackView::VOCRackView (VOCAudioProcessor& p)
    : proc (p),
      lever (p, voc::ParamIDs::bypass),
      tune    (p, voc::ParamIDs::retune,  "TUNE",    VintageKnob::Style::Big),
      harmony (p, voc::ParamIDs::harmony, "HARMONY", VintageKnob::Style::Big),
      formant (p, voc::ParamIDs::formant, "FORMANT", VintageKnob::Style::Big),
      mix     (p, voc::ParamIDs::mix,     "MIX",     VintageKnob::Style::Big),
      keyKnob (p, voc::ParamIDs::key),
      majButton  (p, voc::ParamIDs::scale, 0, "MAJ"),
      minButton  (p, voc::ParamIDs::scale, 1, "MIN"),
      autoButton (p, voc::ParamIDs::mode, 0, "AUTO"),
      midiButton (p, voc::ParamIDs::mode, 1, "MIDI"),
      drawer (p)
{
    setLookAndFeel (&lnf);
    setSize (kWidth, kHeight);

    auto& apvts = proc.getAPVTS();
    keyParam    = apvts.getRawParameterValue (voc::ParamIDs::key);
    scaleParam  = apvts.getRawParameterValue (voc::ParamIDs::scale);
    bypassParam = apvts.getRawParameterValue (voc::ParamIDs::bypass);

    tune.formatValue = formatTune;
    harmony.formatValue = formatPercent;
    formant.formatValue = formatSemis;
    mix.formatValue = formatPercent;

    for (auto* c : std::initializer_list<juce::Component*> { &lever, &screen, &tune, &harmony, &formant, &mix, &keyKnob,
                                                             &majButton, &minButton, &autoButton, &midiButton })
        addAndMakeVisible (c);

    // barra de presets (o gerenciador de presets e o MIND entram na fase 7)
    prevButton.getProperties().set ("chevron", -1);
    nextButton.getProperties().set ("chevron", 1);
    for (auto* b : { &prevButton, &nextButton })
    {
        setupRackButton (*b, 18.0f);
        b->setTooltip ("Preset browser: coming with the preset manager");
        addAndMakeVisible (b);
    }
    mindButton.getProperties().set ("accent", true);
    mindButton.setTooltip ("MIND: generates a new preset (coming with the preset manager)");
    setupRackButton (mindButton);
    addAndMakeVisible (mindButton);

    for (auto* b : { &majButton, &minButton, &autoButton, &midiButton })
        setupRackButton (*b);

    setupRackButton (saveButton);
    saveButton.setTooltip ("Save preset (coming with the preset manager)");
    setupRackButton (fxButton);
    fxButton.setTooltip ("FX RACK: doubler, drive, filter, delay, reverb");
    fxButton.onClick = [this] { setDrawerOpen (! (drawerOpen && drawer.getPage() == EditDrawer::Fx), EditDrawer::Fx); };
    setupRackButton (editButton);
    editButton.getProperties().set ("caret", 1);
    editButton.setTooltip ("All advanced parameters");
    editButton.onClick = [this] { setDrawerOpen (! drawerOpen); };
    for (auto* b : { &saveButton, &fxButton, &editButton })
        addAndMakeVisible (b);

    // gaveta EDIT
    drawerHolder.setInterceptsMouseClicks (false, true);
    drawerHolder.addAndMakeVisible (drawer);
    addChildComponent (drawerHolder);
    drawer.onClose = [this] { setDrawerOpen (false); };
    drawer.onAnimationChanged = [this] (bool on) { setAnimation (on); };

    for (auto* l : std::initializer_list<Learnable*> { &lever, &tune, &harmony, &formant, &mix, &keyKnob,
                                                       &majButton, &minButton, &autoButton, &midiButton })
        learnables.add (l);
    drawer.collectLearnables (learnables);

    setAnimation ((bool) apvts.state.getProperty (VOCAudioProcessor::kUiAnimation, true));
    tooltips = std::make_unique<juce::TooltipWindow> (this, 900);
}

VOCRackView::~VOCRackView()
{
    tooltips.reset();
    setLookAndFeel (nullptr);
}

void VOCRackView::setAnimation (bool on)
{
    proc.getAPVTS().state.setProperty (VOCAudioProcessor::kUiAnimation, on, nullptr);
    screen.setAnimationEnabled (on);
    drawer.setAnimationState (on);
}

void VOCRackView::setDrawerOpen (bool open, int page)
{
    if (page >= 0) drawer.showPage (page);
    drawerOpen = open;
    editButton.getProperties().set ("caret", open ? -1 : 1);
    editButton.setToggleState (open && drawer.getPage() != EditDrawer::Fx, juce::dontSendNotification);
    fxButton.setToggleState (open && drawer.getPage() == EditDrawer::Fx, juce::dontSendNotification);
    if (open) drawerHolder.setVisible (true);
    editButton.repaint();
}

void VOCRackView::tick (float dt)
{
    const bool active = bypassParam->load() < 0.5f;
    const int key = juce::jlimit (0, 11, (int) keyParam->load());
    const int scale = juce::jlimit (0, voc::scaleNames().size() - 1, (int) scaleParam->load());
    screen.setKey (voc::keyNames()[key], voc::scaleNames()[scale].toUpperCase());
    screen.setPluginActive (active);
    screen.advanceFrame (proc.takeInputPeak(), proc.getMeters().voiced.load (std::memory_order_relaxed), dt);

    // gaveta: abre/fecha deslizando (~0,2 s, ease-out)
    const float target = drawerOpen ? 1.0f : 0.0f;
    if (std::abs (drawerPos - target) > 0.0f)
    {
        drawerPos += (target - drawerPos) * (1.0f - std::exp (-dt / 0.06f));
        if (std::abs (target - drawerPos) < 0.004f) drawerPos = target;
        resized();
        if (drawerPos <= 0.0f) drawerHolder.setVisible (false);
    }
    if (drawerOpen) // a gaveta mostra a pagina FX ou EDIT: botoes acompanham
    {
        fxButton.setToggleState (drawer.getPage() == EditDrawer::Fx, juce::dontSendNotification);
        editButton.setToggleState (drawer.getPage() != EditDrawer::Fx, juce::dontSendNotification);
    }

    // MIDI Learn: destaca o controle aguardando CC
    const auto target2 = proc.getMidiLearnTargetID();
    if (target2 != learnTarget)
    {
        learnTarget = target2;
        learningControl = nullptr;
        for (auto* l : learnables)
        {
            const bool on = target2.isNotEmpty() && l->getParamID() == target2 && learningControl == nullptr;
            l->setLearning (on);
            if (on) learningControl = l;
        }
    }
    if (learningControl != nullptr)
        if (auto* c = dynamic_cast<juce::Component*> (learningControl))
            c->repaint();
}

//==============================================================================
void VOCRackView::renderBackground (juce::Graphics& g)
{
    drawWoodFrame (g, getLocalBounds().toFloat());
    drawCreamPanel (g, kPanel);
    for (auto pt : { juce::Point<float> (44.0f, 34.0f), { 916.0f, 34.0f }, { 44.0f, 526.0f }, { 916.0f, 526.0f } })
        drawScrew (g, pt);

    // logo
    const auto logoFont = displayFont (34.0f, 2.0f);
    const float logoX = (float) lever.getX() + 72.0f;  // lampada termina em +56; gap 12 + margem 4
    const float logoW = juce::GlyphArrangement::getStringWidth (logoFont, "VOC");
    g.setColour (Colours::ink);
    g.setFont (logoFont);
    g.drawText ("VOC", juce::Rectangle<float> (logoX, (float) kHeaderY, logoW + 4.0f, (float) kHeaderH), juce::Justification::centredLeft, false);
    g.setColour (Colours::inkSoft);
    g.setFont (monoFont (11.0f, 2.0f));
    g.drawText (juce::CharPointer_UTF8 ("THEEDLIMA \xc2\xb7 VOCAL RESYNTH"),
                juce::Rectangle<float> (logoX + logoW + 12.0f, (float) kHeaderY, 260.0f, (float) kHeaderH + 2.0f),
                juce::Justification::centredLeft, false);

    // visor de presets
    const auto d = kDisplay.toFloat();
    g.setColour (Colours::display);
    g.fillRoundedRectangle (d, 6.0f);
    for (int i = 0; i < 6; ++i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.30f - (float) i * 0.05f));
        g.drawRoundedRectangle (d.reduced ((float) i + 0.5f).withTrimmedBottom ((float) -i * 0.5f).translated (0.0f, (float) i * 0.5f), 6.0f, 1.0f);
    }

    // legendas SCALE / MODE
    g.setColour (Colours::inkSoft);
    g.setFont (monoFont (11.0f, 2.0f));
    const int gx = kRightX + voc::ui::KeyKnob::kWidth + 14;
    g.drawText ("SCALE", juce::Rectangle<int> (gx, kRowTop, 52, 40), juce::Justification::centredLeft, false);
    g.drawText ("MODE",  juce::Rectangle<int> (gx, kRowTop + 48, 52, 40), juce::Justification::centredLeft, false);
}

void VOCRackView::paint (juce::Graphics& g)
{
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    if (! background.isValid() || std::abs (scale - backgroundScale) > 0.01f)
    {
        backgroundScale = scale;
        background = juce::Image (juce::Image::RGB, juce::roundToInt (kWidth * scale), juce::roundToInt (kHeight * scale), false);
        juce::Graphics bg (background);
        bg.addTransform (juce::AffineTransform::scale (scale));
        renderBackground (bg);
    }
    g.drawImageTransformed (background, juce::AffineTransform::scale (1.0f / backgroundScale));

    // texto do visor de presets
    auto d = kDisplay.reduced (14, 0);
    g.setColour (Colours::displayCat);
    g.setFont (monoFont (11.0f, 2.0f));
    g.drawText (presetCategory, d, juce::Justification::centredLeft, false);
    g.setColour (Colours::displayText);
    g.setFont (monoFont (14.0f));
    g.drawText (presetName, d, juce::Justification::centredRight, true);
}

void VOCRackView::resized()
{
    lever.setBounds (kContentX, kHeaderY, BypassLever::kWidth, BypassLever::kHeight);

    mindButton.setBounds (kContentR - 86, kHeaderY, 86, kHeaderH);
    nextButton.setBounds (mindButton.getX() - 8 - 44, kHeaderY, 44, kHeaderH);
    prevButton.setBounds (kDisplay.getX() - 8 - 44, kHeaderY, 44, kHeaderH);

    screen.setBounds (kContentX, kBodyY, HelmetVisualizer::kWidth, HelmetVisualizer::kHeight);

    const float colW = ((float) kRightW - 12.0f) / 4.0f;
    int i = 0;
    for (auto* k : { &tune, &harmony, &formant, &mix })
    {
        const int x = juce::roundToInt ((float) kRightX + (float) i++ * (colW + 4.0f) + (colW - (float) VintageKnob::kBigWidth) * 0.5f);
        k->setBounds (x, kBodyY, VintageKnob::kBigWidth, VintageKnob::kBigHeight);
    }

    keyKnob.setBounds (kRightX, kBottomY, KeyKnob::kWidth, KeyKnob::kHeight);
    const int gx = kRightX + KeyKnob::kWidth + 14;
    majButton.setBounds  (gx + 60, kRowTop, 60, 40);
    minButton.setBounds  (gx + 128, kRowTop, 60, 40);
    autoButton.setBounds (gx + 60, kRowTop + 48, 60, 40);
    midiButton.setBounds (gx + 128, kRowTop + 48, 60, 40);

    const int bw = 76;
    saveButton.setBounds (kContentR - bw * 2 - 8, kRowTop, bw, 40);
    fxButton.setBounds   (kContentR - bw, kRowTop, bw, 40);
    editButton.setBounds (kContentR - bw * 2 - 8, kRowTop + 48, bw * 2 + 8, 40);

    // gaveta cobre a area do capacete e dos knobs, saindo de baixo do cabecalho
    const juce::Rectangle<int> body (kContentX - 8, kBodyY - 6, kContentR - kContentX + 16, kBodyH + 12);
    drawerHolder.setBounds (body);
    const float eased = 1.0f - std::pow (1.0f - drawerPos, 3.0f);
    drawer.setBounds (0, juce::roundToInt ((eased - 1.0f) * (float) body.getHeight()), body.getWidth(), body.getHeight());
}

//==============================================================================
VOCAudioProcessorEditor::VOCAudioProcessorEditor (VOCAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p), rack (p)
{
    addAndMakeVisible (rack);

    const double savedScale = juce::jlimit (0.75, 2.0, (double) p.getAPVTS().state.getProperty (VOCAudioProcessor::kUiScale, 1.0));
    setResizable (true, true);
    setResizeLimits (720, 420, 1920, 1120); // 75% a 200% de 960 x 560
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) VOCRackView::kWidth / VOCRackView::kHeight);
    setSize (juce::roundToInt (VOCRackView::kWidth * savedScale), juce::roundToInt (VOCRackView::kHeight * savedScale));

    lastTick = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (30);
}

VOCAudioProcessorEditor::~VOCAudioProcessorEditor()
{
    stopTimer();
}

void VOCAudioProcessorEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = (float) juce::jlimit (0.0, 0.2, (now - lastTick) * 0.001);
    lastTick = now;
    rack.tick (dt);
}

void VOCAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff5a3218));
}

void VOCAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) VOCRackView::kWidth;
    rack.setTransform (juce::AffineTransform::scale (scale));
    rack.setBounds (0, 0, VOCRackView::kWidth, VOCRackView::kHeight);
    processorRef.getAPVTS().state.setProperty (VOCAudioProcessor::kUiScale, scale, nullptr);
}
