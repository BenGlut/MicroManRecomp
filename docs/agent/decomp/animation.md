# Character animation (read in batch 12)

Read from the code (EXE 0x800247E0..0x80024D30, the node helpers in `models.md`) and
checked on every model of the 4 .GC files. Key layout: `formats/characters.md`. "(?)" = one
reading, not confirmed.

## Animator fields of a model instance (a racer's instance is at racer +0x2E4)

| Offset | What |
|---|---|
| +0x04 | root node (`models.md`); the 12 parts are its direct children |
| +0x08 | loaded model data: +0 anim index, +4 track table, +8 + 4 * track key pointers; +0x208 bit 1 animated, +0x20C animation count |
| +0x38 | flags: bit 1 playing, bit 5 restarted, bits 18-24 frames per second, bit 25 go on past a held track, bits 26-31 joint count |
| +0x3C | current animation |
| +0x40 | next animation (played when the current one ends) |
| +0x44 | default animation (used when an animation number is out of range or empty) |
| +0x48 | first track of the current animation; +0x4A track within it; +0x4C first track of the next |
| +0x4E | current frame; +0x50 tracks in the animation; +0x52 frames in the track |
| +0x54 | start time of the track (ms clock 0x8004A5A0(1)); +0x58 the previous one |

Each animation is a chain of tracks (`anim_index` {u16 first track, s8 tracks, u8 flags});
each track a run of frames (`anim_tracks` {.., u16 flags, u8 frames, u8 key format}).

## Functions

- `AnimPlay(animator, anim, force, fps)` 0x80024B78: does nothing for a model without
  animations; an out-of-range or empty animation becomes the default (+0x44); asking again
  for the current one restarts it only with `force`, and animations with index flag bit 0
  are never restarted that way. Sets fps (bits 18-24), track 0, frame 0, start time.
  82 call sites; almost all at 25 frames per second (some 10, 15, 20, 45, 100).
- `AnimUpdate(animator)` 0x80024948 (from 0x8002661C, the model instance update):
  applies the pose, then `frame = (now - start) * fps / 1000`. Past the last frame: next
  track of the animation (a track with flag 0x10 holds its last frame unless bit 25), and
  after the last track the next animation (+0x40, then the default).
- `AnimApply(animator)` 0x800247E0: for each part node with a mesh, the key of its joint
  (`keys + (joint * frames + frame) * 6`) gives the local matrix: 3 angle bytes x 16
  (4096 per turn, `RotMatrixYXZ` 0x80048FAC: about Y, then X, then Z, negated, `camera.md`) and 3 s8 offsets x 2
  (`NodeSetPoseBytes`); key format 1 uses 10-byte keys with s16 offsets (`NodeSetPose`,
  unused by the .GC files). No blending between frames or animations.

## Racer animations seen in the code

| Where | Animation | When |
|---|---|---|
| `RacerSpeedUpdate` 0x8008FDA4 | 26 | speed below 32 (standing (?)) |
| `RacerSpeedUpdate` (4 sites) | 6 or 49 | moving, per locomotion case (?) |
| 0x800915C8 (human control) | 35, 0, 42 (15 fps), 2, 5, 48, 70 | per action and state; 48 = slope slide (`racer-physics.md`) |
| `RacerJump` 0x80092C78 | 5 (or by state) | hop / jump |
| PRERACE 0x800C3E34, 0x800C64A8 | 77, 75, then 5 | before the race (intro poses (?)) |

Each model has 95 animation slots (4 .GC files, 12 models each). Names per number are not
known yet: export them with `mm_model.py anims` / `export --track`.

## What it means for "Reforged"

- A modern character can follow the game: read the animator (current animation, track,
  frame) each frame and play its own clip with the same number.
- New animations: new tracks in the .GC (`{offset, CDCDCDCD, flags, frames, 0}` + keys)
  and an index entry; the game plays them at the fps given by the caller.
- Smoother motion: the game snaps to whole frames at 25 fps; a native renderer can blend
  between the two keys around `(now - start) * fps / 1000`.

## Fixed on the way

`tools/mm_model.py` read the keys 2 bytes late (rx and ry came from the next key) and the
anim index as two u16 (266 animations with flag bit 0 showed 256 extra tracks). Both now
follow the code; `test_disc.test_animation_keys_layout` checks the layout on all models.

## Batch 64: animator state machine, track chaining, the whole API

Read from the code (EXE 0x80024948..0x80025288, 0x80026340, 0x8002661C), static reading; the
data checks use the four character blocks (RIDE, SKATE, RUN, RUNSL .GC). "(?)" = inferred.
Companion: `models.md` "Batch 64" (instance create, LOD, flags).

### Corrections to the sections above

