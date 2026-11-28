#include "HarmonyEngine.h"
#include <cmath>
#include <algorithm>

namespace voc::dsp
{
namespace { constexpr int kNone = -100000; }

HarmonyEngine::HarmonyEngine() { reset(); }

void HarmonyEngine::reset() noexcept
{
    for (auto& st : state) st = {};
    polyNotes.fill (-1);
    for (auto& sl : slots) sl = {};
}

int HarmonyEngine::scaleStep (int note, int steps, uint16_t mask) noexcept
{
    if ((mask & 0x0FFF) == 0) mask = 0x0FFF;
    auto allowed = [mask] (int n) { return ((mask >> (((n % 12) + 12) % 12)) & 1) != 0; };

    // Garante ponto de partida dentro da escala (a voz pode estar numa nota de passagem)
    int n = note;
    for (int d = 0; d < 12 && ! allowed (n); ++d)
        n = allowed (note - d - 1) ? note - d - 1 : (allowed (note + d + 1) ? note + d + 1 : n);

    const int dir = steps >= 0 ? 1 : -1;
    for (int k = 0; k < std::abs (steps); ++k)
    {
        do { n += dir; } while (! allowed (n));
    }
    return n;
}

int HarmonyEngine::voiceChord (uint16_t chordMask, int center, int avoid, int count, bool open, int* out) noexcept
{
    if ((chordMask & 0x0FFF) == 0 || count <= 0) return 0;

    // Candidatos ordenados por distancia ao centro (empate: acima primeiro)
    int found = 0;
    for (int d = 0; d <= 24 && found < count; ++d)
    {
        for (int sgn : { 1, -1 })
        {
            if (d == 0 && sgn < 0) continue;
            const int n = center + sgn * d;
            if (n == avoid) continue;
            if ((chordMask >> (((n % 12) + 12) % 12)) & 1)
            {
                out[found++] = n;
                if (found == count) break;
            }
        }
    }

    std::sort (out, out + found);
    if (open) // abre o voicing: desce uma oitava as vozes de indice impar (de cima para baixo)
        for (int i = found - 2; i >= 0; i -= 2)
            out[i] -= 12;
    std::sort (out, out + found);
    return found;
}

const std::array<HarmonyEngine::Slot, HarmonyEngine::kSlots>&
HarmonyEngine::update (const Settings& s, bool voiced, int leadTarget, float leadOutMidi,
                       const MidiNoteTracker& allNotes,
                       const std::array<int, kStrips>& channelNotes,
                       const std::array<float, kStrips>& channelVel,
                       int arpNote, float dt) noexcept
{
    if (s.mode != lastMode)
    {
        reset();
        lastMode = s.mode;
    }

    const bool relative = s.mode == Mode::Scale || s.mode == Mode::Fixed;
    const int lead = leadTarget >= 0 ? leadTarget : (int) std::lround (leadOutMidi);

    // ---- 1) Notas alvo inteiras por slot (-1 = slot mudo)
    std::array<int, kSlots> target; target.fill (kNone);
    std::array<float, kSlots> velocity; velocity.fill (1.0f);
    std::array<int, kSlots> stripOf {};
    for (int i = 0; i < kSlots; ++i) stripOf[(size_t) i] = i % kStrips;

    const bool frozen = s.freeze;

    if (! frozen)
    {
        switch (s.mode)
        {
            case Mode::Scale:
            case Mode::Fixed:
                for (int i = 0; i < kStrips; ++i)
                {
                    const auto& st = s.strips[(size_t) i];
                    if (! st.on) continue;
                    const int note = s.mode == Mode::Scale ? scaleStep (lead, st.interval, s.scaleMask)
                                                           : lead + st.interval;
                    target[(size_t) i] = note - lead; // guardado como intervalo (relativo)
                }
                break;

            case Mode::MidiPoly:
            {
                int held[MidiNoteTracker::kMaxNotes]; float vel[MidiNoteTracker::kMaxNotes]; int nh = 0;
                if (arpNote >= 0) { held[0] = arpNote; vel[0] = 1.0f; nh = 1; }
                else
                    for (int i = 0; i < allNotes.numNotes() && nh < kSlots; ++i)
                    { held[nh] = allNotes.noteAt (i); vel[nh] = allNotes.velocityAt (i); ++nh; }

                // libera slots cujas notas foram soltas
                for (auto& pn : polyNotes)
                {
                    bool still = false;
                    for (int k = 0; k < nh; ++k) still |= held[k] == pn;
                    if (! still) pn = -1;
                }
                // aloca notas novas no primeiro slot livre (voz estavel por nota)
                for (int k = 0; k < nh; ++k)
                {
                    bool present = false;
                    for (auto pn : polyNotes) present |= pn == held[k];
                    if (present) continue;
                    for (auto& pn : polyNotes) if (pn < 0) { pn = held[k]; break; }
                }
                for (int i = 0; i < kSlots; ++i)
                {
                    target[(size_t) i] = polyNotes[(size_t) i] >= 0 ? polyNotes[(size_t) i] : kNone;
                    for (int k = 0; k < nh; ++k)
                        if (held[k] == polyNotes[(size_t) i]) velocity[(size_t) i] = vel[k];
                }
                break;
            }

            case Mode::MidiChannels:
                for (int i = 0; i < kStrips; ++i)
                    if (s.strips[(size_t) i].on && channelNotes[(size_t) i] >= 0)
                    {
                        target[(size_t) i] = channelNotes[(size_t) i];
                        velocity[(size_t) i] = channelVel[(size_t) i];
                    }
                break;

            case Mode::Chord:
            case Mode::ChordMidi:
            {
                uint16_t mask = 0;
                if (s.mode == Mode::Chord)
                    mask = chordPitchClassMask (s.chordRoot, s.chordType);
                else
                    for (int i = 0; i < allNotes.numNotes(); ++i)
                        mask = (uint16_t) (mask | (1u << (allNotes.noteAt (i) % 12)));

                int count = 0;
                for (const auto& st : s.strips) count += st.on ? 1 : 0;
                int notes[kStrips] {};
                const int got = voiceChord (mask, lead + s.registerOffset, lead, count, s.openVoicing, notes);

                int k = 0;
                for (int i = 0; i < kStrips && k < got; ++i)
                    if (s.strips[(size_t) i].on)
                        target[(size_t) i] = notes[k++];
                break;
            }
        }
    }

    // ---- 2) Glide + saida
    const float glideCoef = s.glideMs < 1.0f ? 1.0f : 1.0f - std::exp (-dt * 1000.0f / s.glideMs);

    for (int i = 0; i < kSlots; ++i)
    {
        auto& st = state[(size_t) i];
        auto& out = slots[(size_t) i];
        const auto& strip = s.strips[(size_t) stripOf[(size_t) i]];

        if (! frozen)
            st.note = target[(size_t) i];

        const bool stripOk = ! relative || (i < kStrips && strip.on);
        if (st.note == kNone || ! stripOk)
        {
            st.hasValue = false; // proxima nota entra direto, sem glide a partir do nada
            out.active = false;
            out.gain = 0.0f;
            continue;
        }

        const float value = (float) st.note;
        if (! st.hasValue) { st.smoothed = value; st.hasValue = true; }
        else st.smoothed += (value - st.smoothed) * glideCoef;

        const float base = relative ? leadOutMidi + st.smoothed : st.smoothed;
        const float velGain = 1.0f + (velocity[(size_t) i] - 1.0f) * std::clamp (s.velocitySens, 0.0f, 1.0f);

        out.active = voiced || ! relative;
        out.midi = base + 12.0f * (float) strip.octave;
        out.gain = strip.gain * velGain;
        out.pan = strip.pan;
        out.formantSt = strip.formantSt;
        out.detuneCents = strip.detuneCents;
        out.humanize = strip.humanize;
    }

    return slots;
}
} // namespace voc::dsp
