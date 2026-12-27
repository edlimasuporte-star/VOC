#include "EditDrawer.h"
#include "../PluginProcessor.h"
#include "MindPanel.h"
#include "EqGraph.h"

namespace voc::ui
{
namespace
{
    using Item = ParamPage::Item;
    using Section = ParamPage::Section;
    namespace P = voc::ParamIDs;

    Item it (const juce::String& id, const juce::String& label) { return Item { id, label, nullptr, 0 }; }
    Item custom (std::unique_ptr<juce::Component> c, int cells) { return Item { {}, {}, std::move (c), cells }; }
    juce::String lfo (int l, const char* s) { return voc::lfoParamID (l, s); }
    juce::String vp (int v, const char* s)  { return voc::voiceParamID (v, s); }

    /** Aba EQ: lampada + grafico interativo de 8 bandas. */
    class EqPage final : public DrawerPage
    {
    public:
        explicit EqPage (VOCAudioProcessor& p)
            : power (p, P::eqOn, "EQ"), graph (p.getAPVTS(), {}, &p.getEq())
        {
            power.lampStyle = true;
            graph.setAccent (Colours::amber);
            addAndMakeVisible (power);
            addAndMakeVisible (graph);
        }
        void layoutForWidth (int width) override
        {
            setSize (width, 354);
            power.setBounds (4, 0, 120, 26);
            graph.setBounds (0, 28, width, 326);
            graph.refreshNow();
        }
        void collectLearnables (juce::Array<Learnable*>& out) const override { out.add (const_cast<ParamToggle*> (&power)); }

    private:
        ParamToggle power;
        EqGraph graph;
    };

