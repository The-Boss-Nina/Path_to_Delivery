# Como foram criados os instaladores do Path to Delivery

Este documento registra, passo a passo, como os instaladores de Linux (`.deb`) e
Windows (`.exe`) do jogo foram gerados **a partir de uma máquina Linux**, sem precisar
de uma máquina Windows nem de um segundo computador Linux para compilar. A ideia é
servir de material de estudo sobre empacotamento e distribuição de software nativo.

---

## 1. Ponto de partida

O jogo é compilado com `g++` e depende de quatro bibliotecas SDL2 (`SDL2`,
`SDL2_image`, `SDL2_mixer`, `SDL2_ttf`), como definido no [`Makefile`](../Makefile).
O binário resultante (`Game`) é um executável **dinamicamente linkado**: ele não
funciona sozinho em outra máquina, precisa que essas bibliotecas estejam instaladas
lá também. É exatamente esse problema que um instalador resolve — ele garante que as
dependências existam (ou já vêm embutidas) e coloca os arquivos no lugar certo.

Duas rotas foram usadas, uma para cada sistema operacional:

| SO | Formato | Estratégia |
|---|---|---|
| Linux | `.deb` | compilar nativamente + declarar dependências do sistema |
| Windows | `.exe` (instalador NSIS) | *cross-compilar* com MinGW + embutir as DLLs |

---

## 2. Instalador Linux (`.deb`)

### 2.1. Por que `.deb` e não só um `.zip`

Um pacote `.deb` é a forma "nativa" de distribuir software em distros baseadas em
Debian/Ubuntu. Vantagens sobre simplesmente zipar o binário:

- o gerenciador de pacotes (`apt`/`dpkg`) resolve e instala as dependências sozinho;
- fica registrado em `dpkg -l`, então dá pra desinstalar de forma limpa (`apt remove`);
- integra com o menu de aplicativos do desktop via arquivo `.desktop`.

### 2.2. Estrutura de um pacote `.deb`

Um `.deb` nada mais é do que uma árvore de diretórios que será copiada para `/` no
sistema de destino, mais uma pasta especial `DEBIAN/` com metadados (que **não** é
instalada — é só controle interno do `dpkg`). Foi montada assim:

```
packaging/linux/path-to-delivery/
├── DEBIAN/
│   └── control                        # metadados do pacote (nome, versão, dependências)
├── opt/path-to-delivery/
│   ├── Game                           # binário
│   └── recursos/                      # imagens, sons, fontes, mapas
├── usr/bin/
│   └── path-to-delivery               # script "launcher"
└── usr/share/applications/
    └── path-to-delivery.desktop       # entrada no menu de aplicativos
```

**Por que `/opt/`?** É a convenção do FHS (*Filesystem Hierarchy Standard*) para
software autocontido de terceiros que não é dividido/fatiado entre `/usr/bin`,
`/usr/lib`, `/usr/share` etc. Como o jogo lê seus assets com caminho relativo
(`recursos/img/...`, veja [`src/Delivery.cpp`](../src/Delivery.cpp)), é mais simples
manter o executável e a pasta `recursos/` juntos num único diretório do que espalhar
os assets pelo sistema.

**Por que existe o script em `/usr/bin/`?** Porque `/opt/path-to-delivery/Game`
não está no `PATH` do usuário. O script é só isso:

```sh
#!/bin/sh
cd /opt/path-to-delivery || exit 1
exec ./Game "$@"
```

Ele entra na pasta certa (necessário por causa dos caminhos relativos dos assets) e
troca o processo do shell pelo do jogo com `exec` (evita deixar um processo de shell
"pendurado" por baixo).

**O arquivo `.desktop`** é o que faz o jogo aparecer no menu de aplicativos do
ambiente gráfico (GNOME, KDE, etc.), com nome, ícone e categoria:

```ini
[Desktop Entry]
Type=Application
Name=Path to Delivery
Exec=/usr/bin/path-to-delivery
Icon=/opt/path-to-delivery/recursos/img/mustang_final.png
Terminal=false
Categories=Game;
```

