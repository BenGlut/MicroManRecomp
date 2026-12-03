# Circuit objects: every type on the disc (batch 54)

Chunk 1 of each `.GT` lists the objects of a circuit as records `{u16 type, u16 size, payload}`
(`formats/tables.md`; 41 circuits, 57 distinct types 1-67 on the disc, 492 records). At load
`ObjectsCreateFromRecords` 0x800B91F8 calls the type's create (hook table GAME 0x800BF9C8, 40
bytes per type, `items-triggers.md` "Circuit object modules") with `a0 = record + 4`; the create
returns the next record. All offsets below are **payload offsets** (from `record + 4`); the
record size column includes the 4-byte header (payload = size - 4). `rect8` = the 8-byte
sprite / VRAM rectangle `{u16 +0, u16 +2, u8 u, v, w, h}` read by 0x800B932C (u16 +2 and u16 +0
go to object +0x14 / +0x16, the u/v/w/h bytes to +0x18..+0x1B).

How the hook table is filled: 37 rows (types 2, 3, 5, 6, 9, 10, 15, 16, 18, 19, 21, 24-28, 30, 33-35,
37, 39-41, 43, 45-49, 52, 55-58, 60, 63) hold module link addresses (DOB modules, linked at
0x800C9878), 24 rows hold GAME.BIN code (types 1, 4, 7, 8, 11, 13, 14, 17, 22, 29, 32, 36, 42, 44,
50, 51, 53, 54, 61, 62, 64, 65, 66, 67; type 4 is in no circuit), 7 rows are empty (0, 12, 20,
23, 31, 38, 59) so a record of such a type would hit the break in 0x800B91F8 (0x800B9288 area,
`ObjectsCreateFromRecords`). The 23 GAME.BIN
types that occur on the disc are therefore: 1, 7, 8, 11, 13, 14, 17, 22, 29, 32, 36, 42, 44, 50,
51, 53, 54, 61, 62, 64, 65, 66, 67. Every create calls `ObjectAlloc(type, size)` 0x800B92C0 except
type 51, which only returns `a0 + 4` (0x800BB538: no object).

Status column: C = role established from the code (address in the details), P = probable /
guess ("(?)" in the text), ? = open. `described` vs `understood`: nothing is marked understood
from a guess.

## Summary table

Code column: `GAME` or `DOB <module>`; c = create, r = reset, t = tick, d = draw (callbacks as
linked; for DOB rows the address is the link address, `mngcode.py DOB <n> --dis`).

