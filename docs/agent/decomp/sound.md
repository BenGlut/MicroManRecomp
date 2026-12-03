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
| `SoundPlayId(id, channel, pitch)` 0x80044864 | 7 | **WRONG, corrected in Batch 48**: this is `VibrationStart(motors, player, ms)` (controller rumble), not a sound; `id = small motor << 8 \| large motor`, see Batch 48 |
| `AudioUpdate` 0x80043A74 | (from 0x80043EFC, called by `main` and `GameLoop`) | **WRONG, corrected in Batch 48**: this is the per-controller-port vibration update (`PadVibrationUpdate`): +0x39F is the VIBRATION option, 0x80052100 is the pad state read, 0x80078DC6 / 0x80078DC7 count the powered motors; no audio is touched |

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
(about 1 minute) is the fly-by music (code 15, `MusicPlay` at GAME.BIN 0x8009BB34; Batch 48).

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

## Batch 48: the sound engine

Method: disassembly of EXE 0x80043A74-0x80046DCC, 0x8002AA90-0x8002C5E0, 0x80039808-0x80039990,
GAME.BIN 0x800A46F8-0x800A4A5C, 0x800B3B70, 0x80094794, and every caller of `XaPlay`, `MusicPlay`,
`SoundPlay`, `SoundPlayAt` (scan of all 11 segments); MUNG sound blocks read with `tools/mung.py`.
"(?)" = inferred, not proved by code.

### 1. Corrections to the sections above

| Earlier statement | What is true | Proof |
|---|---|---|
| `AudioUpdate` 0x80043A74 fades music / effect volumes and calls CD / SPU | It is the **per-controller-port vibration update**, argument = port 0-7. 0x80052100 is the pad state read (`PadGetState`), not a CD call; 0x8005125C(-1) is the frame counter; 0x80078DC6 / 0x80078DC7 are "motors on" count / port mask, not volumes | port id 0-3 or (n-4)\|0x10 (0x80043A94-0x80043AA4, the multitap port ids), pad state jump table 0x80063F80 (7 states, 0x80043AD4-0x80043AF4), the motor command `0x800544FC(port, record, 2)` (`PadSetAct`, 2 bytes) at 0x80043CF4 and 0x80044484 |
| `SoundPlayId(id, channel, pitch)` 0x80044864 plays a sound | It starts a **rumble pulse**: `VibrationStart(motors, player, ms)`; `motors = small << 8 \| large`, 0 stops | stores `id >> 8` and `id` into bytes +0 / +1 of the per-port record 0x80078DE8 + 16 * port (0x80044924-0x80044930, same as `VibrationSet` 0x80044840), end time = ms clock + duration (0x8004493C-0x80044948) |
| `RacerVoice` 0x800B3B70 plays a voice line from table 0x800BF050 | It starts a **rumble pulse** from that table (the table is vibration strengths, not sound ids); same for `RacerSoundPlay` 0x8003917C (raw motors / ms from the caller). The racer "stops its sound" in states 18/19 etc. is `VibrationStart(0, ...)` = rumble off | decode of the table below; the callee is 0x80044864 |
| `+0x39F` "voice option, or vibration?" | **VIBRATION option**, one bit per player / port. Open question closed | FRONTEND toggle title text "VIBRATION" (`frontend.md`), tested by `PadVibrationUpdate` before it sends the motor bytes (0x80043BFC-0x80043C0C), tested by both rumble entry points (0x800B3BBC-0x800B3BD0, 0x800391C4-0x800391D4) |
| voice record `+2 u8 (255 = free)` | +2 is the per-voice **fade multiplier** (255 = full level); a voice is free when the SPU key status says idle, not by +2 | 0x80044D0C-0x80044D18, 0x80045924 |
| MUSIC2 channel 7 not referenced | It is the fly-by music (code 15 = file 1, channel 7) | GAME.BIN 0x8009BB34 `MusicPlay(15)` |