### 2.3. O arquivo `DEBIAN/control`

É o "manifesto" do pacote — nome, versão, arquitetura e, principalmente, as
**dependências**:

```
Package: path-to-delivery
Version: 1.0.0
Section: games
Priority: optional
Architecture: amd64
Depends: libsdl2-2.0-0 (>= 2.26.0), libsdl2-image-2.0-0 (>= 2.6.0), libsdl2-mixer-2.0-0 (>= 2.6.0), libsdl2-ttf-2.0-0 (>= 2.20.0)
Maintainer: Bruno Seiji Kishibe <brunokishibe@hotmail.com>
Description: Path to Delivery
 ...
```

As versões mínimas em `Depends` foram obtidas rodando `dpkg -l | grep libsdl2` na
máquina de build — ou seja, "pelo menos a versão que eu usei para compilar". É assim
que o `apt` sabe que precisa instalar/atualizar essas quatro libs antes do jogo.

### 2.4. Construindo o pacote

```bash
# 1) compila normalmente
make clean && make

# 2) copia o binário (já stripado, sem símbolos de debug, pra ficar menor)
strip Game
cp Game packaging/linux/path-to-delivery/opt/path-to-delivery/

# 3) empacota — fakeroot simula permissões de root (dono root:root)
#    sem precisar rodar o comando inteiro como root de verdade
fakeroot dpkg-deb --root-owner-group --build \
  packaging/linux/path-to-delivery \
  path-to-delivery_1.0.0_amd64.deb
```

`dpkg-deb --build` empacota a árvore de diretórios + `DEBIAN/control` num único
arquivo `.deb` (que internamente é um `ar` contendo `control.tar` e `data.tar`).
`fakeroot` é necessário porque dentro de um pacote `.deb` os arquivos precisam
"pertencer" ao usuário `root`, mas não faz sentido (nem é seguro) rodar todo o
processo de build como root de verdade.

### 2.5. Validando sem instalar

Dá pra inspecionar um `.deb` sem instalá-lo:

```bash
dpkg-deb --info path-to-delivery_1.0.0_amd64.deb      # metadados
dpkg-deb --contents path-to-delivery_1.0.0_amd64.deb  # lista de arquivos + permissões
```

Instalação de fato (na máquina de destino): `sudo apt install ./path-to-delivery_1.0.0_amd64.deb`.

---

## 3. Instalador Windows (`.exe`)

Essa parte é mais interessante porque **tudo foi feito a partir do Linux**, sem
precisar de uma máquina Windows.

### 3.1. Cross-compilação com MinGW-w64

"Cross-compilar" é gerar um executável para uma plataforma diferente da que está
rodando o compilador. O pacote `g++-mingw-w64-x86-64` instala um `g++` que roda em
Linux mas gera código para Windows 64-bit:

```bash
sudo apt install g++-mingw-w64-x86-64 binutils-mingw-w64-x86-64
```

Isso dá acesso ao binário `x86_64-w64-mingw32-g++`, que se comporta como um `g++`
normal, mas usa o *runtime* do Windows (gera `.exe`/`.dll` em vez de ELF).

### 3.2. Onde entram os headers/libs do SDL2 para Windows

O compilador cruzado sozinho não tem os headers (`SDL.h` etc.) nem as bibliotecas
`.a`/`.dll` do SDL2 para Windows — essas vêm de fora. O projeto `libsdl-org` publica,
para cada release, um pacote "**-devel-\*-mingw.tar.gz**" pronto para isso. Foram
baixados (usando a API do GitHub pra achar a última versão 2.x de cada lib, já que a
"latest" de cada repositório hoje em dia é SDL3, que tem API incompatível):

```bash
curl -sLO https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-devel-2.32.10-mingw.tar.gz
curl -sLO https://github.com/libsdl-org/SDL_image/releases/download/release-2.8.12/SDL2_image-devel-2.8.12-mingw.tar.gz
curl -sLO https://github.com/libsdl-org/SDL_mixer/releases/download/release-2.8.2/SDL2_mixer-devel-2.8.2-mingw.tar.gz
curl -sLO https://github.com/libsdl-org/SDL_ttf/releases/download/release-2.24.0/SDL2_ttf-devel-2.24.0-mingw.tar.gz
```