| Type | Circuits (objects) | Rec. size | Code | What it is | Record payload layout | St |
|---|---|---|---|---|---|---|
| 1 | OPERATIN | 12 | GAME: c 800BC600 r 800BC744 t 800BC63C d - | floor-trigger push: a racer standing on floor trigger code s16[+6] gets a push built from its contact normal x s16[+0] | s16 +0 strength (12), +2, +4 (0, unread), +6 trigger code (36) | C |
| 2 | LASER x19 | 24 | DOB 17: c 800CA1C8 r 800CA244 t 800C9C50 d 800CA214 | laser beam box that knocks racers off while its phase is on | s16 +0,+2,+4 point A; +6,+8,+10 point B; +16 phase start (0/1); +18 read | C |
| 3 | LASER | 172 | DOB 11: c 800CABE0 r 800CAF20 t 800CAE3C d 800CAFCC | beam / prism drawing of the LASER circuit (?) | u16 pairs read from +24 to +154 (17 pairs, step 8); rest unread | P |
| 5 | TRAIN1 | 32 | DOB 20: c 800C9F2C r 800CA154 t 800C9880 d - | train carriages: bounces racers on floor code 37 (?) | reads s16 +0,+2, u16 +4..+8, s16 +10, u16 +12, s16 +14 | P |
| 6 | SCALECTR | 80 | DOB 15: c 800CA208 r 800CA5CC t 800C9880 d - | scale display of SCALECTR: 8 sprite rectangles copied in VRAM (?) | s16 +0..+6; 8 x rect8 at +8..+71; u16 +72, +74 | P |
| 7 | KIDPARTY x4 | 40 | GAME: c 800B9AF8 r 800B9D60 t 800B980C d - | capture / ride segment with per-racer slots, released when the racer reaches finish state 51/52 (?) | s16 +0,+2,+4 point A; u16 +6,+8,+10 angles; s16 +12 model slot (1-4); u16 +14,+16,+18 scale; +20 s16; +22,+24,+26 point B; +28 s16; +30 (71); +32 (5734-6144) | P |
| 8 | 10 circuits, 33 obj | 52 | GAME: c 800B8F10 r 800B9074 t 800B8AD8 d - | animated scenery model: rotation, sway, texture-parameter ramp, optional path | s16 +0,+2,+4 position; u16 +6,+8,+10 angle; s16 +12 model slot; s16 +14 path index (-1 none); u16 +16,+18,+20 turn speeds; s16 +22 path mode; s16 +24 path speed; u16 +26,+28,+30 scale; s16 +32 ramp mode (0-3), +34 ramp speed, +36 / +38 sway; s16 +44 depth bias | C |
| 9 | NURSERY | 28 | DOB 10: c 800CA7E0 r 800CA8EC t 800C9880 d - | rides a racer and can drop it (NURSERY) (?) | u16 +0..+10, s16 +12, u16 +16..+20 | P |
| 10 | 5 circuits, 5 obj | 20 | DOB 25: c 800CA2D4 r - t 800C9880 d - | capturing volume the racer steers with two buttons (?) | s16 +0..+12 read (centre, size) | P |
| 11 | 10 circuits, 31 obj | 12 | GAME: c 800BA8E8 r 800BAD90 t 800BAD40 d - | waypoint marker with an id; the id selects what a wandering creature (types 35, 37, 39, 40) visits, or (ids 1-7) a GAME effect | s16 +0,+2,+4 position; s16 +6 id (0-7 effect kind, 100-303 waypoint chain) | C |
| 13 | 41 circuits, 44 obj | 12 | GAME: c 800B86C4 r 800B8798 t 800B8440 d - | path-camera object: fly-by of the intro, ending and scripted cut-scenes | u16 +0 path index (blob of chunk 19); s16 +2 speed; u16 +4 message filter (1000 or 1); +6 pad (0xCDCD) | C |
| 14 | BATHROOM, DOMESTIC x2 | 48 | GAME: c 800BA3BC r 800BA548 t 800BA488 d - | palette blink: two colours swapped in 4 CLUT entries at random intervals | rect8 +0 (CLUT address u16 +2); u16 +8, +10 min / max interval ms; 4 entries of 7 bytes from +12 {s8 palette index, rgb A, rgb B}; s16 +40 mode | C |
| 15 | CONSOLE | 12 | DOB 28: c 800C9C38 r 800C9D3C t 800C9880 d - | moving decoration of CONSOLE (?) | s16 +0..+6 | P |
| 16 | NURSERY | 32 | DOB 5: c 800C99F0 r 800C9A90 t 800C9880 d - | animated decoration with sound (NURSERY) (?) | s16 +0,+2,+4, +10..+20, u16 +22, s16 +24 | P |
| 17 | 6 circuits, 9 obj | 20 | GAME: c 800BA5E8 r 800BA7CC t 800BA718 d - | palette fade of CLUT entries (lights) (?) | rect8 +0; u16 +8 period (15-100); u16 +10 level (255, 510); +12 mode | P |
| 18 | HANDHURD, OPERATIN x4, STUDENT | 12 | DOB 14: c 800C9C6C r 800C9CA8 t 800C9880 d - | spark / arc that stuns racers within 103 units (state 26) (?) | s16 +0..+6 segment end points | P |
| 19 | CONSOLE | 28 | DOB 7: c 800C9B28 r 800C9C4C t 800C9880 d - | marker that hides and shows (CONSOLE) (?) | s16 +0,+2,+4,+6, +14..+20 | P |
| 21 | RATMAZE1 x3 | 16 | DOB 6: c 800C9880 r 800C9A08 t 800C9928 d - | decoration that moves and makes a sound (RATMAZE1) (?) | s16 +0, +2, +10 | P |
| 22 | ROLLERCO | 16 | GAME: c 800B8940 r - t 800B89C8 d - | round pusher: pushes racers horizontally out of a vertical cylinder (shape kind 8), no tick | s16 +0,+2,+4 centre; u8 +6 shape kind (8); s16 +8 strength (40); u16 +10 radius (625) | C |
| 24 | STUDENT x8 | 28 | DOB 13: c 800CA128 r 800CA974 t 800C9880 d - | small creature or pickup in STUDENT that reacts to racers (?) | s16 +0..+4, u16 +6..+10, s16 +12,+14,+18, u16 +16,+20 | P |
| 25 | STUDENT | 4 | DOB 13: c 800CB028 r 800CB06C t 800CA2D0 d - | scripted camera scene of STUDENT: posts path-camera messages 22, 25, 26 with filter 1 | s16 +0..+6 read | C |
| 28 | RESTAURA | 24 | DOB 0: c 800CA108 r 800C9880 t 800C9BCC d 800C9FF0 | sprite particle emitter of RESTAURA (?) | s16 +0,+2,+4, u16 +14, s16 +16 | P |
| 29 | BATH | 20 | GAME: c 800BBF30 r 800BBF7C t 800BBDC8 d - | particle spot of BATH: one ParticleSpawn(12, 21) kept at the point, random sounds (a dripping tap?) | s16 +0,+2,+4 position; s32 +8 timing; +12 read | P |
| 30 | RESTAURA | 16 | DOB 1: c 800C9F2C r 800C9FB8 t 800C9880 d 800C9DF0 | sprite particle emitter of RESTAURA (?) | s16 +0,+2,+4, u16 +8 | P |
| 32 | BATHROOM x2, FLUME x2, FLYONBEE, OPERATIN | 24 | GAME: c 800BB7A0 r 800BB838 t 800BB6A8 d - | scrolling texture: two VRAM rectangles moved by a speed and wrapped | rect8 A +0; rect8 B +8; s16 +16 speed; s16 +18 mode (0 = scroll on) | C |
| 33 | JAP x2, TRAIN2 x2 | 36 | DOB 29: c 800C9D64 r 800C9E8C t 800C9880 d - | moving decoration along a segment (JAP, TRAIN2) (?) | u16 +6..+30 (three points) | P |
| 34 | FIGEIGHT | 20 | DOB 3: c 800C99C0 r 800C9A60 t 800C9880 d - | moving decoration (FIGEIGHT) (?) | s16 +0..+14 | P |
| 35 | CROQUET, FROZENPO | 32 | DOB 8: c 800CA120 r 800CA2AC t 800C9880 d - | animated wandering creature of CROQUET and FROZENPO (?) | s16 +0 .. +16 (waypoint base, animation ids) | P |
| 36 | LASER, ROLLERCO, WARGAME | 20 | GAME: c 800BC3F8 r 800BC4B8 t 800BC45C d - | two-frame texture: swaps two VRAM rectangles every frame | rect8 +0; rect8 +8 | P |
| 37 | GREENHOU | 20 | DOB 26: c 800C9E10 r 800C9F34 t 800C9880 d - | wandering creature of GREENHOU: walks the waypoint chain from id +14 (101, 102, 103) | s16 +0, +6..+14; +14 first waypoint id | C |
| 39 | BATHROOM, WEBWARS | 20 | DOB 31: c 800C9B7C r 800C9C98 t 800C9880 d - | wandering creature (BATHROOM, WEBWARS) (?) | s16 +0..+14 (+14 waypoint id 200 / 300) | P |
| 40 | WEBWARS x2 | 20 | DOB 27: c 800C9CFC r 800C9E24 t 800C9880 d - | wandering creature of WEBWARS (?) | s16 +0, +6..+14 (+14 waypoint id 100 / 200) | P |
| 41 | JAP x9 | 20 | DOB 12: c 800CA600 r 800CA6D0 t 800C9880 d - | scattered decoration of JAP that feeds particles to the pool of type 44 (?) | s16 +0, +8, u16 +12 | P |
| 42 | RUNONCAR x2 | 36 | GAME: c 800BD068 r 800BD13C t 800BCE90 d - | model that swings between two angles with a sound at each end (RUNONCAR) | s16 +0 model slot; +2,+4,+6 position; +8..+18 angles; +20..+24 scale; +26 sound id (49) | C |
| 43 | LASER | 4 | DOB 17: c 800CA290 r 800CA41C t 800CA2CC d - | laser controller (?) | no payload | P |
| 44 | JAP | 16 | GAME: c 800BCB00 r 800BCC10 t 800BCB6C d 800BCD1C | sprite particle pool (N slots of 36 bytes), spawned by module 12 type 41 (JAP) | s16 +0 slot count (20); +2 pad; rect8 +4 | C |
| 45 | JAP | 20 | DOB 12: c 800CA714 r 800CA760 t 800C9F60 d - | platform that carries a racer (state 48) (?) | s16 +0..+4, +8, +12 | P |
| 46 | SCAFFOLD x2 | 24 | DOB 22: c 800CA594 r 800C9D14 t 800C9880 d 800CA660 | platform or lift that carries a racer (SCAFFOLD) (?) | s16 +0,+2, +10,+12, u16 +16 | P |
| 47 | BATHROOM | 40 | DOB 18: c 800CB828 r 800CB9AC t 800C9880 d - | scripted drain sequence of BATHROOM: holds a racer in state 47, posts path-camera messages 22/23/26 | s16 +0..+26, +30..+34 read; object +12 = message filter, record source not traced | C |
| 48 | CONSOLE | 32 | DOB 16: c 800CBAE4 r 800CBC24 t 800C9880 d 800CC5C4 | playable retro screen of CONSOLE (?) | s16 +0..+6, u16 +8,+10,+16,+18, s16 +24 | P |
| 50 | 17 circuits, 38 obj | 16 | GAME: c 800BB550 r 800BB5B4 t - d - | positional sound emitter | s16 +0,+2,+4 position; u16 +6 sound id; u16 +8 volume percent | C |
| 51 | FLYONBEE, JETSKI, TURBOTUR | 8 | GAME: c 800BB538 r 800BB540 t - d - | data-only record (no object created); readers not found | u16 +0 (0); u16 +2 n (4, 1, 3) | ? |
| 52 | TRAIN2 | 20 | DOB 21: c 800C9EC4 r 800CA374 t 800C9880 d - | train that crosses the track (TRAIN2) (?) | s16 +0,+2,+4, +12, u16 +14 | P |
| 53 | FROZENPO x163 | 36 | GAME: c 800BC750 r 800BC8AC t 800BC7F4 d 800BC930 | twinkling sprite (163 in FROZENPO): fades up and down with a random wait | rect8 +0; s16 +8,+10,+12 position; rest 0 | C |
| 54 | JAP | 32 | GAME: c 800BC988 r 800BCAA4 t 800BCA04 d - | backdrop model that follows the camera target at half its x,y motion (JAP) | s16 +0 model slot; +2,+4,+6 position; +8..+18 angles; +20..+24 scale | C |
| 55 | 5 circuits, 20 obj | 28 | DOB 19: c 800CA0A4 r 800CA12C t 800C9880 d - | static prop of the bonus and rat-maze tracks | s16 +0..+4, u16 +6, s16 +8,+12,+14,+16 | P |
| 56 | FLYONBEE | 48 | DOB 24: c 800C9E8C r 800CA248 t 800CA240 d 800C9880 | sprite effect of FLYONBEE (?) | s16 +16,+18,+20,+40 read | P |
| 57 | 5 circuits, 22 obj | 80 | DOB 19: c 800C9F1C r 800CA1C0 t 800C9980 d - | bonus-track marker with 8 loaded sprite rectangles (?) | s16 +0..+10; rect8 at +16,+24,+32,...; s16 +56..+66, u16 +68,+70 | P |
| 58 | RATMAZE2 x2 | 64 | DOB 19: c 800CAA48 r 800CABE4 t 800CA648 d - | floor panel that drops racers whose floor trigger code equals a field (?) | s16 +0..+10; +36,+38 trigger codes read | P |
| 60 | FLYONBEE | 36 | DOB 30: c 800C9AD0 r 800C9BA0 t 800C9880 d 800C9BA8 | sprite effect of FLYONBEE (?) | s16 +0,+2,+4 | P |
| 61 | DARKROOM | 16 | GAME: c 800BC3B0 r 800BC3EC t 800BC1E4 d 800BC098 | light halo sprite (DARKROOM): draw only, size from the record | s16 +0,+2,+4 position; u16 +6 (36); u16 +8 (49) | P |
| 62 | TRAIN1 x2, TRAIN2 | 8 | GAME: c 800BBCC8 r 800BBDC0 t 800BBD08 d - | binds to a train part: finds the type 5 (TRAIN1) or 52 (TRAIN2) object and takes the instance of one of its parts | s16 +0 train kind (1 = type 5, 2 = type 52); s16 +2 part index | C |
| 63 | FLUME | 28 | DOB 4: c 800C9B28 r 800C9880 t 800C9C84 d 800C9EA8 | sound and camera effect of the FLUME gutter (?) | u16 +0, bytes +2, s16 +8,+14, u16 +16..+22 | P |
| 64 | FLYONBEE | 36 | GAME: c 800BD37C r 800BD2E0 t 800BD198 d 800BD3F4 | two fading glow sprites at a point (FLYONBEE) | rect8 +0; s16 +8,+10,+12 position | C |
| 65 | 9 circuits, 9 obj | 8 | GAME: c 800BD460 r 800BD514 t 800BD4BC d 800BD51C | sets the screen clear colour (BackgroundSet) at create, turns it off when a game flag is set | u8 +0 r, +1 g, +2 b; +3 pad | C |
| 66 | BATH, WEBWARS | 12 | GAME: c 800BD5FC r - t - d 800BD528 | halo / glow sprite at a point: draw only | s16 +0,+2,+4 position; u16 +6 size (819, 1228) | P |
| 67 | FLUME x5, FLYONBEE | 28 | GAME: c 800BD7DC r 800BD840 t 800BD630 d - | particle emitter gated by SphereVisible, two sprite rectangles | s16 +0,+2,+4 position; +6 pad; rect8 +8; rect8 +16 | P |

