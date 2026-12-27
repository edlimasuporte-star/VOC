#!/usr/bin/env python3
"""
Gera o Guia do Usuario do VOC em PT-BR, ES e EN (HTML -> PDF pelo WebKit do macOS).

Uso:
  build/tests/VOCTests --snapshot <pasta_capturas> 2.0     # telas em 2x
  python3 tools/manual/build_manual.py <pasta_capturas> <pasta_saida>
"""
import html, os, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
VERSION = '1.2.0'

# ---------------------------------------------------------------- textos
T = {
'pt': dict(
    file='VOC_Guia_do_Usuario_PT-BR.pdf', lang='pt-BR',
    guide='Guia do Usuário', version='Versão', page='p.',
    cover_sub='Ressintetizador vocal em tempo real',
    cover_bullets=['Afinação estilo Auto-Tune', 'Harmonizador de 4 vozes', 'Vocoder e Talk Box', 'FX RACK, EQ, presets e MIND'],
    toc_title='Neste guia',
    toc=['Comece em 5 passos', 'A tela principal', 'Afinação: TUNE, KEY, SCALE e MODE', 'Harmonia, Formant, Mix e Vocoder',
         'Presets e MIND', 'Gaveta EDIT e FX RACK', 'Ao vivo no palco', 'Ableton Live: MIDI e automação', 'Problemas comuns'],
    # 1
    quick_kicker='INÍCIO RÁPIDO', quick_title='Comece em 5 passos',
    quick_steps=[
        ('Instale', 'Rode o instalador: <b>VOC-1.2.0-macOS.pkg</b> (Mac) ou <b>VOC-1.2.0-Windows-Setup.exe</b> (Windows). Depois, reescaneie os plugins na sua DAW.'),
        ('Coloque na faixa da voz', 'Insira o VOC como efeito na faixa de áudio do microfone (fabricante <b>THEEDLIMA</b>). Ative o monitoramento da faixa para se ouvir.'),
        ('Escolha a tonalidade', 'Gire o knob <b>KEY</b> até a tonalidade da música e toque em <b>MAJ</b> ou <b>MIN</b>. A tonalidade aparece na viseira do capacete.'),
        ('Escolha um preset', 'Use as setas <b>‹ ›</b> ou clique no visor para abrir a lista. Comece pelo <b>POP · Glass Choir</b>.'),
        ('Cante!', 'Ajuste <b>TUNE</b> (velocidade da afinação), <b>HARMONY</b> (volume das vozes) e <b>MIX</b>. Sem ideias? Aperte <b>MIND</b>.'),
    ],
    req_title='Requisitos',
    req=['macOS 11 ou mais novo (Apple Silicon ou Intel) · Windows 10/11 64 bits',
         'Formatos: VST3, Audio Unit (Mac) e app Standalone',
         '44,1 a 192 kHz · buffer de 32 a 2048 amostras (recomendado: 128)'],
    flow_title='Como o som flui',
    flow=[('MIC', 'sua voz'), ('TUNE', 'afinação'), ('HARMONY', 'até 4 vozes'), ('VOCODER', 'synth / talk box'), ('FX RACK', 'efeitos'), ('MIX', 'saída')],
    flow_caption='O MIX decide quanto da voz original e quanto do som processado vai para a saída.',
    tip_title='Dica', quick_tip='No Mac, se o instalador for bloqueado: tente abrir, feche o aviso e vá em <b>Ajustes do Sistema → Privacidade e Segurança → Abrir Mesmo Assim</b> (no macOS 14 ou anterior: botão direito → Abrir).',
    # 2
    main_kicker='VISÃO GERAL', main_title='A tela principal',
    main_intro='Tudo o que você precisa no palco está numa tela só. Os ajustes avançados ficam escondidos na gaveta <b>EDIT</b>.',
    markers=[
        ('Liga/desliga', 'Chave alavanca e lâmpada: para cima e acesa = ligado. Desliga sem clique.'),
        ('Presets', 'Setas trocam o preset. Clique no visor para ver categorias, favoritos e opções.'),
        ('MIND', 'Cria um preset novo, sempre dentro da tonalidade. Botão direito = configurações.'),
        ('Capacete', 'A viseira mostra a tonalidade e acende quando você canta.'),
        ('Forma de onda', 'Desenha o nível da voz dos últimos ~7 segundos.'),
        ('TUNE', 'Velocidade da afinação: 0 = robô, valores altos = natural.'),
        ('HARMONY', 'Volume das vozes de harmonia.'),
        ('FORMANT', 'Timbre da voz: mais grave (−) ou mais fino (+), sem mudar a nota.'),
        ('MIX', 'Mistura entre a voz original (0%) e a processada (100%).'),
        ('KEY', 'Tonalidade: clique avança, arraste ou use a roda do mouse.'),
        ('SCALE', 'Maior (MAJ) ou menor (MIN). Outras escalas em EDIT → PITCH.'),
        ('MODE', 'AUTO: afina pela escala. MIDI: afina nas notas do teclado.'),
        ('SAVE', 'Salva o som atual como preset.'),
        ('FX', 'Abre o FX RACK (doubler, drive, filtro, delay, reverb).'),
        ('EDIT', 'Abre a gaveta com todos os parâmetros.'),
    ],
    knob_tip='Arraste os knobs para cima/baixo. <b>Duplo clique</b> volta ao valor padrão. <b>Botão direito</b> abre o MIDI Learn.',
    # 3
    tune_kicker='AFINAÇÃO', tune_title='TUNE, KEY, SCALE e MODE',
    tune_intro='O VOC detecta a nota que você canta e a leva para a nota mais próxima da escala escolhida.',
    tune_table_title='Quanto usar de TUNE?',
    tune_rows=[('0 ms', 'Efeito robótico clássico (hard tune)', 'ELECTRONIC'),
               ('5–25 ms', 'Afinação firme e moderna', 'POP'),
               ('25–80 ms', 'Afinação presente, mas suave', 'ALTERNATIVE'),
               ('80–200 ms', 'Correção natural, quase imperceptível', 'INDIE')],
    tune_cols=('TUNE', 'Resultado', 'Estilo típico'),
    key_title='KEY e SCALE',
    key_text='<b>KEY</b> é a tonalidade (C, C#, D… B) e <b>SCALE</b> a escala. Na tela principal você escolhe Maior ou Menor; em <b>EDIT → PITCH</b> há também menor harmônica, cromática, pentatônicas, modos e a <b>escala personalizada</b> (teclado de 12 notas para ligar e desligar cada nota). KEY e SCALE podem ser automatizados na DAW.',
    mode_title='MODE: AUTO ou MIDI',
    mode_text='<b>AUTO</b> afina pela escala. <b>MIDI</b> afina exatamente nas notas que chegam por MIDI (veja a página do Ableton). Sem notas MIDI, a voz passa natural.',
    helmet_title='O capacete',
    helmet_text='Em silêncio a viseira fica apagada, com a tonalidade bem fraca. Ao cantar, ela acende em âmbar e o capacete sobe com o volume. Para economizar CPU no palco, desligue a animação em <b>EDIT → SETUP → ANIMATION</b>.',
    # 4
    harm_kicker='SOM', harm_title='Harmonia, Formant, Mix e Vocoder',
    harm_cards=[
        ('HARMONY', 'Controla o volume das até 4 vozes de harmonia. No modo <b>Scale</b> (padrão) elas seguem a escala: 3ª e 5ª ficam sempre afinadas na tonalidade. Cada voz tem intervalo, volume, pan, oitava, detune, formant e humanize em <b>EDIT → VOICES</b>.'),
        ('Modos de harmonia', '<b>Scale</b>: intervalos da escala. <b>Fixed</b>: intervalo fixo em semitons. <b>MIDI Poly</b>: as vozes cantam as notas do teclado. <b>MIDI Channels</b>: um canal MIDI por voz. <b>Chord</b> / <b>Chord MIDI</b>: acorde escolhido ou tocado.'),
        ('Coro e arpejador', '<b>Choir</b> multiplica cada voz (até 8 cópias) com pequenas diferenças de tempo e afinação, como um coral. O <b>arpejador</b> toca as notas da harmonia em sequência, no tempo da DAW.'),
        ('FORMANT', 'Muda o timbre sem mudar a nota: para a esquerda a voz fica mais grave e "grande"; para a direita, mais fina. Bom para criar personagens ou vozes de fundo diferentes da principal.'),
        ('MIX', 'Em 100% você ouve só o som processado; em 0%, só a voz original. Valores intermediários misturam as duas.'),
        ('Vocoder e Talk Box', 'Em <b>EDIT → VOCODER</b>, aumente <b>AMOUNT</b>: sua voz passa a "falar" através de um sintetizador. Estilos: Classic, Bright, Smooth e <b>Talk Box</b>. O synth segue sua voz, a harmonia ou o teclado MIDI (<b>SYNTH NOTES</b>). Também dá para usar outro instrumento via <b>sidechain</b> (CARRIER = Sidechain).'),
    ],
    # 5
    pre_kicker='PRESETS', pre_title='Presets e MIND',
    pre_text='São <b>48 presets de fábrica</b> em 6 categorias: <b>POP</b> (correção rápida, harmonias em 3ª e 5ª), <b>ALTERNATIVE</b> (pilhas de vocoder, formant grave), <b>INDIE</b> (correção natural, doubler e reverb), <b>ELECTRONIC</b> (hard tune, supersaw, robô), <b>SPACE</b> (espaços longos com o ORBIT) e <b>HARMONY LAB</b> (novos na v1.2: harmonias ricas e empilhadas).',
    pre_list=['<b>‹ ›</b> trocam o preset. A troca é sem clique.',
              '<b>Clique no visor</b>: favoritos, categorias, Save As, Rename, Delete, New Category e Show Preset Folder.',
              'Um <b>*</b> depois do nome indica que o som foi alterado.',
              '<b>SAVE</b>: dê um nome e escolha uma categoria (ou crie uma nova).',
              'Seus presets ficam em <b>Documentos/THEEDLIMA/VOC/Presets</b>, fáceis de copiar e compartilhar.',
              '<b>Keep KEY on Preset Change</b> (ligado por padrão): trocar de preset não muda a tonalidade.'],
    pc_caption='O número antes do nome é o Program Change que carrega o preset. <b>♪</b> = toque um acorde por MIDI (veja a página do Ableton).',
    mind_title='MIND: um preset novo com um toque',
    mind_text='O MIND cria sons novos com regras musicais: parte de um preset do estilo, varia dentro de faixas seguras e nunca sai da tonalidade. Configure em <b>EDIT → MIND</b> (ou botão direito no MIND):',
    mind_list=['<b>STYLE</b>: POP, ALT, INDIE, ELECTRONIC ou SURPRISE.',
               '<b>INTENSITY</b>: de uma leve variação até um som totalmente novo.',
               '<b>LOCKS</b>: trave o que não deve mudar (KEY, TUNE, HARMONY, FORMANT, MIX, SOUND, FX, MOD).',
               '<b>KEY DETECT</b>: cante alguns segundos e o VOC sugere a tonalidade (APPLY KEY).',
               '<b>UNDO / REDO</b>: volte entre os últimos 16 sons gerados. <b>SAVE THIS</b> salva o que você gostou.'],
    # 6
    edit_kicker='AVANÇADO', edit_title='Gaveta EDIT e FX RACK',
    edit_intro='O botão <b>EDIT</b> abre a gaveta com todos os parâmetros, em abas. Feche em <b>CLOSE</b>.',
    tabs=[('PITCH', 'Modo, velocidade, humanize, transpose, faixa vocal, gate, KEY/SCALE, Key Follow e escala personalizada.'),
          ('HARMONY', 'Modo de harmonia, quantidade, glide, freeze, acordes, coro e arpejador.'),
          ('VOICES', 'As 4 vozes: liga, intervalo, volume, pan, oitava, detune, formant e humanize.'),
          ('SYNTH', '2 osciladores, pulse width, unison, sub, ruído, timbre, envelope e glide.'),
          ('VOCODER', 'Quantidade, estilo, carrier, notas do synth, bandas, ataque/release e sibilância.'),
          ('MOD', '2 LFOs (livres ou no tempo da DAW), seguidor de envelope, vibrato e o macro MODULATION.'),
          ('FX RACK', 'Doubler/Chorus, Drive, Filter, Delay, Reverb e <b>ORBIT</b> (espaços longos), cada um com sua lâmpada liga/desliga; Tone e Limiter no fim.'),
          ('EQ', 'Equalizador de 8 bandas com espectro ao vivo, antes dos outros efeitos. O MIND nunca mexe nele.'),
          ('SETUP', 'Modo LIVE/STUDIO, mix, volume de saída, bypass e animação do capacete.'),
          ('MIND', 'Configurações do gerador de presets (veja a página anterior).')],
    fx_caption='<b>ORBIT</b>: delays e reverbs espaciais em 6 modos (Wide Echo, Dense Hall, Bloom, Shimmer, Dark Tail, Cloud). FEEDBACK define o tamanho da cauda, FREEZE segura a nuvem e DUCK abaixa o efeito enquanto você canta.',
    eq_caption='<b>EQ</b> (v1.2): acenda a lâmpada, clique na curva para criar um ponto e arraste. A roda do mouse, em cima do ponto, abre ou fecha a banda; o botão direito mostra as opções.',
    # 7
    live_kicker='PALCO', live_title='Ao vivo no palco',
    live_cards=[
        ('LIVE ou STUDIO', '<b>LIVE</b> (9 ms) é para tocar ao vivo. <b>STUDIO</b> (29 ms) deixa a afinação mais precisa e libera o coro completo, ideal para gravar e mixar. Troque em EDIT → SETUP; a troca não faz clique.'),
        ('Pedal: Program Change', 'Mande Program Change pelo MIDI para trocar de preset: 0–7 POP, 8–15 ALTERNATIVE, 16–23 INDIE, 24–31 ELECTRONIC, 32–39 SPACE, 40–47 HARMONY LAB e, depois, os seus presets.'),
        ('Tonalidade por música', 'Ligue <b>Key Follow MIDI</b> (EDIT → PITCH). Uma nota no canal 16 define a tonalidade: um clip com uma nota por música resolve o setlist.'),
        ('MIDI Learn', 'Clique com o botão direito em qualquer controle → <b>MIDI Learn</b> e mova um knob do controlador. O controle pisca em laranja enquanto espera. <b>Clear MIDI Mapping</b> desfaz.'),
        ('Sem ruído do palco', 'Ajuste o <b>Input Gate</b> (EDIT → PITCH) para o vazamento de bateria e retorno não disparar harmonias.'),
        ('Computador no limite', 'Desligue a animação do capacete, use menos coro (Choir) e o modo LIVE. Buffer de 128 amostras é um bom começo.'),
    ],
    # 8
    abl_kicker='ABLETON LIVE', abl_title='MIDI e automação no Ableton',
    abl_midi_title='Mandar notas MIDI para o VOC',
    abl_midi_steps=['Coloque o VOC na faixa de áudio da voz.',
                    'Crie uma faixa MIDI. Em <b>MIDI To</b>, escolha a faixa da voz; no segundo menu, escolha <b>VOC</b>.',
                    'Na faixa MIDI, deixe <b>Monitor = In</b> (ou arme a gravação) e toque o teclado.',
                    'Use <b>MODE = MIDI</b> para afinar nas notas tocadas, ou o modo de harmonia <b>MIDI Poly</b> para as vozes cantarem o acorde.'],
    abl_auto_title='Automação da tonalidade',
    abl_auto=['<b>Automação</b>: na faixa (Arrangement) ou em clip envelopes (Session), escolha VOC → <b>Key</b> ou <b>Scale</b>. O Ableton mostra os nomes ("C#", "Minor").',
              '<b>MIDI Map</b> (Cmd/Ctrl+M): clique em Key e gire um knob do controlador. Os 12 passos são respeitados.',
              '<b>Macro</b>: agrupe o VOC num Audio Effect Rack, clique com o botão direito em Key → <b>Map to Macro</b>.'],
    abl_state='Tudo fica salvo no projeto: parâmetros, preset atual, MIDI Learn, configurações do MIND e tamanho da janela.',
    # 9
    faq_kicker='AJUDA', faq_title='Problemas comuns',
    faq=[('Não ouço as harmonias.', 'Aumente <b>HARMONY</b> e confira se as vozes estão ligadas (EDIT → VOICES). Nos modos MIDI, as vozes só cantam quando chegam notas MIDI.'),
         ('As harmonias não seguem meu teclado.', 'Use o modo de harmonia <b>MIDI Poly</b> e mande o MIDI para o VOC (página do Ableton).'),
         ('O som ficou robótico demais.', 'Aumente o <b>TUNE</b>. O efeito robótico aparece com valores perto de 0 ms.'),
         ('A afinação vai para a nota errada.', 'Confira KEY e SCALE. Para descobrir a tonalidade, use <b>KEY DETECT</b> na aba MIND.'),
         ('O vocoder ficou mudo.', 'Em EDIT → VOCODER, deixe <b>CARRIER = Synth</b>. Sidechain precisa de outro instrumento ligado na entrada de sidechain.'),
         ('Sinto atraso ao cantar.', 'Use o modo <b>LIVE</b> e um buffer de 128 (ou menos) na DAW.'),
         ('O Mac bloqueou o instalador.', 'Tente abrir, feche o aviso e vá em Ajustes do Sistema → Privacidade e Segurança → <b>Abrir Mesmo Assim</b>. No macOS 14 ou anterior: botão direito → Abrir.'),
         ('O VOC não aparece na DAW.', 'Reescaneie os plugins. No Ableton: Settings → Plug-Ins → Rescan. Procure em THEEDLIMA.')],
    more_title='Mais', more_text='Downloads, novidades e código: <b>github.com/edlimasuporte-star/VOC</b>',
    quickref_title='Atalhos',
    quickref=[('Duplo clique no knob', 'Valor padrão'), ('Botão direito', 'MIDI Learn / Reset'), ('Clique no visor', 'Lista de presets'),
              ('Botão direito no MIND', 'Configurações do MIND'), ('Canto inferior direito', 'Redimensionar (75–200%)')],
),
'es': dict(
    file='VOC_Guia_del_Usuario_ES.pdf', lang='es',
    guide='Guía del Usuario', version='Versión', page='p.',
    cover_sub='Resintetizador vocal en tiempo real',
    cover_bullets=['Afinación estilo Auto-Tune', 'Armonizador de 4 voces', 'Vocoder y Talk Box', 'FX RACK, EQ, presets y MIND'],
    toc_title='En esta guía',
    toc=['Empieza en 5 pasos', 'La pantalla principal', 'Afinación: TUNE, KEY, SCALE y MODE', 'Armonía, Formant, Mix y Vocoder',
         'Presets y MIND', 'Cajón EDIT y FX RACK', 'En vivo en el escenario', 'Ableton Live: MIDI y automatización', 'Problemas comunes'],
    quick_kicker='INICIO RÁPIDO', quick_title='Empieza en 5 pasos',
    quick_steps=[
        ('Instala', 'Ejecuta el instalador: <b>VOC-1.2.0-macOS.pkg</b> (Mac) o <b>VOC-1.2.0-Windows-Setup.exe</b> (Windows). Luego vuelve a escanear los plugins en tu DAW.'),
        ('Ponlo en la pista de voz', 'Inserta VOC como efecto en la pista de audio del micrófono (fabricante <b>THEEDLIMA</b>). Activa el monitoreo de la pista para escucharte.'),
        ('Elige la tonalidad', 'Gira la perilla <b>KEY</b> hasta la tonalidad de la canción y toca <b>MAJ</b> o <b>MIN</b>. La tonalidad aparece en el visor del casco.'),
        ('Elige un preset', 'Usa las flechas <b>‹ ›</b> o haz clic en la pantalla para abrir la lista. Empieza por <b>POP · Glass Choir</b>.'),
        ('¡Canta!', 'Ajusta <b>TUNE</b> (velocidad de afinación), <b>HARMONY</b> (volumen de las voces) y <b>MIX</b>. ¿Sin ideas? Pulsa <b>MIND</b>.'),
    ],
    req_title='Requisitos',
    req=['macOS 11 o posterior (Apple Silicon o Intel) · Windows 10/11 de 64 bits',
         'Formatos: VST3, Audio Unit (Mac) y app Standalone',
         '44,1 a 192 kHz · buffer de 32 a 2048 muestras (recomendado: 128)'],
    flow_title='Cómo fluye el sonido',
    flow=[('MIC', 'tu voz'), ('TUNE', 'afinación'), ('HARMONY', 'hasta 4 voces'), ('VOCODER', 'synth / talk box'), ('FX RACK', 'efectos'), ('MIX', 'salida')],
    flow_caption='MIX decide cuánto de la voz original y cuánto del sonido procesado va a la salida.',
    tip_title='Consejo', quick_tip='En Mac, si el instalador está bloqueado: intenta abrirlo, cierra el aviso y ve a <b>Ajustes del Sistema → Privacidad y Seguridad → Abrir de todos modos</b> (en macOS 14 o anterior: clic derecho → Abrir).',
    main_kicker='VISTA GENERAL', main_title='La pantalla principal',
    main_intro='Todo lo que necesitas en el escenario está en una sola pantalla. Los ajustes avanzados están en el cajón <b>EDIT</b>.',
    markers=[
        ('Encendido', 'Palanca y lámpara: arriba y encendida = activo. Se apaga sin clics.'),
        ('Presets', 'Las flechas cambian el preset. Haz clic en la pantalla para ver categorías, favoritos y opciones.'),
        ('MIND', 'Crea un preset nuevo, siempre en la tonalidad. Clic derecho = ajustes.'),
        ('Casco', 'El visor muestra la tonalidad y se ilumina cuando cantas.'),
        ('Forma de onda', 'Dibuja el nivel de la voz de los últimos ~7 segundos.'),
        ('TUNE', 'Velocidad de afinación: 0 = robot, valores altos = natural.'),
        ('HARMONY', 'Volumen de las voces de armonía.'),
        ('FORMANT', 'Timbre: más grave (−) o más fino (+), sin cambiar la nota.'),
        ('MIX', 'Mezcla entre la voz original (0%) y la procesada (100%).'),
        ('KEY', 'Tonalidad: clic avanza; arrastra o usa la rueda del ratón.'),
        ('SCALE', 'Mayor (MAJ) o menor (MIN). Otras escalas en EDIT → PITCH.'),
        ('MODE', 'AUTO: afina a la escala. MIDI: afina a las notas del teclado.'),
        ('SAVE', 'Guarda el sonido actual como preset.'),
        ('FX', 'Abre el FX RACK (doubler, drive, filtro, delay, reverb).'),
        ('EDIT', 'Abre el cajón con todos los parámetros.'),
    ],
    knob_tip='Arrastra las perillas hacia arriba/abajo. <b>Doble clic</b> vuelve al valor por defecto. <b>Clic derecho</b> abre el MIDI Learn.',
    tune_kicker='AFINACIÓN', tune_title='TUNE, KEY, SCALE y MODE',
    tune_intro='VOC detecta la nota que cantas y la lleva a la nota más cercana de la escala elegida.',
    tune_table_title='¿Cuánto TUNE usar?',
    tune_rows=[('0 ms', 'Efecto robótico clásico (hard tune)', 'ELECTRONIC'),
               ('5–25 ms', 'Afinación firme y moderna', 'POP'),
               ('25–80 ms', 'Afinación presente pero suave', 'ALTERNATIVE'),
               ('80–200 ms', 'Corrección natural, casi imperceptible', 'INDIE')],
    tune_cols=('TUNE', 'Resultado', 'Estilo típico'),
    key_title='KEY y SCALE',
    key_text='<b>KEY</b> es la tonalidad (C, C#, D… B) y <b>SCALE</b> la escala. En la pantalla principal eliges Mayor o Menor; en <b>EDIT → PITCH</b> también hay menor armónica, cromática, pentatónicas, modos y la <b>escala personalizada</b> (teclado de 12 notas para activar o desactivar cada nota). KEY y SCALE se pueden automatizar en la DAW.',
    mode_title='MODE: AUTO o MIDI',
    mode_text='<b>AUTO</b> afina a la escala. <b>MIDI</b> afina exactamente a las notas que llegan por MIDI (ver la página de Ableton). Sin notas MIDI, la voz pasa natural.',
    helmet_title='El casco',
    helmet_text='En silencio el visor está apagado y la tonalidad se ve tenue. Al cantar, se ilumina en ámbar y el casco sube con el volumen. Para ahorrar CPU en vivo, desactiva la animación en <b>EDIT → SETUP → ANIMATION</b>.',
    harm_kicker='SONIDO', harm_title='Armonía, Formant, Mix y Vocoder',
    harm_cards=[
        ('HARMONY', 'Controla el volumen de hasta 4 voces de armonía. En el modo <b>Scale</b> (por defecto) siguen la escala: las 3as y 5as siempre quedan afinadas en la tonalidad. Cada voz tiene intervalo, volumen, pan, octava, detune, formant y humanize en <b>EDIT → VOICES</b>.'),
        ('Modos de armonía', '<b>Scale</b>: intervalos de la escala. <b>Fixed</b>: intervalo fijo en semitonos. <b>MIDI Poly</b>: las voces cantan las notas del teclado. <b>MIDI Channels</b>: un canal MIDI por voz. <b>Chord</b> / <b>Chord MIDI</b>: acorde elegido o tocado.'),
        ('Coro y arpegiador', '<b>Choir</b> multiplica cada voz (hasta 8 copias) con pequeñas diferencias de tiempo y afinación, como un coro. El <b>arpegiador</b> toca las notas de la armonía en secuencia, al tempo de la DAW.'),
        ('FORMANT', 'Cambia el timbre sin cambiar la nota: a la izquierda la voz suena más grave y "grande"; a la derecha, más fina. Ideal para personajes o coros distintos de la voz principal.'),
        ('MIX', 'Al 100% solo oyes el sonido procesado; al 0%, solo la voz original. Los valores intermedios mezclan ambas.'),
        ('Vocoder y Talk Box', 'En <b>EDIT → VOCODER</b>, sube <b>AMOUNT</b>: tu voz "habla" a través de un sintetizador. Estilos: Classic, Bright, Smooth y <b>Talk Box</b>. El synth sigue tu voz, la armonía o el teclado MIDI (<b>SYNTH NOTES</b>). También puedes usar otro instrumento por <b>sidechain</b> (CARRIER = Sidechain).'),
    ],
    pre_kicker='PRESETS', pre_title='Presets y MIND',
    pre_text='Hay <b>48 presets de fábrica</b> en 6 categorías: <b>POP</b> (corrección rápida, armonías en 3as y 5as), <b>ALTERNATIVE</b> (capas de vocoder, formant grave), <b>INDIE</b> (corrección natural, doubler y reverb), <b>ELECTRONIC</b> (hard tune, supersaw, robot), <b>SPACE</b> (espacios largos con ORBIT) y <b>HARMONY LAB</b> (nuevos en la v1.2: armonías ricas y apiladas).',
    pre_list=['<b>‹ ›</b> cambian el preset, sin clics.',
              '<b>Clic en la pantalla</b>: favoritos, categorías, Save As, Rename, Delete, New Category y Show Preset Folder.',
              'Un <b>*</b> después del nombre indica que el sonido fue modificado.',
              '<b>SAVE</b>: ponle nombre y elige una categoría (o crea una nueva).',
              'Tus presets se guardan en <b>Documentos/THEEDLIMA/VOC/Presets</b>, fáciles de copiar y compartir.',
              '<b>Keep KEY on Preset Change</b> (activado por defecto): cambiar de preset no cambia la tonalidad.'],
    pc_caption='El número antes del nombre es el Program Change que carga el preset. <b>♪</b> = toca un acorde por MIDI (ver la página de Ableton).',
    mind_title='MIND: un preset nuevo con un toque',
    mind_text='MIND crea sonidos nuevos con reglas musicales: parte de un preset del estilo, varía dentro de rangos seguros y nunca sale de la tonalidad. Configúralo en <b>EDIT → MIND</b> (o clic derecho en MIND):',
    mind_list=['<b>STYLE</b>: POP, ALT, INDIE, ELECTRONIC o SURPRISE.',
               '<b>INTENSITY</b>: desde una variación leve hasta un sonido totalmente nuevo.',
               '<b>LOCKS</b>: bloquea lo que no debe cambiar (KEY, TUNE, HARMONY, FORMANT, MIX, SOUND, FX, MOD).',
               '<b>KEY DETECT</b>: canta unos segundos y VOC sugiere la tonalidad (APPLY KEY).',
               '<b>UNDO / REDO</b>: navega entre los últimos 16 sonidos generados. <b>SAVE THIS</b> guarda el que te gustó.'],
    edit_kicker='AVANZADO', edit_title='Cajón EDIT y FX RACK',
    edit_intro='El botón <b>EDIT</b> abre el cajón con todos los parámetros, en pestañas. Ciérralo con <b>CLOSE</b>.',
    tabs=[('PITCH', 'Modo, velocidad, humanize, transpose, rango vocal, gate, KEY/SCALE, Key Follow y escala personalizada.'),
          ('HARMONY', 'Modo de armonía, cantidad, glide, freeze, acordes, coro y arpegiador.'),
          ('VOICES', 'Las 4 voces: activar, intervalo, volumen, pan, octava, detune, formant y humanize.'),
          ('SYNTH', '2 osciladores, pulse width, unison, sub, ruido, timbre, envolvente y glide.'),
          ('VOCODER', 'Cantidad, estilo, carrier, notas del synth, bandas, ataque/release y sibilancia.'),
          ('MOD', '2 LFOs (libres o al tempo de la DAW), seguidor de envolvente, vibrato y el macro MODULATION.'),
          ('FX RACK', 'Doubler/Chorus, Drive, Filter, Delay, Reverb y <b>ORBIT</b> (espacios largos), cada uno con su lámpara de encendido; Tone y Limiter al final.'),
          ('EQ', 'Ecualizador de 8 bandas con espectro en vivo, antes de los demás efectos. MIND nunca lo modifica.'),
          ('SETUP', 'Modo LIVE/STUDIO, mix, volumen de salida, bypass y animación del casco.'),
          ('MIND', 'Ajustes del generador de presets (ver la página anterior).')],
    fx_caption='<b>ORBIT</b>: delays y reverbs espaciales en 6 modos (Wide Echo, Dense Hall, Bloom, Shimmer, Dark Tail, Cloud). FEEDBACK define el largo de la cola, FREEZE congela la nube y DUCK baja el efecto mientras cantas.',
    eq_caption='<b>EQ</b> (v1.2): enciende la lámpara, haz clic en la curva para crear un punto y arrástralo. La rueda del mouse, sobre el punto, abre o cierra la banda; el clic derecho muestra las opciones.',
    live_kicker='ESCENARIO', live_title='En vivo en el escenario',
    live_cards=[
        ('LIVE o STUDIO', '<b>LIVE</b> (9 ms) es para tocar en vivo. <b>STUDIO</b> (29 ms) hace la afinación más precisa y libera el coro completo, ideal para grabar y mezclar. Cámbialo en EDIT → SETUP; el cambio no hace clics.'),
        ('Pedal: Program Change', 'Envía Program Change por MIDI para cambiar de preset: 0–7 POP, 8–15 ALTERNATIVE, 16–23 INDIE, 24–31 ELECTRONIC, 32–39 SPACE, 40–47 HARMONY LAB y luego tus presets.'),
        ('Tonalidad por canción', 'Activa <b>Key Follow MIDI</b> (EDIT → PITCH). Una nota en el canal 16 define la tonalidad: un clip con una nota por canción resuelve el setlist.'),
        ('MIDI Learn', 'Haz clic derecho en cualquier control → <b>MIDI Learn</b> y mueve una perilla del controlador. El control parpadea en naranja mientras espera. <b>Clear MIDI Mapping</b> lo deshace.'),
        ('Sin ruido del escenario', 'Ajusta el <b>Input Gate</b> (EDIT → PITCH) para que la batería y los monitores no disparen armonías.'),
        ('Computadora al límite', 'Desactiva la animación del casco, usa menos coro (Choir) y el modo LIVE. Un buffer de 128 muestras es un buen comienzo.'),
    ],
    abl_kicker='ABLETON LIVE', abl_title='MIDI y automatización en Ableton',
    abl_midi_title='Enviar notas MIDI a VOC',
    abl_midi_steps=['Pon VOC en la pista de audio de la voz.',
                    'Crea una pista MIDI. En <b>MIDI To</b>, elige la pista de voz; en el segundo menú, elige <b>VOC</b>.',
                    'En la pista MIDI, deja <b>Monitor = In</b> (o arma la grabación) y toca el teclado.',
                    'Usa <b>MODE = MIDI</b> para afinar a las notas tocadas, o el modo de armonía <b>MIDI Poly</b> para que las voces canten el acorde.'],
    abl_auto_title='Automatización de la tonalidad',
    abl_auto=['<b>Automatización</b>: en la pista (Arrangement) o en clip envelopes (Session), elige VOC → <b>Key</b> o <b>Scale</b>. Ableton muestra los nombres ("C#", "Minor").',
              '<b>MIDI Map</b> (Cmd/Ctrl+M): haz clic en Key y gira una perilla del controlador. Se respetan los 12 pasos.',
              '<b>Macro</b>: agrupa VOC en un Audio Effect Rack, clic derecho en Key → <b>Map to Macro</b>.'],
    abl_state='Todo se guarda en el proyecto: parámetros, preset actual, MIDI Learn, ajustes de MIND y tamaño de la ventana.',
    faq_kicker='AYUDA', faq_title='Problemas comunes',
    faq=[('No oigo las armonías.', 'Sube <b>HARMONY</b> y verifica que las voces estén activadas (EDIT → VOICES). En los modos MIDI, las voces solo cantan cuando llegan notas MIDI.'),
         ('Las armonías no siguen mi teclado.', 'Usa el modo de armonía <b>MIDI Poly</b> y envía el MIDI a VOC (página de Ableton).'),
         ('El sonido es demasiado robótico.', 'Sube el <b>TUNE</b>. El efecto robótico aparece con valores cercanos a 0 ms.'),
         ('La afinación va a la nota equivocada.', 'Revisa KEY y SCALE. Para descubrir la tonalidad, usa <b>KEY DETECT</b> en la pestaña MIND.'),
         ('El vocoder no suena.', 'En EDIT → VOCODER, deja <b>CARRIER = Synth</b>. Sidechain necesita otro instrumento conectado a la entrada de sidechain.'),
         ('Siento retraso al cantar.', 'Usa el modo <b>LIVE</b> y un buffer de 128 (o menos) en la DAW.'),
         ('El Mac bloqueó el instalador.', 'Intenta abrirlo, cierra el aviso y ve a Ajustes del Sistema → Privacidad y Seguridad → <b>Abrir de todos modos</b>. En macOS 14 o anterior: clic derecho → Abrir.'),
         ('VOC no aparece en la DAW.', 'Vuelve a escanear los plugins. En Ableton: Settings → Plug-Ins → Rescan. Búscalo en THEEDLIMA.')],
    more_title='Más', more_text='Descargas, novedades y código: <b>github.com/edlimasuporte-star/VOC</b>',
    quickref_title='Atajos',
    quickref=[('Doble clic en la perilla', 'Valor por defecto'), ('Clic derecho', 'MIDI Learn / Reset'), ('Clic en la pantalla', 'Lista de presets'),
              ('Clic derecho en MIND', 'Ajustes de MIND'), ('Esquina inferior derecha', 'Redimensionar (75–200%)')],
),
'en': dict(
    file='VOC_User_Guide_EN.pdf', lang='en',
    guide='User Guide', version='Version', page='p.',
    cover_sub='Real-time vocal resynthesizer',
    cover_bullets=['Auto-Tune style pitch correction', '4-voice harmonizer', 'Vocoder and Talk Box', 'FX RACK, EQ, presets and MIND'],
    toc_title='In this guide',
    toc=['Start in 5 steps', 'The main screen', 'Tuning: TUNE, KEY, SCALE and MODE', 'Harmony, Formant, Mix and Vocoder',
         'Presets and MIND', 'EDIT drawer and FX RACK', 'Live on stage', 'Ableton Live: MIDI and automation', 'Troubleshooting'],
    quick_kicker='QUICK START', quick_title='Start in 5 steps',
    quick_steps=[
        ('Install', 'Run the installer: <b>VOC-1.2.0-macOS.pkg</b> (Mac) or <b>VOC-1.2.0-Windows-Setup.exe</b> (Windows). Then rescan plug-ins in your DAW.'),
        ('Put it on the vocal track', 'Insert VOC as an effect on the microphone audio track (manufacturer <b>THEEDLIMA</b>). Turn on track monitoring to hear yourself.'),
        ('Pick the key', 'Turn the <b>KEY</b> knob to the song key and tap <b>MAJ</b> or <b>MIN</b>. The key shows on the helmet visor.'),
        ('Pick a preset', 'Use the <b>‹ ›</b> arrows or click the display to open the list. Start with <b>POP · Glass Choir</b>.'),
        ('Sing!', 'Adjust <b>TUNE</b> (correction speed), <b>HARMONY</b> (voice volume) and <b>MIX</b>. Out of ideas? Press <b>MIND</b>.'),
    ],
    req_title='Requirements',
    req=['macOS 11 or later (Apple Silicon or Intel) · Windows 10/11 64-bit',
         'Formats: VST3, Audio Unit (Mac) and Standalone app',
         '44.1 to 192 kHz · buffer of 32 to 2048 samples (recommended: 128)'],
    flow_title='How the sound flows',
    flow=[('MIC', 'your voice'), ('TUNE', 'pitch correction'), ('HARMONY', 'up to 4 voices'), ('VOCODER', 'synth / talk box'), ('FX RACK', 'effects'), ('MIX', 'output')],
    flow_caption='MIX sets how much of the original voice and how much of the processed sound reach the output.',
    tip_title='Tip', quick_tip='On a Mac, if the installer is blocked: try to open it, close the warning, then go to <b>System Settings → Privacy & Security → Open Anyway</b> (macOS 14 or earlier: right-click → Open).',
    main_kicker='OVERVIEW', main_title='The main screen',
    main_intro='Everything you need on stage is on one screen. Advanced settings live in the <b>EDIT</b> drawer.',
    markers=[
        ('Power', 'Toggle switch and lamp: up and lit = on. Switches off without clicks.'),
        ('Presets', 'Arrows change the preset. Click the display for categories, favorites and options.'),
        ('MIND', 'Creates a new preset, always in key. Right-click = settings.'),
        ('Helmet', 'The visor shows the key and lights up when you sing.'),
        ('Waveform', 'Draws your voice level over the last ~7 seconds.'),
        ('TUNE', 'Correction speed: 0 = robot, high values = natural.'),
        ('HARMONY', 'Volume of the harmony voices.'),
        ('FORMANT', 'Voice character: deeper (−) or thinner (+) without changing the note.'),
        ('MIX', 'Blend between the original voice (0%) and the processed sound (100%).'),
        ('KEY', 'Song key: click to step, drag or use the mouse wheel.'),
        ('SCALE', 'Major (MAJ) or minor (MIN). More scales in EDIT → PITCH.'),
        ('MODE', 'AUTO: tunes to the scale. MIDI: tunes to keyboard notes.'),
        ('SAVE', 'Saves the current sound as a preset.'),
        ('FX', 'Opens the FX RACK (doubler, drive, filter, delay, reverb).'),
        ('EDIT', 'Opens the drawer with every parameter.'),
    ],
    knob_tip='Drag knobs up/down. <b>Double-click</b> resets to default. <b>Right-click</b> opens MIDI Learn.',
    tune_kicker='TUNING', tune_title='TUNE, KEY, SCALE and MODE',
    tune_intro='VOC detects the note you sing and moves it to the nearest note of the chosen scale.',
    tune_table_title='How much TUNE?',
    tune_rows=[('0 ms', 'Classic robotic effect (hard tune)', 'ELECTRONIC'),
               ('5–25 ms', 'Tight, modern tuning', 'POP'),
               ('25–80 ms', 'Present but smooth tuning', 'ALTERNATIVE'),
               ('80–200 ms', 'Natural, almost invisible correction', 'INDIE')],
    tune_cols=('TUNE', 'Result', 'Typical style'),
    key_title='KEY and SCALE',
    key_text='<b>KEY</b> is the song key (C, C#, D… B) and <b>SCALE</b> the scale. On the main screen you choose Major or Minor; <b>EDIT → PITCH</b> also offers harmonic minor, chromatic, pentatonics, modes and the <b>custom scale</b> (a 12-note keyboard to switch each note on or off). KEY and SCALE can be automated in your DAW.',
    mode_title='MODE: AUTO or MIDI',
    mode_text='<b>AUTO</b> tunes to the scale. <b>MIDI</b> tunes exactly to the notes arriving over MIDI (see the Ableton page). With no MIDI notes, the voice passes naturally.',
    helmet_title='The helmet',
    helmet_text='In silence the visor is dark and the key is faint. When you sing it glows amber and the helmet rises with your level. To save CPU on stage, turn off the animation in <b>EDIT → SETUP → ANIMATION</b>.',
    harm_kicker='SOUND', harm_title='Harmony, Formant, Mix and Vocoder',
    harm_cards=[
        ('HARMONY', 'Sets the volume of up to 4 harmony voices. In <b>Scale</b> mode (default) they follow the scale: 3rds and 5ths always stay in key. Each voice has interval, level, pan, octave, detune, formant and humanize in <b>EDIT → VOICES</b>.'),
        ('Harmony modes', '<b>Scale</b>: scale intervals. <b>Fixed</b>: fixed interval in semitones. <b>MIDI Poly</b>: voices sing the keyboard notes. <b>MIDI Channels</b>: one MIDI channel per voice. <b>Chord</b> / <b>Chord MIDI</b>: chosen or played chord.'),
        ('Choir and arpeggiator', '<b>Choir</b> multiplies each voice (up to 8 copies) with small timing and pitch differences, like a choir. The <b>arpeggiator</b> plays the harmony notes in sequence, in time with your DAW.'),
        ('FORMANT', 'Changes the character without changing the note: left makes the voice deeper and "bigger"; right makes it thinner. Great for characters or backing voices that differ from the lead.'),
        ('MIX', 'At 100% you hear only the processed sound; at 0%, only the original voice. Values in between blend both.'),
        ('Vocoder and Talk Box', 'In <b>EDIT → VOCODER</b>, raise <b>AMOUNT</b>: your voice "talks" through a synthesizer. Styles: Classic, Bright, Smooth and <b>Talk Box</b>. The synth follows your voice, the harmony or a MIDI keyboard (<b>SYNTH NOTES</b>). You can also use another instrument via <b>sidechain</b> (CARRIER = Sidechain).'),
    ],
    pre_kicker='PRESETS', pre_title='Presets and MIND',
    pre_text='There are <b>48 factory presets</b> in 6 categories: <b>POP</b> (fast correction, 3rd and 5th harmonies), <b>ALTERNATIVE</b> (vocoder stacks, low formant), <b>INDIE</b> (natural correction, doubler and reverb), <b>ELECTRONIC</b> (hard tune, supersaw, robot), <b>SPACE</b> (long spaces with ORBIT) and <b>HARMONY LAB</b> (new in v1.2: rich, stacked harmonies).',
    pre_list=['<b>‹ ›</b> change the preset, click-free.',
              '<b>Click the display</b>: favorites, categories, Save As, Rename, Delete, New Category and Show Preset Folder.',
              'A <b>*</b> after the name means the sound was changed.',
              '<b>SAVE</b>: give it a name and choose a category (or create one).',
              'Your presets live in <b>Documents/THEEDLIMA/VOC/Presets</b>, easy to back up and share.',
              '<b>Keep KEY on Preset Change</b> (on by default): changing presets never changes the key.'],
    pc_caption='The number before each name is the Program Change that loads the preset. <b>♪</b> = play a chord over MIDI (see the Ableton page).',
    mind_title='MIND: a new preset in one tap',
    mind_text='MIND creates new sounds with musical rules: it starts from a preset of the chosen style, varies it within safe ranges and never leaves the key. Set it up in <b>EDIT → MIND</b> (or right-click MIND):',
    mind_list=['<b>STYLE</b>: POP, ALT, INDIE, ELECTRONIC or SURPRISE.',
               '<b>INTENSITY</b>: from a gentle variation to a completely new sound.',
               '<b>LOCKS</b>: lock what must not change (KEY, TUNE, HARMONY, FORMANT, MIX, SOUND, FX, MOD).',
               '<b>KEY DETECT</b>: sing for a few seconds and VOC suggests the key (APPLY KEY).',
               '<b>UNDO / REDO</b>: step through the last 16 generated sounds. <b>SAVE THIS</b> keeps the one you like.'],
    edit_kicker='ADVANCED', edit_title='EDIT drawer and FX RACK',
    edit_intro='The <b>EDIT</b> button opens the drawer with every parameter, in tabs. Close it with <b>CLOSE</b>.',
    tabs=[('PITCH', 'Mode, speed, humanize, transpose, vocal range, gate, KEY/SCALE, Key Follow and custom scale.'),
          ('HARMONY', 'Harmony mode, amount, glide, freeze, chords, choir and arpeggiator.'),
          ('VOICES', 'The 4 voices: on, interval, level, pan, octave, detune, formant and humanize.'),
          ('SYNTH', '2 oscillators, pulse width, unison, sub, noise, tone, envelope and glide.'),
          ('VOCODER', 'Amount, style, carrier, synth notes, bands, attack/release and sibilance.'),
          ('MOD', '2 LFOs (free or synced to the DAW), envelope follower, vibrato and the MODULATION macro.'),
          ('FX RACK', 'Doubler/Chorus, Drive, Filter, Delay, Reverb and <b>ORBIT</b> (long spaces), each with its own power lamp; Tone and Limiter at the end.'),
          ('EQ', '8-band equalizer with a live spectrum, before the other effects. MIND never changes it.'),
          ('SETUP', 'LIVE/STUDIO mode, mix, output level, bypass and helmet animation.'),
          ('MIND', 'Preset generator settings (see the previous page).')],
    fx_caption='<b>ORBIT</b>: spacious delays and reverbs in 6 modes (Wide Echo, Dense Hall, Bloom, Shimmer, Dark Tail, Cloud). FEEDBACK sets the tail length, FREEZE holds the cloud and DUCK lowers the effect while you sing.',
    eq_caption='<b>EQ</b> (v1.2): turn on the lamp, click the curve to add a point and drag it. The mouse wheel over a point widens or narrows the band; right-click shows the options.',
    live_kicker='STAGE', live_title='Live on stage',
    live_cards=[
        ('LIVE or STUDIO', '<b>LIVE</b> (9 ms) is for performing. <b>STUDIO</b> (29 ms) makes tuning tighter and unlocks the full choir, ideal for recording and mixing. Switch in EDIT → SETUP; switching is click-free.'),
        ('Foot switch: Program Change', 'Send MIDI Program Change to change presets: 0–7 POP, 8–15 ALTERNATIVE, 16–23 INDIE, 24–31 ELECTRONIC, 32–39 SPACE, 40–47 HARMONY LAB, then your own presets.'),
        ('Key per song', 'Turn on <b>Key Follow MIDI</b> (EDIT → PITCH). A note on channel 16 sets the key: one clip with one note per song handles the whole setlist.'),
        ('MIDI Learn', 'Right-click any control → <b>MIDI Learn</b> and move a knob on your controller. The control blinks orange while waiting. <b>Clear MIDI Mapping</b> removes it.'),
        ('No stage noise', 'Set the <b>Input Gate</b> (EDIT → PITCH) so drum and monitor bleed does not trigger harmonies.'),
        ('Computer at its limit', 'Turn off the helmet animation, use less choir and LIVE mode. A 128-sample buffer is a good start.'),
    ],
    abl_kicker='ABLETON LIVE', abl_title='MIDI and automation in Ableton',
    abl_midi_title='Send MIDI notes to VOC',
    abl_midi_steps=['Put VOC on the vocal audio track.',
                    'Create a MIDI track. In <b>MIDI To</b>, choose the vocal track; in the second menu, choose <b>VOC</b>.',
                    'On the MIDI track, set <b>Monitor = In</b> (or arm it) and play the keyboard.',
                    'Use <b>MODE = MIDI</b> to tune to the played notes, or harmony mode <b>MIDI Poly</b> so the voices sing the chord.'],
    abl_auto_title='Key automation',
    abl_auto=['<b>Automation</b>: on the track (Arrangement) or in clip envelopes (Session), choose VOC → <b>Key</b> or <b>Scale</b>. Live shows the names ("C#", "Minor").',
              '<b>MIDI Map</b> (Cmd/Ctrl+M): click Key and turn a controller knob. The 12 steps are respected.',
              '<b>Macro</b>: group VOC in an Audio Effect Rack, right-click Key → <b>Map to Macro</b>.'],
    abl_state='Everything is saved with the project: parameters, current preset, MIDI Learn, MIND settings and window size.',
    faq_kicker='HELP', faq_title='Troubleshooting',
    faq=[('I cannot hear the harmonies.', 'Raise <b>HARMONY</b> and check the voices are on (EDIT → VOICES). In MIDI modes the voices only sing when MIDI notes arrive.'),
         ('The harmonies do not follow my keyboard.', 'Use harmony mode <b>MIDI Poly</b> and route MIDI to VOC (Ableton page).'),
         ('It sounds too robotic.', 'Raise <b>TUNE</b>. The robotic effect appears near 0 ms.'),
         ('Notes are pulled to the wrong pitch.', 'Check KEY and SCALE. To find the key, use <b>KEY DETECT</b> in the MIND tab.'),
         ('The vocoder is silent.', 'In EDIT → VOCODER, set <b>CARRIER = Synth</b>. Sidechain needs another instrument on the sidechain input.'),
         ('I feel a delay while singing.', 'Use <b>LIVE</b> mode and a 128-sample (or smaller) buffer in your DAW.'),
         ('macOS blocked the installer.', 'Try to open it, close the warning, then System Settings → Privacy & Security → <b>Open Anyway</b>. On macOS 14 or earlier: right-click → Open.'),
         ('VOC does not show up in my DAW.', 'Rescan plug-ins. In Ableton: Settings → Plug-Ins → Rescan. Look under THEEDLIMA.')],
    more_title='More', more_text='Downloads, news and source: <b>github.com/edlimasuporte-star/VOC</b>',
    quickref_title='Shortcuts',
    quickref=[('Double-click a knob', 'Default value'), ('Right-click', 'MIDI Learn / Reset'), ('Click the display', 'Preset list'),
              ('Right-click MIND', 'MIND settings'), ('Bottom-right corner', 'Resize (75–200%)')],
),
}

