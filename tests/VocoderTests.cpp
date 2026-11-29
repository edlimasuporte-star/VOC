#include "PluginProcessor.h"
#include "dsp/CarrierSynth.h"
#include "dsp/Vocoder.h"
#include <functional>
#include <chrono>
#include <random>

namespace
{
    constexpr double kSr = 48000.0;
    constexpr float kTwoPi = 6.28318530718f;
    using CS = voc::dsp::CarrierSynth;
    using VC = voc::dsp::Vocoder;

    float midiToHz (float m) { return 440.0f * std::exp2 ((m - 69.0f) / 12.0f); }
    float cents (float a, float b) { return 1200.0f * std::log2 (a / b); }
    float toDb (float x) { return 20.0f * std::log10 (std::max (x, 1.0e-12f)); }

    void setP (VOCAudioProcessor& p, const juce::String& id, float v)
    {
        auto* prm = p.getAPVTS().getParameter (id);
        jassert (prm != nullptr);
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    }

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

    float rms (const std::vector<float>& x, int start, int len)
    {
        double s = 0.0;
        for (int i = 0; i < len; ++i) s += (double) x[(size_t) (start + i)] * x[(size_t) (start + i)];
        return (float) std::sqrt (s / len);
    }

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

    /** Dente de serra limitado em banda (soma de harmonicos). */
    std::vector<float> bandSaw (float hz, int len, float amp = 0.3f)
    {
        std::vector<float> x ((size_t) len, 0.0f);
        const int H = (int) (0.45 * kSr / hz);
        for (int i = 0; i < len; ++i)
        {
            const double ph = 2.0 * juce::MathConstants<double>::pi * hz * i / kSr;
            double v = 0.0;
            for (int h = 1; h <= H; ++h) v += std::sin (ph * h) / h;
            x[(size_t) i] = (float) (amp * v);
        }
        return x;
    }

    /** "Vogal" sintetica: serra 150 Hz passando por 2 ressonancias (700 e 1200 Hz). */
    std::vector<float> vowel (int len, float hz = 150.0f, float f1 = 700.0f, float f2 = 1200.0f)
    {
        auto src = bandSaw (hz, len);
        voc::dsp::Biquad a, b;
        a.setBandPass (kSr, f1, 6.0);
        b.setBandPass (kSr, f2, 6.0);
        std::vector<float> y ((size_t) len);
        for (int i = 0; i < len; ++i)
            y[(size_t) i] = 2.0f * (a.process (src[(size_t) i]) + 0.7f * b.process (src[(size_t) i]));
        return y;
    }

    /** Roda o vocoder isolado em blocos de 64; retorna o canal esquerdo. */
    std::vector<float> runVocoder (const std::vector<float>& mod, const std::vector<float>& car,
                                   const VC::Settings& s, const float* voiced = nullptr)
    {
        VC v;
        v.prepare (kSr);
        const int len = (int) mod.size();
        std::vector<float> outL ((size_t) len), outR ((size_t) len);
        for (int start = 0; start < len; start += 64)
        {
            const int n = std::min (64, len - start);
            v.process (mod.data() + start, car.data() + start, car.data() + start,
                       voiced != nullptr ? voiced + start : nullptr,
                       outL.data() + start, outR.data() + start, n, s);
        }
        return outL;
    }

    /** Energia (dB) somada nos harmonicos do carrier dentro de [lo, hi]. */
    float bandEnergyDb (const std::vector<float>& x, int start, int len, float f0, float lo, float hi)
    {
        double e = 0.0;
        for (float f = f0; f < hi; f += f0)
            if (f >= lo) e += energyAt (x, start, len, f);
        return 10.0f * std::log10 ((float) e + 1e-20f);
    }

    float centroid (const std::vector<float>& x, int start, int len, float f0)
    {
        double num = 0.0, den = 0.0;
        for (float f = f0; f < 6000.0f; f += f0)
        {
            const double e = energyAt (x, start, len, f);
            num += e * f; den += e;
        }
        return (float) (num / (den + 1e-20));
    }

