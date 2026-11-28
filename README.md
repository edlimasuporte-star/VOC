# VOC — by THEEDLIMA

Sintetizador / ressintetizador vocal em tempo real (VST3, AU, Standalone) para Windows 10/11 e macOS 11+ (Universal: Apple Silicon + Intel).

> **Estado atual: fase 2 de 8** — detecção de pitch (YIN) e correção estilo Auto-Tune com KEY/SCALE, modo MIDI e Key Follow MIDI. Latência de 9 ms (432 amostras a 48 kHz). Harmonias, vocoder e a interface definitiva entram nas próximas fases.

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

`key` e `scale` são os dois primeiros parâmetros (aparecem no topo do device no Ableton) e usam IDs com versão, para que automações continuem válidas em atualizações.

## Uso no Ableton Live (afinação)

- **Automação / clip envelope da tonalidade:** automatize `Key` e `Scale` na faixa (Arrangement) ou num clip envelope (Session). O host mostra os nomes ("C#", "Minor").
- **MIDI Map:** Cmd/Ctrl+M, clique no parâmetro Key no device e gire um knob do controlador. Os 12 passos são respeitados.
- **Modo MIDI (alvo pelo teclado):**
  1. Coloque o VOC na faixa de áudio da voz.
  2. Crie uma faixa MIDI. Em *MIDI To*, escolha a faixa da voz e, no segundo menu, **VOC**.
  3. Arme/monitore a faixa MIDI e toque: a voz vai para as notas tocadas.
- **Key Follow MIDI (setlist ao vivo):** ligue *Key Follow MIDI* e mande, pelo canal 16, um clip com uma nota por música (ex.: C# = música em C#). A tonalidade muda na hora e o parâmetro Key é atualizado no host.

## Roteiro

1. ✅ Esqueleto JUCE/CMake + CI
2. ✅ Detecção de pitch + correção (KEY/SCALE, modo MIDI)
3. Harmonizador (Scale/MIDI/Chord), 4 vozes
4. Carrier synth + vocoder + formant + ruído
5. Moduladores, efeitos, modo LIVE/STUDIO
6. UI Vintage Rack + visualizador do capacete + knob KEY
7. Presets de fábrica, gerenciador e botão MIND
8. Testes, otimização, instaladores e Release v1.0.0
