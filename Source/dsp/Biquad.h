#pragma once

#include <cmath>

namespace voc::dsp
{
// Biquad simples (Direct Form II Transposed), coeficientes RBJ. Sem alocacao.
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1 = 0, z2 = 0;

    void reset() noexcept { z1 = z2 = 0.0f; }

    inline float process (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void setLowPass (double sr, double freq, double q) noexcept
    {
        const double w = 2.0 * 3.14159265358979323846 * freq / sr;
        const double c = std::cos (w), alpha = std::sin (w) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = (float) ((1.0 - c) * 0.5 / a0);
        b1 = (float) ((1.0 - c) / a0);
        b2 = b0;
        a1 = (float) (-2.0 * c / a0);
        a2 = (float) ((1.0 - alpha) / a0);
    }

    /** Shelf grave (RBJ, S = 1). */
    void setLowShelf (double sr, double freq, double gainDb) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * 3.14159265358979323846 * freq / sr;
        const double c = std::cos (w), sn = std::sin (w);
        const double alpha = sn / 2.0 * std::sqrt (2.0);
        const double sa = 2.0 * std::sqrt (A) * alpha;
        const double a0 = (A + 1) + (A - 1) * c + sa;
        b0 = (float) (A * ((A + 1) - (A - 1) * c + sa) / a0);
        b1 = (float) (2 * A * ((A - 1) - (A + 1) * c) / a0);
        b2 = (float) (A * ((A + 1) - (A - 1) * c - sa) / a0);
        a1 = (float) (-2 * ((A - 1) + (A + 1) * c) / a0);
        a2 = (float) (((A + 1) + (A - 1) * c - sa) / a0);
    }

    /** Shelf agudo (RBJ, S = 1). */
    void setHighShelf (double sr, double freq, double gainDb) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * 3.14159265358979323846 * freq / sr;
        const double c = std::cos (w), sn = std::sin (w);
        const double alpha = sn / 2.0 * std::sqrt (2.0);
        const double sa = 2.0 * std::sqrt (A) * alpha;
        const double a0 = (A + 1) - (A - 1) * c + sa;
        b0 = (float) (A * ((A + 1) + (A - 1) * c + sa) / a0);
        b1 = (float) (-2 * A * ((A - 1) + (A + 1) * c) / a0);
        b2 = (float) (A * ((A + 1) + (A - 1) * c - sa) / a0);
        a1 = (float) (2 * ((A - 1) - (A + 1) * c) / a0);
        a2 = (float) (((A + 1) - (A - 1) * c - sa) / a0);
    }

    /** Passa-banda com ganho 0 dB no centro. */
    void setBandPass (double sr, double freq, double q) noexcept
    {
        const double w = 2.0 * 3.14159265358979323846 * freq / sr;
        const double c = std::cos (w), alpha = std::sin (w) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = (float) (alpha / a0);
        b1 = 0.0f;
        b2 = (float) (-alpha / a0);
        a1 = (float) (-2.0 * c / a0);
        a2 = (float) ((1.0 - alpha) / a0);
    }

    void setHighPass (double sr, double freq, double q) noexcept
    {
        const double w = 2.0 * 3.14159265358979323846 * freq / sr;
        const double c = std::cos (w), alpha = std::sin (w) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = (float) ((1.0 + c) * 0.5 / a0);
        b1 = (float) (-(1.0 + c) / a0);
        b2 = b0;
        a1 = (float) (-2.0 * c / a0);
        a2 = (float) ((1.0 - alpha) / a0);
    }
};
} // namespace voc::dsp
