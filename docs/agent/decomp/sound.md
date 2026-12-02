# Sound effects and music (batches 14 and 15)

Read from the code (EXE 0x80043A74..0x80045800). Circuit sound table (chunk -3) and
materials: `formats/tables.md` and `tools/mm_model.py`. "(?)" = one reading, not confirmed.

## Sound bank

`{u32 entries, u32 count, u32 SPU base}`; entry `i` is 8 bytes starting with its offset in
the bank's SPU memory (sample at SPU base + offset). A circuit's bank comes from chunk -3
(11025 Hz samples).

## Playing a sound

| Function | Callers | What |
|---|---|---|
| `SoundPlay(bank, owner, index, group, ...)` 0x80044F84 | 99 | checks `index < count`, takes a free voice (`SoundVoiceAlloc` 0x80044BA0, -1 = none), entries with flag 0x08 retrigger the voice the owner already plays (0x80046734, 0x80045774); volume = requested x the sound option (0x80078EF1, 0-10) / 10; starts the voice (`SoundVoiceStart` 0x80044DC0) and records it |
| `SoundPlayAt(...)` 0x8004542C | 30 | the same with a position: `SoundDistancePan` 0x8004521C (distance with FixMul and Sqrt, direction with atan2) gives volume and left/right balance |
| `SoundPlayId(id, channel, pitch)` 0x80044864 | 7 | `id = bank << 8 \| sound`; used by `RacerVoice` (`items-triggers.md`) with the racer's voice channel (+0x334 >> 8) |
| `AudioUpdate` 0x80043A74 | (from 0x80043EFC, called by `main` and `GameLoop`) | per frame: fades the music / effect volumes (0x80078DC6, 0x80078DC7), voice option bits (+0x39F), CD / SPU calls (0x8005125C, 0x80052100) (?) |

Voices: 24 SPU voices, state at 0x80078EF8 + 28 * voice: +0 u16, +2 u8 (255 = free (?)),
+8 / +0xA volume left / right, +0x18 owner (the object that asked, so it can stop or
retrigger its own sound).

## Music (batch 15)

All music is CD-XA streamed from 3 files, each with **8 interleaved channels** (sector
subheader: file 1, channel 0-7; audio sectors: stereo, 37.8 kHz, 4-bit ADPCM). One channel
plays at a time; about 5 minutes per channel (5,500-5,900 sectors x 0.053 s), MUSIC2
channel 7 about 1 minute. Track 2 of the disc is CD audio but no code path to it was found.

| File | Used for |
|---|---|
| `MUSIC1.XA`, `MUSIC2.XA` | race music: one byte per circuit at GAME.BIN 0x800BE45C, `(file << 3) \| channel` (`content.py music`, test `test_circuit_music`) |
| `ENDMUSIC.XA` | channels 1, 2, 3: TRACKSEL (circuit select and Challenge grid); 4, 5: RESULTS (after a race, win or lose (?)); SCRIPT: the ending |

| Function | What |
|---|---|
| `XaPlay(path, 0, channel, 1)` EXE 0x8002C1D4 | opens an XA file and plays one channel (last argument: loop (?)) |
| `XaSetChannel(channel)` 0x8002C334 | switches channel inside the file already playing (no reload) |
| `XaStop` 0x8002BCFC, `XaIsPlaying` 0x8002C2D8 | |
| `MusicPlay(code)` GAME.BIN 0x800A46F8 | `code = (file << 3) \| channel`: same file playing -> `XaSetChannel`, else builds `\MANIACS\MUSIC%d.XA;1` and `XaPlay`; remembers file and channel at 0x800BE458 / 0x800BE459 |
| `MusicPlayForCircuit` 0x800A47F4 | the circuit's byte from the table (race start, 0x800A3AD4) |

Race music by circuit: 3 STRAIGHT N MARROW = MUSIC1 channel 0, 12 RETRO BOOST = MUSIC2
channel 0, the 4 bonus tracks = MUSIC2 channel 5; 12 circuits use MUSIC2, and the 41 circuits
share 14 of the 16 channels (`content.py music` for the whole list). MUSIC2 channel 1 is
played by GAME.BIN 0x800A48E8 (reached through a pointer, role not known); MUSIC2 channel 7
(about 1 minute) is not referenced by the code read so far.

## For "Reforged"

- **New music**: a circuit's music is one table byte (file and channel): pointing it at
  another channel is a one-byte mod; a new song needs an XA channel of the same format
  (an XA encoder, or a native audio hook on `MusicPlay`).
- New or replaced sound effects: a circuit's samples are in its chunk -3 table (offset,
  11025 Hz); the game plays them by index, so a replacement of the same length is the safe
  path. Louder or quieter effects: the per-call volume or the 0-10 option scale.
- A modern audio engine can hook `SoundPlay` / `SoundPlayAt` (bank, index, owner, position)
  and play its own sample instead, with real 3D audio.

## Not read yet

`AudioUpdate` in detail, the menu music (FRONTEND has no XA path: CD track 2? (?)), the
voice record fields, the reverb setup, how banks are uploaded to SPU memory.