Cada tarball, depois de extraído, tem uma pasta `x86_64-w64-mingw32/` com:

- `include/SDL2/*.h` — headers;
- `lib/libSDL2.a`, `libSDL2main.a`, `libSDL2.dll.a` — bibliotecas para linkar;
- `bin/SDL2.dll` — a DLL de runtime, que precisa ser distribuída junto do `.exe`.

### 3.3. O comando de compilação

```bash
x86_64-w64-mingw32-g++ -O2 -Wall \
  -I./include -I<mingw>/SDL2-.../include/SDL2 -I<mingw>/SDL2_image-.../include/SDL2 ... \
  src/*.cpp \
  -L<mingw>/SDL2-.../lib -L<mingw>/SDL2_image-.../lib ... \
  -lmingw32 -lSDL2main -lSDL2 -lSDL2_image -lSDL2_mixer -lSDL2_ttf \
  -static-libgcc -static-libstdc++ \
  -mwindows \
  -o Game.exe
```

Pontos que valem a pena entender:

- **`-lmingw32 -lSDL2main -lSDL2` nessa ordem**: no Windows, o ponto de entrada "de
  verdade" de um programa gráfico é `WinMain`, não `main`. O SDL2 contorna isso: o
  header `SDL_main.h` redefine `main` para `SDL_main`, e `libSDL2main.a` fornece o
  `WinMain` real, que chama esse `SDL_main`. Sem isso, o link falha ou o programa não
  inicia corretamente. (No Linux isso não é necessário — por isso o `Makefile`
  original não tem `-lSDL2main`.)
- **`-mwindows`**: diz ao linker para gerar um executável do subsistema *GUI* do
  Windows em vez do subsistema *console*. Sem essa flag, uma janela de terminal preta
  abriria atrás do jogo.
- **`-static-libgcc -static-libstdc++`**: embute o runtime do C++ (libstdc++,
  libgcc) *dentro* do `.exe`, em vez de depender de `libstdc++-6.dll` /
  `libgcc_s_seh-1.dll` soltas do lado. Menos DLLs pra distribuir, menos chance de
  "faltou uma DLL" na máquina do usuário.
- O SDL2 em si (`SDL2.dll`, `SDL2_image.dll`, etc.) **não** foi linkado estaticamente
  — ficou como `.dll` mesmo, e essas 4 DLLs foram copiadas para a pasta de saída
  junto do `.exe`.

### 3.4. Conferindo as dependências do `.exe` gerado

Depois de compilar, dá pra listar de quais DLLs o executável depende com o
`objdump` do próprio toolchain mingw:

```bash
x86_64-w64-mingw32-objdump -p Game.exe | grep -i '\.dll$'
```

O resultado mostrou só `KERNEL32.dll`, `msvcrt.dll`, `SHELL32.dll` (que já vêm com
qualquer Windows) e as 4 DLLs do SDL2 — confirmando que o `-static-libgcc
-static-libstdc++` funcionou e que não sobrou nenhuma dependência "escondida".

### 3.5. Empacotando com NSIS

