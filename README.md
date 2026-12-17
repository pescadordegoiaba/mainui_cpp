# mainui_cpp

Main Menu UI for Xash3D FWGS engine, built entirely in C++.

## Alteracoes Do Fork Por Data

### 2026-12-17

#### Options > Controls

- `menus/MenuImGui.cpp`: o clique em Tecla ou Alternativa abre o popup "Selecione a tecla". A tecla seguinte grava so aquela coluna, inclusive a rodinha (`MWHEELUP` / `MWHEELDOWN`). Esc cancela e nao fecha o menu.
- Um comando que ja mostra duas teclas nao ganha uma terceira: so as duas colunas aparecem na lista.
- Nomes de tecla saem sem codigo de cor `^`. Seta, scroll e mouse aparecem por extenso.

#### Options > Hud Settings abria Controls

- Os botoes antigos do menu continuam desenhados embaixo da lista, em `y = 230 + n*50`. O clique numa linha de baixo tambem soltava o botao de Controls.
- Com o menu ImGui na tela, o mouse e a rodinha nao vao mais para esses botoes. A rodinha rola a lista.

#### Options > Crosshair

- `menus/Configuration.cpp`: a entrada Crosshair abre a pagina que ja existia.
- `menus/Crosshair.cpp`: mira classica (tamanho, cor, translucida, dinamica) e mira avancada (cor, gap, tamanho, espessura, ponto, formato em T). A cor grava na hora, para o preview nao ficar na cor antiga.
- O preview do motor nao e desenhado pelo ImGui. O retangulo e reservado primeiro e a mira e pintada dentro dele, lendo o valor atual do controle.

### 2026-12-13 e anteriores

O historico anterior deste fork esta nos commits da branch `hud-settings`.

## Sobre o projeto

Key features:
* Custom font renderer with multiple backends based on FreeType, stb_truetype and GDI on Windows
* Unicode and l10n support
* Completely self-contained, just clone this repo (with --recursive) and add to your mod
* Complex widget containers system, ability to put widget into containers into container
* Window system as a continuation of containers system
* Client-side menus (needs to be documented)

### Including mainui_cpp in your mod

1. Clone this repo: `git clone --recursive https://github.com/FWGS/mainui_cpp` to your mod source code tree.
2. If you use:
* CMake: invoke `add_subdirectory(mainui_cpp)` in your CMakeLists.txt file
* Waf/WAiFu: invoke `ctx.add_subdirectory('mainui_cpp')` in your wscript file
* Visual Studio: if you want to build it from your mod tree, include `vs2022/mainui_cpp.vcxproj` to your mod solution, or use `vs2022/mainui_cpp.sln`.
3. Place your built `menu.dll`/`libmenu.so` ALONGSIDE your `client.dll`/`client.so`.
4. Check that everything is working and happy hacking!

If you have any troubles setting this up, create an issue in https://github.com/FWGS/mainui_cpp/issues.

### Notes and restrictions

* mainui_cpp doesn't supports original Xash3D anymore. If it's possible, you can switch to Xash3D FWGS, otherwise you're on your own. I will accept patches to enable other Xash3D forks, but I won't support them on my own.

