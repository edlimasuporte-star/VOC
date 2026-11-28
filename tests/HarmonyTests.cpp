#include "PluginProcessor.h"
#include "dsp/HarmonyEngine.h"
#include <functional>
#include <chrono>

namespace
{
    constexpr double kSr = 48000.0;
    constexpr float kTwoPi = 6.28318530718f;

    float midiToHz (float m) { return 440.0f * std::exp2 ((m - 69.0f) / 12.0f); }
    float cents (float a, float b) { return 1200.0f * std::log2 (a / b); }

    void setP (VOCAudioProcessor& p, const juce::String& id, float v)
    {
        auto* prm = p.getAPVTS().getParameter (id);
        jassert (prm != nullptr);
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    }

    /** Roda o plugin com um dente de serra de frequencia fixa; callback injeta MIDI por bloco. */
    std::vector<float> run (VOCAudioProcessor& p, float inHz, double seconds, int block = 128,
                            std::function<void (int, juce::MidiBuffer&)> perBlock = {})
    {
        p.setPlayConfigDetails (2, 2, kSr, block);
        p.prepareToPlay (kSr, block);
        const int total = (int) (kSr * seconds);
        std::vector<float> out ((size_t) total);
        juce::AudioBuffer<float> buf (2, block);
        double ph = 0.0;
        int b = 0;
        for (int start = 0; start < total; start += block, ++b)
        {
            const int n = juce::jmin (block, total - start);
            juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), 2, n);
            for (int i = 0; i < n; ++i)
            {
                float v = 0.0f;
                for (int h = 1; h <= 20; ++h) v += std::sin ((float) (ph * h)) / (float) h;
                view.setSample (0, i, 0.3f * v);
                ph += kTwoPi * inHz / kSr;
                if (ph > kTwoPi * 1000.0) ph -= kTwoPi * 1000.0;
            }
            view.copyFrom (1, 0, view, 0, 0, n);
            juce::MidiBuffer midi;
            if (perBlock) perBlock (b, midi);
            p.processBlock (view, midi);
            std::copy (view.getReadPointer (0), view.getReadPointer (0) + n, out.data() + start);
        }
        return out;
    }

    /** Energia normalizada (Goertzel) na frequencia f, numa janela Hann. */
    float energyAt (const std::vector<float>& x, int start, int len, float f)
    {
        const double w = 2.0 * juce::MathConstants<double>::pi * f / kSr;
        const double coeff = 2.0 * std::cos (w);
        double s1 = 0.0, s2 = 0.0;
        for (int i = 0; i < len; ++i)
        {
            const double win = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * i / (len - 1));
            const double s0 = x[(size_t) (start + i)] * win + coeff * s1 - s2;
            s2 = s1; s1 = s0;
        }
        return (float) ((s1 * s1 + s2 * s2 - coeff * s1 * s2) / ((double) len * len));
    }

    /** f0 dominante por autocorrelacao (mesmo metodo dos testes de afinacao). */
    float f0Of (const std::vector<float>& x, int start, int len, float minHz = 80.0f, float maxHz = 1200.0f)
    {
        const int minLag = (int) (kSr / maxHz), maxLag = (int) (kSr / minHz);
        const int w = len - maxLag - 1;
        std::vector<double> r ((size_t) maxLag + 2, 0.0);
        const float* d = x.data() + start;
        double e0 = 0.0;
        for (int j = 0; j < w; ++j) e0 += (double) d[j] * d[j];
        double maxR = 0.0;
        for (int lag = minLag; lag <= maxLag + 1; ++lag)
        {
            double acc = 0.0, e1 = 0.0;
            for (int j = 0; j < w; ++j) { acc += (double) d[j] * d[j + lag]; e1 += (double) d[j + lag] * d[j + lag]; }
            r[(size_t) lag] = acc / std::sqrt (e0 * e1 + 1e-12);
            if (lag <= maxLag) maxR = std::max (maxR, r[(size_t) lag]);
        }
        int best = minLag;
        for (int lag = minLag + 1; lag < maxLag; ++lag)
            if (r[(size_t) lag] > 0.85 * maxR && r[(size_t) lag] >= r[(size_t) lag - 1] && r[(size_t) lag] >= r[(size_t) lag + 1])
            { best = lag; break; }
        const double s0 = r[(size_t) best - 1], s1 = r[(size_t) best], s2 = r[(size_t) best + 1];
        const double den = s0 + s2 - 2.0 * s1;
        return (float) (kSr / (best + (std::abs (den) > 1e-12 ? 0.5 * (s0 - s2) / den : 0.0)));
    }

    float rms (const std::vector<float>& x, int start, int len)
    {
        double s = 0.0;
        for (int i = 0; i < len; ++i) s += (double) x[(size_t) (start + i)] * x[(size_t) (start + i)];
        return (float) std::sqrt (s / len);
    }

    /** Configuracao base: hard tune, voz principal muda, harmonia a 100%, so a voz 1 ligada. */
    void soloHarmony (VOCAudioProcessor& p, int mode)
    {
        setP (p, "retune", 0.0f);
        setP (p, "leadLevel", -60.0f);
        setP (p, "harmony", 100.0f);
        setP (p, "harmonyMode", (float) mode);
        setP (p, "harmonyGlide", 0.0f);
        for (int v = 1; v <= 4; ++v)
        {
            setP (p, voc::voiceParamID (v, "On"), v == 1 ? 1.0f : 0.0f);
            setP (p, voc::voiceParamID (v, "Humanize"), 0.0f);
            setP (p, voc::voiceParamID (v, "Pan"), 0.0f);
            setP (p, voc::voiceParamID (v, "Level"), 0.0f);
        }
    }

    juce::MidiMessage on (int ch, int note)  { return juce::MidiMessage::noteOn (ch, note, (juce::uint8) 127); }
    juce::MidiMessage off (int ch, int note) { return juce::MidiMessage::noteOff (ch, note); }
}

