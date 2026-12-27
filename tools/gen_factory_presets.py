# Gera os presets de fabrica do VOC (XML, so os parametros diferentes do padrao).
# Uso: python3 tools/gen_factory_presets.py Source/presets/factory
import os, sys
out = sys.argv[1]
os.makedirs(out, exist_ok=True)
for f in os.listdir(out):
    if f.endswith('.xml'): os.remove(os.path.join(out, f))

def voices(*vs):
    """vs: tuplas (interval, level, pan) -> liga as vozes na ordem; as demais desligadas."""
    d = {}
    for i in range(4):
        n = i + 1
        if i < len(vs):
            iv, lv, pan = vs[i]
            d.update({f'v{n}On': 1, f'v{n}Interval': iv, f'v{n}Level': lv, f'v{n}Pan': pan})
        else:
            d[f'v{n}On'] = 0
    return d

def plate(mix, decay=1.8, size=50): return {'reverbOn': 1, 'reverbType': 1, 'reverbMix': mix, 'reverbDecay': decay, 'reverbSize': size}
def hall(mix, decay=3.2, size=75):  return {'reverbOn': 1, 'reverbType': 2, 'reverbMix': mix, 'reverbDecay': decay, 'reverbSize': size}
def room(mix, decay=1.0, size=35):  return {'reverbOn': 1, 'reverbType': 0, 'reverbMix': mix, 'reverbDecay': decay, 'reverbSize': size}
def doubler(mix=40, depth=50): return {'chorusOn': 1, 'chorusMode': 0, 'chorusMix': mix, 'chorusDepth': depth}
def chorus(mix=35, rate=0.7, depth=45): return {'chorusOn': 1, 'chorusMode': 1, 'chorusMix': mix, 'chorusRate': rate, 'chorusDepth': depth}
def wide(mix=45): return {'chorusOn': 1, 'chorusMode': 2, 'chorusMix': mix}
# divisoes: 4=1/4 5=1/8 6=1/16 11=1/4D 12=1/8D
def delay(div, mix, fb=35, pp=0, hc=7000, lc=200): return {'delayOn': 1, 'delaySync': 1, 'delayDivision': div, 'delayMix': mix, 'delayFeedback': fb, 'delayPingPong': pp, 'delayHighCut': hc, 'delayLowCut': lc}
def drive(t, amt, mix, tone=65): return {'driveOn': 1, 'driveType': t, 'driveAmount': amt, 'driveMix': mix, 'driveTone': tone}
def lowpass(cut, res=15): return {'filterOn': 1, 'filterType': 0, 'filterCutoff': cut, 'filterResonance': res}
# waves: 0 Saw 1 Square 2 Pulse 3 Triangle 4 Sine 5 Supersaw
def synth(w1, w2=None, semi2=0, l2=-6, uni=1, det=20, sub=-60, noise=-30, tone=90, att=5, rel=90, porta=0, oct1=0, oct2=0):
    d = {'osc1Wave': w1, 'osc1Octave': oct1, 'unison': uni, 'unisonDetune': det, 'subLevel': sub, 'noiseLevel': noise,
         'synthTone': tone, 'synthAttack': att, 'synthRelease': rel, 'portamento': porta}
    if w2 is None: d['osc2Level'] = -60
    else: d.update({'osc2Wave': w2, 'osc2Semi': semi2, 'osc2Level': l2, 'osc2Octave': oct2})
    return d
# vocoderStyle: 0 Classic 1 Bright 2 Smooth 3 Talk Box; bands idx: 0=16 1=20 2=24 3=32 4=40
# synthNotes: 0 Auto 1 Voice 2 MIDI 3 Voice+Harmony
def vocoder(amount, style, bands=3, notes=0, att=4, rel=40): return {'vocoder': amount, 'vocoderStyle': style, 'vocoderBands': bands, 'synthNotes': notes, 'vocoderAttack': att, 'vocoderRelease': rel}
# quatro "cantores" diferentes (nos modos MIDI as notas se revezam entre eles)
def people():
    return M(voices((2,-5,-35),(4,-6,35),(-3,-6,-75),(7,-7,75)),
             {'v1Formant': -1.0, 'v2Formant': 0.8, 'v3Formant': -2.2, 'v4Formant': 1.6, 'v1Humanize': 25, 'v2Humanize': 35, 'v3Humanize': 30, 'v4Humanize': 40})

