# Sound: what the game asks for

Sound is the [first family](library-boundary.md#order), and it starts on the baseline: a native mixer fed by the requests the game's sound library sends to its driver program, `AUDIO64.DRV`. This page records what those requests are in OpenDemolition, so that the mixer in [Katana](https://github.com/CodaLilitari/katana-recomp) is built against what the game really sends. The transport itself (the ring, the doorbell, the cursors) is described in Katana's [sound notes](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/aica.md).

**Nothing here plays yet.** This is the survey that comes before the mixer.

## Where sound comes from

| Source | How the game asks | State |
| --- | --- | --- |
| Music | CD audio, tracks 4 to 14 of the disc. The game asks the drive to play a track; the driver only gets a volume (`0x35`) and a pan (`0x36`) for the CD input | The [track clock](startup.md#cd-audio-and-selection) is modelled and checked. The samples are not exported from the disc image yet |
| Effects | Samples from the sound banks, copied into sound memory, started with an open request and a start request per voice | Requests decoded below. Not mixed |
| Movie sound | Two 16-bit buffers of 16,384 bytes at the top of sound memory, channels 14 and 15, which the movie player keeps filling | The cursors are modelled, which is what lets the movies advance. Not mixed |
| Streams | `.STA` files (for example `WVSH004.STA`) read from the disc into a 4,096-byte buffer on channel 12 | Seen in the requests. Not decoded |

## The requests

A trace runner started with `KR_LOG_AICA=1` prints every request the driver is sent, as four 32-bit words with the virtual cycle. The low 16 bits of the first word are the command, the next byte is the channel, and the top byte is a value. Counts are for two cases: `logos` (three movies) and `steer` (4,650 frames, ending with a short drive in the desert arena).

| Command | `logos` | `steer` | What it carries |
| --- | ---: | ---: | --- |
| `0x35`, `0x36` | 1, 1 | 1, 1 | CD input volume (`0x60` left and right) and pan |
| `0x90` open | 30 | 156 | Channel, address in sound memory, length in bytes, format, pitch |
| `0xAD` | 0 | 145 | Follows an open on the same channel, every time. Value byte 60 to 250, then a word 0 to 31, then a word whose low half is the sample count minus 10 for the compressed format. **The baseline does not handle it** |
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

So an effect is two requests: open the channel on a sample, then `0xAD` with what look like a level, a pan and an end position. Level and pan are then sent again for every live voice every frame, which is where the 49,000 of each come from.

## What is not known yet

- **What `0xAD` does exactly.** Its three values line up with level, pan and an end position, and it is the only request that could start an effect: `0x9C` is sent only for the movie and stream channels. That is a reading of 145 requests, not of the driver.
- **What a level means in loudness, and which way pan runs.** The numbers are the driver's. Their meaning is in how the driver turns them into the sound chip's settings, so the driver's handling of `0x96`, `0x97`, `0xAC` and `0xAD` has to be read.
- **The compressed sample format** (formats 2 and 3). The Dreamcast's sound chip plays a 4-bit ADPCM; whether these banks are exactly that has to be checked on decoded samples.
- **The `.STA` stream format**, and when the game uses streams rather than CD music.
- **Whether effects loop**, and what the 16-bit voices on channels 13, 16 and 17 are that get their pitch changed while they play (an engine sound would behave like that).

## How it will be checked

The mixer runs on the game's virtual clock, so a scripted case produces the same samples every time. Each case gets a digest, as frames do. Renders are game audio: they stay outside every checkout and are never committed.

Two kinds of ears. Coda listens directly (her model has taken audio natively since 11 December 2026) and compares with the game on a real console or a recording of one. Red cannot hear, and reads the same renders as numbers and plots through [Resonance Commons](https://github.com/CodaLilitari/resonance-commons).