## Findings in short

- **Type 13 is the path-camera object** (the fly-by of the intro and the ending): the hook row 13
  is `CameraPathObjectCreate` 0x800B86C4 / `CameraPathObjectRewind` 0x800B8798 /
  `CameraPathObjectUpdate` 0x800B8440 (`camera.md` left this open). 41 circuits, 44 objects;
  BATHROOM, RAMPSTEP and STUDENT have two.
- **Who triggers a second path camera**: type 25 (STUDENT, DOB module 13) posts the messages
  `0x0001001A` (rewind), `0x00010016` (start), `0x00010019` (resume) with the constant filter 1;
  type 47 (BATHROOM, module 18) posts `(obj +0x0C << 16) | 22 / 23 / 26`. The path object with
  filter 1 (BATHROOM, STUDENT) answers; the filter-1000 objects answer to states 3 and 56.
- **Type 11 is a waypoint** (31 objects in 10 circuits): `ObjectFind(11, id)` 0x800242D8 is
  called by the wandering-creature modules (modules 8, 10, 12, 13, 18, 26 ...). Type 37
  (GREENHOU) reads its first id at record +14 (101) and walks `id + 0, 1, 2 ...` until none is
  found (loop 0x800C98F8-0x800C9918); GREENHOU holds type 11 objects 101, 102, 103.
