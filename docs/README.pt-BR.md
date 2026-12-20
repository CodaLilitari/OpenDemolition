# OpenDemolition em português do Brasil

**[Jogo online](#como-jogar-online-com-um-amigo)** · [README em inglês](../README.md) · [Guia de instalação](play.md) · [Controles](controls.md)

**[Baixe o OpenDemolition v0.2.0 para Windows ou Linux](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.2.0/OpenDemolition-v0.2.0-source.zip)** · [Versão mais recente](https://github.com/CodaLilitari/OpenDemolition/releases/latest)

Use uma imagem CHD ou GDI do seu próprio disco de **Star Wars: Demolition** para Dreamcast, edição americana **US V1.001**. Extraia o arquivo `OpenDemolition-v0.2.0-source.zip` inteiro. Ele inclui o Katana, que falta nos arquivos **Source code** do GitHub.

## O que você precisa instalar

Você precisa de **Python 3.10 ou mais recente com Tk 8.6** e suporte a **OpenGL 3.3**. Algumas imagens CHD também exigem a libFLAC.

- **Windows x64** — Use LLVM Clang com as ferramentas de compilação de C++ do Visual Studio, o Windows SDK e o pacote **VC** da [SDL3](https://github.com/libsdl-org/SDL/releases). Se preferir GCC do MinGW-w64 de 64 bits, baixe o pacote **mingw** da SDL3.
- **Linux** — Instale GCC ou Clang, `pkg-config` e o pacote de desenvolvimento da SDL3. O Tk pode vir em um pacote separado, como `python3-tk`.

## Primeira vez

1. Na pasta extraída, abra `OpenDemolition.pyw` no Windows ou execute `python3 OpenDemolition.pyw` no Linux.
2. Em **Disc image**, clique em **Browse** e escolha o `.chd` ou `.gdi`. Mantenha as faixas junto do GDI.
3. Em **Player folder**, mantenha a sugestão ou escolha uma pasta vazia fora da pasta extraída e de qualquer repositório Git. Anote o caminho para jogar online.
4. Se o programa pedir a SDL3, abra **Build settings**. Em **SDL3 development folder**, selecione a pasta que contém `include` e `lib` para VC ou `x86_64-w64-mingw32` para MinGW. Clique em **Done**.
5. Escolha **Render scale** e **Display mode**. Clique em **Set up & play**. A verificação do disco e a compilação local podem levar alguns minutos.

[![Configuração inicial do OpenDemolition no Windows](screenshots/setup.png)](screenshots/setup.png)

**Na primeira partida offline**, escolha **Yes** para criar o [arquivo de progresso na VMU](saves.md) (`saves/A1.bin`). Depois, use o mesmo inicializador e mantenha a imagem no mesmo caminho.

## Como jogar online com um amigo

Os dois veem a mesma [tela dividida](screenshots/online-windows.jpg). Os testes usaram duas cópias na mesma máquina. Ainda falta testar uma partida entre computadores diferentes.

1. Usem a mesma versão e as mesmas opções de jogo. Fechem o jogo e abram `Setup.pyw` (`python3 Setup.pyw` no Linux) para consultar [**Player folder**](screenshots/setup-player.png). Abram essa pasta. No Windows, digitem `powershell` na barra de endereços do Explorador de Arquivos e apertem **Enter**. No Linux, abram um terminal nessa pasta.
2. **P1** compartilha o endereço em particular. Na mesma rede, usem o IPv4 local de P1. No Windows, `ipconfig` mostra o endereço do adaptador ativo. Pela internet, usem o IPv4 público de P1. Talvez P1 precise encaminhar a porta UDP `7845` do roteador para o próprio computador. `127.0.0.1` aponta para a própria máquina.
3. **P1** executa o comando para criar a partida e aguarda. **P2** substitui `192.168.1.23` pelo IPv4 de P1, mantém `:7845` e executa o comando para entrar.

| Sistema | P1 cria a partida | P2 entra |
| --- | --- | --- |
| Windows PowerShell | `.\OpenDemolition.exe --host 7845 --input-delay 4` | `.\OpenDemolition.exe --join 192.168.1.23:7845` |
| Linux | `./OpenDemolition --host 7845 --input-delay 4` | `./OpenDemolition --join 192.168.1.23:7845` |

**Depois da conexão**, a VMU fica desativada. P1 escolhe **Yes** para continuar **sem salvar** (seta para a esquerda e depois `J` ou botão A). P1 escolhe **2 PLAYER GAMES → Battle Versus**, a arena e seu piloto. P2 escolhe o próprio piloto. O jogo atribui o segundo controle automaticamente. P1 joga à esquerda e P2 à direita.

## Controles e atualizações

Use **WASD** para dirigir e o mouse para virar. O botão esquerdo dispara o laser e o direito usa a arma coletada. **Enter** pausa. Para [personalizar os controles](controls.md), edite `controls.txt` na pasta indicada em **Player folder**.

Salve pelo jogo e feche a partida. Abra `Setup.pyw` no Windows ou execute `python3 Setup.pyw` no Linux. Escolha **Check now** e, se houver uma [atualização](play.md#updates), **Install & play**. As verificações automáticas começam desativadas. A nova instalação recebe uma cópia dos controles e dos arquivos da VMU. Os estados rápidos ficam na pasta antiga.
