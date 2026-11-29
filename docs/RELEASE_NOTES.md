# VOC 1.1.0 — by THEEDLIMA

## Novidades

- **ORBIT**: novo módulo de delays e reverbs espaciais de cauda longa no FX RACK, com 6 modos (Wide Echo, Dense Hall, Bloom, Shimmer, Dark Tail, Cloud), sync com o BPM, freeze, modulação, filtros na cauda e **ducking** (abaixa enquanto você canta).
- **Categoria SPACE**: 8 presets novos com o ORBIT (Event Horizon, Zero Gravity, Star Choir, Deep Field, Slingshot, Nebula Drift, Moon Relay, Solar Wind).
- O **MIND** também passa a criar sons com o ORBIT (com limites de segurança e respeitando o cadeado FX).

## Compatibilidade

- Os 32 presets de fábrica da 1.0 e os presets do usuário soam **idênticos** (verificado amostra por amostra).
- Os números de Program Change 0–31 não mudaram; a SPACE ocupa 32–39. Presets do usuário vêm depois (a partir de 40).
- Projetos salvos na 1.0 abrem normalmente; o ORBIT começa desligado.

## Downloads

| Arquivo | Conteúdo |
|---|---|
| `VOC-1.1.0-macOS.pkg` | Instalador macOS (Universal: Apple Silicon + Intel): VST3, Audio Unit e app Standalone |
| `VOC-1.1.0-Windows-Setup.exe` | Instalador Windows 10/11 (64 bits): VST3 e app Standalone |
| `VOC-1.1.0-macOS-*.zip`, `VOC-1.1.0-Windows.zip` | Plugins soltos para instalação manual |
| `VOC_Guia_do_Usuario_PT-BR.pdf`, `VOC_Guia_del_Usuario_ES.pdf`, `VOC_User_Guide_EN.pdf` | Guia do usuário em português, espanhol e inglês |

Builds sem assinatura da Apple: no macOS 15 ou mais novo, tente abrir o `.pkg` e depois vá em Ajustes do Sistema → Privacidade e Segurança → **Abrir Mesmo Assim** (no macOS 14 ou anterior: botão direito → Abrir).

## Validação

pluginval nível 8 (Windows e macOS), auval e a suíte de testes automáticos, incluindo os testes novos do ORBIT (estabilidade com feedback máximo, freeze, ducking, shimmer, CPU).
