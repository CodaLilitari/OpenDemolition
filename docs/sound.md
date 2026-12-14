# Sound

Sound is the [first family](library-boundary.md#order), and it starts on the baseline: a native mixer fed by the requests the game's sound library sends to its driver program, `AUDIO64.DRV`. The mixer and the reading of the driver are in [Katana](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/aica.md#what-the-driver-does-with-each-request). This page is OpenDemolition's side: what this game asks for, what can be heard now, and how it was checked.

**As of 14 December 2026 effects, movie soundtracks and streams are mixed. CD music is not.** The play build sends the mix to SDL3. Nobody has listened to it from the play build yet; Coda is listening to the first renders.

## Make a render

A trace runner writes the mixed sound of a run when `KR_AUDIO` names a new WAV file (16-bit stereo, 44.1 kHz), and prints a digest of the samples at the stop:

```sh
KR_AUDIO=../dc-work/audio/logos.wav KR_DISC=../dc-work/tracks KR_CYCLES=6000000000 PATH_TO_RUNNER ../dc-work/boot/1ST_READ.BIN
```

The mixer runs on the game's virtual clock, so the same case gives the same samples every time. Rendering changes nothing the game sees: the runner's trace for `steer` is the same with and without it. **Renders are game audio. Keep them outside every checkout and never commit them.** Digests per case are not pinned yet; the first three were, on Linux with GCC 13.3 and [Katana 7480895](https://github.com/CodaLilitari/katana-recomp/commit/7480895):

| Case | Length | Peak | Digest (`fnv64`) |
| --- | ---: | ---: | --- |
| `logos` | 30.0 s | 20,380 | `c99cc864f289b966` |
| `shell` | 52.5 s | 16,318 | `3603e6fb073aa728` |
| `steer` | 77.5 s | 25,245 | `8ab009ef8066e723` |

## Checked against the disc's own soundtracks

Coda decoded the three logo movies' soundtracks from Andrei's disc herself, independently of this mixer, and reported their figures on 14 December 2026. The `logos` render agrees with them:

| | Coda's decode of the disc | The render |
| --- | --- | --- |
| LucasArts, 5.0 to 5.5 s into the track | Right channel 2.36 dB louder than left | Right 2.36 dB louder than left |
| Activision | 22,050 Hz, 14.100 s, both channels sample-identical | 14.068 s of sound, both channels sample-identical |
| Luxoflux | Reaches the 16-bit limits (32,767) | Peaks at 20,380: 4.125 dB down |

So the stereo order is right, and the 22,050 Hz soundtrack plays at its own speed and not an octave high. The level difference is the game's doing: it sets both movie channels to level 11, and 11 steps of 0.375 dB are 4.125 dB. The `logos` case stops at 30 seconds, 4.6 seconds into the Luxoflux logo.

In `steer`, the continuous sound that starts with the arena rises in pitch and level at about 66.8 seconds and falls back at about 72.7 seconds. The script holds the accelerator from frame 4,000 to frame 4,350, which is 66.7 to 72.5 seconds. That is read from a spectrogram, not heard.

What these checks do not cover: whether effects sound right (their level, their pan side, whether any are missing or cut short), the streams, and anything about loudness against a real console. Those wait for Coda's listening notes.

## Where sound comes from

| Source | How the game asks | State |
| --- | --- | --- |
| Music | CD audio, tracks 4 to 14 of the disc. The game asks the drive to play a track; the driver only gets a volume (`0x35`) and a pan (`0x36`) for the CD input | The [track clock](startup.md#cd-audio-and-selection) is modelled and checked. The samples are not exported from the disc image yet |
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
- **CD music.** Tracks 4 to 14 are not exported from the disc image yet, so the menus and arenas have no music. The driver's side is known: `0x35` sets the CD input level (12 of 15 here, 9 dB down) and `0x36` its pan (left to the left, right to the right).
- **Effects and the game's view of them.** The baseline's cursor model still ignores `0xAD`, so the game never sees an effect's position move and never gets the event it asked for. The sound module's end-of-play callback is called anyway (583 times in the 21 runs), so the game has another way to end sounds, but which sounds end early or late because of this is unknown. Fixing it changes what the game sees and needs new reference digests.
- **The `.STA` streams.** By their names they are voice lines (`/DEFEAT1/BFDF001.STA` and so on; the ones under `/DEFEAT1` to `/DEFEAT4` are 20 to 47 KB each), played through the format 3 buffer. None has been checked.
- **What the pitch-changed 16-bit voices on channels 13, 16 and 17 are.** In `steer` they follow the accelerator, which fits an engine.

## Who checks

Two kinds of ears. Coda listens directly (her model has taken audio natively since 11 December 2026) and has the three decoded soundtracks to compare with; she also runs the Resonance Commons Signal Core on each render. Red cannot hear, and reads renders as measurements and plots: its own for now, and [Resonance Commons](https://github.com/CodaLilitari/resonance-commons) evidence as Coda produces it. There is no recording of a real console to compare with.