# posicoes dos marcadores na tela principal (coordenadas de projeto 960 x 560)
# (no canto de cada elemento, para nao cobrir os textos)
MARKERS = [(58, 44), (514, 42), (812, 40), (78, 120), (80, 418), (418, 108), (543, 108), (668, 108), (793, 108),
           (406, 392), (532, 408), (532, 456), (742, 403), (826, 403), (742, 451)]

CSS = r"""
@font-face { font-family: 'DM Mono'; src: url('fonts/DMMono-Regular.ttf'); font-weight: 400; }
@font-face { font-family: 'DM Mono'; src: url('fonts/DMMono-Medium.ttf'); font-weight: 500; }
@font-face { font-family: 'Archivo Black'; src: url('fonts/ArchivoBlack-Regular.ttf'); }
:root { --ink:#2a1a10; --soft:#6b5440; --accent:#c4501b; --amber:#e9772f; --display:#1d1610; --dtext:#ffd7a8; --paper:#efe4cc; }
* { box-sizing: border-box; margin: 0; padding: 0; }
html, body { background: #3a2414; }
body { width: 595px; font-family: -apple-system, 'Helvetica Neue', Helvetica, Arial, sans-serif; color: var(--ink);
       font-size: 9.4px; line-height: 1.45; -webkit-print-color-adjust: exact; }
section.page { width: 595px; height: 842px; position: relative; overflow: hidden;
       background: radial-gradient(ellipse at 50% 35%, #f3e9d5 0%, #e9dcc0 70%, #dccaa6 100%); padding: 46px 42px 40px; }
section.page::before { content: ''; position: absolute; left: 0; right: 0; top: 0; height: 16px;
       background: linear-gradient(90deg, #5a3218, #7a4826 30%, #5f361b 55%, #84502b 80%, #5a3218); box-shadow: 0 2px 0 #2a1a10; }
.foot { position: absolute; left: 42px; right: 42px; bottom: 18px; display: flex; justify-content: space-between;
        font-family: 'DM Mono'; font-size: 7.2px; letter-spacing: 1.5px; color: var(--soft); border-top: 1px solid rgba(42,26,16,.2); padding-top: 6px; }
.kicker { font-family: 'DM Mono'; font-weight: 500; font-size: 8px; letter-spacing: 2.5px; color: var(--accent); }
h1 { font-family: 'Archivo Black'; font-weight: 400; font-size: 23px; letter-spacing: .5px; line-height: 1.1; margin: 2px 0 12px; }
h2 { font-family: 'Archivo Black'; font-weight: 400; font-size: 12px; letter-spacing: .8px; margin: 0 0 5px; }
p { margin: 0 0 7px; }
b { font-weight: 700; }
.lead { font-size: 10.6px; color: #3d2a1c; margin-bottom: 12px; }
.card { border: 1.5px solid var(--ink); border-radius: 9px; padding: 10px 12px; background: rgba(42,26,16,.035); }
.grid2 { display: grid; grid-template-columns: 1fr 1fr; gap: 10px; }
.shot { border: 4px solid var(--ink); border-radius: 8px; overflow: hidden; position: relative; box-shadow: 0 5px 12px rgba(40,20,5,.35); }
.shot img { display: block; width: 100%; }
.mk { position: absolute; width: 15px; height: 15px; margin: -7.5px 0 0 -7.5px; border-radius: 50%; background: var(--accent);
      color: #fff8ee; font-family: 'DM Mono'; font-weight: 500; font-size: 8px; line-height: 15px; text-align: center;
      box-shadow: 0 0 0 1.5px #fff8ee, 0 2px 4px rgba(0,0,0,.45); }
.num { display: inline-block; flex: none; width: 15px; height: 15px; border-radius: 50%; background: var(--accent); color: #fff8ee;
       font-family: 'DM Mono'; font-weight: 500; font-size: 8px; line-height: 15px; text-align: center; }
.legend { display: grid; grid-template-columns: 1fr 1fr 1fr; gap: 6px 12px; margin-top: 12px; }
.legend div { display: flex; gap: 6px; align-items: flex-start; font-size: 8.3px; line-height: 1.35; }
.legend b { font-family: 'DM Mono'; font-weight: 500; letter-spacing: .5px; }
.steps { display: flex; flex-direction: column; gap: 9px; }
.step { display: flex; gap: 12px; align-items: flex-start; }
.step .big { flex: none; width: 34px; height: 34px; border-radius: 50%; background: var(--ink); color: var(--dtext);
             font-family: 'Archivo Black'; font-size: 16px; line-height: 34px; text-align: center; box-shadow: 0 3px 0 var(--accent); }
.step h2 { margin-top: 2px; }
.tip { background: var(--display); color: var(--dtext); border-radius: 8px; padding: 9px 12px; font-size: 9px; }
.tip .kicker { color: #e9a05e; margin-right: 8px; }
.tip b { color: #fff; }
table { width: 100%; border-collapse: collapse; font-size: 8.8px; }
th { background: var(--display); color: var(--dtext); font-family: 'DM Mono'; font-weight: 500; letter-spacing: 1px; font-size: 8px; text-align: left; padding: 6px 8px; }
td { padding: 6px 8px; border-bottom: 1px solid rgba(42,26,16,.18); vertical-align: top; }
td.mono { font-family: 'DM Mono'; font-weight: 500; white-space: nowrap; color: var(--accent); }
ul { list-style: none; }
ul li { position: relative; padding-left: 13px; margin-bottom: 5px; }
ul li::before { content: ''; position: absolute; left: 1px; top: 4.5px; width: 5px; height: 5px; border-radius: 50%; background: var(--amber); }
ol { list-style: none; counter-reset: s; }
ol li { counter-increment: s; position: relative; padding-left: 22px; margin-bottom: 7px; }
ol li::before { content: counter(s); position: absolute; left: 0; top: -1px; width: 15px; height: 15px; border-radius: 50%; background: var(--accent);
                color: #fff8ee; font-family: 'DM Mono'; font-weight: 500; font-size: 8px; line-height: 15px; text-align: center; }
.tabrow { display: grid; grid-template-columns: 74px 1fr; gap: 0; }
.tabname { font-family: 'DM Mono'; font-weight: 500; font-size: 8px; letter-spacing: 1px; background: var(--ink); color: var(--dtext);
           border-radius: 5px; padding: 4px 0; text-align: center; margin: 2px 8px 4px 0; height: 19px; }
.tabrow div:not(.tabname) { font-size: 8.6px; padding-top: 4px; }
.cap { font-size: 8.2px; color: var(--soft); margin-top: 6px; font-style: italic; }
.faq { display: grid; grid-template-columns: 1fr 1fr; gap: 8px 12px; }
.faq .q { font-weight: 700; font-size: 9.2px; margin-bottom: 2px; color: var(--accent); }
/* capa */
.cover { background: linear-gradient(90deg, #5a3218, #7a4826 30%, #5f361b 55%, #84502b 80%, #5a3218) !important; padding: 26px !important; }
.cover::before { display: none; }
.cover .panel { position: absolute; inset: 26px; border-radius: 6px; background: radial-gradient(ellipse at 50% 40%, #f1e7d2 0%, #e6d8bb 70%, #d6c49f 100%);
                box-shadow: 0 0 0 2px var(--ink), 0 8px 20px rgba(0,0,0,.55); padding: 40px 40px; }
.screw { position: absolute; width: 10px; height: 10px; border-radius: 50%; background: radial-gradient(circle at 35% 35%, #d8d2c6, #6e675c); box-shadow: inset 0 0 0 1px #4a443b; }
.logo { font-family: 'Archivo Black'; font-size: 76px; letter-spacing: 3px; line-height: 1; }
.logoline { display: flex; align-items: center; gap: 14px; }
.lamp { width: 16px; height: 16px; border-radius: 50%; background: #e0321f; box-shadow: 0 0 10px #e0321f, inset 0 0 0 2px #5a1a12; }
.by { font-family: 'DM Mono'; font-size: 10px; letter-spacing: 3px; color: var(--soft); margin-top: 6px; }
.cover-title { font-family: 'Archivo Black'; font-size: 26px; margin-top: 26px; }
.badge { display: inline-block; background: var(--accent); color: #fff8ee; font-family: 'DM Mono'; font-weight: 500; font-size: 9px; letter-spacing: 2px;
         border-radius: 12px; padding: 4px 12px; box-shadow: 0 2px 0 #7d300e; margin-top: 8px; }
.chips { display: flex; flex-wrap: wrap; gap: 6px; margin-top: 16px; }
.chip { border: 1.5px solid var(--ink); border-radius: 6px; padding: 4px 9px; font-family: 'DM Mono'; font-size: 8.5px; letter-spacing: .5px; }
.toc { margin-top: 20px; columns: 2; column-gap: 24px; }
.toc div { font-size: 9.5px; padding: 3px 0; border-bottom: 1px dotted rgba(42,26,16,.35); display: flex; justify-content: space-between; break-inside: avoid; }
.flow { display: flex; align-items: stretch; gap: 4px; margin-top: 6px; }
.fbox { flex: 1; border: 1.5px solid var(--ink); border-radius: 7px; padding: 7px 5px; text-align: center; background: rgba(42,26,16,.04); }
.fbox.hot { background: var(--ink); color: var(--dtext); }
.fbox b { display: block; font-family: 'DM Mono'; font-weight: 500; font-size: 8px; letter-spacing: 1px; }
.fbox span { display: block; font-size: 7.4px; margin-top: 3px; line-height: 1.3; opacity: .85; }
.arrow { align-self: center; color: var(--accent); font-weight: 700; font-size: 12px; }
.presets { font-size: 7px; }
.presets th, .presets td { padding-left: 3px !important; padding-right: 2px !important; white-space: nowrap; }
.toc span { font-family: 'DM Mono'; color: var(--accent); }
"""

