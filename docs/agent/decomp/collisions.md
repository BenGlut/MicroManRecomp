# Collisions, knocks, pushes and jumps (batch 45)

Read from `GAME.BIN`; the world collision itself (`RacerVsVolumes`, contact kinds) is in
`racer-physics.md` sections 3-4, the floor trigger codes in `items-triggers.md`. This file
adds what decides a racer-vs-racer knock, what `RacerCollide` does with the special zone
(floor trigger 3), and the small helpers other code uses to push, stop or launch a racer.

## Racer against racer: `RacersCollidePairs` 0x8008CA8C

Per pair (i, j) closer than the sum of the radii `+0x160`, the normal speeds are swapped, the
racers are pushed apart and each one's bump meter `+0x2D4` grows (`racer-physics.md` 5).
The knock decision (address in GAME.BIN):

| What | Where |
|---|---|
| the pair is skipped when either racer has `+0x31C` bit 23 set (reaction animation) or bit 18 clear, or when the pair's "already handled this frame" byte is set | 0x8008CE90-0x8008CED8 |
| scale `a2 = 700`, or `1800` when `FeatureOn(6)` is on | `FeatureOn` 0x8002FB10 at 0x8008CEE0, constants at 0x8008CEF0 / 0x8008CEF4 |
| the racer whose bump meter `+0x2D4` is **>= 4096** is the one that acts: racer i is tested first (0x8008CF00), else racer j (0x8008CF3C); if neither has reached 4096 nothing happens | 0x8008CF00-0x8008CF74 |
| the acting racer `s6` stores the other one in `+0x2B8` and is stored in the other's `+0x2B4`; its meter is reset to 0 | 0x8008CF9C-0x8008CFA4 |
| the heading difference of the two root matrices (`RacerRootMatrix` 0x80039040, through 0x8001A6A0) picks the kind: acting racer `+0x2D8` = **32** if the difference is below -16, **34** if within -16..16, **33** above 16; end time `+0x2DC` = now + 200 | 0x8008CFC8-0x8008D02C |
| the other racer gets `+0x2D8` = **28** (below -16), **26** (within), **29** (above), end time now + 300 | 0x8008D03C-0x8008D084 |
| a hit effect `0x800AB9A4(racer, 4 or 6)` (sprite, rumble 4 (was "voice 4", corrected in batch 48), sound) is played on the acting racer when its `+0x31C` bit 2 is set: strength 4 for kind 32, 6 for 33 / 34 | 0x8008D160-0x8008D16C |
| the push: the normal vector scaled by `+-a2 / 4096` (`VecScale` 0x8001A60C, 0x8008CF68) is added into the per-racer delta tables and applied after the loop (sign negated when racer j is the acting one) | 0x8008CF5C, 0x8008D090.. |

So **700 / 1800 is the strength of the knock push** (0.17 or 0.44 of the normal), not the meter
threshold: the threshold is 4096 and a meter gains `2 * min(impact, 1024)` per touch and decays
6 per frame (`racer-physics.md`). The previous note in `racer-physics.md` (threshold 700 / 1800
at 0x8008CEF0) is therefore wrong; the constants are at that address but are pushes.

Who plays what: `+0x2D8` is read by the animation update of `RacerHumanControl`
(0x800915C8, called at 0x800912B4): when `now > +0x2DC` the kind is cleared, otherwise
`AnimPlay(animator, kind, 1, 25)` runs for kinds 32-34 (0x800917C8-0x800917D8) and for the other
kinds through the second branch (0x800917E8-0x800917F0), so **the kind is the animation
number**: 26, 28, 29 for the racer that was hit and 32, 33, 34 for the one that rammed (which of the two is "the victim" is a naming guess (?): the code only shows that the racer
whose meter overflowed is the acting one). The AI path (`RacerAiControl`, call at 0x8008ED6C)
calls the same function.

## What makes a racer "knockable"

`+0x31C` bit 18 on, bit 23 off (set and cleared by the control states, `items-triggers.md`);
attacks use another route (control-state events, `items-triggers.md` batch 33), not these kinds.

## The special zone: floor trigger 3 and event 17 (state 23)

`RacerCollide` 0x8008BFC8 (arguments: racer, a flag that is true when a1 is -1) handles floor
trigger code 3 (`+0x374` == 3, set by the floor / polygon trigger lookup) while the racer is
on a floor (`+0x31C` bit 3 set):

- Entering: if bit 12 (stop) is clear and the racer is not already in state 23,
  `RacerControlStateLow(racer, 17)` (0x8008C0DC; rule 17 -> state 23); when it is accepted the
  power-up is ended with `RacerItemEnd` (0x8008C0F0). This entry test runs when the current state (`StateGet`) is not 23 (compare at 0x8008C02C-0x8008C030).
