# AI racers (GAME.BIN, read in batch 38)

How an AI-driven racer (racer +0x31C bit 0 set, slot >= `humans`) steers, how fast it goes,
what makes it use charges and attacks, and how it recovers when it is stuck. Addresses prove
each claim; "(?)" = inferred. The racer fields are in `racer-struct.md` (AI block +0xCC..+0xF8,
+0x3BC.., +0x38C..), the motion in `racer-physics.md`, the states in `race-states.md`.

## 1. The frame, in order (`RacerAiControl` 0x8008E9EC, called by `RacerUpdate` 0x800983A8)

| Step | What | Proof |
|---|---|---|
| 1 | `FeatureOn(4)`: speed scale +0x114 = +0x11C / 4 and +0x158 / 4 (a cheat slows the racer) | 0x8008EA08..0x8008EA50 |
| 2 | `RacerNearbyRacers`: contact flags and the "ram a knocked racer" hop (section 5) | 0x8008EA54 |
| 3 | Target by AI mode +0xF6 (jump table 0x80085208, modes 1-6; other = racing line) | 0x8008EA5C..0x8008EA88 |
| 4 | `G_80093ED4`, then `RacerSpeedUpdate` | 0x8008EC88, 0x8008EC90 |
| 5 | **Speed factor** (section 3): `RacerApplyTuning` | 0x8008EC98..0x8008ED50 |
| 6 | `RacerTurn` unless +0x31C bit 31 is set, `RacerAnimUpdate`, `RacerTrackNodeUpdate`, `RacerHeadingVector`, stuck detector `0x8008EDB0` | 0x8008ED54..0x8008ED84 |

## 2. Following the racing line

- Racing line = chunk 9 nodes `{s16 x, y, z, ... u16 index, ... distance}` (`formats/tables.md`); the racer's current node is +0xD0.
  `RacerTrackNodeUpdate` 0x8008FA38 moves it: it reads the floor cell's racing node (`CellRacingNode` EXE 0x8002963C, `RacingNodeIndex` 0x8002968C) into +0xD4 and the cell's progress state (`CellProgressState` 0x800296DC) into +0xDE. If the new node is not a neighbour (node fields +8 / +10) of the current or previous one, `E_800396D8` re-synchronises (0x8008FB88).
- **Mode 0 (default) and mode 5 aim**: `AiAimRacingLine` 0x8008E340 takes the node (`NodeGet` 0x800294C4) and adds a random jitter picked with `rand() % 9` from two tables of nine s16 (x: 0x800BDAA0 = {100, -70, 40, 10, 0, -10, -40, 70, -100}; y: 0x800BDAB4 = {-100, 70, -40, 10, 0, 10, 40, -70, 100}); the jitter is 0 in TIME-TRIAL (0x8008E398..0x8008E3A8). The sum is the target +0xE0 / +0xE4, then `AiSteerToTarget`.
- **Cells without a racing-line step**: when `CellProgressState` returns 2 (floor cell byte 0 bit 0, `formats/floor-grid.md`), `AiAimRacingLine` calls `AiFollowFloorDirection` 0x8008E488 instead (0x8008E368..0x8008E464). That function takes the floor's direction pattern (`FloorDirection` EXE 0x80029258 on cell and sub-cell), rotates it by the cell matrix and sets the wanted heading +0xEC from it (0x8008E4D0..0x8008E55C): on those cells the AI follows the floor direction, not nodes. (The name `AiFollowFloorDirection` looks wrong; it is only reached from here, 0x8008E464.)
- **`AiSteerToTarget`** 0x8008E050: wanted heading +0xEC = `ratan2(target - model position)`; +0xF8 = distance; when +0x320 bit 0 (confusion) is set a wobble is added, re-rolled every 1000 ms from the low 3 bits of clock 1 through the **jump table** 0x800851E8 (8 code addresses, each case setting 682, -682, 512, -512, 341, -341, 170 or -170) (0x8008E0B8..0x8008E168); then the heading +0x13E is turned towards +0xEC, `0x80062CD0` folding the two angles to within 2048 of each other.
- **`RacerTurn`** 0x8008EFB0 (AI branch, `racer-physics.md` section 2): max turn per frame = `FixMul(turn rate, dt)`; when the heading error is larger than a speed-dependent limit the AI sets move mode 2 (brake) (0x8008F2F0..0x8008F350).

AI modes (+0xF6), written by the "AI hint" code in section 4 and cleared (set to 0) by `State20Enter` 0x800B082C, `State22Exit` 0x800B2680, `RacerItemEnd` 0x800B4AD8, `G_800B4B1C` 0x800B5090, `AttackStart` 0x800B5558 and `RacerCreateFromDescriptor` 0x80035980 (so starting an attack, ending a power-up or respawning resets the AI to the racing line):

