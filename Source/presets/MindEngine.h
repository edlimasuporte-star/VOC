#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <map>
#include <vector>

namespace voc::presets
{
/** Valores desnormalizados (unidades do parametro), por ID. */
using ParamMap = std::map<juce::String, float>;

/** Grupos travaveis (cadeados) do MIND. O cadeado KEY tambem vale na troca de presets. */
enum LockGroup { LockKey, LockTune, LockHarmony, LockFormant, LockMix, LockSound, LockFx, LockMod, NumLockGroups };
const juce::StringArray& lockGroupNames();
/** Grupo do parametro, ou -1 para parametros de configuracao (nunca mudam com presets/MIND). */
int lockGroupFor (const juce::String& paramID);
/** Configuracao do usuario (bypass, LIVE/STUDIO, Key Follow, faixa vocal, gate): fora dos presets. */
bool isSetupParam (const juce::String& paramID);
/** KEY, SCALE e notas da escala personalizada. */
bool isKeyParam (const juce::String& paramID);

//==============================================================================
/**
    Detector de tonalidade: histograma de classes de altura das notas cantadas
    (com esquecimento de ~8 s) correlacionado com perfis maior/menor.
    Usado so no message thread.
*/
class KeyDetector
{
public:
    struct Result { int key = 0; int scale = 0; float confidence = 0.0f; bool valid = false; }; // scale: 0 Major, 1 Minor

    void addNote (float midiNote, float seconds) noexcept;
    void decay (float seconds) noexcept;
    void reset() noexcept;
    Result estimate() const noexcept;
    float heardSeconds() const noexcept { return total; }

    static constexpr float kMemorySeconds = 8.0f;
    static constexpr float kMinSeconds = 1.5f;

private:
    float hist[12] {};
    float total = 0.0f;
};

//==============================================================================
/**
    MIND: gerador de presets por randomizacao musical (nao aleatoria):
    parte de um preset de fabrica da categoria, varia dentro de faixas seguras,
    mistura com o som atual conforme a intensidade, respeita cadeados e
    aplica limites de seguranca (sem volumes extremos nem notas fora da escala).
*/
class MindEngine
{
public:
    enum Category { Pop, Alternative, Indie, Electronic, Surprise, NumCategories };
    static const juce::StringArray& categoryNames();   // POP, ALT, INDIE, ELECTRONIC, SURPRISE

    struct Settings
    {
        int category = Surprise;
        float intensity = 0.6f;            // 0 = nada muda .. 1 = totalmente novo
        juce::uint32 locks = 1u << LockKey;
        bool autoKey = true;               // usa a tonalidade detectada (se KEY destravado)
    };

    struct Template { int category; ParamMap params; };

    explicit MindEngine (juce::AudioProcessorValueTreeState& s) : apvts (s) {}

    ParamMap generate (const ParamMap& current, const std::vector<Template>& templates,
                       const Settings&, const KeyDetector::Result& key, juce::Random&) const;

    static juce::String randomName (juce::Random&);

    /** Intervalos (graus da escala) consonantes usados nas vozes. */
    static bool isSafeInterval (int degrees) noexcept;

private:
    void randomise (ParamMap& target, int category, const ParamMap& current, juce::Random&) const;
    void sanitise (ParamMap& p, const ParamMap& current, juce::uint32 locks) const;
    bool isDiscrete (const juce::String& id) const;

    juce::AudioProcessorValueTreeState& apvts;
};
} // namespace voc::presets
