# VOC — by THEEDLIMA

Sintetizador / ressintetizador vocal em tempo real (VST3, AU, Standalone) para Windows 10/11 e macOS 11+ (Universal: Apple Silicon + Intel).

> **Estado atual: fase 1 de 8** — esqueleto JUCE 8 + CMake. O plugin passa áudio (entrada mono ou estéreo → saída estéreo), com os parâmetros KEY, SCALE, MIX, OUTPUT, ENGINE MODE e BYPASS (crossfade de 10 ms). O motor vocal entra nas próximas fases.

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

## Parâmetros (fase 1)

| ID | Nome no host | Valores |
|---|---|---|
| `key` | Key | C, C#, D … B (12 passos) |
| `scale` | Scale | Major, Minor, Harmonic Minor, Chromatic, pentatônicas, modos, Custom |
| `mix` | Mix | 0–100 % |
| `output` | Output Gain | −24 a +12 dB |
| `liveMode` | Engine Mode | Live / Studio |
| `bypass` | Bypass | On / Off (sem clique) |

`key` e `scale` são os dois primeiros parâmetros (aparecem no topo do device no Ableton) e usam IDs com versão, para que automações continuem válidas em atualizações.

## Roteiro

1. ✅ Esqueleto JUCE/CMake + CI
2. Detecção de pitch + correção (KEY/SCALE, modo MIDI)
3. Harmonizador (Scale/MIDI/Chord), 4 vozes
4. Carrier synth + vocoder + formant + ruído
5. Moduladores, efeitos, modo LIVE/STUDIO
6. UI Vintage Rack + visualizador do capacete + knob KEY
7. Presets de fábrica, gerenciador e botão MIND
8. Testes, otimização, instaladores e Release v1.0.0