| Mode | Target | Proof |
|---|---|---|
| 0, 7+ | racing line (`AiAimRacingLine`) | 0x8008EC80 |
| 1 | the model position of the racer in +0xF7 | 0x8008EA90..0x8008EACC |
| 2 | a side point (+0x3D8 + 12 * +0x3F0) of the racer in +0xF7 | 0x8008EAD4..0x8008EB28 |
| 3 | a pickup: `G_8008E1C0` 0x8008E1C0 steers to the record in +0x3BC while it is not taken (record +0x34 -> pickup state bit 0), inside its time window (+0xFC start, +0x100 length) and while the racer's charges (+0x2A0 bits 0-3) are below its maximum (bits 4-7); otherwise clears the mode | 0x8008E1E8..0x8008E320 |
| 4 | the position (+4, +8) of the hint record in +0x3BC | 0x8008EB40..0x8008EB68 |
| 5 | racing line, and the heading error to the line is compared with a window +0xEE / +0xF0 (wrapped to +-2048); when it is inside, the window is stored back, otherwise the mode is cleared (?: the exact update was not traced) | 0x8008EB74..0x8008EC34 |
| 6 | a callback `fn(racer, +0x3C0, out xy)` in +0x3C4 | 0x8008EC38..0x8008EC74 |

## 3. Speed: the AI speed factor, the per-AI offset and the catch-up

`RacerApplyTuning(racer, factor)` 0x80038F3C (`racer-physics.md` section 3) multiplies the circuit's race settings by `factor` and by the per-slot player factor EXE 0x80065D78[slot]. For the AI:

1. **Player factor** (`RacerSetSpeedFactors` EXE 0x800395A4, once at race start by `G_800A2FB8` 0x800A30B8): an AI racer in **CHALLENGE (mode 2)** gets race settings [35] (+409 with `FeatureOn(7)`, 0x800395B4..0x800395C8, 0x80039604..0x80039620); every human, and every AI in any other mode, gets 4096 (= 1.0) (0x80039624). Settings [35] is 3112-4505 on the circuits (`formats/tables.md`), 0 in the default record 0x80065364.
2. **Per-AI offset table** 0x80078760, one word per AI (index = slot - humans), built by EXE 0x800361F4 (called at the end of `RacerSetSpeedFactors`, 0x80039638): the AI count is state bits 17-20; with one AI the offset is 0; otherwise AI i gets about `i * 1228 / (n - 1)` plus a random part (`rand & 0x7FFF` scaled by `FixMul`) minus half a step (0x80036238..0x800362C8). In **CHALLENGE** the table is instead read from settings [36]..[39] (0x800362D4..0x80036320). With `FeatureOn(7)` it is fixed to {0, 40, 81, 122} (0x80036324..0x80036354). The factor passed to `RacerApplyTuning` is reduced by the AI's offset, so a larger offset = a slower AI (0x8008E9B4..0x8008E9C0, 0x8008ED40).
3. **VS and VS TEAMS (modes 0, 1)**: the factor is settings [40] (`+0xA0`) when the heading error `+0xEC - +0x13E` is within +-226, settings [41] (`+0xA4`) otherwise, minus the offset (0x8008ECB8..0x8008ED40). No catch-up.
4. **Modes 2-4: catch-up (rubber band)** `G_8008E864` 0x8008E864, only when a human exists and the racer's floor cell byte 5 (+0x382) is not 23: `d = (lap +0x25A * lap length + progress +0x230)` of the AI minus the same for **racer 0** (the first human) (0x8008E8DC..0x8008E924). If the racer has racer-vs-racer checks on (+0x31C bit 2) and |d| is larger than half a lap, no catch-up (factor 4096, 0x8008E928..0x8008E954). Otherwise `factor = 4096 - d / 4`, clamped to **3686..4915** (0.9x when far ahead, 1.2x when far behind; 0x8008E958..0x8008E98C), minus the AI's offset. The result is the argument of `RacerApplyTuning` (0x8008E9CC). So in CHALLENGE the AI is slowed by up to 10% when ahead of the leader player and helped by up to 20% when behind; the offset table of the circuit then fixes the order of the AIs.

## 4. AI hints: pickups as targets, hops over objects

