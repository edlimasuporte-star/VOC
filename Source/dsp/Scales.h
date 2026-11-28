#pragma once

#include <array>
#include <cstdint>

namespace voc::dsp
{
// Ordem identica a voc::scaleNames() (Parameters.cpp).
enum class ScaleType : int
{
    Major = 0, Minor, HarmonicMinor, Chromatic, MajorPentatonic, MinorPentatonic,
    Dorian, Phrygian, Lydian, Mixolydian, Locrian, Custom, NumScales
};

/** Mascara de 12 bits (bit 0 = tonica) com os graus de cada escala. */
constexpr uint16_t scaleIntervalsMask (ScaleType s) noexcept
{
    auto m = [] (std::initializer_list<int> iv) constexpr
    {
        uint16_t r = 0;
        for (int i : iv) r = (uint16_t) (r | (1u << i));
        return r;
    };

    switch (s)
    {
        case ScaleType::Major:           return m ({ 0, 2, 4, 5, 7, 9, 11 });
        case ScaleType::Minor:           return m ({ 0, 2, 3, 5, 7, 8, 10 });
        case ScaleType::HarmonicMinor:   return m ({ 0, 2, 3, 5, 7, 8, 11 });
        case ScaleType::Chromatic:       return 0x0FFF;
        case ScaleType::MajorPentatonic: return m ({ 0, 2, 4, 7, 9 });
        case ScaleType::MinorPentatonic: return m ({ 0, 3, 5, 7, 10 });
        case ScaleType::Dorian:          return m ({ 0, 2, 3, 5, 7, 9, 10 });
        case ScaleType::Phrygian:        return m ({ 0, 1, 3, 5, 7, 8, 10 });
        case ScaleType::Lydian:          return m ({ 0, 2, 4, 6, 7, 9, 11 });
        case ScaleType::Mixolydian:      return m ({ 0, 2, 4, 5, 7, 9, 10 });
        case ScaleType::Locrian:         return m ({ 0, 1, 3, 5, 6, 8, 10 });
        default:                         return 0x0FFF;
    }
}

/**
    Mascara de classes de altura absolutas (bit 0 = C, bit 11 = B) para key + escala.
    Na escala Custom, `customAbsoluteMask` ja vem em classes absolutas (teclas C..B).
*/
inline uint16_t pitchClassMask (int key, ScaleType scale, uint16_t customAbsoluteMask) noexcept
{
    if (scale == ScaleType::Custom)
        return (customAbsoluteMask & 0x0FFF) != 0 ? (uint16_t) (customAbsoluteMask & 0x0FFF) : (uint16_t) 0x0FFF;

    const uint16_t rel = scaleIntervalsMask (scale);
    key = ((key % 12) + 12) % 12;
    return (uint16_t) (((rel << key) | (rel >> (12 - key))) & 0x0FFF);
}

/** Nota permitida mais proxima de uma nota MIDI fracionaria. */
inline int nearestAllowedNote (float midi, uint16_t mask) noexcept
{
    if ((mask & 0x0FFF) == 0) mask = 0x0FFF;
    const int base = (int) (midi + 0.5f) - (midi < -0.5f ? 1 : 0);
    int best = base;
    float bestDist = 1.0e9f;
    for (int d = -6; d <= 6; ++d)
    {
        const int n = base + d;
        const int pc = ((n % 12) + 12) % 12;
        if ((mask >> pc) & 1)
        {
            const float dist = midi > (float) n ? midi - (float) n : (float) n - midi;
            if (dist < bestDist) { bestDist = dist; best = n; }
        }
    }
    return best;
}
} // namespace voc::dsp
