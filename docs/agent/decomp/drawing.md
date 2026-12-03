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
    0x80039AA8                         s16 tween update, called from ParticleUpdate (batch 52)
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

## Batch 51: the whole frame, for a modern ("Reforged") renderer

Read from the code (EXE unless a segment is named; static reading, nothing was run). "(?)" =
inferred, not proven. Addresses are the proof. `FS` = the frame-state struct at **0x8007924C**.
The Sony libgpu / libetc functions named here (DrawSync, ClearOTagR, DrawOTag, PutDrawEnv,
PutDispEnv, VSync) are recognised by their code shape (PsyQ), they sit above the SDK boundary
0x80049000 and carry no game counters.

### Corrections to the text above

1. "Ordering-table windows: the four passes use separate OT ranges" is wrong. `WorldDraw`
   (0x8002729C) calls `SetOtWindow` four times, but with the **same default window** unless a
   caller passes another pair: the default pair lives at 0x8006504C (halfwords `{start, size}` =
   `{2, 2048}` in the EXE image; no code ever writes it, scan of every `sh/sw` to 0x8006504C).
   Circuit, pass 2 and pass 3 therefore sort **together by depth** in one 2048-slot window; the
   passes only differ by their depth bias. 0x80065044 / 0x80065048 are **model list roots**
   (not windows): `RaceDraw` hands them to `0x8004C13C` (list release (?)) and clears them at the end of the frame (0x800A442C..0x800A444C).
   The one exception is "screen cover" mode (below).
2. Pass 1 `0x800243BC -> 0x8001CBB0` ("blocks with the GTE, view-dependent pieces") is the
   **ground-plane sheets of chunk 10**, see "Chunk 10".
3. `0x8003977C` ("shadows / effects?") loops over the racers (count = bits 9-12 of the mode word
   0x80065A10) and calls `0x800382F4(racer)` (0x80039794..0x800397E8): a ring of 12 `SpriteDraw3D`
   sprites placed from a table at 0x800783xx (0x800384F4..0x80038574) for a racer in locomotion
   character 5 (PYRA: racer byte +0x334 = 5, corrected in batch 70) with racer +0x31C bit 2 (on screen) and +0x324 bit 0 (0x80038354..0x80038388). It is not a shadow. No
   shadow or ground-blob function was found (open).
4. `0x80099CDC` "2D overlay: 0x8001B2B4 -> 0x80048D48/FAC": `SpriteDraw3D` 0x8001B2B4 projects a
   **world position** (RTPS at 0x8001B38C), it is a 3-D billboard, not a 2D overlay (`NodeDraw`
   0x80026B40 calls it for sprite nodes); 0x80048D48 ends at 0x80048FA8 (0x80048FAC is
   `RotMatrixYXZ`).
5. `models.md`: `+0x6E` "mesh flags (semi-transparency?)" and `+0x6D` "shading parameter" are
   decoded below ("Mesh flags"): `+0x6E` bits 0-3 = **CLUT row offset**, `+0x6D` >= 0 = make the
   mesh semi-transparent. `models.md` also says the primitive buffer is `[0x80078B00]`: it is
   `[0x80068AFC]` (pointer) and `0x80068B00` (counter).
6. `formats/circuit.md` says kinds 0 and 4 are "invisible, collision only". The drawing code
   and the data say they are **visible flat-colour polygons** (kind 0 = F3 triangle, kind 4 =
   F4 quad): see "Circuit polygons". `tools/mm_model.py track_polygons` skips them
   (`if kind in (0, 4): continue`), so its exports miss these polygons. Not edited here (other
   file); to be re-checked with a screenshot.

### 1. The frame, in order

```
GameLoop 0x80047490, one pass per game frame (loop head 0x800474FC):
  [0x80068B00] = 0                              primitive counter reset, 0x8004755C
  ... input / sound / vibration (0x8002DC14, 0x8002C634, 0x80043EFC) ...
  StateMachineTick 0x80052D04                    logic (state row, first function)   0x80047588
  StateMachineDrawAll 0x800536D4                 draw (state row, second function: RaceDraw ...) 0x800475C8
     (or the frame function pointer [0x80068A6C] when [0x80068A9D] != 0, 0x800475B0)
  ... state change / overlay load ...
  DrawAreaSet(0) 0x80053E60                      full-screen draw area, 0x80047748
  FrameFlip 0x80047F1C                           swap, DrawOTag, pacing, 0x8004774C
```

