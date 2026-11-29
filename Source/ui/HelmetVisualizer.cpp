#include "HelmetVisualizer.h"
#include "VintageTheme.h"
#include "VOCBinaryData.h"
#include <cmath>

namespace voc::ui
{
namespace
{
    constexpr float kColumnSeconds = 0.1f;   // 68 colunas = ~6,8 s de historico
    constexpr float kHelmetW = 270.0f, kHelmetH = 260.0f;
    constexpr float kShadowScale = 0.25f;    // sombra calculada em 1/4 da resolucao

    juce::Image makeShadow (const juce::Image& src)
    {
        const int pad = 12;
        const int w = juce::roundToInt ((float) src.getWidth() * kShadowScale) + pad * 2;
        const int h = juce::roundToInt ((float) src.getHeight() * kShadowScale) + pad * 2;
        juce::Image img (juce::Image::ARGB, w, h, true);
        {
            juce::Graphics g (img);
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.drawImage (src, pad, pad, w - pad * 2, h - pad * 2, 0, 0, src.getWidth(), src.getHeight(), true);
        }
        juce::ImageConvolutionKernel blur (9);
        blur.createGaussianBlur (3.5f);
        blur.applyToImage (img, img, img.getBounds());
        return img;
    }
}

HelmetVisualizer::HelmetVisualizer()
{
    space  = juce::ImageCache::getFromMemory (VOCBinary::space_background_jpg, VOCBinary::space_background_jpgSize);
    helmet = juce::ImageCache::getFromMemory (VOCBinary::helmet_png, VOCBinary::helmet_pngSize);
    if (helmet.isValid())
        helmetShadow = makeShadow (helmet);
    setOpaque (false);
    setInterceptsMouseClicks (false, false);
}

void HelmetVisualizer::setKey (const juce::String& k, const juce::String& s)
{
    if (k != keyText || s != scaleText)
    {
        keyText = k;
        scaleText = s;
        repaint();
    }
}

void HelmetVisualizer::setPluginActive (bool a)
{
    if (a != active) { active = a; repaint(); }
}

void HelmetVisualizer::setAnimationEnabled (bool e)
{
    if (e == animate) return;
    animate = e;
    glow = 0.0f; lift = 0.0f;
    keyAlpha = active ? 1.0f : 0.0f;
    numColumns = 0;
    repaint();
}

void HelmetVisualizer::advanceFrame (float level, bool voiced, float dt)
{
    if (! animate) return;

    const bool singing = active && voiced;
    const float db = level > 1.0e-5f ? 20.0f * std::log10 (level) : -100.0f;
    const float norm = active ? juce::jlimit (0.0f, 1.0f, (db + 54.0f) / 48.0f) : 0.0f;

    const float k = 1.0f - std::exp (-dt / 0.08f);
    glow     += ((singing ? 0.9f : 0.0f) - glow) * k;
    keyAlpha += ((active ? (singing ? 1.0f : 0.35f) : 0.0f) - keyAlpha) * k;
    lift     += ((singing ? 6.0f * juce::jlimit (0.35f, 1.0f, norm * 1.25f) : 0.0f) - lift) * k;

    // onda crescente: uma coluna a cada 0,1 s com o pico do intervalo
    columnPeak = juce::jmax (columnPeak, norm);
    columnClock += dt;
    if (columnClock >= kColumnSeconds)
    {
        columnClock = std::fmod (columnClock, kColumnSeconds);
        const float v = active ? juce::jmax (0.03f, columnPeak) : 0.0f;
        if (numColumns < kColumns)
            columns[(size_t) numColumns++] = v;
        else
        {
            std::move (columns.begin() + 1, columns.end(), columns.begin());
            columns[(size_t) kColumns - 1] = v;
        }
        columnPeak = 0.0f;
    }
    repaint();
}

void HelmetVisualizer::drawGlowText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area,
                                     const juce::Font& font, juce::Colour colour, float radius, float alpha) const
{
    g.setFont (font);
    // brilho: copias deslocadas em ambar com baixa opacidade (sem blur por quadro)
    for (int ring = 2; ring >= 1; --ring)
        for (int i = 0; i < 8; ++i)
        {
            const float a = (float) i * juce::MathConstants<float>::twoPi / 8.0f;
            const float r = radius * (float) ring * 0.5f;
            g.setColour (juce::Colour (255, 170, 60).withAlpha (alpha * (ring == 1 ? 0.10f : 0.05f)));
            g.drawText (text, area.translated (r * std::cos (a), r * std::sin (a)), juce::Justification::centred, false);
        }
    g.setColour (colour.withAlpha (alpha));
    g.drawText (text, area, juce::Justification::centred, false);
}

