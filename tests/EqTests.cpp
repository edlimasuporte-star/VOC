#include "PluginProcessor.h"
#include <cstring>

// v1.2: EQ parametrico de 8 bandas (vindo do START PIANO) e categoria HARMONY LAB.
class EqLabTests final : public juce::UnitTest
{
public:
    EqLabTests() : juce::UnitTest ("EQ and HARMONY LAB", "VOC") {}

    static constexpr double sr = 48000.0;
    static constexpr double twoPi = 2.0 * juce::MathConstants<double>::pi;
    using F = voc::EqBandParam::Field;

    static void set (VOCAudioProcessor& p, const juce::String& id, float v)
    {
        auto* q = p.getAPVTS().getParameter (id);
        q->setValueNotifyingHost (q->convertTo0to1 (v));
    }

    static double level (const std::vector<float>& x, double hz, size_t start, size_t len)
    {
        const double w = twoPi * hz / sr, c = 2.0 * std::cos (w);
        double s1 = 0.0, s2 = 0.0;
        for (size_t i = 0; i < len; ++i)
        {
            const double win = 0.5 - 0.5 * std::cos (twoPi * (double) i / (double) len);
            const double s0 = win * x[start + i] + c * s1 - s2; s2 = s1; s1 = s0;
        }
        return std::sqrt (juce::jmax (0.0, s1 * s1 + s2 * s2 - c * s1 * s2)) / (double) len;
    }
    static double db (double a) { return 20.0 * std::log10 (juce::jmax (1.0e-12, a)); }

    /** Ganho do rack com o EQ numa frequencia (sem limiter, so o caminho wet). */
    static double rackGainDb (const voc::EqSettings& eq, double hz)
    {
        voc::dsp::FxRack fx; fx.prepare (sr);
        voc::dsp::FxRack::Settings s; s.eq = eq;
        std::vector<float> in (48000), l, r;
        for (size_t i = 0; i < in.size(); ++i) in[i] = 0.1f * (float) std::sin (twoPi * hz * (double) i / sr);
        l = in; r = in;
        for (size_t i = 0; i + 64 <= l.size(); i += 64) fx.processWet (l.data() + i, r.data() + i, 64, s, 0.0f);
        return db (level (l, hz, 24000, 19200)) - db (level (in, hz, 24000, 19200));
    }

    static std::vector<float> sing (VOCAudioProcessor& p, double seconds, std::initializer_list<int> notes = {},
                                    std::function<void (int)> onBlock = {})
    {
        std::vector<float> out;
        juce::AudioBuffer<float> buf (2, 128);
        double ph = 0.0;
        for (int b = 0; b < (int) (seconds * sr / 128); ++b)
        {
            if (onBlock) onBlock (b);
            juce::MidiBuffer midi;
            if (b == 0) for (int n : notes) midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
            for (int i = 0; i < 128; ++i)
            {
                ph += twoPi * 220.0 / sr;
                const float s = 0.2f * (float) (std::sin (ph) + 0.5 * std::sin (2 * ph) + 0.3 * std::sin (3 * ph));
                buf.setSample (0, i, s); buf.setSample (1, i, s);
            }
            p.processBlock (buf, midi);
            for (int i = 0; i < 128; ++i) out.push_back (buf.getSample (0, i));
        }
        return out;
    }

