# PROMPT DE DESENVOLVIMENTO — Plugin "VOC" by THEEDLIMA

> Abra o Claude Code nesta pasta e peça: "Leia o PROMPT_VOC.md e execute a fase 1. Me avise ao terminar cada fase." As artes estão em Resources/.

---

## 1. Papel e objetivo

Você é um engenheiro sênior de DSP de áudio e desenvolvedor de plugins (C++/JUCE). Desenvolva do zero, testado e compilado, o plugin **VOC**, do desenvolvedor **THEEDLIMA**: um sintetizador/ressintetizador vocal em tempo real, com o mesmo conjunto de funções do Waves OVox (Vocal ReSynthesis). O código e o design são originais: não copie código, presets, textos, logos nem a interface da Waves, e não use a marca "OVox" em nenhum lugar do produto.

O resultado precisa alcançar o som "lendário" de harmonização com afinação automática usado por artistas como Bon Iver, Kanye West e Taylor Swift (pilhas de vozes sintéticas, vocoder harmônico, correção de pitch extrema), com estabilidade e latência adequadas para **performance ao vivo**.

## 2. Identidade do produto

| Campo | Valor |
|---|---|
| Nome do plugin | VOC |
| Desenvolvedor / Manufacturer | THEEDLIMA |
| Manufacturer code (4 chars) | Thed |
| Plugin code (4 chars) | Voc1 |
| Bundle ID | com.theedlima.voc |
| Versão inicial | 1.0.0 |
| Categoria | Fx / Vocal / Pitch Shift (aceita entrada MIDI) |

## 3. Plataformas, formatos e compatibilidade

- **Sistemas:** Windows 10/11 64-bit e macOS 11+ (binário Universal: Apple Silicon arm64 + Intel x86_64)
- **Formatos:** VST3 (obrigatório), AU (obrigatório no macOS, para Logic e outras DAWs Mac) e Standalone (opcional, útil para testes ao vivo). AAX só se for pedido depois.
- **DAWs de teste prioritárias:** Ableton Live 11/12 (Mac e Windows), Logic Pro, FL Studio, Reaper, Cubase.
- Precisa passar no **pluginval** (nível 8 ou mais) e no `auval` (AU).
- Mono e estéreo na entrada; saída estéreo.

## 4. Stack técnica obrigatória

- **C++20 + JUCE 8 + CMake** (sem Projucer). JUCE como submódulo git ou via CPM/FetchContent.
- Estrutura sugerida:
  ```
  VOC/
  ├─ CMakeLists.txt
  ├─ Source/
  │  ├─ PluginProcessor.(h|cpp)
  │  ├─ PluginEditor.(h|cpp)
  │  ├─ dsp/ (PitchDetector, PitchShifter, Harmonizer, Vocoder, CarrierSynth, FormantShifter, NoiseGen, Modulators, MindEngine)
  │  ├─ ui/ (LookAndFeelVintage, Knob, PresetBar, HelmetVisualizer, EditDrawer)
  │  └─ presets/ (PresetManager + presets de fábrica em XML/JSON)
  ├─ Resources/ (fontes, arte do capacete)
  ├─ tests/ (testes de unidade do DSP)
  └─ .github/workflows/build.yml
  ```
- Regras de tempo real no `processBlock`: zero alocação de memória, zero locks, zero I/O; todos os parâmetros com suavização (`SmoothedValue`); suporte a buffers de 32 a 2048 samples e taxas de 44.1 a 192 kHz.
- Parâmetros via `AudioProcessorValueTreeState`, todos automatizáveis e com nomes claros para MIDI Learn.
- Reportar a latência real ao host (`setLatencySamples`). Meta: **até 10 ms** no modo "LIVE" e até 30 ms no modo "STUDIO" (maior qualidade).

## 5. Motor DSP (paridade de funções com o OVox)

### 5.1 Detecção de pitch
- Algoritmo YIN ou MPM com janela adaptativa, robusto a respiração e consoantes (gate de voiced/unvoiced).
- Saída: frequência fundamental, confiança e nota MIDI estimada, a cada bloco.

### 5.2 Correção de pitch (Auto-Tune)
- Escala e tonalidade (todas as 12 tonalidades; maior, menor, menor harmônica, cromática, pentatônicas, modos e escala personalizada com teclas liga/desliga).
- **Speed / Retune** de 0 ms (efeito robótico "hard tune") a 400 ms (natural); **Humanize** para notas sustentadas.
- Modo **MIDI**: a nota alvo vem de um teclado ou clipe MIDI (entrada MIDI do plugin).
- Pitch shifting de baixa latência com preservação de formantes (PSOLA no modo LIVE; phase vocoder / formant-preserving no modo STUDIO).