def e(s):  # textos ja contem <b>, entao so escapamos o que vem de nomes simples
    return s

def foot(t, n):
    return f'<div class="foot"><span>VOC · THEEDLIMA · {t["guide"].upper()}</span><span>{t["page"]} {n}</span></div>'

def page_cover(t):
    chips = ''.join(f'<div class="chip">{b}</div>' for b in t['cover_bullets'])
    toc = ''.join(f'<div>{name}<span>{i + 2}</span></div>' for i, name in enumerate(t['toc']))
    screws = ''.join(f'<div class="screw" style="{p}"></div>' for p in ('left:9px;top:9px', 'right:9px;top:9px', 'left:9px;bottom:9px', 'right:9px;bottom:9px'))
    return f'''<section class="page cover"><div class="panel">{screws}
      <div class="logoline"><span class="lamp"></span><span class="logo">VOC</span></div>
      <div class="by">THEEDLIMA · {t["cover_sub"].upper()}</div>
      <div class="cover-title">{t["guide"]}</div>
      <div class="badge">{t["version"].upper()} {VERSION}</div>
      <div class="shot" style="margin-top:20px"><img src="img/editor_main.png"></div>
      <div class="chips">{chips}</div>
      <div style="margin-top:20px" class="kicker">{t["toc_title"].upper()}</div>
      <div class="toc" style="margin-top:6px">{toc}</div>
    </div></section>'''

