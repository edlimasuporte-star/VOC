# VOC 1.0.0 — by THEEDLIMA

Primeira versão do VOC, sintetizador/ressintetizador vocal em tempo real.

## Downloads

| Arquivo | Conteúdo |
|---|---|
| `VOC-1.0.0-macOS.pkg` | Instalador macOS (Universal: Apple Silicon + Intel): VST3, Audio Unit e app Standalone |
| `VOC-1.0.0-Windows-Setup.exe` | Instalador Windows 10/11 (64 bits): VST3 e app Standalone |
| `VOC-1.0.0-macOS-*.zip`, `VOC-1.0.0-Windows.zip` | Plugins soltos para instalação manual |
| `VOC_Guia_do_Usuario_PT-BR.pdf`, `VOC_Guia_del_Usuario_ES.pdf`, `VOC_User_Guide_EN.pdf` | Guia do usuário em português, espanhol e inglês |

Builds sem assinatura da Apple: no macOS, abra o `.pkg` com botão direito → *Abrir*.

## Recursos

- Afinação estilo Auto-Tune: KEY/SCALE (12 tonalidades, 12 escalas, incluindo personalizada), modo MIDI, hard tune de 0 ms, humanize, Key Follow MIDI.
- Harmonizador de 4 vozes: modos Scale, Fixed, MIDI Poly, MIDI Channels, Chord e Chord MIDI, coro de até 8 cópias por voz e arpejador.
- Vocoder (Classic, Bright, Smooth, Talk Box) com carrier synth (6 formas de onda, unison, sub, ruído) ou sidechain, sibilância e formant.
- 2 LFOs sincronizáveis, seguidor de envelope e vibrato.
- FX RACK: doubler/chorus, drive, filtro, delay, reverb, tone e limiter.
- Modos LIVE (9 ms) e STUDIO (29 ms), trocáveis sem clique.
- Interface Vintage Rack redimensionável (75%–200%) com visualizador do capacete, knob KEY, gaveta EDIT e MIDI Learn.
- 32 presets de fábrica (POP, ALTERNATIVE, INDIE, ELECTRONIC), gerenciador de presets com categorias e favoritos, Program Change.
- MIND: gerador de presets musical, com estilo, intensidade, cadeados, detecção de tonalidade pela voz e desfazer/refazer.

## Validação

pluginval nível 8 (Windows e macOS), auval, e a suíte de testes automáticos (afinação, harmonia, vocoder, FX, interface, presets e critérios de aceite). CPU com tudo ligado: ~3,5% de um núcleo (Apple M2 Pro, 48 kHz, buffer 128).
