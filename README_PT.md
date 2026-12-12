<div align="center">

# Tomb of the Mask PSP

**Um port de fã de Tomb of the Mask e Tomb of the Mask: Color para o Sony PSP**

[English](./README.md) · [Русский](./README_RU.md) · [Deutsch](./README_DE.md) · [Español](./README_ES.md) · [Français](./README_FR.md) · [Italiano](./README_IT.md) · **Português** · [日本語](./README_JA.md) · [한국어](./README_KO.md) · [繁體中文](./README_ZH.md)

<br>

[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-brightgreen)](./LICENSE)

</div>

<br>

O jogo inteiro roda nativamente no PSP, escrito do zero em C: as fases da
história, o arcade infinito, as máscaras e a loja, a roleta do baú, as
missões, os revives e as configurações, com as fases, a arte, a música e os
sons do jogo original.

Este é um projeto de fã sem fins comerciais. Não tem ligação com a Playgendary
nem é endossado por ela. **Nenhum arquivo do jogo está neste repositório nem
nas releases.** O construtor monta o jogo a partir da sua própria cópia do
jogo para Android, no seu próprio computador.

**Totalmente vibe-coded.** Todo o código deste repositório (o motor, o construtor e as ferramentas) foi escrito por um assistente de programação com IA (Claude), sob a direção e os testes do mantenedor.

## Conteúdo

