#include "VintageTheme.h"
#include "VOCBinaryData.h"
#include <cmath>

namespace voc::ui
{
namespace
{
    struct Typefaces
    {
        juce::Typeface::Ptr mono, monoMedium, display;
        Typefaces()
        {
            mono       = juce::Typeface::createSystemTypefaceFor (VOCBinary::DMMonoRegular_ttf, (size_t) VOCBinary::DMMonoRegular_ttfSize);
            monoMedium = juce::Typeface::createSystemTypefaceFor (VOCBinary::DMMonoMedium_ttf, (size_t) VOCBinary::DMMonoMedium_ttfSize);
            display    = juce::Typeface::createSystemTypefaceFor (VOCBinary::ArchivoBlackRegular_ttf, (size_t) VOCBinary::ArchivoBlackRegular_ttfSize);
        }
    };

    const Typefaces& typefaces()
    {
        static const Typefaces t;
        return t;
    }

    juce::Font makeFont (juce::Typeface::Ptr tf, float sizePx, float spacingPx)
    {
        auto opts = juce::FontOptions (tf).withPointHeight (sizePx);
        if (spacingPx != 0.0f)
            opts = opts.withKerningFactor (spacingPx / sizePx);
        return juce::Font (opts);
    }

    juce::Point<float> polar (float deg, float r)
    {
        const auto a = juce::degreesToRadians (deg);
        return { r * std::sin (a), -r * std::cos (a) };
    }

    /** Borda serrilhada do knob (coordenadas do mockup: -50..50). */
    const juce::Path& knurledPath()
    {
        static const juce::Path path = []
        {
            juce::Path p;
            p.startNewSubPath (polar (-15.0f, 40.0f));
            for (int i = 0; i < 12; ++i)
                p.quadraticTo (polar ((float) i * 30.0f, 54.0f), polar ((float) i * 30.0f + 15.0f, 40.0f));
            p.closeSubPath();
            return p;
        }();
        return path;
    }
}

juce::Font monoFont (float sizePx, float letterSpacingPx, bool medium)
{
    return makeFont (medium ? typefaces().monoMedium : typefaces().mono, sizePx, letterSpacingPx);
}

juce::Font displayFont (float sizePx, float letterSpacingPx)
{
    return makeFont (typefaces().display, sizePx, letterSpacingPx);
}

//==============================================================================
void drawVintageKnob (juce::Graphics& g, juce::Rectangle<float> area, float angle, juce::Colour pointer, bool redDot)
{
    const auto c = area.getCentre();
    const float k = area.getWidth() / 100.0f;
    const auto spin = juce::AffineTransform::rotation (angle).scaled (k).translated (c);

    auto body = knurledPath();
    body.applyTransform (spin);

    // sombra projetada (drop-shadow 2px 5px 3px)
    juce::DropShadow (juce::Colour (40, 20, 5).withAlpha (0.55f), 6, { 2, 5 }).drawForPath (g, body);

    g.setColour (juce::Colour (0xff1f1b18));
    g.fillPath (body);
    g.setColour (juce::Colour (0xff3b342e));
    g.strokePath (body, juce::PathStrokeType (2.0f * k));

    const float r = 29.0f * k;
    g.setColour (juce::Colour (0xff2c2723));
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    g.setColour (juce::Colour (0xff0f0d0b));
    g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 2.0f * k);

    // reflexo fixo (a luz nao gira com o knob)
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.fillEllipse (c.x + (-9.0f - 14.0f) * k, c.y + (-11.0f - 9.0f) * k, 28.0f * k, 18.0f * k);

    juce::Path ptr;
    ptr.addRoundedRectangle (-2.5f, -47.0f, 5.0f, 20.0f, 2.0f);
    ptr.applyTransform (spin);
    g.setColour (pointer);
    g.fillPath (ptr);

    if (redDot)
    {
        const auto d = c + polar (juce::radiansToDegrees (angle) + 180.0f, 38.0f * k);
        g.setColour (juce::Colour (0xffb8322a));
        g.fillEllipse (d.x - 3.0f * k, d.y - 3.0f * k, 6.0f * k, 6.0f * k);
    }
}

void drawDialLabels (juce::Graphics& g, juce::Point<float> centre, float radius, const juce::StringArray& labels,
                     float startDeg, float stepDeg, int highlighted, const juce::Font& font, float boxWidth)
{
    g.setFont (font);
    for (int i = 0; i < labels.size(); ++i)
    {
        const auto p = centre + polar (startDeg + (float) i * stepDeg, radius);
        g.setColour (i == highlighted ? Colours::accent : Colours::tick);
        g.drawText (labels[i], juce::Rectangle<float> (boxWidth, 12.0f).withCentre (p),
                    juce::Justification::centred, false);
    }
}