### 2. Vibration driver (EXE 0x80043A74-0x80044A18, 0x800B3B70)

This block sits in the middle of what looked like the sound code; none of it is audio.

| Address | Role | Proof |
|---|---|---|
| `PadVibrationUpdate(port)` 0x80043A74 | reads the pad state; when the pad is in the stable state and the option bit is set for the port, sends the 2 motor bytes of the port record to the pad with `0x800544FC(port, record, 2)` (an actuator set-up call with the 2-byte template 0x800687CC, flag 0x4 of record +2, is made once first); when the option bit is clear or the pad is gone, clears the record and the budget bits (read in outline) | 0x80043AAC-0x80043D78, 0x80043CF4, 0x80044480 |
| `VibrationPowerBudget(port)` 0x80043DCC | **power budget 60 shared by all pads**: small motor on costs 10 (flag bit 0 of record +4), large motor costs 20 and only counts when its strength is above 30; returns -1 when it does not fit | 0x80043DF4-0x80043EB8 (`addiu v1,v0,10`, `slti v0,v1,61`, `addiu v1,v0,20`, `sltiu v0,v0,31`) |
| `VibrationFrame` 0x80043EFC | per frame over the 8 ports: runs the update, rotates which pads get the motors when the budget is short (indices 0x80078DB8, 0x80078DBA, 0x80078DBC, 0x80078DBE), and cuts a pulse that has run 15000 ms (0x80044418) (?) | 0x80043F1C-0x80044790; rotation logic only partly read |
| `VibrationInit` 0x800447AC | clears the 8 port records and the budget counters | 0x800447D4-0x80044818 |
| `VibrationSet(motors, port)` 0x80044840 | sets the two motor bytes of a port | 0x80044854-0x8004485C |
| `VibrationStart(motors, player, ms)` 0x80044864 | starts a pulse if the port has none, or the running one ends before the new one would; stores `now + ms` | 0x800448A0-0x80044948 |
| `VibrationStopAll` 0x80044974 | motors 0 for ports 0-7 and applies | 0x80044988-0x800449A8 |
| `VibrationIsOn(player)` 0x800449DC | first halfword of the port record non-zero | 0x80044A04-0x80044A0C |
| `RacerRumble(racer, line)` 0x800B3B70 (was `RacerVoice`) | human racers only (+0x31C bits 0 and 10 clear, per-player word at state + 0x3C + 0x30 * index zero, vibration bit of the player's port set) | 0x800B3B80-0x800B3BD0 |

Rumble table at GAME.BIN 0x800BF050, one word per line: **bit 0 = small motor on, bits 1-8 = large motor
strength 0-255, bits 9+ = duration in ms** (bits 25-31 are shifted away by the code and carry junk in some
entries) (0x800B3BE4-0x800B3C0C). Decoded: lines 0-2 = 90 / 150 / 250 large for 250 ms (bump strength, matches
`items-triggers.md`), 3 = 100 / 250 ms, 4 = 150 / 700 ms, 5 = 80 / 250 ms, 6 = 120 / 250 ms, 7-9 = small + 250
large / 700 ms, 10 = small only / 1700 ms, 11 = 50 large / 1700 ms, 12-13 = small + 50 / 1700 ms, 14 = 100 /
250 ms, 15 = 200 / 250 ms, 16-17 = small + 50 / 700 ms, 18 = small + 150 / 1200 ms, 19 = small + 250 / 1200 ms,
20 = 250 / 700 ms, 21 = small + 200 / 1200 ms, 22 = 100 / 250 ms, 23 = small / 250 ms, 24-25 = 150 / 1200 ms,
26 = 250 / 1200 ms, 27 = 100 / 1700 ms, 28 = 150 / 1200 ms, 29 = 70 / 250 ms (pickup), 30-31 = 100 / 700 ms,
32 = 200 / 700 ms, 33 = 150 / 700 ms, 34 = 100 / 700 ms (start boost level 1 / 2 use lines 31 / 32). Lines 0-34 decode
cleanly with only the four durations 250 / 700 / 1200 / 1700 ms; what follows line 34 looks like other data.

Callers (`RacerRumble` line): 0x80093960 / 0x80093970 start boost 31 / 32; 0x800986DC 29; 0x800A80B8 / 0x800A801C
23; 0x800AE1FC 34; 0x800B95FC 22; others pass 3-7, 21 (see `items-triggers.md` for the events). Raw calls
`RacerRumbleRaw(racer, 256, 500)` at GAME.BIN 0x8008FC04 and `(racer, 50, 100)` at 0x800A8524: id 256 = small
motor only.

The per-port vibration bit is **EXE 0x80065A0C + 0x39F** (bit = port for `PadVibrationUpdate` and `RacerRumble`
(player record byte +0x4A), bit = player index for `RacerRumbleRaw`, 0x800391C4-0x800391CC).

### 3. Sound banks

- A bank is `{u32 entries pointer, u32 count, u32 SPU base}` stored at +24 / +28 / +32 of the MNG record by
  the chunk parser (`0x8003C570`, chunk -3: entries = payload, count = chunk count, SPU base = the loader
  descriptor's +4; -1 there means "no sound" and the bank is zeroed), 0x8003C6A0-0x8003C6D8.
  Entry `i` = `{u32 offset in the MUNG sound block, u32 sample rate}` (matches `mung.sound_table`).
- Banks in use: **race OSD bank** at 0x800BDE68 (from OSD.MNG, `race-states.md`); **circuit bank** pointer at
  0x80065288 = record 0x80065108 + 24 (set by 0x80028C70 at the circuit load, 0x80028CD0); **racer bank**
  at racer +0x370 (copied from the creation descriptor, 0x80034AF8; used by `SoundPlayAt` at GAME.BIN 0x80094820
  and PRERACE 0x800C2F0C); **racer loop bank** at 0x80068294 (0x80039860); menu banks: FE.MNG / MEMOIRS.MNG,
  CHARSEL, TRACKSEL, TOURNSEL, RESULTS, PRERACE each play their own MNG sounds with `SoundPlay` (bank
  addresses in each overlay, e.g. TRACKSEL 0x80090880, RESULTS 0x800C528C).
- Sound block census (read with `tools/mung.py`): GAME circuits 7-73 sounds at 11025 Hz (both data copies
  identical), FE.MNG and MEMOIRS.MNG 9 sounds (8000-22050 Hz, same 462512-byte block), CHARSEL / TRACKSEL 9,
  PRERACE 9 (one entry has rate 0), OSD.MNG 27 (8000 / 9500 / 11025 Hz), RESULTS.MNG and TOURNSEL.MNG 4
  (same 10288-byte block), RETRO.MNG 10 at 8000 Hz (entry 0 only), VEHICLES.MNG 8 entries of 1-3 sounds,
  and **every character set has 12 sound blocks of 14-25 sounds at 8000 Hz (some also 11025 Hz)**, identical in
  RIDE.GC, RUN.GC, RUNSL.GC and SKATE.GC. DEMOLOGO, SCRIPT and WORLD.MNG have no sound.
- **Upload to SPU RAM: not found** (see open questions). The code only shows that a voice starts at
  `SPU base + entry offset` (0x80044E00-0x80044E1C), so the block must be in SPU RAM at the descriptor's
  address by then.

### 4. How a sound plays

`SoundInit` EXE 0x80044AB4 (called from 0x80047224): `SpuInit` (0x80054E98), `SpuInitMalloc(16)` (0x800546CC),
reverb off (0x80054D68 / 0x80054DC8 with 0) (?), clears the 24 voice records, sets the option defaults music 10,
effects 10, stereo 1 (0x80044B40-0x80044B50, block 0x80078EF0), and `SpuSetCommonAttr` with master volume 16383
(0x80044B54-0x80044B88).

`SoundPlay(bank, owner, index, priority, voiceHint, flags, volume)` 0x80044F84 (stack args from +16):

1. needs a bank and `index < count` (0x80044FC4-0x80044FE0);
2. `SoundVoiceAlloc(owner, priority, voiceHint, address, flags)` 0x80044BA0 returns a voice 0-23 or -1:
   flag 0x08 and an owner match on the hint voice reuses it (retrigger), 0x04 = same owner and same sample
   address (hint voice or any), 0x02 = any voice with the same sample address, 0x01 = hint voice already on this
   address, else the first voice whose SPU key status is idle (`SpuGetAllKeysStatus` 0x80054CDC), else **steal the
   lowest-priority voice (oldest on a tie), only when the new priority is not lower** (0x80044D30-0x80044DA4);
3. flag 0x08 again: `0x80046734` finds a voice of this owner already playing this sound; if so only its
   volume is reset (`0x80045774`) (0x80045020-0x80045058);
4. volume (0-16383) is scaled by the effect option byte: `volume * effects / 10` for each side
   (0x80045080-0x800450DC, multiplier 0x66666667 = divide by 10); flag 0x20 starts it muted;
5. `SoundVoiceStart` 0x80044DC0: start address = SPU base + entry offset, **pitch = rate * 4096 / 44100**
   (`rate << 12` times 0xBE37C63B, high word >> 15, 0x80044E40-0x80044E68), fixed ADSR constants, reverb off
   for the voice, key on (0x80054B1C(1, mask));
6. the voice record (28 bytes at 0x80078EF8 + 28 * v) gets: +0 volume, +2 = 255 fade, +3 priority, +4 position
   pointer (0 for `SoundPlay`), +8 / +0xA the **unscaled** left / right volume, +0xC start time (ms clock
   0x8004A5A0(1)), +0x10 SPU start address, +0x14 base pitch, +0x16 pitch step, +0x17 flags (low bits 0x6F of the
   call flags: 0x10 positional, 0x20 muted, 0x80 pitch pending), +0x18 owner (0x80045110-0x800451DC).
   The call returns the voice number.

`SoundPlayAt(...)` 0x8004542C = the same plus a position pointer (flag 0x10): pan and level come from
`SoundDistancePan(volume, vec, &left, &right)` 0x8004521C: distance = sqrt(dx2 + dy2 + dz2); **silent beyond
8192; linear fall-off from 2048 to 8192** (`volume -= volume * (d - 2048) / 6144`) (0x80045288-0x800452D8);
direction = atan2(-dx, dz) & 0xFFF; with the stereo option off both sides get the same level (0x800452F4-0x80045310),
otherwise left / right gains are taken from the sine table at 0x80017CC0 by the angle (0x80045314-0x80045408).
The position is first moved into listener space with 0x80023384 and the camera matrix at 0x800702A0
(0x80045A04-0x80045A20). `SoundFrameUpdate` 0x80046068 (from GAME.BIN 0x800A4020, once per race frame) frees finished
voices (`0x80045B74`) and, for every voice with flag 0x10 and a position pointer, recomputes the pan, so moving
sources follow the camera (0x800460A0-0x800461BC).

Other voice functions (all take an owner so that only the sound's owner can touch it; owner 0 = anyone):
`0x80045870(owner, voice, left, right)` set volume with option and fade; `0x80045774` same for both sides and
clears the muted flag; `0x80045DE8` re-apply the stored raw volume; `0x800459B0` re-pan from a new position;
`0x80045C38(owner, voice, step)` pitch shift in 12.12 semitones, limited to +-24, from a 49-entry ratio table at
0x800687D0, base pitch times ratio (0x80045C58-0x80045D14); `0x80045D30` applies pitch changes flagged 0x80;
`SoundStop` 0x80045F9C volume 0, key off, record reset; `0x800466D8` is a voice still keyed on.

### 5. Volume options

- State block bytes +0x3A8 music, +0x3A9 effects, +0x3AA stereo, +0x3AB (unknown) are copied as one word to
  0x80078EF0 by **`SoundOptionsApply(&state+0x3A8)` 0x80045EE4** (0x80045F00-0x80045F14). It then sets the music
  volume (`0x80046624`) and, if effects or stereo changed, re-applies all 24 voices (0x80045F48-0x80045F84).
  Callers: FRONTEND 0x80089EB4 / 0x80089FA4 (the option sliders), GAME.BIN 0x8009D764, 0x8009DA74, 0x800A3098.
- **Effects volume**: multiplier `option / 10` on every voice (0-10 scale) at start and at every re-apply
  (0x80045080-0x800450DC, 0x80045904-0x80045978).
- **Music volume**: `0x80046624(option)` = `option * 32767 / 10` on both CD channels through `0x8002C148`
  (the CD audio volume write 0x8005123C). With the stereo option 0, both channels get `(left + right) / 2`, i.e.
  mono (0x80046658-0x80046668, 0x8002C154-0x8002C198). So "STEREO" affects both the music mix and the effect pan.
- Music volume reaches the CD / XA path only; there is no separate music SPU channel.

### 6. Music (CD-XA) and where it plays

Engine (EXE): `XaPlay(path, 0, channel, loop)` 0x8002C1D4 queues a CD task (type 5 = play once, **6 = loop**:
0x8002C25C-0x8002C264); the sector handler `0x8002C560` ends the stream on the end-of-channel sector, restarts
it with the same arguments for type 6 (0x8002C5FC-0x8002C608) or lets the queue go on for type 5.
`XaSetChannel` 0x8002C334 = CD `Setfilter` (command 13) with file 1 and the new channel (0x8002C350-0x8002C364).
`XaStop` 0x8002BCFC = calls 0x80050738(0), sets the CD volume to 0 (0x8005123C(0, 0)), `Setmode` (command 14) with mode 0x80, state 3 (0x8002BD04-0x8002BD94).
`XaIsPlaying` 0x8002C2D8 = task state not idle and type 5 or 6 (0x8002C2F4-0x8002C31C).

`MusicPlay(code)` GAME.BIN 0x800A46F8, `code = file << 3 | channel`, `file` 0 or 1 (MUSIC1 / MUSIC2), channel 0-7.
Quirk: **when a different file is already playing it only stops it** (0x800A476C-0x800A4778) and records the new
code; the new music starts at the next call. `MusicStop` 0x800A47D4 = `XaStop`. All GAME.BIN calls use loop = 1.

| Music | Where it is started | Proof |
|---|---|---|
| circuit music (MUSIC1 / MUSIC2, byte per circuit at GAME.BIN 0x800BE45C) | `RaceGoStart` (GO) via `MusicPlayForCircuit` 0x800A47F4, index = current circuit (0x8002FCA0) | 0x800A3B54, 0x800A480C-0x800A4820 |
| **MUSIC2 channel 7**, fly-by | state 3 (not TT): `MusicPlay(15)`; stopped at the end of state 3 | 0x8009BB34, 0x8009C4AC |
| ENDMUSIC ch 0, once | SCRIPT overlay `0x80088334` (the ending) | 0x8008835C (a2 = 0, a3 = 0) |
| ENDMUSIC ch 1, once | TRACKSEL grid entry when the single-human test `0x80043948` is true, after silencing the previous voice (`0x80045774`) (?) | 0x8008E4DC-0x8008E524 |
| ENDMUSIC ch 2, loop | TRACKSEL unlock announcement when a **character** is newly unlocked (state +0x34C bits 0-3 = values 1, 2, 4, 8) | 0x8008D424-0x8008D450, table 0x8009088C walk 0x8008D2F0-0x8008D328 |
| ENDMUSIC ch 3, loop | same when a **circuit** is newly unlocked (bits 4-7 = 16, 32, 64, 128) | 0x8008D458-0x8008D484 |
| ENDMUSIC ch 4, loop | RESULTS: failure / lose jingle | 0x800C4310, 0x800C4454 |
| ENDMUSIC ch 5, loop | RESULTS: success / win jingle | 0x800C4354, 0x800C44CC |
| (nothing) | unlock bits 256 and 512-4096 (features) start no XA | 0x8008D388-0x8008D3EC, 0x8008D4B4 |

Dead code: `0x800A48E8` (MUSIC2 channel 1) and `0x800A49A4` (MUSIC2 channel 0) are complete music starters with
no caller, pointer or constant referring to them in any of the 11 segments.

**No CD-DA and no menu music**: no `Play` command (CD command 3) is issued by constant anywhere (the CD control
calls with a constant command use 13 Setfilter, 14 Setmode, 27 ReadS only); FRONTEND, CHARSEL, TOURNSEL,
MEMOIRS and INTRO contain no `XaPlay` / `MusicPlay` call. Menus and the title therefore have sound effects only
(each overlay's own bank), plus the movies. Track 2 of the disc is not used by the program.

### 7. Files on the disc that make sound

| File | Content | Played by |
|---|---|---|
| `MUSIC1.XA`, `MUSIC2.XA` | 8 interleaved XA channels each (race music) | `MusicPlay` (races, fly-by) |
| `ENDMUSIC.XA` | channels 0-5 used (jingles and the ending) | `XaPlay` from SCRIPT, TRACKSEL, RESULTS |
| `INTRO.STR`, `CODELOGO.STR` | intro movies | INTRO.BIN (strings 0x80084B48, 0x80084B60); audio inside the movie stream (?) |
| 12 character movies (`PROJECTX`, `TOXIN`, `ROACH`, `DYNAMO`, `MAWMAW`, `BEATBOX`, `PYRA`, `WALDO`, `MESME`, `TWISTER`, `VORTEX`, `V4` `.STR`) and `SHOWREEL.STR` | | SCRIPT.BIN (strings 0x800874E8-0x80087600); audio inside the stream (?) |
| `TRACK/*.GT` (41) | circuit sound block + chunk -3 (7-73 sounds, 11025 Hz) | `SoundPlay` / `SoundPlayAt` with the circuit bank |
| `DATA/OSD.MNG` | 27 race sounds (countdown, GO, warnings...) | race code, bank 0x800BDE68 |
| `DATA/*.GC` (RIDE, RUN, RUNSL, SKATE) | 12 character sound sets, 14-25 sounds at 8 kHz | racer bank +0x370: `RacerCharSound` 0x80094794 (?) |
| `DATA/VEHICLES.MNG` | 8 entries with 1-3 sounds | racer loop sounds via 0x80068294 (?) |
| `DATA/FE.MNG`, `MEMOIRS.MNG`, `CHARSEL.MNG`, `TRACKSEL.MNG`, `TOURNSEL.MNG`, `RESULTS.MNG`, `PRERACE.MNG`, `RETRO.MNG` | menu / screen sound effects | each screen's overlay |

### 8. Racer sounds (what was found)

- Engine / locomotion loop: `0x80039808(racer, volume)` plays `SoundPlayAt(bank 0x80068294, owner racer,
  index = byte table 0x80068338[racer +0x17C], priority 128, flags 0x50 = positional + 0x40, volume, position racer
  +0x19C)` and keeps the voice in racer +0x180; `0x80039894` stops it (0x80045F9C); a negative table byte
  means no loop (0x80039818-0x80039880). `0x800398D4` / `0x8003992C` are `SoundPlayAt` wrappers on the same bank
  (priority 128 and 84).
- **Character sound**: `0x80094794(racer, index, force)` (GAME.BIN) plays sound `index` of the racer's own bank
  (+0x370) at the racer (priority 1, flags 0x14, volume 16383), at most once per 2500 ms unless forced (last
  time in racer +0x3A0, 0x800947B0-0x800947D0, 0x800948A4), and with feature 10 (NANOMANIACS, `frontend.md`
  section 4) on shifts the pitch up by 7-10 steps instead of -1..2 (random, 0x80094828-0x8009489C) (?). Indices
  seen from callers: 0, 1, 2, 4, 5, 6, 7, 21. Role of each index (hit, jump, attack... voice) was not read.
  There is **no per-character table of voice lines**: the sets are the 12 character sound blocks above.

### 9. For "Reforged"

- Vibration is fully table driven: edit the 35 words at GAME.BIN 0x800BF050 (small flag, large strength, ms).
  A host with real rumble can hook `VibrationStart` 0x80044864 / `VibrationSet` 0x80044840 instead of the pad
  motor call 0x800544FC.
- A modern audio path can hook `SoundPlay` / `SoundPlayAt` (bank, owner, index, priority, flags, volume,
  position) as before; the voice limit (24) and stealing rules are in `SoundVoiceAlloc`.
- Music: `MusicPlay` and `XaPlay` carry file, channel and loop, enough to replace CD-XA by files; the fly-by uses
  MUSIC2 channel 7, the jingles use ENDMUSIC channels 0-5.

### 10. Open questions

1. How a MUNG sound block gets into SPU RAM. The type 3 loader (0x8002B7B0) streams the VRAM tiles through
   `LoadImage` (0x8003C794) and reads the next sectors with `CdGetSector` (0x8005101C) into scratch buffers
   0x800762BC / 0x800762C0 (0x8002BA30-0x8002BA58), with no SPU write in that path; the SPU low level write
   (`SPU:T/O` string 0x800648E8, function 0x80058664) is only reached through a pointer. Who writes descriptor
   +4 (SPU base) was not found either (the static descriptors 0x8006512C, 0x80068A80 hold -1).
2. Reverb: set-up calls 0x80054D68 / 0x80054DC8 with 0 at boot, no later use seen; the voices have reverb off.
3. Which character sound index is which event; whether `RacerCharSound` is the only user of the character bank
   (the PRERACE screen also plays it, 0x800C2F0C).
4. Audio inside the `.STR` movies (assumed XA-ADPCM interleaved by the movie player, not read).
5. `VibrationFrame` rotation rules (0x80043EFC) and the 15000 ms limit were read only in outline.
6. State byte +0x3AB (fourth byte of the option block copied to 0x80078EF3): no reader seen.
7. The setter of voice flag 0x80 (pending pitch) and the callers of `0x80046448` / `0x800464F8` / `0x800461E0`.

### Batch 50 note: SPU upload (open question 1)

Partial answer, negative: the SPU transfer layer of the EXE is the standard SDK one. `SpuWrite` is
`0x80058B58` (a1 = size; if the transfer mode word is 0 it starts the DMA through the sub-command
dispatcher `0x800588D0` with commands 2, 1, 3 (start address, mode, data), else it calls the manual FIFO
write `0x80058664` (string `SPU:T/O`)); the DMA completion callback is `0x80058814` (registered at
0x80058388 through `0x800602D8`). **Nothing calls `SpuWrite`**: no `jal` to 0x80058B58 / 0x80058664 /
0x800588E0 in the EXE or in any of the 10 overlays, no data word holding those addresses, no `lui/addiu`
constant forming them (only `0x80058814` is formed, at 0x80058388). So the bank upload does not go
through a direct `SpuWrite` call in the shipped code paths read so far; where the MUNG sample block
reaches SPU RAM is still unknown (a call through a computed pointer, or the data being sent by another
transfer routine, were not found). The voice side (start address = SPU base + entry offset) is unchanged.
