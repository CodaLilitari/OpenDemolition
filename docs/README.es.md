# OpenDemolition — Port nativo en C

**[Juego en línea](#cómo-jugar-en-línea-entre-dos-personas)** · [English](../README.md) · [Última versión](https://github.com/CodaLilitari/OpenDemolition/releases/latest) · [Instalación](play.md) · [Controles](controls.md) · [Actualizaciones](play.md#updates)

**[Descargar el APK de prueba para Android (ARM64)](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.5.0-android-preview.1/OpenDemolition-android-arm64-debug.apk)** · [Guía de instalación en inglés](https://github.com/CodaLilitari/OpenDemolition/releases/tag/v0.5.0-android-preview.1)

Esta versión funciona solo sin conexión. Necesitas Android 9 o posterior, OpenGL ES 3.0 y una imagen CHD de tu propio disco de Dreamcast US V1.001 guardada en el dispositivo. Las pruebas en teléfonos y tabletas siguen pendientes.

**Windows y Linux.** La v0.5.0 compila por defecto el [juego en C](native.md). En **Setup → Enhancements** puedes activar por separado las mejoras de imagen, sonido y vídeo, y elegir un paquete de texturas local. La [recompilación de referencia](play.md#recompiled-reference) se genera por separado.

Para jugar **Star Wars: Demolition** necesitas tu propia imagen CHD o GDI del disco de Dreamcast **US V1.001**. El iniciador compila el juego en tu computadora.

## Descarga y requisitos

**[Descarga OpenDemolition-v0.5.0-source.zip](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.5.0/OpenDemolition-v0.5.0-source.zip)** y extrae el paquete completo en una carpeta nueva. Incluye Katana y el menú **Online**. Los archivos automáticos **Source code** de GitHub no incluyen Katana.

**¿Usas una versión entre la v0.2.0 y la v0.4.0?** Guarda la partida y cierra el juego. Abre `Setup.pyw` y elige **Check now → Install & play** para conservar los controles y las partidas de la VMU. Para instalar la v0.5.0 a mano, extrae el paquete en una carpeta nueva, abre su `Setup.pyw` y elige una carpeta vacía en **Player folder**. La carpeta anterior conserva el ejecutable antiguo.

Necesitas **Python 3.10 o posterior con Tk 8.6**, compatibilidad con **OpenGL 3.3** y las herramientas de tu sistema.

- **Windows x64**. Instala LLVM Clang, las herramientas de compilación de Visual Studio para C++, el SDK de Windows y el paquete de desarrollo de [SDL3](https://github.com/libsdl-org/SDL/releases) marcado como `VC`. También puedes usar GCC de MinGW-w64 de 64 bits con el paquete `mingw` de SDL3.
- **Linux**. Instala GCC o Clang, `pkg-config` y el paquete de desarrollo de SDL3. Si te falta Tk, busca `python3-tk`. La v0.3.0 no compilaba con GCC. Si te pasó eso, descarga la v0.5.0 y repite la instalación.

## Primera partida

1. Abre `OpenDemolition.pyw` en Windows o ejecuta `python3 OpenDemolition.pyw` en Linux.
2. Pulsa **Browse** junto a **Disc image** y elige el archivo. Conserva juntas las pistas del GDI. Si es tu primera instalación, acepta la carpeta sugerida en **Player folder**.
3. Si te pide SDL3, entra en **Build settings**. Selecciona la carpeta que contiene `include` y `lib` para `VC` o `x86_64-w64-mingw32` para `mingw`. Pulsa **Done**.
4. Ajusta **Render scale** y **Display mode**. Pulsa **Set up & play** y espera unos minutos. Sin conexión, elige **Yes** para crear el archivo de guardado en la tarjeta de memoria virtual (VMU).

[![Configuración inicial en Windows con Disc image y Player folder](screenshots/setup.png)](play.md#one-time-setup)

Para volver a jugar, abre `OpenDemolition.pyw` sin mover la imagen del disco.

## Cómo jugar en línea entre dos personas

Todos los jugadores necesitan la misma versión nativa. La v0.5.0 no se conecta con versiones anteriores ni con la recompilación de referencia. Para tres o cuatro jugadores, ajusta **PLAYERS** en **Host Game** y elige **MULTI PLAYER GAMES** una vez conectados. Las [pruebas en pantalla dividida](online.md#in-game-online-menu) se hicieron en un solo equipo. Falta comprobar una partida entre equipos distintos.

El anfitrión (P1) comparte por privado su IPv4 local si están en la misma red o su IPv4 pública si juegan por Internet. En este último caso, quizás tenga que redirigir el puerto UDP `7845` del router a su computadora. `127.0.0.1` apunta al propio equipo.

1. En el menú principal, los dos eligen [**Online**](screenshots/online-main.png), justo debajo de **Multi Player Games**.
2. **P1** elige [**Host Game**](screenshots/online-host.png), deja los ajustes como están y confirma con **Host Game**. El juego se reinicia. La pantalla puede quedar en negro hasta que se conecte P2.
3. **P2** elige [**Join Game**](screenshots/online-join.png), escribe solo la IPv4 de P1 en **Host IP**, indica `7845` en **Port** y confirma con **Join Game**.

**Rollback** viene activado para los dos. El juego sigue sin esperar a la otra computadora y se corrige cuando el otro jugador hace algo inesperado. Si la imagen se traba al jugar con alguien que está lejos, el anfitrión puede subir **Input Delay** a 3 o 4.

Usa las flechas y **Enter** para navegar y confirmar. Con un control, pulsa **A** para editar, izquierda o derecha para elegir un dígito y arriba o abajo para cambiarlo. **A** confirma y **B** cancela.

**Al conectarse**, P1 elige **Yes** para continuar **sin guardar** (izquierda y luego `J` o el botón **A**). La VMU está desactivada en línea. P1 elige **2 PLAYER GAMES → Battle Versus** y la arena. Cada uno elige su piloto. P1 juega a la izquierda y P2 a la derecha.

### Alternativa por línea de comandos

Cierren el juego. Consulten [**Player folder**](screenshots/setup-player.png) en `Setup.pyw` y abran PowerShell o una terminal en esa carpeta. P1 ejecuta su comando y espera. P2 sustituye `192.168.1.23` por la IPv4 de P1 y conserva `:7845` en el [comando para unirse](online.md).

| Sistema | P1 inicia la partida | P2 se une |
| --- | --- | --- |
| Windows PowerShell | `.\OpenDemolition.exe --host 7845 --input-delay 2 --rollback 8` | `.\OpenDemolition.exe --join 192.168.1.23:7845 --rollback 8` |
| Linux | `./OpenDemolition --host 7845 --input-delay 2 --rollback 8` | `./OpenDemolition --join 192.168.1.23:7845 --rollback 8` |

Una vez conectados, sigan los mismos pasos para iniciar la partida.

## Controles, partidas guardadas y actualizaciones

Acelera con `W`, frena con `S`, gira con `A` y `D` y dispara el láser con el botón izquierdo del mouse. Cierra el juego antes de respaldar `saves/A1.bin` o editar `controls.txt` en **Player folder**.

Sin conexión, **F5** guarda la partida en el siguiente punto compatible y **F9** carga `states/quick-native.state`. Para conservar el progreso entre versiones, guarda en la VMU desde el menú del juego.

Para futuras [actualizaciones](play.md#updates), guarda la partida, cierra el juego y abre `Setup.pyw`. Pulsa **Check now** y luego **Install & play**. La búsqueda automática viene desactivada.
