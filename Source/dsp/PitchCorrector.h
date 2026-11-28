#pragma once

#include <cstdint>
#include "Scales.h"

namespace voc::dsp
{
/**
    Calcula o deslocamento de pitch (em semitons) para corrigir a voz.

    - AUTO: quantiza para a nota permitida mais proxima (key + escala), com
      histerese para nao "pular" entre notas vizinhas; se chegar nota MIDI,
      ela assume (comportamento hibrido).
    - MIDI: a nota alvo vem so do MIDI; sem nota segurada, a voz passa natural.
    - Retune speed: 0 ms = hard tune (robotico), ate 400 ms = natural.
    - Humanize: em notas sustentadas o retune vai ficando mais lento,
      preservando vibrato e expressao natural.
    - Trocas de key/escala mudam so o alvo; a transicao segue o retune, sem saltos.
*/
class PitchCorrector
{
public:
    enum class Mode { Auto = 0, Midi = 1 };

    struct Settings
    {
        Mode mode = Mode::Auto;
        uint16_t pitchClassMask = 0x0FFF;
        float retuneMs = 50.0f;      // 0..400
        float humanize = 0.0f;       // 0..1
        float transpose = 0.0f;      // semitons, aplicado depois da correcao
        float amount = 1.0f;         // 0..1 (quanto da correcao aplicar)
    };

    struct Output
    {
        float shiftSemitones = 0.0f; // total aplicado (correcao + transpose)
        int   targetNote     = -1;   // nota alvo atual (-1 = nenhuma)
        bool  correcting     = false;
    };

    void reset() noexcept
    {
        correction = 0.0f; currentTarget = -1; holdSeconds = 0.0f; wasVoiced = false;
        out = {};
    }

    /** Atualiza com o resultado do detector. dt = duracao do sub-bloco em segundos. */
    const Output& update (bool voiced, float detectedMidi, int midiNote,
                          const Settings& s, float dt) noexcept;

    const Output& getOutput() const noexcept { return out; }

private:
    float correction = 0.0f;   // correcao suavizada (semitons)
    int currentTarget = -1;
    float holdSeconds = 0.0f;
    bool wasVoiced = false;
    Output out;
};
} // namespace voc::dsp