Pool of 100 records of 56 bytes (EXE 0x80033A84, created by `G_800A2FB8` 0x800A3080; spawn `0x80033AF0(pos, type, flags)`): `+4/+8/+12` position, `+0x28` height range, `+0x2C` radius, `+0x30` type, `+0x32` flags (bit 0 = dead, bit 1 = linked to a pickup), `+0x34` pickup pointer. The circuit loader (0x80029B64..0x80029D20, inside `RaceTuningDefault`'s range) creates one record per pickup of the circuit: type 3 (height +-409 as a range, 0x80029CC8) for the kinds 1, 4, 6, 12, 14, 16, 18, 20, type 4 (height 614, 0x80029CEC) for the others (0x80029C6C..0x80029CDC); the record of an effect object is killed by `EffectObjectRelease` (0x800AB964 -> 0x80033AD8).

`E_80033B7C(racer)` 0x80033B7C walks the live records for every AI racer with racer-vs-racer checks on and calls `0x800335AC(racer, record)`, which, for a record within its range, reacts by type (jump table 0x80063CDC, 0x800338E4):

| Type | Reaction | Proof |
|---|---|---|
| 0 | nothing | 0x80033A68 |
| 1 | hop over it: when the racer is on a floor grid (+0x31C bit 3) and within the radius + 250: jump speed +0x35C = -2560 and move mode 6 | 0x800338EC..0x80033930 |
| 2 | AI mode 5 with a steering window (+0xEE / +0xF0) | 0x8003393C..0x8003394C |
| 3, 4 | pickup record: sets +0x31C bit 1; for type 4 close by, a hop; outside VS a **random 50%** (`rand() & 1`) to take AI mode 3 (go and collect, with the start time and distance in +0xFC / +0x100); in VS (mode 0) never | 0x80033950..0x80033A4C |
| 5 | AI mode 4, target = this record (+0x3BC) | 0x80033A50..0x80033A64 |

(Which circuit objects create types 1, 2 and 5 was not found: only types 3 and 4 are created by the pickup loader, so those three come from other code (?).)

## 5. Charges, attacks and power-ups

The same item state machine `RacerItemGive(racer, kind <= 0)` 0x800B3DA4 runs for every racer; for AI racers it replaces the button tests by random draws:

- **Gate**: +0x2A0 bits 21-23 (item state) select the branch (jump table 0x80085740, 0x800B3EE4..0x800B3F08). In the held / instant states an AI racer only acts when the time since the item start is beyond +0x290 + +0x298 (0x800B3FC4..0x800B3FD8; +0x298 is set to `now - start + 300` after a use: a 300 ms minimum interval, 0x800B42D8..0x800B42EC).
- **Which attack**: with a power-up active (+0x2A0 bit 19) the 24-byte power-up record (0x800BF0F8), else the charge-attack record of the character (0x800BF170: `RacerAttackRecord`, same lookup as `RacerAttackRecord` 0x800B6FA4) (0x800B3FE0..0x800B409C).
- **Is anybody in range?** `0x800B4C54(racer, radius, height, half-angle, mask)` is asked with the record's area (0x800B40B8). If somebody is in the area the AI fires with probability **256/2048 = 1/8 per tick** (`rand() & 2047 < 256`, 0x800B40CC..0x800B40F4). If nobody is, it may still waste the attack: probability grows with the time held, `(now - start) * 64 / duration` out of 2048 (0x800B4100..0x800B416C).
- **Final gate** `G_800B71A4` 0x800B71A4 calls the character's attack module (+0x2B0 callback) and keeps its answer in +0x2AC; the attack only starts when it answers non-zero (0x800B4188..0x800B4198). Then `AttackStart` (0x800B45F8) clears the AI mode.
- **Held attacks** (second branch, 0x800B4448..0x800B4548): `AttackTargets` runs; the AI releases after a random draw `rand() & 2047 < 8 + (charge level^2 * 128) / (racers still racing)^2` (0x800B44BC..0x800B4540) (the count is `G_800A2214`).
- **Which variant and level**: `G_800B7068` 0x800B7068 draws a random variant (`rand() & 1`) and tries `G_800B4B1C`, then the other variant if it fails (0x800B7078..0x800B70D4). It is called from `RacerItemGive` (0x800B47F4).
- **Level cap**: `G_800B3C60(racer, variant)` 0x800B3C60 sets the charge level in use (+0x2A0 bits 8-10) to the number of charges, then caps it by the player's **level** (player record +0x50: the AI level of `AiLevelFromCircuit` EXE 0x8002E990, or the human level of `E_80041FF4`, `charsel.md`): variant 0 caps at {2, 3, 3, 4, 4}, variant 1 at {2, 2, 3, 3, 4} for levels 0-4 (jump tables 0x80085710 and 0x80085728, 0x800B3CA0..0x800B3D98). So **what the level changes in a race is the maximum charge-attack level** (and it is the only effect found); `AiLevelFromCircuit` gives 4 for circuits 28-31, 3 for 20-27, 2 for 12-19, 1 for 4-11, 0 below (EXE 0x8002E9C8..0x8002EAA0), for the AI players only.
- **Hop on a knocked racer** (`RacerNearbyRacers` 0x8008E58C): an AI that touches (bit 1) a racer whose controls are locked (+0x31C bit 24, a reaction) within 250 units, on a floor grid, with +0x320 bit 14 set, jumps with probability 1/2 (`rand() & 1`, +0x35C = -1600, move mode 6) (0x8008E7A4..0x8008E81C).
- **Pickups of the AI**: only through mode 3 / 4 above; the item itself is taken like a human's (`RacerPickupCheck`).

## 6. Stuck, wrong way and falls

- **Stuck detector** `0x8008EDB0` 0x8008EDB0 (every racer, from `RacerAiControl` 0x8008ED84): stores a reference position +0x38C..+0x394 and two times +0x398 / +0x39C. When the racer has left the reference position by more than race settings [33] (default 81, squared in `FixMul`), the reference and timers are renewed (0x8008EE60..0x8008EEB0). Otherwise: after settings [34] ms (default 1000) without progress it **hops** (move mode 6, +0x35C = -2560, 0x8008EF08..0x8008EF50); after settings [32] ms (default 3000) it calls `RacerFallOut(racer, 0)`, which respawns it at the last good marker (0x8008EF54..0x8008EF94). Racers in state 33 or with controls locked (and not in state 33) are skipped (0x8008EEB8..0x8008EEE0). Defaults: the record 0x80065364, words 32-34 = 3000, 81, 1000.
- **Falling off**: `RacerTrackNodeUpdate` 0x8008FBC8..0x8008FC08: on a floor grid, floating or in locomotion 1 / 8 and a cell with byte 0 bit 5 (0x20, "landing here means falling off"), `RacerFallOut(racer, 0)`, +0x31C bit 15 (falling) and a sound (`RacerRumbleRaw`).
- **Wrong-way**: no separate wrong-way test exists for the AI: it always aims at the next node (+0xD0), and the node tracker re-synchronises (section 2). The human wrong-way logic is not part of this batch (?).

## 7. Open questions

1. Which circuit data creates AI hint records of types 1, 2 and 5 (hop, steering window, follow object)? Only the pickup loader was found.
2. `G_800B71A4` and the character attack modules' answer in +0x2AC: what it tests per character.
3. The exact probability numbers in the held-attack branch were read from the code but not verified in a live trace.
4. How the second-level values [36]-[39], [40], [41] look on the circuits. Partly answered (read from chunk 18 of the 41 circuit .GT files, disc units = game units for these raw fields): [36] = 0 everywhere, [37] 327-614, [38] 491-1433, [39] 1024-2457, **[40] 3072-4710 and [41] 2048-4505 per circuit** (e.g. BARBEQUE 4300 / 4300, BATH 3072 / 2457, RAMPSTEP 4710 / 3072, GREENHOU 3276 / 2867); the default record 0x80065364 is all zero. 3276 / 2867 quoted in `racer-physics.md` is only one circuit's pair. Still open: what [36]-[39] do and how hard each CHALLENGE circuit therefore is.
5. `G_80093ED4` (called after the target step) and +0x31C bit 31 (skips `RacerTurn`): not read.
6. Whether `AiFollowFloorDirection` is really the "floor direction follower" or has another caller path.

## 8. Secret options that change the AI (names from `frontend.md` section 4: feature n = row n)

| Feature | Row text | What the AI code does with it | Proof |
|---|---|---|---|
| 4 | SLOW CPUS | AI speed scale +0x114 = +0x11C / 4 and +0x158 / 4 | 0x8008EA08..0x8008EA50 |
| 7 | ULTIMATE AI | player factor of the AIs +409 in CHALLENGE; AI offsets fixed to {0, 40, 81, 122} (all four almost equal) | EXE 0x800395B4..0x800395C8, 0x80036324..0x80036354 |
| 2 | INFINITE POWER-UPS | charges full (`RacerItemGive` 0x800B3DD8) | 0x800B3DD8..0x800B3DFC |
| 5 | TANKS MODE | power-ups never expire, humans start with a kind-16 pickup (`race-states.md`) | 0x800B3E6C, `RaceGoStart` 0x800A3B74 |
| 6 | TOUGH GUYS | harder knock-out between racers (knock push strength 1800 instead of 700; the threshold stays the bump meter 4096: corrected, see `collisions.md` batch 45) | (not re-read) |
