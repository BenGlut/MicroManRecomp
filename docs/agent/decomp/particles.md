# Particles and small visual effects (batch 52)

PAL SLES-01921. Every claim has the address that proves it. "(?)" = role inferred, not
established. Segments: EXE = main executable (always resident), GAME.BIN = race overlay.

Counters: **described** = what the code touches, **understood** = role in the game
established from the code.

## 1. Corrections to earlier notes

- `ParticlePoolCreate` / "the pool 0x80068190 holds 100 x 56 bytes" (`helpers.md`) is wrong.
  The 100 x 56-byte pool at [0x80076630] is the **AI hint pool**: `AiHintPoolCreate`
  0x80033A84 creates it (`0x8004C3F8(100, 56)`, stores 0x80076630) and the function
  named `ParticlePoolFree` 0x80033AB0 frees it (`0x8004C47C(pool)`). Proposed name
  `AiHintPoolFree`. 0x80068190 is the **type descriptor of particle emitters** (section 2).
- The "pool 0x80078088 (object type 3)" of `EffectSpawn` (`items-triggers.md`) is the type
  descriptor **0x80068088** (`lui 0x8007; addiu -32632` at 0x80030CF0-0x80030CF4); it is
  passed to the same generic object allocator 0x800524F4 as the emitters.
- `drawing.md` tree line "0x80039AA8: a recursive list of 16-byte items (particles?)":
  0x80039AA8 is the **s16 tween update**, called by `ParticleUpdate` for the four s16
  tweens at particle +0x94/+0xA4/+0xB4/+0xC4 (0x8003CC40-0x8003CC64). It is not a draw pass.
- The "dust" of `locomotion.md` (landing, footstep, 0x80090128-0x80090164, 0x800909B8) is
  **sound only** (`RacerSoundAt` 0x800398D4 = `SoundPlayAt` on the racer bank, call at
  0x80090178; footstep sound by material at 0x80090BC0). The visible dust is **effect 2**
  (section 6), attached at 0x80090C20.
- Materials chunk 14, bytes 12-14 "r g b" = dust colour is confirmed: effect 2 start reads
  `lbu 12/13/14` of the material record (0x800A5B24-0x800A5B50). Byte 15 "particle" is not
  read by the particle system (no call chain from `ParticleSpawn` reads it); the locomotion
  code reads it for the water test (`locomotion.md`).

## 2. The generic object system that carries particles (EXE)

| Piece | Address | What it does (proof) |
|---|---|---|
| `ObjectPoolCreate(count, size, clock)` | 0x8005249C | size forced to >= 28 (0x800524A0-0x800524AC); creates the pool with `0x8004C3F8`, stores it at [0x8007F750] and the clock id at [0x8007F754] (0x800524B8, 0x800524C4) |
| call | `GameLoop` 0x800474C0 | `(200, 400, 0)`: **200 objects of 400 bytes**, shared by emitters, particles and effect objects (`EffectSpawn`) |
| `ObjectCreate(typeDesc, a1, a2)` | 0x800524F4 | takes an item with `0x8004C56C(pool)`, clears bits 24, 25 and 27-31 and sets bit 26 of +4, stores the type descriptor at +24 and, when a1 is not 0, obj+28 at +20, else the third argument (0x80052540-0x80052578), returns the object |
| `ObjectStart` (?) | 0x800525F8 | `+4 = (+4 & 0x07FFFFFF) \| 0x08000000 \| 0x01000000` (state field bits 27-31 := 1, first-run bit 24) |
| `ObjectEnd` | 0x80052598 | sets bit 25 of +4 (end requested) |
| per-frame passes | `GameLoop` 0x80047570 (start pass 0x80052628), 0x80047590 (update pass 0x80052654), 0x800475E4 (draw pass 0x80052680, skipped when the byte at 0x80068A9C is not 0 (?)), 0x800475EC (end pass 0x800526AC) | each pass walks the pool with `0x8004C6A8(pool, callback)` and calls slot +0 (start, 0x80052700), +8 (update, 0x80052350), +0xC (draw, 0x800527A4), +4 (end, 0x80052800) of the object's type descriptor |

Object header: +4 flags (bit 24 = first run, 25 = end requested, 26 = active, bits 27-31 =
state), +8 time of the last pass, +0xC / +0x10 frame step values, +0x18 type descriptor,
+0x1C = 2 for emitters and particles (3 for effects), **payload from +0x20** (the "record"
pointers returned to callers).

## 3. Emitters: `ParticleSpawn` (EXE 0x800313C4)

`ParticleSpawn(kind, type)`: kind < 27 and type < 33 or it returns 0 (0x800313D8, 0x800313F0);
allocates an object of descriptor **0x80068190** (0x800313FC-0x80031404), `ObjectStart`,
and returns the payload (obj + 0x20) after initialising it (0x80031420-0x800315C4). The
caller then patches the record. Descriptor 0x80068190: +0 `E_80031F1C` (start: calls the
**kind preset** `table 0x800680B8[flags & 0x3F]`, 0x80031F28-0x80031F4C), +8 `0x800315F4`
(update), no draw. Emitters are drawn by nothing: they only create particles.