    /** Plugin com entrada de serra (opcional: sidechain com seno), MIDI por bloco. */
    std::vector<float> runPlugin (VOCAudioProcessor& p, float inHz, double seconds,
                                  std::function<void (int, juce::MidiBuffer&)> perBlock = {},
                                  float sidechainHz = 0.0f, int block = 128)
    {
        const bool sc = sidechainHz > 0.0f;
        if (sc)
        {
            juce::AudioProcessor::BusesLayout layout;
            layout.inputBuses.add (juce::AudioChannelSet::stereo());
            layout.inputBuses.add (juce::AudioChannelSet::stereo());
            layout.outputBuses.add (juce::AudioChannelSet::stereo());
            p.setBusesLayout (layout);
        }
        else
            p.setPlayConfigDetails (2, 2, kSr, block);
        p.setRateAndBufferSizeDetails (kSr, block);
        p.prepareToPlay (kSr, block);

        const int total = (int) (kSr * seconds);
        std::vector<float> out ((size_t) total);
        const int chans = sc ? 4 : 2;
        juce::AudioBuffer<float> buf (chans, block);
        double ph = 0.0, phSc = 0.0;
        int b = 0;
        for (int start = 0; start < total; start += block, ++b)
        {
            const int n = juce::jmin (block, total - start);
            juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), chans, n);
            for (int i = 0; i < n; ++i)
            {
                float v = 0.0f;
                for (int h = 1; h <= 20; ++h) v += std::sin ((float) (ph * h)) / (float) h;
                view.setSample (0, i, 0.3f * v);
                view.setSample (1, i, 0.3f * v);
                ph += kTwoPi * inHz / kSr;
                if (ph > kTwoPi * 1000.0) ph -= kTwoPi * 1000.0;
                if (sc)
                {
                    // carrier externo: serra simples (rica em harmonicos)
                    float c = 0.0f;
                    for (int h = 1; h <= 30; ++h) c += std::sin ((float) (phSc * h)) / (float) h;
                    view.setSample (2, i, 0.3f * c);
                    view.setSample (3, i, 0.3f * c);
                    phSc += kTwoPi * sidechainHz / kSr;
                    if (phSc > kTwoPi * 1000.0) phSc -= kTwoPi * 1000.0;
                }
            }
            juce::MidiBuffer midi;
            if (perBlock) perBlock (b, midi);
            p.processBlock (view, midi);
            std::copy (view.getReadPointer (0), view.getReadPointer (0) + n, out.data() + start);
        }
        return out;
    }

    /** Base: so o vocoder na saida (voz principal muda, sem harmonias PSOLA). */
    void soloVocoder (VOCAudioProcessor& p, int style = 0, int notes = 2)
    {
        setP (p, "retune", 0.0f);
        setP (p, "leadLevel", -60.0f);
        setP (p, "harmony", 0.0f);
        setP (p, "vocoder", 100.0f);
        setP (p, "vocoderStyle", (float) style);
        setP (p, "synthNotes", (float) notes);
        setP (p, "osc2Level", -60.0f);
        setP (p, "noiseLevel", -60.0f);
        setP (p, "sibilance", 0.0f);
    }
}

//==============================================================================
class CarrierSynthTests final : public juce::UnitTest
{
public:
    CarrierSynthTests() : juce::UnitTest ("Carrier synth", "VOC") {}

