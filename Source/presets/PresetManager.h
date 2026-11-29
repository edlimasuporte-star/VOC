#pragma once

#include "MindEngine.h"

namespace voc::presets
{
struct PresetInfo
{
    juce::String name, category;
    bool factory = false;
    bool favorite = false;
    juce::File file;              // presets do usuario
    juce::String resource;        // presets de fabrica (BinaryData)
    juce::String favoriteKey() const { return (factory ? "factory/" : "user/") + category + "/" + name; }
};

/**
    Presets de fabrica (embutidos) e do usuario (XML em
    ~/Documents/THEEDLIMA/VOC/Presets/<Categoria>/<Nome>.vocpreset).
    Tudo aqui roda no message thread. A aplicacao com crossfade fica no processador.
*/
class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState&);

    static juce::File defaultRootFolder();
    void setRootFolder (const juce::File&);
    const juce::File& getRootFolder() const noexcept { return root; }
    bool useTrash = true;   // apagar = mover para a Lixeira

    static const juce::StringArray& factoryCategories();   // POP, ALTERNATIVE, INDIE, ELECTRONIC
    static constexpr const char* kFileExtension = ".vocpreset";
    static constexpr const char* kMindCategory = "MIND";

    void rescan();
    const juce::Array<PresetInfo>& getPresets() const noexcept { return presets; }
    int getNumFactoryPresets() const noexcept { return numFactory; }
    juce::StringArray getCategories() const;
    int indexOf (const juce::String& category, const juce::String& name) const;

    // preset atual (exibido no visor)
    int getCurrentIndex() const noexcept { return currentIndex; }
    juce::String getCurrentName() const;
    juce::String getCurrentCategory() const;
    bool isModified() const;

    /** Arvore completa de um preset da lista (fabrica: so as diferencas + padroes). */
    juce::ValueTree loadTree (int index) const;
    static juce::ValueTree parse (const juce::String& xmlText);

    /** Aplica os valores (message thread). Parametros ausentes voltam ao padrao, exceto tonalidade;
        com keyLock a tonalidade atual e mantida. */
    void applyTree (const juce::ValueTree& preset, bool keyLock);
    /** Marca o preset aplicado como atual (index -1 = fora da lista, ex.: MIND). */
    void setCurrent (int index, const juce::String& name, const juce::String& category);

    juce::ValueTree capture (const juce::String& name, const juce::String& category) const;
    juce::ValueTree makeTree (const ParamMap&, const juce::String& name, const juce::String& category) const;
    ParamMap currentParams() const;

    bool save (const juce::String& name, const juce::String& category);
    bool rename (int index, const juce::String& newName);
    bool remove (int index);
    void toggleFavorite (int index);
    bool createCategory (const juce::String& name);
    static juce::String sanitiseName (const juce::String&);

    /** Modelos de fabrica (valores completos) para o MIND. */
    std::vector<MindEngine::Template> factoryTemplates() const;

    // ---- historico do MIND (desfazer/refazer, ultimos 16 gerados + o som de origem)
    static constexpr int kHistorySize = 16;
    void pushHistory (const juce::ValueTree& origin, const juce::ValueTree& generated);
    juce::ValueTree historyStep (int delta);   // invalido se nao houver para onde ir
    bool canUndo() const noexcept { return historyPos > 0; }
    bool canRedo() const noexcept { return historyPos >= 0 && historyPos + 1 < (int) history.size(); }
    int getHistoryPos() const noexcept { return historyPos; }
    int getHistorySize() const noexcept { return (int) history.size(); }

    /** Depois de restaurar o estado do projeto: o som atual e a referencia de "nao modificado". */
    void syncFromState();

private:
    void loadFavorites();
    void saveFavorites() const;
    void takeSnapshot();
    juce::File fileFor (const juce::String& category, const juce::String& name) const;

    juce::AudioProcessorValueTreeState& apvts;
    juce::File root;
    juce::Array<PresetInfo> presets;
    int numFactory = 0;
    juce::StringArray favorites;
    int currentIndex = -1;
    ParamMap snapshot;

    std::vector<juce::ValueTree> history;
    int historyPos = -1;
};
} // namespace voc::presets
