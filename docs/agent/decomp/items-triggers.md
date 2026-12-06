# Pickups, events and floor triggers (GAME.BIN, read in batch 5)

Racer offsets as in `racer-struct.md`. "(?)" = one site, meaning not confirmed.

## Pickups (chunk 6)

Record, 16 bytes: `{s16 x, y, z; u8 kind; u8 flags; u32 respawn time; u16 state; u16 0}`.
Registered at [0x80065444] (pointer) / [0x80065448] (count). `RacerPickupCheck` 0x80029D48
(called by `RacerUpdate` when +0x320 bit 17 is set, in game modes with flag 0x400 or mode 4):

```
for each pickup not taken (state bit 0) and kind != 3:
    if |z - racer z| < 163 and (dx^2 + dy^2) < 163^2:            // racer position +0x19C
        taken time = now, or now - 1800 (comes back sooner) when the racer's charges were
        already full and the kind is not 12-21
        state |= 1 (taken); return kind (kinds 12-21 only in game modes 0 and 1)
```

Kinds on the 41 circuits: 1 (most, 340), 4 (the 4 bonus circuits, 30 each), 2, 3, 12, 13, 15, 16,
18, 20. `RacerUpdate` dispatches the kind through the table at 0x80085490:

| Kind | Effect |
|---|---|
| 1, 2 | one more charge in the racer's item word +0x2A0 (bits 0-3, up to the maximum in bits 4-7) |
| 4, 6 | game-wide counter byte at EXE 0x80065A25 + 1 (bonus tokens) |
| 1, 2, 4, 6 | sound 5 |
| 12-21 | stored in the per-frame event table 0x800BDD38[slot], sound 15; `RaceUpdate` passes the first one to `RacerItemGive` 0x800B3DA4 (item type (kind - 12) / 2 in +0x2A0 bits 13-18, active bit 19, start time +0x2A4) |
| all | sparkle effect 0x800313C4 at the racer, rumble line 29 |

## Racer vibration (was "voice", corrected in batch 48)

`RacerRumble(racer, line)` 0x800B3B70: only for human racers (+0x31C bits 0 and 10 clear)
whose VIBRATION option is on (bit per player at EXE 0x80065A0C +0x39F); starts entry `line`
of the table 0x800BF050 on that player's pad: bit 0 small motor, bits 1-8 large-motor
strength, bits 9+ duration in ms (250, 700, 1200 or 1700). Lines seen: 0-2 bump strength,
3 speed effect, 29 pickup. Details: `sound.md`, batch 48.

## Floor triggers (`RacerTriggerUpdate` 0x80092EBC, from `RacerSurfaceUpdate`)

Trigger code = +0x374 (floor pattern chunk 20, or polygon `PolyTrigger`). Skipped while the
player's state (0x80053360 / 0x80053388 on the race context) is 21 or 22. Table at 0x80085268,
64 entries; 44 codes do nothing here.

| Code | Effect |
|---|---|
| 1, 15, 51, 53 | fall out (`RacerFallOut`) when floating (state 1 or 8) or on a floor grid; reason 0, 12 (code 15), 5 (51-52), 6 (53-54) |
| 11 | fall out, reason 1 |
| 44, 52, 54, 63 | as code 1 when floating / on a grid; otherwise fall out reason 3 unless +0x320 bit 7 |
| 20 | fall out reason 3 when racing (0x800A2D88) and on a grid |
| 30 | fall out reason 13 when touching something (+0x210) |
| 48 | fall out reason 7 when the contact polygon also has trigger 48 |
| 33, 34, 8 / 35 | jump pads: move mode 6, vertical speed -960 / -1600 / -2560 (needs +0x31C bits 3 and 7) |
| 45, 46, 47 | speed ramps (speed >= 820): vertical speed = speed x -0.5 / x -0.75 / x -1 |
| 32 | +0x36F = random byte |
| 3 | special movement zone handled in `RacerCollide` (`racer-physics.md`) |
| 23 | +0x168 counter (+819) (?) |
| 31 | `AiFollowFloorDirection` uses the floor direction |
| 49 | slope slide (locomotion state 5) |

`RacerFallOut(racer, reason, ?)` 0x800A1150 sets +0x31C bit 15 (falling), stores the reason in
+0x3B4 (the 14-way switch at 0x80093B08 picks the respawn animation/sound) and calls the
respawn helpers 0x800A2214, 0x80097134, 0x800A2344.

## What this allows

- New pickups: append chunk 6 records (kind 1 charge, 4 token, 12-21 weapon) - format above.
- New jump pads / kill zones: paint trigger codes (chunk 20 patterns, floor byte 3) - codes above.

## Power-ups and charge attacks (read in batch 16)

Item word racer +0x2A0 (`RacerItemGive` 0x800B3DA4 and readers):

| Bits | Meaning |
|---|---|
| 0-3 | charges held (cheat `FeatureOn(2)` fills 4) |
| 4-7 | maximum charges |
| 8-10 | charge attack level in use (1-4, 0 = none) |
| 11-12 | attack variant (2 per character) (?) |
| 13-18 | power-up type = (pickup kind - 12) / 2, 0-4 |
| 19 | power-up active |
| 20 | copied from the type record flags bit 4 |
| 21-23 | power-up state (non-zero ends it on the next give) |

Start time at +0x2A4, duration at +0x2A8; `RacerItemGive` ends the previous one with
`RacerItemEnd` 0x800B497C when it is still running, and the update ends it when
`start + duration` has passed (unless `FeatureOn(5)`).