# ORBIT (v1.1). modos: 0 Wide Echo, 1 Dense Hall, 2 Bloom, 3 Shimmer, 4 Dark Tail, 5 Cloud
def orbit(mode, mix, fb, time=500, density=60, duck=40, mod=40, rate=0.4, low=120, high=9000, width=100, sync=0, div=4):
    return {'orbitOn': 1, 'orbitMode': mode, 'orbitMix': mix, 'orbitFeedback': fb, 'orbitTime': time, 'orbitDensity': density,
            'orbitDuck': duck, 'orbitModDepth': mod, 'orbitModRate': rate, 'orbitLowCut': low, 'orbitHighCut': high,
            'orbitWidth': width, 'orbitSync': sync, 'orbitDivision': div}

def M(*ds):
    r = {}
    for d in ds: r.update(d)
    return r

P = {
 'POP': [
  ('Glass Choir',     M({'retune': 10, 'harmony': 70, 'choirSize': 3, 'choirDetune': 10, 'tone': 20}, voices((2,-5,-40),(4,-7,40)), doubler(35), plate(18))),
  ('Neon Halo',       M({'retune': 5, 'harmony': 60, 'tone': 25}, voices((2,-5,-35),(4,-7,35),(7,-11,0)), vocoder(15, 1), synth(5, uni=7, det=18), hall(20, 2.6), delay(12, 14, 30, 1))),
  ('Sugar Stack',     M({'retune': 15, 'harmony': 80, 'choirSize': 2}, voices((2,-5,-50),(4,-6,50),(-3,-8,-80),(7,-10,80)), chorus(30), room(16))),
  ('Radio Shine',     M({'retune': 8, 'harmony': 40, 'tone': 30}, voices((2,-6,-30)), drive(0, 6, 40), plate(12, 1.4))),
  ('Bright Duet',     M({'retune': 12, 'harmony': 60}, voices((2,-4,-20)), doubler(40), delay(4, 12, 25))),
  ('Satin Fifths',    M({'retune': 18, 'harmony': 55, 'humanize': 20}, voices((4,-6,-45),(7,-9,45)), hall(24, 2.8))),
  ('Sparkle Doubles', M({'retune': 10, 'harmony': 35, 'tone': 25}, voices((2,-7,-60),(-2,-9,60)), wide(40), delay(5, 15, 30, 1))),
  ('Arena Lift',      M({'retune': 12, 'harmony': 75, 'choirSize': 4, 'choirSpread': 85}, voices((2,-5,-40),(4,-6,40),(-3,-8,-75),(7,-10,75)), hall(28, 3.4), delay(11, 16, 30))),
 ],
 'ALTERNATIVE': [
  ('Timber Stack',     M({'retune': 25, 'harmonyMode': 2, 'harmony': 80, 'formant': -3, 'leadLevel': -6, 'choirSize': 2}, vocoder(60, 2, 3, 2), synth(0, 0, -12, -8, uni=3), hall(26, 3.5))),
  ('Hollow Cathedral', M({'retune': 30, 'harmony': 60, 'formant': -4, 'choirSize': 4}, voices((2,-6,-50),(4,-7,50),(-3,-8,0)), vocoder(70, 0, 3, 3), synth(0, 3, 12, -10), hall(32, 4.5, 90))),
  ('Paper Lungs',      M({'retune': 40, 'harmonyMode': 2, 'harmony': 70, 'formant': -5, 'choirSize': 3}, chorus(30, 0.4), lowpass(4500), plate(22, 2.2))),
  ('Static Psalm',     M({'retune': 20, 'harmony': 45, 'formant': -2}, voices((2,-7,-40),(4,-8,40)), vocoder(55, 1, 3, 2), synth(0, 0, 0, -6, uni=3, det=25), drive(0, 8, 45), room(18, 1.2))),
  ('Low Tide Choir',   M({'retune': 35, 'harmony': 65, 'formant': -6, 'choirSize': 3}, voices((-3,-5,-40),(-5,-7,40)), {'v1Octave': 0, 'v2Octave': 0}, hall(30, 3.8))),
  ('Broken Organ',     M({'retune': 25, 'harmony': 0, 'formant': -3}, vocoder(65, 0, 2, 2), synth(1, 1, 12, -8), {'lfo1Dest': 6, 'lfo1Sync': 1, 'lfo1Division': 5, 'lfo1Amount': 25, 'lfo1Shape': 0}, room(20, 1.4))),
  ('Ghost Parade',     M({'retune': 30, 'harmonyMode': 2, 'harmony': 75, 'formant': -2, 'choirSize': 2}, delay(4, 22, 40, 1), hall(28, 3.0))),
  ('Velvet Machine',   M({'retune': 22, 'harmony': 50, 'formant': -3}, voices((2,-6,-35),(4,-8,35)), vocoder(50, 2, 3, 3), synth(0, 5, 0, -9, uni=5), chorus(35), lowpass(6000, 25), {'lfo2Dest': 3, 'lfo2Amount': 20, 'lfo2Sync': 1, 'lfo2Division': 3}, plate(20))),
 ],
 'INDIE': [
  ('Folk Ghost',       M({'retune': 80, 'humanize': 40, 'harmony': 45}, voices((2,-6,-30)), doubler(35), plate(22, 2.0))),
  ('Porch Light',      M({'retune': 120, 'humanize': 35, 'harmony': 35}, voices((-3,-7,25)), doubler(30), room(20, 1.1))),
  ('Linen Thirds',     M({'retune': 90, 'humanize': 50, 'harmony': 50}, voices((2,-6,-40),(-2,-8,40)), doubler(35, 40), plate(18))),
  ('Attic Tape',       M({'retune': 100, 'humanize': 30, 'harmony': 30, 'tone': -15}, voices((2,-8,-30)), drive(0, 10, 60, 50), lowpass(6500, 10), room(18))),
  ('Slow River',       M({'retune': 150, 'humanize': 45, 'harmony': 40}, voices((4,-7,-35)), delay(4, 18, 30), hall(24, 3.0))),
  ('Wool Sweater',     M({'retune': 70, 'humanize': 30, 'harmony': 25, 'tone': -20}, voices((2,-9,-25)), doubler(45), plate(16, 1.6))),
  ('Campfire Doubles', M({'retune': 90, 'humanize': 60, 'harmony': 40, 'choirSize': 2, 'choirTiming': 35}, voices((2,-7,-45),(-3,-8,45)), doubler(30), room(22, 1.2))),
  ('Morning Fog',      M({'retune': 110, 'humanize': 40, 'harmony': 55, 'vibratoDepth': 10, 'tone': -15}, voices((2,-6,-40),(4,-8,40)), hall(34, 3.6))),
 ],
 'ELECTRONIC': [
  ('Robot Gospel',     M({'retune': 0, 'harmony': 60}, voices((2,-6,-40),(4,-7,40)), vocoder(70, 0, 4, 3), synth(5, uni=7, det=22), plate(20))),
  ('Chrome Lead',      M({'retune': 0, 'harmony': 0}, wide(40), drive(1, 6, 35), delay(12, 20, 35, 1), plate(14))),
  ('Laser Saw',        M({'retune': 0, 'harmony': 0}, vocoder(80, 1, 4, 1), synth(5, 0, 12, -9, uni=7, det=30), delay(5, 12, 30, 1), room(14))),
  ('Circuit Preacher', M({'retune': 0, 'harmony': 30}, voices((4,-8,0)), vocoder(60, 3, 3, 1), synth(0, 1, 0, -8))),
  ('Digital Halo',     M({'retune': 0, 'harmony': 70, 'choirSize': 3}, voices((2,-5,-50),(4,-6,50),(-3,-8,-80),(7,-10,80)), hall(30, 3.2), delay(11, 14, 30, 1))),
  ('Bit Pilot',        M({'retune': 0, 'harmony': 20}, voices((7,-10,0)), vocoder(30, 0, 3, 1), synth(1), drive(3, 10, 40), {'filterOn': 1, 'filterType': 2, 'filterCutoff': 1800, 'filterResonance': 35, 'lfo1Dest': 3, 'lfo1Sync': 1, 'lfo1Division': 4, 'lfo1Amount': 35})),
  ('Hyperdrive Choir', M({'retune': 0, 'harmony': 75, 'choirSize': 2}, voices((2,-6,-40),(4,-6,40),(7,-9,0)), vocoder(60, 0, 3, 3), synth(5, uni=7), lowpass(9000, 30), {'lfo1Dest': 3, 'lfo1Sync': 1, 'lfo1Division': 4, 'lfo1Amount': 25}, plate(18))),
  ('Night Runner',     M({'retune': 0, 'harmony': 0}, vocoder(45, 2, 3, 1), synth(1, 0, 0, -6, porta=60), delay(11, 22, 40, 1), plate(20, 2.2))),
 ],
 # v1.1: categoria nova (depois das 4 originais: os numeros de Program Change 0-31 nao mudam)
 'SPACE': [
  ('Event Horizon',    M({'retune': 15, 'harmony': 40}, voices((2,-6,-35),(4,-8,35)), orbit(1, 35, 85, time=1200, density=70, duck=50))),
  ('Zero Gravity',     M({'retune': 20, 'harmony': 55}, voices((2,-6,-40),(-3,-8,40)), doubler(30), orbit(2, 40, 75, time=800, density=80, duck=40))),
  ('Star Choir',       M({'retune': 12, 'harmony': 70, 'choirSize': 3}, voices((2,-5,-45),(4,-6,45),(7,-10,0)), orbit(3, 30, 78, time=700, duck=35, high=11000))),
  ('Deep Field',       M({'retune': 60, 'humanize': 30, 'harmony': 35, 'formant': -2}, voices((-3,-7,0)), orbit(4, 35, 88, time=1500, density=75, duck=45, low=150))),
  ('Slingshot',        M({'retune': 5, 'harmony': 30}, voices((2,-8,-30)), orbit(0, 30, 55, density=20, duck=30, mod=15, sync=1, div=4))),
  ('Nebula Drift',     M({'retune': 25, 'harmony': 45}, voices((2,-7,-40),(4,-8,40)), vocoder(30, 2, 3, 3), synth(0, 5, 0, -9, uni=5), orbit(5, 45, 80, time=1000, mod=80, duck=40))),
  ('Moon Relay',       M({'retune': 0, 'harmony': 0}, wide(35), orbit(0, 25, 45, density=30, duck=25, mod=20, sync=1, div=12))),
  ('Solar Wind',       M({'retune': 0, 'harmony': 40}, voices((4,-7,0)), vocoder(55, 0, 3, 3), synth(5, uni=7, det=24), orbit(3, 30, 70, time=600, duck=30))),
 ],
 # v1.2: harmonias densas e ideias alternativas. (MIDI) = precisa de um teclado mandando notas para o VOC
 'HARMONY LAB': [
  # (MIDI) cada tecla vira uma secao de coro: ate 8 notas x 3 cantores
  ('Stacked Cathedral', M({'harmonyMode': 2, 'harmony': 90, 'retune': 20, 'humanize': 15, 'leadLevel': -2, 'velocitySens': 65, 'harmonyGlide': 20,
                           'choirSize': 3, 'choirDetune': 9, 'choirTiming': 24, 'choirSpread': 90}, people(), hall(26, 3.4))),
  # (MIDI) coro + synth suave cantando o mesmo acorde
  ('Velvet Crowd',      M({'harmonyMode': 2, 'harmony': 75, 'retune': 25, 'leadLevel': -3, 'velocitySens': 50, 'choirSize': 2, 'choirDetune': 12},
                          people(), vocoder(35, 2, 3, 2), synth(3, 0, 0, -10, uni=5, det=14, att=20, rel=220), chorus(25, 0.4), plate(20, 2.4))),
  # (MIDI) o acorde escorrega de um para o outro
  ('Sliding Chords',    M({'harmonyMode': 5, 'harmony': 85, 'harmonyGlide': 260, 'retune': 45, 'choirSize': 3, 'choirDetune': 14, 'choirSpread': 85},
                          people(), orbit(2, 28, 60, time=600, density=75, duck=45))),
  # 3a + 5a + 7a + 9a sempre dentro da escala
  ('Ninth Bloom',       M({'harmony': 80, 'retune': 18, 'choirSize': 2, 'choirDetune': 8, 'choirSpread': 80},
                          voices((2,-6,-30),(4,-7,30),(6,-8,-75),(8,-10,75)), plate(22, 2.4))),
  # quintas e quartas empilhadas: aberto e luminoso
  ('Quintal Glow',      M({'harmony': 78, 'retune': 22, 'choirSize': 2, 'tone': 10},
                          voices((-3,-6,-55),(4,-6,55),(8,-9,-85),(-7,-7,0)), orbit(3, 18, 60, time=500, duck=50), room(10))),
  # vozes de gigante uma e duas oitavas abaixo
  ('Giant Below',       M({'harmony': 85, 'retune': 30, 'choirSize': 3, 'choirDetune': 10},
                          voices((-7,-4,0),(-7,-7,-40),(-3,-8,40)), {'v1Formant': -4, 'v2Octave': -1, 'v2Formant': -6, 'v3Formant': -3}, hall(18, 2.6))),
  # quartos de tom e formants opostos: a harmonia "entre as teclas"
  ('Between Keys',      M({'harmony': 72, 'retune': 35, 'humanize': 20, 'choirSize': 2},
                          voices((2,-6,-60),(4,-7,60),(6,-9,-25),(-3,-8,25)),
                          {'v1Detune': -28, 'v2Detune': 22, 'v3Detune': 38, 'v4Detune': -18, 'v1Formant': 2, 'v2Formant': -2.5, 'v3Formant': 4, 'v4Formant': -4},
                          orbit(5, 22, 65, time=700, mod=70, duck=50))),
  # (MIDI) segure um acorde: as vozes viram um arpejo em semicolcheias
  ('Prism Arp',         M({'harmonyMode': 2, 'harmony': 85, 'retune': 5, 'arpMode': 2, 'arpDirection': 2, 'arpRate': 3, 'harmonyGlide': 0, 'velocitySens': 0},
                          people(), delay(12, 18, 35, 1), orbit(0, 14, 40, density=25, duck=30, sync=1, div=4))),
 ],
}

def esc(s): return s.replace('&', '&amp;').replace('"', '&quot;')
count = 0
for cat, presets in P.items():
    assert len(presets) >= 8, cat
    for i, (name, params) in enumerate(presets):
        fn = f"{cat.replace(' ', '_')}_{i+1:02d}_{name.replace(' ', '_')}.xml"
        with open(os.path.join(out, fn), 'w') as f:
            f.write('<?xml version="1.0" encoding="UTF-8"?>\n')
            f.write(f'<VOCPreset name="{esc(name)}" category="{cat}" version="1">\n')
            for k, v in params.items():
                f.write(f'  <PARAM id="{k}" value="{v}"/>\n')
            f.write('</VOCPreset>\n')
        count += 1
print(count, 'presets')
