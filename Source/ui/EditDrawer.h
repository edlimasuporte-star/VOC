#pragma once

#include "VintageControls.h"

class VOCAudioProcessor;

namespace voc::ui
{
/** Pagina da gaveta. */
class DrawerPage : public juce::Component
{
public:
    /** Ajusta a altura conforme a largura disponivel. */
    virtual void layoutForWidth (int width) = 0;
    virtual void collectLearnables (juce::Array<Learnable*>&) const {}
};

/** Pagina de parametros: secoes com celulas (knob / menu / botao) em fluxo. */
class ParamPage final : public DrawerPage
{
public:
    struct Item
    {
        juce::String paramID, label;
        std::unique_ptr<juce::Component> custom;   // componente proprio (sem parametro)
        int customCells = 0;
    };
    struct Section
    {
        juce::String title, powerParamID;          // powerParamID: lampada liga/desliga (FX)
        std::vector<Item> items;
    };

    ParamPage (VOCAudioProcessor&, std::vector<Section>);
    void paint (juce::Graphics&) override;
    void layoutForWidth (int width) override;
    void collectLearnables (juce::Array<Learnable*>&) const override;

    static constexpr int kCellW = 78, kCellH = 84, kHeaderH = 24, kPad = 8, kGap = 10;

private:
    struct Cell { juce::Component* comp; int cells; };
    struct Built
    {
        juce::String title;
        std::unique_ptr<ParamToggle> power;
        std::vector<Cell> cells;
        juce::Rectangle<int> bounds;
        int totalCells = 0;
    };

    std::vector<Built> sections;
    juce::OwnedArray<juce::Component> owned;
    juce::Array<Learnable*> learnables;
};

//==============================================================================
/** Gaveta EDIT: abas com todos os parametros avancados, incluindo o FX RACK. */
class EditDrawer final : public juce::Component
{
public:
    enum Page { Pitch, Harmony, Voices, Synth, Vocoder, Mod, Fx, Eq, Setup, Mind, NumPages };

    EditDrawer (VOCAudioProcessor&);
    void setAnimationState (bool on);
    void showPage (int page);
    int getPage() const noexcept { return page; }
    void scrollToEnd() { if (auto* c = view.getViewedComponent()) view.setViewPosition (0, c->getHeight()); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void collectLearnables (juce::Array<Learnable*>&) const;

    std::function<void()> onClose;
    std::function<void (bool)> onAnimationChanged;
    std::function<void()> onSaveRequested;   // "SAVE THIS" da aba MIND

private:
    juce::OwnedArray<juce::TextButton> tabs;
    juce::TextButton closeButton { "CLOSE" };
    juce::Viewport view;
    juce::OwnedArray<DrawerPage> pages;
    juce::TextButton* animationButton = nullptr;   // pertence a pagina SETUP
    int page = 0;
};
} // namespace voc::ui