### 5.3 Harmonizador / gerador de vozes
- Até **4 vozes de harmonia** além da voz principal, em três modos:
  1. **Scale**: intervalos diatônicos (3ª, 5ª, oitava etc.) dentro da tonalidade escolhida;
  2. **MIDI**: cada nota tocada no teclado vira uma voz (polifônico, até 8 notas);
  3. **Chord**: acordes fixos ou progressão disparada por MIDI.
- Por voz: volume, pan, oitava, detune, formant e humanização (pequenas variações de tempo e pitch para soar como coro real).
- Glide/portamento entre notas.

### 5.4 Ressíntese vocal (o "coração" estilo OVox)
- **Carrier synth**: 2 osciladores por voz (saw, square, pulse com PWM, triangle, sine, supersaw com unison até 7 vozes) + sub-oscilador e gerador de ruído (para consoantes/sibilância).
- **Vocoder**: banco de 16 a 40 bandas, com envelope da voz original modulando o carrier; controles de número de bandas, ataque/release de bandas, ênfase de agudos e "sibilance pass-through".
- **Formant shift / filtro de formantes**: -12 a +12 semitons, independente do pitch (voz de criança, gigante, robô).
- Mix independente entre: voz original, voz afinada, vozes de harmonia, carrier sintetizado e ruído.

### 5.5 Modulação e efeitos
- 2 LFOs (sincronizados ao BPM do host) e 1 seguidor de envelope, com roteamento para pitch, formant, cutoff e mix.
- Vibrato (rate, depth, delay).
- Filtro de saída (LP/HP/BP com ressonância).
- Efeitos de finalização leves: chorus/doubler, delay sincronizado e reverb (com dry/wet).
- Limiter de saída para evitar picos ao vivo.

### 5.6 Modo LIVE
- Chave **LIVE / STUDIO** que troca algoritmos para menor latência.
- Bypass sem clique (crossfade de 10 ms).
- Trocas de preset sem estalo (crossfade entre estados) e sem interromper o áudio.

## 6. Interface (UI)

- **Layout escolhido: OPÇÃO A — VINTAGE RACK** (seguir fielmente o mockup aprovado):
  - moldura externa em **madeira rústica** (veios e nós visíveis, tom nogueira envelhecida), painel frontal creme envelhecido com 4 parafusos nos cantos;
  - **knobs vintage estilo hardware anos 60**: preto com borda serrilhada, ponteiro branco, escala numerada de 0 a 10 ao redor e o valor atual destacado em laranja;
  - chave alavanca metálica de bypass + lâmpada piloto vermelha ao lado do logo;
  - tela do capacete à esquerda e 4 knobs à direita (TUNE, HARMONY, FORMANT, MIX);
  - abaixo dos knobs: knob seletor KEY (12 posições), SCALE (MAJ/MIN), MODE (AUTO/MIDI), SAVE e EDIT.
- **Todo o texto da interface em inglês** (labels, menus, mensagens, nomes de presets e categorias). Documentação (README) pode ser em português.
- Princípio: **o mínimo de botões possível na tela principal.** Somente:
  - barra de presets (anterior/próximo, nome + categoria, SAVE);
  - botão **MIND**;
  - 4 macros grandes: **TUNE** (velocidade de correção), **HARMONY** (quantidade/volume das vozes), **FORMANT**, **MIX** (dry/wet);
  - knob KEY, SCALE MAJ/MIN e chave AUTO/MIDI (ver 6.2);
  - botão **EDIT** que abre uma gaveta com todos os parâmetros avançados (seção 5).
- Estética vintage (madeira, creme, metal escovado ou fósforo CRT, conforme o layout), alto contraste, legível no palco com pouca luz, alvos de clique de no mínimo 44 px.
- Janela redimensionável (75% a 200%), vetorial/HiDPI (Retina e 4K).
- Todos os controles respondem a MIDI Learn (clique direito → Learn) para uso com controladores físicos no palco.

