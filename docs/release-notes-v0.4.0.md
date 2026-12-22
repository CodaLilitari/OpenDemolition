# Release notes for v0.4.0, not published yet

Title on GitHub: `OpenDemolition v0.4.0 - Rollback online, and quicker controls`

**[Download OpenDemolition-v0.4.0-source.zip](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.4.0/OpenDemolition-v0.4.0-source.zip)** · [SHA-256](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.4.0/SHA256SUMS.txt)

**Online play now has rollback, and the game answers your controls sooner.**

![Host Game with an input delay of 2 and the new Rollback row](https://raw.githubusercontent.com/CodaLilitari/OpenDemolition/v0.4.0/docs/screenshots/online-host.png)

## What's new

- **Rollback in the Online menu.** Host Game and Join Game have a **Rollback** row, on to begin with. Your PC no longer waits for the other player's controls before every frame. It guesses them, and when a guess was wrong it goes back and plays those frames again, unseen. The input delay starts at 2 frames instead of 4.
- **Fresher controls, online and offline.** v0.3 acted on a reading of your controller that was one to four frames old, depending on the arena. The game now always gets the newest one.
- **Steadier pictures.** They come at an even pace, over a long connection too, and each one is less work for your PC.

## Get it

- **Already on v0.2.0, v0.3.0 or v0.3.1?** Save and quit. Open `Setup.pyw`, select **Check now**, then **Install & play**. Your VMU saves and settings are carried over. Keep quick states with the version that made them.
- **New here?** Extract the complete ZIP above into a fresh folder and follow the [illustrated setup guide](https://github.com/CodaLilitari/OpenDemolition/blob/v0.4.0/docs/play.md#one-time-setup). You need your own **Star Wars: Demolition** disc (Dreamcast, **US V1.001**) as a CHD or GDI image, Python 3.10+ with Tk, a C compiler, SDL3 development files and OpenGL 3.3.
- **Your friend still has v0.3.x?** You can play each other. Rollback is each player's own choice; v0.3.x goes on waiting for every frame.
- **Your friend is far away?** If the picture hesitates, the host can raise **Input Delay** to 3 or 4. [How to connect, and what to try](https://github.com/CodaLilitari/OpenDemolition/blob/v0.4.0/docs/online.md#connection-help)

The ZIP includes the [pinned Katana toolkit](https://github.com/CodaLilitari/katana-recomp/tree/757c494a44650d0cd7dbef9cfebb5a0a8caefd3e). GitHub's automatic source archives omit it.

[English](https://github.com/CodaLilitari/OpenDemolition/blob/v0.4.0/README.md#play-online) · [Español](https://github.com/CodaLilitari/OpenDemolition/blob/v0.4.0/docs/README.es.md) · [Português do Brasil](https://github.com/CodaLilitari/OpenDemolition/blob/v0.4.0/docs/README.pt-BR.md) · [Français](https://github.com/CodaLilitari/OpenDemolition/blob/v0.4.0/docs/README.fr.md)

## Verification

On Linux with GCC 13.3, the updaters of v0.2.0 and v0.3.1 built this ZIP. From the Online menu it played v0.3.0, v0.3.1 and itself over simulated connections that delayed and lost packets, and both players' games were the same at every frame. On a Windows PC, setup built trial versions of it with Clang, and scripts played whole matches at full speed over 30 to 130 ms each way; the last changes since were compiled for Windows but not run there. All of this took place on one computer at a time. A match between two separate computers remains unverified. [What was tested](https://github.com/CodaLilitari/OpenDemolition/blob/v0.4.0/docs/online.md#what-has-been-tested)

The release includes source, documentation and the toolkit. Setup builds the player locally using your disc. No retail game files or prebuilt player are included.