**`FrameFlip` 0x80047F1C** (read in full):

1. toggles the buffer index (bit 8 of `FS+0x2C`), increments `FS+0x1C` (frame counter) (0x80047F44..0x80047F78);
2. `DrawSync(0)` 0x8004DBD8 at 0x80047F88 (waits for the GPU to finish the previous frame);
3. **links the old buffer's draw-environment packets into the OT** (0x80047F98..0x800480BC), then
   **compacts the OT**: walks slots 2051 -> 2 (counter 2052 at 0x80047FE8) and re-links each tail
   packet to the next non-empty slot so the DMA skips runs of empty slots (0x800480D0..0x80048140) (?);
4. **pacing**: `VSync(-1)` 0x8005125C (0x80048144); bit 11 of `FS+0x2C` = "late" = target count
   already passed (0x80048160..0x8004817C); busy-waits `VSync(-1)` until the target (0x80048180..0x80048194);
   unless bit 12 is set `VSync(0)` (0x800481B4); `FS+0x24` (u16 0x80079270) = ms since the
   previous flip from `ClockNow(0)` (0x800481BC..0x80048208) = the game's **variable frame time**;
   the next target `[0x80068AA4]` = `VSync(0)` + frames-per-update (bits 4-7 of `FS+0x2C`) (0x800481DC..0x800481F4);
5. `PutDispEnv(buf + 92)` 0x8004E268 (0x80048228), `PutDrawEnv(buf)` 0x8004E174 (0x80048234),
   `DrawOTag(buf + 8368)` 0x8004E104 (0x80048240..0x80048244): the OT of the buffer just filled is
   submitted by its top slot (index 2051); the display env shows the other buffer (drawn last frame);
6. switches to the other buffer: `FS+4` = its base, `FS+0` = its OT + 8 (= `&ot[2]`), primitive pointer
   `[0x80068AFC]` = its primitive buffer, `ClearOTagR(ot, 2052)` 0x8004DFFC (0x80048278..0x800482A0).

**Frames per update** (bits 4-7, set by `E_800488D4` 0x800488D4 = "FramePeriodSet(vblanks, nowait)"):
**2 in the race** (`G_800A2FB8` 0x800A3058, `PreraceInit` 0x800C2000), 1 in the menus, intro, results,
track / charsel / tournament selection (callers 0x80088FA8, 0x80086D80, 0x800856D0, 0x80085820,
0x800880E8, 0x800870DC, 0x8008E11C). PAL = 50 Hz, so a race flips at **25 Hz** (agrees with
`game.toml`, "25 Hz flips in races").

### 2. Buffers, screen, primitive buffer (proven)

