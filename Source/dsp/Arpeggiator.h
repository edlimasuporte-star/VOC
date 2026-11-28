#pragma once

#include <array>
#include <algorithm>
#include <cmath>

namespace voc::dsp
{
/**
    Arpejador simples sincronizado ao host: recebe as notas seguradas e devolve
    uma nota por passo. Sem alocacao.
*/
class Arpeggiator
{
public:
    enum class Direction { Up = 0, Down, UpDown, DownUp };

    static constexpr int kMaxSeq = 64;

    /** Duracao de um passo em batidas (semiminimas) para cada opcao de rate. */
    static double stepBeats (int rateIndex) noexcept
    {
        constexpr double beats[] { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 }; // 1/4 1/8 1/8T 1/16 1/16T 1/32
        return beats[std::clamp (rateIndex, 0, 5)];
    }

    void reset() noexcept { freeBeats = 0.0; wasEmpty = true; }

    /**
        notes: notas seguradas (qualquer ordem). octaves: 1..4.
        ppq: posicao do host em batidas (usada se hostPlaying); senao conta internamente.
        Retorna a nota atual ou -1.
    */
    int process (const int* notes, int numNotes, int octaves, Direction dir, int rateIndex,
                 bool hostPlaying, double ppq, double bpm, double seconds) noexcept
    {
        if (numNotes <= 0) { wasEmpty = true; return -1; }

        if (wasEmpty) { freeBeats = 0.0; wasEmpty = false; } // reinicia o padrao no 1o acorde

        std::array<int, 16> sorted {};
        const int k = std::min (numNotes, 16);
        std::copy (notes, notes + k, sorted.begin());
        std::sort (sorted.begin(), sorted.begin() + k);

        octaves = std::clamp (octaves, 1, 4);
        int up[kMaxSeq]; int len = 0;
        for (int o = 0; o < octaves && len < kMaxSeq; ++o)
            for (int i = 0; i < k && len < kMaxSeq; ++i)
                up[len++] = sorted[(size_t) i] + 12 * o;

        int seq[kMaxSeq * 2]; int seqLen = 0;
        switch (dir)
        {
            case Direction::Up:   for (int i = 0; i < len; ++i) seq[seqLen++] = up[i]; break;
            case Direction::Down: for (int i = len - 1; i >= 0; --i) seq[seqLen++] = up[i]; break;
            case Direction::UpDown:
                for (int i = 0; i < len; ++i) seq[seqLen++] = up[i];
                for (int i = len - 2; i >= 1; --i) seq[seqLen++] = up[i];
                break;
            case Direction::DownUp:
                for (int i = len - 1; i >= 0; --i) seq[seqLen++] = up[i];
                for (int i = 1; i < len - 1; ++i) seq[seqLen++] = up[i];
                break;
        }
        if (seqLen == 0) return -1;

        const double step = stepBeats (rateIndex);
        double beatPos;
        if (hostPlaying)
            beatPos = ppq;
        else
        {
            beatPos = freeBeats;
            freeBeats += seconds * (bpm > 1.0 ? bpm : 120.0) / 60.0;
        }

        const auto idx = (long long) std::floor (beatPos / step + 1.0e-9);
        return seq[(size_t) (((idx % seqLen) + seqLen) % seqLen)];
    }

private:
    double freeBeats = 0.0;
    bool wasEmpty = true;
};
} // namespace voc::dsp
