#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "VintageTheme.h"

class VOCAudioProcessor;

namespace voc::ui
{
/** Base para controles ligados a um parametro: clique direito abre o menu de MIDI Learn. */
class Learnable
{
public:
    Learnable (VOCAudioProcessor& p, const juce::String& id) : proc (p), paramID (id) {}
    virtual ~Learnable() = default;

    const juce::String& getParamID() const noexcept { return paramID; }
    /** Chamado pelo editor quando o estado de aprendizado muda. */
    void setLearning (bool b) { if (learning != b) { learning = b; asComponent().repaint(); } }
    bool isLearning() const noexcept { return learning; }

protected:
    /** true se o clique foi consumido pelo menu. */
    bool handleLearnClick (const juce::MouseEvent&);
    void drawLearnHalo (juce::Graphics&, juce::Rectangle<float>) const;
    virtual juce::Component& asComponent() = 0;

    VOCAudioProcessor& proc;
    juce::String paramID;
    bool learning = false;
};

//==============================================================================
/** Knob rotativo. Big = macro da tela principal (escala 0-10); Mini = gaveta EDIT. */
class VintageKnob final : public juce::Slider, public Learnable
{
public:
    enum class Style { Big, Mini };
    VintageKnob (VOCAudioProcessor&, const juce::String& paramID, const juce::String& label, Style);

    /** Formatacao opcional do valor (por padrao: texto do parametro + unidade). */
    std::function<juce::String (const juce::RangedAudioParameter&)> formatValue;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    static constexpr int kBigWidth = 120, kBigHeight = 158;

private:
    juce::Component& asComponent() override { return *this; }
    juce::String valueText() const;

    juce::RangedAudioParameter* param = nullptr;
    juce::String label;
    Style style;
    bool menuShown = false;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
};

//==============================================================================
/** Botao liga/desliga de um parametro booleano. */
class ParamToggle final : public juce::TextButton, public Learnable
{
public:
    ParamToggle (VOCAudioProcessor&, const juce::String& paramID, const juce::String& text);
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void paintButton (juce::Graphics&, bool, bool) override;
    bool lampStyle = false;   // "power" de modulo do FX RACK: lampada + texto

private:
    juce::Component& asComponent() override { return *this; }
    bool menuShown = false;
    std::unique_ptr<juce::ButtonParameterAttachment> attachment;
};

/** Menu de opcoes de um parametro de escolha. */
class ParamCombo final : public juce::ComboBox, public Learnable
{
public:
    ParamCombo (VOCAudioProcessor&, const juce::String& paramID);
    void mouseDown (const juce::MouseEvent&) override;
    void paint (juce::Graphics&) override;

private:
    juce::Component& asComponent() override { return *this; }
    std::unique_ptr<juce::ComboBoxParameterAttachment> attachment;
};

/** Botao que seleciona um valor fixo de um parametro de escolha (MAJ/MIN, AUTO/MIDI). */
class ChoiceButton final : public juce::TextButton, public Learnable
{
public:
    ChoiceButton (VOCAudioProcessor&, const juce::String& paramID, int index, const juce::String& text);
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void paintButton (juce::Graphics&, bool, bool) override;

private:
    juce::Component& asComponent() override { return *this; }
    int index;
    bool menuShown = false;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

//==============================================================================
/** Knob seletor KEY: 12 posicoes travadas. Clique avanca; arrastar e roda giram. */
class KeyKnob final : public juce::Component, public juce::SettableTooltipClient, public Learnable, private juce::Timer
{
public:
    KeyKnob (VOCAudioProcessor&, const juce::String& paramID);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static constexpr int kWidth = 120, kHeight = 138;

private:
    juce::Component& asComponent() override { return *this; }
    void timerCallback() override;
    void setKey (int k);

    std::unique_ptr<juce::ParameterAttachment> attachment;
    int key = 0, dragStartKey = 0;
    float shownAngle = 0.0f;     // animacao do ponteiro (0,2 s)
    bool dragged = false, menuShown = false, gesture = false;
    float wheelAccum = 0.0f;
};

//==============================================================================
/** Chave alavanca metalica + lampada piloto (parametro bypass, invertido). */
class BypassLever final : public juce::Component, public juce::SettableTooltipClient, public Learnable
{
public:
    BypassLever (VOCAudioProcessor&, const juce::String& paramID);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool isActive() const noexcept { return ! bypassed; }

    static constexpr int kWidth = 66, kHeight = 44;   // inclui o halo da lampada

private:
    juce::Component& asComponent() override { return *this; }
    std::unique_ptr<juce::ParameterAttachment> attachment;
    bool bypassed = false;
};

/** Teclado de 12 notas para a escala personalizada (Note Mapper). */
class NoteMapper final : public juce::Component
{
public:
    NoteMapper (VOCAudioProcessor&);
    ~NoteMapper() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void collectLearnables (juce::Array<Learnable*>& out) const { for (auto* k : keys) out.add (k); }

private:
    juce::OwnedArray<ParamToggle> keys;
};
} // namespace voc::ui