| Item | Value | Proof |
|---|---|---|
| Video mode | `SetVideoMode` 0x80047C3C from the table 0x80068AAC; boot and race use mode 3 = **512 x 256**; width/height at 0x80079258/A; DISPENV `isinter` = (height > 256) = 0 | 0x80047C70..0x80047C8C, 0x80047DBC..0x80047DEC; `camera.md` batch 49 |
| Double buffer | two structs of **8372 bytes** at `FS+0x34` and `FS+0x34+8372` (0x80079280, 0x8007B334): `+0` DRAWENV (92 B), `+92` DISPENV, `+112..+163` linking packets, `+160` pointer to its primitive buffer, **`+164` the OT (2052 words)** | strides 0x80047B94, 0x80047FA0..0x80047FB8 (x 8372), `ClearOTagR(buf + 164, 2052)` 0x80048298 |
| OT order | `ClearOTagR`: slot 0 is the end, slot i links to i-1; `DrawOTag(&ot[2051])` draws **from the highest index down to 0**: **high index = far = drawn first; slot 0 = front-most** (the HUD passes OT index 0: `sw zero,16(sp)` before `SpriteDraw2D` in `HudRankRow` 0x800863D4, `HudRacerPanel` 0x800990B0) | 0x8004E104, 0x80048240 |
| OT base for depth | `[0x8007924C]` = `&ot[2]` (`buf + 172`) | 0x8004827C |
| Primitive buffer | **2 x 130000 bytes** from the heap (`main` calls `0x80048720(0x1FBD0)`: `E_80048720` 0x80048720, `HeapAlloc` for 2 x size, `buf+160` pointers `FS+212`, `FS+8584`); end of the active half = `FS+8` | 0x800472F4..0x800472F8, 0x80048748..0x8004875C |
| Primitive pointer / counter | `[0x80068AFC]` (next free byte) and `[0x80068B00]` (count). **Every builder** uses them: `MeshDraw`, `PolysTransform`, `0x8001CFB4`, `0x8001E0E0`, `SpriteDraw3D` via 0x80048B58 / 0x80048D48, `RectFill` 0x8005146C, `DrawAreaSet` 0x80053E60, the HUD and menu code. The counter is zeroed once per loop pass (0x8004755C); the pointer on each flip (0x800482A4) | scan of every `lw/sw` -29952 / -29956 |
| Limit | `MeshDraw` (0x8001EC84..0x8001ECA8) and `PolysTransform` (0x8001B718..0x8001B748) stop (they leave the whole call, not just the list) when `count + records of the next list >= 3000`; only the 12-byte allocator `0x80053E60` and `RectFill` check the byte end (`FS+8`). 3000 x 52 B > 130000 B: the byte limit is not checked by the mesh and circuit builders (?) | same addresses |
| Draw environment | `DrawAreaSet(rect*)` 0x80053E60 inserts a DR_AREA at `ot[0]` (last drawn); only called with 0 (full screen) from `GameLoop` (0x80047748): **no split screen**, one full-screen view | callers scan |
| Background | `E_80048864` 0x80048864 `BackgroundSet(clear, r, g, b)`: sets DRAWENV `isbg` and the colour of both buffers (0x80048870..0x800488CC); boot calls it with 0 (0x800471C4): no automatic clear. The race clears with a full-screen `RectFill` only in "screen cover" mode | 0x80099C38 |
| Screen position option | `E_80048850` 0x80048850 `DisplayPositionSet(x, y)` writes `FS+20/22` (start 5, 20 in `E_80048774` 0x800487B4/0x800487BC); copied into DISPENV `screen.x/y` at each flip (0x8004820C, 0x8004821C); called by the options screen (`OptionScreenPosition` 0x8008A2AC) | |

### 3. Depth: from the GTE to an OT slot (proven)

GTE set-up: `ZSF3 = 1365`, `ZSF4 = 1024` (`GteSetZAverage` 0x8001ABD0, boot call 0x800471A4 area /
`helpers.md`), so `AVSZ3` = mean of 3 view-space z (SZ in world units, rotation 4096 = 1), `AVSZ4` =
mean of 4. **OTZ = mean z**. A primitive with **OTZ < 32 is dropped** (`slti 32`: 0x8001ED44,
0x8001B80C, 0x8001F414). The slot is

`slot = (OTZ >> 5) + 2 * bias + size / 8`, wrapped by `& (size - 1)` (a mask, no clamp), `+ start`

with, per path:

| Path | start, size | bias | Proof |
|---|---|---|---|
| `PolysTransform` (circuit) | window fixed: relative to `[0x8007924C]`, `size` 2048 (constants 1024 and 0x1FFC: `((OTZ >> 3) - bias_bytes + 1024) & 0x1FFC`) | per polygon: low 5 bits of the **vertex 2 pad** (`+0x16`), **subtracted**: `slot = (OTZ >> 5) - 2 * ((pad & 31) - 16) + 256`, so a pad value above 16 draws **nearer** (byte form `((pad << 3) & 0xF8) - 128`) | 0x8001B800..0x8001B820, 0x8001BA40..0x8001BA60 |
| `MeshDraw` (models) | the `SetOtWindow` globals: base `[0x80064C48]` = `[0x8007924C] + 4 * start`, `[0x80064C4C]` = `(size >> 3) * 4`, `[0x80064C50]` = `(size - 1) * 4`; default `{2, 2048}` | node `+0x6C` (s8, `a2`), **added**: `sp88 = -a2 * 8` bytes subtracted = **+2 slots per unit** (positive = farther), 64 z-units | 0x8001FF80..0x8001FFC8, 0x8001EC08..0x8001EC10, 0x8001ED4C..0x8001ED64 |
| `SpriteDraw3D` | the same globals (halfwords 0x80064C54 start, 0x80064C56 size - 1, 0x80064C58 size >> 3), but the result is an **absolute** OT index (no +2), so a sprite sits 2 slots nearer than a mesh of the same z | `a2` (x 2 at 0x8001B2E4), added (positive = farther) | 0x8001B5B8..0x8001B5F4 |
| 2-D code (HUD, menus, `RectFill`) | absolute slot given by the caller (`FS+4 + 4 * ot + 164`); race HUD = 0, the cover tile = 258 | | 0x80048C30..0x80048C4C, 0x80051670 |