//==============================================================================
class HarmonyEngineUnitTests final : public juce::UnitTest
{
public:
    HarmonyEngineUnitTests() : juce::UnitTest ("Harmony engine logic", "VOC") {}

    void runTest() override
    {
        using HE = voc::dsp::HarmonyEngine;
        const uint16_t cmaj = 0b101010110101;

        beginTest ("Scale steps");
        expectEquals (HE::scaleStep (69, 2, cmaj), 72);   // A -> C (3a menor diatonica)
        expectEquals (HE::scaleStep (60, 2, cmaj), 64);   // C -> E (3a maior)
        expectEquals (HE::scaleStep (60, 4, cmaj), 67);   // C -> G (5a)
        expectEquals (HE::scaleStep (60, 7, cmaj), 72);   // oitava
        expectEquals (HE::scaleStep (60, -3, cmaj), 55);  // C -> G abaixo (4a abaixo)
        expectEquals (HE::scaleStep (61, 2, cmaj), 64);   // C# fora da escala: parte de C

        beginTest ("Chord voicing");
        int notes[4];
        const int got = HE::voiceChord (voc::dsp::chordPitchClassMask (0, voc::dsp::ChordType::Major), 64, 64, 2, false, notes);
        expectEquals (got, 2);
        expectEquals (notes[0], 60);
        expectEquals (notes[1], 67);
    }
};

//==============================================================================
class HarmonizerTests final : public juce::UnitTest
{
public:
    HarmonizerTests() : juce::UnitTest ("Harmonizer end to end", "VOC") {}

    void expectF0 (const std::vector<float>& out, float expectedHz, float tolCents = 15.0f, float minHz = 80.0f)
    {
        const int len = 8192;
        const float f = f0Of (out, (int) out.size() - len, len, minHz);
        logMessage ("   f0 = " + juce::String (f, 2) + " Hz (expected " + juce::String (expectedHz, 2) + ")");
        expectLessThan (std::abs (cents (f, expectedHz)), tolCents);
    }

    /** Verifica que as frequencias pedidas tem energia muito acima de uma frequencia de controle. */
    void expectNotes (const std::vector<float>& out, std::initializer_list<float> freqs, std::initializer_list<float> absent = {})
    {
        const int len = 16384, start = (int) out.size() - len;
        float minPresent = 1.0e9f;
        for (float f : freqs) minPresent = std::min (minPresent, energyAt (out, start, len, f));
        for (float f : freqs)
            logMessage ("   energy @" + juce::String (f, 1) + " = " + juce::String (10.0f * std::log10 (energyAt (out, start, len, f) + 1e-20f), 1) + " dB");
        for (float f : absent)
        {
            const float e = energyAt (out, start, len, f);
            logMessage ("   energy @" + juce::String (f, 1) + " (absent) = " + juce::String (10.0f * std::log10 (e + 1e-20f), 1) + " dB");
            expectLessThan (e, minPresent * 0.1f); // >= 10 dB abaixo
        }
        expectGreaterThan (minPresent, 1.0e-6f);
    }