//==============================================================================
void drawWoodFrame (juce::Graphics& g, juce::Rectangle<float> a)
{
    const float x0 = a.getX(), w = a.getWidth(), h = a.getHeight(), top = a.getY();

    juce::ColourGradient base (juce::Colour (0xff5a3218), x0, 0.0f, juce::Colour (0xff5a3218), x0 + w, 0.0f, false);
    base.addColour (0.30, juce::Colour (0xff7a4826));
    base.addColour (0.55, juce::Colour (0xff5f361b));
    base.addColour (0.80, juce::Colour (0xff84502b));
    g.setGradientFill (base);
    g.fillRect (a);

    struct Knot { float x, y, rx, ry, a; };
    const Knot knots[] { { 0.08f, 0.30f, 30.0f, 11.0f, 0.75f },
                         { 0.95f, 0.78f, 20.0f,  8.0f, 0.70f },
                         { 0.60f, 0.03f, 25.0f,  9.0f, 0.60f } };

    g.saveState();
    g.reduceClipRegion (a.toNearestInt());

    // veios regulares (padroes de 23 px e 17 px, quase verticais)
    const float lean = std::tan (juce::degreesToRadians (2.0f)) * h;
    for (float x = x0 - lean; x < x0 + w + lean; x += 23.0f)
    {
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.fillPath ([&] { juce::Path p; p.addQuadrilateral (x, top, x + 2.0f, top, x + 2.0f - lean, top + h, x - lean, top + h); return p; }());
        g.setColour (juce::Colour (255, 220, 170).withAlpha (0.07f));
        g.fillPath ([&] { juce::Path p; p.addQuadrilateral (x + 9.0f, top, x + 11.0f, top, x + 11.0f - lean, top + h, x + 9.0f - lean, top + h); return p; }());
    }
    for (float x = x0 - lean; x < x0 + w + lean; x += 17.0f)
    {
        g.setColour (juce::Colours::black.withAlpha (0.12f));
        g.fillPath ([&] { juce::Path p; p.addQuadrilateral (x, top, x + 1.0f, top, x + 1.0f + lean, top + h, x + lean, top + h); return p; }());
    }

    // veios organicos que contornam os nos
    juce::Random rng (0x7ED1);
    for (int i = 0; i < 70; ++i)
    {
        const float gx = x0 + rng.nextFloat() * w;
        const float amp = 0.6f + rng.nextFloat() * 1.6f, freq = 0.01f + rng.nextFloat() * 0.03f, ph = rng.nextFloat() * 6.28f;
        juce::Path p;
        for (float y = top; y <= top + h + 6.0f; y += 6.0f)
        {
            float x = gx + amp * std::sin (y * freq + ph);
            for (const auto& kn : knots)
            {
                const float kx = x0 + kn.x * w, ky = top + kn.y * h;
                const float d = x - kx;
                const float infl = std::exp (-std::pow ((y - ky) / (kn.ry * 2.2f), 2.0f));
                x += (d >= 0.0f ? 1.0f : -1.0f) * kn.rx * 0.9f * infl * std::exp (-std::abs (d) / (kn.rx * 1.6f));
            }
            if (y <= top) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        const bool light = rng.nextFloat() < 0.35f;
        g.setColour (light ? juce::Colour (255, 220, 170).withAlpha (0.04f + rng.nextFloat() * 0.04f)
                           : juce::Colour (30, 14, 6).withAlpha (0.08f + rng.nextFloat() * 0.10f));
        g.strokePath (p, juce::PathStrokeType (0.6f + rng.nextFloat() * 1.0f));
    }

    // nos da madeira
    for (const auto& kn : knots)
    {
        const float kx = x0 + kn.x * w, ky = top + kn.y * h;
        for (int ring = 3; ring >= 1; --ring)
        {
            const float s = 1.0f + (float) ring * 0.45f;
            g.setColour (juce::Colour (30, 14, 6).withAlpha (0.12f));
            g.drawEllipse (kx - kn.rx * s, ky - kn.ry * s, kn.rx * 2.0f * s, kn.ry * 2.0f * s, 1.0f);
        }
        juce::ColourGradient grad (juce::Colour (30, 14, 6).withAlpha (kn.a), kx, ky,
                                   juce::Colour (30, 14, 6).withAlpha (0.0f), kx + kn.rx, ky, true);
        g.setGradientFill (grad);
        g.addTransform (juce::AffineTransform::scale (1.0f, kn.ry / kn.rx, kx, ky));
        g.fillEllipse (kx - kn.rx, ky - kn.rx, kn.rx * 2.0f, kn.rx * 2.0f);
        g.addTransform (juce::AffineTransform::scale (1.0f, kn.rx / kn.ry, kx, ky));
    }
    g.restoreState();
}

void drawCreamPanel (juce::Graphics& g, juce::Rectangle<float> panel)
{
    juce::DropShadow (juce::Colours::black.withAlpha (0.55f), 14, { 0, 6 }).drawForRectangle (g, panel.toNearestInt());

    g.setColour (Colours::ink);
    g.fillRoundedRectangle (panel.expanded (2.0f), 6.0f);

    const auto c = juce::Point<float> (panel.getCentreX(), panel.getY() + panel.getHeight() * 0.4f);
    const float far = c.getDistanceFrom (panel.getBottomLeft());
    juce::ColourGradient grad (Colours::paperLight, c.x, c.y, Colours::paperDark, c.x + far, c.y, true);
    grad.addColour (0.7, Colours::paper);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (panel, 4.0f);

    // sombra interna (inset 40px)
    for (int i = 0; i < 20; ++i)
    {
        const float t = (float) i / 20.0f;
        g.setColour (juce::Colour (120, 90, 50).withAlpha (0.22f * (1.0f - t) * (1.0f - t)));
        g.drawRoundedRectangle (panel.reduced ((float) i * 2.0f + 1.0f), 4.0f, 2.0f);
    }
}

void drawScrew (juce::Graphics& g, juce::Point<float> c, float d)
{
    const auto r = juce::Rectangle<float> (d, d).withCentre (c);
    juce::ColourGradient grad (juce::Colour (0xffd8d2c6), r.getX() + d * 0.35f, r.getY() + d * 0.35f,
                               juce::Colour (0xff6e675c), r.getRight(), r.getBottom(), true);
    g.setGradientFill (grad);
    g.fillEllipse (r);
    g.setColour (juce::Colour (0xff4a443b));
    g.drawEllipse (r.reduced (0.5f), 1.0f);
    // fenda do parafuso
    g.setColour (juce::Colour (0xff4a443b).withAlpha (0.7f));
    g.drawLine (juce::Line<float> (c + polar (35.0f, d * 0.32f), c + polar (215.0f, d * 0.32f)), 1.0f);
}

void drawPilotLamp (juce::Graphics& g, juce::Rectangle<float> area, bool on)
{
    const auto colour = on ? Colours::lampOn : Colours::lampOff;
    const auto c = area.getCentre();
    const float r = area.getWidth() * 0.5f;
    juce::ColourGradient glow (colour.withAlpha (on ? 0.85f : 0.5f), c.x, c.y, colour.withAlpha (0.0f), c.x + r + 8.0f, c.y, true);
    g.setGradientFill (glow);
    g.fillEllipse (area.expanded (8.0f));
    g.setColour (colour);
    g.fillEllipse (area);
    if (on)
    {
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.fillEllipse (c.x - r * 0.45f, c.y - r * 0.55f, r * 0.6f, r * 0.45f);
    }
    g.setColour (juce::Colour (0xff5a1a12));
    g.drawEllipse (area.reduced (1.0f), 2.0f);
}

void drawRackButton (juce::Graphics& g, juce::Rectangle<float> area, bool on, bool highlighted, bool down, float radius)
{
    const auto r = area.reduced (1.0f);
    if (on)
    {
        g.setColour (Colours::ink);
        g.fillRoundedRectangle (r, radius);
    }
    if (highlighted || down)
    {
        g.setColour ((on ? juce::Colours::white : Colours::ink).withAlpha (down ? 0.16f : 0.08f));
        g.fillRoundedRectangle (r, radius);
    }
    g.setColour (Colours::ink);
    g.drawRoundedRectangle (r, radius, 2.0f);
}

//==============================================================================
VintageLookAndFeel::VintageLookAndFeel()
{
    setDefaultSansSerifTypeface (typefaces().mono);
    setColour (juce::PopupMenu::backgroundColourId, Colours::display);
    setColour (juce::PopupMenu::textColourId, Colours::displayText);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Colours::accent);
    setColour (juce::PopupMenu::highlightedTextColourId, Colours::cream);
    setColour (juce::ComboBox::textColourId, Colours::displayText);
    setColour (juce::Label::textColourId, Colours::ink);
    setColour (juce::TooltipWindow::textColourId, Colours::displayText);
    setColour (juce::ScrollBar::thumbColourId, Colours::ink);
    setColour (juce::Slider::textBoxTextColourId, Colours::ink);
    setColour (juce::AlertWindow::backgroundColourId, Colours::paper);
    setColour (juce::AlertWindow::textColourId, Colours::ink);
    setColour (juce::AlertWindow::outlineColourId, Colours::ink);
    setColour (juce::TextEditor::backgroundColourId, Colours::display);
    setColour (juce::TextEditor::textColourId, Colours::displayText);
    setColour (juce::TextEditor::highlightColourId, Colours::accent.withAlpha (0.5f));
    setColour (juce::TextEditor::outlineColourId, Colours::ink);
    setColour (juce::TextEditor::focusedOutlineColourId, Colours::accent);
    setColour (juce::CaretComponent::caretColourId, Colours::displayText);
}