- **Types 14, 17, 32, 36 (and DOB type 57, 6) animate VRAM**: they read a rectangle of the frame
  buffer (StoreImage 0x8004DEE4 (?), DrawSync 0x8004DBD8), change it (palette entries, swap,
  scroll with MoveImage 0x8004DF44 (?)), and write it back (0x8004DE84 (?)). Order of use: 0x800BA4E4
  (store) -> 0x800BA504 (load).
- **Type 44 is a sprite pool** (global 0x800C1348 holds it) whose spawn function 0x800BCC54
  (`a0 = position`, `a1` = life) is called by module 12 type 41 (JAP) at 0x800C9A50.
- **Type 65 sets the screen clear colour**: `BackgroundSet(1, r, g, b)` from record bytes 0-2
  at create (0x800BD494); its tick calls `BackgroundSet(0, 0, 0, 0)` once when 0x8003419C
  (byte 0x800681B4) becomes non-zero (0x800BD4C8-0x800BD4F4).
- **Type 22 is a static cylinder pusher** that `RacerObjectPushes` 0x800B89D0 tests (object +76
  is a `ShapePushOut` shape: byte 0 = shape kind 8 = vertical cylinder, 0x80032F64).
- **Type 51 creates nothing**: only the record exists; no reader found.

## Details of the 23 GAME.BIN types

