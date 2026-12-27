# GTA: Vice City Stories para Xbox 360

*[Read in English](README.md)*

Port nativo do jogo de PSP para o Xbox 360, rodando no console sem emulador. O programa do jogo é traduzido para C, compilado para o 360 e ligado a uma camada nova, que faz o papel do PSP e acrescenta o resto: menus, tela dividida, multijogador, online, iluminação e mais.

**Port por BOXXY**

> **Nenhum arquivo do jogo está incluído.** Você precisa da sua própria cópia. Este repositório tem só o código do port.

![Dirigindo por Ocean Beach](docs/city.jpg)

## O que tem

**Gráficos**
- 720p, com 60 fps como alvo jogando sozinho
- Texturas em HD, ruas molhadas com reflexo, gotas de chuva na tela
- Luzes novas nos veículos e sombras de verdade
- Cidade visível de mais longe e campo de visão ajustável

**Campanha em dois**
- A história inteira em tela dividida; o segundo jogador entra e sai quando quiser

**Multijogador em tela dividida**
- 11 modos: Passeio Livre, Mata-mata, Gun Game, Pega a Bandeira, Corrida, Disputa da Van, Dono do Tanque, O Alvo, Polícia e Ladrão, Caos e Sobrevivência
- 160 personagens e 109 veículos

**Online e System Link**
- Até 6 consoles, com os 10 modos originais do PSP
- O online liga os consoles direto, com um código de sala: sem servidor, sem PC e sem conta
- O código da sala contém o endereço de internet de quem criou; passe só para quem você conhece

**E mais**
- Controles modernos, com modelos prontos e troca de cada botão, primeira pessoa e mira melhorada
- Rota pelas ruas no minimapa e no mapa
- Menu de trapaças, salvamento automático, perfis ligados à conta do console
- 10 idiomas: português, inglês, espanhol, francês, alemão, italiano, japonês, russo, filipino e polonês

| Campanha em dois | Corrida |
|---|---|
| ![Campanha em dois](docs/coop.jpg) | ![Corrida](docs/split.jpg) |
| **Luzes novas** | **Trapaças** |
| ![Luzes](docs/rain.jpg) | ![Trapaças](docs/cheats.jpg) |

## O que precisa

- Para jogar: um Xbox 360 com RGH ou JTAG
- Para compilar: Linux, ou WSL no Windows, e a sua cópia do jogo (ULUS10160)

## Como compilar

1. Instale `git`, `cmake` 3.25 ou mais novo, `python3`, `g++` e o que é preciso para compilar o GCC.

2. Baixe o SDK na versão usada aqui e aplique as mudanças do port:
   ```bash
   git clone https://github.com/xenosworks/xsdk.git ~/xsdk
   cd ~/xsdk
   git checkout 9e6de98f6b5d737bce0fecd2864edae94bdd2637
   git apply /caminho/deste/repositorio/sdk/xsdk-changes.patch
   ```

3. Monte o compilador, só na primeira vez. Demora bastante:
   ```bash
   cp /caminho/deste/repositorio/sdk/build_local.sh ~/xsdk/tools/toolchain/
   bash ~/xsdk/tools/toolchain/build_local.sh
   ```
   Depois compile o SDK como diz o README dele.

4. Ponha o `boot.elf` na raiz deste repositório. É o `EBOOT.BIN` descriptografado da sua cópia do jogo.

5. Compile:
   ```bash
   bash build.sh
   ```
   O resultado é `build360/default.xex`.

Se o SDK ou o compilador estiverem em outro lugar: `XSDK=/caminho XSDK_GCC=/caminho bash build.sh`

A compilação gera só o programa. Para rodar, ele também precisa da pasta `game`, com os dados do jogo, que não faz parte deste repositório.

## Como funciona

O `recomp.py` lê o programa do PSP e o reescreve em C, função por função. O `hooks.py` lista as funções que o port troca pelas dele. O código em `rt` responde ao que o jogo pede ao PSP: arquivos, memória, threads, som, saves e rede. O `x360/gx.cpp` transforma os comandos de desenho do PSP nos do 360.

A tela dividida roda uma segunda cópia do código do jogo ao lado da primeira; quem a faz é o `twin.py`.

| Pasta | O que tem |
|---|---|
| `recomp.py`, `emit.py`, `hooks.py` | O tradutor do programa do PSP para C |
| `rt` | O port: menus, saves, som, rota, multijogador, campanha em dois, rede, idiomas |
| `x360` | A parte do Xbox 360: gráficos, shaders, controles, início do programa |
| `ui`, `hdtool`, `tools` | Programas que preparam fontes, artes, mapas e texturas |
| `sdk` | Mudanças no SDK e o script que monta o compilador |

Alguns programas de `ui`, `hdtool` e `tools` têm caminhos fixos no começo. Eles não são necessários para compilar.

## Código de outras pessoas

- `rt/at3`: decodificadores ATRAC3 e ATRAC3+ do FFmpeg, LGPL 2.1 ou posterior
- `rt/film/pl_mpeg.h`: PL_MPEG, de Dominic Szablewski, MIT
- [xsdk](https://github.com/xenosworks/xsdk): MIT, não incluído aqui

## Aviso legal

Projeto de fã, gratuito, sem ligação com a Rockstar Games, Take-Two Interactive, Sony ou Microsoft e sem aprovação delas. Grand Theft Auto e Vice City Stories são marcas da Take-Two Interactive. Todos os direitos do jogo são dos seus donos.