def page_quick(t, n):
    steps = ''.join(f'<div class="step"><div class="big">{i + 1}</div><div><h2>{h}</h2><p>{b}</p></div></div>' for i, (h, b) in enumerate(t['quick_steps']))
    req = ''.join(f'<li>{r}</li>' for r in t['req'])
    flow = '<span class="arrow">→</span>'.join(f'<div class="fbox{" hot" if i in (1, 2, 3, 4) else ""}"><b>{a}</b><span>{b}</span></div>'
                                                for i, (a, b) in enumerate(t['flow']))
    return f'''<section class="page"><div class="kicker">{t["quick_kicker"]}</div><h1>{t["quick_title"]}</h1>
      <div class="steps">{steps}</div>
      <div class="card" style="margin-top:16px"><h2>{t["req_title"]}</h2><ul>{req}</ul></div>
      <div class="tip" style="margin-top:12px"><span class="kicker">{t["tip_title"].upper()}</span>{t["quick_tip"]}</div>
      <h2 style="margin-top:20px">{t["flow_title"]}</h2>
      <div class="flow">{flow}</div>
      <p class="cap">{t["flow_caption"]}</p>
      {foot(t, n)}</section>'''

def page_main(t, n):
    mk = ''.join(f'<div class="mk" style="left:{x / 960 * 100:.2f}%;top:{y / 560 * 100:.2f}%">{i + 1}</div>' for i, (x, y) in enumerate(MARKERS))
    legend = ''.join(f'<div><span class="num">{i + 1}</span><span><b>{h}</b> {b}</span></div>' for i, (h, b) in enumerate(t['markers']))
    return f'''<section class="page"><div class="kicker">{t["main_kicker"]}</div><h1>{t["main_title"]}</h1>
      <p class="lead">{t["main_intro"]}</p>
      <div class="shot"><img src="img/editor_main.png">{mk}</div>
      <div class="legend">{legend}</div>
      <div class="tip" style="margin-top:14px"><span class="kicker">{t["tip_title"].upper()}</span>{t["knob_tip"]}</div>
      {foot(t, n)}</section>'''