Emitter record (payload; offsets from 0x800315F4 and the presets):

| Off | Meaning | Proof |
|---|---|---|
| +0x00 flags | bits 0-5 kind, 6-11 particle type, 16 active (set at spawn, 0x80031514), 17-18 follow mode of the emitter, 19 position jitter from [+0x3C], 20 spread the particles along the path, 21 emit only after moving >= +0x4E, 22-23 follow mode given to the particles (their bits 11-12), 24-26 blend field given to the particles (their bits 19-21), 27 one-shot (life := 0 after the first emission), 28 give each particle a colour tween copy of +0x74 | 0x80031668-0x80031E94 |
| +0x04 life ms | 0x7FFFFFFF = endless; decremented by the frame time, the emitter ends (`ObjectEnd`) at <= 0 | 0x80031648-0x80031668, 0x80031E98-0x80031EAC |
| +0x0C..0x14 / +0x18..0x20 | current / previous emission position (s32 x3); previous := current after each emission | 0x80031E64-0x80031E78 |
| +0x24 interval ms, +0x28 next time | next emission at now + interval | 0x80031E54-0x80031E60, 0x8003182C-0x80031840 |
| +0x2C / +0x2E / +0x30 | base velocity of the particles (s16 x3; presets put the vertical part in +0x30, negative = up (?)) | 0x80031B10-0x80031B70 |
| +0x32 / +0x34 / +0x36 | random velocity spread: `RandSigned() * spread` per axis | 0x80031B10-0x80031B70 |
| +0x38 follow pointer (modes 1-3): 1 = three s32 copied as they are, 2 = same divided by 32, 3 = pointer to a record with matrix, position at +0x14..0x1C | 0x800316C0-0x80031788, 0x8003C9C4 caller |
| +0x4C count | low nibble = base count, high nibble = random extra (`rand mod`), bits 8-11 copied into particle flag bits 22-25 | 0x80031890-0x800318EC, 0x80031E08-0x80031E20 |
| +0x4E (s16) | minimum travelled distance between emissions (flag bit 21); with bits 20+21 the count is distance / this value | 0x80031808-0x80031888 |
| +0x50 (s16) | position jitter amplitude (random +-4095 scaled) | 0x80031A90-0x80031B04 |
| +0x52 (s16) | copied to the particle +0xE0 (floor height for landing, flag bit 13) | 0x80031DB0-0x80031DBC |
| +0x54 particle life ms | copied to the particle +4 unless 0x7FFFFFFF (default set by `ParticleSpawn`, 0x80031498) | 0x8003193C-0x8003194C |
| +0x58 | copied to the particle +0x70 (a pointer the particle follows: its flag bits 11-12) | 0x80031918-0x80031920 |
| +0x5C, +0x60, +0x64, +0x68 | copied to particle +0x28..+0x34: **the sprite descriptor pointer** and three extra pointers (animation frames) | 0x80031DD8-0x80031DFC |
| +0x74 | colour (3 bytes) copied into the particle colour tween when flag bit 28 | 0x80031E24-0x80031E40 |

The 27 **kind presets** (table 0x800680B8, kinds 5, 13 and 14 are empty) are the old
`ObjKind<N>Preset`. They fill the record (interval, velocity, spread, count, distance, particle
life) and are, therefore, **emitter shapes**, not particle kinds. Proposed names
`EmitterKind<N>Preset`. Values (ms / s16 units):

