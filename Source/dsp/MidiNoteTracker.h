#pragma once

#include <array>
#include <algorithm>

namespace voc::dsp
{
/** Notas MIDI seguradas, com prioridade para a ultima tocada. Sem alocacao. */
class MidiNoteTracker
{
public:
    static constexpr int kMaxNotes = 16;

    void noteOn (int note, float velocity) noexcept
    {
        noteOff (note);
        if (count == kMaxNotes) // descarta a mais antiga
        {
            std::move (notes.begin() + 1, notes.end(), notes.begin());
            --count;
        }
        notes[(size_t) count++] = { note, velocity };
    }

    void noteOff (int note) noexcept
    {
        for (int i = 0; i < count; ++i)
            if (notes[(size_t) i].note == note)
            {
                std::move (notes.begin() + i + 1, notes.begin() + count, notes.begin() + i);
                --count;
                return;
            }
    }

    void allNotesOff() noexcept { count = 0; }

    bool hasNotes() const noexcept { return count > 0; }
    int  numNotes() const noexcept { return count; }
    int  lastNote() const noexcept { return count > 0 ? notes[(size_t) count - 1].note : -1; }
    int  noteAt (int i) const noexcept { return notes[(size_t) i].note; }
    float velocityAt (int i) const noexcept { return notes[(size_t) i].velocity; }

private:
    struct Held { int note; float velocity; };
    std::array<Held, kMaxNotes> notes {};
    int count = 0;
};
} // namespace voc::dsp