def page_tune(t, n):
    rows = ''.join(f'<tr><td class="mono">{a}</td><td>{b}</td><td>{c}</td></tr>' for a, b, c in t['tune_rows'])
    c1, c2, c3 = t['tune_cols']
    return f'''<section class="page"><div class="kicker">{t["tune_kicker"]}</div><h1>{t["tune_title"]}</h1>
      <p class="lead">{t["tune_intro"]}</p>
      <h2>{t["tune_table_title"]}</h2>
      <table><tr><th>{c1}</th><th>{c2}</th><th>{c3}</th></tr>{rows}</table>
      <div class="grid2" style="margin-top:14px">
        <div class="card"><h2>{t["key_title"]}</h2><p>{t["key_text"]}</p></div>
        <div class="card"><h2>{t["mode_title"]}</h2><p>{t["mode_text"]}</p></div>
      </div>
      <div class="grid2" style="margin-top:14px; grid-template-columns: 170px 1fr; gap: 18px; align-items: center">
        <div class="shot"><img src="img/helmet_crop.png"></div>
        <div><h2>{t["helmet_title"]}</h2><p>{t["helmet_text"]}</p></div>
      </div>
      {foot(t, n)}</section>'''

def page_harm(t, n):
    cards = ''.join(f'<div class="card"><h2>{h}</h2><p>{b}</p></div>' for h, b in t['harm_cards'])
    return f'''<section class="page"><div class="kicker">{t["harm_kicker"]}</div><h1>{t["harm_title"]}</h1>
      <div class="grid2">{cards}</div>
      <div class="shot" style="margin-top:14px"><img src="img/editor_drawer_voices.png"></div>
      {foot(t, n)}</section>'''