void HelmetVisualizer::drawWave (juce::Graphics& g, juce::Rectangle<float> area) const
{
    g.setColour (juce::Colour (255, 215, 168).withAlpha (0.12f));
    g.fillRect (area.withHeight (1.0f));
    g.fillRect (area.withY (area.getBottom() - 1.0f).withHeight (1.0f));
    const float mid = area.getY() + 25.5f;
    g.setColour (juce::Colour (233, 119, 47).withAlpha (0.35f));
    g.fillRect (area.getX(), mid - 0.5f, area.getWidth(), 1.0f);

    for (int i = 0; i < numColumns; ++i)
    {
        const float v = columns[(size_t) i];
        const float h = juce::jmax (2.0f, std::round (v * 50.0f));
        const bool newest = i == numColumns - 1;
        g.setColour (newest ? Colours::displayText : (v > 0.75f ? Colours::amberHot : Colours::amber));
        g.fillRoundedRectangle (area.getX() + (float) i * 4.0f, mid - h * 0.5f, 3.0f, h, 1.0f);
    }
}

void HelmetVisualizer::paint (juce::Graphics& g)
{
    const auto outer = getLocalBounds().toFloat();
    g.setColour (Colours::ink);
    g.fillRoundedRectangle (outer, 10.0f);

    const auto inner = outer.reduced (6.0f);
    juce::Path clip;
    clip.addRoundedRectangle (inner, 4.0f);
    g.saveState();
    g.reduceClipRegion (clip);

    g.fillAll (juce::Colour (0xff080b14));
    if (space.isValid())
    {
        const float s = juce::jmax (inner.getWidth() / (float) space.getWidth(), inner.getHeight() / (float) space.getHeight());
        const auto dst = juce::Rectangle<float> ((float) space.getWidth() * s, (float) space.getHeight() * s).withCentre (inner.getCentre());
        g.drawImage (space, dst);
    }

    // capacete centrado na area acima da onda (padding-bottom 64)
    const auto hx = inner.getX() + (inner.getWidth() - kHelmetW) * 0.5f;
    const auto hy = inner.getY() + (inner.getHeight() - 64.0f - kHelmetH) * 0.5f - lift;
    const juce::Rectangle<float> hr (hx, hy, kHelmetW, kHelmetH);

    if (helmetShadow.isValid())
    {
        const float pad = 12.0f / kShadowScale * (kHelmetW / (float) helmet.getWidth());
        g.drawImage (helmetShadow, hr.expanded (pad).translated (0.0f, 10.0f), juce::RectanglePlacement::stretchToFit);
    }
    if (helmet.isValid())
        g.drawImage (helmet, hr, juce::RectanglePlacement::stretchToFit);

    const juce::Rectangle<float> visor (hx + 96.0f, hy + 66.0f, 160.0f, 154.0f);
    if (glow > 0.005f)
    {
        const auto c = visor.getCentre();
        juce::ColourGradient grad (juce::Colour (255, 190, 90).withAlpha (0.95f * glow), c.x, c.y,
                                   juce::Colour (255, 120, 20).withAlpha (0.0f), c.x + 80.0f * 1.4142f, c.y, true); // farthest-corner (CSS)
        grad.addColour (0.45, juce::Colour (255, 140, 40).withAlpha (0.55f * glow));
        grad.addColour (0.75, juce::Colour (255, 120, 20).withAlpha (0.0f));
        g.setGradientFill (grad);
        g.addTransform (juce::AffineTransform::scale (1.0f, visor.getHeight() / visor.getWidth(), c.x, c.y));
        g.fillEllipse (visor.getX(), c.y - visor.getWidth() * 0.5f, visor.getWidth(), visor.getWidth());
        g.addTransform (juce::AffineTransform::scale (1.0f, visor.getWidth() / visor.getHeight(), c.x, c.y));
    }

    if (keyAlpha > 0.005f)
    {
        const float blockH = 46.0f + 2.0f + 14.0f;
        const float top = visor.getCentreY() - blockH * 0.5f;
        drawGlowText (g, keyText, { visor.getX(), top, visor.getWidth(), 46.0f },
                      monoFont (46.0f, 0.0f, true), juce::Colour (0xffffe2b0), 6.0f, keyAlpha);
        drawGlowText (g, scaleText, { visor.getX() - 20.0f, top + 48.0f, visor.getWidth() + 40.0f, 14.0f },
                      monoFont (11.0f, 3.0f), juce::Colour (0xffffd9a0), 3.0f, keyAlpha);
    }

    drawWave (g, { inner.getX() + 16.0f, inner.getBottom() - 14.0f - 52.0f, inner.getWidth() - 32.0f, 52.0f });

    // sombra interna da tela
    for (int i = 0; i < 12; ++i)
    {
        const float t = (float) i / 12.0f;
        g.setColour (juce::Colours::black.withAlpha (0.30f * (1.0f - t) * (1.0f - t)));
        g.drawRoundedRectangle (inner.reduced ((float) i * 2.0f + 1.0f), 4.0f, 2.0f);
    }
    g.restoreState();
}
} // namespace voc::ui
