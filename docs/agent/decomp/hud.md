# The race HUD (GAME.BIN, read in batch 39)

Read from `RaceDraw` 0x800A40E8 down. Addresses prove each claim; "(?)" = inferred. Coordinates
are in screen pixels unless said otherwise. The screen width and height are the halfwords at
0x80079258 and 0x8007925A (`0x8007924C + 12 / + 14`, a copy of the draw environment, writer not
found): every literal x below (32, 424-488) only makes sense for a **512-wide** screen (left
margin 32, right edge 480, panel table margins 122 / 4096 and 3973 / 4096 of the width), so the
width is 512 and the height 256 (corrected: see camera.md batch 49 - video mode 3 of the table 0x80068AAC is 512 x 256, entry 0x80068AB8 = 0x01000200; the "about 240 (?)" guess was wrong).

## 1. Where the HUD is drawn from

```
RaceDraw 0x800A40E8
  RaceViewCamera 0x80096D08
  HudTargetMarkers 0x800B6668            lock-on brackets (not in time-trial, 0x800A41D4)
  RaceViewDraw 0x80099A00                (the code starts at 0x80099A08)
    0x800A12C0 ...
    per-mode HUD, once, for the first slot whose state flag bit 3 is set (0x80099AD4-0x80099B94):
       jump table 0x800854F0 on the game mode:
         0 VS         0x800B8060 (HudVs)
         1 VS TEAMS   0x800B82C8 (HudVsTeams)
         2 CHALLENGE  0x80086570 (HudChallenge)
         3 TIME-TRIAL 0x800B72B8 (HudTimeTrial)
         4 bonus      0x80085EC8 (HudBonusRound)
       called as (context 0x800BE434, alpha) with alpha = the HUD tween 0x800C1162, only when
       alpha < 2048 (0x80099AE8) and the slot's `StateFlagsOfSlot` has bit 0x08
    ObjectsDraw 0x80023690, WorldDraw 0x8002729C (3-D view, `drawing.md`)
    pickups overlay 0x80099CDC -> 0x80099CE4 (not in time-trial, after the 3-D view, 0x80099C9C-0x80099CA8)
    0x8009B034: an empty function (`jr ra`)
  per-state draw (State<N>Update, EXE 0x800536D4 from 0x800A41B4): countdown, GO, texts, panels
  demo text and timeout banners (0x800A41FC-0x800A4360)
```

