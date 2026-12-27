# VOC 1.2.0 — by THEEDLIMA

## Novidades

- **Equalizador de 8 bandas** (EDIT → EQ), o primeiro efeito da cadeia: curva interativa, espectro da voz ao vivo e bandas dinâmicas. Clique na curva para criar um ponto e arraste; a roda do mouse, em cima do ponto, abre ou fecha a banda e o botão direito mostra as opções. O EQ é salvo nos presets e o **MIND** nunca mexe nele.
- **Categoria HARMONY LAB**: 8 presets novos de harmonias ricas e empilhadas:
  - com teclado MIDI (toque um acorde): Stacked Cathedral, Velvet Crowd, Sliding Chords, Prism Arp;
  - sem teclado (acerte KEY e SCALE): Ninth Bloom, Quintal Glow, Giant Below, Between Keys.
- Guias do usuário atualizados em português, espanhol e inglês.

## Correção importante

- **ORBIT:** corrigida uma falha da 1.1.0 que podia, em casos raros, travar o plugin (e a DAW) depois de trocar a taxa de amostragem do projeto para um valor menor, por exemplo de 96 kHz para 44,1 kHz. Recomendamos atualizar.

## Compatibilidade

- Os 40 presets de fábrica anteriores e os presets do usuário soam **idênticos**.
- **Atenção, Program Change:** os números 0–39 não mudaram e a HARMONY LAB ocupa 40–47. Os **presets do usuário passam a começar em 48** (antes, em 40): se você os chama por pedal, some 8 ao número.
- Projetos salvos na 1.0 e na 1.1 abrem normalmente; o EQ começa desligado.

## Downloads

| Arquivo | Conteúdo |
|---|---|
| `VOC-1.2.0-macOS.pkg` | Instalador macOS (Universal: Apple Silicon + Intel): VST3, Audio Unit e app Standalone |
| `VOC-1.2.0-Windows-Setup.exe` | Instalador Windows 10/11 (64 bits): VST3 e app Standalone |
| `VOC-1.2.0-macOS-*.zip`, `VOC-1.2.0-Windows.zip` | Plugins soltos para instalação manual |
| `VOC_Guia_do_Usuario_PT-BR.pdf`, `VOC_Guia_del_Usuario_ES.pdf`, `VOC_User_Guide_EN.pdf` | Guia do usuário em português, espanhol e inglês |

Builds sem assinatura da Apple: no macOS 15 ou mais novo, tente abrir o `.pkg` e depois vá em Ajustes do Sistema → Privacidade e Segurança → **Abrir Mesmo Assim** (no macOS 14 ou anterior: botão direito → Abrir).

## Validação

pluginval nível 8 (Windows e macOS), auval e a suíte de testes automáticos, incluindo os testes novos do EQ (resposta igual à curva desenhada, som inalterado com o EQ desligado, sem cliques).
