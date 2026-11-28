#pragma once

#include <array>
#include <cstdint>
#include "Chords.h"
#include "MidiNoteTracker.h"

namespace voc::dsp
{
/**
    Decide as notas das vozes de harmonia a cada sub-bloco.

    Modos (ordem = voc::harmonyModeNames()):
      Scale      - intervalo em graus da escala a partir da nota corrigida da voz
      Fixed      - intervalo fixo em semitons (paralelo)
      MIDI Poly  - cada nota MIDI segurada vira uma voz (ate 8)
      MIDI Chan  - voz N segue o canal MIDI N (1..4)
      Chord      - acorde fixo (fundamental + tipo), vozes nos tons mais proximos da voz
      Chord MIDI - acorde definido pelas notas MIDI seguradas (progressao pelo teclado)

    Saida: ate 8 "slots" com nota (MIDI fracionaria, ja com glide), ganho, pan,
    formant, detune e humanize. Nos modos Scale/Fixed a harmonia acompanha a
    afinacao fina da voz corrigida (soa natural); nos modos MIDI/Chord a nota e absoluta.
*/
class HarmonyEngine
{
public:
    static constexpr int kStrips = 4;
    static constexpr int kSlots  = 8;

    enum class Mode { Scale = 0, Fixed, MidiPoly, MidiChannels, Chord, ChordMidi };

    struct Strip
    {
        bool  on = false;
        int   interval = 0;      // graus (Scale) ou semitons (Fixed)
        float gain = 0.5f;       // linear
        float pan = 0.0f;        // -1..1
        int   octave = 0;
        float detuneCents = 0.0f;
        float formantSt = 0.0f;
        float humanize = 0.0f;   // 0..1
    };

    struct Settings
    {
        Mode mode = Mode::Scale;
        std::array<Strip, kStrips> strips {};
        uint16_t scaleMask = 0x0FFF;
        int chordRoot = 0;
        ChordType chordType = ChordType::Major;
        bool openVoicing = false;
        int registerOffset = 0;  // semitons em relacao a voz
        float glideMs = 0.0f;
        bool freeze = false;
        float velocitySens = 0.0f;
    };

    struct Slot
    {
        bool  active = false;
        float midi = 0.0f;       // nota final (com glide), sem detune/humanize
        float gain = 0.0f;
        float pan = 0.0f;
        float formantSt = 0.0f;
        float detuneCents = 0.0f;
        float humanize = 0.0f;
    };

    HarmonyEngine();
    void reset() noexcept;

    /**
        leadTarget: nota alvo inteira da voz principal (-1 se nenhuma)
        leadOutMidi: pitch real da voz corrigida (MIDI fracionario)
        allNotes: notas MIDI seguradas (todas os canais, sem o Key Follow)
        channelNotes: ultima nota por canal 1..4 (-1 = nenhuma) e velocidade
        arpNote: nota do arpejador (-1 = arp desligado/sem nota)
    */
    const std::array<Slot, kSlots>& update (const Settings& s, bool voiced, int leadTarget, float leadOutMidi,
                                            const MidiNoteTracker& allNotes,
                                            const std::array<int, kStrips>& channelNotes,
                                            const std::array<float, kStrips>& channelVel,
                                            int arpNote, float dt) noexcept;

    static bool isMidiMode (Mode m) noexcept { return m == Mode::MidiPoly || m == Mode::MidiChannels || m == Mode::ChordMidi; }

    /** Nota `steps` graus acima/abaixo de `note` dentro da escala (mascara de classes). */
    static int scaleStep (int note, int steps, uint16_t mask) noexcept;

    /** Escolhe ate `count` notas do acorde mais proximas de `center`, evitando `avoid`. Retorna quantas. */
    static int voiceChord (uint16_t chordMask, int center, int avoid, int count, bool open, int* out) noexcept;

private:
    struct SlotState
    {
        int   note = -100000;   // nota inteira alvo (ou intervalo, nos modos relativos)
        float smoothed = 0.0f;  // valor suavizado (glide)
        bool  hasValue = false;
    };

    std::array<SlotState, kSlots> state {};
    std::array<int, kSlots> polyNotes {};   // alocacao estavel de notas no modo MIDI Poly
    std::array<Slot, kSlots> slots {};
    Mode lastMode = Mode::Scale;
};
} // namespace voc::dsp
