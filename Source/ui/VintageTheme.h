#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/**
    Tema "Vintage Rack" (Opcao A): cores, fontes e desenho dos elementos fixos
    (madeira, painel creme, parafusos, knob serrilhado). Valores tirados do
    mockup aprovado (960 x 560).
*/
namespace voc::ui
{
namespace Colours
{
    inline const juce::Colour ink        { 0xff2a1a10 };  // texto/contornos
    inline const juce::Colour inkSoft    { 0xff6b5440 };  // legendas secundarias
    inline const juce::Colour tick       { 0xff5a4636 };  // numeros da escala
    inline const juce::Colour accent     { 0xffc4501b };  // laranja (valor atual, MIND)
    inline const juce::Colour accentDark { 0xff7d300e };
    inline const juce::Colour amber      { 0xffe9772f };  // ponteiro do KEY, onda
    inline const juce::Colour amberHot   { 0xffff9a4a };
    inline const juce::Colour display    { 0xff1d1610 };  // visor escuro
    inline const juce::Colour displayText{ 0xffffd7a8 };
    inline const juce::Colour displayCat { 0xffe9a05e };
    inline const juce::Colour paper      { 0xffe6d8bb };
    inline const juce::Colour paperLight { 0xfff1e7d2 };
    inline const juce::Colour paperDark  { 0xffd6c49f };
    inline const juce::Colour cream      { 0xfffff8ee };
    inline const juce::Colour lampOn     { 0xffe0321f };
    inline const juce::Colour lampOff    { 0xff5a2a22 };
}

/** Fontes embutidas. letterSpacing em px (como no CSS). */
juce::Font monoFont (float sizePx, float letterSpacingPx = 0.0f, bool medium = false);
juce::Font displayFont (float sizePx, float letterSpacingPx = 0.0f);

/** Desenha o knob serrilhado anos 60 centrado em 'area' (quadrado). angle em radianos (0 = topo). */
void drawVintageKnob (juce::Graphics&, juce::Rectangle<float> area, float angle,
                      juce::Colour pointer, bool redDot);

/** Numeros/nomes ao redor de um knob. */
void drawDialLabels (juce::Graphics&, juce::Point<float> centre, float radius, const juce::StringArray& labels,
                     float startDeg, float stepDeg, int highlighted, const juce::Font&, float boxWidth);

void drawWoodFrame (juce::Graphics&, juce::Rectangle<float> area);
void drawCreamPanel (juce::Graphics&, juce::Rectangle<float> panel);
void drawScrew (juce::Graphics&, juce::Point<float> centre, float diameter = 10.0f);
void drawPilotLamp (juce::Graphics&, juce::Rectangle<float> area, bool on);

/** Botao no estilo do mockup: contorno de 2 px; ligado = preenchido em tinta escura. */
void drawRackButton (juce::Graphics&, juce::Rectangle<float> area, bool on, bool highlighted, bool down,
                     float radius = 6.0f);

class VintageLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    VintageLookAndFeel();

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;

    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawPopupMenuBackground (juce::Graphics&, int, int) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>&, bool, bool, bool, bool, bool,
                            const juce::String&, const juce::String&, const juce::Drawable*, const juce::Colour*) override;
    juce::Font getPopupMenuFont() override;

    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int, int, int, int, bool, int, int, bool, bool) override;
    void drawTooltip (juce::Graphics&, const juce::String&, int, int) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
};
} // namespace voc::ui