    void runTest() override
    {
        beginTest ("Scale mode: A4 + 3rd up in C major = C5");
        {
            VOCAudioProcessor p; soloHarmony (p, 0);
            setP (p, "v1Interval", 2.0f);
            expectF0 (run (p, 440.0f, 1.0), midiToHz (72.0f));
        }

        beginTest ("Fixed mode: +7 and -1 semitones");
        for (int st : { 7, -1 })
        {
            VOCAudioProcessor p; soloHarmony (p, 1);
            setP (p, "scale", 3.0f);
            setP (p, "v1Interval", (float) st);
            expectF0 (run (p, 220.0f, 1.0), 220.0f * std::exp2 (st / 12.0f));
        }

        beginTest ("Octave and formant per voice keep the pitch");
        {
            VOCAudioProcessor p; soloHarmony (p, 1);
            setP (p, "scale", 3.0f);
            setP (p, "v1Interval", 0.0f);
            setP (p, "v1Octave", 1.0f);
            setP (p, "v1Formant", -4.0f);
            expectF0 (run (p, 220.0f, 1.0), 440.0f);
        }

        beginTest ("Scale mode stack: lead + 3rd + 5th");
        {
            VOCAudioProcessor p; soloHarmony (p, 0);
            setP (p, "leadLevel", 0.0f);
            setP (p, "v2On", 1.0f);
            setP (p, "v1Interval", 2.0f);
            setP (p, "v2Interval", 4.0f);
            // A4 em C maior: lead A4, 3a = C5, 5a = E5
            expectNotes (run (p, 440.0f, 1.2), { 440.0f, midiToHz (72), midiToHz (76) }, { midiToHz (74) });
        }

        beginTest ("MIDI Poly: one note, then a C major triad");
        {
            VOCAudioProcessor p; soloHarmony (p, 2);
            expectF0 (run (p, 300.0f, 1.0, 128, [] (int b, juce::MidiBuffer& m) { if (b == 0) m.addEvent (on (1, 67), 0); }),
                      midiToHz (67));
        }
        {
            VOCAudioProcessor p; soloHarmony (p, 2);
            auto out = run (p, 300.0f, 1.2, 128, [] (int b, juce::MidiBuffer& m)
            {
                if (b == 0) { m.addEvent (on (1, 60), 0); m.addEvent (on (1, 64), 0); m.addEvent (on (1, 67), 0); }
            });
            expectNotes (out, { midiToHz (60), midiToHz (64), midiToHz (67) }, { midiToHz (62) });
        }

        beginTest ("MIDI Channels: voice 2 follows channel 2");
        {
            VOCAudioProcessor p; soloHarmony (p, 3);
            setP (p, "v2On", 1.0f);
            auto out = run (p, 300.0f, 1.0, 128, [] (int b, juce::MidiBuffer& m) { if (b == 0) m.addEvent (on (2, 72), 0); });
            expectF0 (out, midiToHz (72));
        }

        beginTest ("Chord mode: C major around E4 -> C4 + G4");
        {
            VOCAudioProcessor p; soloHarmony (p, 4);
            setP (p, "v2On", 1.0f);
            setP (p, "chordRoot", 0.0f);
            setP (p, "chordType", 0.0f);
            expectNotes (run (p, midiToHz (64), 1.2), { midiToHz (60), midiToHz (67) }, { midiToHz (62) });
        }

        beginTest ("Chord MIDI: A minor from the keyboard around E4 -> C4 + A4");
        {
            VOCAudioProcessor p; soloHarmony (p, 5);
            setP (p, "v2On", 1.0f);
            auto out = run (p, midiToHz (64), 1.2, 128, [] (int b, juce::MidiBuffer& m)
            {
                if (b == 0) { m.addEvent (on (1, 45), 0); m.addEvent (on (1, 48), 0); m.addEvent (on (1, 52), 0); }
            });
            expectNotes (out, { midiToHz (60), midiToHz (69) }, { midiToHz (62) });
        }

        beginTest ("Freeze holds the harmony after the MIDI note is released");
        {
            VOCAudioProcessor p; soloHarmony (p, 2);
            auto out = run (p, 300.0f, 1.5, 128, [&p] (int b, juce::MidiBuffer& m)
            {
                if (b == 0) m.addEvent (on (1, 67), 0);
                if (b == 200) setP (p, "harmonyFreeze", 1.0f);
                if (b == 250) m.addEvent (off (1, 67), 0);
            });
            expectF0 (out, midiToHz (67));
        }

        beginTest ("Lead formant shift keeps pitch and level");
        {
            VOCAudioProcessor ref; setP (ref, "retune", 0.0f);
            auto a = run (ref, 440.0f, 1.0);
            VOCAudioProcessor p; setP (p, "retune", 0.0f); setP (p, "formant", 5.0f);
            auto b = run (p, 440.0f, 1.0);
            expectF0 (b, 440.0f);
            const float ra = rms (a, 24000, 20000), rb = rms (b, 24000, 20000);
            logMessage ("   level change: " + juce::String (20.0f * std::log10 (rb / ra), 2) + " dB");
            expectLessThan (std::abs (20.0f * std::log10 (rb / ra)), 6.0f);
            // formantes acima = mais energia em harmonicos altos
            const float hiA = energyAt (a, 24000, 16384, 440.0f * 7.0f) / energyAt (a, 24000, 16384, 440.0f);
            const float hiB = energyAt (b, 24000, 16384, 440.0f * 7.0f) / energyAt (b, 24000, 16384, 440.0f);
            expectGreaterThan (hiB, hiA);
        }

        beginTest ("Arpeggiator: C-E-G up, 1/8 at 120 BPM (free run)");
        {
            VOCAudioProcessor p; soloHarmony (p, 2);
            setP (p, "arpMode", 1.0f);
            setP (p, "arpRate", 1.0f); // 1/8 = 0.25 s a 120 BPM
            auto out = run (p, 300.0f, 1.2, 128, [] (int b, juce::MidiBuffer& m)
            {
                if (b == 0) { m.addEvent (on (1, 60), 0); m.addEvent (on (1, 64), 0); m.addEvent (on (1, 67), 0); }
            });
            const float expected[] { midiToHz (60), midiToHz (64), midiToHz (67), midiToHz (60) };
            const int lat = p.getLatencySamples();
            for (int step = 0; step < 4; ++step)
            {
                const int start = (int) (step * 0.25 * kSr) + lat + 3000;
                const float f = f0Of (out, start, 6000, 150.0f, 600.0f);
                logMessage ("   step " + juce::String (step) + ": " + juce::String (f, 1) + " Hz");
                expectLessThan (std::abs (cents (f, expected[step])), 25.0f);
            }
        }

        beginTest ("Choir 8 x 4 voices: finite, bounded");
        {
            VOCAudioProcessor p; soloHarmony (p, 0);
            for (int v = 1; v <= 4; ++v) setP (p, voc::voiceParamID (v, "On"), 1.0f);
            setP (p, "choirSize", 8.0f);
            setP (p, "leadLevel", 0.0f);
            auto out = run (p, 330.0f, 1.0);
            float peak = 0.0f; bool finite = true;
            for (float v : out) { finite &= std::isfinite (v); peak = std::max (peak, std::abs (v)); }
            expect (finite);
            logMessage ("   peak = " + juce::String (peak, 3));
            expectLessThan (peak, 4.0f);
        }

        beginTest ("CPU: lead + 4 harmony voices (choir 1 and 4)");
        for (int choir : { 1, 4 })
        {
            VOCAudioProcessor p; soloHarmony (p, 0);
            for (int v = 1; v <= 4; ++v) { setP (p, voc::voiceParamID (v, "On"), 1.0f); setP (p, voc::voiceParamID (v, "Humanize"), 30.0f); }
            setP (p, "leadLevel", 0.0f);
            setP (p, "choirSize", (float) choir);
            p.setPlayConfigDetails (2, 2, kSr, 128);
            p.prepareToPlay (kSr, 128);
            juce::AudioBuffer<float> buf (2, 128);
            double ph = 0.0;
            const int blocks = (int) (kSr * 10.0 / 128.0);
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < blocks; ++b)
            {
                for (int i = 0; i < 128; ++i)
                {
                    float v = 0.0f;
                    for (int h = 1; h <= 8; ++h) v += std::sin ((float) (ph * h)) / (float) h;
                    buf.setSample (0, i, 0.3f * v);
                    ph += kTwoPi * 233.0f / kSr;
                }
                buf.copyFrom (1, 0, buf, 0, 0, 128);
                juce::MidiBuffer midi;
                p.processBlock (buf, midi);
            }
            const double load = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 10.0 * 100.0;
            logMessage ("   choir " + juce::String (choir) + ": CPU " + juce::String (load, 2) + " % of one core");
            expectLessThan (load, 60.0);
        }
    }
};

static HarmonyEngineUnitTests harmonyEngineUnitTests;
static HarmonizerTests harmonizerTests;
