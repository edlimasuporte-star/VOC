# VOC — by THEEDLIMA

Sintetizador / ressintetizador vocal em tempo real (VST3, AU, Standalone) para Windows 10/11 e macOS 11+ (Universal: Apple Silicon + Intel).

> **Estado atual: fase 4 de 8** — afinação estilo Auto-Tune (KEY/SCALE, modo MIDI, Key Follow), harmonizador com 4 vozes (6 modos, coro, arpejador), FORMANT e **vocoder com carrier synth** (4 estilos, incluindo Talk Box por LPC, sidechain, sibilância e ruído). Latência de 9 ms (432 amostras a 48 kHz). Moduladores, efeitos e a interface definitiva entram nas próximas fases. A interface atual é provisória: o botão EDIT mostra a lista completa de parâmetros.

## Compilar

Requisitos: CMake 3.22+, compilador C++20 (Xcode/Command Line Tools no macOS, Visual Studio 2022 no Windows). O JUCE 8 é baixado automaticamente (FetchContent).

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j
ctest --test-dir build -C Release --output-on-failure
```

Binários gerados em `build/VOC_artefacts/Release/` (`VST3/VOC.vst3`, `AU/VOC.component`, `Standalone/VOC.app` ou `VOC.exe`).

## Instalação manual

| Formato | macOS | Windows |
|---|---|---|
| VST3 | `~/Library/Audio/Plug-Ins/VST3/` | `C:\Program Files\Common Files\VST3\` |
| AU | `~/Library/Audio/Plug-Ins/Components/` | — |

### Liberar no Gatekeeper (builds sem assinatura)

Builds do CI sem os secrets da Apple não são assinados. Após copiar os arquivos, rode:

```bash
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/VOC.vst3 ~/Library/Audio/Plug-Ins/Components/VOC.component
```

## CI (GitHub Actions)

`.github/workflows/build.yml` compila em macOS (Universal) e Windows a cada push, roda os testes de unidade, o **pluginval nível 8** e o **auval** (macOS), e publica os binários como artifacts. Tags `v*` geram uma GitHub Release.

Assinatura e notarização no macOS são ativadas automaticamente quando estes secrets existem no repositório: `APPLE_DEVELOPER_ID`, `APPLE_TEAM_ID`, `APPLE_APP_PASSWORD`, `APPLE_ID`, `APPLE_CERT_P12` (certificado Developer ID em base64) e `APPLE_CERT_PASSWORD`.

## Parâmetros

| ID | Nome no host | Valores | Função |
|---|---|---|---|
| `key` | Key | C, C#, D … B (12 passos) | Tonalidade |
| `scale` | Scale | Major, Minor, Harmonic Minor, Chromatic, Major/Minor Pentatonic, Dorian, Phrygian, Lydian, Mixolydian, Locrian, Custom | Escala |
| `mode` | Mode | Auto / MIDI | **Auto:** corrige para a escala; se chegar nota MIDI, ela assume. **MIDI:** só as notas do teclado/clipe definem o alvo (sem nota, a voz passa natural) |
| `retune` | Retune Speed | 0–400 ms | Macro TUNE. 0 ms = hard tune robótico; valores altos = natural |
| `humanize` | Humanize | 0–100 % | Deixa a correção mais lenta em notas sustentadas (preserva vibrato) |
| `transpose` | Transpose | −24 a +24 st | Transpõe a voz corrigida |
| `vocalRange` | Vocal Range | Soprano, Alto / Tenor, Baritone / Bass, Instrument | Faixa de busca do detector |
| `inputGate` | Input Gate | −80 a −10 dB | Abaixo disso o sinal é tratado como silêncio |
| `keyFollow` | Key Follow MIDI | On / Off | Uma nota recebida no canal configurado define a tonalidade |
| `keyFollowChannel` | Key Follow Channel | 1–16 (padrão 16) | Canal MIDI do Key Follow |
| `custom0`…`custom11` | Custom C … Custom B | On / Off | Teclas da escala Custom (absolutas, não dependem da Key) |
| `mix` | Mix | 0–100 % | Seco / processado |
| `output` | Output Gain | −24 a +12 dB | Ganho de saída |
| `liveMode` | Engine Mode | Live / Studio | (algoritmo Studio entra na fase 5) |
| `bypass` | Bypass | On / Off | Sem clique (crossfade de 10 ms), mantendo a latência |

### Harmonizador (fase 3)

| ID | Nome no host | Valores | Função |
|---|---|---|---|
| `harmony` | Harmony | 0–100 % | Macro HARMONY: volume das vozes de harmonia (0 = só afinação) |
| `formant` | Formant | −12 a +12 st | Macro FORMANT da voz principal (criança ↔ gigante), sem mudar o pitch |
| `leadLevel` | Lead Level | −60 (mudo) a +6 dB | Volume da voz principal afinada (mude para ter só a pilha de vozes) |
| `harmonyMode` | Harmony Mode | Scale, Fixed, MIDI Poly, MIDI Channels, Chord, Chord MIDI | Como as notas das harmonias são escolhidas (ver abaixo) |
| `chordRoot` / `chordType` | Chord Root / Chord Type | C…B / Major, Minor, 7, Maj7, Min7, Sus2, Sus4, Dim, Aug, Add9, Min9, Power | Acorde do modo Chord |
| `chordVoicing` | Chord Voicing | Closed / Open | Vozes juntas ou abertas (alternadas uma oitava abaixo) |
| `chordRegister` | Chord Register | −12 a +12 st | Desloca a região do acorde em relação à voz |
| `harmonyGlide` | Harmony Glide | 0–1000 ms | Portamento entre notas das harmonias |
| `harmonyFreeze` | Harmony Freeze | On / Off | Congela as notas atuais das harmonias |
| `velocitySens` | Velocity Sensitivity | 0–100 % | Volume das vozes MIDI segue a força da nota |
| `choirSize` | Choir Size | 1–8 | Vozes em uníssono por harmonia (coro) |
| `choirDetune` / `choirTiming` / `choirSpread` | Choir Detune / Timing / Spread | 0–50 ct / 0–60 ms / 0–100 % | Variação de afinação, tempo e abertura estéreo do coro |
| `arpMode` / `arpDirection` / `arpRate` | Arp / Arp Direction / Arp Rate | Off, 1–4 Oct / Up, Down, Up Down, Down Up / 1/4 … 1/32 | Arpejador sobre as notas MIDI (sincronizado ao BPM) |
| `v1…v4On`, `Interval`, `Level`, `Pan`, `Octave`, `Detune`, `Formant`, `Humanize` | Voice N … | | Liga, intervalo (graus no modo Scale, semitons no Fixed), volume, pan, oitava, desafinação, formant e humanização de cada voz |

**Modos de harmonia**
- **Scale:** intervalos dentro da escala (2 = terça, 4 = quinta, 7 = oitava; negativos = abaixo). Acompanha a afinação da voz.
- **Fixed:** intervalos fixos em semitons, em paralelo.
- **MIDI Poly:** cada nota tocada vira uma voz (até 8). Com o arpejador ligado, toca as notas em sequência.
- **MIDI Channels:** a voz N segue o canal MIDI N (1 a 4).
- **Chord:** acorde fixo; as vozes ocupam as notas do acorde mais próximas da voz cantada.
- **Chord MIDI:** igual ao Chord, mas o acorde vem das notas tocadas (troque o acorde pelo teclado ou por um clip MIDI).

**Pilha de vozes tocada no teclado (som de coral sintético):** modo **MIDI Poly**, HARMONY em 100 %, Lead Level em −60 dB, Choir Size 3–4 e Humanize ~30 %. Mande uma faixa MIDI para o VOC (ver abaixo) e cante segurando acordes.

### Vocoder e carrier synth (fase 4)

| ID | Nome no host | Valores | Função |
|---|---|---|---|
| `vocoder` | Vocoder | 0–100 % | Quantidade do vocoder na mistura (0 = desligado, sem custo de CPU) |
| `vocoderStyle` | Vocoder Style | Classic, Bright, Smooth, Talk Box | Classic/Bright/Smooth: banco de bandas (normal, mais estreito e agudo, mais largo e suave). **Talk Box**: filtro de formantes por predição linear (LPC), som "falado" de talk box |
| `carrierSource` | Carrier Source | Synth / Sidechain | Carrier interno ou um instrumento na entrada sidechain (se o sidechain não estiver conectado, usa o synth) |
| `synthNotes` | Synth Notes | Auto, Voice, MIDI, Voice + Harmony | **Auto:** toca as notas MIDI quando houver, senão segue a voz afinada. **Voice:** segue a voz afinada (com TUNE em 0 = robô clássico). **MIDI:** só o teclado (polifônico, até 10 notas). **Voice + Harmony:** voz + notas das harmonias (acorde vocoderizado, mesmo com HARMONY em 0) |
| `vocoderBands` | Vocoder Bands | 16, 20, 24, 32, 40 | Número de bandas (estilos de banda) |
| `vocoderAttack` / `vocoderRelease` | Vocoder Attack / Release | 0,5–50 ms / 5–500 ms | Velocidade dos envelopes das bandas |
| `vocoderEmphasis` | Vocoder Emphasis | 0–100 % | Realce de agudos (até +12 dB): mais inteligível |
| `vocoderDynamics` | Vocoder Dynamics | 0–200 % | 100 % segue a voz; menos comprime, mais expande |
| `sibilance` / `sibilanceMode` | Sibilance / Sibilance Mode | 0–100 % / Blend, Exclusive | Deixa passar os "s" e "ch" da voz original. Exclusive corta o synth nesses trechos |
| `osc1Wave`, `osc1Octave`, `osc1Level` | Osc 1 … | Saw, Square, Pulse, Triangle, Sine, Supersaw / −2…+2 / dB | Oscilador 1 |
| `osc2Wave`, `osc2Octave`, `osc2Semi`, `osc2Fine`, `osc2Level` | Osc 2 … | idem + semitom e fine (ct) | Oscilador 2 (padrão: serra +8 ct, −6 dB, som encorpado) |
| `pulseWidth` | Pulse Width | 5–95 % | Largura da onda Pulse |
| `unison`, `unisonDetune`, `unisonSpread` | Unison … | 1–7 / 0–100 ct / 0–100 % | Vozes por oscilador, desafinação e abertura estéreo (Supersaw sempre usa 7) |
| `subLevel` | Sub Level | dB | Sub-oscilador (quadrada uma oitava abaixo) |
| `noiseLevel` / `noiseColor` | Noise Level / Noise Color | dB / −100 (escuro) … +100 (brilhante) | Ruído no carrier: dá consoantes e ar ao vocoder |
| `synthTone` | Synth Tone | 0–100 % | Filtro passa-baixa do carrier (100 % = aberto) |
| `synthAttack` / `synthRelease` | Synth Attack / Release | ms | Envelope das notas do synth |
| `portamento` / `portaMode` | Portamento / Portamento Mode | 0–1000 ms / Always, Legato | Glide entre notas |
| `bendRange` | Pitch Bend Range | 0–24 st | Alcance do pitch bend do MIDI |

O macro **FORMANT** também move os formantes do vocoder (voz de criança ↔ gigante sem mudar as notas do synth).

**Receitas rápidas**
- **Robô clássico:** TUNE 0, VOCODER 100 %, Lead Level −60 dB, Synth Notes *Voice*, Osc 1 Saw.
- **Vocoder de teclado:** Synth Notes *MIDI*, VOCODER 100 %, Lead Level −60 dB; mande uma faixa MIDI para o VOC e toque acordes enquanto canta.
- **Talk box com instrumento:** Vocoder Style *Talk Box*, Carrier Source *Sidechain*; no Ableton, no device do VOC escolha a faixa do synth/guitarra em *Sidechain*.
- **Coral sintético:** Synth Notes *Voice + Harmony*, Harmony Mode *Scale*, vozes 1–4 ligadas, VOCODER 100 %, HARMONY 0–30 %, Osc 1 Supersaw.

`key` e `scale` são os dois primeiros parâmetros (aparecem no topo do device no Ableton) e usam IDs com versão, para que automações continuem válidas em atualizações.

## Uso no Ableton Live (afinação)

- **Automação / clip envelope da tonalidade:** automatize `Key` e `Scale` na faixa (Arrangement) ou num clip envelope (Session). O host mostra os nomes ("C#", "Minor").
- **MIDI Map:** Cmd/Ctrl+M, clique no parâmetro Key no device e gire um knob do controlador. Os 12 passos são respeitados.
- **Mandar MIDI para o VOC** (modo MIDI da afinação ou modos MIDI da harmonia):
  1. Coloque o VOC na faixa de áudio da voz.
  2. Crie uma faixa MIDI. Em *MIDI To*, escolha a faixa da voz e, no segundo menu, **VOC**.
  3. Arme/monitore a faixa MIDI e toque: a voz vai para as notas tocadas.
- **Key Follow MIDI (setlist ao vivo):** ligue *Key Follow MIDI* e mande, pelo canal 16, um clip com uma nota por música (ex.: C# = música em C#). A tonalidade muda na hora e o parâmetro Key é atualizado no host.

## Roteiro

1. ✅ Esqueleto JUCE/CMake + CI
2. ✅ Detecção de pitch + correção (KEY/SCALE, modo MIDI)
3. ✅ Harmonizador (Scale/MIDI/Chord), 4 vozes
4. ✅ Carrier synth + vocoder + formant + ruído
5. Moduladores, efeitos, modo LIVE/STUDIO
6. UI Vintage Rack + visualizador do capacete + knob KEY
7. Presets de fábrica, gerenciador e botão MIND
8. Testes, otimização, instaladores e Release v1.0.0
