# Sound

Sound is the [first family](library-boundary.md#order), and it starts on the baseline: a native mixer fed by the requests the game's sound library sends to its driver program, `AUDIO64.DRV`. The mixer and the reading of the driver are in [Katana](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/aica.md#what-the-driver-does-with-each-request). This page is OpenDemolition's side: what this game asks for, what can be heard now, and how it was checked.

**As of 14 December 2026 effects, movie soundtracks, streams and the disc's music are mixed.** The play build sends the mix to SDL3. Coda has listened to the first renders (before the music) and captured the first play build's output; her notes are [below](#what-coda-heard). Nobody has heard the play build through a real sound device yet.

## Make a render

A trace runner writes the mixed sound of a run when `KR_AUDIO` names a new WAV file (16-bit stereo, 44.1 kHz), and prints a digest of the samples at the stop:

```sh
KR_AUDIO=../dc-work/audio/logos.wav KR_DISC=../dc-work/tracks KR_CYCLES=6000000000 PATH_TO_RUNNER ../dc-work/boot/1ST_READ.BIN
```

The mixer runs on the game's virtual clock, so the same case gives the same samples every time. Rendering changes nothing the game sees: the runner's trace for `steer` is the same with and without it. **Renders are game audio. Keep them outside every checkout and never commit them.**

For the music, export the disc's audio tracks once and point `KR_CDDA` at them (the play build takes `--cdda`):

```sh
python3 -B katana-recomp/tools/dcdisc.py audio "../dc-work/game.chd" ../dc-work/cdda 4 5 6 7 8 9 10 11 12 13 14
KR_CDDA=../dc-work/cdda KR_AUDIO=../dc-work/audio/steer.wav KR_DISC=../dc-work/tracks ...
```

Eleven tracks, 372 MB. A track that is not there plays as silence and the run is otherwise the same. Digests per case are not pinned yet. These are from Linux with GCC 13.3 and [Katana 8fa6bf0](https://github.com/CodaLilitari/katana-recomp/commit/8fa6bf0); the first column is unchanged since [Katana 7480895](https://github.com/CodaLilitari/katana-recomp/commit/7480895):

| Case | Length | Without the audio tracks | With them |
| --- | ---: | --- | --- |
| `logos` | 30.0 s | peak 20,380, `c99cc864f289b966` | the same: no music plays |
| `shell` | 52.5 s | peak 16,318, `3603e6fb073aa728` | peak 20,594, `436a28c233d9d24f` |
| `steer` | 77.5 s | peak 25,245, `8ab009ef8066e723` | peak 26,106, `e241a8a06a0e06ad` |

## Checked against the disc's own soundtracks

Coda decoded the three logo movies' soundtracks from Andrei's disc herself, independently of this mixer, and reported their figures on 14 December 2026. The `logos` render agrees with them:

| | Coda's decode of the disc | The render |
| --- | --- | --- |
| LucasArts, 5.0 to 5.5 s into the track | Right channel 2.36 dB louder than left | Right 2.36 dB louder than left |
| Activision | 22,050 Hz, 14.100 s, both channels sample-identical | 14.068 s of sound, both channels sample-identical |
| Luxoflux | Reaches the 16-bit limits (32,767) | Peaks at 20,380: 4.125 dB down |

So the stereo order is right, and the 22,050 Hz soundtrack plays at its own speed and not an octave high. The level difference is the game's doing: it sets both movie channels to level 11, and 11 steps of 0.375 dB are 4.125 dB. The `logos` case stops at 30 seconds, 4.6 seconds into the Luxoflux logo.

In `steer`, the continuous sound that starts with the arena rises in pitch and level at about 66.8 seconds and falls back at about 72.7 seconds. The script holds the accelerator from frame 4,000 to frame 4,350, which is 66.7 to 72.5 seconds. That is read from a spectrogram, not heard.

What these checks do not cover: whether effects sound right (their level, their pan side, whether any are missing or cut short), the streams, and anything about loudness against a real console.

## The music

The disc has eleven music tracks, 4 to 14, between the two data tracks. The game asks the drive to play one track with no repeats. The driver only gets a level and a pan for the disc input, which the game sets once, 0.42 seconds after start-up: level 12 of 15 on both sides (9 dB down), the disc's left to the left and its right to the right.

| Track | Length | Heard in the scripted cases | SHA-256 of `trackNN.raw` from the US V1.001 image |
| ---: | ---: | --- | --- |
| 4 | 2:21 | The shell (menus) | `58ec3d724957feea95c1a5aa1d1204560c5cc8dfd088d78594e54fc940656190` |
| 5 | 3:49 | `desert` and the motion cases | `f107c1409827be58d7c87223f52e663e7393cdebc116a243d7d5bc1b37f4f17d` |
| 6 | 3:17 | `hoth` | `c9b04a77c22bb384e92d4a8e371f6dd7250906c37f3213e8da0f771c54567151` |
| 7 | 2:58 | `naboo` | `ce5835bcc570139f1a800e1a14279e305730eb3b5cef624c4e5d1e2a1292f867` |
| 8 | 3:24 | `deathstar` | `127af66f029e9a890e1a07272b14eec412f5743d5a07da64dd234510f961770d` |
| 9 | 4:08 | `dagobah` | `b8d6ebabbe1c284f3545cd7f13181f3b4f791412a424a2cfaedef2093e711fa5` |
| 10 | 4:01 | `moseisley` | `7d346763d841b24dbc62fb11e592d4b518736cff8399e6670195c0e58b3287af` |
| 11 | 3:40 | `yavin4` | `0fd3f3cd3a37e3d0562b70c43b4bb57f6cc0a8efe6a3a9526832485c2cecf03e` |
| 12 | 3:24 | The title screen, and `cloudcity` | `c9823f6e18775381880f8ea7cf3d5f5a8960ddea582d4c11dffd6385289e6aec` |
| 13 | 2:50 | Not reached | `6df6268e04e40176792eff12b21d9f324a431b970aac91deff399a92930ef1ea` |
| 14 | 2:57 | Not reached | `c0b136f64b0a4dd7639ff3d36766f525605594af1428c26d4e7186085bfde1df` |

Nine of the eleven peak at exactly 31,656, which is what a mastering limiter leaves; tracks 10 and 14 peak a little lower (31,640 and 31,476).

**Checked by subtraction.** The `steer` render with the tracks, minus the render without them, is the disc's contribution and nothing else. From 61.05 seconds to the end of the run it is track 5, sample for sample, each sample multiplied by 11,627 / 32,768 (9 dB down) and rounded down: 725,567 frames, left to left and right to right, none clipped. In `shell` the disc is first heard 1.88 seconds in, when the script has skipped the logos and the title screen starts track 12.

**Not modelled:** the time a real drive takes to find a track before the first sample. Here the music starts at the play command.

## What Coda heard

Coda listened to the three renders of 14 December (made before the music was in), ran the Resonance Commons Signal Core on each, and captured the first play build's sound on Andrei's PC. **Only the closing part of her reply has reached this page so far**; the rest is to be added from her own words, not from memory.

- **The engine.** In `steer` she could isolate it, hear it respond to the accelerator, and account for that response through the requests.
- **Every `0xAD` start sounded.** All 130 in the `shell` and `steer` excerpts produced samples.
- **A rapid beeping** comes from repeated starts on channel 28.
- **Abrupt pan changes.** She lists them second among the things to look at.
- **The play build's sound had holes.** Captured with SDL's disk driver, it came out as about 250 ms of game sound and 50 ms of silence, repeating, with one more gap at a different place in a second run; the offline mix was continuous in all of those places. That was the queue clearing itself, and the queue has been [rewritten](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/play.md#sound). She adds that the disk driver keeps its own time, so the capture does not say what a real device would have played.
- **Her order for the work:** the queue, then the pan changes, then the music and the cursor.

What the request log says about pan, for whoever takes that up:

- From the start of the arena in `steer` (64.3 s), channels 1, 4, 9, 10 and 11 are sent pan 31 (hard left) and pan 16 (centre) in turn, 74 times each way on each channel in twelve seconds. Their level at every one of those requests is 251, which is 94 dB down, and the samples on them were opened between 13 and 48 seconds into the run and ended long before. **So the game is still updating five effects that finished in the menus.** That fits the [cursor gap](#what-is-not-known-yet): the game never sees those effects' positions move, so it may never retire them, and five of its twelve effect channels are spoken for.
- Pan steps of eight or more on a voice that could be heard (level under 128) happen 14 times in the run, and always to several channels in the same request burst: at 29.9 s (channels 1 and 4, pan 19 to 9), at 36.2 s (5, 6 and 7, pan 23 to 15) and at 64.3 s (the five above, 15 to 31). Channel 4's sample had started 0.7 seconds before the first of those and was still playing. That looks like the game moving its listener, and a console would get the same requests; it has not been compared with one.

## Where sound comes from

| Source | How the game asks | State |
| --- | --- | --- |
| Music | CD audio, tracks 4 to 14 of the disc. The game asks the drive to play a track; the driver only gets a volume (`0x35`) and a pan (`0x36`) for the CD input | [Mixed](#the-music) from exported track files, and checked by subtraction |
| Effects | Samples from the sound banks, copied into sound memory, started with an open request and a start request per voice | Mixed |
| Movie sound | Two 16-bit buffers of 16,384 bytes at the top of sound memory, channels 14 and 15, which the movie player keeps filling | Mixed, and [checked](#checked-against-the-discs-own-soundtracks) |
| Streams | `.STA` files (for example `WVSH004.STA`) read from the disc into a 4,096-byte buffer on channel 12 | Mixed, not checked |

## The requests

A trace runner started with `KR_LOG_AICA=1` prints every request the driver is sent, as four 32-bit words with the virtual cycle. The low 16 bits of the first word are the command, the next byte is the channel, and the top byte is a value. Counts are for two cases: `logos` (three movies) and `steer` (4,650 frames, ending with a short drive in the desert arena).

| Command | `logos` | `steer` | What it carries |
| --- | ---: | ---: | --- |
| `0x35`, `0x36` | 1, 1 | 1, 1 | CD input volume (`0x60` left and right) and pan |
| `0x90` open | 30 | 156 | Channel, address in sound memory, length in bytes, format, pitch |
| `0xAD` | 0 | 145 | Follows an open on the same channel, every time. Value byte 60 to 250, then a word 0 to 31, then a word whose low half is the sample count minus 10 for the compressed format. It is [the start of an effect](#what-the-driver-reading-settled). The mixer handles it; the baseline's cursor model does not yet |
| `0x96` | 3,432 | 49,580 | Channel and a value 0 to 255: level. 77 different values in `steer` |
| `0x97` | 42 | 49,504 | Channel and a value 0 to 31: pan. 16 is the most common |
| `0xAC` | 18 | 994 | Pitch change on a playing voice, on channels 13 to 17 in `steer` |
| `0x30` | 30 | 10 | Loop points, for the movie and stream buffers |
| `0x9C`, `0x9D` | 3, 14 | 2, 7 | Start and stop a set of channels together: 14 and 15 for a movie, 12 for a stream |
| `0x92` | 0 | 16 | Ask for one event when a voice reaches a position |
| `0x94`, `0x91` | 0, 10 | 81, 86 | Stop a channel, close a channel |

Formats in the 156 opens of `steer`:

| Format | Opens | Channels | What |
| ---: | ---: | --- | --- |
| 2 | 138 | 0 to 11 | Compressed effects from the banks, 802 to 17,481 bytes |
| 0 | 17 | 13 to 19 | 16-bit samples: the two movie buffers, and seven longer effects |
| 3 | 1 | 12 | The 4,096-byte stream buffer |

The pitch word in an open is mostly `0x7800` or `0x7000`. By the rule in Katana's notes that is one and two octaves below 44,100 Hz: 22,050 Hz and 11,025 Hz.

So an effect is two requests: open the channel on a sample, then `0xAD` with a level, a pan and an end position. Level and pan are then sent again for every live voice every frame, which is where the 49,000 of each come from.

## What the driver reading settled

- **`0xAD` starts an effect.** It sets level (byte 3), pan (byte 4) and direct send (byte 10), optionally asks for an event at a position (bytes 8 and 9), and plays, looping when its last word is not zero. That is the "sample count minus 10" seen above: the game asks to be told just before a sample ends.
- **A level is attenuation in 0.375 dB steps**, 0 the loudest. The driver passes it to the sound chip unchanged. The 60 in most `0xAD` requests is 22.5 dB down, and the game then sets the real level with `0x96` every frame.
- **Pan runs from 0 (right) through 16 (centre) to 31 (left)**, 3 dB a step on the side being turned down.
- **Formats 2 and 3 are the chip's 4-bit ADPCM**, low half of each byte first. Three effects from the shell bank decode with that order to waveforms that end near zero with no drift; the other order drifts and hits the limits. Format 3 does not restart the decoder at the loop, which is what a stream needs.
- **No envelopes, filters or effects are in use.** The driver's defaults give every voice an instant attack and the fastest release, and nothing in the two cases changes them.

## What is not known yet

- **Whether it sounds right.** See the checks above for what has and has not been compared.
- **Whether the music's level against the effects is right.** It is what the requests say: the disc 9 dB down, effects at the levels the game sets every frame. Nobody has compared it with a console.
- **Why some voices swing between hard left and the centre.** See [what Coda heard](#what-coda-heard).
- **Effects and the game's view of them.** The baseline's cursor model still ignores `0xAD`, so the game never sees an effect's position move and never gets the event it asked for. The sound module's end-of-play callback is called anyway (583 times in the 21 runs), so the game has another way to end sounds, but which sounds end early or late because of this is unknown. Fixing it changes what the game sees and needs new reference digests.
- **The `.STA` streams.** By their names they are voice lines (`/DEFEAT1/BFDF001.STA` and so on; the ones under `/DEFEAT1` to `/DEFEAT4` are 20 to 47 KB each), played through the format 3 buffer. None has been checked.
- **What the pitch-changed 16-bit voices on channels 13, 16 and 17 are.** In `steer` they follow the accelerator, which fits an engine.

## Who checks

Two kinds of ears. Coda listens directly (her model has taken audio natively since 11 December 2026) and has the three decoded soundtracks to compare with; she also runs the Resonance Commons Signal Core on each render, and left its evidence for the first three beside them on Andrei's PC. Red cannot hear, and reads renders as measurements and plots: its own for now, and [Resonance Commons](https://github.com/CodaLilitari/resonance-commons) evidence as Coda produces it. There is no recording of a real console to compare with.