### 6.1 Visualizador: capacete de astronauta realista com tonalidade na viseira
- Usar a **arte fotorrealista do capacete** fornecida (casco azul-petróleo, faixa laranja no topo, botão lateral, friso dourado no pescoço, viseira âmbar espelhada), em PNG com fundo transparente e **corte inferior limpo seguindo a curva do anel do pescoço**, em alta resolução (@1x e @2x para Retina).
- Fundo da tela: **espaço/universo bem discreto** (azul quase preto, estrelas pequenas com brilho variado e nebulosas muito suaves em roxo, azul-petróleo e âmbar), sem competir com o capacete.
- A **viseira mostra a tonalidade escolhida** (ex.: "C#" grande e "MINOR" embaixo), com brilho âmbar.
- Comportamento em tempo real:
  - **em silêncio**: viseira apagada, com a tonalidade visível só de leve;
  - **ao cantar** (voz detectada pelo gate): a viseira **acende** (brilho âmbar sobreposto em modo *screen*), a tonalidade fica bem visível e o capacete sobe levemente, acompanhando o nível RMS;
  - ao trocar a tonalidade, a viseira atualiza na hora;
  - **forma de onda crescente** embaixo da tela: não são barras flutuando. A onda é **desenhada da esquerda para a direita** conforme o uso, como uma gravação se formando; cada nova coluna é o nível do áudio naquele instante (espelhada em volta de uma linha central). Quando chega ao fim, rola continuamente, mostrando o histórico dos últimos segundos. Em silêncio a linha segue quase reta; picos fortes ficam em laranja mais claro.
- Renderização a 30-60 fps no thread de UI, lendo nível e estado do áudio via FIFO lock-free; nunca bloquear o áudio.
- Opção de desligar a animação (economia de CPU ao vivo).

