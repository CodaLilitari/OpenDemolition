# OpenDemolition — Port nativo en C

**[Juego en línea](#cómo-jugar-en-línea-entre-dos-personas)** · [English](../README.md) · [Última versión](https://github.com/CodaLilitari/OpenDemolition/releases/latest) · [Guía completa en inglés](play.md) · [Controles](controls.md)

Para jugar **Star Wars: Demolition** necesitas tu propia imagen CHD o GDI del disco de Dreamcast **US V1.001**. Nada más: desde la v0.5.1 no hacen falta Python ni un compilador.

## Descarga

| Tu sistema | OpenDemolition v0.7.0 |
| --- | --- |
| **Windows** 10 u 11 de 64 bits | **[OpenDemolition-v0.7.0-windows-x64.zip](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.7.0/OpenDemolition-v0.7.0-windows-x64.zip)** |
| **Linux** de 64 bits, de 2022 en adelante (Ubuntu 22.04 o posterior) | **[OpenDemolition-v0.7.0-linux-x64.tar.gz](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.7.0/OpenDemolition-v0.7.0-linux-x64.tar.gz)** |
| **macOS** 11 o posterior, con chip de Apple o Intel (nadie lo ha jugado todavía) | **[OpenDemolition-v0.7.0-macos-universal.tar.gz](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.7.0/OpenDemolition-v0.7.0-macos-universal.tar.gz)** |

## Primera partida

1. Descomprime todo el contenido en una carpeta tuya, por ejemplo en Documentos. Ahí quedan las partidas guardadas.
2. Abre **OpenDemolition**. Windows y macOS no conocen el programa y [preguntan antes](play.md#if-your-system-does-not-know-the-program). En Windows, elige **Más información** y luego **Ejecutar de todas formas**.
3. Pulsa **Browse** y elige tu imagen, o arrástrala a la ventana. Conserva juntas las pistas del GDI. El programa la comprueba y la deja donde está.
4. Ajusta **Render scale**, **Picture** y **Display mode**, y pulsa **Play**. Sin conexión, elige **Yes** para crear el archivo de guardado en la tarjeta de memoria virtual (VMU).

[![Ventana de inicio con la imagen del disco, el tamaño de la imagen, las mejoras y Play](screenshots/start.png)](play.md#the-start-window)

Las próximas veces, **OpenDemolition** inicia el juego directamente. Con **OpenDemolition-Setup** vuelves a esta ventana. En **Enhancements** puedes activar por separado las mejoras de imagen, sonido y vídeo, y elegir un paquete de texturas.

**¿Tienes una versión compilada en tu computadora (v0.5.0 o anterior)?** La nueva te ofrece copiar tus partidas guardadas la primera vez que pulsas **Play**. También puedes seguir como hasta ahora: `Setup.pyw → Check now → Install & play`. Para [compilar el juego tú mismo](play.md#build-it-yourself) usa el [ZIP con el código fuente](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.7.0/OpenDemolition-v0.7.0-source.zip).

**Android.** Hay un [APK de prueba (ARM64)](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.5.0-android-preview.1/OpenDemolition-android-arm64-debug.apk), solo sin conexión, para Android 9 o posterior con OpenGL ES 3.0. Las pruebas en teléfonos y tabletas siguen pendientes. [Guía de instalación en inglés](https://github.com/CodaLilitari/OpenDemolition/releases/tag/v0.5.0-android-preview.1)

## Novedades de la v0.7.0

- **Tu propia vista en línea.** Al jugar en línea ves tu propia vista en toda la pantalla y oyes lo que tienes alrededor. Con **F8** aparecen las vistas de todos. Quienes comparten una computadora siguen con la pantalla dividida.
- **Elige tus controles.** **Controls**, en la ventana de inicio, tiene ahora una página: haz clic en un campo y pulsa la tecla, el botón del mouse o el botón del control que quieras. También con el juego abierto. [Más detalles en inglés](controls.md#changing-them)
- **Los menús con el mouse.** Apunta para elegir y haz clic para aceptar, en todo el juego. El botón derecho vuelve atrás, y los nombres se escriben con el teclado. **Esc** pone la partida en pausa y en los menús vuelve atrás. Solo cierra el juego desde el título y el menú principal.
- **Más rápido que la consola.** 60 imágenes por segundo también con tres o cuatro jugadores, y unos tres segundos desde los menús hasta la arena, en lugar de nueve o más.

## Cómo jugar en línea entre dos personas

Todos los jugadores necesitan la misma versión y el mismo de los dos juegos. La v0.7.0 solo se conecta con la v0.7.0. Para tres o cuatro jugadores, ajusta **PLAYERS** en **Host Game** y elige **MULTI PLAYER GAMES** una vez conectados. Las [pruebas en pantalla dividida](online.md#in-game-online-menu) se hicieron en un solo equipo. Falta comprobar una partida entre equipos distintos.

El anfitrión (P1) recibe del juego la dirección para los demás y la comparte por privado. Si juegan por Internet, su router tiene que dejar entrar a los demás. El juego puede pedírselo.

1. En el menú principal, los dos eligen [**Online**](screenshots/online-main.png), justo debajo de **Multi Player Games**.
2. **P1** elige [**Host Game**](screenshots/online-host.png), deja los ajustes como están y confirma con **Host Game**. El juego se reinicia y muestra [una página de espera](screenshots/online-waiting.png) hasta que se conecte P2.
3. **P1** envía la dirección a P2. En la misma red es la de arriba. Para jugar por Internet, elige **Ask the router**: el router deja entrar a los demás mientras juegas. Luego **Copy the address** la copia para enviarla. Si el router no lo permite, activa **UPnP** en sus ajustes o redirige tú el puerto UDP `7845` a tu computadora. [Más detalles en inglés](online.md#connecting-over-the-internet)
4. **P2** elige [**Join Game**](screenshots/online-join.png), pega la dirección con **Ctrl+V** o la escribe, y confirma con **Join Game**.

**Rollback** viene activado para los dos. El juego sigue sin esperar a la otra computadora y se corrige cuando el otro jugador hace algo inesperado. Si la imagen se traba al jugar con alguien que está lejos, el anfitrión puede subir **Input Delay** a 3 o 4.

Usa el mouse, o las flechas y **Enter**, para navegar y confirmar. Con un control, pulsa **A** para editar, izquierda o derecha para elegir un dígito y arriba o abajo para cambiarlo. **A** confirma y **B** cancela.

**Al conectarse**, P1 elige **Yes** para continuar **sin guardar** (izquierda y luego `J` o el botón **A**). La VMU está desactivada en línea. P1 elige **2 PLAYER GAMES → Battle Versus** y la arena. Cada uno elige su piloto y ve su propia vista en toda la pantalla.

### Alternativa por línea de comandos

Cierren el juego. Abran su carpeta con **Game folder** en **OpenDemolition-Setup** y, en ella, PowerShell o una terminal. P1 ejecuta su comando y espera. P2 sustituye `192.168.1.23` por la IPv4 de P1 y conserva `:7845` en el [comando para unirse](online.md).

| Sistema | P1 inicia la partida | P2 se une |
| --- | --- | --- |
| Windows PowerShell | `.\OpenDemolition.exe --host 7845 --input-delay 2 --rollback 8` | `.\OpenDemolition.exe --join 192.168.1.23:7845 --rollback 8` |
| Linux, macOS | `./OpenDemolition --host 7845 --input-delay 2 --rollback 8` | `./OpenDemolition --join 192.168.1.23:7845 --rollback 8` |

Una vez conectados, sigan los mismos pasos para iniciar la partida.

## Controles, partidas guardadas y actualizaciones

Acelera con `W`, frena con `S`, gira con `A` y `D` y dispara el láser con el botón izquierdo del mouse. Para cambiar los controles, elige **Controls** en **OpenDemolition-Setup**. Cierra el juego antes de respaldar `saves/A1.bin`.

Sin conexión, **F5** guarda la partida en el siguiente punto compatible y **F9** carga `states/quick-native.state`. Para conservar el progreso entre versiones, guarda en la VMU desde el menú del juego.

Para futuras [actualizaciones](play.md#updates), guarda la partida, cierra el juego y descomprime la versión nueva encima de la carpeta anterior. Las partidas, los controles y los ajustes se conservan, porque no vienen en la descarga.
