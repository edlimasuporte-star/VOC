#pragma once

#include <cstdint>

namespace voc::dsp
{
// Ordem identica a voc::chordTypeNames() (Parameters.cpp).
enum class ChordType : int
{
    Major = 0, Minor, Dominant7, Major7, Minor7, Sus2, Sus4, Diminished, Augmented, Add9, Minor9, Power, NumTypes
};

/** Mascara de 12 bits relativa a fundamental. */
constexpr uint16_t chordIntervalsMask (ChordType c) noexcept
{
    auto m = [] (std::initializer_list<int> iv) constexpr
    {
        uint16_t r = 0;
        for (int i : iv) r = (uint16_t) (r | (1u << (i % 12)));
        return r;
    };
    switch (c)
    {
        case ChordType::Major:      return m ({ 0, 4, 7 });
        case ChordType::Minor:      return m ({ 0, 3, 7 });
        case ChordType::Dominant7:  return m ({ 0, 4, 7, 10 });
        case ChordType::Major7:     return m ({ 0, 4, 7, 11 });
        case ChordType::Minor7:     return m ({ 0, 3, 7, 10 });
        case ChordType::Sus2:       return m ({ 0, 2, 7 });
        case ChordType::Sus4:       return m ({ 0, 5, 7 });
        case ChordType::Diminished: return m ({ 0, 3, 6 });
        case ChordType::Augmented:  return m ({ 0, 4, 8 });
        case ChordType::Add9:       return m ({ 0, 2, 4, 7 });
        case ChordType::Minor9:     return m ({ 0, 2, 3, 7, 10 });
        case ChordType::Power:      return m ({ 0, 7 });
        default:                    return m ({ 0, 4, 7 });
    }
}

inline uint16_t chordPitchClassMask (int root, ChordType c) noexcept
{
    const uint16_t rel = chordIntervalsMask (c);
    root = ((root % 12) + 12) % 12;
    return (uint16_t) (((rel << root) | (rel >> (12 - root))) & 0x0FFF);
}
} // namespace voc::dsp
