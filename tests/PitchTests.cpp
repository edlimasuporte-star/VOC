#include "PluginProcessor.h"
#include "dsp/PitchDetector.h"
#include "dsp/PitchCorrector.h"
#include "dsp/Scales.h"
#include <random>
#include <chrono>

namespace
{
    constexpr float kTwoPi = 6.28318530718f;

    // Dente de serra com banda limitada (soma de harmonicos), parecido com a voz em riqueza espectral
    void fillSaw (float* out, int n, double sr, float freq, float amp, double& phase)
    {
        const int harmonics = juce::jmax (1, (int) (sr * 0.45 / freq));
        for (int i = 0; i < n; ++i)
        {
            float v = 0.0f;
            for (int h = 1; h <= juce::jmin (harmonics, 30); ++h)
                v += std::sin ((float) (phase * h)) / (float) h;
            out[i] = amp * 0.6f * v;
            phase += kTwoPi * freq / sr;
            if (phase > kTwoPi * 1000.0) phase -= kTwoPi * 1000.0;
        }
    }

    /** Estimador de f0 independente do YIN (autocorrelacao normalizada + parabola). */
    float estimateF0 (const float* x, int n, double sr, float minHz = 60.0f, float maxHz = 1200.0f)
    {
        const int minLag = (int) (sr / maxHz), maxLag = (int) (sr / minHz);
        const int w = n - maxLag - 1;
        std::vector<double> r ((size_t) maxLag + 2, 0.0);
        double e0 = 0.0;
        for (int j = 0; j < w; ++j) e0 += (double) x[j] * x[j];
        for (int lag = minLag; lag <= maxLag + 1; ++lag)
        {
            double acc = 0.0, e1 = 0.0;
            for (int j = 0; j < w; ++j) { acc += (double) x[j] * x[j + lag]; e1 += (double) x[j + lag] * x[j + lag]; }
            r[(size_t) lag] = acc / std::sqrt (e0 * e1 + 1.0e-12);
        }
        // primeiro pico acima de 0.85 do maximo (evita sub-harmonicos)
        double maxR = 0.0;
        for (int lag = minLag; lag <= maxLag; ++lag) maxR = std::max (maxR, r[(size_t) lag]);
        int best = minLag;
        for (int lag = minLag + 1; lag < maxLag; ++lag)
            if (r[(size_t) lag] > 0.85 * maxR && r[(size_t) lag] >= r[(size_t) lag - 1] && r[(size_t) lag] >= r[(size_t) lag + 1])
            { best = lag; break; }
        const double s0 = r[(size_t) best - 1], s1 = r[(size_t) best], s2 = r[(size_t) best + 1];
        const double den = s0 + s2 - 2.0 * s1;
        const double refined = best + (std::abs (den) > 1e-12 ? 0.5 * (s0 - s2) / den : 0.0);
        return (float) (sr / refined);
    }

    float centsBetween (float a, float b) { return 1200.0f * std::log2 (a / b); }

    void setParam (VOCAudioProcessor& p, const juce::String& id, float plainValue)
    {
        auto* param = p.getAPVTS().getParameter (id);
        param->setValueNotifyingHost (param->convertTo0to1 (plainValue));
    }

    /** Roda o plugin com um dente de serra e devolve a f0 medida na saida (ultimos ~170 ms). */
    float runProcessor (VOCAudioProcessor& p, double sr, int block, float inFreq, float seconds,
                        juce::MidiBuffer* firstBlockMidi = nullptr)
    {
        p.setPlayConfigDetails (2, 2, sr, block);
        p.prepareToPlay (sr, block);
        const int total = (int) (sr * seconds);
        const int tailLen = 8192;
        std::vector<float> tail ((size_t) tailLen, 0.0f);
        juce::AudioBuffer<float> buf (2, block);
        double phase = 0.0;
        int written = 0;
        bool first = true;
        while (written < total)
        {
            const int n = juce::jmin (block, total - written);
            juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), 2, n);
            fillSaw (view.getWritePointer (0), n, sr, inFreq, 0.5f, phase);
            view.copyFrom (1, 0, view, 0, 0, n);
            juce::MidiBuffer midi;
            if (first && firstBlockMidi != nullptr) midi = *firstBlockMidi;
            first = false;
            p.processBlock (view, midi);
            for (int i = 0; i < n; ++i)
            {
                const int pos = written + i - (total - tailLen);
                if (pos >= 0) tail[(size_t) pos] = view.getSample (0, i);
            }
            written += n;
        }
        return estimateF0 (tail.data(), tailLen, sr);
    }
}

