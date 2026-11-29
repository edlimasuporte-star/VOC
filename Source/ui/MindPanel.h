#pragma once

#include "EditDrawer.h"

class VOCAudioProcessor;

namespace voc::ui
{
/** Aba MIND: estilo, intensidade, cadeados, tonalidade detectada e historico. */
class MindPanel final : public DrawerPage, private juce::Timer
{
public:
    explicit MindPanel (VOCAudioProcessor&);
    ~MindPanel() override;

    void paint (juce::Graphics&) override;
    void layoutForWidth (int width) override;
    void visibilityChanged() override;

    std::function<void()> onSaveRequested;

private:
    void timerCallback() override;
    void refresh();
    void storeSettings();

    VOCAudioProcessor& proc;
    juce::OwnedArray<juce::TextButton> styleButtons, lockButtons;
    std::unique_ptr<juce::Slider> intensity;
    juce::TextButton generateButton { "GENERATE" }, undoButton { "UNDO" }, redoButton { "REDO" },
                     saveButton { "SAVE THIS" }, applyKeyButton { "APPLY KEY" }, autoKeyButton { "AUTO KEY" };
    juce::String keyText, historyText;

    juce::Rectangle<int> styleBox, intensityBox, lockBox, keyBox, historyBox;
};
} // namespace voc::ui