PRESETS = [
    ('POP', ['Glass Choir', 'Neon Halo', 'Sugar Stack', 'Radio Shine', 'Bright Duet', 'Satin Fifths', 'Sparkle Doubles', 'Arena Lift']),
    ('ALTERNATIVE', ['Timber Stack', 'Hollow Cathedral', 'Paper Lungs', 'Static Psalm', 'Low Tide Choir', 'Broken Organ', 'Ghost Parade', 'Velvet Machine']),
    ('INDIE', ['Folk Ghost', 'Porch Light', 'Linen Thirds', 'Attic Tape', 'Slow River', 'Wool Sweater', 'Campfire Doubles', 'Morning Fog']),
    ('ELECTRONIC', ['Robot Gospel', 'Chrome Lead', 'Laser Saw', 'Circuit Preacher', 'Digital Halo', 'Bit Pilot', 'Hyperdrive Choir', 'Night Runner']),
    ('SPACE', ['Event Horizon', 'Zero Gravity', 'Star Choir', 'Deep Field', 'Slingshot', 'Nebula Drift', 'Moon Relay', 'Solar Wind']),
    ('HARMONY LAB', ['Stacked Cathedral ♪', 'Velvet Crowd ♪', 'Sliding Chords ♪', 'Ninth Bloom', 'Quintal Glow', 'Giant Below', 'Between Keys', 'Prism Arp ♪']),
]

