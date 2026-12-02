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
| all | sparkle effect 0x800313C4 at the racer, voice line 29 |

## Racer voice and sounds

`RacerVoice(racer, line)` 0x800B3B70: only for human racers (+0x31C bits 0 and 10 clear) whose
voice option is on (bit per player at EXE 0x80065A0C +0x39F); plays entry `line` of the table
0x800BF050 (packed bank/sound/pitch) on the racer's voice channel (+0x334). Lines seen: 0-2 bump
strength, 3 speed effect, 29 pickup.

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
| 31 | `RacerRespawnFacing` uses the floor direction |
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
pool 0x80078088 (object type 3) for a model of the race effect set (GAME.BIN 0x800BEF28,
ids 0-67) and links it to the racer (+0x2AC holds the attack's effect object).

Each chosen racer is marked in its own item word +0x2A0 bits 28-29: 2 for a locked target,
1 for an area target (not overwriting a 2); the attacker counts them in +0x29C bits 8-11
(locked) and 12-15. Readers of those bits: 0x800B6580 plays sound 22 (warning) when a human
racer (+0x31C bit 2) is targeted, and the function around 0x800B67E8 uses the target's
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
| 7-11 | racing, one state per game mode: 7 VS, 8 VS TEAMS, 9 CHALLENGE (the demo, seen live), 10 TIME-TRIAL, 11 bonus round (batch 28); enter 0x800A3AD4 = the music-for-circuit path |
| 12-15 | attack states (events 7, 8, 13, 14; `AttackStart` and `RacerItemGive` send 13 -> 14); 12 and 13 end a running power-up first |
| 16, 17 | respawn after a fall (events 10 and 9 from `RacerFallOut`) (animations 24 / 40, respawn helpers 0x800A2214, 0x800A2344) |
| 18-20 | warp to a racing-line marker (`MarkerForDistance`), 20 gives an item back on exit |
| 21-49, 53-55 | reactions: each ends the power-up, plays a reaction animation (15, 24, 25, 27, 36, 40...) and resets the move mode on exit |
| 49 | stunned (`RacerStun`, event 36): still driving, cannot be knocked or targeted, effect 63 above the racer; back to racing when the effect ends |
| 50-52 | event shots with camera preset 8: 50 after the respawn helper 0x800A2344 (event 42, then warp state 18), 51 and 52 from `RacerLapDone` / `RacerUpdate` (events 43, 44: lap or race finished) |
| 56 | end of race |

In the TWISTER capture the hit racers went through state 29 (PROJECT X: animation 24) and
a fall-out (V4, reason 3) followed by the respawn states 16 and 17: TWISTER's attack throws
racers about. Which event each attack sends to its victims (state 29 = event 23) is computed
in code not yet read (callers with a computed event: 0x800A448C's callers, 0x800B0458,
0x800A1790...); the stun path (event 36 -> state 49) is in the events section below.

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
| 4 WALDO | 34 (43) | 46-49 | 6 |
| 5 PYRA | none | 58, 59, 62 | |
| 6 BEATBOX | 38 (44), 39 (45) | 50-53 | 39 (?) |
| 7 MAW MAW | 33 (42), 36 (49 = `RacerStun`'s stun) | 43-45, 63 (the stun effect) | computed |
| 8 DYNAMO | 20 (26), 24 (30) | 34-36 | |
| 9 ROACH | 31 (40), 32 (41) | 41, 42, 6 | computed |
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

- **Effect 43 (attack 1, a grab).** The update moves through phases: phase 3 plays voice 14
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
| 42-47 | 50-55 | respawn helper (42), `RacerLapDone` (43, 44), ... |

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
| 0 | 12, 13 | 10 s | 19 | switches model parts 5, 6, 16, 17, locomotion 9, camera shake, voice 34, can make the racer fall (reason 8): a ride or transformation (?) |
| 2 | 16, 17 | 15 s | 20 | switches model parts 2-17, attaches effect 62: a full transformation (?) |

Types 0 and 2 need an in-game look to be named.
