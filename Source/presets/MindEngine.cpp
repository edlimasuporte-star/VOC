#include "MindEngine.h"
#include <cmath>

namespace voc::presets
{
namespace
{
    bool startsWithAny (const juce::String& id, std::initializer_list<const char*> prefixes)
    {
        for (auto* p : prefixes)
            if (id.startsWith (p)) return true;
        return false;
    }

    /** Agrupa parametros que trocam juntos (uma voz, um efeito, um LFO...). */
    juce::String clusterOf (const juce::String& id)
    {
        if (id.length() >= 2 && id[0] == 'v' && juce::CharacterFunctions::isDigit (id[1])) return id.substring (0, 2);
        if (id.startsWith ("lfo") || id.startsWith ("osc")) return id.substring (0, 4);
        int n = 0;
        while (n < id.length() && juce::CharacterFunctions::isLowerCase (id[n])) ++n;
        return id.substring (0, n);
    }

    struct Rng
    {
        juce::Random& r;
        float uni (float lo, float hi) { return lo + (hi - lo) * r.nextFloat(); }
        int   pick (std::initializer_list<int> v) { return *(v.begin() + r.nextInt ((int) v.size())); }
        bool  chance (float p) { return r.nextFloat() < p; }
    };

    template <typename T> T byCat (int c, T pop, T alt, T indie, T elec)
    {
        switch (c) { case 0: return pop; case 1: return alt; case 2: return indie; default: return elec; }
    }