    /** Texto informativo dentro de uma pagina. */
    class InfoText final : public juce::Component
    {
    public:
        explicit InfoText (juce::String t) : text (std::move (t)) {}
        void paint (juce::Graphics& g) override
        {
            g.setColour (Colours::inkSoft);
            g.setFont (monoFont (11.0f));
            g.drawFittedText (text, getLocalBounds().reduced (2, 4), juce::Justification::centredLeft, 6, 1.0f);
        }
    private:
        juce::String text;
    };
}

//==============================================================================
ParamPage::ParamPage (VOCAudioProcessor& proc, std::vector<Section> spec)
{
    auto& apvts = proc.getAPVTS();
    for (auto& s : spec)
    {
        Built b;
        b.title = s.title;
        if (s.powerParamID.isNotEmpty())
        {
            b.power = std::make_unique<ParamToggle> (proc, s.powerParamID, s.title);
            b.power->lampStyle = true;
            addAndMakeVisible (*b.power);
            learnables.add (b.power.get());
        }
        for (auto& item : s.items)
        {
            if (item.custom != nullptr)
            {
                auto* c = owned.add (item.custom.release());
                addAndMakeVisible (c);
                if (auto* nm = dynamic_cast<NoteMapper*> (c))
                    nm->collectLearnables (learnables);
                b.cells.push_back ({ c, item.customCells });
                b.totalCells += item.customCells;
                continue;
            }
            auto* prm = apvts.getParameter (item.paramID);
            jassert (prm != nullptr);
            if (prm == nullptr) continue;

            juce::Component* comp = nullptr;
            int cells = 1;
            if (dynamic_cast<juce::AudioParameterBool*> (prm) != nullptr)
            {
                auto* t = new ParamToggle (proc, item.paramID, item.label);
                t->getProperties().set ("fontSize", 11.0);
                learnables.add (t);
                comp = t;
                cells = item.label.length() > 6 ? 2 : 1;
            }
            else if (dynamic_cast<juce::AudioParameterChoice*> (prm) != nullptr)
            {
                auto* c = new ParamCombo (proc, item.paramID);
                c->getProperties().set ("label", item.label);
                learnables.add (c);
                comp = c;
                cells = 2;
            }
            else
            {
                auto* k = new VintageKnob (proc, item.paramID, item.label, VintageKnob::Style::Mini);
                learnables.add (k);
                comp = k;
            }
            owned.add (comp);
            addAndMakeVisible (comp);
            b.cells.push_back ({ comp, cells });
            b.totalCells += cells;
        }
        sections.push_back (std::move (b));
    }
}

void ParamPage::collectLearnables (juce::Array<Learnable*>& out) const
{
    out.addArray (learnables);
}

void ParamPage::layoutForWidth (int width)
{
    // 1) distribui as secoes em linhas; 2) cada linha estica para ocupar a largura toda
    std::vector<std::vector<size_t>> rows (1);
    int x = 0;
    for (size_t i = 0; i < sections.size(); ++i)
    {
        const int w = sections[i].totalCells * kCellW + kPad * 2;
        if (x > 0 && x + w > width) { rows.emplace_back(); x = 0; }
        rows.back().push_back (i);
        x += w + kGap;
    }

    int y = 0;
    for (auto& row : rows)
    {
        int used = 0;
        for (auto i : row) used += sections[i].totalCells * kCellW + kPad * 2;
        used += kGap * ((int) row.size() - 1);
        const int extra = juce::jmax (0, width - used);
        int sx = 0;
        for (size_t n = 0; n < row.size(); ++n)
        {
            auto& s = sections[row[n]];
            const int add = extra / (int) row.size() + (n + 1 == row.size() ? extra % (int) row.size() : 0);
            const int w = s.totalCells * kCellW + kPad * 2 + add;
            s.bounds = { sx, y, w, kHeaderH + kCellH + kPad };

            if (s.power != nullptr)
                s.power->setBounds (s.bounds.getX() + kPad - 4, s.bounds.getY() + 1, juce::jmin (w - kPad, 200), kHeaderH);

            const float cellW = (float) (w - kPad * 2) / (float) juce::jmax (1, s.totalCells);
            float cx = (float) (s.bounds.getX() + kPad);
            const int cy = s.bounds.getY() + kHeaderH;
            for (auto& c : s.cells)
            {
                const float cw = cellW * (float) c.cells;
                const auto cell = juce::Rectangle<float> (cx, (float) cy, cw, (float) kCellH).toNearestInt();
                const int slack = juce::jmax (0, cell.getWidth() - c.cells * kCellW) / 2;   // nao estica demais os controles
                if (dynamic_cast<ParamCombo*> (c.comp) != nullptr)
                    c.comp->setBounds (cell.reduced (6 + slack / 2, 0).withTrimmedTop (22).withHeight (36));
                else if (auto* t = dynamic_cast<juce::TextButton*> (c.comp))
                    t->setBounds (cell.reduced (4 + slack / 2, 0).withTrimmedTop (22).withHeight (40));
                else
                    c.comp->setBounds (cell);
                cx += cw;
            }
            sx += w + kGap;
        }
        y += kHeaderH + kCellH + kPad + kGap;
    }
    setSize (width, y - kGap + 4);
}

void ParamPage::paint (juce::Graphics& g)
{
    for (auto& s : sections)
    {
        const auto r = s.bounds.toFloat();
        g.setColour (Colours::ink.withAlpha (0.05f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (Colours::ink.withAlpha (0.28f));
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);

        if (s.power == nullptr)
        {
            g.setColour (Colours::ink);
            g.setFont (displayFont (12.0f, 2.0f));
            g.drawText (s.title, s.bounds.withHeight (kHeaderH).withTrimmedLeft (kPad), juce::Justification::centredLeft, false);
        }

        // legendas dos menus (combos nao tem legenda propria)
        for (auto& c : s.cells)
            if (auto* combo = dynamic_cast<ParamCombo*> (c.comp))
            {
                g.setColour (Colours::inkSoft);
                g.setFont (monoFont (10.0f, 1.0f, true));
                g.drawText (combo->getProperties()["label"].toString(),
                            combo->getBounds().withY (combo->getY() - 18).withHeight (14), juce::Justification::centredLeft, false);
            }
    }
}

//==============================================================================
EditDrawer::EditDrawer (VOCAudioProcessor& proc)
{
    // ---------------------------------------------------------------- PITCH
    {
        std::vector<Section> s;
        s.push_back ({ "CORRECTION", {}, {} });
        s.back().items.push_back (it (P::mode, "MODE"));
        s.back().items.push_back (it (P::retune, "SPEED"));
        s.back().items.push_back (it (P::humanize, "HUMANIZE"));
        s.back().items.push_back (it (P::transpose, "TRANSPOSE"));
        s.back().items.push_back (it (P::vocalRange, "RANGE"));
        s.back().items.push_back (it (P::inputGate, "GATE"));
        s.push_back ({ "LEAD", {}, {} });
        s.back().items.push_back (it (P::leadLevel, "LEVEL"));
        s.back().items.push_back (it (P::formant, "FORMANT"));
        s.push_back ({ "KEY & SCALE", {}, {} });
        s.back().items.push_back (it (P::key, "KEY"));
        s.back().items.push_back (it (P::scale, "SCALE"));
        s.back().items.push_back (it (P::keyFollow, "FOLLOW MIDI"));
        s.back().items.push_back (it (P::keyFollowChannel, "MIDI CH"));
        s.push_back ({ "NOTE MAPPER", {}, {} });
        s.back().items.push_back (custom (std::make_unique<NoteMapper> (proc), 4));
        pages.add (new ParamPage (proc, std::move (s)));
    }
    // ---------------------------------------------------------------- HARMONY
    {
        std::vector<Section> s;
        s.push_back ({ "HARMONY", {}, {} });
        s.back().items.push_back (it (P::harmonyMode, "MODE"));
        s.back().items.push_back (it (P::harmony, "AMOUNT"));
        s.back().items.push_back (it (P::harmonyGlide, "GLIDE"));
        s.back().items.push_back (it (P::harmonyFreeze, "FREEZE"));
        s.back().items.push_back (it (P::velocitySens, "VELOCITY"));
        s.push_back ({ "CHORD", {}, {} });
        s.back().items.push_back (it (P::chordRoot, "ROOT"));
        s.back().items.push_back (it (P::chordType, "TYPE"));
        s.back().items.push_back (it (P::chordVoicing, "VOICING"));
        s.back().items.push_back (it (P::chordRegister, "REGISTER"));
        s.push_back ({ "CHOIR", {}, {} });
        s.back().items.push_back (it (P::choirSize, "SIZE"));
        s.back().items.push_back (it (P::choirDetune, "DETUNE"));
        s.back().items.push_back (it (P::choirTiming, "TIMING"));
        s.back().items.push_back (it (P::choirSpread, "SPREAD"));
        s.push_back ({ "ARPEGGIATOR", {}, {} });
        s.back().items.push_back (it (P::arpMode, "ARP"));
        s.back().items.push_back (it (P::arpDirection, "DIRECTION"));
        s.back().items.push_back (it (P::arpRate, "RATE"));
        pages.add (new ParamPage (proc, std::move (s)));
    }
    // ---------------------------------------------------------------- VOICES
    {
        std::vector<Section> s;
        for (int v = 1; v <= voc::kNumHarmonyVoices; ++v)
        {
            s.push_back ({ "VOICE " + juce::String (v), {}, {} });
            s.back().items.push_back (it (vp (v, "On"), "ON"));
            s.back().items.push_back (it (vp (v, "Interval"), "INTERVAL"));
            s.back().items.push_back (it (vp (v, "Level"), "LEVEL"));
            s.back().items.push_back (it (vp (v, "Pan"), "PAN"));
            s.back().items.push_back (it (vp (v, "Octave"), "OCTAVE"));
            s.back().items.push_back (it (vp (v, "Detune"), "DETUNE"));
            s.back().items.push_back (it (vp (v, "Formant"), "FORMANT"));
            s.back().items.push_back (it (vp (v, "Humanize"), "HUMANIZE"));
        }
        pages.add (new ParamPage (proc, std::move (s)));
    }
    // ---------------------------------------------------------------- SYNTH
    {
        std::vector<Section> s;
        s.push_back ({ "OSC 1", {}, {} });
        s.back().items.push_back (it (P::osc1Wave, "WAVE"));
        s.back().items.push_back (it (P::osc1Octave, "OCTAVE"));
        s.back().items.push_back (it (P::osc1Level, "LEVEL"));
        s.push_back ({ "OSC 2", {}, {} });
        s.back().items.push_back (it (P::osc2Wave, "WAVE"));
        s.back().items.push_back (it (P::osc2Octave, "OCTAVE"));
        s.back().items.push_back (it (P::osc2Semi, "SEMI"));
        s.back().items.push_back (it (P::osc2Fine, "FINE"));
        s.back().items.push_back (it (P::osc2Level, "LEVEL"));
        s.push_back ({ "TEXTURE", {}, {} });
        s.back().items.push_back (it (P::pulseWidth, "PULSE W"));
        s.back().items.push_back (it (P::unison, "UNISON"));
        s.back().items.push_back (it (P::unisonDetune, "DETUNE"));
        s.back().items.push_back (it (P::unisonSpread, "SPREAD"));
        s.back().items.push_back (it (P::subLevel, "SUB"));
        s.back().items.push_back (it (P::noiseLevel, "NOISE"));
        s.back().items.push_back (it (P::noiseColor, "COLOR"));
        s.back().items.push_back (it (P::synthTone, "TONE"));
        s.push_back ({ "ENVELOPE & GLIDE", {}, {} });
        s.back().items.push_back (it (P::synthAttack, "ATTACK"));
        s.back().items.push_back (it (P::synthRelease, "RELEASE"));
        s.back().items.push_back (it (P::portamento, "GLIDE"));
        s.back().items.push_back (it (P::portaMode, "GLIDE MODE"));
        s.back().items.push_back (it (P::bendRange, "BEND"));
        pages.add (new ParamPage (proc, std::move (s)));
    }
    // ---------------------------------------------------------------- VOCODER
    {
        std::vector<Section> s;
        s.push_back ({ "VOCODER", {}, {} });
        s.back().items.push_back (it (P::vocoder, "AMOUNT"));
        s.back().items.push_back (it (P::vocoderStyle, "STYLE"));
        s.back().items.push_back (it (P::carrierSource, "CARRIER"));
        s.back().items.push_back (it (P::synthNotes, "SYNTH NOTES"));
        s.push_back ({ "BANDS", {}, {} });
        s.back().items.push_back (it (P::vocoderBands, "BANDS"));
        s.back().items.push_back (it (P::vocoderAttack, "ATTACK"));
        s.back().items.push_back (it (P::vocoderRelease, "RELEASE"));
        s.back().items.push_back (it (P::vocoderEmphasis, "EMPHASIS"));
        s.back().items.push_back (it (P::vocoderDynamics, "DYNAMICS"));
        s.push_back ({ "SIBILANCE", {}, {} });
        s.back().items.push_back (it (P::sibilance, "LEVEL"));
        s.back().items.push_back (it (P::sibilanceMode, "MODE"));
        pages.add (new ParamPage (proc, std::move (s)));
    }
    // ---------------------------------------------------------------- MOD
    {
        std::vector<Section> s;
        for (int l = 1; l <= 2; ++l)
        {
            s.push_back ({ "LFO " + juce::String (l), {}, {} });
            s.back().items.push_back (it (lfo (l, "Shape"), "SHAPE"));
            s.back().items.push_back (it (lfo (l, "Sync"), "SYNC"));
            s.back().items.push_back (it (lfo (l, "Rate"), "RATE"));
            s.back().items.push_back (it (lfo (l, "Division"), "DIVISION"));
            s.back().items.push_back (it (lfo (l, "Dest"), "DESTINATION"));
            s.back().items.push_back (it (lfo (l, "Amount"), "AMOUNT"));
        }
        s.push_back ({ "ENVELOPE FOLLOWER", {}, {} });
        s.back().items.push_back (it (P::envAttack, "ATTACK"));
        s.back().items.push_back (it (P::envRelease, "RELEASE"));
        s.back().items.push_back (it (P::envDest, "DESTINATION"));
        s.back().items.push_back (it (P::envAmount, "AMOUNT"));
        s.push_back ({ "VIBRATO", {}, {} });
        s.back().items.push_back (it (P::vibratoRate, "RATE"));
        s.back().items.push_back (it (P::vibratoDepth, "DEPTH"));
        s.back().items.push_back (it (P::vibratoDelay, "DELAY"));
        s.push_back ({ "MACRO", {}, {} });
        s.back().items.push_back (it (P::modulation, "MODULATION"));
        pages.add (new ParamPage (proc, std::move (s)));
    }
    // ---------------------------------------------------------------- FX RACK
    {
        std::vector<Section> s;
        s.push_back ({ "DOUBLER", P::chorusOn, {} });
        s.back().items.push_back (it (P::chorusMode, "MODE"));
        s.back().items.push_back (it (P::chorusDepth, "DEPTH"));
        s.back().items.push_back (it (P::chorusRate, "RATE"));
        s.back().items.push_back (it (P::chorusMix, "MIX"));
        s.push_back ({ "DRIVE", P::driveOn, {} });
        s.back().items.push_back (it (P::driveType, "TYPE"));
        s.back().items.push_back (it (P::driveAmount, "DRIVE"));
        s.back().items.push_back (it (P::driveTone, "TONE"));
        s.back().items.push_back (it (P::driveMix, "MIX"));
        s.push_back ({ "FILTER", P::filterOn, {} });
        s.back().items.push_back (it (P::filterType, "TYPE"));
        s.back().items.push_back (it (P::filterCutoff, "CUTOFF"));
        s.back().items.push_back (it (P::filterResonance, "RESO"));
        s.push_back ({ "DELAY", P::delayOn, {} });
        s.back().items.push_back (it (P::delaySync, "SYNC"));
        s.back().items.push_back (it (P::delayTime, "TIME"));
        s.back().items.push_back (it (P::delayDivision, "DIVISION"));
        s.back().items.push_back (it (P::delayFeedback, "FEEDBACK"));
        s.back().items.push_back (it (P::delayPingPong, "PING-PONG"));
        s.back().items.push_back (it (P::delayLowCut, "LOW CUT"));
        s.back().items.push_back (it (P::delayHighCut, "HIGH CUT"));
        s.back().items.push_back (it (P::delayMix, "MIX"));
        s.push_back ({ "REVERB", P::reverbOn, {} });
        s.back().items.push_back (it (P::reverbType, "TYPE"));
        s.back().items.push_back (it (P::reverbSize, "SIZE"));
        s.back().items.push_back (it (P::reverbDecay, "DECAY"));
        s.back().items.push_back (it (P::reverbPreDelay, "PRE-DELAY"));
        s.back().items.push_back (it (P::reverbDamping, "DAMPING"));
        s.back().items.push_back (it (P::reverbMix, "MIX"));
        s.push_back ({ "ORBIT", P::orbitOn, {} });
        s.back().items.push_back (it (P::orbitMode, "MODE"));
        s.back().items.push_back (it (P::orbitMix, "MIX"));
        s.back().items.push_back (it (P::orbitTime, "TIME"));
        s.back().items.push_back (it (P::orbitSync, "SYNC"));
        s.back().items.push_back (it (P::orbitDivision, "DIVISION"));
        s.back().items.push_back (it (P::orbitFeedback, "FEEDBACK"));
        s.back().items.push_back (it (P::orbitFreeze, "FREEZE"));
        s.push_back ({ "ORBIT SPACE", {}, {} });
        s.back().items.push_back (it (P::orbitDensity, "DENSITY"));
        s.back().items.push_back (it (P::orbitWidth, "WIDTH"));
        s.back().items.push_back (it (P::orbitLowCut, "LOW CUT"));
        s.back().items.push_back (it (P::orbitHighCut, "HIGH CUT"));
        s.back().items.push_back (it (P::orbitModRate, "MOD RATE"));
        s.back().items.push_back (it (P::orbitModDepth, "MOD DEPTH"));
        s.back().items.push_back (it (P::orbitDuck, "DUCK"));
        s.push_back ({ "MASTER", {}, {} });
        s.back().items.push_back (it (P::fxAmount, "FX AMOUNT"));
        s.back().items.push_back (it (P::tone, "TONE"));
        s.back().items.push_back (it (P::limiter, "LIMITER"));
        pages.add (new ParamPage (proc, std::move (s)));
    }
    // ---------------------------------------------------------------- EQ
    pages.add (new EqPage (proc));
    // ---------------------------------------------------------------- SETUP
    {
        std::vector<Section> s;
        s.push_back ({ "ENGINE", {}, {} });
        s.back().items.push_back (it (P::liveMode, "MODE"));
        s.back().items.push_back (custom (std::make_unique<InfoText> ("LIVE: 9 ms latency.\nSTUDIO: 29 ms, tighter\npitch, full choir."), 2));
        s.push_back ({ "OUTPUT", {}, {} });
        s.back().items.push_back (it (P::mix, "MIX"));
        s.back().items.push_back (it (P::outputGain, "OUTPUT"));
        s.back().items.push_back (it (P::bypass, "BYPASS"));

        auto anim = std::make_unique<juce::TextButton> ("ANIMATION");
        anim->setClickingTogglesState (true);
        anim->getProperties().set ("fontSize", 11.0);
        anim->setTooltip ("Helmet animation and waveform (turn off to save CPU on stage)");
        animationButton = anim.get();
        animationButton->onClick = [this] { if (onAnimationChanged) onAnimationChanged (animationButton->getToggleState()); };
        s.push_back ({ "DISPLAY", {}, {} });
        s.back().items.push_back (custom (std::move (anim), 2));

        s.push_back ({ "MIDI", {}, {} });
        s.back().items.push_back (custom (std::make_unique<InfoText> (
            "Right-click any control > MIDI Learn, then move a knob on your controller. "
            "KEY follows MIDI notes on the Key Follow channel (PITCH page)."), 5));
        pages.add (new ParamPage (proc, std::move (s)));
    }

    // ---------------------------------------------------------------- MIND
    {
        auto* m = new MindPanel (proc);
        m->onSaveRequested = [this] { if (onSaveRequested) onSaveRequested(); };
        pages.add (m);
    }

    static const char* names[] { "PITCH", "HARMONY", "VOICES", "SYNTH", "VOCODER", "MOD", "FX RACK", "EQ", "SETUP", "MIND" };
    for (int i = 0; i < NumPages; ++i)
    {
        auto* t = tabs.add (new juce::TextButton (names[i]));
        t->setRadioGroupId (0x7ab);
        t->setClickingTogglesState (true);
        t->getProperties().set ("fontSize", 11.0);
        t->onClick = [this, i] { showPage (i); };
        addAndMakeVisible (t);
    }
    closeButton.getProperties().set ("fontSize", 11.0);
    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeButton);

    view.setScrollBarsShown (true, false);
    view.setScrollBarThickness (10);
    addAndMakeVisible (view);
    showPage (Pitch);
}

void EditDrawer::setAnimationState (bool on)
{
    if (animationButton != nullptr)
        animationButton->setToggleState (on, juce::dontSendNotification);
}

void EditDrawer::collectLearnables (juce::Array<Learnable*>& out) const
{
    for (auto* p : pages) p->collectLearnables (out);
}

void EditDrawer::showPage (int p)
{
    page = juce::jlimit (0, NumPages - 1, p);
    tabs[page]->setToggleState (true, juce::dontSendNotification);
    view.setViewedComponent (pages[page], false);
    view.setViewPosition (0, 0);
    resized();
}

void EditDrawer::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colours::ink);
    g.fillRoundedRectangle (r, 10.0f);
    auto face = r.reduced (3.0f);
    juce::ColourGradient grad (juce::Colour (0xffeee2c8), face.getX(), face.getY(), juce::Colour (0xffdccaa6), face.getX(), face.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (face, 8.0f);
    g.setColour (Colours::ink.withAlpha (0.35f));
    g.fillRect (face.getX() + 12.0f, face.getY() + 50.0f, face.getWidth() - 24.0f, 1.0f);
}

void EditDrawer::resized()
{
    auto area = getLocalBounds().reduced (12, 9);
    auto strip = area.removeFromTop (36);
    closeButton.setBounds (strip.removeFromRight (70));
    strip.removeFromRight (8);
    const int tw = strip.getWidth() / NumPages;
    for (auto* t : tabs)
        t->setBounds (strip.removeFromLeft (tw).reduced (2, 0));

    area.removeFromTop (14);
    view.setBounds (area);
    if (auto* pg = pages[page])
        pg->layoutForWidth (area.getWidth() - view.getScrollBarThickness() - 2);
}
} // namespace voc::ui