1. Instance flags +0x38: **bit 1 = "the model has animations"**, set once at creation by
   `AnimInit` from loaded struct +0x20C (0x80024FF8-0x80025008), not "playing". **Bit 5 = "an
   animation was started with `AnimPlay`"** (0x80024C4C sets it; 0x80024D14 clears it for a
   model without animations): `ModelInstanceUpdate` runs `AnimUpdate` only for bit 5
   (0x80026804) and `AnimUpdate` itself returns without bit 1 (0x80024984). Bit 4 (visible)
   gates the whole update, so **a hidden instance's animation stops** (`InstanceHide`).
2. +0x58 is not "the previous start time": every code path writes it **equal to the new +0x54**
   (0x80024C5C-0x80024C60, 0x80024B18). No reader was found.
3. `AnimReset` 0x80024D38 is not a reset. It **skips to the next track now** (new name
   `AnimTrackNext`): the same hand-over as the end of a track in `AnimUpdate`, minus the hold
   check, refused when the current track has flag **0x20**. Callers pair it with `AnimPlay`:
   `AnimPlay(a, 5, 0, 25)` then `AnimTrackNext(a)` at 0x80091950-0x80091958 and 0x800B0084-0x800B0090;
   `State50Enter` calls it only when the track index (+0x4A) is 1 (0x8009F294-0x8009F2A4).
4. `AnimUpdate` writes the frame it just computed to +0x4E only on the **next** call's pose:
   `AnimApply` (0x80024974) runs first, so the pose shown is the previous frame's index.

### Animator fields, completed

| Offset | What |
|---|---|
| +0x3C | current animation; +0x40 next animation; +0x44 default animation |
| +0x48 | first track (index into the model track table) of the current animation |
| +0x4A | track within the animation; +0x4C first track of the next animation (`AnimQueueNext`) |
| +0x4E | frame; +0x50 track count of the current animation; +0x52 frame count of the current track |
| +0x54 | start time of the current track (ms, `0x8004A5A0(1)`); +0x58 same value (above) |

Data (model chunk, `models.md` Batch 64): animation index = 4 bytes per animation `{u16 first
track, s8 track count, u8 flags (bit 0: not interruptible without force)}` (0x80024BC4-0x80024BD0, 0x80024C80-
0x80024CA4); track table = 12 bytes per track `{u32 key offset, u32 0xCDCDCDCD, u16 flags,
u8 frames (read signed), u8 key format}` (`ModelDataParse` 0x80024F40-0x80024F5C turns the
offsets into pointers; track `t` is at table + 12 t, flags at +8 (0x80024D88), frames at +10
(0x80024CD4)). Track flags: **0x10 hold the last frame**, **0x20 stuck: refused by
`AnimTrackNext` / `AnimSetTrack` unless forced**. Frames are at most 127 (s8). A model has 95
animations; tracks per file 17 (RIDE) to 94 (RUNSL).

### The state machine

- `AnimInit(inst)` 0x80024F80 (from `ModelInstanceCreate` 0x800260AC): current, next and default
  animation 0, track 0, frame 0, first-track-of-next 0, **fps 25**, bit 25 clear; with tracks:
  flag bit 1, +0x48 / +0x50 / +0x52 from animation 0 / track 0; without: flag bit 1 clear and
  the three counters 0.
- `AnimPlay(inst, anim, force, fps)` 0x80024B78: sets **current = anim, next = default (+0x44)**,
  track 0, frame 0, start = now (0x80024C58-0x80024C64). Same animation again without `force`:
  only the fps bits are rewritten (0x80024CEC-0x80024D0C), returns 0. **Correction to the
  first section ("index flag bit 0 = not restarted")**: the flag tested is the one of the **current**
  animation (index entry of +0x3C, 0x80024BEC-0x80024C0C): when it is set and `force` is 0, *any*
  other animation request is refused and returns 0 (0x80024C14-0x80024C18). Bit 0 therefore means
  **not interruptible without force**. Returns 1 when started.
- `AnimUpdate` per frame: `frame = (now - start) * fps / 1000` (multiply by 0x10624DD3 =
  divide by 1000, 0x800249CC-0x800249E0). While the frame is below the track's frame count it
  just stores it. At the end: start = now, frame 0; **a track with 0x10 and bit 25 clear holds**
  (the frame stays at the last one, nothing else changes); otherwise track + 1; at the last
  track of the animation: **current = next, next = default**, track = the stored first track
  (+0x4C, then reset to 0). So after an animation that is not the default one, the **default
  animation (+0x44) plays and then repeats forever** (its own `next` is the default again).
  There is **no blending**, no event or callback list, no second timeline: callers poll
  `AnimCurrent` / the track index / frame (+0x4A, +0x4E) themselves (`PreraceRacerPose`,
  `RacerKnockAnimUpdate`).