| Kind | Interval | Velocity (z) | Spread xyz | Other | Used with |
|---|---|---|---|---|---|
| 0 | 20 | -163 | 32 | by distance (bit 21), min move 204 | speed trail (0,0) |
| 1 | 150 | -32 | 20 | by distance, min move 40 | pickup sparkle (1,1), V4 (1,15) |
| 2 | 50 | 0 | 20 | by distance, min move 20 | none seen |
| 3 | 50 | 0 | 143 | by distance, min move 61 | state 34 (3,3), (3,5), stun (3,30), shrink (3,9), TWISTER (3,0) |
| 4 | 20 | -122 | 0 | spread along path (bit 20), min move 204 | start boost (4,4) |
| 6 | 10 | | | hook `E_800325B8` (burst countdown) | none seen |
| 7 | 50 | -143 | 81 / 81 / 40 | one-shot | (7,8), (7,0), characters V4 TWISTER MAW MAW ROACH |
| 8 | 50 | -20 | 122 / 122 / 20, vy 163 | one-shot | MAW MAW, TOXIN (8,8) |
| 9 | 50 | 0 | 81 / 81 / 40 | one-shot | (9,18), BEATBOX (9,17) |
| 10 | 150 | -286 | 81 / 81 / 40 | | TOXIN (10,19) |
| 11 | 50 | -614 | 286 / 286 / 40 | one-shot | TOXIN (11,8) |
| 12 | 0 | +409 | 0 / 0 / 122 | | (12,21) |
| 15 | 20 | -5529 | 614 / 614 / 1228 | particle life 1500 | DOB module 18 (15,24) |
| 16 | 20 | -491 | 409 / 409 / 204 | particle life 240, jitter 102 | circuit objects (16,25) |
| 17 | 10 | -122 | 0 | spread along path, min move 40 | (17,26), PYRA and MAW MAW |
| 18 | 20 | +1638 | 81 / 81 / 1638 | particle life 1000 | none seen |
| 19 | 100 | -2048 | 40 / 40 / 409 | spread along path, min move 40 | blast wave hit (19,27) |
| 20 | 30 | -1638 | 1024 / 1024 / 409 | particle life 1000 | (20,28), PYRA |
| 21 | 10 | 0 | 0 | by distance, min move 40 | blast wave start (21,16), PYRA |
| 22 | 100 | -204 | 204 | particle life 1000, jitter 1638 | (22,29) |
| 23 | 50 | 0 | 81 | | none seen |
| 24 | 300 | -409 | 327 / 327 / 40 | spread along path, min move 40 | (24,20) |
| 25 | 100 | 0 | 0 | min move 40 | none seen |
| 26 | 20 | -2457 | 20 / 20 / 204 | one-shot, particle life 500 | (26,24) |

Notes: "one-shot" = flag bit 27 (the emitter ends after its first emission,
0x80031E7C-0x80031E94). Values are the constants the preset functions write (existing notes in
`symbols.toml`); the meaning of a negative vertical velocity as "up" is inferred from sparks
and trails using it (?).

## 4. Particles (EXE)

`ParticleCreate(type)` **0x8003C9C4** (called only by the emitter update, 0x80031900):
refuses when the live counter [0x800687A4] is 150 or type > 32 (0x8003C9D8-0x8003C9F4),
allocates an object of descriptor **0x80068794** (0x8003C9F8-0x8003CA04), sets type in flag
bits 0-5, life +4 := 0x7FFFFFFF, clears the three vector tweens and four s16 tweens, counter
+1 (0x8003CB68-0x8003CB78). The counter is decremented in `ParticleUpdate` when the particle
dies (0x8003CDBC-0x8003CDD4). **So at most 150 particles are alive** inside the 200 shared
objects.

Descriptor 0x80068794: +0 `0x8003D068` (start: calls the per-type **start hook**
`0x80068608[type]`, 0x8003D070-0x8003D09C), +8 `0x8003CB9C` (update), +0xC `0x8003CE24`
(draw).

Particle record (payload; the offsets are payload offsets, a tween is a block with its
current value at +8..):

| Off | Meaning | Proof |
|---|---|---|
| +0 | time of the last update | 0x8003CE04 |
| +4 | life ms, particle ends at <= 0 | 0x8003CC1C, 0x8003CD98-0x8003CDAC |
| +8 flags | bits 0-5 type, 10 move (position += velocity * dt), 11-12 follow mode, 13 stop at floor, 14 landed, 15 follow active, 16 rotation tweens drive the angles, 17 gravity, 19-21 blend field, 22-25 emitter count bits | 0x8003CCB8-0x8003CD94, 0x8003CE3C-0x8003CE54, 0x80031DC4-0x80031E20 |
| +0x0C | sprite descriptor pointer (hook sets it from +0x28) | 0x8003DB78-0x8003DB84 |
| +0x10..0x18 | drawn world position (s32) | 0x8003CEB0-0x8003CF98 |
| +0x1C..0x20, +0x24 | angles (s16 x3) and size (the size tween current value) copied each frame when flag bit 16 | 0x8003CD1C-0x8003CD4C |
| +0x38 tween (vector) | position (current at +0x46..+0x4A) | `ParticleCreate` 0x8003CB24, emitter 0x80031B04-0x80031B0C |
| +0x54 tween (vector) | velocity (current at +0x62..+0x66); +0x66 += gravity * dt when flag bit 17 | 0x8003CC9C-0x8003CCB4 |
| +0x74 / +0x84 / +0x94 / +0xA4 | s16 tweens: size, angle x, angle y, angle z | 0x8003CC30-0x8003CC64 |
| +0xB4 | colour tween (r g b at +0xBC..0xBE) | 0x8003CC6C |
| +0xC8 | 32-bit tween whose current value is the **fourth colour byte** passed to the sprite (129, 130 or 131 in the hooks) (?) | 0x8003CC74-0x8003CC78, 0x8003D000 |
| +0xE0 | floor height | 0x8003CD68 |
| +0xE4 | gravity (s16), 4096 by default (0x8003CB00) | 0x8003CC9C |
| +0xE6 | depth bias passed to `SpriteDraw3D` as its third argument (signed byte, -4 default, -8 for type 16) | 0x8003CB84, 0x8003D00C |
| +0xE8..+0xFC | cluster data: +0xE8 / +0xEA radii, +0xEC flags (low nibble = number of extra sprites, up to 6), +0xF8 start time, +0xFC duration of the morph | 0x8003D0B4, 0x8003D2D4 |

