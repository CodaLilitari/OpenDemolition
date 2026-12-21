**[Download OpenDemolition-v0.3.1-source.zip](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.3.1/OpenDemolition-v0.3.1-source.zip)** · [SHA-256](https://github.com/CodaLilitari/OpenDemolition/releases/download/v0.3.1/SHA256SUMS.txt)

**OpenDemolition now builds with GCC on Linux.** v0.3.0's setup stopped there with `-Werror=format-truncation`, because GCC 10 and later warn about the text of the Online menu. Nothing else changes in the game.

### Do you need it?

- **v0.3.0's setup failed on Linux?** Yes. Extract the complete ZIP above into a fresh folder and run `python3 OpenDemolition.pyw` there. You can keep the same player folder.
- **v0.3.0 already works for you, on Windows or Linux?** No. v0.3.0 and v0.3.1 play each other online.
- **Coming from v0.2.0?** Save and quit. Open `Setup.pyw`, select **Check now**, then **Install & play**. You get the Online menu that arrived in v0.3.0, and your VMU saves and settings are carried over.
- **New here?** Follow the [illustrated setup guide](https://github.com/CodaLilitari/OpenDemolition/blob/v0.3.1/docs/play.md#one-time-setup). You need your own **Star Wars: Demolition** disc (Dreamcast, **US V1.001**) as a CHD or GDI image, Python 3.10+ with Tk, a C compiler, SDL3 development files and OpenGL 3.3.

The ZIP includes the [pinned Katana toolkit](https://github.com/CodaLilitari/katana-recomp/tree/9391728c038fdeb1b9851183db148dc04727d065). GitHub's automatic source archives omit it.

[English](https://github.com/CodaLilitari/OpenDemolition/blob/v0.3.1/README.md#play-online) · [Español](https://github.com/CodaLilitari/OpenDemolition/blob/v0.3.1/docs/README.es.md) · [Português do Brasil](https://github.com/CodaLilitari/OpenDemolition/blob/v0.3.1/docs/README.pt-BR.md) · [Français](https://github.com/CodaLilitari/OpenDemolition/blob/v0.3.1/docs/README.fr.md)

### Verification

On Linux with GCC 13.3, setup finished in the folder where v0.3.0's had failed, and the updaters of v0.2.0 and v0.3.0 both built this version. v0.3.0 and v0.3.1 played each other on one computer, each hosting once from the Online menu, with 4,899 matching state checks each time. For Windows, this version was compiled with MinGW but not run. A match between two separate computers remains unverified.

The release includes source, documentation and the toolkit. Setup builds the player locally using your disc. No retail game files or prebuilt player are included.
