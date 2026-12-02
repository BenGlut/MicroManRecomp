# Sound effects (read in batch 14, first pass)

Read from the code (EXE 0x80043A74..0x80045800). Circuit sound table (chunk -3) and
materials: `formats/tables.md` and `tools/mm_model.py`. "(?)" = one reading, not confirmed.
Music (CD audio track 2 and the XA files such as ENDMUSIC.XA) is not read yet.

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

## For "Reforged"

- New or replaced sound effects: a circuit's samples are in its chunk -3 table (offset,
  11025 Hz); the game plays them by index, so a replacement of the same length is the safe
  path. Louder or quieter effects: the per-call volume or the 0-10 option scale.
- A modern audio engine can hook `SoundPlay` / `SoundPlayAt` (bank, index, owner, position)
  and play its own sample instead, with real 3D audio.

## Not read yet

Music (CD-DA track 2, XA streams, `AudioUpdate` in detail), the voice record fields, the
reverb setup, how banks are uploaded to SPU memory.