    void runTest() override
    {
        beginTest ("EQ bands: bell, low cut and high shelf have the drawn response");
        {
            voc::EqSettings e; e.eqOn = true;
            e.eq[0].on = true; e.eq[0].type = (int) voc::EqType::bell; e.eq[0].freq = 1000; e.eq[0].gainDb = 9; e.eq[0].q = 1.5f;
            e.eq[1].on = true; e.eq[1].type = (int) voc::EqType::lowCut; e.eq[1].freq = 120; e.eq[1].slope = 3;
            e.eq[2].on = true; e.eq[2].type = (int) voc::EqType::highShelf; e.eq[2].freq = 6000; e.eq[2].gainDb = -6;
            for (double hz : { 60.0, 120.0, 400.0, 1000.0, 3000.0, 12000.0 })
            {
                const double got = rackGainDb (e, hz), want = voc::dsp::EqFx::responseDb (e, sr, hz);
                expectWithinAbsoluteError (got, want, 0.4, juce::String (hz) + " Hz");
            }
            expectWithinAbsoluteError (rackGainDb (e, 1000.0), 9.0, 0.6);
            expectLessThan (rackGainDb (e, 60.0), -20.0);
        }

        beginTest ("EQ off: bit-exact whatever the bands are");
        {
            auto render = [] (bool tweak)
            {
                VOCAudioProcessor p;
                set (p, "harmony", 60); set (p, "reverbOn", 1);
                if (tweak) for (int b = 0; b < 8; ++b)
                {
                    set (p, voc::EqBandParam::id (b, F::on), 1); set (p, voc::EqBandParam::id (b, F::gain), 12); set (p, "eqOutput", -6);
                }
                p.setPlayConfigDetails (2, 2, sr, 128); p.prepareToPlay (sr, 128);
                return sing (p, 0.6);
            };
            const auto a = render (false), b = render (true);
            expect (std::memcmp (a.data(), b.data(), a.size() * sizeof (float)) == 0);
        }

        beginTest ("EQ on/off and band drags while singing: no clicks, bounded");
        {
            auto maxStep = [] (const std::vector<float>& x) { float m = 0; for (size_t i = 24001; i < x.size(); ++i) m = juce::jmax (m, std::abs (x[i] - x[i - 1])); return m; };
            auto make = [] { auto p = std::make_unique<VOCAudioProcessor>(); set (*p, "eqB4On", 1); set (*p, "eqB4Gain", 10); p->setPlayConfigDetails (2, 2, sr, 128); p->prepareToPlay (sr, 128); return p; };
            auto fixed = make(); set (*fixed, "eqOn", 1);
            const float ref = maxStep (sing (*fixed, 2.0));
            auto moving = make();
            const auto y = sing (*moving, 2.0, {}, [&] (int b)
            {
                if (b % 80 == 0) set (*moving, "eqOn", (float) ((b / 80) & 1));
                set (*moving, "eqB4Freq", 400.0f + 20.0f * (float) (b % 100));
                if (b % 150 == 0) set (*moving, "eqB4Type", (float) ((b / 150) % 8));
            });
            logMessage ("   max step: fixed " + juce::String (ref, 3) + ", moving " + juce::String (maxStep (y), 3));
            expectLessThan (maxStep (y), ref * 1.6f + 0.02f);
            for (float v : y) if (! std::isfinite (v) || std::abs (v) > 0.99f) { expect (false, "bad sample"); break; }
        }

        beginTest ("MIND never touches the EQ; loading a preset without EQ turns it off");
        {
            VOCAudioProcessor p;
            set (p, "eqOn", 1); set (p, "eqB2On", 1); set (p, "eqB2Gain", 5.0f);
            auto s = p.getMindSettings(); s.locks = 0; s.intensity = 1.0f; p.setMindSettings (s);
            for (int i = 0; i < 20; ++i) p.mindGenerate (false);
            expect (p.getAPVTS().getRawParameterValue ("eqOn")->load() > 0.5f);
            expectWithinAbsoluteError (p.getAPVTS().getRawParameterValue ("eqB2Gain")->load(), 5.0f, 0.01f);
            p.applyPresetTree (p.getPresetManager().loadTree (0), 0, false);
            expect (p.getAPVTS().getRawParameterValue ("eqOn")->load() < 0.5f);
        }

        beginTest ("HARMONY LAB: MIDI presets sing the whole chord; the others need no MIDI");
        {
            VOCAudioProcessor p;
            auto& pm = p.getPresetManager();
            p.setPlayConfigDetails (2, 2, sr, 128); p.prepareToPlay (sr, 128);
            const int idx = pm.indexOf ("HARMONY LAB", "Stacked Cathedral");
            expectEquals (idx, 40);
            p.applyPresetTree (pm.loadTree (idx), idx, false);
            // Bb2 F3 Ab3 C4 Eb4 G4: seis notas abertas
            const auto y = sing (p, 2.0, { 46, 53, 56, 60, 63, 67 });
            const double floorLevel = level (y, 285.0, 48000, 38400);
            for (int n : { 53, 56, 60, 63, 67 })
            {
                const double above = db (level (y, 440.0 * std::pow (2.0, (n - 69) / 12.0), 48000, 38400)) - db (floorLevel);
                expectGreaterThan (above, 10.0, "note " + juce::String (n));
            }
            for (auto* name : { "Ninth Bloom", "Quintal Glow", "Giant Below", "Between Keys" })
            {
                const auto t = pm.loadTree (pm.indexOf ("HARMONY LAB", name));
                expect (t.isValid());
                const int mode = (int) t.getChildWithProperty ("id", "harmonyMode").getProperty ("value", 0);
                expectEquals (mode, 0, juce::String (name) + " must follow the scale");
            }
        }

        beginTest ("CPU: densest LAB preset, 8 held notes, EQ with 8 bands");
        {
            VOCAudioProcessor p;
            auto& pm = p.getPresetManager();
            p.setPlayConfigDetails (2, 2, sr, 128); p.prepareToPlay (sr, 128);
            p.applyPresetTree (pm.loadTree (40), 40, false);
            set (p, "eqOn", 1);
            for (int b = 0; b < 8; ++b) { set (p, voc::EqBandParam::id (b, F::on), 1); set (p, voc::EqBandParam::id (b, F::gain), 3); }
            const auto t0 = std::chrono::steady_clock::now();
            sing (p, 4.0, { 46, 53, 56, 60, 63, 67, 70, 74 });
            const double pct = 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 4.0;
            logMessage ("   CPU " + juce::String (pct, 2) + " % of one core");
            expectLessThan (pct, 15.0);
        }
    }
};

static EqLabTests eqLabTests;