juce::Typeface::Ptr VintageLookAndFeel::getTypefaceForFont (const juce::Font& f)
{
    if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
        return typefaces().mono;
    return LookAndFeel_V4::getTypefaceForFont (f);
}

void VintageLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat();
    if (b.getProperties()["accent"])
    {
        // botao laranja (MIND): pilula com "sombra" solida embaixo
        const float press = down ? 2.0f : 0.0f;
        auto body = r.withTrimmedBottom (3.0f).translated (0.0f, press);
        g.setColour (Colours::accentDark);
        g.fillRoundedRectangle (body.translated (0.0f, 3.0f - press), body.getHeight() * 0.5f);
        g.setColour (over ? Colours::accent.brighter (0.08f) : Colours::accent);
        g.fillRoundedRectangle (body, body.getHeight() * 0.5f);
        return;
    }
    drawRackButton (g, r, b.getToggleState(), over && b.isEnabled(), down);
}

juce::Font VintageLookAndFeel::getTextButtonFont (juce::TextButton& b, int)
{
    if (b.getProperties()["accent"])
        return displayFont (14.0f, 2.0f);
    return monoFont ((float) (double) b.getProperties().getWithDefault ("fontSize", 12.0), 1.0f);
}

void VintageLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down)
{
    const bool accent = b.getProperties()["accent"];
    g.setFont (getTextButtonFont (b, b.getHeight()));
    auto colour = accent ? Colours::cream : (b.getToggleState() ? Colours::displayText : Colours::ink);
    if (! b.isEnabled()) colour = colour.withAlpha (0.4f);
    g.setColour (colour);
    auto r = b.getLocalBounds();
    if (accent) r = r.withTrimmedBottom (3).translated (0, down ? 2 : 0);

    // setas desenhadas (independem dos glifos da fonte)
    const int chevron = b.getProperties().getWithDefault ("chevron", 0);
    if (chevron != 0)
    {
        const auto c = r.toFloat().getCentre();
        juce::Path p;
        p.startNewSubPath (c.x + 2.5f * (float) -chevron, c.y - 5.0f);
        p.lineTo (c.x - 2.5f * (float) -chevron, c.y);
        p.lineTo (c.x + 2.5f * (float) -chevron, c.y + 5.0f);
        g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
        return;
    }
    const int caret = b.getProperties().getWithDefault ("caret", 0);
    if (caret != 0)
    {
        const auto font = getTextButtonFont (b, b.getHeight());
        const float tw = juce::GlyphArrangement::getStringWidth (font, b.getButtonText());
        const float total = tw + 14.0f;
        auto tr = r.toFloat().withSizeKeepingCentre (total, (float) r.getHeight());
        g.drawText (b.getButtonText(), tr.removeFromLeft (tw + 2.0f), juce::Justification::centredLeft, false);
        const auto c = juce::Point<float> (tr.getRight() - 5.0f, tr.getCentreY());
        juce::Path p;
        if (caret > 0) p.addTriangle (c.x - 4.0f, c.y - 2.0f, c.x + 4.0f, c.y - 2.0f, c.x, c.y + 3.0f);
        else           p.addTriangle (c.x - 4.0f, c.y + 2.0f, c.x + 4.0f, c.y + 2.0f, c.x, c.y - 3.0f);
        g.fillPath (p);
        return;
    }
    g.drawText (b.getButtonText(), r, juce::Justification::centred, false);
}

void VintageLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> ((float) w, (float) h);
    g.setColour (Colours::display);
    g.fillRoundedRectangle (r, 5.0f);
    // sombra interna do visor
    for (int i = 0; i < 4; ++i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.18f - (float) i * 0.04f));
        g.drawRoundedRectangle (r.reduced ((float) i + 0.5f).withTrimmedBottom ((float) -i), 5.0f, 1.0f);
    }
    if (box.hasKeyboardFocus (false) || box.isPopupActive())
    {
        g.setColour (Colours::accent);
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.5f);
    }
    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (Colours::displayCat);
    g.fillPath (arrow);
}

juce::Font VintageLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return monoFont (12.0f, 0.5f);
}

void VintageLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (8, 1, box.getWidth() - 26, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setColour (juce::Label::textColourId, Colours::displayText);
}

void VintageLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider& s)
{
    const auto r = juce::Rectangle<int> (x, y, w, h).toFloat();
    const float d = juce::jmin (r.getWidth(), r.getHeight());
    juce::Graphics::ScopedSaveState save (g);
    if (! s.isEnabled()) g.setOpacity (0.4f);
    drawVintageKnob (g, juce::Rectangle<float> (d, d).withCentre (r.getCentre()), juce::degreesToRadians (-150.0f + pos * 300.0f),
                     juce::Colour (0xfff4efe6).withAlpha (s.isEnabled() ? 1.0f : 0.25f), false);
}

void VintageLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (Colours::display);
    g.setColour (Colours::accent.withAlpha (0.6f));
    g.drawRect (0, 0, w, h, 1);
}

void VintageLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                            const juce::String& shortcut, const juce::Drawable* icon, const juce::Colour* textColour)
{
    if (isSeparator)
    {
        g.setColour (Colours::displayText.withAlpha (0.2f));
        g.fillRect (area.reduced (8, 0).withHeight (1).withY (area.getCentreY()));
        return;
    }
    juce::ignoreUnused (shortcut, icon, textColour, hasSubMenu);
    if (isHighlighted && isActive)
    {
        g.setColour (Colours::accent);
        g.fillRect (area);
    }
    auto r = area.reduced (10, 0);
    if (isTicked)
    {
        g.setColour (isHighlighted ? Colours::cream : Colours::amber);
        g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ (float) r.getX() + 3.0f, (float) area.getCentreY() }));
    }
    g.setColour ((isHighlighted ? Colours::cream : Colours::displayText).withAlpha (isActive ? 1.0f : 0.4f));
    g.setFont (getPopupMenuFont());
    g.drawText (text, r.withTrimmedLeft (14), juce::Justification::centredLeft, true);
}

juce::Font VintageLookAndFeel::getPopupMenuFont()
{
    return monoFont (13.0f, 0.5f);
}

void VintageLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                                        int thumbPos, int thumbSize, bool over, bool)
{
    auto track = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f);
    g.setColour (Colours::ink.withAlpha (0.12f));
    g.fillRoundedRectangle (track, 3.0f);
    auto thumb = vertical ? juce::Rectangle<float> (track.getX(), (float) thumbPos, track.getWidth(), (float) thumbSize)
                          : juce::Rectangle<float> ((float) thumbPos, track.getY(), (float) thumbSize, track.getHeight());
    g.setColour (Colours::ink.withAlpha (over ? 0.8f : 0.6f));
    g.fillRoundedRectangle (thumb.reduced (vertical ? 0.0f : 1.0f, vertical ? 1.0f : 0.0f), 3.0f);
}

void VintageLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h)
{
    g.fillAll (Colours::display);
    g.setColour (Colours::accent.withAlpha (0.6f));
    g.drawRect (0, 0, w, h, 1);
    g.setColour (Colours::displayText);
    g.setFont (monoFont (12.0f));
    g.drawFittedText (text, juce::Rectangle<int> (w, h).reduced (8, 4), juce::Justification::centredLeft, 3);
}

juce::Rectangle<int> VintageLookAndFeel::getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parent)
{
    const int w = juce::jmin (320, (int) juce::GlyphArrangement::getStringWidth (monoFont (12.0f), text) + 20);
    const int h = w >= 320 ? 44 : 26;
    return juce::Rectangle<int> (pos.x - w / 2, pos.y + 18, w, h).constrainedWithin (parent);
}
} // namespace voc::ui
