#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "ui/VintageTheme.h"
#include "ui/VintageControls.h"
#include "ui/HelmetVisualizer.h"
#include "ui/EditDrawer.h"

/**
    Painel "Vintage Rack" (Opcao A). Todo o layout e feito em coordenadas de
    projeto 960 x 560 e escalado (75% a 200%) por transformacao: vetorial e HiDPI.
*/
/** Visor de presets (categoria + nome). Clique abre o navegador. */
class PresetDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    PresetDisplay() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void set (const juce::String& cat, const juce::String& name, bool modified);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }
    std::function<void()> onClick;

private:
    juce::String category { "INIT" }, presetName { "Default" };
    bool dirty = false;
};

class VOCRackView final : public juce::Component
{
public:
    explicit VOCRackView (VOCAudioProcessor&);
    ~VOCRackView() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Chamado pelo editor a ~30 fps. */
    void tick (float dtSeconds);

    // Acesso para testes/snapshots
    void openDrawer (int page) { setDrawerOpen (page >= 0, page); }
    void scrollDrawerToEnd() { drawer.scrollToEnd(); }
    const juce::Array<voc::ui::Learnable*>& getLearnables() const noexcept { return learnables; }

    static constexpr int kWidth = 960, kHeight = 560;

private:
    void renderBackground (juce::Graphics&);
    void setDrawerOpen (bool open, int page = -1);
    void setAnimation (bool on);
    void showPresetMenu();
    void showSaveDialog();
    void confirmDelete (int index);
    void showRenameDialog (int index);
    void showNewCategoryDialog();
    void updatePresetDisplay();

    VOCAudioProcessor& proc;
    voc::ui::VintageLookAndFeel lnf;

    voc::ui::BypassLever lever;
    juce::TextButton prevButton, nextButton, mindButton { "MIND" };
    juce::TextButton saveButton { "SAVE" }, fxButton { "FX" }, editButton { "EDIT" };
    voc::ui::HelmetVisualizer screen;
    voc::ui::VintageKnob tune, harmony, formant, mix;
    voc::ui::KeyKnob keyKnob;
    voc::ui::ChoiceButton majButton, minButton, autoButton, midiButton;

    juce::Component drawerHolder;    // recorta a gaveta durante a animacao
    voc::ui::EditDrawer drawer;
    float drawerPos = 0.0f;          // 0 fechada .. 1 aberta
    bool drawerOpen = false;

    juce::Array<voc::ui::Learnable*> learnables;
    juce::String learnTarget;
    voc::ui::Learnable* learningControl = nullptr;

    juce::Image background;
    float backgroundScale = 0.0f;

    std::atomic<float>* keyParam = nullptr;
    std::atomic<float>* scaleParam = nullptr;
    std::atomic<float>* bypassParam = nullptr;
    PresetDisplay presetDisplay;
    int presetPollCounter = 0;
    std::unique_ptr<juce::AlertWindow> dialog;

    std::unique_ptr<juce::TooltipWindow> tooltips;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VOCRackView)
};

class VOCAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
public:
    explicit VOCAudioProcessorEditor (VOCAudioProcessor&);
    ~VOCAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    VOCRackView& getRack() noexcept { return rack; }

private:
    void timerCallback() override;

    VOCAudioProcessor& processorRef;
    VOCRackView rack;
    double lastTick = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VOCAudioProcessorEditor)
};