**Drawing** (`ParticleDraw` 0x8003CE24): when the follow flag is set the position comes from
the followed pointer (modes 1-3 as for emitters), else from the position tween; then the per
type **draw hook** `0x80068710[type]` is called if present, otherwise one sprite is drawn:
`SpriteDraw3D(&payload[0xC], colour word {r, g, b, +0xC8 byte}, depth bias, 0)`
(0x8003CFA8-0x8003D010). The only draw hook is **`ParticleClusterDraw` 0x8003D4BC**, used by
types 1-4, 8, 10-15, 17-19, 24, 28-31: it draws the main sprite and then up to 6 more at
random offsets around it (0x8003D548-0x8003D5E4). The offsets are made by
`0x8003D0B4` (random +-radius A / radius B, 6 bytes per point at +0x100..) and morphed over
time toward new ones by `0x8003D2D4`. Sprite descriptors are 28 bytes (`hud.md`) taken from
the **sprite sheets** [0x800BDDB4] (set by `G_8009A93C` 0x8009A93C, offsets 0 = sprite 0,
+56 = sprite 2, +84 = sprite 3; the file is not identified) and [0x800BDE60] (the OSD sheet,
`hud.md`: +168 = sprite 6, +224 = 8, +252 / +280 / +308 = 9 / 10 / 11).

**Update** (`ParticleUpdate` 0x8003CB9C): once per frame (skipped on the "first run" call):
life -= dt, updates the position, velocity, size / angle, colour and fourth-byte tweens,
integrates the velocity into the position, applies gravity, stops at the floor, kills at
life <= 0, and calls the per-type **update hook** `0x8006868C[type]` (0x8003CDD8-0x8003CE00).

### 4.1 The 33 particle types

Hook tables (33 entries each): start 0x80068608, update 0x8006868C, draw 0x80068710. The
sizes and colours below come from a straight-line reading of the start hook (branches not
followed, so types with random choices show "random"). `size a->b ms` is a `TweenStart16`;
`colour` a `ColorTweenStart`. All types are semi-transparent sprites (fourth byte 129-131).
The sprite picture itself is not chosen by the type: the caller puts the sprite descriptor
in the emitter (+0x5C), so one type draws different pictures for different callers.

