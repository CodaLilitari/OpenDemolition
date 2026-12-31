# OpenDemolition — Versão nativa em C

**[Jogo online](#como-jogar-online-com-um-amigo)** · [README em inglês](../README.md) · [Versão mais recente](https://github.com/CodaLilitari/OpenDemolition/releases/latest) · [Guia completo em inglês](play.md) · [Controles](controls.md)

Para jogar **Star Wars: Demolition** você só precisa de uma imagem CHD ou GDI do seu próprio disco de Dreamcast, edição americana **US V1.001**. A partir da v0.5.1, não é preciso ter Python nem compilador.

## Download

| Seu sistema | OpenDemolition v0.7.0 |
| --- | --- |
| **Windows** 10 ou 11 de 64 bits | **[OpenDemolition-v0.7.0-windows-x64.zip](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.7.0/OpenDemolition-v0.7.0-windows-x64.zip)** |
| **Linux** de 64 bits, de 2022 em diante (Ubuntu 22.04 ou mais recente) | **[OpenDemolition-v0.7.0-linux-x64.tar.gz](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.7.0/OpenDemolition-v0.7.0-linux-x64.tar.gz)** |
| **macOS** 11 ou mais recente, com chip da Apple ou Intel (ninguém jogou nele ainda) | **[OpenDemolition-v0.7.0-macos-universal.tar.gz](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.7.0/OpenDemolition-v0.7.0-macos-universal.tar.gz)** |

## Primeira vez

1. Extraia tudo em uma pasta sua, em Documentos por exemplo. O progresso fica salvo nela.
2. Abra o **OpenDemolition**. O Windows e o macOS não conhecem o programa e [perguntam antes](play.md#if-your-system-does-not-know-the-program). No Windows, escolha **Mais informações** e depois **Executar assim mesmo**.
3. Clique em **Browse** e selecione sua imagem, ou arraste o arquivo para a janela. Mantenha as faixas junto do GDI. O programa confere a imagem e a deixa onde está.
4. Ajuste **Render scale**, **Picture** e **Display mode** e clique em **Play**. Na primeira partida offline, escolha **Yes** para criar o [arquivo de progresso na VMU](saves.md) (`saves/A1.bin`).

[![Janela inicial com a imagem do disco, o tamanho da imagem, as melhorias e Play](screenshots/start.png)](play.md#the-start-window)

Depois disso, o **OpenDemolition** abre o jogo direto. Para voltar a essa janela, abra o **OpenDemolition-Setup**. Em **Enhancements** você ativa separadamente as melhorias de imagem, som e vídeo e escolhe um pacote de texturas.

**Você tem uma versão compilada no seu computador (v0.5.0 ou anterior)?** A nova oferece copiar seu progresso salvo na primeira vez que você clica em **Play**. Também dá para continuar como antes: `Setup.pyw → Check now → Install & play`. Para [compilar o jogo você mesmo](play.md#build-it-yourself), use o [ZIP com o código-fonte](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.7.0/OpenDemolition-v0.7.0-source.zip).

**Android.** Há um [APK de teste (ARM64)](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.5.0-android-preview.1/OpenDemolition-android-arm64-debug.apk), só para jogar offline, para Android 9 ou posterior com OpenGL ES 3.0. Ainda faltam os testes em celulares e tablets. [Guia de instalação em inglês](https://github.com/CodaLilitari/OpenDemolition/releases/tag/v0.5.0-android-preview.1)

## Novidades da v0.7.0

- **Sua própria visão online.** Jogando online, você vê a sua própria visão na tela inteira e ouve o que está ao seu redor. **F8** mostra as visões de todos. Quem divide o mesmo computador continua com a tela dividida.
- **Escolha seus controles.** **Controls**, na janela inicial, agora abre uma página: clique em um campo e aperte a tecla, o botão do mouse ou o botão do controle que você quer ali. Funciona até com o jogo aberto. [Detalhes em inglês](controls.md#changing-them)
- **Os menus com o mouse.** Aponte para escolher e clique para aceitar, no jogo todo. O botão direito volta, e os nomes são digitados no teclado. **Esc** pausa a partida e, nos menus, volta. Só fecha o jogo na tela de título e no menu principal.
- **Mais rápido que o console.** 60 quadros por segundo também com três ou quatro jogadores, e uns três segundos dos menus até a arena, em vez de nove ou mais.

## Como jogar online com um amigo

Todos precisam usar a mesma versão e o mesmo dos dois jogos. A v0.7.0 só se conecta à v0.7.0. Para três ou quatro participantes, ajuste **PLAYERS** em **Host Game** e selecione **MULTI PLAYER GAMES** depois que todos entrarem. Os [testes em tela dividida](online.md#in-game-online-menu) usaram uma única máquina. Ainda falta testar uma partida entre computadores diferentes.

O jogo mostra a P1 o endereço para os outros, e P1 o compartilha em particular. Pela internet, o roteador de P1 precisa deixar os outros entrarem. O jogo pode pedir isso a ele.

1. No menu principal, os dois escolhem [**Online**](screenshots/online-main.png), logo abaixo de **Multi Player Games**.
2. **P1** escolhe [**Host Game**](screenshots/online-host.png), mantém as opções como estão e confirma em **Host Game**. O jogo reinicia e mostra [uma página de espera](screenshots/online-waiting.png) até P2 entrar.
3. **P1** envia o endereço a P2. Na mesma rede, é o de cima. Pela internet, escolha **Ask the router**: o roteador deixa os outros entrarem enquanto você joga. Depois, **Copy the address** copia o endereço para enviar. Se o roteador não permitir, ative **UPnP** nas configurações dele ou encaminhe você mesmo a porta UDP `7845` para o seu computador. [Mais detalhes em inglês](online.md#connecting-over-the-internet)
4. **P2** escolhe [**Join Game**](screenshots/online-join.png), cola o endereço com **Ctrl+V** ou o digita e confirma em **Join Game**.

**Rollback** já vem ativado para os dois. O jogo segue sem esperar pelo outro computador e se corrige quando o outro jogador faz algo inesperado. Se a imagem engasgar ao jogar com alguém distante, P1 pode aumentar **Input Delay** para 3 ou 4.

Use o mouse, ou navegue com as setas e confirme com **Enter**. No controle, aperte **A** para editar. Escolha o dígito com esquerda ou direita e altere o valor com cima ou baixo. **A** confirma e **B** cancela.

A VMU fica desativada online. P1 escolhe **Yes** para continuar **sem salvar** (esquerda e depois `J` ou **A**), depois **2 PLAYER GAMES → Battle Versus** e a arena. Cada um escolhe seu piloto e vê a sua própria visão na tela inteira.

### Alternativa pela linha de comando

Fechem o jogo. Abram a pasta dele com **Game folder** no **OpenDemolition-Setup** e, nela, o PowerShell ou um terminal. P1 executa seu comando e aguarda. P2 substitui `192.168.1.23` pelo IPv4 de P1 e mantém `:7845` no [comando para entrar](online.md).

| Sistema | P1 cria a partida | P2 entra |
| --- | --- | --- |
| Windows PowerShell | `.\OpenDemolition.exe --host 7845 --input-delay 2 --rollback 8` | `.\OpenDemolition.exe --join 192.168.1.23:7845 --rollback 8` |
| Linux, macOS | `./OpenDemolition --host 7845 --input-delay 2 --rollback 8` | `./OpenDemolition --join 192.168.1.23:7845 --rollback 8` |

Depois de se conectarem, sigam os mesmos passos para iniciar a partida.

## Controles e atualizações

Use **WASD** para dirigir e o mouse para virar. O botão esquerdo dispara o laser e o direito usa a arma coletada. **Esc** ou **Enter** pausa. Para [personalizar os controles](controls.md), clique em **Controls** no **OpenDemolition-Setup**.

No modo offline, **F5** salva a partida no próximo ponto compatível e **F9** carrega `states/quick-native.state`. Para manter o progresso entre versões, salve na VMU pelo menu do jogo.

Para futuras [atualizações](play.md#updates), salve, feche o jogo e extraia a versão nova por cima da pasta antiga. O progresso, os controles e os ajustes continuam lá, porque não vêm no download.
