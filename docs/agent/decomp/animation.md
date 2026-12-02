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
