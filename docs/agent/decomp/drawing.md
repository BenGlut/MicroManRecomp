# How a race frame is drawn (read in batch 7)

From an in-game function trace (`tools/re/trace.py`, demo race, about 12 video frames; the tree
is rebuilt from return addresses because the trace's depth field is constant) and the code.
"(?)" = role inferred from one reading.

## Tree

```
RaceDraw 0x800A40E8                    (state row 2, draw)
  0x8009DE60                           per-frame setup (?)
  RaceViewCamera 0x80096D08             camera of the view: CameraPresetGet 0x8002333C,
                                       per-preset targets, 0x800969F0 (`camera.md`)
  RaceViewDraw 0x80099A00              the 3D view
    ObjectsDraw 0x80023690             objects: ObjTypeCallA per object type, 0x800241E4, 0x800B8440
    WorldDraw 0x8002729C               four passes, each in its own ordering-table window:
      SetOtWindow 0x8001FF80             (start, size) -> globals 0x80064C48..0x80064C58,
                                         base = [0x8007924C] + 4 * start
      pass 1: circuit
        0x800243BC -> 0x8001CBB0         blocks with the GTE (view-dependent pieces) (?)
        CircuitDrawVisible 0x80027A5C    -> CircuitBlockDraw 0x80020A28 (a chunk 0 block:
                                         reads +0x9C) -> CellPolysCollect 0x8001C330
                                         (block +0x8..+0x18: polygon lists, no GTE)
        CircuitFlush 0x80028C48          -> PolysTransform 0x8001B6A0 / 0x8001B730
                                         (156 GTE ops each, work buffer in the scratchpad
                                         0x1F8002A0): transform, light, add to the OT
      pass 2: model list [0x80065048]    ModelListDraw 0x80026CD8
      pass 3: model list [0x80065044]    ModelListDraw 0x80026CD8
                                           per list: CameraMatrixSet 0x80023628,
                                           NodeTransformUpdate 0x8001FFD8 (world
                                           matrices, culling; racer +0x45C..),
                                           NodeLightsUpdate 0x800202AC, then
                                           NodeTreeWalk + NodeDraw -> MeshDraw
                                           0x8001EBC4 (`models.md`)
      0x8003977C                         after the models (shadows / effects?) (?)
    0x80039AA8                         a recursive list of 16-byte items (particles?) (?)
    0x80099CDC                         2D overlay: 0x8001B2B4 -> Sony GPU 0x80048D48/FAC
    0x8009B034                         HUD (?)
  0x800B6668, 0x8005146C, 0x80053780 ... buffers and the Sony GPU library (DrawOTag)
```

## What it means for "Reforged"

- **Replacing a character model in the engine** (`plans/model-replacement.md`): the hook
  points are `ModelListDraw` (one call per list) and `NodeDraw` / `MeshDraw` (per node).
  Bone matrices are ready after `NodeTransformUpdate`, so a native renderer can read them
  (racer +0x45C.. for racers) and skip the PSX polygons.
- **Circuit rendering**: polygons are gathered per block and cell (`CellPolysCollect`) into
  the scratchpad, then transformed in bulk (`PolysTransform`). A modern renderer can take
  the same block list (chunk 0) and draw it itself; the camera comes from `RaceViewCamera`.
- **Ordering-table windows**: the four passes use separate OT ranges (globals at
  0x80065044..0x8006504C hold the pass windows and model lists). Extra geometry added by a
  mod should go in the circuit window to sort correctly.