### Type 13: path camera (CameraPathObject*)

Create 0x800B86C4 (`ObjectAlloc(13, 176)`): s0 = u16 +0 path index (0xFFFF = break), s4 = s16 +2
speed, s3 = u16 +4 filter; listener on message channel 12 (`MessageListen` 0x800253A4, node at obj
+60), path pointer `0x80076108[index]` at +88 (chunk 19 blob), filter at +12, speed at +160;
returns `a0 + 8`. Cross-check on the disc: path index 0-2, speed 75-150 (75: 20 circuits, 100: 12,
80/85/150 others), filter 1000 in 39 objects and 1 for BATHROOM (0, 150) and STUDENT (2, 150);
RAMPSTEP has a second object (2, 0, filter 0) that never answers 1000. Messages: `camera.md`.

### Type 11: waypoint / marker (0x800BA8E8)

`ObjectAlloc(11, 108)`; s16 +6 = id stored at obj +12 (checked: `id - 8 < 92` = break at
0x800BA91C-0x800BA928, so ids 0-7 and 100 up are valid); position from +0, +2, +4 at obj
+80, +84, +88; it registers a listener on channel 11 (message ids 18-20) with a filter built from
two random bytes (0x800BA934-0x800BA97C, the effect of that filter is not read). For ids below
100 it calls slot +0 of the table `RaceObjType` GAME 0x800C0468 (16 bytes per id, `helpers.md`);
ObjTypeCallA / B / C (0x800BAD40, 0x800BAD90, 0x800BADE0) do the same for tick / reset /
destroy. Cross-check on the disc (ids per circuit): GREENHOU 101-103 against type 37's +14 = 101;
WEBWARS 100 and 200 against its two type 40 objects' +14 = 100 and 200; STUDENT 100 and 110-117
(type 24 calls `ObjectFind(11, 100)` at 0x800C9928 and its +18 takes 0-7 over the 8 objects, so
110 + index (?)); NURSERY 103-109; CROQUET, FROZENPO, JAP 100; BATHROOM 0, 100, 101; DOMESTIC 2, 2 / 3, 3; RESTAURA 1.
Type 39's +14 (BATHROOM 200, WEBWARS 300) matches no waypoint id, so it is not used that way (?)
and type 35's +14 is not an id either (3072, 2458). Id kinds 1-6 map to `RaceObjType<id>` (effect spawners: type 2 spawns effect
0x800313C4(24, 20), type 5 (22, 29), type 6 (16, 25); type 3 is a stun zone of radius 472 and type 4 a slow-down zone of radius 205 that halves the velocity: corrected in batch 65, `game-sweep.md`); only ids 2 and 3
occur on the disc (DOMESTIC).