- [Recursos](#recursos)
- [O que você precisa](#o-que-você-precisa)
- [O construtor](#o-construtor)
  - [Download](#download)
  - [Gerar pela janela](#gerar-pela-janela)
  - [Gerar pela linha de comando](#gerar-pela-linha-de-comando)
  - [Todas as opções](#todas-as-opções)
  - [O que o construtor faz](#o-que-o-construtor-faz)
  - [Problemas](#problemas)
- [Instalação no PSP](#instalação-no-psp)
- [Controles](#controles)
- [Jogos salvos e configurações](#jogos-salvos-e-configurações)
- [Estado](#estado)
- [Compilar a partir do código-fonte](#compilar-a-partir-do-código-fonte)
- [Créditos e fontes](#créditos-e-fontes)
- [Licença](#licença)

## Recursos

- **A história:** todas as fases da sua versão para Android (550 na 1.15.1,
  300 na 1.2.28) com estrelas, pontos, suas recompensas e os revives.
- **O arcade infinito** com suas armadilhas, monstros, power-ups, zonas e os
  portões de início.
- **Máscaras, a loja e as melhorias de power-ups**, a roleta do baú, missões e
  níveis de experiência, com os preços e os tempos lidos da sua cópia do jogo.
- **Dez idiomas:** inglês, russo, alemão, espanhol, francês, italiano,
  português, japonês, coreano e chinês tradicional.
- **Progresso salvo** no memory stick, **60 fps** por padrão (30 fps nas
  configurações).
- Roda em todos os modelos de PSP, inclusive o PSP-1000 (32 MB), e no PPSSPP.

## Versões do jogo testadas

O port foi feito e testado exatamente com estas versões Android. **Use exatamente estas**: o construtor recusa as outras.

| Jogo | Versão | Pacote |
|---|---|---|
| Tomb of the Mask | **1.15.1** (recomendada) | `com.playgendary.tom` |
| Tomb of the Mask | **1.2.28** | `com.happymagenta.fromcore` |
| Tomb of the Mask: Color | **1.10.57** | `com.playgendary.tombpaint` |

## O que você precisa

1. **Tomb of the Mask para Android**: o seu próprio arquivo `.apk`, `.xapk`
   ou `.apkm`. O construtor aceita exatamente estas duas versões:

   | Versão | Pacote | Observações |
   |---|---|---|
   | **1.15.1** (recomendada) | `com.playgendary.tom` | 550 fases, 40 máscaras, interruptores de parede |
   | **1.2.28** | `com.happymagenta.fromcore` | 300 fases, 16 máscaras, sem interruptores de parede; recursos que o pacote não tem ficam ocultos |

   Outras versões aparecem no construtor, mas não são usadas (a 1.26.1 e as
   posteriores guardam parte dos dados em um servidor).
2. **O construtor** para o seu computador, nas
   [releases](https://github.com/entitybtw/totm-psp/releases/latest).
3. Um PSP com custom firmware, ou o emulador PPSSPP.

Nada mais: sem chaves, sem arquivos de projeto extras, sem conexão com a
internet durante a geração.

## O construtor

O construtor é um conversor. Ele lê as fases, a arte, os sons, as fontes, os
textos e os dados de balanceamento do seu pacote e os empacota, junto com o
motor para PSP, em um único `EBOOT.PBP`. O mesmo programa tem uma janela e uma
linha de comando.

### Download

| Arquivo | Sistema |
|---|---|
| `totm-builder.exe` | Windows 10/11, 64-bit |
| `totm-builder-bin` | Linux x86-64 |
| `totm_builder-<version>-py3-none-any.whl` | qualquer sistema com Python 3.10+ (`pip install`) |

Cada build é um único arquivo, sem nada mais para instalar; no Linux torne-o executável primeiro (`chmod +x`). Sem argumentos abre a janela; com `build` / `scan` funciona no terminal:

```sh
./totm-builder-bin            # GUI
./totm-builder-bin build      # CLI
./totm-builder-bin --help
```

### Gerar pela janela

1. Inicie o construtor (sem argumentos ele abre a janela).
2. Clique em **Find files** (procurar arquivos) e escolha a pasta com o seu
   pacote, ou escolha você mesmo o arquivo do pacote. A janela mostra qual
   jogo e qual versão foram encontrados.
3. Opcional: altere a pasta de saída, o título no menu do PSP, o nome da
   pasta, o ícone (`ICON0`, ajustado a 144×80) ou o fundo (`PIC1`, ajustado a
   480×272).
4. Clique em **BUILD**. As etapas e o seu progresso aparecem na janela; uma
   geração costuma levar menos de um minuto.
5. Clique em **Open folder** para ver o resultado: uma pasta `TombOfTheMask`
   com o `EBOOT.PBP` dentro.

**Ícone e fundo:** com a caixa **Make them from the game logo** marcada (padrão) o construtor pega o logo do seu pacote, coloca sobre preto e cria `ICON0` e `PIC1` com pré-visualização. Suas próprias imagens os substituem.

### Gerar pela linha de comando

Coloque o seu pacote em uma pasta e execute, nessa pasta:

```sh
totm-builder build
```

ou indique o arquivo e a pasta de saída:

```sh
totm-builder build --apk ~/Downloads/com.playgendary.tom_1.15.1.apk -o ~/psp
```

Mais exemplos:

```sh
totm-builder scan ~/Downloads                 # listar os arquivos do jogo em uma pasta
totm-builder build --dir ~/Downloads          # procurar o pacote ali
totm-builder build --title "TotM" --icon my_icon.png
totm-builder build --no-input -q              # para scripts: nunca perguntar, mostrar só o resultado
totm-builder gui                              # abrir a janela
```

Quando uma pasta tem mais de um pacote utilizável, o construtor pergunta qual
usar (com `--no-input`, ele falha em vez disso).

### Todas as opções

`totm-builder build`:

| Opção | Significado | Padrão |
|---|---|---|
| `--apk FILE` | o pacote (`.apk` / `.xapk` / `.apkm`) | procurado em `--dir` |
| `--dir DIR` | onde procurar o pacote | a pasta atual |
| `-o`, `--out DIR` | pasta de saída | a pasta atual |
| `--game totm\|color` | qual jogo gerar | o jogo do pacote |
| `--title TEXT` | título no menu do PSP | `Tomb Of The Mask` |
| `--folder NAME` | nome da pasta em `PSP/GAME` | `TombOfTheMask` |
| `--icon IMAGE` | imagem `ICON0`, ajustada a 144×80 | o logo do jogo |
| `--background IMAGE` | imagem `PIC1`, ajustada a 480×272 | nenhuma |
| `--engine EBOOT` | usar outro motor `EBOOT.PBP` | o motor incluído |
| `--data-file` | gravar também os dados em um `TOTM.DAT` separado (testes no emulador) | desligado |
| `-v`, `--verbose` | mostrar cada etapa da extração | desligado |
| `-q`, `--quiet` | mostrar só os erros e o caminho do resultado | desligado |
| `--no-input` | nunca perguntar; falhar se nenhum pacote for encontrado | desligado |

Outros comandos: `totm-builder scan [DIR]`, `totm-builder gui`,
`totm-builder --version`, `totm-builder build --help`.

### O que o construtor faz

1. **Verifica o pacote**: jogo, versão e se ele está completo.
2. **Fases**: as fases da história e as seções do arcade.
3. **Sons e música**: decodifica os bancos de som do jogo e os reamostra para
   o PSP.
4. **Arte, fontes e textos**: sprites, atlas de tiles e as fontes de glifos
   dos dez idiomas, convertidos em texturas do PSP com paletas.
5. **Balanceamento**: preços, power-ups, experiência, missões e máscaras,
   lidos do código e dos dados do jogo. Recursos que a sua versão não tem são
   desligados.
6. **Empacotamento**: um único arquivo de dados dentro do `EBOOT.PBP`, com o
   ícone e o título.

Tudo acontece em uma pasta temporária que é apagada depois; só o `EBOOT.PBP`
pronto permanece. O resultado é para o seu próprio PSP: não o compartilhe, ele
contém os arquivos do jogo.

### Problemas

- **"No game file found"** (nenhum arquivo do jogo encontrado): aponte
  `--dir` ou `--apk` para o arquivo, ou use **Find files** na janela. Pacotes
  divididos precisam ser o `.xapk` / `.apkm` inteiro, não uma das partes
  `.apk` de dentro dele.
- **A versão aparece na lista, mas não é usada**: só a 1.15.1 e a 1.2.28 são
  suportadas (veja acima).
- **Uma geração falha**: execute de novo com `-v` e abra uma issue com a
  saída.

## Instalação no PSP

Copie a pasta `TombOfTheMask` (com o `EBOOT.PBP` dentro) para `PSP/GAME/` no
memory stick e inicie pelo menu Jogo. No PPSSPP, abra esse `EBOOT.PBP`.

## Controles

| Botão | Ação |
|---|---|
| Direcional | Mover; nos menus, passar de um botão para outro |
| X | Pressionar; pressione X duas vezes em uma fase para ativar um escudo |
| O | Voltar; em uma fase, pausar |
| START | Pausar |
| L / R | Abas dos menus |
| TRIÂNGULO | Baú |
| Analógico | Cursor |

## Jogos salvos e configurações

O progresso, as moedas, as máscaras e as configurações são salvos no memory
stick como um save normal de PSP. **Settings** (configurações) tem: carregar,
salvar e zerar o progresso; música; efeitos sonoros; 60 fps (desligado = 30
fps); créditos; o idioma (inglês no início; o botão alterna entre os dez
idiomas).

## Estado

**Concluído.** Todas as telas, modos e mecânicas do jogo original foram
portados; as 550 fases da história são concluídas por um teste automático de
rotas, e o jogo foi jogado do começo ao fim no PPSSPP e em um PSP-1000 real.
Alguns detalhes são diferentes de propósito por causa da tela do PSP (por
exemplo, a água na tela de título). Bugs e ideias são bem-vindos no
[rastreador de issues](https://github.com/entitybtw/totm-psp/issues).

**Tomb of the Mask: Color** foi portado como um motor separado no mesmo repositório: níveis, pintura, paletas, máscaras, reviver, menus e configurações rodam a partir da sua cópia do Color 1.10.57. Detalhes: [docs/COLOR.md](docs/COLOR.md).

## Compilar a partir do código-fonte

Você precisa da toolchain [pspdev](https://github.com/pspdev/pspdev), de um
compilador C, de Python 3.10+ e, para os testes no PSP, do PPSSPP.

```sh
python3 -m venv .venv && .venv/bin/pip install -e builder
make engine                  # só o motor: build/engine/EBOOT.PBP (sem dados do jogo)
make game APK=<package>      # o jogo completo pelo construtor
make test                    # testes no host (regras, fases, economia, construtor)
make test-psp                # teste de inicialização no PPSSPP headless
```

`APK` é procurado primeiro em `~/totm-assets` (altere com `ASSETS_DIR`).
Para gerar os pacotes independentes do construtor: `builder/packaging/build.sh`.

Documentação para desenvolvedores: [docs/README.md](docs/README.md)
(estrutura e arquitetura), [docs/BUILDER.md](docs/BUILDER.md) (o construtor
em detalhes), [docs/TESTING.md](docs/TESTING.md) (cada teste e o que ele
comprova).

## Créditos e fontes

### Jogo e referências

- **[Tomb of the Mask](https://play.google.com/store/apps/details?id=com.playgendary.tom)** da Playgendary: o jogo original. As fases, a arte, as fontes, a música, os sons e os textos dele são lidos da sua cópia da versão para Android.
- **[Tomb of the Mask](https://scratch.mit.edu/projects/996379166)**, o projeto de **JloAu** ([TurboWarp](https://turbowarp.org/996379166)): o comportamento, os menus e o fluxo da história que este port seguiu no início.
- **[NumPlay](https://github.com/Mason363/NumPlay)** de **Mason363** (GPL-3.0): as regras das fases e do arcade em `src/arcade/`.
- **[Tomb of the Mask no Funox](https://funox.com/en/game/tomb-of-the-mask)** (a versão Unity WebGL): uma referência para os layouts, popups, a loja, a roleta do baú e as transições.
- **[Tomb of the Mask: Color no pg.io](https://pg.io/game/totm2)**: a referência para o port de Color.

### Motor (PSP)

- **[pspdev / PSPSDK](https://github.com/pspdev/pspdev)**: a toolchain, as bibliotecas do SDK (`sceGu`, áudio, controles, energia, RTC) e o empacotamento do EBOOT.
- **[stb_vorbis](https://github.com/nothings/stb)** de Sean Barrett (domínio público / MIT): o decodificador de música, incluído como `tools/vendor/stb_vorbis.c`.

### Construtor

- **[UnityPy](https://github.com/K0lb3/UnityPy)** de K0lb3: lê os assets Unity do pacote Android.
- **[fmod_toolkit](https://github.com/K0lb3/fmod_toolkit)** de K0lb3, com a biblioteca FMOD: decodifica os bancos de som FSB5 do jogo.
- **[Pillow](https://python-pillow.org)**, **[NumPy](https://numpy.org)**: processamento de imagens e amostras.
- **[python-soundfile](https://github.com/bastibe/python-soundfile)** (libsndfile) e **[python-soxr](https://github.com/dofuuz/python-soxr)** (libsoxr): codificação Vorbis e reamostragem do áudio.
- **[Rich](https://github.com/Textualize/rich)**: a saída na linha de comando.
- **[PySide6 / Qt for Python](https://doc.qt.io/qtforpython-6/)**: a janela do construtor.
- **[PyInstaller](https://pyinstaller.org)**: os pacotes independentes do construtor.

### Pesquisa e testes

- **[PPSSPP](https://www.ppsspp.org)**: o emulador usado no desenvolvimento e no teste de inicialização headless (`make test-psp`).

## Licença

[GNU GPL v3.0](./LICENSE): as regras do arcade vêm de código GPL-3.0, então o
port como um todo é GPL-3.0. Os arquivos do próprio jogo não estão cobertos e
não são distribuídos aqui.

Tomb of the Mask e Tomb of the Mask: Color são marcas de seus respectivos
donos e aqui são usadas apenas para nomear os jogos com que este port
funciona. Titulares de direitos com alguma questão: por favor
[abram uma issue](https://github.com/entitybtw/totm-psp/issues).