//==============================================================================
class PitchDetectorTests final : public juce::UnitTest
{
public:
    PitchDetectorTests() : juce::UnitTest ("Pitch detector", "VOC") {}

    void runTest() override
    {
        for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            beginTest ("Accuracy @ " + juce::String (sr) + " Hz");
            for (float f : { 82.4f, 110.0f, 196.0f, 261.6f, 440.0f, 659.3f, 880.0f })
            {
                voc::dsp::PitchDetector d;
                d.prepare (sr);
                d.setRange (55.0f, 1100.0f);
                std::vector<float> x ((size_t) (sr * 0.3));
                double ph = 0.0;
                fillSaw (x.data(), (int) x.size(), sr, f, 0.3f, ph);
                d.process (x.data(), (int) x.size());
                const auto& r = d.getResult();
                expect (r.voiced, "voiced at " + juce::String (f));
                expectLessThan (std::abs (centsBetween (r.frequency, f)), 8.0f);
            }
        }

        beginTest ("Silence and noise are unvoiced");
        {
            voc::dsp::PitchDetector d;
            d.prepare (48000.0);
            std::vector<float> x (24000, 0.0f);
            d.process (x.data(), (int) x.size());
            expect (! d.getResult().voiced);

            std::mt19937 rng (1);
            std::uniform_real_distribution<float> u (-0.3f, 0.3f);
            for (auto& v : x) v = u (rng);
            d.process (x.data(), (int) x.size());
            expect (! d.getResult().voiced, "white noise should be unvoiced");
        }
    }
};

//==============================================================================
class ScaleAndCorrectorTests final : public juce::UnitTest
{
public:
    ScaleAndCorrectorTests() : juce::UnitTest ("Scales and corrector", "VOC") {}

    void runTest() override
    {
        using namespace voc::dsp;

        beginTest ("Pitch class masks");
        expectEquals ((int) pitchClassMask (0, ScaleType::Major, 0), 0b101010110101);
        // C# menor = C#, D#, E, F#, G#, A, B
        const auto csm = pitchClassMask (1, ScaleType::Minor, 0);
        for (int pc : { 1, 3, 4, 6, 8, 9, 11 }) expect ((csm >> pc) & 1);
        for (int pc : { 0, 2, 5, 7, 10 }) expect (! ((csm >> pc) & 1));
        expectEquals ((int) pitchClassMask (5, ScaleType::Custom, 0b1), 1); // Custom ignora a key

        beginTest ("Nearest allowed note");
        const auto cmaj = pitchClassMask (0, ScaleType::Major, 0);
        expectEquals (nearestAllowedNote (61.3f, cmaj), 62);
        expectEquals (nearestAllowedNote (60.9f, cmaj), 60);
        expectEquals (nearestAllowedNote (66.2f, cmaj), 67); // G (0.8) mais perto que F (1.2)

        beginTest ("Hard tune snaps instantly; retune glides");
        PitchCorrector c;
        PitchCorrector::Settings s;
        s.pitchClassMask = cmaj;
        s.retuneMs = 0.0f;
        auto o = c.update (true, 68.6f, -1, s, 0.001f);   // G#4 + 60 cents -> A4 (69)
        expectEquals (o.targetNote, 69);
        expectWithinAbsoluteError (o.shiftSemitones, 0.4f, 1.0e-4f);

        c.reset();
        s.retuneMs = 100.0f;
        c.update (true, 68.6f, -1, s, 0.001f);
        o = c.update (true, 68.6f, -1, s, 0.010f);
        expect (o.shiftSemitones > 0.0f && o.shiftSemitones < 0.2f, "should still be gliding");

        beginTest ("MIDI note takes over; MIDI mode without notes = natural");
        c.reset();
        s.retuneMs = 0.0f;
        o = c.update (true, 60.2f, 64, s, 0.001f);
        expectEquals (o.targetNote, 64);
        expectWithinAbsoluteError (o.shiftSemitones, 3.8f, 1.0e-4f);
        c.reset();
        s.mode = PitchCorrector::Mode::Midi;
        o = c.update (true, 60.2f, -1, s, 0.001f);
        expectEquals (o.targetNote, -1);
        expectWithinAbsoluteError (o.shiftSemitones, 0.0f, 1.0e-4f);
    }
};