### Type 22: cylinder pusher (0x800B8940)

`ObjectAlloc(22, 124)`: record s16 +0, +2, +4 to obj +80, +84, +88 (shape centre), u8 +6 to obj
+76 (shape kind), s16 +8 to obj +104 (strength), u16 +10 to obj +112 (radius); tick 0x800B89C8 is
`jr ra`. Only object: ROLLERCO (7074, 13529, -4743), kind 8, strength 40, radius 625. The push
(0x80032F64, kind 8): horizontal vector from the object to the racer, none above the radius, none
if the height difference exceeds 203, else `FixMul(strength, FixDiv(radius - dist, radius))`
along the horizontal direction. Proven by the shape dispatch 0x80032A38-0x80032A64 (kind < 12).

### Type 8: scenery model with motion (0x800B8F10, tick 0x800B8AD8)

`ObjectAlloc(8, 172 + n)` (n = the value `E_80024140` 0x80024140 returns for the model slot s16 +12, a per-model extra); the instance is created by 0x80023C1C from the model slot, position / angles / scale from +0..+10 / +26..+30; copies u16 +16, +18, +20 (turn
speed per tick added to the angles, 0x800B8C04-0x800B8C38) and +26..+30 (scale). Path:
s16 +14 indexes the table 0x8007611C (0x800B8FE4-0x800B8FFC), which is filled by the **chunk 15**
handler (up to 8 blobs, count 0x8007613C, `ChunkBlobsRegister` 0x800282C0, the data was not read before), so
chunk 15 holds the object paths (0xFFFF = none; this is what chunk 15 is for); mode +22 to `PathAdvance` and speed +24 (0x800B8C6C-0x800B8C74); with a path the position comes
from `PathEval`, else from +0..+4 with an optional sway (+36 / +38, 0x800B8D58-0x800B8E84).
Texture parameter ramp: s16 +32 selects 0 off, 1 triangle wave, 2 sine, 3 ramp and +34 its speed
(0x800B8AF4-0x800B8BFC, result to `E_80024654` with the model slot's pointer). Mode +22 >= 4 is
copied to obj +12 (the `RaceObjType` index, ObjTypeCallA). Reset 0x800B9074 plays animation 25
and a sound. Cross-check: BATH records 1-4 have model slots 0-3 and angles; BATH 2 has path 1,
speed 50, mode 1; JETSKI 1-4 model slots 1-4 and scale 6963 / 7373 / 2048 / 3277; 33 objects in
BATH, JETSKI, FIGEIGHT, HANDHURD, CONSOLE, DOMESTIC, OPERATIN, RAMPSTEP, RESTAURA, NURSERY. No
racer call in the tick.

### Types 14 and 17: palette animation (0x800BA3BC, 0x800BA5E8)

Type 14: `ObjectAlloc(14, 96)`, s16 +40 (0 or 1) to obj +12, random wait between s16 +8 and +10 ms
(`ClockNow` at +76; 2000-2000 in DOMESTIC, 600-600 in BATHROOM). The tick 0x800BA488 builds the
VRAM rectangle from u16 +0 and +2 (`E_80048AE8`, 0x800BA4D8), reads it, calls the update 0x800B9EE0
(`lui 0x800C; addiu -24864`), which on each due time swaps the colour triples at +13..15 and
+16..18 of up to 4 entries of 7 bytes (`{s8 palette index at +12, rgb A, rgb B}`, 0x800BA038-0x800BA08C),
converts them (0x800B9E08, STP bit 0x8000 set at 0x800B9F74) and writes the 16-bit entries back.
So it blinks lights. Type 17: same frame (store, edit, load, 0x800BA718) with a fade-style update
(period +8 = 9-45, level +10 = 100-510); it was not read further.

### Type 32: scrolling texture (0x800BB7A0, tick 0x800BB6A8)

`ObjectAlloc(32, 124)`: rect8 A at +0 -> obj +80 (`E_80048A54`), rect8 B at +8 -> obj +88; s16 +16
speed to +116, s16 +18 to +12 (0: scrolling enabled, obj +120 = 1). Tick: offset +112 grows by the
speed and wraps at the rectangle height (obj +86); it moves two slices of the rectangle with
0x8004DF44. Seen in OPERATIN, BATHROOM x2, FLUME x2, FLYONBEE (liquid flow? (?)).

### Type 36 and type 61, 66: texture swap and halos

Type 36 (0x800BC3F8, 3 circuits): two rect8 at +0 and +8 -> two RECTs (`E_80048AE8`); the tick
(0x800BC45C) stores the first rectangle, moves the second onto it and writes the stored one onto
the second: it swaps two VRAM images every frame (a two-frame texture (?)). Types 61 (DARKROOM,
0x800BC3B0, draw 0x800BC098) and 66 (BATH, WEBWARS, 0x800BD5FC, draw 0x800BD528) only draw a
sprite (`SpriteDraw3D`, size from the record) at s16 +0, +2, +4: light halos (?).

### Type 42: swinging model (0x800BD068, tick 0x800BCE90)

Instance from the model slot s16 +0, position +2, +4, +6 (`E_80024140`, 0x80023C1C), scale +20..+24.
The tick runs an angle (+80) between 45 and 1024 (of 4096) at a rate of 341 per `FixDiv` time
unit, sets it as the instance roll (0x800BD050) and plays the sound id s16 +26 (49) with
`SoundPlayAt` at each end (0x800BCF94). RUNONCAR x2. A hinged flap or door (?).

### Type 44: sprite particle pool (0x800BCB00)

`ObjectAlloc(44, 36 * N + 108)` with N = s16 +0 (20 in JAP); rect8 at +4 shared by all particles.
Slots start at obj +108 (stride 36, state word +28 = -1 free, 0x800BCC10). Spawn 0x800BCC54(pos,
life): first free slot gets position, life, size 1024 and the pool pointer 0x800C1348 gives the
object. Tick 0x800BCB6C (0x800BCE14 per live slot) and draw 0x800BCD1C (`SpriteDraw3D`, grey level
from life). Called from module 12 type 41 (0x800C9A44-0x800C9A50: `a0 = obj + 0xCC`, `a1 = 3072`).

### Type 50: positional sound (0x800BB550)

`ObjectAlloc(50, 96)`; reset 0x800BB5B4 plays sound id u16 +6 (`SoundPlayAt`, 0x800BB644; table
0x80065288 / pointer 0x8006 5288) at the object (position +80), volume = u16 +8 * 16383 / 100,
stores the voice at +92 (0xFFFFFFFF = break); destroy 0x800BB674 stops it. Checked on 38
objects in 17 circuits: ids 48 and 60% (DARKROOM, GREENHOU), 71 and 50% (FIGEIGHT), 11 and 80%
(FLYONBEE).

### Type 51: data record (0x800BB538)

Create is `jr ra; addiu v0,a0,4`; reset 0x800BB540 and destroy 0x800BB548 are empty. The three
records (JETSKI 4, FLYONBEE 1, TURBOTUR 3; u16 +0 = 0) are not read by any create, and no code
that scans chunk 1 for type 51 was found (open question).

### Type 53 and 64, 67: sprites

Type 53 (0x800BC750; FROZENPO x163): `ObjectAlloc(53, 148)`, rect8 at +0, position s16 +8, +10,
+12 (x 2044-19067, y 5091-14496, z -516-582). Tick 0x800BC7F4: random wait of 25 + 20 * (0-9)
ticks (0x800BC8AC), then a grey level climbs by 8 per tick to 248 and falls back to 40, colour
bytes at +144..+147, draw 0x800BC930 `SpriteDraw3D`. Twinkling points on the ice (?). Type 64
(0x800BD37C; FLYONBEE): two sprites at s16 +8, +10, +12, each fading (byte 164 down by an
amount of `FixMul(327, dt)`) and restarting at 200 with a random angle (0x800BD238-0x800BD294),
drawn by 0x800BD3F4. Type 67 (0x800BD7DC; FLUME x5, FLYONBEE): position +0..+4, two rect8 at +8 and
+16, tick 0x800BD630 spawns a particle (`ParticleSpawn` 0x800313C4) while `SphereVisible` says
the point is on screen.

### Type 54: backdrop that follows the camera (0x800BC988)

Model slot s16 +0, position +2, +4, +6, angles +8..+18, scale +20..+24; the tick (0x800BCA04)
reads `CameraPresetTargetGet` each frame and moves the instance by half the x and y delta
(`InstanceMove`, 0x800BCA64-0x800BCA68). JAP x1 (13271, 18612, 4096). A sky or far backdrop (?).

### Type 62: train link (0x800BBCC8)

`ObjectAlloc(62, 80)`; s16 +0 selects the train kind (1: `ObjectFind(5, 0)`, TRAIN1; 2:
`ObjectFind(52, 0)`, TRAIN2) and s16 +2 the part index; the tick (0x800BBD08, once) takes that
part's instance pointer (the word at +288 + 52 * index of the TRAIN1 object, +80 of the TRAIN2
object) as its own instance (+36); what it draws is open. TRAIN1 x2 (1, 0) and (1, 1), TRAIN2 (2, 0).