| Type | Start / update hook | Draw | What the start hook sets | Spawned by (kind, type) |
|---|---|---|---|---|
| 0 | 0x8003D604 / 0x800406E8 | single | random size from 102, random colour to black; ends when its colour fade is over | speed trail (0,0), (7,0) |
| 1 | 0x8003DAF0 / 0x80040704 | cluster | size 61 -> 20 in 1000 ms, colour (96,96,96) -> (96,0,96) in 400 ms, then fades to black (2-stage update) | pickup sparkle (1,1) |
| 2 | 0x8003DD38 / 0x800407C8 | cluster | size 40, colour (96,96,96) -> (0,0,128) | none seen |
| 3 | 0x8003E04C / 0x80040A38 | cluster | size 20 -> random in 1000 ms, colour (48,48,0) -> black, velocity tween 1000 ms | state 34 (3,3) |
| 4 | 0x8003DE5C / 0x80040950 | cluster | size 20 -> random in 1000 ms, colour (48,48,0) -> (32,32,0) | start boost (4,4) |
| 5-7 | none | single | defaults only (no hooks) | (3,5) in state 34 only |
| 8 | 0x8003E3A4 / 0x8003E4FC | cluster | blend byte 129, size 20 -> ..., colour tween 1500 ms | (7,8) x3 |
| 9 | 0x80040C28 / 0x80040CBC | single | size 16 -> 49 in 800 ms, colour (32,32,32) -> (16,16,16); update lowers the vertical speed by 163 per frame | shrink (3,9) |
| 10 | 0x8003E708 / 0x80040CD0 | cluster | size 16 -> 49 in 800 ms, colour (255,r,0) -> black in 1000 ms; update raises it by 163 and bounces (x 0.4) on landing (flag 14) | none seen |
| 11 | 0x8003D824 / 0x800406E8 | cluster | size 327 -> ..., colour (72,72,72) -> black, blend 131 | none seen |
| 12 | 0x8003D98C / 0x80040EF4 | cluster | size 286 -> ..., colour (72,72,72) -> black, blend 131 | none seen |
| 13 | 0x8003F198 / 0x80040F58 | cluster | morph 1000 ms, size 20 -> ... in 1500 ms, colour (80,0,0) -> black | none seen |
| 14 | 0x8003F66C / 0x80040F58 | cluster | morph 1500 ms, size 40 -> ... in 1500 ms, colour (16,16,16) -> black, blend 131 | none seen |
| 15 | 0x8003DC00 / 0x8004088C | cluster | size 71 -> 0 in 1000 ms, colour (64,64,64) -> (64,0,0) in 500 ms | none seen |
| 16 | 0x8003ED04 / 0x8003EEA8 | single | colour (0,10,200), size 20 -> 245 in 1000 ms, depth bias -8, random values | blast wave start (21,16) |
| 17 | 0x80040470 / 0x80040FB0 | cluster | size 30 -> 0, gravity 1638, blend 131; update bounces | none seen |
| 18 | 0x800400E8 / 0x80041024 | cluster | size 40, gravity 1638, blend 131, colour from its own current to black | (9,18) |
| 19 | 0x80040264 / 0x8004105C | cluster | angle y 0 -> 4096, size 20, colour (48,48,48) -> black | none seen |
| 20 | 0x8003FEA8 / 0x80040F90 | single | random size and colour; update spins angle y by 5 per frame | (24,20) |
| 21 | 0x800410A4 / 0x8004112C | single | size 16 -> 49 in 800 ms, colour (0,16,32); **update attaches effect 65 (splash) and ends** (call `0x800AB908(0, 65)` in the hook) | (12,21) |
| 24 | 0x8003E28C / 0x80040A70 | cluster | colour (32,48,72), size from the emitter | (26,24) |
| 25 | 0x80040A9C / 0x80040B50 | single | colour (32,32,32), random values | (16,25) x2 |
| 26 | 0x8003E82C / 0x80040B64 | single | size 40 -> ... in 300 ms, colour -> black in 300 ms | (17,26) |
| 27 | 0x8003E9A0 / 0x80040D54 | single | size -> ... in 500 ms, colour -> black in 500 ms | (19,27) |
| 28 | 0x8003EB38 / 0x80040E18 | cluster | colour -> (255,255,0) in 200 ms (yellow), then 500 ms fade | (20,28) |
| 29 | 0x8003F044 / 0x80040E84 | cluster | size 4 -> ... in 1000 ms, colour (16,16,16) -> ... in 1500 ms | (22,29) |
| 30 | 0x8003FD44 / 0x80040EF4 | cluster | size 40, colour (72,72,72) -> black, blend 131 | stun (3,30) |
| 31 | 0x80041094 (stub) / 0x8004109C (stub) | cluster | nothing | none seen |
| 32 | 0x800405D0 / 0x800411E0 | single | colour (32,48,96) | none seen |

"Colour (r,g,b)" is the tween start value; black = (0,0,0). Types 22 and 23 have no hooks
and are never spawned. The blue colours of types 24 and 32 (and 16) suggest water (?), the
red / yellow of 10, 13, 15 and 28 fire or sparks (?); the sprite shown is chosen by the
caller (see 5).

## 5. Who spawns which emitter (GAME.BIN, all 21 `jal 0x800313C4`; no EXE or overlay caller)

All `ParticleSpawn` callers were found by scanning every segment. Only GAME.BIN spawns
particles.

