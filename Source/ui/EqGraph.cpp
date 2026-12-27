#include "EqGraph.h"
#include "VintageTheme.h"
#include "../dsp/Eq.h"
#include "../Parameters.h"

#include <cmath>

namespace voc::ui
{
namespace
{
    using F = EqBandParam::Field;
    juce::String utf8 (const char* t) { return juce::String (juce::CharPointer_UTF8 (t)); }

    const juce::Colour bandColours[eqNumBands] = {
        juce::Colour (0xffff7b6b), juce::Colour (0xffffa94d), juce::Colour (0xffffd43b), juce::Colour (0xff8ce99a),
        juce::Colour (0xff3bc9db), juce::Colour (0xff74c0fc), juce::Colour (0xffb197fc), juce::Colour (0xfff783ac) };

    constexpr int panelH = 92;
    constexpr float anaTopDb = -6.0f, anaBottomDb = -96.0f;   // escala do analisador

    bool hasGain (int type)
    {
        const auto t = (EqType) type;
        return t == EqType::bell || t == EqType::lowShelf || t == EqType::highShelf || t == EqType::tiltShelf;
    }
    bool usesSlope (int type)
    {
        const auto t = (EqType) type;
        return t == EqType::lowCut || t == EqType::highCut || t == EqType::bandPass || t == EqType::lowShelf || t == EqType::highShelf;
    }

    juce::String hzText (float hz)
    {
        return hz >= 1000.0f ? juce::String (hz / 1000.0f, hz >= 10000.0f ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz";
    }

    /** "A4 +12 ct": nota mais próxima da frequência e o desvio em cents. */
    juce::String noteText (float hz)
    {
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const float midi = 69.0f + 12.0f * std::log2 (juce::jmax (1.0f, hz) / 440.0f);
        const int n = juce::roundToInt (midi);
        const int cents = juce::roundToInt ((midi - (float) n) * 100.0f);
        juce::String t = juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1);
        if (cents != 0)
            t << (cents > 0 ? " +" : " ") << cents << " ct";
        return t;
    }

    const char* stereoLetter (int s)
    {
        switch ((EqStereo) s)
        {
            case EqStereo::mid:   return "M";
            case EqStereo::side:  return "S";
            case EqStereo::left:  return "L";
            case EqStereo::right: return "R";
            case EqStereo::stereo:
            default:              return "";
        }
    }
} // namespace

//==============================================================================
/** Painel da banda selecionada + OUTPUT do EQ. Os controles são religados quando a seleção muda. */
class EqGraph::BandPanel final : public juce::Component
{
public:
    BandPanel (EqGraph& o) : owner (o)
    {
        title.setFont (monoFont (12.0f, 0.0f, true));
        title.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (title);
        hint.setText (utf8 ("Click the curve to add a band \xc2\xb7 drag points \xc2\xb7 right-click a point for its options"),
                      juce::dontSendNotification);
        hint.setJustificationType (juce::Justification::centred);
        hint.setFont (monoFont (11.0f));
        hint.setColour (juce::Label::textColourId, Colours::inkSoft);
        addAndMakeVisible (hint);

        type.addItemList (eqTypeNames(), 1);
        stereo.addItemList (eqStereoNames(), 1);
        for (int db : eqSlopeDb)
            slope.addItem (juce::String (db) + " dB/oct", slope.getNumItems() + 1);
        type.setTooltip (utf8 ("Band shape"));
        slope.setTooltip (utf8 ("Slope (cuts, band pass; shelves use 6 or 12 dB/oct)"));
        stereo.setTooltip (utf8 ("Where the band acts: both channels, mid, side, left or right"));
        for (auto* c : { &type, &slope, &stereo })
            addChildComponent (c);

        remove.setButtonText (utf8 ("Remove"));
        remove.setTooltip (utf8 ("Removes this band (Delete key)"));
        remove.onClick = [this] { owner.removeBand (owner.selected); };
        addChildComponent (remove);

        const char* names[] = { "FREQ", "GAIN", "Q", "DYN", "THRESH" };
        for (int i = 0; i < numKnobs; ++i)
        {
            setupKnob (knobs[(size_t) i], labels[(size_t) i], names[i]);
            knobs[(size_t) i].setVisible (false);
            labels[(size_t) i].setVisible (false);
        }
        knobs[3].setTooltip (utf8 ("Dynamic range: how far the gain moves when the band gets louder than the threshold (0 = static band)"));
        knobs[4].setTooltip (utf8 ("Threshold of the dynamic band"));

        setupKnob (output, outputLabel, "OUTPUT");
        outputAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            owner.state, owner.prefix + ParamIDs::eqOutput, output);
        output.setDoubleClickReturnValue (true, 0.0);
    }