    void runTest() override
    {
        beginTest ("PolyBLEP saw: aliasing well below a naive saw");
        {
            const float f = 2900.0f;
            const int len = 48000;
            std::vector<float> blep ((size_t) len), naive ((size_t) len);
            float ph = 0.0f; const float dt = f / (float) kSr;
            for (int i = 0; i < len; ++i)
            {
                blep[(size_t) i]  = CS::oscSample (CS::Wave::Saw, ph, dt, 0.5f);
                naive[(size_t) i] = 2.0f * ph - 1.0f;
                ph += dt; ph -= std::floor (ph);
            }
            const float alias = 48000.0f - 9.0f * f; // 9o harmonico rebatido (21.9 kHz)
            const float alias2 = 10.0f * f - 48000.0f + 0.0f; // 10o harmonico rebatido (19 kHz)
            const int st = 1000, wl = 32768;
            const float fund = energyAt (blep, st, wl, f);
            const float aBlep  = 10.0f * std::log10 ((energyAt (blep, st, wl, alias) + energyAt (blep, st, wl, std::abs (alias2))) / fund);
            const float aNaive = 10.0f * std::log10 ((energyAt (naive, st, wl, alias) + energyAt (naive, st, wl, std::abs (alias2))) / energyAt (naive, st, wl, f));
            logMessage ("   alias vs fundamental: PolyBLEP " + juce::String (aBlep, 1) + " dB, naive " + juce::String (aNaive, 1) + " dB");
            expectLessThan (aBlep, aNaive - 8.0f);
        }

        beginTest ("Every waveform: correct pitch, finite, bounded");
        {
            for (int w = 0; w < 6; ++w)
            {
                CS synth; synth.prepare (kSr);
                CS::Settings s; s.wave1 = (CS::Wave) w; s.level2 = 0.0f; s.noiseLevel = 0.0f;
                CS::Note n { 69, 69.0f, 1.0f };
                const int len = 24000;
                std::vector<float> l ((size_t) len, 0.0f), r ((size_t) len, 0.0f);
                for (int st = 0; st < len; st += 64)
                {
                    synth.setNotes (&n, 1, s);
                    synth.render (l.data() + st, r.data() + st, 64, s);
                }
                float peak = 0.0f; bool finite = true;
                for (auto v : l) { peak = std::max (peak, std::abs (v)); finite &= std::isfinite (v); }
                const float f0 = f0Of (l, 8000, 8000);
                logMessage ("   " + voc::waveNames()[w] + ": f0 " + juce::String (f0, 1) + " Hz, peak " + juce::String (peak, 3));
                expect (finite);
                expect (peak > 0.05f && peak < 1.5f);
                expectLessThan (std::abs (cents (f0, 440.0f)), 5.0f);
            }
        }

        beginTest ("Voice allocation: 12 notes -> 10 voices, release frees them");
        {
            CS synth; synth.prepare (kSr);
            CS::Settings s; s.releaseMs = 50.0f;
            CS::Note notes[12];
            for (int i = 0; i < 12; ++i) notes[i] = { 48 + i, (float) (48 + i), 1.0f };
            std::vector<float> l (64), r (64);
            synth.setNotes (notes, 12, s);
            synth.render (l.data(), r.data(), 64, s);
            expectEquals (synth.activeVoices(), CS::kMaxVoices);
            synth.setNotes (nullptr, 0, s);
            for (int i = 0; i < 300; ++i) { std::fill (l.begin(), l.end(), 0.0f); std::fill (r.begin(), r.end(), 0.0f); synth.render (l.data(), r.data(), 64, s); }
            expectEquals (synth.activeVoices(), 0);
        }

        beginTest ("Portamento glides between notes");
        {
            CS synth; synth.prepare (kSr);
            CS::Settings s; s.portamentoMs = 150.0f; s.level2 = 0.0f;
            CS::Note a { 1, 57.0f, 1.0f }, b { 2, 69.0f, 1.0f };
            const int len = 48000;
            std::vector<float> l ((size_t) len, 0.0f), r ((size_t) len, 0.0f);
            for (int st = 0; st < len; st += 64)
            {
                if (st < 9600) synth.setNotes (&a, 1, s); else synth.setNotes (&b, 1, s);
                synth.render (l.data() + st, r.data() + st, 64, s);
            }
            const float mid = f0Of (l, 9600 + 2400, 2400);
            const float end = f0Of (l, 40000, 6000);
            logMessage ("   50 ms after the jump: " + juce::String (mid, 1) + " Hz, end: " + juce::String (end, 1) + " Hz");
            expect (mid > 230.0f && mid < 420.0f);
            expectLessThan (std::abs (cents (end, 440.0f)), 10.0f);
        }
    }
};

//==============================================================================
class VocoderDspTests final : public juce::UnitTest
{
public:
    VocoderDspTests() : juce::UnitTest ("Vocoder DSP", "VOC") {}

