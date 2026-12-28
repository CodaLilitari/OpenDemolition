# OpenDemolition — Versão nativa em C

**[Jogo online](#como-jogar-online-com-um-amigo)** · [README em inglês](../README.md) · [Guia de instalação](play.md) · [Controles](controls.md)

**[Baixar o APK de teste para Android (ARM64)](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.5.0-android-preview.1/OpenDemolition-android-arm64-debug.apk)** · [Guia de instalação em inglês](https://github.com/CodaLilitari/OpenDemolition/releases/tag/v0.5.0-android-preview.1)

Esta prévia é apenas para jogar offline. Você precisa do Android 9 ou posterior, do OpenGL ES 3.0 e de uma imagem CHD do seu próprio disco de Dreamcast US V1.001 salva no aparelho. Ainda faltam os testes em celulares e tablets.

**Windows e Linux.** Por padrão, a v0.5.0 compila o [jogo em C](native.md). Em **Setup → Enhancements**, você pode selecionar um pacote local de texturas e ativar separadamente as melhorias de imagem, som e vídeo. A [versão recompilada de referência](play.md#recompiled-reference) é gerada à parte.

**[Baixe o OpenDemolition v0.5.0 para Windows ou Linux](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.5.0/OpenDemolition-v0.5.0-source.zip)** · [Versão mais recente](https://github.com/CodaLilitari/OpenDemolition/releases/latest)

Use uma imagem CHD ou GDI do seu próprio disco de **Star Wars: Demolition** para Dreamcast, edição americana **US V1.001**. Extraia o arquivo `OpenDemolition-v0.5.0-source.zip` inteiro em uma pasta nova. O pacote inclui o menu **Online** e o Katana. Os arquivos automáticos **Source code** do GitHub vêm sem o Katana.

**Você usa uma versão entre a v0.2.0 e a v0.4.0?** Salve a partida e feche o jogo. Abra `Setup.pyw` e escolha **Check now → Install & play** para transferir os controles e os arquivos da VMU. Para instalar a v0.5.0 manualmente, extraia o pacote em uma pasta nova, abra o novo `Setup.pyw` e escolha uma pasta vazia em **Player folder**. A pasta antiga mantém o executável anterior.

## O que você precisa instalar

Você precisa de **Python 3.10 ou mais recente com Tk 8.6** e suporte a **OpenGL 3.3**. Algumas imagens CHD também exigem a libFLAC.

- **Windows x64** — Use LLVM Clang com as ferramentas de compilação de C++ do Visual Studio, o Windows SDK e o pacote **VC** da [SDL3](https://github.com/libsdl-org/SDL/releases). Se preferir GCC do MinGW-w64 de 64 bits, baixe o pacote **mingw** da SDL3.
- **Linux** — Instale GCC ou Clang, `pkg-config` e o pacote de desenvolvimento da SDL3. O Tk pode vir em um pacote separado, como `python3-tk`. A v0.3.0 não compilava com o GCC. Se isso aconteceu com você, baixe a v0.5.0 e repita a instalação.

## Primeira vez

1. Abra `OpenDemolition.pyw` no Windows ou execute `python3 OpenDemolition.pyw` no Linux.
2. Em **Disc image**, clique em **Browse** e selecione o arquivo. Mantenha as faixas junto do GDI.
3. Na primeira instalação, aceite a pasta sugerida em **Player folder**.
4. Se o programa pedir a SDL3, abra **Build settings**. Selecione a pasta que contém `include` e `lib` para VC ou `x86_64-w64-mingw32` para MinGW. Clique em **Done**.
5. Ajuste a imagem e clique em **Set up & play**. A compilação local pode levar alguns minutos.

[![Configuração inicial do OpenDemolition no Windows](screenshots/setup.png)](screenshots/setup.png)

**Na primeira partida offline**, escolha **Yes** para criar o [arquivo de progresso na VMU](saves.md) (`saves/A1.bin`). Depois, use o mesmo inicializador e mantenha a imagem no mesmo caminho.

## Como jogar online com um amigo

Todos precisam usar a mesma versão nativa. A v0.5.0 não se conecta a versões anteriores nem à recompilação de referência. Para três ou quatro participantes, ajuste **PLAYERS** em **Host Game** e selecione **MULTI PLAYER GAMES** depois que todos entrarem. Os [testes em tela dividida](online.md#in-game-online-menu) usaram uma única máquina. Ainda falta testar uma partida entre computadores diferentes.

P1 compartilha o endereço em particular. Na mesma rede, usem o IPv4 local de P1. Pela internet, usem o IPv4 público de P1. Nesse caso, talvez P1 precise encaminhar a porta UDP `7845` do roteador para o próprio computador. `127.0.0.1` aponta para a própria máquina.

1. No menu principal, os dois escolhem [**Online**](screenshots/online-main.png), logo abaixo de **Multi Player Games**.
2. **P1** escolhe [**Host Game**](screenshots/online-host.png), mantém as opções como estão e confirma em **Host Game**. O jogo reinicia. A tela pode ficar preta até P2 entrar.
3. **P2** escolhe [**Join Game**](screenshots/online-join.png), digita apenas o IPv4 de P1 em **Host IP**, informa `7845` em **Port** e confirma em **Join Game**.

**Rollback** já vem ativado para os dois. O jogo segue sem esperar pelo outro computador e se corrige quando o outro jogador faz algo inesperado. Se a imagem engasgar ao jogar com alguém distante, P1 pode aumentar **Input Delay** para 3 ou 4.

Navegue com as setas e confirme com **Enter**. No controle, aperte **A** para editar. Escolha o dígito com esquerda ou direita e altere o valor com cima ou baixo. **A** confirma e **B** cancela.

A VMU fica desativada online. P1 escolhe **Yes** para continuar **sem salvar** (esquerda e depois `J` ou **A**), depois **2 PLAYER GAMES → Battle Versus** e a arena. Cada um escolhe seu piloto. P1 joga à esquerda e P2 à direita.

### Alternativa pela linha de comando

Fechem o jogo e abram o PowerShell ou um terminal na pasta indicada em [**Player folder**](screenshots/setup-player.png) no `Setup.pyw`. P1 executa seu comando e aguarda. P2 substitui `192.168.1.23` pelo IPv4 de P1 e mantém `:7845` no [comando para entrar](online.md).

| Sistema | P1 cria a partida | P2 entra |
| --- | --- | --- |
| Windows PowerShell | `.\OpenDemolition.exe --host 7845 --input-delay 2 --rollback 8` | `.\OpenDemolition.exe --join 192.168.1.23:7845 --rollback 8` |
| Linux | `./OpenDemolition --host 7845 --input-delay 2 --rollback 8` | `./OpenDemolition --join 192.168.1.23:7845 --rollback 8` |

Depois de se conectarem, sigam os mesmos passos para iniciar a partida.

## Controles e atualizações

Use **WASD** para dirigir e o mouse para virar. O botão esquerdo dispara o laser e o direito usa a arma coletada. **Enter** pausa. Para [personalizar os controles](controls.md), edite `controls.txt` na pasta indicada em **Player folder**.

No modo offline, **F5** salva a partida no próximo ponto compatível e **F9** carrega `states/quick-native.state`. Para manter o progresso entre versões, salve na VMU pelo menu do jogo.

Para futuras [atualizações](play.md#updates), salve e feche o jogo. Abra `Setup.pyw`, escolha **Check now** e depois **Install & play**. A verificação automática vem desativada.