So one slot = **32 view-space z units** (4096 = 1.0), `size / 8 = 256` slots are reserved at the
front for negative bias (bias is -128..127, 2 slots each = exactly 256), and the far end is
z about 57000 with no bias (about 49000 at the largest bias); the culling far plane is 0x5000 = 20480 (`camera.md`).
A polygon whose slot passes the window end **wraps to the front** instead of being clamped (the
mask) (?: not seen in play). Equal slots keep draw order = insertion order (new packet goes to the
head of the slot's list, 0x8001ED88..0x8001ED90), i.e. the **last submitted is drawn first** inside a slot.

**Screen cover mode** (`ScreenCoverSet(colour*)` 0x8009A9A4 sets `[0x800BDD80]` (one frame; cleared by
`RaceViewDraw` 0x80099C70) and `[0x800BDD81]` + the colour at 0x800BDD84): `RaceViewDraw` draws a
full-screen `RectFill` at **OT slot 258** (0x80099BF0..0x80099C3C, only when a colour was given) and calls `WorldDraw` with the
window pair at 0x800BDDE0 (`{2, 256}` in the image) for **pass 3 only** (list 0x80065044): those
models land at `ot[4 .. 259]`, i.e. in front of the tile, while the circuit and pass 2 stay behind
it at `ot[260..]` (0x80099C40..0x80099C5C; 0x8002729C). So pass 3 = the models that stay visible
through a cover (?: which models are in that list was not traced).

### 4. Primitive builders

**Projection**: H = 512 (`GteSetProjection` 0x8001AC00, boot 0x80047204), OFX / OFY = centre + shake
(`camera.md`). **No fog, no depth cue**: the far-colour registers (`ctc2 $21..$23`) are written only by
PRERACE 0x800C5488..0x800C5490, and no `DPCS / DPCT / NCDS / INTPL` is used by any race-drawing function
(complete scan of GTE command words in every segment). `ctc2 $27/$28` (DQA / DQB) are used by
`SpriteDraw3D` (0x8001B37C..0x8001B380) as a perspective **size** (IR0 = size * H / z), not as fog.
**Backface**: every builder keeps only `NCLIP > 0` (`blez` skip: 0x8001ED30, 0x8001B7D0, 0x8001F3F8):
**all circuit and model polygons are one-sided** (quads use the triangle 0,1,2 only). **Clipping**:
screen-space reject when the three vertices share an out-of-range side of the SXY words
(`and` of SXY0/1/2 with `0xF3008600`: 0x8001B7F0, 0x8001EE44..0x8001EE50 = x < 0 or >= 512 (bit 9 / 10),
y out of range); **no near-plane clip and no subdivision** of the polygon lists (a vertex behind the
camera is only handled by the OTZ < 32 test). Only the ground sheets (chunk 10) restrict their quads to the view.

**Circuit polygons** (`PolysTransform` 0x8001B6A0, work list = pointers at **0x800750D4**, count
`[0x80075070]`, 1024 at most; jump table 0x8001B620 indexed by `kind / 4`, kinds are stored x 4 in
the circuit data): all vertices are **absolute world s16**, GTE rotation / translation =
`CameraMatrixSet(0)` (`CircuitFlush` 0x80028C48). **No lighting at all**: the GTE ops used are
RTPT / RTPS / NCLIP / AVSZ3 / AVSZ4 only (op scan of 0x8001B6A0..0x8001C0A8); colours are baked in
the polygon.

| Kind | GPU packet | Entry |
|---|---|---|
| 0 | F3 (tag len 4); colour word = pad0 \| pad1 << 16 (r, g, b, GPU code) | 0x8001B768 |
| 4 | F4 (5) | 0x8001B97C |
| 8 | FT3 (7) | 0x8001B878 |
| 12 | FT4 (9) | 0x8001BA9C |
| 16 | G3 (6) | 0x8001BBC8 |
| 20 | G4 (8) | 0x8001BCDC |
| 24 | GT3 (9) | 0x8001BE14 |
| 28 | GT4 (12) | 0x8001BF20 |

Kinds 0 and 4 are **drawn**: in `BATH.GT` all 1112 kind-0 records carry the GPU code 0x20 / 0x22 in
`pad1 >> 8` and all 670 kind-4 records 0x28 / 0x2A, with ordinary colours (e.g. 56, 64, 40), so they are
flat triangles / quads (0x22 / 0x2A = semi-transparent). Semi-transparent flat kinds go through the
branches at 0x8001C0A8 / 0x8001C108 / 0x8001C174 / 0x8001C260: an extra word
`0xE1000200 | (pad2 & 0x60)` (draw-mode: dither, **ABR = pad2 bits 5-6**) is put in front of the
primitive (packet one word longer). Textured kinds take `clut` and `tpage` straight from the record.
**Circuit texture identity = (tpage, clut, u, v) read from the polygon data.** The vertex-2 pad
therefore holds: bits 0-4 depth bias, bits 5-6 semi-transparency mode (flat kinds).

**Which polygons**: `CircuitDrawVisible` 0x80027A5C transforms the 8 box corners of each block
(+0x5C) with `E_8001A7C0`, divides by z with the constant **512** (0x80027B44, `sll 9`), tests them
against the screen rectangle `FS+12/14` and against z <= 0; a block with all 8 corners behind is
dropped, one with all 8 on one side is dropped (mask `0x08080808` at 0x80027C2C..0x80027C38); the rest go
to the list `0x800760D4` (count 0x8006505C). A block fully inside (`+0x62 = 1`, 0x80027C6C..0x80027C78)
or with a 1 x 1 x 1 grid (0x80027CD4..0x80027D00) is drawn whole by `E_80028044` 0x80028044 (pushes
**every non-empty coarse cell list** pointer into 0x800750D4); the others by `CircuitBlockDraw`
0x80020A28 -> `CellPolysCollect` 0x8001C330 (a scan of the coarse cells under the block's
projected footprint, the algorithm itself is not decoded) which appends the cell list pointers
(entries < 0 are pointers, >= 0 are skip counts, 0x8001C8A4, 0x8001C8CC). So the only visibility
test for the circuit is **block box + coarse cell (2048 units)**; every polygon of a visible cell is
transformed and sorted (frustum culling per polygon is the screen-reject above).

**Chunk 10 = ground-plane sheets**: handler `E_800245F4` 0x800245F4 (table 0x800650AC, index 10;
head pointer 0x80064FA8, a linked list: first word = length). `0x800243BC` (called first in pass 1,
0x800272E8) projects the 4 corner points at record +12, +20, +28, +36 (RTPS, 0x80024438), keeps the
records not entirely outside (visible list 0x80074FE4, count 0x80074FE8) and draws each with
`0x8001CBB0` (finds where the view meets the sheet, then `0x8001CFB4`: RTPT / NCLIP / AVSZ4 quads of
the visible cells, 12-word packets (GT4-sized, tag len 12 at 0x8001D7A0)) or, for a one-cell sheet
(`+0x68 = +0x78 = 1`, 0x80024588..0x800245A0), `0x8001E0E0`. In `BATH.GT` the one record has corners
(0, 0), (23069, 0), (0, 25166), (23069, 25166) at z = 0 and `+0x68 = 23`, `+0x78 = 25`: a
23 x 25 cell floor sheet (role "ground / floor plane" (?), per-cell data at +0x418 (?) not decoded).
`0x8001CBB0` sets `H = 1` and `OFX = OFY = 0` temporarily (0x8001CC70..0x8001CC7C, restored 0x8001CF30..0x8001CF38) to turn
the frustum corner rays into ground-plane ratios, then keeps the visible part of the sheet. This is the only code that restricts
ground geometry to the view before the GTE (the block lists are cut by cell only).

**Model meshes** (`MeshDraw` 0x8001EBC4, table 0x8001EB44, kind index 0-31; sizes and kinds in
`models.md`): vertices are **local to the part**, GTE RT / TR = node world matrix x view
(`NodeDraw` 0x80026B58..0x80026B6C: `MatrixMul(world +0x30, 0x800702A0)` then `CameraMatrixSet`). Kinds
0-7 are unlit (colours in the record: pads / colour words), kinds 16-23 are lit: **`NCCS` (flat, per
face) or `NCCT` (3 colours) or 4 x `NCCS` (quads)** with the light matrix / colour matrix / back colour
set by `NodeDraw` (default `GteLightsDefault` 0x8001A3A8: LLM = 0, BK = 4096 = unlit full bright; node
lights `GteSetLightMatrix` 0x8001A3D0 -> LLM, `GteSetColorMatrix` 0x8001A3FC -> LCM, ambient
`GteSetBackColor` 0x8001A338 = byte x 16). Kind 22 (GT3) at 0x8001F394, kind 23 (GT4) 0x8001F4EC (RTPT x
3 + RTPS, AVSZ4, 4 NCCS), kind 18 (FT3) 0x8001EDBC, kind 16 (F3) 0x8001ECCC. Packet tag lengths
4 / 5 / 7 / 9 / 6 / 8 / 9 / 12 for kinds 0-7.

**Mesh flags** (arguments of `MeshDraw`, from node +0x6E / +0x6C / +0x6D):
- `a1 = +0x6E & 0x3F`, **only bits 0-3 are used** (`andi 0xF`, 0x8001EBFC): `(a1 & 0xF) << 22` is **added to the
  CLUT word** of every textured polygon (`sw s5,12(t1)` after `add s5,s5,v0`, e.g. 0x8001F464..0x8001F474):
  the CLUT halfword's bit 6 is the lowest bit of its Y, so this shifts the **palette row by 0..15
  rows** (per-racer / team palettes; role (?)). `ModelSetMeshFlags` writes this field.
- `a2 = +0x6C` s8 = depth bias (above), `ModelSetDepthBias`.
- `a3 = +0x6D` s8: **< 0 (default) = opaque**; **>= 0 = every polygon becomes semi-transparent**:
  `cmd |= 0x02000000` (0x8001EC1C) and `a3 << 16` is OR-ed into the **tpage** word (0x8001EC20, 0x8001F470):
  its bits 5-6 are the ABR (0 = 0.5B + 0.5F, 0x20 = B + F, 0x40 = B - F, 0x60 = B + 0.25F). `GhostLapStart`
  0x800B8018 calls `ModelSetShade(…, 0)` with `ModelSetDepthBias(…, -8)` (0x800B8004): the **ghost racer is a 50 %
  semi-transparent model drawn 16 slots nearer** (value 0 from the code; the visual result was not looked at).

**Culling and LOD**: a node with flag 0x18 is **sphere-tested** against the view frustum
(`E_80020FAC` 0x80020FAC -> 0x80021004: `MVMVA` of the centre by the camera rotation, tests against the
planes built by `ProjectionSetup` at 0x80076140..; radius <= 0 = always visible, 0x80020FAC); a failed node
loses flag 0x40 and its subtree is skipped (`models.md`). There is **no distance-based detail switch** in
`NodeTransformUpdate`, `NodeDraw` or `MeshDraw` (the only per-node tests are the sphere and flags
0x40 / 0x02 / 0x80). A model has up to 3 part sets (counts at header +12, +14, +16, `E_80025B80` 0x80025B80
loop 0x80025BD0..0x80025CDC), whose use is fixed at load or by the racer code (open: nothing was found that
switches sets by distance). Circuit LOD: none (coarse grid cells only).

**Sprites** (`SpriteDraw3D` 0x8001B2B4 `(object, colour*, bias, matrix*)`; object: `+0` sprite descriptor, `+4/+8/+12`
world position s32, `+0x10/+0x12/+0x14` angles, `+0x16` mode halfword, `+0x18` size, `+0x1C` colour word): the
position goes through `RTPS` (0x8001B38C), then
- mode low byte != 0: **camera-facing billboard**: four corners around the projected centre, rotated by the
  angle at `+0x12` (sine table 0x80017CC0), half-size = `IR0` (= size * H / z through DQA) times the scale
  vector 0x80064C5C (0x8001B3A8..0x8001B480);
- low byte 0: a **world-space quad** of half-side size, rotated by `RotMatrixYXZ(+0x10..+0x14)` when the high
  byte is 0 (0x8001B4A0..0x8001B520), else axis-aligned (0x8001B488..0x8001B49C); `RTPT` + `RTPS` project the 4 corners
  (0x8001B574, 0x8001B59C) and the depth is the mean of the 4 SZ (0x8001B5A0..0x8001B5B4);
- then `0x80048D48` builds the quad. Callers: `NodeDraw` (sprite nodes, flag 0x10), `PickupsDraw`, `StunEffectDraw`,
  `ShrinkEffectDraw`, `FloatEffectDraw`, `RacerBumpEffect`, `PowerUp2EffectUpdate`, `0x800382F4` ring and others
  (28 call sites, scan of every segment). `Sprite3DBegin` / `Sprite3DPoint` (RTPS, 0x8002121C / 0x800212C8)
  are the other 3-D entry (`helpers.md`).

**2-D sprites**: `SpriteDraw2D` 0x80051ED0 -> `SpritePacketBuild` 0x80048B58 (**SPRT**, GPU code 0x64, or 0x66
semi-transparent, 7 words with a leading `E1` draw-mode word) and `0x80048D48` (**FT4**, code 0x2C / 0x2E, 10 words).
Sprite descriptor (proven 0x80048BA4, 0x80048BA8, 0x80048DA8): `+20` = CLUT (low half) | tpage (high half), `+24..+27`
= u0, v0, u1, v1. **Colour word `{r, g, b, mode}`, byte 3 = mode** (0x80048B60..0x80048B94, 0x8005147C..0x80051570):
0 = not drawn; 128 = opaque; 129..132 = semi-transparent with ABR 0..3 (`(mode - 129) << 5` in the E1 / tpage word);
1..127 = semi-transparent B+F with the colour scaled by `mode^2 / 128` in a second, earlier packet (an alpha
approximation, (?) not simulated). `RectFill` 0x8005146C `(rect*, colour*, ot)` = **TILE** (code 0x60, 0x62 when
semi-transparent, 6 words with `E1 0xE1000200`, dither on) with the same mode byte. Text: `DrawText` 0x80053780 -> SpriteDraw2D per glyph (`hud.md`).

### 5. Texture pages and CLUTs

- Every textured packet carries **its own tpage and CLUT** copied from the record (circuit kinds 8-28, model kinds 2/3/6/7 and
  18/19/22/23, sprite descriptor `+20`). The game keeps no "current texture" state; the E1 draw-mode word is only added for the
  flat / semi-transparent cases and sprites (E1 `0x200` = dither).
- The VRAM image (textures + palettes) is **loaded when the circuit / character is loaded** (`mm_model.vram_for`, `characters.md`);
  racer palettes are rewritten at race time (`characters.md`). A modern renderer must therefore read the **VRAM at draw time**
  (or the packet's tpage / clut / uv) rather than from the file.
- Mesh flags 0-3 add a CLUT row offset (above); sprite `mode` and mesh `+0x6D` select the semi-transparency mode; circuit flat polygons take it
  from `pad2` bits 5-6.

### 6. Where a modern renderer can hook

All addresses are guest PCs of the recompiled EXE. The runtime mechanisms are in `psxrecomp/docs`: function entry hooks and
replacements (`MOD_FUNCTION_REPLACEMENTS.md`: the entry must be listed in `mod_function_entry_funcs` in `game.toml`, 64 at most; two
are used today, 0x80029330 / 0x800293AC), host-built GPU packets (`HOST_GPU_DRAW.md`), render passes between ticks
(`RENDER_PASSES.md`), widescreen / PGXP (`NATIVE-WIDE-PROJECTION.md`, `game.toml [widescreen.cull]` already lists the SXY reads of this
batch's reject test: 0x8001B7DC.., 0x8001EE30..).

| What you want | Hook | What is there at that point |
|---|---|---|
| **Every circuit triangle, world position** | entry of `CircuitFlush` 0x80028C48 (or `PolysTransform` 0x8001B6A0) | table of cell-list pointers at **0x800750D4**, count `[0x80075070]`; every list = `{u16 kind, u16 count, records}` in **absolute world s16** (`formats/circuit.md`, kinds x 4); view = 0x800702A0 (world to view) / 0x80070260; scale vector 0x80064C5C and H = `[0x80076140]` (512); OFX/OFY in the GTE. Replace the function to skip the PSX packets, or read the lists and draw the whole block instead (chunk 0 is in memory: `[0x80065050]` block chain) |
| Which blocks / cells are visible | exit of `CircuitDrawVisible` 0x80027A5C | block list 0x800760D4; `CircuitBlockDraw` 0x80020A28 per block |
| Ground sheets (chunk 10) | `0x800243BC` | list head 0x80064FA8 |
| **Every model polygon with its world transform** | entry of `NodeDraw` 0x80026A2C (`a0` = node) or `MeshDraw` 0x8001EBC4 (`a0` part list, `a1` flags, `a2` bias, `a3` shade) | node: world matrix +0x30 (translation +0x44), mesh pointer +0x70 (`{part list, ...}`), depth bias +0x6C, shade +0x6D, mesh flags +0x6E, light group (+0x6C bits 22-23); GTE RT / TR = node world x 0x800702A0 x scale, light registers loaded; racer nodes: `RacerPartNode` / racer +0x42C tree. The part vertices are in the joint's local space |
| **Every billboard / effect sprite** | entry of `SpriteDraw3D` 0x8001B2B4 | object with world position +4..+12, size +0x18, descriptor +0 |
| HUD / menu 2-D | `SpriteDraw2D` 0x80051ED0, `SpritePacketBuild` 0x80048B58, `0x80048D48`, `RectFill` 0x8005146C, `DrawText` 0x80053780 | screen pixels in a 512 x 256 space |
| All primitives, screen space only | entry of `DrawOTag` 0x8004E104 (called once per flip from `FrameFlip` 0x80047F1C, 0x80048240; also 0x80057D6C) or the GPU packet stream | the compacted OT (`buf + 8368`, 2052 slots) with SXY already clamped to the PSX range; world position and exact depth are lost (only the slot = OTZ >> 5): use PGXP depth / precision for sub-pixel |
| A frame boundary / logic tick | entry of `VSync(0)` 0x8005125C call at 0x800481B4, `PutDispEnv` 0x8004E268, `FrameFlip` 0x80047F1C | flip mode PENDING (`RENDER_PASSES.md`): the frame in the OT is shown at the next flip |
| Camera | after `CameraPresetUpdate` 0x80022410 (called per view by `RaceViewCamera`) | 0x800702A0 / 0x800702C0 matrices, OFX/OFY set by 0x800228C8 |

Notes for a replacement renderer: (1) the game is **one-sided and has no fog or lighting on the circuit**; (2) the 512 x 256
space is stretched to 4:3 or 16:9 by the host, the option "WIDESCREEN" already squeezes x by the scale vector (`camera.md`);
(3) depth order is the OT, so a native renderer needs its own depth test and **must still honour the biases** (+0x6C for models,
pad2 for circuit polygons) for decals, ghost and cover mode; (4) the 3000-primitive and 1024-list limits cap what the stock path draws,
a native path has none; (5) frames are 25 Hz with a variable `ms` step (`FS+0x24`).

### 7. Open questions

- What `CellPolysCollect` 0x8001C330 does cell by cell (footprint scan): not decoded.
- Chunk 10: per-cell data after +0x418, the texture of the sheet, whether more than one record exists on other circuits, and its use
  by the race (water? lawn?). Only the corners and the 23 x 25 counts of `BATH.GT` were read.
- Which models are in the pass 3 list (0x80065044) vs pass 2 (0x80065048), and who fills them each frame; what the cover mode is used for.
- The effect of an OTZ above the window (wrap): not seen in play.
- Shadows: none found. Whether the racers have a ground blob or the ghost has an outline.
- Particles (answered in batch 52, `particles.md`: emitters and particles live in the shared object pool, 0x80039AA8 is the s16 tween update): their draw
  path (`ObjTypeCallA` slots, `Sprite3D*`) was not followed.
- The two-pass alpha of sprite modes 1..127 and the ABR / tpage bits of `+0x6D` values other than 0 (only 0 is used by the ghost).
- OT compaction in `FrameFlip` (0x800480D0..0x80048140) was read, not run.
- `MeshDraw`'s third part set and who switches sets; the CLUT-row use of the mesh flags (which racers use which rows).
- Whether `kinds 0 / 4` of the circuit are also used by collision (the circuit tool says so); the drawing side is settled.