    void setBand (int band)
    {
        for (auto& a : sliderAttachments) a.reset();
        for (auto& a : comboAttachments) a.reset();
        current = band;
        const bool show = band >= 0;
        hint.setVisible (! show);
        title.setVisible (show);
        for (auto* c : std::initializer_list<juce::Component*> { &type, &slope, &stereo, &remove })
            c->setVisible (show);
        for (int i = 0; i < numKnobs; ++i)
        {
            knobs[(size_t) i].setVisible (show);
            labels[(size_t) i].setVisible (show);
        }
        if (! show)
            return;

        title.setText ("BAND " + juce::String (band + 1), juce::dontSendNotification);
        title.setColour (juce::Label::textColourId, Colours::ink);
        repaint();
        const F fields[] = { F::freq, F::gain, F::q, F::dynRange, F::dynThreshold };
        for (int i = 0; i < numKnobs; ++i)
        {
            const auto id = owner.pid (band, fields[i]);
            sliderAttachments[(size_t) i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (owner.state, id, knobs[(size_t) i]);
            if (auto* prm = owner.p (id))
                knobs[(size_t) i].setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
        }
        comboAttachments[0] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (owner.state, owner.pid (band, F::type), type);
        comboAttachments[1] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (owner.state, owner.pid (band, F::slope), slope);
        comboAttachments[2] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (owner.state, owner.pid (band, F::stereo), stereo);
        refresh();
    }

    /** Liga/desliga os controles que não fazem sentido no formato atual. */
    void refresh()
    {
        if (current < 0)
            return;
        const int t = juce::roundToInt (owner.raw (owner.pid (current, F::type)));
        const bool g = hasGain (t);
        knobs[1].setEnabled (g);
        knobs[3].setEnabled (g);
        knobs[4].setEnabled (g && std::abs (owner.raw (owner.pid (current, F::dynRange))) > 0.05f);
        slope.setEnabled (usesSlope (t));
        knobs[2].setEnabled ((EqType) t != EqType::tiltShelf);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (6, 4);
        auto out = r.removeFromRight (70);
        outputLabel.setBounds (out.removeFromTop (16));
        output.setBounds (out.reduced (2, 0));
        r.removeFromRight (6);

        hint.setBounds (r);
        auto top = r.removeFromTop (24);
        top.removeFromLeft (16);
        title.setBounds (top.removeFromLeft (70));
        remove.setBounds (top.removeFromRight (70));
        top.removeFromRight (6);
        const int w = juce::jmax (60, (top.getWidth() - 12) / 3);
        type.setBounds (top.removeFromLeft (w));
        top.removeFromLeft (6);
        slope.setBounds (top.removeFromLeft (w));
        top.removeFromLeft (6);
        stereo.setBounds (top.removeFromLeft (w));

        r.removeFromTop (2);
        const int kw = r.getWidth() / numKnobs;
        for (int i = 0; i < numKnobs; ++i)
        {
            auto cell = r.removeFromLeft (kw);
            auto row = cell.removeFromLeft (cell.getWidth());
            labels[(size_t) i].setBounds (row.removeFromLeft (row.getWidth() / 3));
            knobs[(size_t) i].setBounds (row);
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (Colours::ink.withAlpha (0.05f));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        g.setColour (Colours::ink.withAlpha (0.28f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);
        g.drawVerticalLine (getWidth() - 79, 6.0f, (float) getHeight() - 6.0f);
        if (current >= 0)   // cor da banda selecionada
        {
            g.setColour (bandColours[current]);
            g.fillEllipse (10.0f, 11.0f, 10.0f, 10.0f);
            g.setColour (Colours::ink);
            g.drawEllipse (10.0f, 11.0f, 10.0f, 10.0f, 1.2f);
        }
    }

private:
    static constexpr int numKnobs = 5;

    void setupKnob (juce::Slider& k, juce::Label& l, const juce::String& name)
    {
        k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 66, 14);
        k.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        k.setColour (juce::Slider::textBoxTextColourId, Colours::ink);
        k.setScrollWheelEnabled (false);
        k.setPopupMenuEnabled (true);
        l.setText (name, juce::dontSendNotification);
        l.setFont (monoFont (9.7f, 0.0f, true));
        l.setJustificationType (juce::Justification::centred);
        l.setColour (juce::Label::textColourId, Colours::inkSoft);
        addAndMakeVisible (k);
        addAndMakeVisible (l);
    }

    EqGraph& owner;
    int current = -1;
    juce::Label title, hint;
    juce::ComboBox type, slope, stereo;
    juce::TextButton remove;
    std::array<juce::Slider, numKnobs> knobs;
    std::array<juce::Label, numKnobs> labels;
    juce::Slider output;
    juce::Label outputLabel;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, numKnobs> sliderAttachments;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>, 3> comboAttachments;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outputAttachment;
};

//==============================================================================
void EqGraph::Spectrum::update (const dsp::EqAnalyzerTap& tap)
{
    std::fill (data.begin(), data.end(), 0.0f);
    tap.read (data.data(), size);
    window.multiplyWithWindowingTable (data.data(), (size_t) size);
    fft.performFrequencyOnlyForwardTransform (data.data(), true);
    const float norm = 4.0f / (float) size;   // seno de amplitude 1 ≈ 0 dB (janela de Hann)
    for (size_t i = 0; i < db.size(); ++i)
    {
        const float v = juce::Decibels::gainToDecibels (data[i] * norm, -120.0f);
        db[i] = v > db[i] ? v : db[i] - 1.2f;   // sobe na hora, cai devagar
        db[i] = juce::jmax (db[i], v);
    }
}

float EqGraph::Spectrum::levelAt (float hzLo, float hzHi, double sampleRate) const
{
    const float binHz = (float) sampleRate / (float) size;
    const int lastBin = (int) db.size() - 1;
    const float lo = hzLo / binHz, hi = hzHi / binHz;
    if (hi - lo < 1.0f)
    {
        // poucas bins por pixel: interpola
        const float c = juce::jlimit (0.0f, (float) lastBin, 0.5f * (lo + hi));
        const int i = juce::jmin (lastBin - 1, (int) c);
        const float f = c - (float) i;
        return db[(size_t) i] + f * (db[(size_t) i + 1] - db[(size_t) i]);
    }
    float m = -120.0f;
    for (int i = juce::jlimit (0, lastBin, (int) lo); i <= juce::jlimit (0, lastBin, (int) hi); ++i)
        m = juce::jmax (m, db[(size_t) i]);
    return m;
}

//==============================================================================
EqGraph::EqGraph (juce::AudioProcessorValueTreeState& s, const juce::String& layerPrefix, const dsp::EqFx* liveEq)
    : state (s), prefix (layerPrefix), live (liveEq)
{
    panel = std::make_unique<BandPanel> (*this);
    addAndMakeVisible (*panel);
    setWantsKeyboardFocus (true);
    last = readSettings();
    if (live != nullptr)
        lastTapPos = live->getPostTap().getWritePosition();
    startTimerHz (30);
}

EqGraph::~EqGraph() { stopTimer(); }

void EqGraph::setAccent (juce::Colour c)
{
    accent = c;
    repaint();
}

juce::String EqGraph::pid (int band, int field) const { return prefix + EqBandParam::id (band, (F) field); }

void EqGraph::setParam (const juce::String& id, float value)
{
    if (auto* param = p (id))
        param->setValueNotifyingHost (param->convertTo0to1 (value));
}

void EqGraph::setParamGesture (const juce::String& id, float value)
{
    if (auto* param = p (id))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (value));
        param->endChangeGesture();
    }
}