Com o `Game.exe` + as 4 DLLs + a pasta `recursos/` prontos, faltava um instalador de
verdade (que cria atalhos, entrada em "Adicionar/Remover programas", desinstalador).
O [NSIS](https://nsis.sourceforge.io/) (`Nullsoft Scriptable Install System`) foi
escolhido porque:

- gera um `.exe` que roda em qualquer Windows sem depender de nada extra;
- o compilador dele (`makensis`) **roda nativamente em Linux** — não precisa de Wine
  nem de uma máquina Windows para gerar o instalador.

O script (ver [`packaging/windows/installer.nsi`](../packaging/windows/installer.nsi))
define, em linguagem própria do NSIS:

- `OutFile` — nome do instalador gerado;
- `InstallDir` — pasta padrão de instalação (`Program Files`);
- uma seção `Section "Install"` que copia os arquivos (`File ...`) e cria os atalhos
  (`CreateShortcut`) no Menu Iniciar e na Área de Trabalho;
- chaves de registro em `Software\Microsoft\Windows\CurrentVersion\Uninstall\...`,
  que são o que faz o programa aparecer em "Adicionar ou remover programas";
- uma seção `Section "Uninstall"` espelhada, que desfaz tudo isso.

Build:

```bash
makensis packaging/windows/installer.nsi
```

Isso gera `dist/PathToDelivery-Setup.exe`.

### 3.6. Limitação importante

Como não havia Wine disponível nesta máquina, não foi possível **executar** o
`Game.exe`/instalador gerado para testar de verdade — só validar que é um executável
PE (Windows) válido (`file Game.exe`) e que a compilação/link não teve erros. Antes
de distribuir para alguém, vale rodar o instalador numa máquina Windows real (ou numa
VM) pelo menos uma vez.

---

## 4. Indo além: o que diferencia isso de um instalador "profissional"

O que foi feito aqui já é um instalador funcional de verdade, mas alguns pontos
separam isso de um pipeline de distribuição de nível produção:

- **Assinatura de código (code signing).** No Windows, um `.exe` não assinado
  dispara o aviso do SmartScreen ("Windows protegeu o computador"). Assinar exige um
  certificado de *Authenticode* (pago, de uma CA). No Linux, o equivalente é assinar
  o pacote/repositório APT com GPG.
- **CI/CD automatizado.** O ideal é ter isso rodando automaticamente a cada tag de
  release (ex: GitHub Actions com um job Linux gerando o `.deb` e um job Windows
  nativo — ou o mesmo cross-compile — gerando o `.exe`), em vez de rodar os comandos
  manualmente.
- **Testes de instalação automatizados.** Instalar o `.deb` dentro de um container
  Docker limpo, ou o `.exe` numa VM/Wine, como parte do CI, para garantir que o
  pacote realmente instala do zero.
- **Ícone e branding customizados.** O `.desktop` e o instalador NSIS aqui usam um
  PNG do jogo; um instalador "de prateleira" normalmente tem um `.ico` dedicado
  (Windows) e um `.desktop` com ícone em vários tamanhos (Linux).
- **Formatos alternativos mais modernos no Linux**: `AppImage` (um único arquivo
  portátil, sem instalação), `Flatpak` ou `Snap` (sandboxed, com runtime próprio) —
  cada um com trade-offs diferentes de `.deb`.
- **Alternativas ao NSIS no Windows**: `Inno Setup` (script mais legível, muito
  popular) e `WiX Toolset` (gera `.msi`, o formato "oficial" da Microsoft, melhor
  integração com políticas corporativas). O NSIS foi escolhido aqui principalmente
  por rodar nativamente em Linux sem precisar de Wine.
- **Checksums e notas de release.** Publicar um `SHA256SUMS` junto dos instaladores
  para quem baixar poder conferir integridade, e um changelog por versão.
- **Versionamento semântico consistente** entre o `Version:` do `DEBIAN/control`, o
  `${VERSION}` do script NSIS e as tags do git, para não ter pacotes com "versão"
  desalinhada do código que geraram.

---

## 5. Referência rápida (cheat sheet)

```bash
# Linux — build + empacotar
make clean && make
strip Game
fakeroot dpkg-deb --root-owner-group --build packaging/linux/path-to-delivery \
  dist/path-to-delivery_1.0.0_amd64.deb

# Windows — cross-compile + empacotar
sudo apt install g++-mingw-w64-x86-64 binutils-mingw-w64-x86-64 nsis
x86_64-w64-mingw32-g++ -O2 -Wall -I./include -I<sdl-mingw>/include/SDL2 \
  src/*.cpp -L<sdl-mingw>/lib \
  -lmingw32 -lSDL2main -lSDL2 -lSDL2_image -lSDL2_mixer -lSDL2_ttf \
  -static-libgcc -static-libstdc++ -mwindows -o build/win64/Game.exe
makensis packaging/windows/installer.nsi
```