    void runTest() override
    {
        beginTest ("LPC: lattice filter = direct-form all-pole filter");
        {
            std::mt19937 rng (7);
            std::normal_distribution<float> nd;
            auto v = vowel (4096);
            const int p = 16;
            float R[VC::kMaxOrder + 1] {};
            for (int k = 0; k <= p; ++k)
                for (int i = 0; i + k < 4096; ++i) R[k] += v[(size_t) i] * v[(size_t) (i + k)];
            float kk[VC::kMaxOrder + 1] {};
            expect (VC::levinson (R, p, kk) > 0.0f);

            // step-up: reflexoes -> coeficientes a[]
            double a[VC::kMaxOrder + 1] {}, tmp[VC::kMaxOrder + 1] {};
            a[0] = 1.0;
            for (int i = 1; i <= p; ++i)
            {
                for (int j = 1; j < i; ++j) tmp[j] = a[j] + kk[i] * a[i - j];
                for (int j = 1; j < i; ++j) a[j] = tmp[j];
                a[i] = kk[i];
            }
            float state[VC::kMaxOrder + 1] {};
            std::vector<double> y (2000, 0.0);
            double maxErr = 0.0;
            for (int n = 0; n < 2000; ++n)
            {
                const float x = nd (rng);
                double d = x;
                for (int j = 1; j <= p && n - j >= 0; ++j) d -= a[j] * y[(size_t) (n - j)];
                y[(size_t) n] = d;
                const float l = VC::latticeSynth (x, kk, p, state);
                maxErr = std::max (maxErr, std::abs (d - (double) l) / (1.0 + std::abs (d)));
            }
            logMessage ("   max relative error " + juce::String (maxErr, 7));
            expectLessThan ((float) maxErr, 1.0e-3f);
        }

        const int len = 48000;
        const auto mod = vowel (len);
        const auto car = bandSaw (110.0f, len);
        const int st = 24000, wl = 16384;
        const char* names[] { "Classic", "Bright", "Smooth", "Talk Box" };

        beginTest ("Vowel formants imposed on the carrier (all styles)");
        for (int style = 0; style < 4; ++style)
        {
            VC::Settings s; s.style = (VC::Style) style; s.emphasis = 0.0f; s.sibilance = 0.0f;
            const auto out = runVocoder (mod, car, s);
            // carrier: 600-800 Hz vs 2.3-2.8 kHz; saida deve favorecer muito mais o F1
            const float carDiff = bandEnergyDb (car, st, wl, 110.0f, 600.0f, 800.0f) - bandEnergyDb (car, st, wl, 110.0f, 2300.0f, 2800.0f);
            const float outDiff = bandEnergyDb (out, st, wl, 110.0f, 600.0f, 800.0f) - bandEnergyDb (out, st, wl, 110.0f, 2300.0f, 2800.0f);
            const float f0 = f0Of (out, st, 8000, 80.0f, 400.0f);
            logMessage (juce::String ("   ") + names[style] + ": F1/high " + juce::String (outDiff, 1) + " dB (carrier "
                        + juce::String (carDiff, 1) + " dB), f0 " + juce::String (f0, 1) + " Hz");
            expectGreaterThan (outDiff - carDiff, 9.0f);
            expectLessThan (std::abs (cents (f0, 110.0f)), 10.0f);
        }

        beginTest ("Level: same-pitch carrier gives roughly the voice level");
        {
            const auto m = bandSaw (150.0f, len);
            const auto c = bandSaw (150.0f, len, 0.15f);
            for (int style = 0; style < 4; ++style)
            {
                VC::Settings s; s.style = (VC::Style) style; s.emphasis = 0.0f; s.sibilance = 0.0f;
                const auto out = runVocoder (m, c, s);
                const float d = toDb (rms (out, st, wl)) - toDb (rms (m, st, wl));
                logMessage (juce::String ("   ") + names[style] + ": output - voice = " + juce::String (d, 1) + " dB");
                expect (std::abs (d) < 6.0f);
            }
        }

        beginTest ("Formant shift moves the spectral envelope (Classic and Talk Box)");
        for (int style : { 0, 3 })
        {
            VC::Settings s; s.style = (VC::Style) style; s.emphasis = 0.0f; s.sibilance = 0.0f;
            const float c0 = centroid (runVocoder (mod, car, s), st, wl, 110.0f);
            s.formantRatio = std::exp2 (7.0f / 12.0f);
            const float cUp = centroid (runVocoder (mod, car, s), st, wl, 110.0f);
            s.formantRatio = std::exp2 (-7.0f / 12.0f);
            const float cDown = centroid (runVocoder (mod, car, s), st, wl, 110.0f);
            logMessage (juce::String ("   ") + names[style] + ": centroid -7/0/+7 st = " + juce::String (cDown, 0) + " / "
                        + juce::String (c0, 0) + " / " + juce::String (cUp, 0) + " Hz");
            expectGreaterThan (cUp, c0 * 1.2f);
            expectLessThan (cDown, c0 * 0.85f);
        }

        beginTest ("Silent voice -> silent vocoder");
        for (int style = 0; style < 4; ++style)
        {
            VC::Settings s; s.style = (VC::Style) style;
            std::vector<float> silent ((size_t) len, 0.0f);
            const auto out = runVocoder (silent, car, s);
            expectLessThan (rms (out, st, wl), 1.0e-4f);
        }

        beginTest ("Sibilance: unvoiced 's' passes through; Exclusive mutes the synth");
        {
            std::mt19937 rng (3);
            std::normal_distribution<float> nd (0.0f, 0.1f);
            voc::dsp::Biquad hp; hp.setHighPass (kSr, 5000.0, 0.7);
            std::vector<float> ess ((size_t) len);
            for (auto& x : ess) x = hp.process (nd (rng));
            std::vector<float> unvoiced ((size_t) len, 0.0f);
            const auto lowCar = bandSaw (110.0f, len);

            VC::Settings s; s.sibilance = 0.0f;
            const float offBlend = rms (runVocoder (ess, lowCar, s, unvoiced.data()), st, wl);
            s.sibilance = 1.0f;
            const float onBlend = rms (runVocoder (ess, lowCar, s, unvoiced.data()), st, wl);
            s.sibilanceExclusive = true;
            const float onExcl = rms (runVocoder (ess, lowCar, s, unvoiced.data()), st, wl);
            s.sibilance = 0.0f;
            const float offExcl = rms (runVocoder (ess, lowCar, s, unvoiced.data()), st, wl);
            logMessage ("   Blend 0%: " + juce::String (toDb (offBlend), 1) + " dB, Blend 100%: " + juce::String (toDb (onBlend), 1)
                        + " dB, Exclusive 100%: " + juce::String (toDb (onExcl), 1) + " dB, Exclusive 0%: " + juce::String (toDb (offExcl), 1) + " dB");
            expectGreaterThan (toDb (onBlend), toDb (offBlend) + 2.0f);   // agudos originais somados
            expectGreaterThan (toDb (onExcl), -30.0f);                    // so o "s" original
            expectLessThan (toDb (offExcl), toDb (offBlend) - 40.0f);     // synth cortado no "s"

            // Em trecho voiced nao ha deteccao de sibilancia: 100% = 0%
            std::vector<float> voicedG ((size_t) len, 1.0f);
            s.sibilance = 1.0f; s.sibilanceExclusive = false;
            const float voicedOn = rms (runVocoder (ess, lowCar, s, voicedG.data()), st, wl);
            s.sibilance = 0.0f;
            const float voicedOff = rms (runVocoder (ess, lowCar, s, voicedG.data()), st, wl);
            expectLessThan (std::abs (toDb (voicedOn) - toDb (voicedOff)), 0.5f);
        }
    }
};

