#include "PitchCorrector.h"
#include <cmath>
#include <algorithm>

namespace voc::dsp
{
namespace
{
    constexpr float kHysteresis      = 0.15f;   // semitons extras antes de trocar de nota
    constexpr float kHumanizeMaxMs   = 350.0f;  // retune extra em notas longas (humanize = 100%)
    constexpr float kHumanizeRampSec = 0.25f;   // tempo segurando a nota ate o humanize agir por completo
    constexpr float kMaxShift        = 24.0f;
}

const PitchCorrector::Output& PitchCorrector::update (bool voiced, float m, int midiNote,
                                                      const Settings& s, float dt) noexcept
{
    if (! voiced)
    {
        // Silencio/consoante: mantem a ultima correcao (o shifter faz crossfade para o seco).
        wasVoiced = false;
        holdSeconds = 0.0f;
        out.correcting = false;
        return out;
    }

    // ---- Nota alvo
    int target = -1;
    if (midiNote >= 0)
        target = midiNote;                         // MIDI assume (modos AUTO e MIDI)
    else if (s.mode == Mode::Auto)
    {
        const bool currentAllowed = currentTarget >= 0
                                 && ((s.pitchClassMask >> (((currentTarget % 12) + 12) % 12)) & 1);
        if (currentAllowed && std::abs (m - (float) currentTarget) < 0.5f + kHysteresis)
            target = currentTarget;
        else
            target = nearestAllowedNote (m, s.pitchClassMask);
    }

    if (target != currentTarget)
        holdSeconds = 0.0f;
    else
        holdSeconds += dt;
    currentTarget = target;

    // ---- Correcao desejada (sem nota alvo = sem correcao)
    float desired = target >= 0 ? ((float) target - m) * std::clamp (s.amount, 0.0f, 1.0f) : 0.0f;
    // Nota MIDI muito distante: dobra por oitavas para ficar dentro de +-24 st
    while (desired >  kMaxShift) desired -= 12.0f;
    while (desired < -kMaxShift) desired += 12.0f;

    // ---- Suavizacao (retune + humanize)
    float tauMs = std::max (0.0f, s.retuneMs);
    tauMs += std::clamp (s.humanize, 0.0f, 1.0f) * kHumanizeMaxMs
           * std::min (1.0f, holdSeconds / kHumanizeRampSec);

    if (! wasVoiced)
        correction = (tauMs < 1.0f) ? desired : 0.0f;  // inicio de frase: comeca natural (ou ja travado no hard tune)

    if (tauMs < 1.0f)
        correction = desired;
    else
        correction += (desired - correction) * (1.0f - std::exp (-dt * 1000.0f / tauMs));

    wasVoiced = true;
    out.shiftSemitones = std::clamp (correction + s.transpose, -kMaxShift, kMaxShift);
    out.targetNote = target;
    out.correcting = target >= 0;
    return out;
}
} // namespace voc::dsp
