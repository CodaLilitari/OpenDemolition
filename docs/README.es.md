# OpenDemolition en español

**[Juego en línea](#cómo-jugar-en-línea-entre-dos-personas)** · [English](../README.md) · [Última versión](https://github.com/CodaLilitari/OpenDemolition/releases/latest) · [Instalación](play.md) · [Controles](controls.md) · [Actualizaciones](play.md#updates)

Para jugar **Star Wars: Demolition** necesitas tu propia imagen CHD o GDI del disco de Dreamcast **US V1.001**. El iniciador compila el juego en tu computadora.

## Descarga y requisitos

**[Descarga OpenDemolition-v0.2.0-source.zip](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.2.0/OpenDemolition-v0.2.0-source.zip)** y extrae todo en una carpeta nueva. Este paquete incluye Katana. Las descargas automáticas de GitHub bajo **Source code** omiten esta herramienta.

Necesitas **Python 3.10 o posterior con Tk 8.6**, compatibilidad con **OpenGL 3.3** y las herramientas de tu sistema.

- **Windows x64**. Instala LLVM Clang, las herramientas de compilación de Visual Studio para C++, el SDK de Windows y el paquete de desarrollo de [SDL3](https://github.com/libsdl-org/SDL/releases) marcado como `VC`. También puedes usar GCC de MinGW-w64 de 64 bits con el paquete `mingw` de SDL3.
- **Linux**. Instala GCC o Clang, `pkg-config` y el paquete de desarrollo de SDL3. Si te falta Tk, busca `python3-tk`.

## Primera partida

1. En la carpeta que extrajiste, abre `OpenDemolition.pyw` con doble clic en Windows o ejecuta `python3 OpenDemolition.pyw` en Linux.
2. Pulsa **Browse** junto a **Disc image** y selecciona tu archivo `.chd` o `.gdi`. Conserva las pistas del GDI juntas. Deja la ruta sugerida en **Player folder** y toma nota de ella.
3. Si el programa te pide SDL3, entra en **Build settings** y selecciona la carpeta de desarrollo descomprimida. Para `VC`, busca la que contiene `include` y `lib`. Para `mingw`, elige la que contiene `x86_64-w64-mingw32`. Pulsa **Done**.
4. Ajusta **Render scale** y **Display mode**. Pulsa **Set up & play** y espera unos minutos. **Sin conexión**, elige **Yes** cuando el juego te pregunte si quieres crear una partida en la tarjeta de memoria virtual (VMU).

[![Configuración inicial en Windows con Disc image y Player folder](screenshots/setup.png)](play.md#one-time-setup)

Para volver a jugar, abre `OpenDemolition.pyw` y conserva la imagen en su lugar. Usa `Setup.pyw` para consultar o cambiar **Player folder**. En Linux, ejecuta `python3 Setup.pyw`.

## Cómo jugar en línea entre dos personas

Ambos verán la misma [pantalla dividida](screenshots/online-windows.jpg). Las pruebas se hicieron con dos copias en una computadora. Aún falta verificar una partida entre dos equipos.

1. Instalen la misma versión con las mismas opciones de juego. Cierren el juego y abran `Setup.pyw` (`python3 Setup.pyw` en Linux) para consultar [**Player folder**](screenshots/setup-player.png). Abran esa carpeta. En Windows, escriban `powershell` en la barra de direcciones del Explorador y pulsen **Enter**. En Linux, abran una terminal en esa carpeta.
2. **El anfitrión (P1)** comparte su dirección por privado. En la misma red, usen la IPv4 local de P1. En Windows, `ipconfig` muestra la dirección del adaptador activo. Por Internet, usen su IPv4 pública. Puede que P1 necesite redirigir el puerto UDP `7845` del router a su computadora. `127.0.0.1` apunta al propio equipo.
3. **P1** ejecuta el comando de anfitrión y espera. **P2** reemplaza `192.168.1.23` por la dirección de P1, conserva `:7845` y ejecuta el comando para unirse.

| Sistema | P1 inicia la partida | P2 se une |
| --- | --- | --- |
| Windows PowerShell | `.\OpenDemolition.exe --host 7845 --input-delay 4` | `.\OpenDemolition.exe --join 192.168.1.23:7845` |
| Linux | `./OpenDemolition --host 7845 --input-delay 4` | `./OpenDemolition --join 192.168.1.23:7845` |

**Al conectarse**, la VMU está desactivada. P1 elige **Yes** para continuar **sin guardar** (flecha izquierda y luego `J` o el botón A). P1 entra en **2 PLAYER GAMES → Battle Versus**, elige la arena y su piloto. P2 elige su piloto. P1 juega a la izquierda y P2 a la derecha. El juego asigna el segundo control automáticamente.

## Controles, partidas guardadas y actualizaciones

Acelera con `W`, frena con `S`, gira con `A` y `D` y dispara el láser con el botón izquierdo del mouse. Cierra el juego antes de respaldar `saves/A1.bin` o editar `controls.txt` en **Player folder**.

Las búsquedas automáticas vienen desactivadas. Para actualizar, abre `Setup.pyw`, pulsa **Check now** y elige **Install & play**. El iniciador conserva la instalación anterior y copia tus controles, opciones y partidas de la VMU a la nueva.