//==============================================================================
class AutoTuneProcessorTests final : public juce::UnitTest
{
public:
    AutoTuneProcessorTests() : juce::UnitTest ("Auto-tune end to end", "VOC") {}

    void runTest() override
    {
        beginTest ("Reported latency <= 10 ms");
        {
            VOCAudioProcessor p;
            p.setPlayConfigDetails (2, 2, 48000.0, 128);
            p.prepareToPlay (48000.0, 128);
            expectLessOrEqual (p.getLatencySamples(), 480);
            expectGreaterThan (p.getLatencySamples(), 0);
        }

        for (double sr : { 44100.0, 48000.0, 96000.0 })
            for (int block : { 32, 128, 1024 })
            {
                beginTest ("Hard tune 430 Hz -> A4 (C major) @ " + juce::String (sr) + " / " + juce::String (block));
                VOCAudioProcessor p;
                setParam (p, "retune", 0.0f);
                const float f = runProcessor (p, sr, block, 430.0f, 1.0f);
                logMessage ("   output f0 = " + juce::String (f, 2) + " Hz");
                expectLessThan (std::abs (centsBetween (f, 440.0f)), 12.0f);
            }

        beginTest ("Key change retargets (A minor keeps A, C# major moves 430 Hz to G#)");
        {
            VOCAudioProcessor p;
            setParam (p, "retune", 0.0f);
            setParam (p, "key", 1.0f);   // C#
            setParam (p, "scale", 0.0f); // Major: C# D# F F# G# A# C -> 430 Hz fica mais perto de G# (415.3)
            const float f = runProcessor (p, 48000.0, 256, 430.0f, 1.0f);
            logMessage ("   output f0 = " + juce::String (f, 2) + " Hz");
            expectLessThan (std::abs (centsBetween (f, 415.30f)), 12.0f);
        }

        beginTest ("MIDI mode follows the keyboard (E4)");
        {
            VOCAudioProcessor p;
            setParam (p, "retune", 0.0f);
            setParam (p, "mode", 1.0f);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100), 0);
            const float f = runProcessor (p, 48000.0, 128, 262.0f, 1.0f, &midi);
            logMessage ("   output f0 = " + juce::String (f, 2) + " Hz");
            expectLessThan (std::abs (centsBetween (f, 329.63f)), 12.0f);
        }

        beginTest ("Transpose +7 and -12 (chromatic)");
        for (int st : { 7, -12 })
        {
            VOCAudioProcessor p;
            setParam (p, "retune", 0.0f);
            setParam (p, "scale", 3.0f); // Chromatic
            setParam (p, "transpose", (float) st);
            const float f = runProcessor (p, 48000.0, 128, 220.0f, 1.0f);
            const float expected = 220.0f * std::exp2 ((float) st / 12.0f);
            logMessage ("   transpose " + juce::String (st) + ": " + juce::String (f, 2) + " Hz (expected " + juce::String (expected, 2) + ")");
            expectLessThan (std::abs (centsBetween (f, expected)), 15.0f);
        }

        beginTest ("Key Follow MIDI (channel 16) sets the key");
        {
            VOCAudioProcessor p;
            setParam (p, "retune", 0.0f);
            setParam (p, "keyFollow", 1.0f);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (16, 61, (juce::uint8) 100), 0); // C#
            // 277 Hz = C#4: em C maior seria corrigido para C ou D; em C# maior fica em C#
            const float f = runProcessor (p, 48000.0, 128, 277.18f, 0.6f, &midi);
            logMessage ("   output f0 = " + juce::String (f, 2) + " Hz");
            expectLessThan (std::abs (centsBetween (f, 277.18f)), 12.0f);
        }

        beginTest ("Hard tune on a gliding, vibrato voice: stable notes, no clicks");
        {
            constexpr double sr = 48000.0;
            constexpr int block = 128;
            VOCAudioProcessor p;
            setParam (p, "retune", 0.0f);
            setParam (p, "scale", 3.0f); // Chromatic: alvo = semitom mais proximo
            p.setPlayConfigDetails (2, 2, sr, block);
            p.prepareToPlay (sr, block);

            const int total = (int) (sr * 3.0);
            std::vector<float> in ((size_t) total), out ((size_t) total);
            double ph = 0.0;
            for (int i = 0; i < total; ++i)
            {
                const double tt = i / sr;
                // desliza 200 -> 300 Hz em 3 s com vibrato de +-25 cents a 5.5 Hz
                const double base = 200.0 * std::pow (1.5, tt / 3.0);
                const double f = base * std::pow (2.0, 0.25 / 12.0 * std::sin (kTwoPi * 5.5 * tt));
                float v = 0.0f;
                for (int h = 1; h <= 20; ++h) v += std::sin ((float) (ph * h)) / (float) h;
                in[(size_t) i] = 0.3f * v;
                ph += kTwoPi * f / sr;
            }

            juce::AudioBuffer<float> buf (2, block);
            for (int start = 0; start < total; start += block)
            {
                for (int ch = 0; ch < 2; ++ch)
                    buf.copyFrom (ch, 0, in.data() + start, block);
                juce::MidiBuffer midi;
                p.processBlock (buf, midi);
                std::copy (buf.getReadPointer (0), buf.getReadPointer (0) + block, out.data() + start);
            }

            // 1) Em cada janela de ~43 ms a f0 de saida deve estar perto de um semitom exato
            int windows = 0, offGrid = 0;
            for (int start = (int) (sr * 0.3); start + 2048 < total; start += 2048)
            {
                const float f = estimateF0 (out.data() + start, 2048, sr, 150.0f, 400.0f);
                const float midi = 69.0f + 12.0f * std::log2 (f / 440.0f);
                const float dev = std::abs (midi - std::round (midi)) * 100.0f;
                ++windows;
                if (dev > 20.0f) ++offGrid; // janelas que pegam uma troca de nota podem desviar
            }
            logMessage ("   windows off the semitone grid: " + juce::String (offGrid) + " / " + juce::String (windows));
            expectLessThan ((float) offGrid / (float) windows, 0.2f);

            // 2) Sem cliques: o maior salto entre amostras nao pode explodir em relacao a entrada
            float maxStepIn = 0.0f, maxStepOut = 0.0f;
            for (int i = (int) (sr * 0.3); i < total; ++i)
            {
                maxStepIn  = std::max (maxStepIn,  std::abs (in[(size_t) i]  - in[(size_t) i - 1]));
                maxStepOut = std::max (maxStepOut, std::abs (out[(size_t) i] - out[(size_t) i - 1]));
            }
            logMessage ("   max sample step in/out: " + juce::String (maxStepIn, 4) + " / " + juce::String (maxStepOut, 4));
            expectLessThan (maxStepOut, maxStepIn * 2.5f);
        }

        beginTest ("Output stays finite and bounded with noise + silence");
        {
            VOCAudioProcessor p;
            p.setPlayConfigDetails (2, 2, 48000.0, 333);
            p.prepareToPlay (48000.0, 333);
            std::mt19937 rng (7);
            std::uniform_real_distribution<float> u (-0.5f, 0.5f);
            juce::AudioBuffer<float> buf (2, 333);
            float peak = 0.0f;
            for (int b = 0; b < 300; ++b)
            {
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < 333; ++i)
                        buf.setSample (ch, i, (b / 50) % 2 == 0 ? u (rng) : 0.0f);
                juce::MidiBuffer midi;
                p.processBlock (buf, midi);
                for (int i = 0; i < 333; ++i)
                {
                    expect (std::isfinite (buf.getSample (0, i)));
                    peak = std::max (peak, std::abs (buf.getSample (0, i)));
                }
            }
            expectLessThan (peak, 2.0f);
        }

        beginTest ("CPU: real-time factor (48 kHz, 128 samples, stereo)");
        {
            VOCAudioProcessor p;
            p.setPlayConfigDetails (2, 2, 48000.0, 128);
            p.prepareToPlay (48000.0, 128);
            juce::AudioBuffer<float> buf (2, 128);
            double ph = 0.0;
            const int blocks = (int) (48000.0 * 10.0 / 128.0); // 10 s de audio
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < blocks; ++b)
            {
                fillSaw (buf.getWritePointer (0), 128, 48000.0, 233.0f, 0.4f, ph);
                buf.copyFrom (1, 0, buf, 0, 0, 128);
                juce::MidiBuffer midi;
                p.processBlock (buf, midi);
            }
            const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            const double load = secs / 10.0 * 100.0;
            logMessage ("   CPU load: " + juce::String (load, 2) + " % of one core");
            expectLessThan (load, 50.0); // limite folgado (CI compartilhado); meta real < 15% com o motor completo
        }
    }
};

static PitchDetectorTests pitchDetectorTests;
static ScaleAndCorrectorTests scaleAndCorrectorTests;
static AutoTuneProcessorTests autoTuneProcessorTests;