EqSettings EqGraph::readSettings() const
{
    EqSettings s;
    s.eqOn = raw (prefix + ParamIDs::eqOn) > 0.5f;
    s.eqOutputDb = raw (prefix + ParamIDs::eqOutput);
    for (int b = 0; b < eqNumBands; ++b)
    {
        auto& e = s.eq[(size_t) b];
        e.on = raw (pid (b, F::on)) > 0.5f;
        e.type = juce::roundToInt (raw (pid (b, F::type)));
        e.freq = raw (pid (b, F::freq));
        e.gainDb = raw (pid (b, F::gain));
        e.q = raw (pid (b, F::q));
        e.slope = juce::roundToInt (raw (pid (b, F::slope)));
        e.stereo = juce::roundToInt (raw (pid (b, F::stereo)));
        e.dynRangeDb = raw (pid (b, F::dynRange));
        e.dynThresholdDb = raw (pid (b, F::dynThreshold));
    }
    return s;
}

void EqGraph::refreshNow()
{
    last = readSettings();
    if (selected >= 0 && ! last.eq[(size_t) selected].on)
        selectBand (-1);
    panel->refresh();
    repaint();
}

void EqGraph::timerCallback()
{
    const auto s = readSettings();
    bool changed = s.eqOn != last.eqOn || s.eqOutputDb != last.eqOutputDb;
    for (size_t i = 0; i < s.eq.size() && ! changed; ++i)
    {
        const auto &a = s.eq[i], &b = last.eq[i];
        changed = a.on != b.on || a.type != b.type || a.freq != b.freq || a.gainDb != b.gainDb || a.q != b.q || a.slope != b.slope
               || a.stereo != b.stereo || a.dynRangeDb != b.dynRangeDb || a.dynThresholdDb != b.dynThresholdDb;
    }
    if (changed)
    {
        last = s;
        if (selected >= 0 && ! last.eq[(size_t) selected].on)
            selectBand (-1);
        panel->refresh();
    }

    // analisador e ação dinâmica: só quando chega áudio novo
    bool audio = false;
    if (live != nullptr)
        if (const auto pos = live->getPostTap().getWritePosition(); pos != lastTapPos)
        {
            lastTapPos = pos;
            pre.update (live->getPreTap());
            post.update (live->getPostTap());
            audio = true;
        }

    if (changed || audio)
        repaint();
}

//==============================================================================
juce::Rectangle<float> EqGraph::plotArea() const
{
    auto r = getLocalBounds().toFloat().withTrimmedBottom ((float) panelH + 4.0f);
    return r.withTrimmedLeft (32.0f).withTrimmedRight (30.0f).withTrimmedTop (20.0f).withTrimmedBottom (28.0f);
}