| Site | Function | (kind, type) | Context, with proof |
|---|---|---|---|
| 0x80098670 | `RacerUpdate` 0x800982D4 | (1, 1) | **pickup collected**: right after the pickup sound (0x80098664) and before the pickup rumble line 29 (0x800986DC); emitter life 250 ms (+4), interval 150 ms (+0x24), follows the racer position (+0x19C), sprite = OSD sheet +168 (0x800986A0-0x800986D4) |
| 0x80092190 | 0x80092110 | (0, 0) | **speed trail emitter held at racer +0x3A4**: only when speed (+0x120) >= 480, +0x31C bit 2, not on circuit 17 and locomotion (+0x17C) != 5 (0x80092124-0x80092178); follows racer +0x184, sprite sheet 0xBDDB4 +56 / +84, jitter scales +0x40..+0x44 = 819 / 901 / 983 and +0x46..+0x4A = 204 by the movement mode argument (0x80092260-0x800922F4); five callers inside `RacerSpeedUpdate` (0x800902D4, 0x800904B4, 0x80090648, 0x80090780, 0x800908B0). Freed by `RacerSplashRelease` 0x80093C34 (`ObjectExpire`) unless locomotion is 4 |
| 0x8009388C | `RacerStartBoost` 0x80093800 | (4, 4) | **start boost** exhaust: emitter life 750 ms (+4 = 0x2EE), sprites sheet 0xBDDB4 +56 and OSD +252 / +280 / +308 (0x800938BC-0x80093920) |
| 0x800A581C / 0x800A58D4 | `State34FxStart` 0x800A57C0 | (3, 3) and (3, 5) | effect 61 of control state 34 (`power-ups.md`): 330 ms interval, particle life 3000 / 5000 ms, follow racer +0x190 |
| 0x800A6D24 | effect 8 start 0x800A6B94 | (26, 24) | fall reason 5 (via `FallEffectStart`): one-shot burst of the blue puff (type 24), life 100 ms, particle life 500 ms, sprite 0xBDDB4 +0 (0x800A6DC0-0x800A6DCC) |
| 0x800A6F58 | effect 11 start 0x800A6DE8 | (9, 18) | fall reason 6: one-shot burst of type 18, sprite 0xBDDB4 +0 (0x800A7004) |
| 0x800A7138 | `StunEffectStart` 0x800A7088 | (3, 30) | effect 63 (stun above the racer): interval 500 ms (0x800A7190), sprite 0xBDDB4 +56 |
| 0x800A7814 | `BlastWaveEffectStart` 0x800A75D0 | (21, 16) | effect 62 start: emitter of type 16 (blue, growing 20 -> 245), OSD sprites +252 / +280 (0x800A7868-0x800A7870) |
| 0x800A7EA4 | `BlastWaveHitRacer` 0x800A7E48 | (19, 27) | victim of the blast wave: life 800 ms (0x800A7EC0), particle life 800 ms |
| 0x800A86B8 | effect 13 start 0x800A84DC | (7, 8) | fall reason 7, sprite 0xBDDB4 +0 (0x800A872C) |
| 0x800AB588 | effect 10 start 0x800AB354 | (7, 0) | fall reason 4, life 1000 ms (0x800AB5BC), sprites 0xBDDB4 +56 and +84 |
| 0x800ACC68 | effect 14 start 0x800ACC20 | (7, 8) | fall reason 13 |
| 0x800AF064 | `PowerUp2EffectUpdate` 0x800AE580 | (17, 26) | power-up type 2 (head form): endless emitter (+4 = 0x7FFFFFFF), particle life 300 ms |
| 0x800AF48C | same | (20, 28) | lobbed projectile landing: life 250 ms, particle life 800 ms (yellow type 28) |
| 0x800AFC14 | `ShrinkEffectUpdate` 0x800AFB88 | (3, 9) | shrink power-up hop: life 400 ms, interval 50 ms, particle life 800 ms (0x800AFC38-0x800AFC48) |
| 0x800BAC1C | `RaceObjType5Draw` 0x800BABE4 | (22, 29) | circuit object type 5, OSD sprite +224 (0x800BAC84) |
| 0x800BB024 / 0x800BB148 | `RaceObjType2Slot0` / `Slot8` | (24, 20) | circuit object type 2: interval 900 ms, particle life 8000 ms, sprite sheet +56 / +84 |
| 0x800BB3E4 | `RaceObjType6Draw` 0x800BB3AC | (16, 25) | circuit object type 6, sprite sheet +0 |
| 0x800BBFAC | `G_800BBF7C` 0x800BBF7C | (12, 21) | falling drops: interval 2000 ms, sprite sheet +0; the type 21 particles attach the splash effect 65 on landing |
| 0x800BD664 | 0x800BD630 (table 0x800C0448) | (16, 25) | same as type 6 draw |

**Character and circuit modules** (`SA_BIN.MNG`, `DOB_BIN.MNG`; scanned with `tools/re/mngcode.py`
payloads; addresses are the module link addresses 0x800C9878..):

| Module | Site | (kind, type) |
|---|---|---|
| V4 (SA 0) | 0x800CD410 | (1, 15) |
| TWISTER (SA 2) | 0x800C9A38, 0x800CB56C, 0x800CCAE4 | (7, 8), (3, 0), (3, 0) |
| PYRA (SA 5) | 0x800C98C4, 0x800C9F74, 0x800CA66C | (21, 16), (17, 26), (20, 28) (same three as the GAME.BIN blast wave) |
| BEATBOX (SA 6) | 0x800CB448 | (9, 17) |
| MAW MAW (SA 7) | 0x800C99B0, 0x800C9E4C, 0x800CA608, 0x800CB6A0, 0x800CB818 | (8, 8), (7, 8), (8, 8), (17, 26), (?, 16) |
| ROACH (SA 9) | 0x800CA55C, 0x800CBB90, 0x800CBFC8 | (7, 8) x3 |
| TOXIN (SA 10) | 0x800CA044, 0x800CA834, 0x800CAA60 | (11, 8), (10, 19), (8, 8) |
| PROJECT X (SA 11) | 0x800CD494 | (9, 18) |
| circuit object module DOB 18 | 0x800CA53C, 0x800CBCD0 | (15, 24) x2 (the drain sequence of `items-triggers.md`, row 18) |

VORTEX, MESME, WALDO, DYNAMO (SA 1, 3, 4, 8) and the other DOB modules spawn no particles.