- Leaving: when the racer is in state 23 and the floor code is no longer 3, and `+0x36E` (bumped
  this frame) is 0, `RacerControlStateLow(racer, 6)` (0x8008C074) returns it to racing; `+0x168`
  (a 0..1638 counter) is raised by 819 per frame on the way out (0x8008C084-0x8008C09C) and
  decays by 163 per frame in the zone (0x8008C58C-0x8008C5C8); code 3 is cleared (`+0x374 = 0`)
  when the racer's `+0x17C` (locomotion state) is 6 (0x8008C108-0x8008C118).
- Inside (0x8008C13C-0x8008C5C4): the player actions are read with `PadAction`:
  5 (analog steering), 7 and 8 (left / right), 6 (analog forward / back), 2 (accelerate),
  4 (back). Forward / back set the move mode (1 accelerate, 2 brake, else 8 coast,
  0x8008C1F0-0x8008C234). A side vector from a work area (0x800C10B0) is rotated into the racer's
  frame (0x8001A520) and **added to or subtracted from the velocity `+0x50..+0x58` of the
  racer block** for left / right (0x8008C3B8-0x8008C57C), with `+0x320` bits 12-13 (0x1000 left,
  0x2000 right, 0x3000 both) recording the direction; the velocity is then scaled by 819 / 4096
  (`VecScale` at 0x8008C57C-0x8008C584: it keeps about a fifth per frame). The heading follows
  the slope: `+0x13E` and the model rotation are set from the velocity direction with 0x80049EC8
  (atan2) (0x8008C2B0-0x8008C2E0).
- State 23 itself (`State23Enter` 0x800B0DB4): ends the power-up, plays animation 15, sets
  `+0x31C` bits 19, 22-23, 31 (0x80C80000): no heading / progress update, reaction animation,
  push zones off. Exit: animations 5 and 12, bits cleared, `+0x320` bit 6 cleared.
So the zone is a "slide" patch of floor where the racer is held in state 23 and steered by
pushing its velocity sideways (a slide / chute section, ? which circuits use trigger 3 is not
read).

## Walls and push zones (flags)

- `+0x31C` bit 21 (wall-hit reaction): `RacerSpeedUpdate` reacts to a wall contact
  (`+0x210` = 1) when the speed is >= 410 (documented in `racer-struct.md`); set by racing
  states 7-11 (`items-triggers.md`, batch 24).
- bit 22 (push zones apply): `RacerZonePushes` 0x80033320 needs it (`racer-physics.md` 7); the
  reaction states clear it so a hit racer is not pushed by zones.
- `RacerObjectPushes` 0x800B89D0 pushes against moving objects of type 22 (`racer-physics.md` 7).

## Helpers

| Function | What it does |
|---|---|
| `RacerAddExternalPush(racer, vec)` EXE 0x8003356C | adds `vec` to the external push `+0x3C8..+0x3D0` (called with a vector towards the centre by TWISTER's whirlwind, 0x800CB880 of its module) |
| `RacerStopMotion(racer)` EXE 0x80038AD0 | zeroes the velocity `+0x1D4..+0x1DC`, the wanted velocity `+0x1E0..+0x1E8` and `+0x1A8..+0x1B4`, clears `+0x31C` bit 4 (called when a circuit object captures a racer, e.g. DOB module 14 at 0x800C9C20, batch 34) |
| `RacerSetBraking(racer)` GAME 0x8009412C | `RacerSetMoveMode(racer, 2)` (brake / reverse) |
| `RacerJump(racer, vertical speed)` GAME 0x80092C78 | skipped when `+0x31C` bit 23 is set (reaction animation); otherwise stores the vertical speed in `+0x1DC`, clears `+0x1D4 / +0x1D8 / +0x1E0 / +0x1E4`, sets `+0x1E8` and plays an animation chosen from the locomotion state `+0x17C` (0-1 -> 5, 2 -> 77 (blend 100, not restarted), 3-4 -> 68, 5 -> 50, 6-9 -> 5 (corrected in batch 47: 0x80092CAC-0x80092D34), via 0x80024B78 at 0x80092D38), and reads `StateGet` / `StatePending` against state 22 afterwards (0x80092D4C-0x80092D64; what it does with the result is not read) |

Jump pads and speed ramps (floor trigger codes 33, 34, 8, 35 and 45-47, move mode 6, vertical
speeds -960 / -1600 / -2560 or speed x -0.5 / -0.75 / -1) are in `items-triggers.md`
("Floor triggers"); `RacerJump` is also called by circuit objects: DOB module 20 (TRAIN1,
type 5, 0x800CA52C).

## Not read

The exact meaning of each knock animation (26-34), `RacerVsVolumes` slide rules after a wall
hit, and the first branch of `RacerCollide` for `a1 == -1` (AI / replay path).