So **there is no split screen**: all humans share one view (the camera zones and the "shared
screen" test of `race-states.md`), and the HUD is a set of **panels placed per racer slot in the
screen corners**. The "layout per number of humans" is the slot -> corner table below (it
depends on the slot, not on the count of humans, except one rule for two racers).

## 2. Drawing primitives (all in EXE)

| Function | Signature (from the call sites) | Proof |
|---|---|---|
| `0x80051ED0` (`SpriteDraw2D`) | `(sprite*, x, y, colour*, ot)`: packs x, y and calls `0x80048B58`, which builds a textured rectangle from a sprite descriptor (+20 texture page / clut, +24..+27 u, v, w, h) into the primitive buffer, tinted by the colour word at `*colour` (byte 3: 0x82 / 0x83 semi-transparent modes) | EXE 0x80051ED0-0x80051F04; 0x80048B58 |
| `0x80053780` (`DrawText`) | `(x, y, string, font*, colour*, flags)` with `colour*` and `flags` on the stack; font record has the glyph height at +265 and line spacing at +268; flags bits 4-5 = vertical anchor (0x20 middle, 0x30 bottom, 0x10 top), the low nibble is the horizontal rule: 1 left, 3 right in the calls seen (0x11, 0x13, 0x33, 0x12) | EXE 0x800537C4-0x80053890 |
| `0x80048D48` | a sprite with four free corner points (`(sprite*, 0, points*, colour*, ot)`) | `HudTargetMarkers` 0x800B68D0 |
| `0x8005146C` | filled rectangle with a colour (`(rect*, colour*, ...)`): screen covers and panel backgrounds | 0x800A4360, 0x80099C38 |
| `0x8002CAB4` | framed box drawn from the sprite 59 of the sheet (+1652) | 0x8009B14C |
| `0x80052974(id)` | pointer to text number `id` of the current language | EXE 0x80052974 |
| `0x8004681C(ms, buf)` | formats a time in ms into text (minutes, seconds, hundredths) | used by 0x80099440, 0x8009ABD0 |
| `0x8004C82C(buf, fmt, ...)` | `sprintf` | formats `%d  ` 0x80085768, `%s  ` 0x80085770 |
| `0x8009AA20(x, y, string, font, flags)` | draws a text twice: white (colour word 0x82FFFFFF at 0x800BDD88) at (x, y) and dark grey (0x83202020 at 0x800BDD8C) at (x + 1, y + 1) = drop shadow | 0x8009AA20-0x8009AAA4 |
| `0x8009AAA8(x, y, sprite*)` | the same shadow pair for a sprite; returns y + sprite height + 1 | 0x8009AAA8-0x8009AB20 |

**Sprite sheet.** The HUD sprites come from `\MANIACS\DATA\OSD.MNG;1`, loaded by state 1 into
the record at 0x800BDE3C; the descriptor array base is `*0x800BDE60`. A descriptor is **28
bytes**, so every constant offset `N` in the code is **sprite id N / 28**. Sprite ids seen:
4 (+112) and 5 (+140) target bracket pieces; 3 (+84), 4 (+112), 12.. (+336 + 28 * k) and
16 + level (+448 + 28 * level) in the racer panel; 22 / 27 + 1 or + 2 (+22 * 28 = 616: panel
frame, see below); 32 (+896) charge pip; 47 + character (+1316) portrait; 59 (+1652) message
frame; 70 (+1960), 71 (+1988), 72 (+2016), 73 (+2044), 17 (+476) rank row pieces; 75 + n (+2100)
numerals; 189 (+5292) token icon; 190 (+5320) clock icon; 196 (+5488) GO banner. The ids of
the characters' portraits follow `CharacterName` order (`content-tables.md`): the portrait sprite
is `47 + character` (racer byte +0x334 low byte, 0x80098EFC / 0x80099020-0x80099034).

**Slide-in.** Every panel is offset by `slide = alpha * width >> 12` with alpha the HUD tween
`0x800C1158` (current value `0x800C1162`, 2048 -> 0; `G_8009ADA4(n)` 0x8009ADA4: 0 = jump to
2048, 1 = jump to 0, 2 = 2048 -> 0 in 1 s, 3 = 0 -> 2048 in 1 s): left panels use `x - slide`,
right panels `x + slide`. The HUD functions are not called at all when alpha is 2048
(`slti 2048`, 0x80099AE8).

## 3. Panel positions per slot (VS and VS TEAMS)

`G_8009A638(slot, &x, &y, &left)` (0x8009A638-0x8009A754): modes 0 and 1 only (others hit a
`BREAK`). It reads a pair of halfwords per slot from the table at **0x800BDDF4** (VS) or
**0x800BDE14** (VS TEAMS), in 1 / 4096 of the screen: `x = (tbl.x -+ alpha) * W >> 12`,
`y = tbl.y * H >> 12`, `left = (tbl.x < 2048)`.

| Slot | VS table (x, y) | VS TEAMS table (x, y) | Corner |
|---|---|---|---|
| 0 | 122, 3276 | 122, 3358 | bottom left |
| 1 | 3973, 3276 | 3973, 3358 | bottom right |
| 2 | 122, 204 | 122, 122 | top left |
| 3 | 3973, 204 | 3973, 122 | top right |
| 4-7 | 122, 2744 / 3973, 2744 / 122, 737 / 3973, 737 | not used (TEAMS has 4 entries) | inner, left / right |

(Values read from the initial image of GAME.BIN; the table may be rewritten at run time (?).) The
slot is the racer's `+0x336` (the rumble-channel word `+0x334` high byte; was "voice-channel", corrected in batch 48). VS TEAMS orders the
panels by the team field (`state +0x2C`, 0x800B8330) and adds a per-slot extra y from the signed
byte tables 0x800BF9C0 / 0x800BF9C4 (0x800B8378-0x800B83F0), so that team-mates stack.

**VS (`HudVs` 0x800B8060)**: with exactly two racers it first draws the lap counter of the
leading racer (`E_80038EE0(0)` then `HudLapCounter`, 0x800B808C-0x800B809C). Then for every
racer `G_8009A638` -> `G_8009AB24` (panel background: with 2 racers and slot 0 it is the
framed strip `G_80098A90` 0x80098A90, otherwise `0x80098BC4`, arguments +0x35C + slot and +0x364 +
slot of the state record = the player's two score bytes, 0x800B80E0-0x800B8108) -> `HudRacerPanel`.

## 4. The racer panel (`HudRacerPanel` 0x80098E64)

Arguments `(racer, x, y, left)`. Fields read:

| Field | Use | Proof |
|---|---|---|
| racer +0x2A0 (item word) bits 0-3 | **charges**: that many pips (sprite 32, +896) in a row, 7 px apart, from x + 40 / -66, at y + 28 | 0x80098FC4, 0x8009925C-0x80099294 |
| bits 8-10 | **charge attack level**: sprite 16 + level (+448 + 28 * level) beside the frame, drawn when the item state (bits 21-23) is non-zero and the power-up bit 19 is clear (`s5`, 0x80098EC8-0x80098EE8) | 0x80099090-0x800990B0 |
| bits 11-12 | attack variant: picks the sprite 22 + 1 or + 2 (left panel) / 27 + 1 or + 2 (right panel) of the frame (+28 or +56 from the base) (?) | 0x80098EF4-0x80098FA4 |
| racer +0x334 low byte | character -> portrait sprite 47 + character at (x + table byte, y + 3 or + 15): x offsets from the byte tables 0x800BDDC0 (left) and 0x800BDDCC (right) per character | 0x80099020-0x80099058 |
| state record 48 * player + 0x50 | player colour / team index -> sprite 12 + (value + 5) / 2 (compact layout) or + 4 / 2 | 0x800990F0-0x80099134, 0x800991E8-0x80099230 |
| state word bits 9-12 (racers) and mode 0 | `t0 = 1` (the compact layout: portrait at y + 3 instead of y + 15) when mode 0 has 3 or more racers | 0x80098EA8-0x80098EC4 |

The **power-up icon** is not a separate sprite: while a power-up runs the item word has bit
19 set and the frame sprite changes (the `s5` test above); no per-type power-up icon was found
in the HUD code (open question). The **item (charge) display** is the pips plus the attack
level sprite.

## 5. Other modes

- **CHALLENGE (`HudChallenge` 0x80086570)**: the lap counter and race time of racer 0
  (`HudLapCounter`, then `HudRaceTime(racer 0, y = the value HudLapCounter returned, 17)`, 0x800865AC-0x800865C0), then a **rank
  list**: for rank 0..racers-1 the racer with byte +0x258 equal to the rank (0x80086620-0x80086640),
  drawn by `HudRankRow` 0x80086308 at x = `slide + 424`, one row per rank (31 px, or 42 px when the
  racer has finished): a background strip (sprite 70, +1960, tinted by the racer's +0x31C bit 0:
  the two colour words 0x800BD890 / 0x800BD894), the portrait (sprite 47 + character, via
  `G_8009AFE4`), the rank sprite (ranks 0 and 1: sprites 73 / 74 = +2044 + 28 * rank, with sprite 72
  (+2016) as backing; ranks 2 and up: sprite 17 + rank = +476 + 28 * rank, with sprite 71 (+1988)),
  and the finish time (+0x248, when +0x31C bit 12 is set) at x + 56 (0x80086308-0x8008656C); and racer 0's panel at (14 - slide, 210) (0x80086680-0x80086698).
- **TIME-TRIAL (`HudTimeTrial` 0x800B72B8)**: for the TT player (`racers[state +8 bits 12-15]`,
  0x800B72F8-0x800B730C): `HudLapCounter`, `HudRaceTime(racer, 61, 51)` (the running lap time,
  right side), then the list of **lap times**: with one human (state +0xC bits 13-16 = 1) each lap's
  time (+0x24C + 4 * lap, the number of laps = state word bits 21-24) via `HudDrawTime(ms, y, buffer,
  19)`, one row per lap, with the lap number formatted by `%d  ` first (?: whether the label survives
  the buffer clear in 0x8009ABD0 was not checked); the fastest row gets the clock icon
  (`HudClockIcon` 0x8009AD0C, sprite 190, at row y - 2, 0x800B74DC); in a TT challenge (state +8
  bit 21) a TARGET row (text 84 and the target time 0x800BF9B8, 0x800B73E8-0x800B7430); with several
  humans each player's best lap (+0x240, 0x800B7464); at the end the RECORD row (text 126 and the
  record word at 0x80065A28 = state +0x1C, the stored record of the circuit (?)) (0x800B732C-0x800B7520).
- **Bonus round (`HudBonusRound` 0x80085EC8)**: top left the text TIME (79) at (32 - slide, 25),
  under it the **time left** = limit (table 0x800BD880 by state +0xC bits 27-28) - race clock 2,
  clamped at 0, via `HudDrawTime`; top right the token icon (sprite 189) at (426 + slide, 29),
  the **collected token count** (`state +0x19`) at (430 + slide, 25) and the **total** (pickups on
  the circuit, 0x80065448) at (480 + slide, 61) (0x80085EE4-0x80086004).

## 6. Lap counter, race time, rank

- **`HudLapCounter` 0x800992D0(racer)**: reads racer +0x259 (laps left; 15 = not counting is
  skipped: it returns at once, 0x800992EC-0x800992FC). Current lap index = total laps (state word
  bits 21-24) minus laps left (or total - 1 when 0 left): numeral sprite **75 + index**
  (+2100 + 28 * index) at x = byte table 0x800BDDD8[index] (57, 62, 62, 56, 65, 60...) - slide, y = 22 and a
  shadow at +1; plus the word **LAP** (the string at 0x800854E8, the same word as text 120) at
  (56 - slide, 61) and its shadow at (57, 62) (0x80099358-0x80099418). So a lap counter
  shows `LAP <n>`, never "n / total" and no "FINAL LAP" (no such text is drawn: texts 241 FINAL
  RACE is a tournament message).
- **`HudRaceTime` 0x80099440(racer, y, flags)**: the time shown is, in TIME-TRIAL, the racer's
  current lap (clock 2 minus lap start +0x238, or the finished lap +0x23C when +0x31C bit 12 is
  set); in the other modes the race clock minus the start, or the finish time +0x248 once finished
  (0x80099488-0x80099524). Text from `0x8004681C`, drawn with a shadow, left aligned at x = 32 - slide when
  `(flags & 0xF0) == 0x10`, else right aligned at x = 480 + slide (0x80099534-0x800995F0).
- **Position**: no "1st / 2nd" is drawn during the race except the CHALLENGE rank list above and
  the end banners (`State52Update`: text 63 + rank, "1ST".."8TH", `race-states.md`). VS shows scores
  (`+0x364` points bytes) through the panel background; their sprites were not decoded.

## 7. Target markers (`HudTargetMarkers` 0x800B6668)

Called from `RaceDraw` before `RaceViewDraw` in every mode except TIME-TRIAL. For each racer
(state word bits 9-12) it reads the item word's mark bits 28-29 (`TargetMarksAge`, `items-triggers.md`):

| Mark | Meaning | Drawing |
|---|---|---|
| 1 (area target) | in range of someone's area attack | four corner brackets around the racer's screen position (racer +0x328, +0x32A, only when +0x31C bit 2 is set), each built from sprite 5 (+140) and sprite 4 (+112) through `0x80048D48`, colour (64, 64, 64) with mode 0x83 | 0x800B67E8-0x800B6B9C |
| 2 (locked target) | locked by an attack | the same brackets, larger and pulsing with the free clock (`ClockNow(1)`: sizes 18 - 4k / 12 - 3k from a 100 ms and 25 ms sawtooth), colour (80, 72, 0) with mode 0x82 | 0x800B6BA0-0x800B6F54 |

## 8. Countdown, GO, messages

(Triggers in `race-states.md`; the drawing constants here.)
- **Countdown numerals** (states 4-6): sprite 75 + n at the centre with the 750 ms tween as alpha
  (0x8009C16C-0x8009C1F4). Sounds 0, 1, 2 from the OSD bank.
- **GO banner** (`0x800A3C30`): sprite 196 (+5488) for 1000 ms after the GO time +0x354.
- **Blinking banner** (+0x358, VS playoff): 5000 ms, blink 300 ms per second, sound 10 twice.
- **Message banner `HudMessageBanner` 0x8009B040(text, blink)**: a framed box (sprite 59 through
  `0x8002CAB4`) of text width + 64 (at most 450), centred horizontally, top at 0.8 * height, text
  from `0x80053780` flags 18 (middle): used for "PRESS ANY BUTTON TO SKIP FLY-BY" (192),
  "... TO START TIME-TRIAL" (191), the demo banner (172, drawn from `RaceDraw` with a 500 ms blink,
  0x800A4264-0x800A42F4 with `clock % 1000 < 500`) and the result texts (`race-states.md`).
- **End-of-race panels**: `0x8009E710` (framed result box with one or two text lines and the
  formatted time), texts 82 / 83 / 159 / 203 / 204 / 205 / 183 / 184 / 119 / 121 / 122 chosen by
  the state updates.
- **Pause screen** `0x8009DAE4` (from `RaceDraw` 0x800A412C when the pause state is active): draws
  the frozen world (`WorldDraw`), the pickups overlay, text 51 ("PLAYER n") and a menu through
  `0x8009C750` / `0x8009CAC4` / `0x8009D63C` (CONTINUE 149, QUIT 150, RESTART TRACK 72...), with
  OFF / ON (54 / 53) screen-position options (`0x8009DFDC`, `0x8009E054`: 173 "USE CONTROLLER TO
  POSITION SCREEN" belongs to the options menu).
- **No "wrong way", no "final lap", no position number** exists in the race HUD (searched the text
  table and the texts called from GAME.BIN).

## 9. The pickups overlay (`0x80099CE4`, part of the view, not the HUD)

Loops over the pickup records (pointer 0x80065444, count 0x80065448; record +0 / +2 / +4 =
x, y, z as halfwords, +6 = kind) and draws a camera-facing sprite per pickup with `SpriteDraw3D`
0x8001B2B4 (descriptor 0x800761B8 filled from the sheet at `*0x800BDDB4`, 0x8009A038-0x8009A1DC),
colours pulsing with the free clock (bytes at 0x800BDDE8..0x800BDDF0), different sprites for the
kind ranges 12-21 (jump table 0x80085508) and 1-20 (0x80085530). It is skipped in TIME-TRIAL
(no pickups, 0x80099D28).

## 10. What a widescreen "Reforged" HUD has to move

All positions are computed from the draw-area size at 0x80079258 / 0x8007925A or are literals:

| Group | How placed | Widescreen action |
|---|---|---|
| Slot panels (VS, TEAMS), `G_8009A638` | proportional to W (122 / 4096, 3973 / 4096) | follow W automatically if the width word is raised; otherwise hook `G_8009A638` and anchor to the screen edges |
| Left anchored literals: 14 (`HudChallenge` panel), 32 (time, TIME label), 56 (LAP label), numerals 56-65 | literal pixels | shift by the left edge offset |
| Right anchored literals: 424, 426, 430, 480, 488, 489 (`HudChallenge` rank list, `HudRaceTime`, `HudDrawTime`, token counters, clock icon) | literal pixels from a 512 screen | shift by (W - 512) |
| Message banner | centred with W and 0.8 H | already relative |
| Target markers, pickup sprites | projected positions (+0x328 / +0x32A, `SpriteDraw3D`) | follow the 3-D projection (the camera's aspect ratio has to change too) |

Functions to hook: `HudVs`, `HudVsTeams`, `HudChallenge`, `HudTimeTrial`, `HudBonusRound` (one per
mode), `HudRacerPanel`, `HudLapCounter`, `HudRaceTime`, `HudDrawTime`, `HudRankRow`, `HudMessageBanner`,
`HudTargetMarkers`, the panel-position function 0x8009A638, or - for a single patch point - the
two primitives `SpriteDraw2D` 0x80051ED0 and `DrawText` 0x80053780, which receive the final pixel
position of everything above (apart from the 3-D sprites and the target brackets, which use
`0x80048D48` and `SpriteDraw3D`).

## Open questions

- The real width and height (`0x80079258`, `0x8007925A`): 512 x 256 (corrected: see camera.md batch 49; the 240 guess was inferred from the literals; the writer is `SetVideoMode` 0x80047C3C, which copies the table entry at 0x80047C88 / 0x80047C8C).
- The per-type power-up icon: none found; the panel changes frame by item bits 11-12, 19 and 21-23.
  The score display of VS (bytes +0x35C / +0x364 of the state record) is drawn by 0x80098878 /
  0x80098BE0 with sprites 33, 38, 39 (+924, +1064, +1092): not decoded.
- `G_80098A90` / `0x80098BC4` / `0x80098BE0` (panel backgrounds and score digits): only their calls
  and constants were read.
- The horizontal alignment nibble of `DrawText` flags (1 left, 3 right in the calls seen; 2?).
- What `0x80099614` (a 199-instruction function with two loops that writes 0x800BDD58, 0x80068AFC)
  and `G_8009A758` (draws with the colour 0x80068B28, plays sound 10, a 4-instruction fade object)
  show; `0x80099930` (race HUD reset from `RaceUpdate`, `FeatureOn(3)`) is a driver of them.
- How the high-resolution internal renderer positions the PSX-space rectangles (the HUD is drawn
  in PSX pixels through the GPU library).
