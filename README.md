# VOC — by THEEDLIMA

Sintetizador / ressintetizador vocal em tempo real (VST3, AU, Standalone) para Windows 10/11 e macOS 11+ (Universal: Apple Silicon + Intel).

> **Versão 1.2.0.** Afinação estilo Auto-Tune (KEY/SCALE, modo MIDI, Key Follow), harmonizador com 4 vozes, FORMANT, vocoder com carrier synth (incluindo Talk Box), moduladores, FX RACK, modo LIVE/STUDIO (9 ms / 29 ms), interface Vintage Rack com capacete e knob KEY, MIDI Learn, o módulo espacial **ORBIT**, equalizador de 8 bandas, 48 presets de fábrica, gerenciador de presets, Program Change e o botão MIND.

## Instalação

Baixe os instaladores na página de [Releases](https://github.com/edlimasuporte-star/VOC/releases):

- **macOS:** `VOC-1.2.0-macOS.pkg`. Instala o VST3 em `/Library/Audio/Plug-Ins/VST3`, o AU em `/Library/Audio/Plug-Ins/Components` e o app em `/Applications` (em *Personalizar* dá para escolher os componentes).
- **Windows:** `VOC-1.2.0-Windows-Setup.exe`. Instala o VST3 em `C:\Program Files\Common Files\VST3` e o app Standalone em `C:\Program Files\THEEDLIMA\VOC`.

Depois de instalar, reescaneie os plugins na DAW (Ableton Live: *Settings → Plug-Ins → Rescan*). O VOC aparece em **THEEDLIMA**.

Também há arquivos `.zip` com os plugins soltos, para instalação manual (tabela abaixo).

**Guia do usuário (PDF):** [Português](docs/manual/VOC_Guia_do_Usuario_PT-BR.pdf) · [Español](docs/manual/VOC_Guia_del_Usuario_ES.pdf) · [English](docs/manual/VOC_User_Guide_EN.pdf). Gerado por `tools/manual/build_manual.py`.

**Requisitos:** macOS 11 ou mais novo (Apple Silicon ou Intel), Windows 10/11 64 bits, host VST3 ou AU, 44,1 a 192 kHz, buffers de 32 a 2048 amostras.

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

Builds do CI sem os secrets da Apple não são assinados nem notarizados. Para o `.pkg`: no **macOS 15 ou mais novo**, tente abrir, feche o aviso e vá em *Ajustes do Sistema → Privacidade e Segurança → Abrir Mesmo Assim*; no macOS 14 ou anterior, clique com o botão direito → *Abrir*. Para os plugins copiados à mão, rode:

```bash
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/VOC.vst3 ~/Library/Audio/Plug-Ins/Components/VOC.component
```

## CI (GitHub Actions)

`.github/workflows/build.yml` compila em macOS (Universal) e Windows a cada push, roda os testes de unidade, o **pluginval nível 8** e o **auval** (macOS), e publica os binários como artifacts. Tags `v*` geram uma GitHub Release.

Cada build gera os instaladores (`.pkg` no macOS com `installer/macos/build_pkg.sh`, `.exe` no Windows com Inno Setup a partir de `installer/windows/VOC.iss`) e os `.zip`. Uma tag `v*` publica tudo numa GitHub Release, com as notas de `docs/RELEASE_NOTES.md`:

```bash
git tag v1.2.0 && git push origin v1.2.0
```

Assinatura e notarização no macOS são ativadas automaticamente quando estes secrets existem no repositório: `APPLE_DEVELOPER_ID` (ex.: `Developer ID Application: Nome (TEAMID)`), `APPLE_INSTALLER_ID` (ex.: `Developer ID Installer: Nome (TEAMID)`, assina o `.pkg`), `APPLE_TEAM_ID`, `APPLE_APP_PASSWORD` (senha de app), `APPLE_ID`, `APPLE_CERT_P12` (certificados Developer ID Application + Installer exportados em `.p12`, em base64) e `APPLE_CERT_PASSWORD`.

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
| `liveMode` | Engine Mode | Live / Studio | **Live:** 9 ms de latência (palco). **Studio:** 29 ms; as decisões de afinação chegam alinhadas com o áudio (trocas de nota mais limpas), coro completo de 8 × 8 vozes. A troca é feita sem clique e o host é avisado da nova latência |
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

### Moduladores (fase 5)

| ID | Nome no host | Valores | Função |
|---|---|---|---|
| `lfo1…`, `lfo2…` `Shape` / `Sync` / `Rate` / `Division` | LFO N Shape / Sync / Rate / Division | Sine, Triangle, Saw Up, Saw Down, Square, Random / On-Off / 0,01–20 Hz / 4/1 … 1/16D | Com Sync ligado e o transporte tocando, o LFO fica travado no compasso do host |
| `lfo1Dest` / `lfo1Amount` (idem LFO 2) | LFO N Destination / Amount | Off, Pitch, Formant, Filter Cutoff, Vocoder Level, Harmony Level, Volume, Pan, Pulse Width / −100…+100 % | Destino e profundidade (100 % = ±12 st em Pitch/Formant, ±4 oitavas no cutoff) |
| `envAttack` / `envRelease` / `envDest` / `envAmount` | Envelope … | ms / destinos acima / −100…+100 % | Seguidor de envelope da voz: quanto mais forte o canto, mais modula (ex.: abre o filtro) |
| `modulation` | Modulation | 0–100 % | Macro MODULATION: escala todos os moduladores |
| `vibratoRate` / `vibratoDepth` / `vibratoDelay` | Vibrato … | 0,1–12 Hz / 0–100 ct / 0–2000 ms | Vibrato na voz, nas harmonias e no synth; entra suavemente depois do atraso, a cada nota |

### FX RACK (fase 5)

Ordem fixa, no sinal processado (o MIX continua misturando a voz original seca):
**Doubler/Chorus → Drive → Filter → Delay → Reverb**, e no fim de tudo **Tone → Limiter**. Cada unidade liga/desliga sem clique; as caudas somem em 30 ms.

| ID | Nome no host | Valores | Função |
|---|---|---|---|
| `fxAmount` | FX Amount | 0–100 % | Macro FX AMOUNT: quantidade de todos os efeitos |
| `chorusOn`, `chorusMode`, `chorusDepth`, `chorusRate`, `chorusMix` | Chorus … | Doubler, Chorus, Wide | Doubler = dobra de gravação; Chorus = 2 vozes moduladas; Wide = abre o estéreo e some no mono |
| `driveOn`, `driveType`, `driveAmount`, `driveTone`, `driveMix` | Drive … | Tape, Tube, Fuzz, Bitcrush / 0–36 dB | Saturação com compensação de nível |
| `filterOn`, `filterType`, `filterCutoff`, `filterResonance` | Filter … | Low Pass, High Pass, Band Pass / 20 Hz–20 kHz | Filtro de saída com ressonância (alvo dos moduladores) |
| `delayOn`, `delaySync`, `delayTime`, `delayDivision`, `delayFeedback`, `delayPingPong`, `delayHighCut`, `delayLowCut`, `delayMix` | Delay … | ms ou divisão do BPM | Delay com ping-pong e filtros no retorno |
| `reverbOn`, `reverbType`, `reverbSize`, `reverbDecay`, `reverbPreDelay`, `reverbDamping`, `reverbMix` | Reverb … | Room, Plate, Hall / 0,2–12 s | Reverb algorítmico (rede de 8 linhas) |
| `orbitOn`, `orbitMode`, `orbitMix`, `orbitTime`, `orbitSync`, `orbitDivision`, `orbitFeedback`, `orbitFreeze` | Orbit … | Wide Echo, Dense Hall, Bloom, Shimmer, Dark Tail, Cloud / 20 ms–2 s | **ORBIT (v1.1):** delays e reverbs espaciais de cauda longa, depois do reverb |
| `orbitDensity`, `orbitWidth`, `orbitLowCut`, `orbitHighCut`, `orbitModRate`, `orbitModDepth`, `orbitDuck` | Orbit … | 0–100% / Hz | Difusão, largura, filtros na cauda, modulação e ducking (abaixa enquanto a voz canta) |
| `tone` | Tone | −100 (escuro) … +100 (brilhante) | Inclinação de agudos/graves (±6 dB) |
| `limiter` | Limiter | On / Off (padrão On) | Limiter de pico no fim da cadeia, teto em −0,1 dBFS |

`key` e `scale` são os dois primeiros parâmetros (aparecem no topo do device no Ableton) e usam IDs com versão, para que automações continuem válidas em atualizações.

## Interface (fase 6)

Layout **Vintage Rack**, 960 × 560, redimensionável de 75% a 200% (canto inferior direito). Tudo é vetorial, inclusive em Retina e 4K. O tamanho escolhido fica salvo no projeto.

| Elemento | O que faz |
|---|---|
| Chave alavanca + lâmpada | Liga/desliga o efeito (parâmetro `bypass`, com crossfade). Alavanca para cima e lâmpada acesa = ligado |
| Barra de presets (‹ › e visor) + **MIND** | Setas trocam o preset; clique no visor abre o navegador; MIND gera um preset novo (ver abaixo) |
| Tela do capacete | Viseira mostra a tonalidade. Em silêncio fica apagada, com a tonalidade bem fraca. Ao cantar, acende em âmbar e o capacete sobe de acordo com o nível. Embaixo, a forma de onda é desenhada da esquerda para a direita e depois rola, mostrando ~7 s de histórico |
| **TUNE / HARMONY / FORMANT / MIX** | Os 4 macros, com escala de 0 a 10 e o número atual em laranja. Arraste para girar; duplo clique volta ao padrão |
| **KEY** | Seletor de 12 posições. Clique avança uma tonalidade; arrastar ou a roda do mouse giram |
| **MAJ / MIN** | Escala maior/menor. As outras escalas ficam em EDIT → PITCH |
| **AUTO / MIDI** | Modo da afinação |
| **FX** | Abre a gaveta direto no FX RACK |
| **EDIT** | Gaveta com todos os parâmetros, em abas: PITCH (incluindo o Note Mapper da escala personalizada), HARMONY, VOICES, SYNTH, VOCODER, MOD, FX RACK e SETUP |

- **MIDI Learn:** clique com o botão direito em qualquer controle → *MIDI Learn* e mova um knob/fader do controlador (CC). O controle pisca em laranja enquanto espera. *Clear MIDI Mapping* remove a associação. Os mapeamentos ficam salvos no projeto. O KEY por CC respeita os 12 passos.
- **Desligar a animação** (economia de CPU no palco): EDIT → SETUP → *ANIMATION*. A preferência fica salva no projeto.
- Fontes: DM Mono e Archivo Black (SIL Open Font License, licenças em `Resources/fonts`).
- Para revisar a interface sem DAW: `build/tests/VOCTests --snapshot <pasta> [escala]` gera PNGs da tela principal e de cada aba da gaveta.

## Presets (fase 7)

### Presets de fábrica (48)

| POP | ALTERNATIVE | INDIE | ELECTRONIC | SPACE (v1.1, ORBIT) | HARMONY LAB (v1.2) |
|---|---|---|---|---|---|
| Glass Choir | Timber Stack ¹ | Folk Ghost | Robot Gospel | Event Horizon | Stacked Cathedral ¹ |
| Neon Halo | Hollow Cathedral | Porch Light | Chrome Lead | Zero Gravity | Velvet Crowd ¹ |
| Sugar Stack | Paper Lungs ¹ | Linen Thirds | Laser Saw | Star Choir | Sliding Chords ¹ |
| Radio Shine | Static Psalm ¹ | Attic Tape | Circuit Preacher | Deep Field | Ninth Bloom |
| Bright Duet | Low Tide Choir | Slow River | Digital Halo | Slingshot | Quintal Glow |
| Satin Fifths | Broken Organ ¹ | Wool Sweater | Bit Pilot | Nebula Drift | Giant Below |
| Sparkle Doubles | Ghost Parade ¹ | Campfire Doubles | Hyperdrive Choir | Moon Relay | Between Keys |
| Arena Lift | Velvet Machine | Morning Fog | Night Runner | Solar Wind | Prism Arp ¹ |

¹ Usam MIDI polifônico (harmonia ou notas do synth vindas de uma faixa MIDI; veja "Mandar MIDI para o VOC").

- POP: correção rápida, harmonias em 3ª e 5ª, brilho. ALTERNATIVE: pilhas de vocoder corais, formant baixo. INDIE: correção natural, harmonias folk suaves, doubler e reverb. ELECTRONIC: hard tune (0 ms), supersaw, robô, vocoder de 32/40 bandas. SPACE: vozes com o ORBIT (ecos largos, halls enormes, bloom, shimmer, nuvens), sempre com ducking para a letra ficar clara. HARMONY LAB: harmonias densas empilhadas (3ª+5ª+7ª+9ª, quintas, coros de até 8 notas no teclado) e ideias alternativas (acordes que deslizam, graves de gigante, quartos de tom, arpejo de vozes).
- Os presets de fábrica **não mudam a tonalidade**. Os arquivos ficam em `Source/presets/factory` e são gerados por `tools/gen_factory_presets.py`.

### Gerenciador

- **‹ ›** trocam o preset; **clique no visor** abre o navegador: favoritos, categorias, *Save As*, *Rename*, *Delete*, *Add to Favorites*, *New Category*, *Show Preset Folder* e *Keep KEY on Preset Change*. Um `*` depois do nome indica que o som foi alterado.
- **SAVE**: nome e categoria (uma existente ou uma nova).
- Arquivos XML (`.vocpreset`) em `~/Documents/THEEDLIMA/VOC/Presets/<Categoria>/` (no Windows: `Documentos\THEEDLIMA\VOC\Presets`). Basta copiar a pasta para fazer backup ou compartilhar. Favoritos ficam em `favorites.xml` na mesma pasta. *Delete* manda o arquivo para a Lixeira.
- **Troca sem estalo:** fade de 10 ms, troca dos valores no silêncio e fade de volta. As caudas de delay/reverb do preset anterior são limpas.
- **Program Change (pedal ao vivo):** o número do Program Change escolhe o preset na ordem da lista (0–47 = fábrica, na ordem da tabela acima, coluna por coluna: 0–31 são as categorias originais, que não mudaram na v1.1, e 32–39 a SPACE e 40–47 a HARMONY LAB; depois vêm os do usuário). No host, os 48 presets de fábrica também aparecem como programas.
- **Cadeado da tonalidade** (*Keep KEY on Preset Change*, ligado por padrão): presets e Program Change mantêm KEY/SCALE.

### MIND

O botão **MIND** gera um preset novo por randomização musical, não aleatória: parte de um preset de fábrica do estilo, varia dentro de faixas seguras e mistura com o som atual.

- Configuração em **EDIT → MIND** (ou clique com o botão direito no MIND):
  - **STYLE:** POP, ALT, INDIE, ELECTRONIC ou SURPRISE.
  - **INTENSITY:** de uma leve variação do som atual até um preset totalmente novo.
  - **LOCKS:** KEY, TUNE, HARMONY, FORMANT, MIX, SOUND (vocoder/synth), FX, MOD. Grupos travados nunca mudam.
  - **KEY DETECT:** ouve os últimos ~8 s da voz e sugere KEY/SCALE (*APPLY KEY*). Com *AUTO KEY* e o cadeado KEY destravado, o MIND já usa a tonalidade detectada.
  - **HISTORY:** *UNDO/REDO* entre os últimos 16 presets gerados; *SAVE THIS* salva o resultado.
- Regras de segurança: harmonias só em intervalos consonantes da escala (3ª, 5ª, oitava, 6ª abaixo), modulação nunca em pitch/formant, saída ≤ +1,5 dB, mix ≥ 50%, reverb ≤ 40%, feedback de delay ≤ 60%, drive ≤ 18 dB e limiter sempre ligado. LIVE/STUDIO, bypass, Key Follow, faixa vocal e gate nunca são alterados por presets nem pelo MIND.

## EQ (v1.2)

Equalizador paramétrico de 8 bandas em **EDIT → EQ**, antes de todos os efeitos (os reverbs recebem a voz já equalizada). O motor e a tela vieram do START PIANO.

- **Clique na curva** cria uma banda; **arraste** o ponto (frequência e ganho; Shift = ajuste fino); **roda do mouse** no ponto muda o Q; **botão direito** abre formato, inclinação, estéreo e dinâmico; **Alt + clique** ou **Delete** remove.
- Formatos: Bell, Low/High Shelf, Low/High Cut (6 a 96 dB/oitava), Notch, Band Pass e Tilt. Cada banda atua em Stereo, Mid, Side, Left ou Right.
- **DYN / THRESH**: banda dinâmica, que só age quando aquela região passa do limiar (bom para domar sibilância ou graves que sobram).
- Analisador de espectro ao vivo: sombra = antes, linha = depois. Latência zero.
- O EQ fica salvo nos seus presets. O **MIND nunca mexe nele**. As bandas são automatizáveis na DAW (`eqB1Freq`, `eqB1Gain`...).

## ORBIT (v1.1)

Módulo de delays e reverbs "espaciais" de cauda longa, no fim do FX RACK (botão **FX**, lâmpada **ORBIT**). Motor próprio: rede de realimentação de 16 linhas longas com difusão, modulação suave, filtros na cauda e saturação de segurança. É um módulo independente (`Source/dsp/Orbit.*`), pronto para virar um plugin separado no futuro.

| Modo | Caráter |
|---|---|
| Wide Echo | ecos estéreo largos e rítmicos (L no tempo, R em 3/4) |
| Dense Hall | hall grande e liso |
| Bloom | a cauda cresce depois que a voz para |
| Shimmer | brilho com a oitava acima dentro da cauda |
| Dark Tail | cauda longa e escura |
| Cloud | nuvem densa, bem modulada |

- **TIME** (ou **SYNC** + DIVISION no tempo da DAW), **FEEDBACK** (tamanho da cauda), **FREEZE** (segura a nuvem atual e ignora a entrada).
- **DENSITY** (ecos limpos ↔ névoa contínua), **WIDTH**, **LOW/HIGH CUT** (filtros dentro da cauda), **MOD RATE/DEPTH**.
- **DUCK**: abaixa o ORBIT enquanto você canta e solta a cauda nas pausas.
- Desligado, o ORBIT não processa nada: o som de todos os presets anteriores continua idêntico (verificado amostra por amostra).

## Uso ao vivo (dicas)

- Use o modo **LIVE** (9 ms) no palco; o **STUDIO** (29 ms, afinação mais precisa e coro completo) é para gravação e mixagem.
- Buffer de 128 amostras a 48 kHz é um bom ponto de partida. O VOC funciona de 32 a 2048.
- Ajuste o **Input Gate** (EDIT → PITCH) para o ruído do palco não disparar harmonias.
- Troque presets por **Program Change** (pedal MIDI) e mantenha a tonalidade com o cadeado KEY. Para trocar a tonalidade por música, use **Key Follow MIDI** (canal 16).
- Mapeie os macros no controlador com **MIDI Learn** (botão direito em qualquer knob).
- Se a CPU do computador estiver no limite, desligue a animação do capacete (EDIT → SETUP → ANIMATION).

## Desempenho e testes (v1.2.0)

Medido num Apple M2 Pro, em % de um núcleo, a 48 kHz e buffer de 128:

| Situação | CPU |
|---|---|
| Afinação (só a voz principal) | ~1,2% |
| Voz + 4 harmonias (coro 4) | ~1,8% |
| Voz + 4 harmonias + vocoder 40 bandas | ~2,8% |
| Tudo ligado (4 harmonias × coro 4, vocoder 40 bandas, supersaw, todos os FX), LIVE | ~3,5% |
| Tudo ligado + ORBIT (Cloud) | ~3,9% |
| Tudo ligado a 96 kHz / 192 kHz | ~6% / ~12% |

A meta do projeto é ficar abaixo de 15% num Apple M1 ou Intel i5 de 8ª geração com 4 vozes + vocoder.

A suíte de testes (`ctest`) cobre afinação, harmonia, vocoder, efeitos, moduladores, interface, presets e MIND, além dos critérios de aceite:

- 44,1 a 192 kHz × buffers de 32 a 2048, e buffers de tamanho irregular, com tudo ligado (saída finita e abaixo do teto do limiter);
- latência ≤ 10 ms no LIVE e ≤ 30 ms no STUDIO;
- harmonia por MIDI responde em menos de um buffer além da latência;
- bypass e troca de preset sem clique;
- estado completo salvo e restaurado (todos os parâmetros, MIDI Learn, preset, MIND e preferências da interface);
- silêncio na entrada gera silêncio digital na saída.

O CI ainda roda o **pluginval nível 8** (Windows e macOS) e o **auval**.

## Licenças de terceiros

- **JUCE 8** (framework de áudio). Para distribuir o VOC de forma comercial e com código fechado, é preciso ter uma licença JUCE adequada (veja os planos em juce.com); com código aberto vale a AGPLv3.
- **VST3 SDK** (Steinberg, licença MIT). VST é marca registrada da Steinberg Media Technologies GmbH.
- **Fontes DM Mono e Archivo Black** (SIL Open Font License 1.1), em `Resources/fonts`.

## Uso no Ableton Live (afinação)

- **Automação / clip envelope da tonalidade:** automatize `Key` e `Scale` na faixa (Arrangement) ou num clip envelope (Session). O host mostra os nomes ("C#", "Minor").
- **MIDI Map:** Cmd/Ctrl+M, clique no parâmetro Key no device e gire um knob do controlador. Os 12 passos são respeitados. Também dá para usar o MIDI Learn do próprio VOC (botão direito no knob KEY).
- **Macro de Audio Effect Rack:** agrupe o VOC num rack, clique com o botão direito em `Key` (ou `Scale`) → *Map to Macro*.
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
5. ✅ Moduladores, efeitos, modo LIVE/STUDIO
6. ✅ UI Vintage Rack + visualizador do capacete + knob KEY
7. ✅ Presets de fábrica, gerenciador e botão MIND
8. ✅ Testes, otimização, instaladores e Release v1.0.0
9. ✅ v1.1.0: módulo ORBIT e categoria SPACE (8 presets)
10. ✅ v1.2.0: EQ de 8 bandas e categoria HARMONY LAB (8 presets)
11. Próximos: pasta MY VOC para os presets do usuário; ORBIT como plugin separado