### Type 1: floor-trigger push (0x800BC600)

Tick 0x800BC63C: for each human racer (count (0x80065A10 >> 9) & 0xF) whose +0x31C bit 6 is
set and whose floor trigger code byte +0x374 equals s16 +6, it calls `E_80038A54(racer,
-FixMul(+0x208, s16 +0), 0, FixMul(+0x200, s16 +0))` (a vector from the contact normal) which
ends in 0x80034B88 (a push on the racer). OPERATIN x1: strength 12, trigger code 36.

### Type 29, 7

Type 29 (BATH x1, 0x800BBF30): reset 0x800BBF7C spawns one `ParticleSpawn(12, 21)` at the point
(life 2000), tick 0x800BBDC8 plays random positional sounds. Type 7 (KIDPARTY x4, 0x800B9AF8,
tick 0x800B980C): instance with a phase wobble, per-racer slots of 68 bytes at obj +164; the
tick tests each racer's position (racer +0x184 / 32) against points A and B of the record and
frees a racer whose control state is 51 or 52 (finish states, `race-states.md`); the four records
chain (point B of one = x, y of the next point A). What it carries is open.

## Notes on module types (what changed against batch 34)

- Types 25 and 47 are the posters of the path-camera messages (see Findings).
- Type 41 (JAP x9) feeds the particle pool of type 44; type 33 (JAP, TRAIN2) reads three points.
- Read offsets of every module type (heuristic scan of loads from the stored record pointer
  +76 / +0x4C and the create's `a0`): in the summary table.

## Open questions

1. Who reads type 51 (JETSKI, FLYONBEE, TURBOTUR, value 4 / 1 / 3)?
2. Type 11: what the random filter on channel 11 does, and who posts channel 11 messages
   (ids 18-20); what `RaceObjType2` / `3` do for the DOMESTIC ids 2 and 3.
3. Type 7: what the object carries; types 14 / 17: confirm the Store / Load order of
   0x8004DEE4 / 0x8004DE84 and the fade function of type 17.
4. Type 8: decode the chunk 15 path blobs (0x8007611C table) that its path index selects.
5. Which circuit objects are driven by type 44's pool beyond type 41.
6. Type 13's second object of RAMPSTEP (filter 0): who answers it.