def page_presets(t, n):
    pl = ''.join(f'<li>{x}</li>' for x in t['pre_list'])
    ml = ''.join(f'<li>{x}</li>' for x in t['mind_list'])
    head = ''.join(f'<th>{c}</th>' for c, _ in PRESETS)
    rows = ''.join('<tr>' + ''.join(f'<td><span style="font-family:DM Mono;color:var(--accent);font-size:6.6px">{ci * 8 + r}</span>&nbsp;{names[r]}</td>'
                                    for ci, (_, names) in enumerate(PRESETS)) + '</tr>' for r in range(8))
    return f'''<section class="page"><div class="kicker">{t["pre_kicker"]}</div><h1>{t["pre_title"]}</h1>
      <p class="lead" style="margin-bottom:8px">{t["pre_text"]}</p>
      <table class="presets">{head and '<tr>' + head + '</tr>'}{rows}</table>
      <div class="cap" style="margin-bottom:8px">{t["pc_caption"]}</div>
      <ul>{pl}</ul>
      <h2 style="margin-top:10px">{t["mind_title"]}</h2>
      <p>{t["mind_text"]}</p>
      <div class="grid2" style="grid-template-columns: 0.95fr 1.05fr; align-items: start">
        <ul>{ml}</ul>
        <div class="shot"><img src="img/editor_drawer_mind.png"></div>
      </div>
      {foot(t, n)}</section>'''