What is **not** a particle: footstep and landing "dust" (sounds, section 1), the wake and
splash of the jet-ski (effects 65 and 67, `power-ups.md`), pickup sprites (`PickupsDraw`
0x80099CE4, drawn directly with `SpriteDraw3D`).

## 6. Race effects 0-15 (GAME.BIN effect set 0x800BEF28)

The set header at 0x800BEF28 = {start table 0x800BE9D8, end 0x800BED08, update 0x800BEAE8,
draw 0x800BEBF8, timer 0x800BEE18, id range 0x00-0x43}. `RacerEffectAttach(racer, id)`
0x800AB908 -> `EffectSpawn` 0x80030C9C (id < 68). Fall effects 1 and 8-15 come from
`FallEffectStart` 0x80093AF8 (table 0x800853C0, `power-ups.md`); the others are attached as
below. All fall effects start with `RacerStopMotion`, a reaction animation, a rumble and set
racer +0x31C bit 23 (0x800000); their update ends them (life +4 := 0) when the control state
machine (0x800BE434) leaves the fall states (the `StateGet` calls at 0x800AC6FC, 0x800A6960,
0x800AC4B4, 0x800AC878, 0x800ACA58, 0x800A8764, 0x800ACD10, 0x800ACE2C).

| Id | Start / update / draw / end | Attached by | What it is |
|---|---|---|---|
| 0 | 0x800AC0AC / 0x800AA99C / 0x800AC1F0 (empty) / 0x800AC1F8 | `State20Enter` 0x800B07E0 (a1 = 0, just after `RacerModelOrient`) | **re-entry pop**: stretches the racer's head (part 1) with two s16 tweens (to 6144 in 350 ms, to 8192 in 200 ms), a 300 ms colour tween and sound 6 at the racer (0x800AC0AC..); the end resets racer +0x304 to 57 (114 with `FeatureOn(10)`, then x 1.8 on the jet-ski, `E_80039988` 0x80039988) |
| 1 | 0x800ABEDC / 0x800AAC50 / 0x800AC02C (empty) / 0x800AC034 | `FallEffectStart` reasons 0, 1 | **fall squash and stretch**: life 950 ms (0x800ABEF4), head scale tweens 4096 -> 3686 and 4096 -> 4915 in 200 ms, colour (0,0,0) -> (24,24,24) in 300 ms, sound 7 at the racer; same shape as effect 0 |
| 2 | 0x800A5978 / 0x800AD160 / 0x800A5BB4 / none | `RacerSpeedUpdate` 0x80090C20 when +0x320 bit 9 is set and the material bytes +0x377 and +0x375 differ (0x80090BF0-0x80090C18) | **footstep dust puff**: effect +0x104 = `MaterialGet(racer +0x377)` and life 1000 ms (0x80090C34-0x80090C54); start places it at part 9 or 12 when racer +0x31C bit 2 is set (the part is chosen by the effect's +0x10C bits 16-17 = racer +0x320 bit 3, 0x80090C58-0x80090C70), else at the racer position (+0x184 / 32) shifted 20 units sideways of the heading +0x13E (0x800A5978-0x800A5AEC); colour = material bytes 12-14 (**dust colour**, 0x800A5B1C-0x800A5B54); a second tween (128,0,0) -> 0 over the life; update ends when that fade is over (0x800AD160); draw = one `SpriteDraw3D` sprite of the OSD sheet: id 7, **197 for racer byte +0x334 = 7, 198 for 4** (0x800A5BC4-0x800A5BEC), size 20 or 40 (`FeatureOn(10)`) |
| 3 | 0x800ABB94 / 0x800ABC98 / 0x800A8F4C / 0x800ABD58 (`RacerEffectUnlink`) | function 0x800B4E84 (inside the attack start code, called by `RacerItemGive` 0x800B3DA4, 0x800B53AC with life 500 or 100 ms) | **attack indicator type A (?)**: 3-D polygon fan drawn with `Sprite3DBegin/Point/Colour` x6, colour tweens, linked in racer +0x2AC (cleared by the end) |
| 4 | 0x800ABD74 / 0x800ABE00 / 0x800A88DC / 0x800ABEC0 (`RacerEffectUnlink2`) | 0x800B4E84 (0x800B5174) | **attack indicator type B (?)**: like 3, 8 polygon points, linked in racer +0x2AC |
| 5 | 0x800ACF04 / 0x800AD004 `StunAreaUpdate` / 0x800A4A60 / none | race object type 1 (`RaceObjType1Draw` 0x800BAEC8, `RaceObjType1Slot8` 0x800BAF94) | **stun area**: stuns racers inside (`items-triggers.md`); a 3-D ring of 10 points |
| 6 | 0x800AD17C / none / 0x800A5CDC / none | no attach site found | a flat disc flash (?): size tween 40, one colour tween, fields +0xFE = 12, +0xFC = 341; same draw as 8 and 9 |
| 7 | 0x800AC2B0 / 0x800AC36C / 0x800AB610 / none | `State20Exit` 0x800B0B60 (a1 = 7, right after the 3000 ms untargetable time +0x28C is set) | **re-entry protection aura (?)**: lasts while the racer is in the re-entry states (update reads the control state at 0x800AC36C), colour tweens 300 ms, polygon draw; its timing matches the 3 s untargetable window |
| 8 | 0x800A6B94 / 0x800AC6FC / 0x800A5CDC / 0x800AC810 | `FallEffectStart` reason 5 | fall (trigger codes per `items-triggers.md`): animation 43, head size tween 204 in 750 ms and colour tween 750 ms, `MaterialGet` (floor colour, 0x800A6C90-0x800A6CB0), sound, particle (26, 24) |
| 9 | 0x800A6730 / 0x800A6960 / 0x800A5CDC / 0x800AC490 | reason 3 | fall (triggers per `items-triggers.md`, or a drop of >= 6145 units, `race-states.md`): three size tweens (400, 800, 50 ms), colour tweens 850 / 50 ms, `MaterialGet`, two sounds (0x800A6730-0x800A68A4), rumble 7 |
| 10 | 0x800AB354 / 0x800AC4B4 / 0x800AC608 / 0x800AC6F4 (empty) | reason 4 | fall (a drop of >= 1229 units, `race-states.md`): `RacerModelTilt`, tweens of 2000 / 2300 ms, `MaterialGet`, sounds, particle (7, 0), draw = two `SpriteDraw3D` from the sheet 0xBDDB4 |
| 11 | 0x800A6DE8 / 0x800AC878 / none / 0x800AC900 | reason 6 | fall (trigger codes per `items-triggers.md`): animation 25, `VecScale`, particle (9, 18), sound |
| 12 | `FallBurnEffectStart` ... | reason 10 | burnt look (`power-ups.md`) |
| 13 | 0x800A84DC / 0x800A8764 / none / 0x800ACB9C | reason 7 | fall for trigger 48: animation 25, rumble 50 / 100, parts 1 and 13 moved with `NodeSetPosition` (update, 0x800A8764) (head and one part detach (?)), particle (7, 8) |
| 14 | 0x800ACC20 / 0x800ACD10 / none / 0x800ACD50 (empty) | reason 13 | fall for trigger 30: animation 27, rumble 21, particle (7, 8) |
| 15 | `FlattenEffectStart` ... | reason 8 | flattened (`power-ups.md`) |

Effect ids 3, 4, 6, 7 are the least certain; 0, 1, 2 and 8-15 are tied to their attach sites.

## 7. Helpers named or confirmed here

- `BiosRand` EXE 0x8004A09C: `t2 = 0xA0; t1 = 0x2F; jr t2` = BIOS call A(0x2F) `rand`.
- `RandSigned` EXE 0x8003D028: `(rand & 0x7FFF) >> 3` with a random sign: +-4095.
- `E_8003A89C` -> `Vec16TweenSet(tween, vec3)`: sets from, current and to of a 3 x s16 tween
  (+8/+14/+20) to the vector, duration 0 (0x8003A89C-0x8003A928).
- `0x8003A92C` = `Vec16TweenStart(tween, from*, to*, ms)` (used by hooks of types 3, 13, 14;
  arguments read from the calls, body not read).
- `SpriteDraw3D(desc, colour*, depth bias, matrix or 0)` 0x8001B2B4: the third argument is
  doubled and added to the ordering-table index (0x8001B2E4, 0x8001B5E0-0x8001B5F4) so a
  negative value draws nearer; the second is the 4-byte colour word. Descriptor: +0 sprite
  pointer, +4/+8/+12 position (s32), +16..+20 angles, +22 flags, +24 size.

## 8. Open questions

1. Which file is the sprite sheet at [0x800BDDB4] (loaded by `G_8009A93C` 0x8009A93C through
   `0x8003C570` and the queue 0x80068A80) and what the sprites 0, 2, 3 look like.
2. The exact meaning of the fourth colour byte (129-131 for particles, 128 -> 0 for dust):
   semi-transparency mode, GPU command or alpha.
3. Which circuit objects are race object types 2, 5, 6 and 0x800BD630 (they spawn
   (24,20), (22,29), (16,25)); who attaches effect 6; what effects 3, 4 and 7 look like.
4. Types 2, 10-15, 31, 32 (and 5-7, 22, 23, which have no hooks) and the emitter kinds 2,
   6, 18, 23, 25 are never spawned by a static `jal` in any segment or MNG code module; they
   may be dead code. The a1 of the MAW MAW site 0x800CB818 (kind) was not recovered.
5. The pickup, fall and wake effects are fully known only as far as their callbacks; the
   position conventions of the follow modes (1-3) were read from code, not checked in a trace.
6. Why `RacerSplashRelease` keeps the trail emitter (0x80093C34) only in locomotion 4.