    // destinos de modulacao (Parameters.cpp)
    enum Dest { DOff, DPitch, DFormant, DCutoff, DVocoder, DHarmony, DVolume, DPan, DPw };
}

//==============================================================================
const juce::StringArray& lockGroupNames()
{
    static const juce::StringArray n { "KEY", "TUNE", "HARMONY", "FORMANT", "MIX", "SOUND", "FX", "MOD" };
    return n;
}

bool isSetupParam (const juce::String& id)
{
    return id == "bypass" || id == "liveMode" || id == "keyFollow" || id == "keyFollowChannel"
        || id == "vocalRange" || id == "inputGate";
}

bool isKeyParam (const juce::String& id)
{
    return id == "key" || id == "scale" || id.startsWith ("custom");
}

int lockGroupFor (const juce::String& id)
{
    if (isSetupParam (id)) return -1;
    if (isKeyParam (id)) return LockKey;
    if (id == "mode" || id == "retune" || id == "humanize" || id == "transpose") return LockTune;
    if (id == "formant") return LockFormant;
    if (id == "mix" || id == "output" || id == "leadLevel") return LockMix;
    if (startsWithAny (id, { "harmony", "chord", "velocitySens", "choir", "arp" })) return LockHarmony;
    if (id.length() >= 2 && id[0] == 'v' && juce::CharacterFunctions::isDigit (id[1])) return LockHarmony;
    if (startsWithAny (id, { "lfo", "env", "modulation", "vibrato" })) return LockMod;
    if (startsWithAny (id, { "fxAmount", "chorus", "drive", "filter", "delay", "reverb", "tone", "limiter", "orbit", "eq" })) return LockFx;
    return LockSound; // vocoder, carrier synth, sibilancia
}

//==============================================================================
void KeyDetector::addNote (float midi, float seconds) noexcept
{
    if (midi < 20.0f || midi > 110.0f) return;
    const int pc = ((int) std::lround (midi) % 12 + 12) % 12;
    hist[pc] += seconds;
    total += seconds;
}

void KeyDetector::decay (float seconds) noexcept
{
    const float k = std::exp (-seconds / kMemorySeconds);
    for (auto& h : hist) h *= k;
    total *= k;
}

void KeyDetector::reset() noexcept
{
    for (auto& h : hist) h = 0.0f;
    total = 0.0f;
}

KeyDetector::Result KeyDetector::estimate() const noexcept
{
    // perfis tonais de Krumhansl-Kessler
    static constexpr float major[12] { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
    static constexpr float minor[12] { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };

    Result r;
    if (total < kMinSeconds * 0.5f) return r;

    auto corr = [this] (const float* profile, int root)
    {
        float mh = 0.0f, mp = 0.0f;
        for (int i = 0; i < 12; ++i) { mh += hist[i]; mp += profile[i]; }
        mh /= 12.0f; mp /= 12.0f;
        float num = 0.0f, dh = 0.0f, dp = 0.0f;
        for (int i = 0; i < 12; ++i)
        {
            const float h = hist[(i + root) % 12] - mh, p = profile[i] - mp;
            num += h * p; dh += h * h; dp += p * p;
        }
        return (dh > 0.0f && dp > 0.0f) ? num / std::sqrt (dh * dp) : 0.0f;
    };

    float best = -2.0f, second = -2.0f;
    for (int scale = 0; scale < 2; ++scale)
        for (int root = 0; root < 12; ++root)
        {
            const float c = corr (scale == 0 ? major : minor, root);
            if (c > best) { second = best; best = c; r.key = root; r.scale = scale; }
            else if (c > second) second = c;
        }

    // confianca: correlacao + margem para a segunda opcao, escalada pelo tempo ouvido
    const float time = juce::jlimit (0.0f, 1.0f, total / kMinSeconds);
    r.confidence = juce::jlimit (0.0f, 1.0f, (0.6f * best + 2.0f * (best - second)) * time);
    r.valid = total >= kMinSeconds && best > 0.5f;
    return r;
}

//==============================================================================
const juce::StringArray& MindEngine::categoryNames()
{
    static const juce::StringArray n { "POP", "ALT", "INDIE", "ELECTRONIC", "SURPRISE" };
    return n;
}

bool MindEngine::isSafeInterval (int d) noexcept
{
    // 3a, 5a, oitava acima/abaixo e 6a abaixo (= 3a uma oitava abaixo)
    for (int s : { 2, 4, 7, -2, -3, -5, -7 })
        if (d == s) return true;
    return false;
}

bool MindEngine::isDiscrete (const juce::String& id) const
{
    return dynamic_cast<juce::AudioParameterFloat*> (apvts.getParameter (id)) == nullptr;
}

juce::String MindEngine::randomName (juce::Random& r)
{
    static const char* adj[] { "Amber", "Velvet", "Neon", "Silver", "Hollow", "Golden", "Paper", "Static", "Crystal", "Midnight",
                               "Copper", "Lunar", "Faded", "Electric", "Quiet", "Wild", "Glass", "Dusty", "Solar", "Indigo" };
    static const char* noun[] { "Choir", "Signal", "Echo", "Orbit", "Drift", "Bloom", "Circuit", "Harbor", "Ember", "Mirror",
                                "Canyon", "Pulse", "Lantern", "Comet", "Prism", "Tide", "Engine", "Garden", "Halo", "Voltage" };
    return juce::String (adj[r.nextInt (20)]) + " " + noun[r.nextInt (20)];
}

//==============================================================================
void MindEngine::randomise (ParamMap& p, int c, const ParamMap& current, juce::Random& random) const
{
    Rng R { random };
    auto get = [&] (const char* id, float def) { auto it = current.find (id); return it != current.end() ? it->second : def; };

    // ---- afinacao (o modo AUTO/MIDI e a transposicao continuam os do usuario)
    p["retune"]   = byCat (c, R.uni (3, 25), R.uni (10, 60), R.uni (50, 160), R.uni (0, 2));
    p["humanize"] = byCat (c, R.uni (0, 20), R.uni (0, 25), R.uni (20, 60), R.uni (0, 5));

    // ---- harmonia: sempre em graus da escala (nunca sai da tonalidade)
    const bool midiHarmony = (int) get ("harmonyMode", 0) == 2 || (int) get ("harmonyMode", 0) == 3;
    p["harmonyMode"] = midiHarmony ? get ("harmonyMode", 0) : 0.0f;
    int numVoices = byCat (c, 1 + R.r.nextInt (4), 1 + R.r.nextInt (3), 1 + R.r.nextInt (2), R.r.nextInt (5));
    p["harmony"] = numVoices == 0 ? 0.0f : byCat (c, R.uni (35, 80), R.uni (40, 85), R.uni (25, 60), R.uni (30, 75));
    std::vector<int> pool = byCat<std::vector<int>> (c, { 2, 4, 7, -3 }, { 2, 4, -3, -5, -7 }, { 2, -3, -2, 4 }, { 2, 4, 7, -3, -5 });
    for (int v = 1; v <= 4; ++v)
    {
        const juce::String n = "v" + juce::String (v);
        const bool on = v <= numVoices && ! pool.empty();
        p[n + "On"] = on ? 1.0f : 0.0f;
        if (! on) continue;
        const int idx = R.r.nextInt ((int) pool.size());
        p[n + "Interval"] = (float) pool[(size_t) idx];
        pool.erase (pool.begin() + idx);
        p[n + "Level"]    = R.uni (-7.0f, -4.0f) - 1.5f * (float) (v - 1);
        p[n + "Pan"]      = (v % 2 == 1 ? -1.0f : 1.0f) * R.uni (25.0f + 12.0f * (float) (v - 1), 45.0f + 12.0f * (float) (v - 1));
        p[n + "Octave"]   = 0.0f;
        p[n + "Detune"]   = R.uni (-6, 6);
        p[n + "Formant"]  = R.uni (-1.5f, 1.5f);
        p[n + "Humanize"] = c == Indie ? R.uni (30, 60) : R.uni (10, 40);
    }
    p["choirSize"]   = (float) byCat (c, 1 + R.r.nextInt (4), 1 + R.r.nextInt (4), 1 + R.r.nextInt (2), 1 + R.r.nextInt (3));
    p["choirDetune"] = R.uni (6, 18);
    p["choirTiming"] = R.uni (10, 35);
    p["choirSpread"] = R.uni (50, 90);
    p["harmonyGlide"] = R.uni (10, 80);
    p["harmonyFreeze"] = 0.0f;
    const bool arp = c == Electronic && R.chance (0.15f);
    p["arpMode"] = arp ? 1.0f : 0.0f;
    if (arp) { p["arpDirection"] = (float) R.r.nextInt (4); p["arpRate"] = (float) R.pick ({ 1, 3 }); }

    // ---- formant e mistura
    p["formant"]   = byCat (c, R.uni (-1, 1.5f), R.uni (-6, -2), R.uni (-1.5f, 0.5f), R.uni (-3, 3));
    p["mix"]       = byCat (c, 100.0f, R.uni (85, 100), 100.0f, R.uni (85, 100));
    p["output"]    = R.uni (-1, 1);
    p["leadLevel"] = byCat (c, R.uni (-2, 0), R.uni (-9, -3), R.uni (-2, 0), R.uni (-6, 0));

    // ---- vocoder e carrier synth
    float voc = byCat (c, R.chance (0.6f) ? 0.0f : R.uni (5, 25), R.uni (40, 80), R.chance (0.8f) ? 0.0f : R.uni (3, 10), R.uni (35, 85));
    p["vocoder"]      = voc;
    p["vocoderStyle"] = (float) byCat (c, R.pick ({ 0, 1 }), R.pick ({ 0, 2 }), 2, R.pick ({ 0, 1, 2, 3 }));
    p["vocoderBands"] = (float) (c == Electronic ? R.pick ({ 3, 4 }) : R.pick ({ 2, 3 }));
    p["carrierSource"] = 0.0f;
    const bool midiNotes = (int) get ("synthNotes", 0) == 2 || midiHarmony;
    p["synthNotes"]   = midiNotes ? 2.0f : (float) R.pick ({ 0, 1, 3 });
    p["vocoderAttack"] = R.uni (2, 8);
    p["vocoderRelease"] = R.uni (25, 80);
    p["vocoderEmphasis"] = R.uni (20, 50);
    p["vocoderDynamics"] = R.uni (80, 130);
    p["sibilance"] = R.uni (30, 70);
    p["sibilanceMode"] = 0.0f;
    p["osc1Wave"] = (float) byCat (c, R.pick ({ 5, 0 }), R.pick ({ 0, 3, 1 }), R.pick ({ 3, 0 }), R.pick ({ 5, 0, 1 }));
    p["osc1Octave"] = (c == Alternative && R.chance (0.2f)) ? -1.0f : 0.0f;
    p["osc1Level"] = R.uni (-3, 0);
    p["osc2Wave"] = (float) R.r.nextInt (6);
    p["osc2Semi"] = (float) R.pick ({ 0, 12, -12, 7 });
    p["osc2Fine"] = R.uni (0, 12);
    p["osc2Level"] = R.chance (0.4f) ? -60.0f : R.uni (-12, -4);
    p["pulseWidth"] = R.uni (25, 75);
    p["unison"] = (float) ((c == Electronic || c == Pop) ? 1 + R.r.nextInt (7) : 1 + R.r.nextInt (3));
    p["unisonDetune"] = R.uni (10, 35);
    p["unisonSpread"] = R.uni (30, 80);
    p["subLevel"] = R.chance (0.6f) ? -60.0f : R.uni (-24, -12);
    p["noiseLevel"] = R.uni (-40, -24);
    p["synthTone"] = R.uni (60, 100);
    p["synthAttack"] = R.uni (2, 20);
    p["synthRelease"] = R.uni (40, 250);
    p["portamento"] = (c == Electronic && R.chance (0.5f)) ? R.uni (20, 80) : 0.0f;
    p["portaMode"] = 0.0f;
    p["bendRange"] = 2.0f;

    // ---- FX RACK
    p["fxAmount"] = 100.0f;
    p["chorusOn"] = R.chance (byCat (c, 0.5f, 0.5f, 0.8f, 0.4f)) ? 1.0f : 0.0f;
    p["chorusMode"] = (float) byCat (c, R.pick ({ 0, 2 }), 1, 0, R.pick ({ 1, 2 }));
    p["chorusDepth"] = R.uni (30, 60);
    p["chorusRate"] = R.uni (0.3f, 1.2f);
    p["chorusMix"] = R.uni (25, 45);

    p["driveOn"] = R.chance (byCat (c, 0.15f, 0.35f, 0.35f, 0.4f)) ? 1.0f : 0.0f;
    const int dType = byCat (c, 0, R.pick ({ 0, 1 }), 0, R.pick ({ 1, 2, 3 }));
    p["driveType"] = (float) dType;
    p["driveAmount"] = dType == 3 ? R.uni (6, 12) : R.uni (4, 14);
    p["driveTone"] = R.uni (50, 80);
    p["driveMix"] = R.uni (30, 60);

    const bool filt = R.chance (byCat (c, 0.05f, 0.3f, 0.25f, 0.3f));
    p["filterOn"] = filt ? 1.0f : 0.0f;
    const bool band = c == Electronic && R.chance (0.4f);
    p["filterType"] = band ? 2.0f : 0.0f;
    p["filterCutoff"] = band ? R.uni (1200, 3000) : R.uni (3000, 10000);
    p["filterResonance"] = band ? R.uni (20, 40) : R.uni (10, 30);

    p["delayOn"] = R.chance (byCat (c, 0.5f, 0.5f, 0.4f, 0.6f)) ? 1.0f : 0.0f;
    p["delaySync"] = 1.0f;
    p["delayDivision"] = (float) R.pick ({ 4, 5, 11, 12 });
    p["delayFeedback"] = R.uni (15, 45);
    p["delayPingPong"] = R.chance (0.5f) ? 1.0f : 0.0f;
    p["delayHighCut"] = R.uni (5000, 9000);
    p["delayLowCut"] = R.uni (150, 300);
    p["delayMix"] = R.uni (10, 25);

    p["reverbOn"] = R.chance (byCat (c, 0.95f, 0.95f, 0.95f, 0.8f)) ? 1.0f : 0.0f;
    const int rType = byCat (c, R.pick ({ 1, 2 }), 2, R.pick ({ 0, 1 }), R.pick ({ 1, 0 }));
    p["reverbType"] = (float) rType;
    p["reverbMix"] = R.uni (10, 32);
    p["reverbDecay"] = rType == 0 ? R.uni (0.8f, 1.5f) : (rType == 1 ? R.uni (1.2f, 2.6f) : R.uni (2.2f, 4.5f));
    p["reverbSize"] = R.uni (30, 85);
    p["reverbPreDelay"] = R.uni (5, 40);
    p["reverbDamping"] = R.uni (30, 70);
    p["tone"] = c == Indie ? R.uni (-25, 0) : R.uni (-20, 30);
    p["limiter"] = 1.0f;

    // ORBIT (v1.1): espaco longo, sempre com ducking para a letra continuar clara
    const bool orb = R.chance (byCat (c, 0.15f, 0.35f, 0.2f, 0.3f));
    p["orbitOn"] = orb ? 1.0f : 0.0f;
    if (orb) p["reverbMix"] = juce::jmin (p["reverbMix"], 15.0f);   // nao empilha dois espacos grandes
    p["orbitMode"] = (float) byCat (c, R.pick ({ 1, 2, 3 }), R.pick ({ 1, 2, 4, 5 }), R.pick ({ 1, 2, 4 }), R.pick ({ 0, 3, 5 }));
    p["orbitSync"] = 0.0f;
    p["orbitTime"] = R.uni (250, 1200);
    p["orbitFeedback"] = R.uni (40, 80);
    p["orbitDensity"] = R.uni (40, 90);
    p["orbitWidth"] = R.uni (70, 100);
    p["orbitLowCut"] = R.uni (80, 200);
    p["orbitHighCut"] = R.uni (5000, 12000);
    p["orbitModRate"] = R.uni (0.1f, 0.8f);
    p["orbitModDepth"] = R.uni (20, 60);
    p["orbitDuck"] = R.uni (30, 70);
    p["orbitFreeze"] = 0.0f;
    p["orbitMix"] = R.uni (15, 35);

    // ---- moduladores (nunca em Pitch/Formant: evitam notas fora da escala)
    for (int l = 1; l <= 2; ++l)
    {
        const juce::String n = "lfo" + juce::String (l);
        p[n + "Dest"] = 0.0f; p[n + "Amount"] = 0.0f;
        if (! R.chance (0.3f)) continue;
        int dest = R.pick ({ DVolume, DPan, DPw });
        if (filt && R.chance (0.6f)) dest = DCutoff;
        else if (voc > 20.0f && R.chance (0.3f)) dest = DVocoder;
        p[n + "Dest"] = (float) dest;
        p[n + "Shape"] = (float) R.pick ({ 0, 1 });
        const bool sync = dest != DPan;
        p[n + "Sync"] = sync ? 1.0f : 0.0f;
        p[n + "Division"] = (float) R.pick ({ 4, 5, 6 });
        p[n + "Rate"] = R.uni (0.1f, 0.5f);
        p[n + "Amount"] = dest == DVolume ? R.uni (10, 25) : R.uni (20, 45);
    }
    p["envDest"] = (filt && R.chance (0.2f)) ? (float) DCutoff : 0.0f;
    p["envAmount"] = p["envDest"] > 0.0f ? R.uni (20, 40) : 0.0f;
    p["vibratoDepth"] = byCat (c, R.uni (0, 10), 0.0f, R.uni (0, 15), 0.0f);
    p["vibratoRate"] = R.uni (4.5f, 6.5f);
    p["vibratoDelay"] = R.uni (200, 500);
    p["modulation"] = 100.0f;
}

void MindEngine::sanitise (ParamMap& p, const ParamMap& current, juce::uint32 locks) const
{
    auto unlocked = [&] (const juce::String& id) { const int g = lockGroupFor (id); return g >= 0 && (locks & (1u << g)) == 0; };
    auto clampP = [&] (const juce::String& id, float lo, float hi) { if (unlocked (id) && p.count (id)) p[id] = juce::jlimit (lo, hi, p[id]); };
    auto get = [&] (const juce::String& id) { auto it = current.find (id); return it != current.end() ? it->second : 0.0f; };

    clampP ("output", -6.0f, 1.5f);
    clampP ("leadLevel", -12.0f, 0.0f);
    clampP ("mix", 50.0f, 100.0f);
    clampP ("reverbMix", 0.0f, 40.0f);
    clampP ("delayMix", 0.0f, 30.0f);
    clampP ("delayFeedback", 0.0f, 60.0f);
    clampP ("driveAmount", 0.0f, 18.0f);
    clampP ("chorusMix", 0.0f, 60.0f);
    clampP ("vibratoDepth", 0.0f, 20.0f);
    clampP ("orbitMix", 0.0f, 45.0f);
    clampP ("orbitFeedback", 0.0f, 88.0f);
    if (unlocked ("orbitFreeze")) p["orbitFreeze"] = 0.0f;
    clampP ("transpose", get ("transpose"), get ("transpose"));
    if (unlocked ("limiter")) p["limiter"] = 1.0f;
    if (unlocked ("filterCutoff") && (int) p["filterType"] == 0) p["filterCutoff"] = juce::jmax (400.0f, p["filterCutoff"]);

    if (unlocked ("harmonyMode"))
    {
        const int hm = (int) p["harmonyMode"];
        if (hm != 0 && hm != 2 && hm != 3) p["harmonyMode"] = 0.0f;   // so Scale ou modos MIDI (seguem o musico)
        for (int v = 1; v <= 4; ++v)
        {
            const juce::String n = "v" + juce::String (v);
            p[n + "Level"] = juce::jmin (-2.0f, p[n + "Level"]);
            if ((int) p["harmonyMode"] == 0 && ! isSafeInterval ((int) p[n + "Interval"]))
                p[n + "Interval"] = 2.0f;
            p[n + "Octave"] = juce::jlimit (-1.0f, 1.0f, p[n + "Octave"]);
        }
    }
    for (const char* l : { "lfo1", "lfo2", "env" })
    {
        const juce::String dest = juce::String (l) + "Dest";
        if (unlocked (dest))
        {
            const int d = (int) p[dest];
            if (d == DPitch || d == DFormant) p[dest] = 0.0f;
        }
    }
}

//==============================================================================
ParamMap MindEngine::generate (const ParamMap& current, const std::vector<Template>& templates,
                               const Settings& s, const KeyDetector::Result& key, juce::Random& random) const
{
    const float intensity = juce::jlimit (0.0f, 1.0f, s.intensity);
    const int category = s.category == Surprise ? random.nextInt (4) : juce::jlimit (0, 3, s.category);

    // 1) ideia nova: um preset de fabrica da categoria, variado dentro das faixas seguras
    ParamMap target = current;
    std::vector<const Template*> pool;
    for (auto& t : templates)
        if (t.category == category) pool.push_back (&t);
    if (! pool.empty())
        for (auto& [id, v] : pool[(size_t) random.nextInt ((int) pool.size())]->params)
            target[id] = v;
    randomise (target, category, current, random);

    // 2) mistura com o som atual conforme a intensidade; cadeados mantem o atual
    ParamMap out = current;
    std::map<juce::String, bool> clusterTakesTarget;
    for (auto& [id, cur] : current)
    {
        if (id.startsWith ("eq")) continue;   // o EQ e o ajuste da voz do usuario: o MIND nunca mexe
        const int g = lockGroupFor (id);
        if (g < 0 || (s.locks & (1u << g)) != 0 || g == LockKey) continue;
        auto it = target.find (id);
        if (it == target.end()) continue;

        auto* prm = apvts.getParameter (id);
        if (prm == nullptr) continue;
        if (isDiscrete (id))
        {
            const auto cl = clusterOf (id);
            if (! clusterTakesTarget.count (cl))
                clusterTakesTarget[cl] = random.nextFloat() < intensity || intensity >= 1.0f;
            if (clusterTakesTarget[cl]) out[id] = it->second;
        }
        else
        {
            const float a = prm->convertTo0to1 (cur), b = prm->convertTo0to1 (it->second);
            out[id] = prm->convertFrom0to1 (a + (b - a) * intensity);
        }
    }

    // 3) tonalidade sugerida pela voz (so com KEY destravado)
    if ((s.locks & (1u << LockKey)) == 0 && s.autoKey && key.valid && intensity > 0.0f)
    {
        out["key"] = (float) key.key;
        out["scale"] = (float) key.scale;
    }

    if (intensity > 0.0f)
        sanitise (out, current, s.locks);

    // limites dos parametros
    for (auto& [id, v] : out)
        if (auto* prm = apvts.getParameter (id))
            v = prm->convertFrom0to1 (prm->convertTo0to1 (v));
    return out;
}
} // namespace voc::presets