- A looping run cycle therefore comes from the caller re-asking `AnimPlay` (cheap, same
  animation = no restart) or from being the default animation.
- +0x44 (default) is 0 after `AnimInit`; no other writer was found in the EXE (not searched in
  the overlays); an out-of-range or empty animation number in `AnimPlay` also becomes +0x44
  (0x80024BB4-0x80024BDC).

### Functions read in this batch

| Function | What |
|---|---|
| `AnimTrackNext(inst)` 0x80024D38 | skip to the next track (rule above), frame 0, start now; returns 1, or 0 when not animated or the track has flag 0x20 |
| `AnimInit(inst)` 0x80024F80 | above |
| `AnimQueueNext(inst, anim, track)` 0x80025080 | sets next = anim (0 if out of range) and first track of next = track (0 if not below that animation's track count); returns 1 when animated. **No caller anywhere** (EXE, GAME, PRERACE), so the "next" slot is never filled apart from the default |
| `AnimSetTrack(inst, track, force)` 0x800250EC | jump to track `track` of the current animation (refused: not animated, track >= count, or current track flag 0x20 without `force`), frame 0, frame count, start = now; returns 1. Callers: `RacerKnockAnimUpdate` 0x80091794, 0x80091FC0, 0x8009207C, `FallEffect10Start`, `State23Exit`, `State30Enter`, `State31Enter`, `State32Enter` |
| `AnimTrackIsHold(inst)` 0x8002521C | 1 when animated and the current track has flag 0x10 |
| `AnimReleaseHold(inst)` 0x800251D8 | if `AnimTrackIsHold`, sets bit 25 so `AnimUpdate` goes on past the held track; returns whether it was holding. Callers: `RacerKnockAnimUpdate` 0x80091EBC, `PreraceRacerPose` 0x800C358C |
| `AnimSetFps(inst, fps)` 0x80025288 | bits 18-24 of the flags (7 bits, 0-127). Callers: `RacerKnockAnimUpdate`, `FallEffect9Start`, `FallEffect10Start`, `FallEffect11Start`, `FlattenEffectStart`, `BlastVictimTintStart` |

### Key encoding (what `AnimApply` reads, rechecked)

Per track: `keys + (joint * frames + frame) * 6`, joint-major, key = `{u8 rx, ry, rz, s8 x, y, z}`
(`NodeSetPoseBytes` 0x80026D24: angle byte x 16 = 12-bit angle, offsets x 2); key format byte 1
selects 10-byte keys with s16 offsets (`NodeSetPose` 0x80026D94), unused in the data read.
Joint order: `AnimApply` starts at the root's **first child** with joint `partCount - 1` and
counts down for every mesh child (0x80024818, 0x8002490C), non-mesh children get the identity
matrix (0x80024830); because children are in reverse creation order (`models.md` Batch 64) node
`k` takes joint `n - 1 - k` = the part-table index. The result goes through `0x8004BF6C`
(node local matrix copy). `n` is the part count of the instance's **current detail set**: the
key table must have that many joints per frame (12 for most models, 13 or 16 for three).

### What an animation mod / a modern renderer needs

- To **play your own clip**: hook `AnimUpdate`'s result, not its input: read `+0x3C` (animation),
  `+0x4A` (track), `+0x4E` (frame), `+0x38` bits 18-24 (fps) per instance and drive your skeleton
  with the same numbers; the game gives no event callbacks, so mirror what the state code polls.
- To **smooth** the motion: sample at `t = (now - [+0x54]) * fps / 1000` as a float between key
  `floor(t)` and `floor(t) + 1`; blend angles on the 12-bit circle, offsets linearly; at a
  track end follow the rules above (hold 0x10 / next track / next animation = default).
- To **add an animation**: append an index entry (`{first, count, flags}`) and track records
  (`offset, 0xCDCDCDCD, flags, frames`) with the keys; keep the track count below 128 (the
  loader refuses 128 or more, 0x80024F1C) and frames below 128. Animation numbers over 94 fall
  back to the default.
- Bit 5 of the instance flags must be set by an `AnimPlay` call, or the instance stays in its
  rest pose (identity part matrices).

### Open

- Who sets +0x44 to a non-zero default (none found in the EXE); who uses +0x58.
- Track flag bits other than 0x10 / 0x20 and the which animations carry index flag bit 0
  (the rule is established: a running one cannot be replaced without `force`).
- The names of the 95 animations per number and what track 0 of each is (`AnimTrackNext` right
  after `AnimPlay` suggests track 0 is a short lead-in (?)).
- Why the per-character chunk +0x12 value (2..9) differs.
