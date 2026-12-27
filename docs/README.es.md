# OpenDemolition en español

**[Juego en línea](#cómo-jugar-en-línea-entre-dos-personas)** · [English](../README.md) · [Última versión](https://github.com/CodaLilitari/OpenDemolition/releases/latest) · [Instalación](play.md) · [Controles](controls.md) · [Actualizaciones](play.md#updates)

**Versión nativa.** Esta rama compila por defecto el [juego en C](native.md). Abre `Setup.pyw` con el código completo y el submódulo Katana, y elige una carpeta de instalación vacía. La [recompilación de referencia](play.md#recompiled-reference) se genera por separado. Para jugar en línea, todos deben usar la misma versión nativa. Las instrucciones de descarga que siguen corresponden a la versión anterior, v0.4.0.

Para jugar **Star Wars: Demolition** necesitas tu propia imagen CHD o GDI del disco de Dreamcast **US V1.001**. El iniciador compila el juego en tu computadora.

## Descarga y requisitos

**[Descarga OpenDemolition-v0.4.0-source.zip](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.4.0/OpenDemolition-v0.4.0-source.zip)** y extrae el paquete completo en una carpeta nueva. Incluye Katana y el menú **Online**. Los archivos automáticos **Source code** de GitHub no incluyen Katana.

**¿Ya tienes la v0.2.0, la v0.3.0 o la v0.3.1?** Guarda la partida y cierra el juego. Abre `Setup.pyw` y elige **Check now → Install & play** para conservar los controles y las partidas de la VMU. Si prefieres instalar la v0.4.0 a mano, extrae el paquete completo en una carpeta nueva, abre el nuevo `Setup.pyw` y selecciona otra carpeta vacía en **Player folder**. Si eliges la anterior, se reutilizará el ejecutable antiguo.

Necesitas **Python 3.10 o posterior con Tk 8.6**, compatibilidad con **OpenGL 3.3** y las herramientas de tu sistema.

- **Windows x64**. Instala LLVM Clang, las herramientas de compilación de Visual Studio para C++, el SDK de Windows y el paquete de desarrollo de [SDL3](https://github.com/libsdl-org/SDL/releases) marcado como `VC`. También puedes usar GCC de MinGW-w64 de 64 bits con el paquete `mingw` de SDL3.
- **Linux**. Instala GCC o Clang, `pkg-config` y el paquete de desarrollo de SDL3. Si te falta Tk, busca `python3-tk`. La v0.3.0 no compilaba con GCC. Si te pasó eso, descarga la v0.4.0 y repite la instalación.

## Primera partida

1. Abre `OpenDemolition.pyw` en Windows o ejecuta `python3 OpenDemolition.pyw` en Linux.
2. Pulsa **Browse** junto a **Disc image** y elige el archivo. Conserva juntas las pistas del GDI. Si es tu primera instalación, acepta la carpeta sugerida en **Player folder**.
3. Si te pide SDL3, entra en **Build settings**. Selecciona la carpeta que contiene `include` y `lib` para `VC` o `x86_64-w64-mingw32` para `mingw`. Pulsa **Done**.
4. Ajusta **Render scale** y **Display mode**. Pulsa **Set up & play** y espera unos minutos. Sin conexión, elige **Yes** para crear el archivo de guardado en la tarjeta de memoria virtual (VMU).

[![Configuración inicial en Windows con Disc image y Player folder](screenshots/setup.png)](play.md#one-time-setup)

Para volver a jugar, abre `OpenDemolition.pyw` sin mover la imagen del disco.

## Cómo jugar en línea entre dos personas

Usen las mismas opciones y, si pueden, la misma versión. La v0.4.0 también juega con las v0.3.0 y v0.3.1. La [pantalla dividida](screenshots/online-match.png) se probó con dos copias en un equipo. Queda por comprobar el juego entre dos computadoras.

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

Para futuras [actualizaciones](play.md#updates), guarda la partida, cierra el juego y abre `Setup.pyw`. Pulsa **Check now** y luego **Install & play**. La búsqueda automática viene desactivada.