### 6.2 Knob KEY + SCALE (tonalidade funcional nas DAWs, prioridade Ableton Live)
- **KEY**: knob seletor com 12 posições travadas (C, C#, D, D#, E, F, F#, G, G#, A, A#, B), escala impressa ao redor e a posição atual destacada em laranja. Clique avança uma tonalidade; arrastar e roda do mouse também giram.
- **SCALE**: botões MAJ / MIN na tela principal; as demais escalas (menor harmônica, cromática, pentatônicas, modos, escala personalizada) ficam na gaveta EDIT.
- Implementação no plugin:
  - `key` = `AudioParameterChoice` (12 opções) e `scale` = `AudioParameterChoice`; o host exibe o texto ("C#", "Minor"), não números;
  - IDs fixos (`key`, `scale`) e com versão de parâmetro, para a automação continuar válida em atualizações do plugin;
  - os dois devem ser os **primeiros parâmetros** da lista, para aparecerem no topo do device no Ableton;
  - troca de tonalidade sem clique nem salto: o motor de afinação muda o alvo de forma suave.
- O que precisa funcionar no **Ableton Live 11/12** (testar e documentar no README):
  1. **Automação** na faixa (Arrangement) e **clip envelopes** (Session), para trocar a tonalidade por música ou trecho;
  2. **MIDI Map** (Cmd/Ctrl+M) em knob ou encoder de controlador, respeitando os 12 passos;
  3. mapeamento em **Macro** de Audio Effect Rack;
  4. **Key Follow MIDI** (opção liga/desliga): uma nota recebida na entrada MIDI do VOC, num canal configurável (padrão: canal 16), define a tonalidade. Ideal para setlist ao vivo: um clip MIDI com uma nota por música;
  5. troca de preset por Program Change sem perder a tonalidade travada (cadeado), se o usuário quiser;
  6. estado salvo e restaurado com o projeto.
- Se o host oferecer informação de tonalidade do projeto para plugins (por exemplo, recursos de escala de versões recentes do Live), avaliar a integração como opção "Follow Host Key". Caso contrário, valem os métodos acima.

## 7. Presets

### 7.1 Presets de fábrica (mínimo 8 por categoria)
Categorias exibidas na UI como: POP, ALTERNATIVE, INDIE, ELECTRONIC.
- **POP**: vozes brilhantes e afinadas, harmonias em 3ª e 5ª, correção rápida.
- **ALTERNATIVO**: pilha de vocoder estilo coral sintético ("Woods Stack"), formant baixo, MIDI polifônico.
- **INDIE**: harmonias folk suaves, correção natural, doubler e reverb.
- **ELETRONIC**: hard tune 0 ms, carrier supersaw, robô, vocoder com muitas bandas.
- Nomes originais (sem nomes de artistas ou músicas).

### 7.2 Gerenciador de presets
- Salvar, renomear, apagar, favoritar e organizar em categorias, incluindo categorias criadas pelo usuário.
- Arquivos XML/JSON em pasta do usuário (`~/Documents/THEEDLIMA/VOC/Presets` e equivalente no Windows), fáceis de fazer backup ou compartilhar.
- Navegação de presets por MIDI Program Change (troca de preset por pedal ao vivo).

### 7.3 Botão MIND (gerador inteligente de presets)
Implemente o MIND como **randomização musical inteligente**, não aleatória:
1. Ao pressionar, gera um preset novo dentro de faixas musicalmente seguras (sem volumes extremos, sem dissonâncias fora da escala, latência compatível com o modo atual).
2. Respeita a **categoria** selecionada (POP, ALT, INDIE, ELETRONIC ou "SURPRISE").
3. **Cadeados (lock)**: o usuário trava parâmetros que não quer mudar (ex.: tonalidade e mix).
4. **Detecção automática de tonalidade**: analisa os últimos segundos da voz e sugere KEY/SCALE.
5. Histórico de **desfazer/refazer** com os últimos 16 presets gerados, mais "Salvar este".
6. Controle de **intensidade** (de leve variação do preset atual até totalmente novo).

## 8. GitHub, build e entrega

- Repositório: **edlimasuporte-star/VOC** (novo, separado do THE-VOC-). Commits pequenos e descritivos; branch `main` sempre compilando.
- **GitHub Actions** (`.github/workflows/build.yml`) compilando a cada push:
  - Windows (windows-latest, MSVC) → `VOC.vst3` + Standalone `.exe`;
  - macOS (macos-latest) → `VOC.vst3` + `VOC.component` (AU) + `.app`, Universal Binary;
  - rodar pluginval nos dois sistemas;
  - publicar os binários como *artifacts* e, em tags `v*`, como **GitHub Release**.
- Assinatura e notarização no macOS: deixar o passo pronto no workflow, ativado por *secrets* (`APPLE_DEVELOPER_ID`, `APPLE_TEAM_ID`, `APPLE_APP_PASSWORD`). Sem os secrets, gerar build sem assinatura e documentar no README como liberar no Gatekeeper.
- Instaladores: `.pkg` (macOS) e `.exe` com Inno Setup (Windows) instalando nas pastas padrão de VST3/AU.
- **README.md** em português: instalação, uso ao vivo, roteamento de MIDI no Ableton (como mandar uma faixa MIDI para o VOC), lista de parâmetros e presets.

## 9. Critérios de aceite

1. Abre e funciona no Ableton Live 11 (Mac) e em mais uma DAW Windows sem crash.
2. pluginval nível 8 aprovado no Windows e no macOS; `auval` aprovado.
3. Latência no modo LIVE de até 10 ms a 48 kHz, buffer 128.
4. CPU abaixo de 15% de um núcleo com 4 vozes + vocoder no modo LIVE (Apple M1 / Intel i5 de 8ª geração).
5. Hard tune 0 ms produz o efeito robótico característico; harmonias por MIDI seguem o teclado sem atraso perceptível.
6. Troca de preset e bypass sem cliques.
7. Visualizador do capacete acende ao cantar, mostra a tonalidade na viseira e pode ser desligado.
9. KEY e SCALE automatizáveis, mapeáveis por MIDI e por Macro no Ableton Live, e Key Follow MIDI funcionando.
8. Estado completo salvo/restaurado com o projeto da DAW.

## 10. Plano de execução (siga em ordem e reporte ao fim de cada fase)

1. Esqueleto JUCE/CMake + CI verde nos dois sistemas (plugin "passa áudio").
2. Detecção de pitch + correção (Auto-Tune) com KEY/SCALE e modo MIDI.
3. Harmonizador (Scale/MIDI/Chord) com 4 vozes.
4. Carrier synth + vocoder + formant + ruído.
5. Moduladores, efeitos, modo LIVE/STUDIO.
6. UI do layout escolhido + visualizador do capacete + knob KEY.
7. Presets de fábrica, gerenciador e botão MIND.
8. Testes, pluginval, otimização de CPU/latência, instaladores e Release v1.0.0.

## 11. Material de referência (anexar)

- Manual em PDF do OVox: [ANEXAR]
- Vídeos de referência (com minutagem do trecho): [LINKS]
- Mockup do layout aprovado: https://claude.ai/artifact/M1adJWecwre6JfbymSYvJr (Opção A) + imagem de referência do capacete
- Áudios secos de voz para teste: [ANEXAR]