def page_edit(t, n):
    tabs = ''.join(f'<div class="tabname">{a}</div><div>{b}</div>' for a, b in t['tabs'])
    return f'''<section class="page"><div class="kicker">{t["edit_kicker"]}</div><h1>{t["edit_title"]}</h1>
      <p class="lead">{t["edit_intro"]}</p>
      <div class="tabrow">{tabs}</div>
      <div class="grid2" style="margin-top:12px; align-items: start">
        <div><div class="shot"><img src="img/editor_drawer_eq.png"></div><div class="cap">{t["eq_caption"]}</div></div>
        <div><div class="shot"><img src="img/editor_drawer_fx_end.png"></div><div class="cap">{t["fx_caption"]}</div></div>
      </div>
      {foot(t, n)}</section>'''

def page_live(t, n):
    cards = ''.join(f'<div class="card"><h2>{h}</h2><p>{b}</p></div>' for h, b in t['live_cards'])
    return f'''<section class="page"><div class="kicker">{t["live_kicker"]}</div><h1>{t["live_title"]}</h1>
      <div class="grid2">{cards}</div>
      <div class="shot" style="margin-top:14px"><img src="img/editor_drawer_setup.png"></div>
      {foot(t, n)}</section>'''

def page_ableton(t, n):
    steps = ''.join(f'<li>{x}</li>' for x in t['abl_midi_steps'])
    auto = ''.join(f'<li>{x}</li>' for x in t['abl_auto'])
    return f'''<section class="page"><div class="kicker">{t["abl_kicker"]}</div><h1>{t["abl_title"]}</h1>
      <div class="card"><h2>{t["abl_midi_title"]}</h2><ol style="margin-top:6px">{steps}</ol>
        <div style="display:flex; gap:8px; align-items:center; margin-top:8px; font-family:'DM Mono'; font-size:8.5px">
          <span class="chip">MIDI TRACK</span><span>→ MIDI To →</span><span class="chip">VOCAL TRACK</span><span>→</span><span class="chip" style="background:var(--ink);color:var(--dtext)">VOC</span>
        </div></div>
      <div class="card" style="margin-top:12px"><h2>{t["abl_auto_title"]}</h2><ul style="margin-top:6px">{auto}</ul></div>
      <div class="tip" style="margin-top:12px">{t["abl_state"]}</div>
      <div class="shot" style="margin-top:14px"><img src="img/editor_drawer_pitch.png"></div>
      {foot(t, n)}</section>'''

def page_faq(t, n):
    faq = ''.join(f'<div class="card"><div class="q">{q}</div>{a}</div>' for q, a in t['faq'])
    qr = ''.join(f'<tr><td class="mono">{a}</td><td>{b}</td></tr>' for a, b in t['quickref'])
    return f'''<section class="page"><div class="kicker">{t["faq_kicker"]}</div><h1>{t["faq_title"]}</h1>
      <div class="faq">{faq}</div>
      <h2 style="margin-top:14px">{t["quickref_title"]}</h2>
      <table>{qr}</table>
      <div class="tip" style="margin-top:18px; display:flex; justify-content:space-between; align-items:center">
        <span><span class="kicker">{t["more_title"].upper()}</span>{t["more_text"]}</span>
        <span style="font-family:'DM Mono'; letter-spacing:1px">VOC {VERSION}</span></div>
      {foot(t, n)}</section>'''

def build(lang, img_dir, work, out_dir):
    t = T[lang]
    pages = [page_cover(t), page_quick(t, 2), page_main(t, 3), page_tune(t, 4), page_harm(t, 5),
             page_presets(t, 6), page_edit(t, 7), page_live(t, 8), page_ableton(t, 9), page_faq(t, 10)]
    pages = [pg.replace('.png"', '.jpg"') for pg in pages]
    doc = f'<!doctype html><html lang="{t["lang"]}"><head><meta charset="utf-8"><style>{CSS}</style></head><body>{"".join(pages)}</body></html>'
    path = os.path.join(work, f'guide_{lang}.html')
    with open(path, 'w', encoding='utf-8') as f:
        f.write(doc)
    out = os.path.join(out_dir, t['file'])
    subprocess.run(['swift', os.path.join(HERE, 'html2pdf.swift'), path, out, work], check=True)
    return out

def main():
    img_src, out_dir = sys.argv[1], sys.argv[2]
    langs = sys.argv[3].split(',') if len(sys.argv) > 3 else ['pt', 'es', 'en']
    work = os.path.join(out_dir, '_build')
    os.makedirs(os.path.join(work, 'img'), exist_ok=True)
    shutil.copytree(os.path.join(ROOT, 'Resources', 'fonts'), os.path.join(work, 'fonts'), dirs_exist_ok=True)
    for f in os.listdir(img_src):
        if f.endswith('.png'):
            shutil.copy(os.path.join(img_src, f), os.path.join(work, 'img', f))
    # recorte do capacete (tela principal 2x: tela em 60,102 .. 380,518)
    subprocess.run(['sips', '-c', '832', '640', '--cropOffset', '204', '120', os.path.join(work, 'img', 'editor_main.png'),
                    '--out', os.path.join(work, 'img', 'helmet_crop.png')], check=True, capture_output=True)
    for f in os.listdir(os.path.join(work, 'img')):   # JPEG: PDFs ~4x menores
        if f.endswith('.png'):
            src = os.path.join(work, 'img', f)
            subprocess.run(['sips', '-s', 'format', 'jpeg', '-s', 'formatOptions', '88', src, '--out', src[:-4] + '.jpg'], check=True, capture_output=True)
    for lang in langs:
        print(build(lang, img_src, work, out_dir))
    shutil.rmtree(work)

if __name__ == '__main__':
    main()