juce::Rectangle<float> EqGraph::pianoArea() const
{
    const auto a = plotArea();
    return { a.getX(), a.getBottom() + 1.0f, a.getWidth(), 12.0f };
}

juce::Rectangle<float> EqGraph::rangeButtonArea() const
{
    return { (float) getWidth() - 62.0f, 2.0f, 58.0f, 16.0f };
}

double EqGraph::displayRate() const
{
    return live != nullptr && live->getSampleRate() > 1000.0 ? live->getSampleRate() : 48000.0;
}

float EqGraph::xForFreq (float hz) const
{
    const auto a = plotArea();
    return a.getX() + a.getWidth() * std::log (juce::jlimit (minHz, maxHz, hz) / minHz) / std::log (maxHz / minHz);
}

float EqGraph::freqForX (float x) const
{
    const auto a = plotArea();
    return minHz * std::pow (maxHz / minHz, juce::jlimit (0.0f, 1.0f, (x - a.getX()) / a.getWidth()));
}

float EqGraph::yForDb (float db) const
{
    const auto a = plotArea();
    return a.getCentreY() - (db / rangeDb) * a.getHeight() * 0.5f;
}

float EqGraph::dbForY (float y) const
{
    const auto a = plotArea();
    return juce::jlimit (-30.0f, 30.0f, (a.getCentreY() - y) / (a.getHeight() * 0.5f) * rangeDb);
}

float EqGraph::curveDbAt (float hz) const
{
    return dsp::EqFx::responseDb (last, displayRate(), hz);
}

juce::Point<float> EqGraph::handlePos (int band) const
{
    const auto& b = last.eq[(size_t) band];
    const float x = xForFreq (b.freq);
    if ((EqType) b.type == EqType::tiltShelf)
        return { x, yForDb (b.gainDb * 0.5f) };
    if (hasGain (b.type))
        return { x, yForDb (b.gainDb) };
    return { x, yForDb (0.0f) };   // cortes, notch e band pass: na linha de 0 dB (vertical = Q)
}

int EqGraph::bandAt (juce::Point<float> pt) const
{
    int best = -1;
    float bestD = 11.0f;
    for (int i = 0; i < eqNumBands; ++i)
        if (last.eq[(size_t) i].on)
            if (const float d = handlePos (i).getDistanceFrom (pt); d < bestD)
            {
                bestD = d;
                best = i;
            }
    return best;
}

//==============================================================================
int EqGraph::addBandAt (float hz, float gainDb)
{
    for (int b = 0; b < eqNumBands; ++b)
        if (raw (pid (b, F::on)) < 0.5f)
        {
            hz = juce::jlimit (minHz, maxHz, hz);
            const auto type = hz < 30.0f ? EqType::lowCut : (hz > 16000.0f ? EqType::highCut : EqType::bell);
            setParamGesture (pid (b, F::type), (float) (int) type);
            setParamGesture (pid (b, F::freq), hz);
            setParamGesture (pid (b, F::gain), type == EqType::bell ? juce::jlimit (-30.0f, 30.0f, gainDb) : 0.0f);
            setParamGesture (pid (b, F::q), 1.0f);
            setParamGesture (pid (b, F::slope), (EqType) type == EqType::bell ? 1.0f : 3.0f);   // cortes nascem com 24 dB/oct
            setParamGesture (pid (b, F::stereo), 0.0f);
            setParamGesture (pid (b, F::dynRange), 0.0f);
            setParamGesture (pid (b, F::dynThreshold), -30.0f);
            setParamGesture (pid (b, F::on), 1.0f);
            if (raw (prefix + ParamIDs::eqOn) < 0.5f)
                setParamGesture (prefix + ParamIDs::eqOn, 1.0f);   // criar banda liga o EQ
            last = readSettings();
            selectBand (b);
            repaint();
            return b;
        }
    return -1;
}

void EqGraph::removeBand (int band)
{
    if (band < 0 || band >= eqNumBands)
        return;
    setParamGesture (pid (band, F::on), 0.0f);
    last = readSettings();
    if (selected == band)
        selectBand (-1);
    hover = -1;
    repaint();
}

void EqGraph::selectBand (int band)
{
    if (band == selected)
        return;
    selected = band;
    panel->setBand (band);
    repaint();
}

