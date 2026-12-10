<div align="center">

# The Legend of Zelda: Ocarina of Time 3D no AYN Thor

**Nativo no AYN Thor, com as duas telas. Sem emulador.**

[English](README.md) · **Português**

<img src="docs/images/hero.jpg" alt="O jogo no Thor: a casa do Link em 16:9 em cima, mapa e itens na tela de baixo" width="70%">

</div>

## Índice

- [Download](#download)
- [O que é melhor que um emulador](#o-que-é-melhor-que-um-emulador)
- [Modelos do AYN Thor](#modelos-do-ayn-thor)
- [Como instalar](#como-instalar)
- [Controles](#controles)
- [Créditos e licença](#créditos-e-licença)

## Download

| Onde | Conversor | O que faz |
|:--|:--|:--|
| **AYN Thor** (Android) | [Ocarina3D-Converter-Android.apk](https://github.com/aynthor-recomps/ocarina-3d/releases/latest/download/Ocarina3D-Converter-Android.apk) | O jogo, instalado no próprio Thor |
| **Mac** (Apple silicon, macOS 13+) | [Ocarina3D-Converter-macOS.zip](https://github.com/aynthor-recomps/ocarina-3d/releases/latest/download/Ocarina3D-Converter-macOS.zip) | O jogo **para jogar no Mac**, ou o `.apk` para o Thor |
| **Windows** 10 ou 11 (64 bits) | [Ocarina3D-Converter-Windows.zip](https://github.com/aynthor-recomps/ocarina-3d/releases/latest/download/Ocarina3D-Converter-Windows.zip) | O `.apk` para o Thor (jogar no Windows: em breve) |

Você precisa da sua própria cópia do jogo, **versão europeia** (`.3ds`, `.cci`, `.cxi` ou `.cia`). O conversor faz o jogo a partir dela, no seu próprio aparelho. **Nenhum arquivo do jogo vem incluído.**

## O que é melhor que um emulador

- 🎮 **Código nativo**: o jogo de 3DS traduzido para ARM ([3dsrecomp](https://github.com/nathsou/3dsrecomp)).
- 🖥️ **16:9 na tela de cima**: a câmera mostra mais do mundo em vez de esticar; até 4× a resolução do 3DS, com bordas nítidas.
- 📱 **A tela de baixo na resolução do Thor**, com nitidez, e um painel de **Opções** no visual do jogo.
- 🔘 **Botões do Thor no lugar do toque**: itens I e II, visão em primeira pessoa e a Ocarina, sem tocar na tela.
- 🚀 **Turnip** (driver aberto da Adreno) embutido, usado quando o driver do sistema não tem algo que o jogo precisa.
- ⚙️ **Opções**: qualidade gráfica, bordas suaves, tela de cima 16:9 ou original, nitidez, câmera no analógico direito, volume, FPS.
- ⏩ **Hacks**: velocidade do jogo 1×, 1,5×, 2×, 2,5× ou 3× (o Thor aguenta 3×), e **START pula as cenas da história** (a cena corre até o fim em poucos segundos, sem imagem nem som, então nada que ela dá ou marca se perde). No idioma do jogo (inglês, francês, alemão, italiano, espanhol, português).

## Modelos do AYN Thor

| Modelo | Chip | RAM | Situação |
|:--|:--|:--|:--|
| **Thor Max** / **Pro** / **Thor** | Snapdragon 8 Gen 2 | 16 / 12 / 8 GB | 🟢 Testado num Thor Pro: 30 fps (a taxa do próprio jogo) em 4×, GPU abaixo de 20% de uso |
| **Thor Lite** | Snapdragon 865 | 8 GB | 🟡 Começa em 3× a resolução em vez de 4×; ainda não testado num |

O jogo escolhe a resolução sozinho (**Qualidade gráfica: Automática**) e a reduz se uma cena ficar lenta.

## Como instalar

**No Thor:** instale o conversor para Android, abra, escolha sua cópia do jogo e toque em **Convert and install** (alguns minutos; precisa de uns 2 GB livres enquanto trabalha).

**No computador:**

1. Abra o conversor e escolha o que fazer: **Install on this Mac** ou **Make an .apk**.
2. Escolha sua cópia do jogo e clique em **Convert** (alguns minutos).
3. No Mac o jogo fica em Aplicativos. O `.apk` (cerca de 500 MB, o jogo vai dentro): copie para o Thor e abra lá para instalar.

Uma cópia criptografada precisa também do `boot9.bin` do seu próprio 3DS, ao lado do arquivo do jogo (ou na pasta `sysdata` do Azahar ou do Citra).

## Controles

| Thor | No jogo |
|:--|:--|
| L2 / R2 | Itens **I** e **II** |
| L3 | Visão em primeira pessoa (**VIEW**) |
| R3 | A **Ocarina** |
| Select | **Opções** (direcional para mover, A para mudar, B para fechar, L1/R1 para **Hacks**) |
| Start, durante uma cena da história | Pula a cena (dá para desligar nos Hacks) |
| Analógico direito | Câmera (dá para desligar nas Opções) |

## Créditos e licença

Feito com o [3dsrecomp](https://github.com/nathsou/3dsrecomp) de [nathsou](https://github.com/nathsou), que recompila o jogo; este port acrescenta a parte do Thor ([patches/](patches), [thor/](thor), [android/](android), [converter/](converter)). Também [Mesa](https://mesa3d.org) (Turnip), [libadrenotools](https://github.com/bylaws/libadrenotools), [SDL](https://libsdl.org) e todos em [THIRD_PARTY.md](THIRD_PARTY.md).

Licença: [EUPL-1.2](LICENSE). Para compilar: [docs/BUILD.md](docs/BUILD.md).

The Legend of Zelda pertence à Nintendo. Parte do [AYN Thor Dual-Screen Games](https://github.com/aynthor-recomps/aynthor-dualscreen-recomps). Sem afiliação com a Nintendo nem com a AYN.