//==============================================================================
class VocoderPluginTests final : public juce::UnitTest
{
public:
    VocoderPluginTests() : juce::UnitTest ("Vocoder end to end", "VOC") {}

    void runTest() override
    {
        const int st = (int) (kSr * 0.6), wl = 12000;

        beginTest ("Synth Notes = MIDI: output follows the keyboard (A3 = 220 Hz)");
        {
            VOCAudioProcessor p;
            soloVocoder (p, 0, 2);
            const auto out = runPlugin (p, 150.0f, 1.0, [] (int b, juce::MidiBuffer& m) { if (b == 0) m.addEvent (juce::MidiMessage::noteOn (1, 57, (juce::uint8) 120), 0); });
            const float f0 = f0Of (out, st, wl);
            logMessage ("   f0 = " + juce::String (f0, 1) + " Hz, level " + juce::String (toDb (rms (out, st, wl)), 1) + " dBFS");
            expectLessThan (std::abs (cents (f0, 220.0f)), 10.0f);
            expectGreaterThan (toDb (rms (out, st, wl)), -40.0f);
        }

        beginTest ("Pitch bend: +2 st range, full up -> B3 (246.9 Hz)");
        {
            VOCAudioProcessor p;
            soloVocoder (p, 0, 2);
            const auto out = runPlugin (p, 150.0f, 1.0, [] (int b, juce::MidiBuffer& m)
            {
                if (b == 0) { m.addEvent (juce::MidiMessage::noteOn (1, 57, (juce::uint8) 120), 0); m.addEvent (juce::MidiMessage::pitchWheel (1, 16383), 0); }
            });
            const float f0 = f0Of (out, st, wl);
            logMessage ("   f0 = " + juce::String (f0, 1) + " Hz");
            expectLessThan (std::abs (cents (f0, midiToHz (59.0f))), 10.0f);
        }

        beginTest ("Synth Notes = Voice: carrier follows the tuned voice (430 -> 440 Hz)");
        for (int style : { 0, 3 })
        {
            VOCAudioProcessor p;
            soloVocoder (p, style, 1);
            const auto out = runPlugin (p, 430.0f, 1.0);
            const float f0 = f0Of (out, st, wl);
            logMessage ("   style " + voc::vocoderStyleNames()[style] + ": f0 = " + juce::String (f0, 1) + " Hz");
            expectLessThan (std::abs (cents (f0, 440.0f)), 10.0f);
        }

        beginTest ("Synth Notes = Voice + Harmony: vocoded chord without PSOLA harmonies");
        {
            VOCAudioProcessor p;
            soloVocoder (p, 0, 3);
            setP (p, "harmonyMode", 1.0f);  // Fixed
            setP (p, "harmonyGlide", 0.0f);
            setP (p, "v1Interval", 7.0f);   // quinta justa
            setP (p, "v1Level", 0.0f);
            setP (p, "v2On", 0.0f);
            const auto out = runPlugin (p, 440.0f, 1.0);
            const float e440 = energyAt (out, st, wl, 440.0f), e659 = energyAt (out, st, wl, 659.26f), eGap = energyAt (out, st, wl, 550.0f);
            logMessage ("   440 Hz: " + juce::String (10 * std::log10 (e440), 1) + " dB, 659 Hz: " + juce::String (10 * std::log10 (e659), 1)
                        + " dB, 550 Hz (gap): " + juce::String (10 * std::log10 (eGap), 1) + " dB");
            expectGreaterThan (10 * std::log10 (e659 / eGap), 20.0f);
            expectLessThan (std::abs (10 * std::log10 (e659 / e440)), 10.0f); // harmonia audivel, nao "engolida" pelo vocoder
            expectGreaterThan (10 * std::log10 (e440 / eGap), 20.0f);
        }

        beginTest ("Sidechain carrier (talk box with an external instrument)");
        {
            VOCAudioProcessor p;
            soloVocoder (p, 3, 1);
            setP (p, "carrierSource", 1.0f);
            const auto out = runPlugin (p, 150.0f, 1.0, {}, 330.0f);
            const float f0 = f0Of (out, st, wl);
            logMessage ("   f0 = " + juce::String (f0, 1) + " Hz (sidechain 330 Hz)");
            expectLessThan (std::abs (cents (f0, 330.0f)), 10.0f);
        }

        beginTest ("Vocoder 0% keeps the phase 3 sound (bit-exact)");
        {
            VOCAudioProcessor a, b;
            for (auto* p : { &a, &b }) { setP (*p, "retune", 0.0f); setP (*p, "harmony", 60.0f); }
            setP (b, "unison", 7.0f); // parametros do synth nao afetam nada com vocoder 0%
            const auto oa = runPlugin (a, 300.0f, 0.5), ob = runPlugin (b, 300.0f, 0.5);
            float maxDiff = 0.0f;
            for (size_t i = 0; i < oa.size(); ++i) maxDiff = std::max (maxDiff, std::abs (oa[i] - ob[i]));
            expectEquals (maxDiff, 0.0f);
        }

        beginTest ("CPU: lead + 4 harmonies + vocoder (40 bands / Talk Box, supersaw x 2 osc)");
        for (int style : { 0, 3 })
        {
            VOCAudioProcessor p;
            setP (p, "harmony", 80.0f);
            setP (p, "v3On", 1.0f); setP (p, "v4On", 1.0f);
            setP (p, "vocoder", 80.0f);
            setP (p, "vocoderStyle", (float) style);
            setP (p, "vocoderBands", 4.0f); // 40
            setP (p, "synthNotes", 3.0f);   // voz + 4 harmonias = 5 vozes do synth
            setP (p, "osc1Wave", 5.0f); setP (p, "osc2Wave", 5.0f); setP (p, "osc2Level", -6.0f);
            setP (p, "subLevel", -12.0f); setP (p, "noiseLevel", -20.0f);
            const double seconds = 4.0;
            const auto t0 = std::chrono::steady_clock::now();
            runPlugin (p, 220.0f, seconds, {}, 0.0f, 256);
            const double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            const double pct = 100.0 * el / seconds;
            logMessage ("   " + voc::vocoderStyleNames()[style] + ": CPU " + juce::String (pct, 2) + " % of one core");
            expectLessThan (pct, 15.0);
        }
    }
};

static CarrierSynthTests carrierSynthTests;
static VocoderDspTests vocoderDspTests;
static VocoderPluginTests vocoderPluginTests;