void EqGraph::showBandMenu (int band)
{
    const auto& b = last.eq[(size_t) band];
    juce::PopupMenu menu, types, slopes, placement;
    for (int i = 0; i < eqTypeNames().size(); ++i)
        types.addItem (100 + i, eqTypeNames()[i], true, b.type == i);
    for (int i = 0; i < eqNumSlopes; ++i)
        slopes.addItem (200 + i, juce::String (eqSlopeDb[i]) + " dB/oct", usesSlope (b.type), b.slope == i);
    for (int i = 0; i < eqStereoNames().size(); ++i)
        placement.addItem (300 + i, eqStereoNames()[i], true, b.stereo == i);
    menu.addSectionHeader ("BAND " + juce::String (band + 1));
    menu.addSubMenu (utf8 ("Shape"), types);
    menu.addSubMenu (utf8 ("Slope"), slopes, usesSlope (b.type));
    menu.addSubMenu (utf8 ("Stereo placement"), placement);
    menu.addItem (400, utf8 ("Dynamic"), hasGain (b.type), std::abs (b.dynRangeDb) > 0.05f);
    menu.addItem (401, utf8 ("Reset gain to 0 dB"), hasGain (b.type));
    menu.addSeparator();
    menu.addItem (500, utf8 ("Remove band"));

    juce::Component::SafePointer<EqGraph> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, band] (int r)
    {
        if (safe == nullptr || r == 0)
            return;
        auto& g = *safe;
        if (r >= 100 && r < 200)      g.setParamGesture (g.pid (band, F::type), (float) (r - 100));
        else if (r >= 200 && r < 300) g.setParamGesture (g.pid (band, F::slope), (float) (r - 200));
        else if (r >= 300 && r < 400) g.setParamGesture (g.pid (band, F::stereo), (float) (r - 300));
        else if (r == 400)
        {
            // liga com -6 dB de faixa (compressão da banda) e limiar um pouco abaixo do sinal; desliga = 0
            const bool isDyn = std::abs (g.raw (g.pid (band, F::dynRange))) > 0.05f;
            g.setParamGesture (g.pid (band, F::dynRange), isDyn ? 0.0f : -6.0f);
        }
        else if (r == 401) g.setParamGesture (g.pid (band, F::gain), 0.0f);
        else if (r == 500) g.removeBand (band);
        g.last = g.readSettings();
        g.panel->refresh();
        g.repaint();
    });
}

//==============================================================================
void EqGraph::mouseMove (const juce::MouseEvent& e)
{
    mousePos = e.position;
    const int h = bandAt (e.position);
    bool g = false;
    if (h < 0 && plotArea().contains (e.position))
    {
        const float hz = freqForX (e.position.x);
        const float y = yForDb (juce::jlimit (-rangeDb, rangeDb, curveDbAt (hz)));
        g = std::abs (y - e.position.y) < 9.0f;
        ghostPos = { e.position.x, y };
    }
    hover = h;
    ghost = g;
    setMouseCursor (h >= 0 ? juce::MouseCursor::DraggingHandCursor : (g ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor));
    repaint();
}

void EqGraph::mouseExit (const juce::MouseEvent&)
{
    hover = -1;
    ghost = false;
    mousePos = { -1.0f, -1.0f };
    repaint();
}

void EqGraph::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    dragging = -1;

    if (rangeButtonArea().contains (e.position))
    {
        const float steps[] = { 6.0f, 12.0f, 18.0f, 30.0f };
        int i = 0;
        while (i < 3 && steps[i] != rangeDb) ++i;
        rangeDb = steps[(i + 1) % 4];
        repaint();
        return;
    }

    int band = bandAt (e.position);
    if (band >= 0 && e.mods.isPopupMenu())
    {
        selectBand (band);
        showBandMenu (band);
        return;
    }
    if (band >= 0 && e.mods.isAltDown())
    {
        removeBand (band);
        return;
    }
    if (band < 0 && ghost && ! e.mods.isPopupMenu())
    {
        band = addBandAt (freqForX (e.position.x), 0.0f);   // clique na curva cria a banda e já arrasta
        ghost = false;
    }
    if (band < 0)
    {
        if (! e.mods.isPopupMenu())
            selectBand (-1);
        return;
    }

    selectBand (band);
    dragging = band;
    dragStart = e.position;
    dragStartQ = last.eq[(size_t) band].q;
    for (const auto f : { F::freq, F::gain, F::q })
        p (pid (band, f))->beginChangeGesture();
}

void EqGraph::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0)
        return;
    const auto& b = last.eq[(size_t) dragging];
    auto pos = e.position;
    if (e.mods.isShiftDown())   // ajuste fino: 1/5 do movimento
        pos = dragStart + (pos - dragStart) * 0.2f;

    setParam (pid (dragging, F::freq), freqForX (pos.x));
    if (hasGain (b.type))
        setParam (pid (dragging, F::gain), (EqType) b.type == EqType::tiltShelf ? juce::jlimit (-30.0f, 30.0f, dbForY (pos.y) * 2.0f) : dbForY (pos.y));
    else
        setParam (pid (dragging, F::q), juce::jlimit (0.025f, 40.0f, dragStartQ * std::pow (2.0f, (dragStart.y - pos.y) / 40.0f)));
    last = readSettings();
    mousePos = e.position;
    repaint();
}

void EqGraph::mouseUp (const juce::MouseEvent&)
{
    if (dragging < 0)
        return;
    for (const auto f : { F::freq, F::gain, F::q })
        p (pid (dragging, f))->endChangeGesture();
    dragging = -1;
}

void EqGraph::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const int i = bandAt (e.position); i >= 0)
    {
        if (hasGain (last.eq[(size_t) i].type))
            setParamGesture (pid (i, F::gain), 0.0f);
    }
    else if (plotArea().contains (e.position) && ! ghost)
        addBandAt (freqForX (e.position.x), dbForY (e.position.y));
    last = readSettings();
    repaint();
}

