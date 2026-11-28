# Referências de produto — VOC

Resumo das referências enviadas em 28/11/2026, para orientar as fases 2 a 7. São usadas **só como referência de funções**: nenhum texto, nome de controle exclusivo, preset, layout ou arte desses produtos é copiado para o VOC.

Fontes: manual do Waves OVox (38 p.), manual do Antares Harmony Engine (33 p.), manual do iZotope VocalSynth 2 (124 p.) e 4 vídeos do YouTube.

---

## 1. O que cada referência acrescenta ao VOC

### OVox (base principal, já prevista no PROMPT_VOC.md)
Itens que ainda **não** estavam explícitos no prompt e entram no escopo:

| Função | Como entra no VOC | Fase |
|---|---|---|
| Fonte de notas **Voice / MIDI / Auto** (MIDI assume quando chega nota) | Chave AUTO/MIDI já prevista; o "Auto" passa a ter esse comportamento híbrido | 2 |
| **Tolerância** de nota (cents e tempo) e **nota mínima** do detector | Parâmetros avançados na gaveta EDIT | 2 |
| Correção da voz seca: **Natural / Hard / Notes** (força a voz para as notas do MIDI/harmonia) | Modo de correção no EDIT | 2 |
| **Note Mapper**: mapear cada nota cantada para 1-8 notas (escalas, acordes, harmonias), com Spread/Fold e trava da tonalidade | Vira o modo "Chord" do harmonizador + editor de mapa na gaveta | 3 |
| **Arpejador** (1-4 oitavas, direções, rate sincronizado) | Gaveta EDIT | 3 |
| Osciladores com controle de **harmônicos**, unison com detune/spread, **ruído com cor LP/HP** | Carrier synth | 4 |
| Filtro de formantes com **Focus**, **Q**, **Speed** e **Voice Dynamics** (0-200%) | Vocoder/ressíntese | 4 |
| **Sibilância**: nível do "s" original + modo exclusivo (corta o synth no "s") | Vocoder | 4 |
| **Portamento** (Legato/Always), **Follow Pitch** (off/on/auto), bend range | Carrier synth | 4 |
| **Carrier externo por sidechain** (estilo talk box com qualquer instrumento) | Entrada sidechain opcional | 4 |
| Moduladores **orgânicos**: amplitude, pitch e formante da voz | Junto com LFOs e envelope | 5 |
| **Tone** (filtro tilt) e limiter fixo em 0 dBFS no fim da cadeia | Saída | 5 |
| Macros **MODULATION** e **EFFECTS** (quantidade global) | Gaveta EDIT / módulo FX | 5 |

### Harmony Engine (harmonizador)
| Função | Como entra no VOC | Fase |
|---|---|---|
| 7 modos de harmonia: intervalo fixo (semitons), intervalo na escala, acorde por grau, acorde por nome, acorde via MIDI, MIDI omni, **MIDI por canal (1 voz por canal)** | Os 3 modos do prompt (Scale/MIDI/Chord) ganham submodos | 3 |
| Inversão, **Spread** e **Register** dos acordes | Modo Chord | 3 |
| Sensibilidade a **velocity** do MIDI | Modos MIDI | 3 |
| **Throat length** por voz (formante individual) | Já previsto como "formant por voz" | 3 |
| Humanize: **pitch variation**, **timing variation**, naturalize | Já previsto | 3 |
| **Freeze pitch** (congela a nota da harmonia) | Gaveta EDIT | 3 |
| **Choir**: até 16 vozes em uníssono por voz de harmonia, com spread estéreo | Opção "CHOIR" por voz (limite menor no modo LIVE por causa de CPU) | 3 |
| **Bancos de harmonia** (botões de memória automatizáveis para progressões) | Até 8 slots de harmonia na gaveta, automatizáveis | 3 |
| Faixa vocal de entrada (soprano, tenor, baixo, instrumento) | Melhora o detector de pitch | 2 |

### VocalSynth 2 (efeitos e "personalidades" de voz)
| Função | Como entra no VOC | Fase |
|---|---|---|
| Vários motores de voz em paralelo (vocoder vintage/hard/smooth, voz robô digital, talk box, polifônico) | Modos de **personalidade do vocoder**: VINTAGE, HARD, SMOOTH, TALK, ROBOT | 4 |
| Vocoder com **edição de bandas** (volume por banda) | Gaveta EDIT | 4 |
| Efeitos: **Distort** (warm/analog/edgy/fuzz), **Filter**, **Ring Mod**, **Chorus**, **Delay**, **Transform** (resposta de alto-falante/rádio), **Shred** (stutter sequenciado) | Módulo FX (ver seção 3) | 5 |
| Visualizador de onda da saída | Já previsto (onda crescente) | 6 |

---

## 2. Vídeos de referência (ideias de presets)

Não consigo assistir nem ouvir vídeos. Os alvos abaixo vêm do título de cada vídeo e do trecho indicado. **Confirmar com o usuário** a descrição do som de cada trecho.

| # | Vídeo | Trecho | Som-alvo provável | Preset previsto |
|---|---|---|---|---|
| 1 | Ethan Davis — *Hands Down The Best Vocoder* (Bon Iver, Imogen Heap, Francis, Kanye) | 0:00–0:20 | Pilha harmônica tocada no teclado: voz real transposta para cada nota do MIDI, formante preservado, muito limpa e afinada | ALTERNATIVE — "Woods Stack" e variações |
| 2 | Barrows & Sun — *Vocoder/Talkbox FX Like Daft Punk, Kanye, Kavinsky* | 11:35–11:55 | Talk box / vocoder clássico com carrier saw, funk/synthwave | ELECTRONIC — talk box e robô clássico |
| 3 | LANDR — *The Only 5 Vocoder Plugins You Need in 2026* | 0:00–0:10 | Abertura com vozes vocoder modernas (alvo genérico) | ELECTRONIC / POP |
| 4 | Tom Casey Music — *New Ableton Vocoding Effects* | 9:40–9:50 | Vocoding criativo no Ableton (detalhe a confirmar) | A definir |

---

## 3. Proposta: módulo FX (reverb, delay e outros efeitos)

**Problema:** o mockup aprovado (Opção A) não tem controles de efeitos, e a tela principal precisa continuar com o mínimo de botões.

**Proposta:** um botão **FX** na tela principal, ao lado de EDIT, que abre uma **gaveta "FX RACK"** no mesmo estilo vintage (creme, madeira, knobs pretos). Ela aparece como pequenas unidades de rack empilhadas, cada uma com chave liga/desliga e lâmpada piloto.

Ordem fixa do sinal (mais estável ao vivo do que slots reordenáveis):

1. **DOUBLER / CHORUS**: mode (Doubler, Chorus, Wide), depth, rate, mix
2. **DRIVE**: tipo (Tape, Tube, Fuzz, Bitcrush), drive, tone, mix
3. **FILTER**: LP, HP ou BP, cutoff, resonance, LFO amount
4. **DELAY**: tempo sincronizado ao BPM ou em ms, feedback, ping-pong, HP/LP no retorno, mix
5. **REVERB**: tipo (Room, Plate, Hall), size, decay, pre-delay, damping, mix
6. **TONE + LIMITER**: tilt EQ e limiter de saída (sempre por último)

No topo da gaveta fica um knob **FX AMOUNT** (macro global de dry/wet). Na tela principal, o botão FX acende quando algum efeito está ativo.

Alternativa mais completa, se preferida: 5 slots reordenáveis por arrastar, como nos plugins de referência. Custa mais complexidade e risco de cliques ao reordenar ao vivo.