**Power-up types** (records of 24 bytes at GAME.BIN 0x800BF0F8, 5 types, same layout as an
attack record below plus +0x14 = effect function, copied to racer +0x2B0 and called when the
power-up starts (attaches a visual effect object to the racer with
`RacerEffectAttach` 0x800AB908 and fades its colour with 0x8003AA98):

| Type | Pickup kinds | Duration | Effect function, effect id |
|---|---|---|---|
| 0 | 12, 13 | 10 s | 0x800AF864, effect 19 |
| 1 | 14, 15 | 10 s | 0x800AF90C, effect 16, colour fade to (24, 24, 24) in 500 ms |
| 2 | 16, 17 | 15 s | 0x800AF988, effect 20 |
| 3 | 18, 19 | 10 s | 0x800AFA14, effect 18, fade to white in 1000 ms |
| 4 | 20, 21 | 5 s | 0x800AFA9C, effect 17 |

What each power-up does to the race (speed, size, weapon) is in the code that reads the
record (`RacerAttackRecord` callers 0x800B4304, 0x800B5464, 0x800B5700), not read yet.

**Charge attacks**: `RacerAttackRecord(racer)` 0x800B6FA4 returns the power-up record when
one is active, else the charge-attack record `0x800BF170 + character * 176 + variant * 88
+ (level - 1) * 20` (character = racer byte +0x334; 12 characters x 2 variants x 4 levels of
20 bytes): each character has its own attacks, stronger with more charges.

## Attack record (read in batch 17)

Shared by power-ups and charge attacks (`AttackStart` GAME.BIN 0x800B5434,
`AttackTargets` 0x800B56BC):

| Offset | What |
|---|---|
| +0 | bits 0-4 flags: bit 0 held (state 1), bit 2 instant (state 2, calls the effect function), bit 3 / 4 (?); bit 2 clear also plays the racer event 13; bits 5-20 duration in ms |
| +4 | area radius (grows with the level: V4 655 / 860 / 860 / 1064) |
| +6 | area height (409 everywhere) |
| +8 | area half-angle around the racer's heading (4096 per turn; 0 = all around) |
| +0xA, +0xC, +0xE | locked-target distance, height, half-angle |
| +0x10 | bits 0-3 number of locked targets (only V4's first attack: 1 / 3 / 3 / 5), bit 4 -> item word bit 20 |

`AttackStart` sets the duration and start time (racer +0x294 / +0x290), takes the level's
charges off (+0x2A0 bits 0-3, unless `FeatureOn(2)`), clears the AI mode, and moves the item
state to 1 (held) or 2 (instant). `AttackTargets` first picks up to `targets` racers among the
nearby ones (racer +0x268 list) inside the locked cone, then every racer inside the area
(other teams only in VS TEAMS).

Examples (12 characters x 2 attacks x 4 levels): V4 attack 1 = 10 s homing on 1-5 racers;
VORTEX attack 1 = 5-8 s all around (angle 0), radius 245-491; PROJECT X attack 1 = 30 s,
radius 901-1802. The power-ups have no targets (+0x10 bits 0-3 = 0): they are timed effects
on the racer itself.

## Attack targets and effects (batch 18, partial)

`AttackTargets` sorts the candidates by distance (racer distance table +0x338), keeps the
nearest ones (locked targets first, then the area), and writes them to the attacker's target
list racer +0x268 (count in +0x29C bits 12-15). Hits from attacks do **not** use the
racer-vs-racer knock (+0x2D8 kinds 32-34 come only from `RacersCollidePairs`).

The visible part of a power-up or attack is an effect object: `RacerEffectAttach(racer, id)`
0x800AB908 -> `EffectSpawn(set, owner, id)` EXE 0x80030C9C, which takes an object from the
shared object pool (type descriptor 0x80068088, object type 3; batch 52) for a model of the race effect set (GAME.BIN 0x800BEF28,
ids 0-67) and links it to the racer (+0x2AC holds the attack's effect object).

Each chosen racer is marked in its own item word +0x2A0 bits 28-29: 2 for a locked target,
1 for an area target (not overwriting a 2); the attacker counts them in +0x29C bits 8-11
(locked) and 12-15. Readers of those bits: 0x800B6580 plays sound 22 (warning) when a human
racer that is on screen (+0x31C bit 2; batch 70: the on-screen flag, not a human flag) is targeted, and the function around 0x800B67E8 uses the target's
screen position (+0x328 / +0x32A) for each marked racer: the lock-on marker of the HUD (?).

Not found yet: what an attack does to each target (slow-down, spin, shrink...). It is not in
the attack record; it must be in each attack's effect object or in the code that reads the
target list +0x268 every frame.

## Following the attack effects (batch 19, partial)

- `TargetMarksAge` GAME.BIN 0x800B7210 (every frame from `RaceUpdate`): moves the target
  marks (item word bits 28-29) to bits 30-31 (last frame) and clears them. The marks only
  drive the warning sound and `HudTargetMarkers` 0x800B6668 (from `RaceDraw`, 15 GPU
  primitive calls): they are a display, not the hit.
- The effect function at racer +0x2B0 comes only from the power-up records (+0x14): charge
  attacks have none.
- Starting an attack (and `RacerItemGive`) asks the per-player control state machine for a
  state: `RacerControlState(racer, event, priority)` 0x800A44E8 with event 13 (attack:
  state 14) or 6 (back to racing), priority 3 (batch 28: callers send **events**, see
  below), on the race context 0x800BE434 slot +0x336 (generic state
  machine EXE 0x800532A0 / 0x80052B7C: per-slot 12-byte entry, word 0 with the current state
  in bits 7-13, a requested state in bits 14-20, its priority in bits 21-23 and bit 31 = just
  entered, word 1 the time the state started; `StateGet`, `StatePending`, `StateElapsed`,
  `StateJustEntered`, `StateFirstOfState`, `StateCount`: `helpers.md`). The same machine holds the states 21 and 22 seen
  by the floor triggers.

So an attack's action is most likely in the handlers of the attack states (the table and
the event rules are read below).

## The control state table (batch 20, found with a live trace of the demo race)

Method: the demo race on the debug build (native resolution, `PSX_INTERNAL_RESOLUTION=native`)
with a watcher that polls the 4 racers' item words and, on an attack start, records 2.5 s of
function entries and every write to the racers. Two AI attacks were caught (TWISTER attack 2
level 1, VORTEX attack 1).

When the handlers run (`race-states.md`, batch 35): in a state record `{info, +4, +8, +12}` the
+4 handler (named `State<N>Enter` here) runs **every logic tick** (EXE `StateMachineTick`, jalr
0x80052E60; the handler itself is gated by `StateJustEntered` / `StateFirstOfState`, so the
one-time work happens on the first tick), the +8 handler (`State<N>Update`) runs in the **draw
pass** (EXE 0x800536D4, jalr 0x80053740, from `RaceDraw`) and the +12 handler (`State<N>Exit`)
on the transition (`StateMachineApply` 0x80052EA8, jalr 0x80052F60). The names are kept.

The per-racer control state machine (`StateMachineRequest` on the race context 0x800BE434)
uses a table of **57 states** at GAME.BIN 0x800BE098, 16 bytes each:
`{u32 info, enter, update, exit}`; info bits 0-15 = time limit in ms (0xFFFF = none, 1000
for states 4-6, 20, 28), bits 16-23 = the event sent when the time limit runs out (batch
28: 0 = next state, 6 = back to racing), bits 24-31 = flags (?).

| States | What (from their code and callers) |
|---|---|
| 0 | race start: `RacerPlaceOnTrack`, floor, camera zone |
| 1-3 | countdown and start: music (`MusicPlay`), camera preset 9 |
| 4-6 | the start countdown: about 1 s each, all racers together, controls locked (+0x31C bit 24), sound and animation 16; seen live in batch 27 |
| 7-11 | racing, one state per game mode: 7 VS, 8 VS TEAMS, 9 CHALLENGE (the demo, seen live), 10 TIME-TRIAL, 11 bonus round (batch 28); enter 0x800A3AD4 = `RaceGoStart` (`race-states.md`) |
| 12-15 | attack states (events 7, 8, 13, 14; `AttackStart` and `RacerItemGive` send 13 -> 14); 12 and 13 end a running power-up first |
| 16, 17 | respawn after a fall (events 10 and 9 from `RacerFallOut`) (animations 24 / 40, respawn helpers 0x800A2214, 0x800A2344) |
| 18-20 | warp to a racing-line marker (`MarkerForDistance`), 20 gives an item back on exit |
| 21-49, 53-55 | reactions: each ends the power-up, plays a reaction animation (15, 24, 25, 27, 36, 40...) and resets the move mode on exit |
| 49 | stunned (`RacerStun`, event 36): still driving, cannot be knocked or targeted, effect 63 above the racer; back to racing when the effect ends |
| 50-52 | event shots with camera preset 8: 50 after the respawn helper 0x800A2344 (event 42, then warp state 18), 51 and 52 from `RacerLapDone` / `RacerUpdate` (events 43 / 44 = success / failure shots: states 51 winner, 52 loser, `race-states.md`) |
| 56 | end of race |

In the TWISTER capture the hit racers went through state 29 (PROJECT X: animation 24) and
a fall-out (V4, reason 3) followed by the respawn states 16 and 17: TWISTER's attack throws
racers about. Which event each attack sends to its victims (state 29 = event 23) is computed
in code not yet read (callers with a computed event: 0x800A448C's callers, 0x800B0458,
0x800A1790...); the stun path (event 36 -> state 49) is in the events section below.

> Batch 48 correction: the function first read as `RacerVoice` (0x800B3B70) starts a controller **vibration** pattern (table GAME 0x800BF050: motor bits and 250-1700 ms), not a voice line; it is now `RacerRumble`, and "voice N" in this file became "rumble N" (`sound.md`, batch 48).

## Who sends the reaction events: the character attack overlays (batch 29)

Most reaction events (15-41) have no sender in the EXE or the `BIN/*.BIN` overlays: they are
sent from two more code files, `BIN/SA_BIN.MNG` and `BIN/DOB_BIN.MNG`. Each MUNG entry holds
one data chunk (type 0) whose payload is a small code overlay `{u32 id, u32 0}` + MIPS code
(`formats/mung.md`). `SA_BIN` has 12 entries, one per character in `CharacterName` order
(ids 23-34): the **special attacks**. `DOB_BIN` has 32 (ids 35-66), loaded by
0x8002A79C; `SA_BIN` is loaded by 0x8002A69C (not in TIME-TRIAL), only the modules of the
characters in the race. Calls into the EXE and GAME.BIN are absolute, so
`tools/re/mngcode.py` lists them with the constant passed:

| Character | Events sent (-> state) | Effects attached | Falls (reason) |
|---|---|---|---|
| 0 V4 | 21 (27), 29 (38) | 30-33 | 2 |
| 1 VORTEX | through `StateMachineRequest` (computed) | 21-23 | 2 |
| 2 TWISTER | 23 (29), 30 (39) | 37-40 | 2 |
| 3 MESME | 18 (24), 28 (36) | 24, 25 | 2 |
| 4 WALDO | 34 (43) | 46-49 | 6, 10 (batch 33) |
| 5 PYRA | none | 58, 59, 62 | |
| 6 BEATBOX | 38 (44), 39 (45) | 50-53 | 2 (batch 33: the 39 first read was the event constant of the same call) |
| 7 MAW MAW | 33 (42), 36 (49 = `RacerStun`'s stun) | 43-45, 63 (the stun effect) | computed |
| 8 DYNAMO | 20 (26), 24 (30) | 34-36 | |
| 9 ROACH | 31 (40), 32 (41) | 41, 42, 6 | 2 (batch 33) |
| 10 TOXIN | 41 (47) | 54-57 | 2 |
| 11 PROJECT X | 40 (46) | 26-29, 36 | 2 |

Every module also sends event 6 (back to racing). So the effect ids 21-62 are the
characters' attack effects, and each character's reactions are its own: the reaction states
21-48 are per attack, not per kind of hit. This matches the batch 20 capture (TWISTER's
victims in state 29). Whether each event goes to the victim or to the attacker needs the code
read.

**Link and load address (batch 30).** Every module is linked with its payload at 0x800C9878
(code from 0x800C9880). In the demo race (characters V4, WALDO, MESME, MAW MAW) the four
modules sat back to back in the heap (0x801D0738, 0x801D50C4, 0x801D9500, 0x801DD614): the
loader copies each one and moves only the `j` / `jal` whose target is inside the module (the
RAM copy differs from the disc only in those words). The race effect table GAME.BIN
0x800BE9D8 holds link addresses for effects 21-59, and each of these effects' callbacks lies
in the module of the character that attaches it (`mngcode.py SA <n>` lists them; effect 36
is in GAME.BIN and shared by DYNAMO and PROJECT X; 60-67 are GAME.BIN effects). So a
module can be disassembled at its link address: `mngcode.py SA 2 --dis`.

`DOB_BIN` modules send events 16 (22), 20 (26), 25 (31) and 35 (48), and falls.

**What the DOB modules are (batch 32): the code of circuit objects.** Chunk 1 of each `.GT`
lists the circuit's objects as `{u16 type 1-68, u16 size, ...}` records
(`formats/tables.md`). At load, 0x8002A8A8 (registered at EXE 0x800655EC as a chunk handler)
walks them, maps each type through the EXE table 0x800655A8 (68 signed bytes: DOB module or
-1) and collects the modules to load (a bit mask at 0x80065658, at most 5); 0x8002A79C then
loads them, and GAME 0x80085B38 hooks their functions (table 0x800BFA18) using 0x8002A864
(module -> type). Type 13 is in all 41 circuits and has no module; examples with a module:

| Circuit | Object types with a module (type -> DOB module) |
|---|---|
| BONUS1-4, RATMAZE2 | 55, 57, 58 -> 19 |
| TRAIN1 / TRAIN2 | 5 -> 20 / 52 -> 21, 33 -> 29 |
| CONSOLE | 15 -> 28, 19 -> 7, 48 -> 16 |
| RESTAURA | 10 -> 25, 28 -> 0, 30 -> 1 |
| WEBWARS | 10 -> 25, 39 -> 31, 40 -> 27 |
| GREENHOU | 37 -> 26 |

The full list per circuit: the snippet in `tools/tests/test_disc.py::test_circuit_objects`.
Which object each type is (a train, a moving hazard...) needs a look in game.

## Reading an attack module: MAW MAW (batch 31)

`mngcode.py SA 7 --dis`, effects 43-45 (callbacks `(racer, effect object)`; the object's
+0x12A is a phase counter, +0x104 the racer the attack holds):

- **Effect 43 (attack 1, a grab).** The update moves through phases: phase 3 plays rumble 14
  and a sound at the held racer; phase 4 sends the held racer (+0x104) event 33 (-> state
  42) and ends its power-up (`RacerItemEnd`); later phases can make it fall
  (`RacerFallOut(held, ...)`), and when the grab ends (phase handler or the effect's end
  0x800CC36C) a held racer still in state 42 gets event 6 (back to racing). State 42 is
  therefore "held by MAW MAW".
- **Effect 45 (attack 2, a stun area).** Its update 0x800CBAD8 loops over the racers in
  range and stuns them like `RacerStun`: if the racer already has the stun effect 63, its
  counter (+0x11A) grows by 1 (2 at attack level 2); else event 36 (-> state 49),
  `RacerItemEnd` and a new effect 63 attached to that racer, holding it in +0x104.

Across the 12 modules, the racer given to `RacerControlStateLow` comes from the effect's
racer fields (+0x104 / +0x108), the attacker's target list (+0x268, TWISTER and MESME) or a
loop over the racers: the reaction events go to the **victims** (read in MAW MAW, the others
by where the racer comes from (?)), and event 6 hands them back to the racing state.

## The special attacks of every character (batch 33)

**Which effect is which attack.** After the four level records of each charge attack
(`0x800BF170 + character * 176 + attack * 88`, "attack 1" and "attack 2" = the two variants)
the record table holds one more word: the attack's **entry function**, a link address inside
the character's `SA_BIN` module (`tools/re/mngcode.py SA <n>` now prints it with the effects
it attaches; checked for all 24 attacks by `test_attack_functions`). The entry function
attaches the first effect of the attack with `RacerEffectAttach` and copies the attack level
(racer +0x2A0 bits 8-10 -> effect +0xF8 bits 8-13, `lw 672(racer)`) and the locked targets
(racer +0x268 list, count in +0x29C bits 8-11) into it (V4 attack 1: loop 0x800C98D0-0x800C9914). The other effects of a character are
created by the first one (or by its hit code): `Attach(victim, 40)`, ... The effect object
fields used everywhere: +0x0C owner (the attacker), +0x104 the attacker or the first victim,
+0x108 the victim, +0x110 flags / variant, +0xF8 bits 8-13 the attack level. A victim is
chosen by the same few checks: not the attacker, racer +0x31C bit 20 (targetable), a range
test `0x80030128(effect, racer)` and a gate call `0x800526D8` (returns a count read from the
structure at 0x8007F750: a free slot in a pool (?)); then `RacerControlStateLow(victim, event)`
must accept the event (it refuses when the victim is already in a stronger state), the
victim's power-up is ended (`RacerItemEnd`) and a holding effect is attached **to the
victim** (`RacerEffectAttach(victim, id)` or an unowned object with the victim in +0x108).
Event 6 (back to racing) is sent when that holding effect ends, if the victim is still in the
state the attack put it in: **no reaction state has a time limit** (info bits 0-15 = 0xFFFF
for 24, 26, 27, 29, 30, 36-47, 49), so the effect's end is what gives the racer back.

| Character | Attack 1 (function -> effects) | Attack 2 (function -> effects) |
|---|---|---|
| V4 | 0x800C9880 -> 32 (+33) | 0x800C99F0 -> 30 (+31, spawns more 30) |
| VORTEX | 0x800CC418 -> 23 | 0x800CC33C -> 21 (+22) |
| TWISTER | 0x800CC630 -> 39 (+40) | 0x800CC6C4 -> 37 (+38) |
| MESME | 0x800CDB14 -> 24 | 0x800C9880 -> 25 |
| WALDO | 0x800C9880 -> 46 (+47) | 0x800C9AB0 -> 48 (+49) |
| PYRA | 0x800CA728 -> 59 (+GAME effect 62) | 0x800CA7DC -> 58 |
| BEATBOX | 0x800CBB58 -> 50 (+51, 52) | 0x800C9880 -> 53 |
| MAW MAW | 0x800C9880 -> 43 (+44) | 0x800CC1EC -> 45 (+GAME effect 63) |
| DYNAMO | 0x800CBC04 -> 34 (+GAME effect 36) | 0x800CBCD4 -> 35 (+36) |
| ROACH | 0x800C9880 -> 42 | 0x800C997C -> 41 |
| TOXIN | 0x800C9880 -> 54 (+55) | 0x800CBF4C -> 56 (+57) |
| PROJECT X | 0x800CD82C -> 26 (+27, 29) | 0x800CD8A8 -> 28 (+29, 36) |

(The functions of ROACH 2, BEATBOX 2, TOXIN 1 and WALDO 2 start with a `j` to the real body.)

What each effect does to the other racers (events: 18 -> state 24, 20 -> 26, 21 -> 27,
23 -> 29, 24 -> 30, 28 -> 36, 29 -> 38, 30 -> 39, 31 -> 40, 32 -> 41, 33 -> 42, 34 -> 43,
38 -> 44, 39 -> 45, 40 -> 46, 41 -> 47, 36 -> 49, rule table 0x800BDF78). "Level" is the attack
level 1-4; "falls" are `RacerFallOut(victim, reason, 0)`:

| Character, attack | Victim handling (code address) | Event -> state | Falls | End | What it is (plain) |
|---|---|---|---|---|---|
| V4 attack 1 | effect 32 update 0x800CC3DC: per locked target, event, rumble 8 on the attacker and 9 on the victim (0x800CC780, 0x800CC7AC), `RacerItemEnd`, effect 33 on the victim | 21 -> 27 (0x800CC76C) | reason 2 from effect 33's update (0x800CD77C), only at level 3-4 (levels 1-2 skip at 0x800CD754-0x800CD760) and when the victim's +0x31C bit 3 is set (0x800CD738) | effect 33 end 0x800CE140: event 6 if state 27 (0x800CE174) | homing shots at up to 5 locked racers (?) |
| V4 attack 2 | effect 30 update 0x800CA018 loops all racers (0x800CA3D4...): range test, bit 20, then by variant (set by the entry function at 0x800C9AA4-0x800C9B24: level 1-2 variant 0, level 3-4 variant 1; a limit field +0x10C set to 450 / 700 / 500 / 800, compared with the life counter +4 at 0x800CA120 (?)) | 29 -> 38 (0x800CA438) at level 1-2 | reason 2 (0x800CA458) at level 3-4 instead of the event | effect 31 update 0x800CB560: event 6 if state 38 (0x800CB6D4) | shock wave around V4: stuns, or knocks off at level 3-4 (?) |
| VORTEX attack 1 | none: effect 23 (start 0x800CAD00, update 0x800CB17C, end 0x800CCBB4) has no event, fall or push | none | none | | no victim code in the module (?): its effect on others is elsewhere or it is a self effect |
| VORTEX attack 2 | effect 21 update 0x800C9D3C, in its phase 2 (+0x10E = 2) loops all racers: range test, gate, `RacerFallOut`, `RacerItemEnd`, effect 22 on the victim holding the attacker in +0x104 (0x800CA130; the same body at 0x800CCD30). The entry function counts the live effects 21 (a word in the module's data) and, when 9 exist, ends one first (0x800CC354-0x800CC3B8) | none | reason 2 (0x800CA10C) | effect 22 update 0x800CCA70 stops when the victim leaves state 17 (respawn); its end 0x800CCB50 calls `StateMachineRequest(slot, 0, priority 2)` when the victim is still in state 17 (0x800CCB98) | knocks every racer in range off the track (?) |
| TWISTER attack 1 | effect 39 update 0x800C9D4C calls 0x800C9880 (0x800C9F58, 0x800CA0D8, 0x800CA338) for each locked target: gate 0x800526D8, aim test 0x800305C0, event, `RacerItemEnd`, unowned effect 40 with attacker +0x104 and victim +0x108 (0x800C99AC-0x800C99E0) | 30 -> 39 (0x800C9978) | reason 2 from effect 40's update 0x800CB108 (0x800CB20C) in its phase 2, when the victim is still in 39 or 17 | effect 40 end 0x800CC934: event 6 if state 39 (0x800CC968) | locked racers are caught, lifted, then dropped (?) |
| TWISTER attack 2 | effect 37 update 0x800CB8A0 loops all racers (0x800CBB6C-0x800CBBB4), range test 0x80030128, then 0x800CB640(racer, effect): racers inside the inner radius (record table 0x800BEF60, 12 bytes per level): event, `RacerItemEnd`, effect 38 on the victim (0x800CB7E4), recorded once in a mask (+0x10E); racers outside it are pulled to the centre with `RacerAddExternalPush` (0x800CB880) | 23 -> 29 (0x800CB6F4) | none | effect 38 (start 0x800CCAAC, update 0x800CCB64, end 0x800CCBC8): ends when the victim leaves state 29; end sends event 6 if state 29 (0x800CCC0C) | whirlwind that pulls racers in and holds them (?) |
| MESME attack 1 | one effect 24 per locked target (entry function 0x800CDB14, +0x104 = target, life 10 s). Update 0x800C9FB0: when 0x80030128 says it has reached the target, event + `RacerItemEnd` (0x800CA060-0x800CA078), then the effect rides on the target | 18 -> 24 | none | effect 24 end 0x800CDBDC: event 6 if the target is in state 24 (0x800CDC74) | homing mark that sticks to a racer (?) |
| MESME attack 2 | entry function 0x800C9880 per locked target: event, `RacerItemEnd`, effect 25 on the target (+0x104 attacker, +0x108 target; 0x800C98CC-0x800C9914) | 28 -> 36 (0x800C98CC) | reason 2 twice from effect 25's update 0x800CBABC (0x800CC3C4, 0x800CC66C) | update sends 6 (0x800CC02C); end 0x800CD998: event 6 if state 36 or 37 (0x800CDA00) | grabs locked racers (state 36, 37 after) and drops them (?) |
| WALDO attack 1 | effect 46 update 0x800C9EF4 (the entry function 0x800C9880 has three attach sites, 0x800C98D4 / 0x800C9970 / 0x800C99F4: probably 1-3 effects by level (?)): loops racers, aim test 0x800305C0, then at level 1-2 an event + effect 47 on the victim (0x800CA374-0x800CA39C) | 34 -> 43 (0x800CA374) | at level 3-4 reason **10** instead (0x800CA3EC, `a1 = 10` in the branch delay slot 0x800CA36C) | effect 47 end 0x800CD880: event 6 if state 43 (0x800CD8B8) | aimed shots that stun, or knock off at level 3-4 (?) |
| WALDO attack 2 | effect 48 (entry function 0x800C9AB8, counter) update 0x800CB998 spawns effect 49 (0x800CB7A0 from 0x800CBC88 and 0x800CBE74); effect 49 update 0x800CCFC4 loops all racers but the owner, range test: falls (two code paths by +0x11E: 0x800CD0C8-0x800CD134 and 0x800CD1A8-0x800CD214) | none | reason 6 (0x800CD114, 0x800CD1F4; also the callback 0x800CD940) | | falling objects / bombs that knock racers in range off (?) |
| PYRA attack 1 | effect 59 (entry function 0x800CA728): update 0x800CA100 attaches the GAME.BIN effect 62 on the owner at the impact point (0x800CA5EC, copies position +0x110.., level) | none in the module | effect 62 update 0x800A7918 loops the racers in range (0x800A79C4) and calls 0x800A7E48(racer, effect) = `RacerFallOut(racer, 10)`, `RacerItemEnd`, effect 60 | | a projectile that, on landing, makes the blast wave of effect 62 (described in `power-ups.md`, which found the same effect in the type 2 power-up): racers inside fall with reason 10 (?) |
| PYRA attack 2 | effect 58 (entry function 0x800CA7DC): update 0x800C9B78 only moves / draws | none | none | | no victim code found (?) |
| BEATBOX attack 1 | effect 50 (entry function 0x800CBB58) update 0x800C995C spawns pulses effect 51 (0x800C9A2C); effect 51 update 0x800C9EDC: range test 0x80030128, gate, event 38, `RacerItemEnd`, effect 52 on the victim (0x800CA134-0x800CA158; same body at 0x800CC160) | 38 -> 44 | none | effect 52 end 0x800CBF80: event 6 if state 44 (0x800CBFB8) | sound wave: pulses that stun racers in range (?) |
| BEATBOX attack 2 | effect 53 (entry function 0x800C9880 -> 0x800C9888) update 0x800CAE60 calls 0x800CAB4C(racer, effect) for one racer (needs +0x108 empty): by level | 39 -> 45 (0x800CAB90) at level 1-2 | reason 2 at level 3-4 (0x800CABA4, `a1 = 2` in the delay slot 0x800CAB8C) | effect 53 end 0x800CBFD0: event 6 if state 45 (0x800CC00C) | one racer is captured by a projectile (?) |
| DYNAMO attack 1 | effect 34 (entry function 0x800CBC04) start 0x800CB9E4: for each locked target (count in +0x105, list +0x108...): gate, event, rumble 12, `RacerItemEnd` | 20 -> 26 (0x800CBA34) | none | effect 34 update 0x800C99DC / timer 0x800CA068 / end 0x800CBB00 send 6 (0x800C9C44, 0x800CA0D0, 0x800CBB60); the update attaches the GAME effect 36 (0x800C9A90...) | all locked racers are held (shocked?) together for the whole attack (?) |
| DYNAMO attack 2 | effect 35 (entry function 0x800CBCD4) update 0x800CA5D0 loops all racers with a bit mask of those already caught (one bit per racer in a byte of the effect's data): a racer in range gets event 20 + rumble 13 and is moved (0x80034B88); a racer that reaches the centre (test 0x8008BE7C) gets event 24 and effect 36; a racer that leaves loses state 26 by event 6 (0x800CAFD4) | 20 -> 26 (0x800CACB8), 24 -> 30 (0x800CAC34, 0x800CAE9C) | none | timer 0x800CB08C and end 0x800CB808 send 6 (0x800CB138, 0x800CB8A4) | attractor: pulls racers in, then holds them (?) |
| ROACH attack 1 | effect 42 (entry function 0x800C9880): update 0x800CB068, a racer within 6145 (squared distance) of the effect in range of +0x108: when closer than 61, event + `RacerItemEnd` (0x800CB7A4) | 32 -> 41 | reason 2 when the hold (5000 ms, +0x10C) runs out (0x800CBD74, `a1 = 2` in the delay slot 0x800CBCD8) | end 0x800CCB7C: event 6 (0x800CCBD0) | swallows a racer and spits it out off the track (?) |
| ROACH attack 2 | effect 41 (entry function 0x800C997C -> 0x800C9984): hit code 0x800C9EF8 (inside update 0x800CA05C): one victim (+0x108 must be empty), event, `RacerItemEnd`, hold 5000 ms (2500 ms at level 1-2) | 31 -> 40 (0x800C9F2C) | none | update sends 6 (0x800CA4DC); end 0x800CCA2C (0x800CCA80) | a trap that catches one racer (?) |
| TOXIN attack 1 | effect 54 (entry function 0x800C9888): update 0x800C9B54 loops all racers but the owner: range test, `RacerFallOut`, `RacerItemEnd`, effect 55 on the victim (0x800CA194-0x800CA1B8) | none | reason 2 | | poison cloud: every racer in range falls (?) |
| TOXIN attack 2 | effect 56 (entry function 0x800CBF4C) update 0x800CAF40 (it spawns more 56 through 0x800CADBC from 0x800CB0A8): racers in range: gate, bit 20, event, `RacerItemEnd`, effect 57 (0x800CB2C8-0x800CB2EC; same body at 0x800CC0EC) | 41 -> 47 | none | effect 57 end 0x800CBDB8: event 6 if state 47 (0x800CBDF0) | spreading poison puddle that slows racers (?) |
| PROJECT X attack 1 | effect 26 (entry function 0x800CD82C) update 0x800C99E4 spawns effect 27 (0x800C9B60); effect 27 update 0x800CD958 uses hit code 0x800CB7B8 (pointer at 0x800CD9B4): a racer is hit once (mask +0x106), only when the effect's distance field +0x108 > 1024: level 1-2 event + effect 29, level 3-4 reason 2 + effect 29 | 40 -> 46 (0x800CB82C) | reason 2 (0x800CB890) | effect 29 end 0x800CDBE4: event 6 if state 46 (0x800CDC28) | expanding wave around the character (?) |
| PROJECT X attack 2 | effect 28 (entry function 0x800CD8A8) update 0x800CC2B4 uses hit code 0x800CC164 (pointer at 0x800CC6F4): level 1-2 event + effect 29; level 3-4 reason 2 when the victim's +0x31C bit 3 is set, else the event | 40 -> 46 (0x800CC194, 0x800CC244) | reason 2 (0x800CC1F4) | same effect 29 | second wave, GAME effect 36 attached at its start (0x800CC018) (?) |
| MAW MAW | batch 31 (grab: event 33 -> 42 and effect 44; stun area: event 36 -> 49 and effect 63) | 33 -> 42, 36 -> 49 | | | |

Notes:

- A recurring pattern: a hit code with a "level 1-2 = reaction state, level 3-4 = fall-out"
  split (V4 attack 2 and, through effect 33, attack 1; WALDO 1; BEATBOX 2; PROJECT X both). The
  level test is `((+0xF8 >> 8) & 0x3F) < 3` (`sltiu 3`) or a compare with 256 / 512 / 768.
- Fall reasons used: 2 (V4, VORTEX, TWISTER, MESME, BEATBOX 2, ROACH 1, TOXIN 1, PROJECT X),
  6 (WALDO 2), 10 (WALDO 1 and the GAME.BIN hazard effect 62 of PYRA; the circuit lasers also
  use 10, batch 34). The reasons pick the respawn animation (14-way switch 0x80093B08).
- States each attack module sends (all from the table above): 24 (MESME 1), 26 (DYNAMO 1, 2;
  the circuit objects of type 18 send it too, batch 34), 27 (V4 1), 29 (TWISTER 2), 30 (DYNAMO 2),
  36 (MESME 2), 38 (V4 2), 39 (TWISTER 1), 40 (ROACH 2), 41 (ROACH 1), 42 (MAW MAW 1), 43
  (WALDO 1), 44 (BEATBOX 1), 45 (BEATBOX 2), 46 (PROJECT X), 47 (TOXIN 2), 49 (MAW MAW 2, the
  stun `RacerStun`). VORTEX and PYRA send no event.
- The gate `0x800526D8` is the same call everywhere; the range test `0x80030128` takes
  `(effect object, racer, 0, 0)` and is a volume test against the effect's position and size
  (294 instructions, matrices; not read).
- Not read: what makes VORTEX attack 1 and PYRA attack 2 matter to other racers (they have
  no victim code in their module), the movement of the effects (projectile paths), and the
  per-level radii (the tables 0x800BEF60.. and `0x800BF170` records).

## Circuit object modules (batch 34)

`python3 tools/re/mngcode.py DOB [n]` now lists, for each module, its object types, the five
callbacks of each type and the circuits that use it.

**How a module is hooked.** The GAME.BIN table at 0x800BF9C8 has one row of 40 bytes per object
type (0-67): five callbacks as linked (words +0 to +0x10, filled in the file: addresses of the
module code with the link base 0x800C9878, or addresses in GAME.BIN for the types GAME.BIN
creates itself) and five **relocated** copies at +0x14 to +0x24. `ObjectModulesHook`
0x80085B38 first copies +0..+0x10 to +0x14..+0x24 for the types 1-67 (loop 0x80085B74-0x80085BA8);
then, for each of the 32 module numbers, if its bit is set in the mask 0x80065658 (it was
loaded) it finds the module's types with `ObjectTypeOfModule` and writes, for each non-zero
callback, `address - 0x800C9878 + the load address of the module's code` (0x80085C30-0x80085C54;
the load address is word +8 of the module's 16-byte record in the list at 0x8006565C, plus 12), then calls 0x8002114C with
the link base (relocation of the module's `j` / `jal`, batch 30 (?)); if the module was not
loaded the five copies are zeroed (0x80085C14-0x80085C28).

The five slots, in table order, and who calls them (`ObjCreateKind<K>` of GAME.BIN use the same
table):

| Slot | Table word | Called by | Meaning |
|---|---|---|---|
| 0 create | +0x14 | `0x800B91F8` (jalr 0x800B9288): walks the `.GT` chunk 1 records (`0x80064F64`: pointer and count), calls the type's create with `a0 = record + 4` (just after `{u16 type, u16 size}`) | reads the record, allocates the object, returns the address of the next record (`a0 + size - 4`: type 2 of size 24 returns `a0 + 20` at 0x800CA200; type 43 of size 4 returns `a0`) |
| 1 reset | +0x18 -> object +0x20 | `0x80024368` for every object, from `RacerPlaceOnTrack` (0x800A3194) | puts the object back to its start state (race start) |
| 2 tick | +0x1C -> object +0x14 | `ObjectsDraw` 0x80023690 (jalr 0x80023728), once per frame for every object, after storing the frame time in 0x80064F6C | per-frame logic and moving of the instance (the racer hit tests are here) |
| 3 draw | +0x20 -> object +0x18 | 0x80023E88 for every object, from `RaceDraw` (0x800A4398) | drawing of sprites (`SpriteDraw3D`, `Sprite3D*`) |
| 4 destroy | +0x24 -> object +0x1C | 0x80023EDC at circuit clear (from 0x80028EF8, call at 0x80028F68); default 0x8002432C (frees the instance +0x24 and the object) | |

The copying of slots 1-4 into the object header is done by `ObjectAlloc(kind, size)` 0x800B92C0,
which every create function of a module calls (it calls the plain allocator 0x80024014, then
copies the table row of `kind`: 0x800B92EC-0x800B9318). The modules call it with the type number
and the object size (type 2: 92 bytes, 43: 84, 27: 76); type 2 keeps the record pointer in +0x4C
and its phase in +0x50. Helpers seen all over the modules: `0x8004A5A0(1)` (a clock in ms (?)) and
`0x8004A09C` (a random number, usually reduced with the divide-by-1000 constant 0x10624DD3).

**Record layout (two types read).** Type 2 (LASER, 19 records of 24 bytes): payload from
`record + 4`: s16 x, y, z of a first point (+0, +2, +4) and of a second point (+6, +8, +10), a
field at +16 (0 and 1 seen; the reset puts the phase +0x50 to 1 when it is below 2), the rest not
read. The tick (0x800C9C50) loops over the racers; the two points differ along one axis, and the
test is a thin column along that axis: if the first fields are equal (`lh 0(record)` against
`lh 6(record)`, 0x800C9D4C-0x800C9D58) the window is on the second field (+2 and +8 with a margin
of 210) and the circle on the first and third, otherwise the window is on the first (+0 and +6)
and the circle on the second and third; the racer position is +0x184, +0x188, +0x18C scaled by
1/32 (+0x18C reduced by half of +0x1EC). **Only while the object phase +0x50 is 1** a racer inside
gets `RacerFallOut(racer, 10, 0)` (0x800C9EAC and 0x800CA060) and a positional sound. The draw
callback 0x800CA214 calls the beam drawing (module function 0x800C9880: `Sprite3DPoint` x6,
`SpriteDraw3D` x2) only in phase 1 (0x800CA21C-0x800CA22C). Type 43 (record of 4 bytes, no payload)
has a create that only allocates and zeroes +0x4C and +0x50.

**Modules and circuits** (object counts from chunk 1 of every `.GT`; types without a module are
listed after the table):

| Module (id) | Type -> circuits | What the code does (facts) | Guess |
|---|---|---|---|
| 0 (35) | 28 -> RESTAURA x1 | reset and tick use random numbers; draw = `SpriteDraw3D`; create also `HeapAlloc`s a buffer | sprite particle emitter (steam or sparks) (?) |
| 1 (36) | 30 -> RESTAURA x1 | same family (random numbers, `SpriteDraw3D`, `HeapAlloc`) | sprite particle emitter (?) |
| 2 (37) | 26 -> none | camera matrix (`CameraMatrixSet`), `RotMatrixYXZ`, `FixDiv`; no circuit has it | unused object type |
| 3 (38) | 34 -> FIGEIGHT x1 | moves a model instance (`InstanceSetPosition`) from a clock, `ModelSetDepthBias` at create | moving decoration (?) |
| 4 (39) | 63 -> FLUME x1 | reset plays two sounds (`SoundPlay` x2), tick measures vectors (`VecLength`, `VecDiv`), draw calls `CameraMatrixSet` | sound / camera effect of the gutter (?) |
| 5 (40) | 16 -> NURSERY x1 | tick: positional sound, instance move; reset: `AnimPlay` | animated decoration with sound (?) |
| 6 (41) | 21 -> RATMAZE1 x3 | tick: instance move, reset: positional sound and random | decoration that moves and makes a sound (?) |
| 7 (42) | 19 -> CONSOLE x1 | tick: a racer test (`0x800A2D88`), positional sound, `InstanceHide` / `InstanceShow` | marker or pickup that hides and shows (?) |
| 8 (43) | 35 -> CROQUET x1, FROZENPO x1 | tick: `AnimPlay` x4, random numbers x7, instance hide / show and move, sounds | animated creature that wanders (?) |
| 9 (44) | 27 -> none | 96 bytes: create (`ObjectAlloc(27, 76)`), an empty tick and a destroy | unused stub type |
| 10 (45) | 9 -> NURSERY x1 | tick 0x800C9888: `StateMachineRequest` x4, `RacerItemEnd`, `RacerFallOut(racer, 0, 0)` (0x800CA0FC), rumble 27 (0x800CA0A4), `AnimPlay` x2, moves a racer (0x80034B88) and an instance, positional sounds | carries a racer (a toy or ride) and can drop it (?) |
| 11 (46) | 3 -> LASER x1 | tick: `FixMul` x43, `Sprite3DPoint` x8, `Sprite3DTriangle` x4, `CameraMatrixSet`; no racer call | light-beam or prism drawing (?) |
| 12 (47) | 41 -> JAP x9; 45 -> JAP x1 | 41: instance hide / show, random, `VecScale`, `MarkerGet`; 45: for the racer on it (tests on racer +0x31C and on the object pointed to by +0x1D0) `RacerControlStateLow(racer, 35)` (0x800CA2C4) -> state 48, `RacerSetBraking` (0x800CA188, 0x800CA418), `RacerControlStateLow(racer, 6)` (0x800CA238, 0x800CA3D0) | 41: scattered decoration; 45: moving platform that carries a racer (?) |
| 13 (48) | 24 -> STUDENT x8; 25 -> STUDENT x1 | 24: racer test, rumble 24 (0x800C9F30), `StateMachineRequest` (0x800C9B8C), hide / show, positional sounds; 25: `RacerFallOut(racer, 0, 1)` (0x800CA55C), `CameraPresetSelect` (500 and 9), `CameraZoneGet` / `CameraZoneSetCurrent` | 24: pickups or small creatures that react to racers (?); 25: scripted camera scene that can drop a racer (?) |
| 14 (49) | 18 -> HANDHURD x1, OPERATIN x4, STUDENT x1 | tick (random timing from the clock) puts a segment (two points of the record plus random offset, `0x80096558`) and tests every racer's distance to that segment: closer than 103 -> `RacerControlStateLow(racer, 20)` (0x800C9BF4, -> state 26), `RacerItemEnd`, `RacerStopMotion` (0x800C9C20) | short-lived spark or arc that stuns racers (state 26, the same state as DYNAMO's attacks) (?) |
| 15 (50) | 6 -> SCALECTR x1 | tick: 8 model loads (`0x8004DF44`), instance hide / show and move, positional sounds, `0x80033C30`; no racer call | moving decoration of the scale (?) |
| 16 (51) | 48 -> CONSOLE x1 | 27928 bytes, the largest: `PadAction` x7 (0x800CCE74, 0x800CDDEC...), `StateMachineRequest` (states 6, 7, 8: 0x800C9E20, 0x800CA058, 0x800CB404, 0x800CB5C0), `RacerFallOut` with reason 0 (0x800C9E78, 0x800CAF98) and 2 (0x800CA700, 0x800CB1E0), `RacerHideModel` / `RacerShowModel`, camera matrix, `Sprite3D*` x8, `SoundPlay` | a playable retro screen: it takes over a racer, hides its model and reads the pad (?) |
| 17 (52) | 2 -> LASER x19; 43 -> LASER x1 | see the record layout above: type 2 `RacerFallOut(racer, 10, 0)` in a beam box while the phase is on, sprite beam; type 43: `RacerSetBraking` (0x800CA3BC) and a lookup of other objects (0x800242D8) | 2: **laser beam that knocks racers off**; 43: laser controller (?) |
| 18 (53) | 47 -> BATHROOM x1 | `RacerEffectAttach(racer, 64)` (0x800C9A8C, 0x800CA624: the flash of effect 64, `power-ups.md`), `RacerFallOut(racer, 0, 0)` (0x800CA0A0), `RaceCameraShake`, rumble 25 (0x800CA7F0, 0x800CB330), camera presets and zones, `StateMachineRequest` with state 47 (0x800CA808, 0x800CAAD8, 0x800CB348, 0x800CB618) and 6 / 8, `ParticleSpawn`, `ObjectExpire` | a scripted drain / plug-hole sequence that holds a racer in state 47 with camera shake (?) |
| 19 (54) | 55 -> RATMAZE2 x8, BONUS1-4 x3 each; 57 -> RATMAZE2 x6, BONUS1-4 x4 each; 58 -> RATMAZE2 x2 | 55: only sets an instance position in create / reset (no tick); 57: positional sound and `0x8004DE84` in tick, `0x8004DEE4` / `0x8004DBD8` / `E_80048AE8` loads x8 in create; 58: tick with random numbers x15, hide / show, `EffectObjectRelease`, and `RacerFallOut(racer, 12, 0)` (0x800CA730) for a racer whose floor trigger code (+0x374) equals a field of the record (`lh 38(record)`, 0x800CA70C-0x800CA718) | 55: static props; 57: bonus-track markers or pickups (?); 58: floor panel that gives way under racers standing on its trigger code (fall reason 12) (?) |
| 20 (55) | 5 -> TRAIN1 x1 | an object of N parts of 52 bytes (count at +0x108, parts at +0xEC): tick 0x800CA32C, for racers whose floor trigger code (+0x374) is 37 and near a part (< 2048): `RacerJump` (0x800CA52C); `FloorFind`, positional sounds | the moving train / carriage: bounces the racers standing on it (?) |
| 21 (56) | 52 -> TRAIN2 x1 | tick: `StateGet`, `StateCount` x2, `MarkerForDistance`, the respawn helper 0x800A2214, positional sounds, `ModelSetDepthBias`; no event | train that crosses the track and respawns the racers it meets (?) |
| 22 (57) | 46 -> SCAFFOLD x2 | `RacerItemEnd`, `RacerControlStateLow(racer, 35)` (0x800CA124) -> state 48, `RacerSetBraking`, `RacerControlStateLow(racer, 6)` (0x800CA228, 0x800CA524); draw uses `ProjectionSetup` | platform or lift that carries a racer (state 48), like module 12 type 45 (?) |
| 23 (58) | 49 -> none | tick: positional sound, instance move; reset: `AnimPlay`; no circuit has it | unused object type |
| 24 (59) | 56 -> FLYONBEE x1 | create uses 0x800B932C; draw = `SpriteDraw3D` x6; tick empty | sprite effect (pollen or sparks) (?) |
| 25 (60) | 10 -> DOMESTIC x1, OPERATIN x1, LASER x1, WEBWARS x1, RESTAURA x1 (record of 20 bytes) | tick 0x800C9880: a racer entering its volume gets `RacerControlStateLow(racer, 16)` (0x800C9A6C, -> state 22), `RacerItemEnd`, animation 17; while it is inside the object moves it (matrix, `VecScale`) and reads `PadAction(9)` / `PadAction(10)` (0x800CA104, 0x800CA11C); on exit animation 8 and `RacerControlStateLow(racer, 6)` (0x800CA218) | a capturing object the racer rides and steers with two buttons (cannon, tube or similar) (?) |
| 26 (61) | 37 -> GREENHOU x1 | random numbers, `AnimPlay` x2, `Atan2` (0x80049EC8), instance move, `ObjectFind` (0x800242D8) | wandering animated creature (?) |
| 27 (62) | 40 -> WEBWARS x2 | same shape as module 26 | wandering animated creature (?) |
| 28 (63) | 15 -> CONSOLE x1 | random numbers x6, `FixDiv`, instance move | moving decoration (?) |
| 29 (64) | 33 -> JAP x2, TRAIN2 x2 | random x2, `ObjectFind`, atan2, instance move | moving decoration (?) |
| 30 (65) | 60 -> FLYONBEE x1 | tick: `CameraMatrixSet`; draw = `SpriteDraw3D` | sprite effect (?) |
| 31 (66) | 39 -> BATHROOM x1, WEBWARS x1 | same shape as module 26 (random, `AnimPlay`, atan2, instance move) | wandering animated creature (?) |

Types with no module that occur in the 41 circuits (number of circuits): 1 (1), 7 (1), 8 (10),
11 (10), 13 (41), 14 (2), 17 (6), 22 (1), 29 (1), 32 (4), 36 (3), 42 (1), 44 (1), 50 (17), 51 (3),
53 (1), 54 (1), 61 (1), 62 (2), 64 (1), 65 (9), 66 (2), 67 (2). Nine of them (1, 29, 36, 50, 61,
62, 65, 66, 67) are created by `ObjCreateKind<K>` of GAME.BIN (`helpers.md`); the others are
records read by other code (not read). Types 26, 27 and 49 (modules 2, 9, 23) are in no
circuit.

What the racer-touching modules send, in short: events 16 (-> 22: module 25), 20 (-> 26: module
14), 35 (-> 48: modules 12 and 22) and 6; falls with reason 0 (modules 10, 13, 16, 18), 2 (module
16), 10 (module 17: lasers) and 12 (module 19, type 58); `RacerJump` (module 20); the other
modules do not touch racers.

## Live state trace of the demo race (batch 27)

A watcher on the debug build (`PSX_INTERNAL_RESOLUTION=native`) read each racer's slot
(+0x336) and its entry in the state machine 0x800BE434 every 50 ms during the attract-mode
race (4 AI racers: characters 0, 5, 8, 7):

| Frames (50 Hz) | Transition | Reading |
|---|---|---|
| 8927, 8976, 9028 | 2 -> 4 -> 5 -> 6, all racers on the same frame, about 50 frames apart | the countdown; +0x31C bit 24 (controls locked) set |
| 9076 | 6 -> 9, all racers | "go": bit 24 cleared, racing flags on |
| 10133-10490 | 9 -> 14 | an attack started (item word +0x2A0 bits 21-27 change at the same time) |
| 10238 | 9 -> 49 for racer 2 on the frame racer 1 enters 14 | the victim of an instant area attack goes straight to reaction state 49 |
| 10264 | 14 -> 49 and 14 -> 38 | both attackers hit while attacking |
| | 38 lasts about 20 frames, 49 about 100-150 frames, both return to 9 | short and long hit reactions (?) |
| 10579 | every racer -> 56 on the same frame, bit 24 set again | end of race (here the end of the demo) |

The bits 21-27 of the item word that change on an attack are not explained yet (the table
above names 0-20 and 28-31).

## Events and transition rules (batch 28)

Callers of `StateMachineRequest` / `RacerControlState` do not name a state: they send an
**event**. `StateSlotEvent` EXE 0x80052B7C refuses it if its priority is below the one
already queued, then looks it up in the rule list at GAME.BIN 0x800BDF78 (71 records of
`{u8 event, u8 from state, u8 from group, u8 to state}`, 255 = any, a -1 word ends it) and
queues the target state. Events 1 and 2 are built in: back to the previous state (slot word
bits 0-6) and restart the current one.

The group is the slot word bits 24-29, set by `StateMachineInit` EXE 0x8005313C: `RaceUpdate`
passes the game mode (game state word bits 6-8), so one rule table serves all modes.
`StateMachineTick` EXE 0x80052D04 runs every slot each frame: when the state's deadline
(entry +8) has passed it sends the state's timeout event (info bits 16-23, priority 2), then
calls the state's update function.

| Event | Target state | Sent by |
|---|---|---|
| 0 | next in a sequence: 0 -> 1 -> 2 -> 3, 4 -> 5 -> 6 -> racing state of the mode, 16 -> 17 -> 18 -> 20, 19 -> 20 -> racing, 27 -> 32, 36 -> 37, 50 -> 18 | timeouts (info bits 16-23 = 0) and the handlers themselves |
| 3 | 56 end of race | `RaceUpdate`, 0x8009EAA8, 0x8009C5D8, SCRIPT 0x800882BC |
| 4 | 0 race start | 0x8009D7B8, 0x8009EAA8 |
| 5 | 4 countdown | states 2 and 3 |
| 6 | racing state of the mode (7-11) | `RacerItemEnd`, `StunEffectEnd`, `RacerCollide`, the 1-second states 20 and 28 on timeout, ... |
| 7, 8, 13, 14 | 12, 13, 14, 15 attacks | `AttackStart`, `RacerItemGive` (13) |
| 9, 10 | 17, 16 respawn | `RacerFallOut` |
| 11, 12 | 18, 19 warp | |
| 15-41 | 21-49 reactions (15 -> 21, ..., 28 -> 36, 29 -> 38, 35 -> 48, 36 -> 49, 37 -> 33, 38-41 -> 44-47) | `RacerCollide` (17 -> 23), 0x800B9398 (46 -> 54), `RacerStun` (36 -> 49), ... |
| 42-47 | 50-55 | respawn helper (42), finish code (43 success -> 51, 44 failure -> 52, `race-states.md`), ... |

Seen in the demo trace (batch 27): 9 -> 49 for a racer hit by the area of an attack, both
attackers sent to 38 / 49 by each other's attack, and 49 back to 9 when the stun effect
ended. `RacerStun(racer, amount)` adds to the stun effect's counter (up to 5) when the racer
is already stunned; effect 5, spawned by race object type 1, stuns every racer within its
radius each frame (`StunAreaUpdate`).

## What the states do to the racer (batch 24)

The flag bits set and cleared by the state handlers now have readers (`racer-struct.md`
+0x31C): a racing state (7-11) turns on "can be knocked" (18), "wall-hit reaction" (21),
"push zones" (22) and pickups (+0x320 bit 17); `RacerTargetableUpdate` makes the racer a
valid attack target (bit 20) once the time in +0x28C has passed. A reaction state locks the
controls (bit 24: no steering, coasting), marks the reaction animation (bit 23: no idle
animation, cannot be knocked), and in many cases stops the racer (`RacerStopMotion`); its
exit clears the bits, restores the move mode and plays the next animation. States 21-22 also
turn off heading and progress (bit 31) and world collision (+0x320 bit 8). 62 small state
handlers are now level `understood` with notes in these words; the rest stay `described`.

## What each power-up does (batch 25)

Effect objects use a model set whose 5 tables (GAME.BIN 0x800BE488, copied with relocation
to 0x800BE9D8.., set struct 0x800BEF28) hold, per effect id 0-67: start (+0), end (+4),
per-frame update (+8), draw (+0xC) and timer (+0x10) callbacks (`EffectCallSlot4/12/16`).
The 5 power-up types use effects 16-20:

| Type | Pickups | Time | Effect | What it does |
|---|---|---|---|---|
| 1 | 14, 15 | 10 s | 16 | **shrink**: racer radius 155 (`ShrinkEffectStart`), back to race setting 21 at the end |
| 3 | 18, 19 | 10 s | 18 | **float**: animation 23, locomotion state 8 every frame (`FloatEffectBegin` / `FloatEffectStart`), animation 5 and ground at the end |
| 4 | 20, 21 | 5 s | 17 | **confusion**: +0x320 bit 0 every frame: left and right swapped for a human, wobbly AI steering |
| 0 | 12, 13 | 10 s | 19 | switches model parts 5, 6, 16, 17, locomotion 9, camera shake, rumble 34, can make the racer fall (reason 8): a ride or transformation (?) (corrected: see `power-ups.md` batch 39 / 42: type 0 = **giant vehicle smash**, inferred from the code and the second model, not a name found in the game) |
| 2 | 16, 17 | 15 s | 20 | switches model parts 2-17, attaches effect 62: a full transformation (?) (corrected: see `power-ups.md`: type 2 = **vehicle mortar**, inferred; the second model is the circuit's vehicle from VEHICLES.MNG, so "transformation" was a misreading) |

Types 0 and 2 need an in-game look to be named.
