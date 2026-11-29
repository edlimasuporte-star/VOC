#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace voc::ui
{
/**
    Tela do capacete (320 x 416, com moldura). Alimentada pelo editor a ~30 fps
    com o pico de nivel e o estado "voz detectada" lidos de atomics do
    processador (nunca bloqueia o audio).
*/
class HelmetVisualizer final : public juce::Component
{
public:
    HelmetVisualizer();

    void setKey (const juce::String& keyName, const juce::String& scaleName);
    void setPluginActive (bool active);
    void setAnimationEnabled (bool enabled);
    bool isAnimationEnabled() const noexcept { return animate; }

    /** Um quadro de animacao. level = pico RMS linear desde o ultimo quadro. */
    void advanceFrame (float level, bool voiced, float dtSeconds);

    void paint (juce::Graphics&) override;

    static constexpr int kWidth = 320, kHeight = 416;
    static constexpr int kColumns = 68;

private:
    void drawWave (juce::Graphics&, juce::Rectangle<float>) const;
    void drawGlowText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, const juce::Font&,
                       juce::Colour, float glowRadius, float alpha) const;

    juce::Image space, helmet, helmetShadow;
    juce::String keyText { "C" }, scaleText { "MAJOR" };
    bool active = true, animate = true;

    float glow = 0.0f, keyAlpha = 0.35f, lift = 0.0f;   // valores suavizados (transicao ~0,25 s)
    std::array<float, kColumns> columns {};
    int numColumns = 0;
    float columnPeak = 0.0f, columnClock = 0.0f;
};
} // namespace voc::ui