void EqGraph::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int i = bandAt (e.position);
    if (i < 0)
    {
        Component::mouseWheelMove (e, w);   // fora dos pontos: a roda rola o rack
        return;
    }
    const float delta = (std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        if (hasGain (last.eq[(size_t) i].type))
            setParamGesture (pid (i, F::dynRange), juce::jlimit (-30.0f, 30.0f, last.eq[(size_t) i].dynRangeDb + delta * 12.0f));
    }
    else
        setParamGesture (pid (i, F::q), juce::jlimit (0.025f, 40.0f, last.eq[(size_t) i].q * std::pow (1.15f, delta * 8.0f)));
    selectBand (i);
    last = readSettings();
    panel->refresh();
    repaint();
}

bool EqGraph::keyPressed (const juce::KeyPress& k)
{
    if (selected >= 0 && (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey))
    {
        removeBand (selected);
        return true;
    }
    return false;
}

//==============================================================================
void EqGraph::resized()
{
    panel->setBounds (getLocalBounds().removeFromBottom (panelH));
}

void EqGraph::paint (juce::Graphics& g)
{
    const auto a = plotArea();
    const bool on = last.eqOn;
    const double sr = displayRate();

    g.setColour (Colours::display);
    g.fillRoundedRectangle (getLocalBounds().withTrimmedBottom (panelH + 2).toFloat(), 6.0f);

    // grade: frequências e dB
    g.setFont (monoFont (9.7f));
    for (float hz : { 20.0f, 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f, 20000.0f })
    {
        const float x = xForFreq (hz);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.drawText (hz >= 1000.0f ? juce::String (hz / 1000.0f, 0) + "k" : juce::String ((int) hz),
                    juce::Rectangle<float> (x - 20.0f, pianoArea().getBottom() + 1.0f, 40.0f, 13.0f), juce::Justification::centred);
    }
    const float stepDb = rangeDb <= 6.0f ? 2.0f : (rangeDb <= 12.0f ? 4.0f : (rangeDb <= 18.0f ? 6.0f : 10.0f));
    for (float db = -rangeDb; db <= rangeDb + 0.01f; db += stepDb)
    {
        const float y = yForDb (db);
        g.setColour (juce::Colours::white.withAlpha (std::abs (db) < 0.01f ? 0.18f : 0.06f));
        g.drawHorizontalLine ((int) y, a.getX(), a.getRight());
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), juce::Rectangle<float> (0.0f, y - 7.0f, 28.0f, 14.0f),
                    juce::Justification::centredRight);
    }
    // escala do analisador (direita)
    for (float db = -24.0f; db >= anaBottomDb + 1.0f; db -= 24.0f)
    {
        const float y = a.getY() + a.getHeight() * (anaTopDb - db) / (anaTopDb - anaBottomDb);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (a.getRight() + 3.0f, y - 7.0f, 26.0f, 14.0f), juce::Justification::centredLeft);
    }

    // botão da escala (±dB)
    {
        const auto rb = rangeButtonArea();
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRoundedRectangle (rb, 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.drawText (utf8 ("\xc2\xb1") + juce::String ((int) rangeDb) + " dB", rb, juce::Justification::centred);
    }

    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (a.toNearestInt());

    // analisador: antes (sombra) e depois (linha)
    if (live != nullptr && on)
    {
        juce::Path preFill, postLine;
        const auto anaY = [&a] (float db) { return a.getY() + a.getHeight() * (anaTopDb - db) / (anaTopDb - anaBottomDb); };
        // um ponto a cada 2 px; +3 dB/oitava a partir de 1 kHz (piano fica "plano" na tela, como nos analisadores de
        // estúdio) e média de 5 pontos vizinhos para a linha não ficar serrilhada
        const int count = (int) (a.getWidth() / 2.0f) + 1;
        std::vector<float> lvPre ((size_t) count), lvPost ((size_t) count);
        for (int k = 0; k < count; ++k)
        {
            const float x = a.getX() + 2.0f * (float) k;
            const float f0 = freqForX (x - 1.0f), f1 = freqForX (x + 1.0f);
            const float tilt = 3.0f * std::log2 (juce::jmax (1.0f, 0.5f * (f0 + f1)) / 1000.0f);
            lvPre[(size_t) k] = pre.levelAt (f0, f1, sr) + tilt;
            lvPost[(size_t) k] = post.levelAt (f0, f1, sr) + tilt;
        }
        auto smooth = [count] (const std::vector<float>& v, int k)
        {
            float sum = 0.0f;
            int used = 0;
            for (int j = juce::jmax (0, k - 2); j <= juce::jmin (count - 1, k + 2); ++j, ++used)
                sum += v[(size_t) j];
            return sum / (float) used;
        };
        for (int k = 0; k < count; ++k)
        {
            const float x = a.getX() + 2.0f * (float) k;
            const float yPre = juce::jmin (a.getBottom(), anaY (smooth (lvPre, k)));
            const float yPost = juce::jmin (a.getBottom(), anaY (smooth (lvPost, k)));
            if (k == 0) { preFill.startNewSubPath (x, a.getBottom()); postLine.startNewSubPath (x, yPost); }
            else postLine.lineTo (x, yPost);
            preFill.lineTo (x, yPre);
        }
        preFill.lineTo (a.getRight(), a.getBottom());
        preFill.closeSubPath();
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillPath (preFill);
        g.setColour (accent.withAlpha (0.35f));
        g.strokePath (postLine, juce::PathStrokeType (1.0f));
    }

    // bandas: desenhos pré-calculados para a resposta
    std::array<dsp::EqBandDesign, eqNumBands> designs;
    for (int i = 0; i < eqNumBands; ++i)
        if (const auto& b = last.eq[(size_t) i]; b.on)
            designs[(size_t) i] = dsp::EqBandDesign::make (b.type, b.slope, sr, b.freq, b.gainDb, b.q);
    auto bandDb = [&] (int i, float hz)
    {
        const double w = juce::MathConstants<double>::twoPi * juce::jlimit (1.0, sr * 0.499, (double) hz) / sr;
        return (float) (20.0 * std::log10 (juce::jmax (1.0e-9, designs[(size_t) i].magnitude (w))));
    };

    const int steps = juce::jmax (96, (int) a.getWidth() / 2);
    auto xAt = [&] (int i) { return a.getX() + a.getWidth() * (float) i / (float) steps; };

    // forma individual da banda selecionada / sob o mouse (e a área dinâmica)
    for (int i : { selected, hover })
        if (i >= 0 && last.eq[(size_t) i].on)
        {
            const auto& b = last.eq[(size_t) i];
            juce::Path shape;
            shape.startNewSubPath (a.getX(), yForDb (0.0f));
            for (int s = 0; s <= steps; ++s)
                shape.lineTo (xAt (s), yForDb (juce::jlimit (-60.0f, 60.0f, bandDb (i, freqForX (xAt (s))))));
            shape.lineTo (a.getRight(), yForDb (0.0f));
            shape.closeSubPath();
            g.setColour (bandColours[i].withAlpha (on ? 0.16f : 0.06f));
            g.fillPath (shape);

            if (b.isDynamic())
            {
                // faixa dinâmica: contorno do ganho no extremo e posição atual
                for (const float extra : { b.dynRangeDb, live != nullptr ? live->getDynamicGainDb (i) : 0.0f })
                {
                    if (std::abs (extra) < 0.05f)
                        continue;
                    juce::Path dyn;
                    for (int s = 0; s <= steps; ++s)
                    {
                        const float y = yForDb (juce::jlimit (-60.0f, 60.0f, dsp::EqFx::bandResponseDb (b, sr, freqForX (xAt (s)), extra)));
                        if (s == 0) dyn.startNewSubPath (xAt (s), y); else dyn.lineTo (xAt (s), y);
                    }
                    g.setColour (bandColours[i].withAlpha (extra == b.dynRangeDb ? 0.4f : 0.9f));
                    if (extra == b.dynRangeDb)
                    {
                        juce::Path dashed;
                        const float dashes[] = { 4.0f, 3.0f };
                        juce::PathStrokeType (1.0f).createDashedStroke (dashed, dyn, dashes, 2);
                        g.fillPath (dashed);
                    }
                    else
                        g.strokePath (dyn, juce::PathStrokeType (1.2f));
                }
            }
        }

    // curva total (com a ação dinâmica ao vivo)
    juce::Path curve, fill;
    for (int s = 0; s <= steps; ++s)
    {
        const float x = xAt (s), hz = freqForX (x);
        float db = last.eqOutputDb;
        for (int i = 0; i < eqNumBands; ++i)
            if (const auto& b = last.eq[(size_t) i]; b.on)
            {
                const float dyn = (live != nullptr && b.isDynamic()) ? live->getDynamicGainDb (i) : 0.0f;
                db += std::abs (dyn) > 0.05f ? dsp::EqFx::bandResponseDb (b, sr, hz, dyn) : bandDb (i, hz);
            }
        const float y = yForDb (juce::jlimit (-60.0f, 60.0f, db));
        if (s == 0) { curve.startNewSubPath (x, y); fill.startNewSubPath (x, yForDb (0.0f)); }
        else        curve.lineTo (x, y);
        fill.lineTo (x, y);
    }
    fill.lineTo (a.getRight(), yForDb (0.0f));
    fill.closeSubPath();
    g.setColour (accent.withAlpha (on ? 0.12f : 0.04f));
    g.fillPath (fill);
    g.setColour (on ? accent : juce::Colours::white.withAlpha (0.3f));
    g.strokePath (curve, juce::PathStrokeType (2.2f));

    // ponto fantasma: clique para criar banda
    if (ghost && dragging < 0)
    {
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.drawEllipse (juce::Rectangle<float> (14.0f, 14.0f).withCentre (ghostPos), 1.5f);
        g.drawText ("+", juce::Rectangle<float> (14.0f, 14.0f).withCentre (ghostPos), juce::Justification::centred);
    }

    // pontos das bandas
    for (int i = 0; i < eqNumBands; ++i)
        if (const auto& b = last.eq[(size_t) i]; b.on)
        {
            const auto c = handlePos (i);
            const bool big = i == hover || i == dragging || i == selected;
            const float r = big ? 9.0f : 7.5f;
            const auto col = bandColours[i].withAlpha (on ? 1.0f : 0.45f);
            if (i == selected)
            {
                g.setColour (col.withAlpha (0.3f));
                g.fillEllipse (juce::Rectangle<float> (r * 3.2f, r * 3.2f).withCentre (c));
            }
            if (b.isDynamic())
            {
                g.setColour (col);
                g.drawEllipse (juce::Rectangle<float> (r * 2.0f + 6.0f, r * 2.0f + 6.0f).withCentre (c), 1.2f);
            }
            g.setColour (col);
            g.fillEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
            g.setColour (juce::Colour (0xff120a12));
            g.setFont (monoFont (9.7f, 0.0f, true));
            g.drawText (juce::String (i + 1), juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c), juce::Justification::centred);
            if (const juce::String st = stereoLetter (b.stereo); st.isNotEmpty())
            {
                g.setColour (col);
                g.setFont (monoFont (8.7f, 0.0f, true));
                g.drawText (st, juce::Rectangle<float> (14.0f, 11.0f).withCentre (c.translated (0.0f, r + 8.0f)), juce::Justification::centred);
            }
        }

    if (! on)
    {
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.setFont (monoFont (12.0f));
        g.drawText (utf8 ("EQ OFF - turn it on with the lamp above, or click the curve"), a.withHeight (24.0f), juce::Justification::centredTop);
    }

    g.restoreState();   // fim do recorte do gráfico
    g.saveState();

    // teclado de piano alinhado às frequências (A0..C8); a nota da banda em foco acende
    {
        const auto pa = pianoArea();
        g.setColour (juce::Colour (0xffd8cfc4).withAlpha (0.85f));
        g.fillRect (juce::Rectangle<float> (xForFreq (27.5f), pa.getY(), xForFreq (4186.0f) - xForFreq (27.5f), pa.getHeight()));
        const int focus = dragging >= 0 ? dragging : (hover >= 0 ? hover : selected);
        const int focusNote = focus >= 0 ? juce::roundToInt (69.0f + 12.0f * std::log2 (last.eq[(size_t) focus].freq / 440.0f)) : -1;
        for (int n = 21; n <= 108; ++n)
        {
            const float f0 = 440.0f * std::pow (2.0f, ((float) n - 69.5f) / 12.0f), f1 = f0 * std::pow (2.0f, 1.0f / 12.0f);
            const float x0 = xForFreq (f0), x1 = xForFreq (f1);
            const int pc = n % 12;
            const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
            if (n == focusNote)
            {
                g.setColour (bandColours[focus]);
                g.fillRect (juce::Rectangle<float> (x0, pa.getY(), x1 - x0, pa.getHeight()));
            }
            else if (black)
            {
                g.setColour (juce::Colour (0xff1a1014));
                g.fillRect (juce::Rectangle<float> (x0, pa.getY(), x1 - x0, pa.getHeight() * 0.62f));
            }
            if (pc == 0 || pc == 5)   // divisões B|C e E|F
            {
                g.setColour (juce::Colour (0xff1a1014).withAlpha (0.6f));
                g.drawVerticalLine ((int) x0, pa.getY(), pa.getBottom());
            }
        }
    }

    // leitura: banda em foco (direita) e posição do mouse (esquerda)
    g.setFont (monoFont (10.6f));
    if (const int i = dragging >= 0 ? dragging : (hover >= 0 ? hover : selected); i >= 0)
    {
        const auto& b = last.eq[(size_t) i];
        juce::String t = eqTypeNames()[b.type] + "  " + hzText (b.freq);
        if (hasGain (b.type))
            t << "  " << (b.gainDb > 0 ? "+" : "") << juce::String (b.gainDb, 1) << " dB";
        if ((EqType) b.type != EqType::tiltShelf)
            t << "  Q " << juce::String (b.q, 2);
        if (usesSlope (b.type))
            t << "  " << eqSlopeDb[juce::jlimit (0, eqNumSlopes - 1, b.slope)] << " dB/oct";
        if (b.isDynamic())
            t << "  DYN " << (b.dynRangeDb > 0 ? "+" : "") << juce::String (b.dynRangeDb, 1);
        g.setColour (bandColours[i]);
        g.drawText (t, juce::Rectangle<float> (a.getX() + 150.0f, 2.0f, (float) getWidth() - a.getX() - 220.0f, 16.0f), juce::Justification::centredRight);
    }
    if (plotArea().contains (mousePos))
    {
        const float hz = freqForX (mousePos.x);
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.drawText (hzText (hz) + "  " + noteText (hz), juce::Rectangle<float> (a.getX(), 2.0f, 150.0f, 16.0f), juce::Justification::centredLeft);
    }
}

} // namespace voc::ui
