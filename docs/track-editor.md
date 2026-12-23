# Track editor: change a track in Blender

With the track editor you change an existing track of Micro Maniacs (PAL,
SLES-01921) and play it as a mod. As of part 13 you can:

- move geometry: walls, floor and picture, with the same structure,
- repaint textures in the existing palettes,
- change the racing line of the computer drivers, with any number of points, and route it
  around obstacles with one button (part 7),
- make tracks larger than the original (part 3),
- add new walls and obstacles (part 4), visible in the style of an original wall
  (part 5) or opaque in a colour of your choice (part 6),
- move the start grid (part 8),
- add freely modelled decor, visible only (part 9),
- put your own images on decor and obstacles (part 10), with 16 or 256 colours (part 11) or
  one palette per image block (part 12),
- make your own plateaus and ramps drivable, also as a jump or deadly (part 13).

Bridges and completely new tracks are not possible yet (see "Limits").

## What you need

- your own disc as `.cue` + `.bin` (PAL, SLES-01921),
- this repository (Python 3, standard library only),
- Blender 4.2 or newer (tested: 5.2 LTS),
- the built game (`build-release/`).

Track folders and mods contain game data. Keep them **outside** the repository.

## 1. Export a track folder

```bash
python3 -m tools.mmtrack export <cue> RATMAZE1 ~/tracks/ratmaze1
```

The folder contains:

- `track.json`: polygons, floor heights and racing line, whole numbers only;
- `textures/*.png`: the textures you can edit.

Mice N Easy is `RATMAZE1`. `python3 -m tools.mmtrack info <cue> <TRACK>` shows an overview.

## 2. Install the add-on

- **Edit → Preferences → Add-ons → Install from Disk**: pack the folder
  `tools/blender/mmtrack_blender` as a zip and choose it.
- Or link `tools/blender/mmtrack_blender` into Blender's add-on folder.

Fill in the add-on preferences:

| Field | Content |
|---|---|
| Repo folder | this repository (`tools/mmtrack` is in it) |
| Disc (.cue) | your disc |
| Mod output | e.g. `<game folder>/mods/installed` |
| Mod ID | e.g. `mmtrack.mytrack` |

The buttons are in the 3D view, in the sidebar (N), under the tab **mmtrack**.

## 3. Edit in Blender

**Import track folder** loads the folder into the collection `mmtrack`:

| Object | Meaning |
|---|---|
| `mm_list_NNN` | one polygon list. Equal positions share one vertex; when you move it, all polygons at it move along. |
| Faces with the attribute `mm_wall = 1` | Footprint of a wall. When you move this face, the wall collision moves (box and edge tree follow in the build). You move the visible wall faces along with it. |
| `mm_floor_sS_oO` (empty) | Floor plane. The height is in the property `mm_floor_z` (game units, smaller = higher). |
| `mm_racing_line` | Racing line of the computer drivers, in driving direction. Move, add and delete points (see "Racing line"). |
| Materials `mm_tex_…` | Textures as images. Paint, then save the image (or just export: changed images are saved too). |

Scale: 1 Blender metre = 1000 game units, Blender z points up. The
export rounds to whole numbers; unchanged corners stay exact.

## 4. Export and build the mod

- **Write to track folder** writes `track.json` and changed textures back.
  If the structure no longer fits (face deleted or added, object renamed,
  curve of the racing line renamed), the export stops with a message and writes nothing.
- **Build mod** writes the folder, checks everything and builds the mod package
  `<Mod output>/<Mod ID>/1.0.0/`. Errors appear at the top in Blender.

Without Blender the same works on the command line:

```bash
python3 -m tools.mmtrack build <cue> ~/tracks/ratmaze1 --out new.GT
python3 -m tools.mmtrack pack  <cue> RATMAZE1 ~/tracks/ratmaze1 --out <game folder>/mods/installed --id mmtrack.mytrack
```

## 5. In the game

In the launcher under **Mods**, turn on the feature "Circuits" of the package. The track
replaces the original, also in Vs and Vs Teams.

**Netplay:** all players need the same package. Pass on the track folder
(not the package, it contains game data). Everyone builds with it from their own disc. The
build is byte-identical; peers with different content are refused.

## Adding walls and obstacles (parts 4 and 5)

New walls are collision blocks: the figures bounce off or slide along them. Since part 5
they can also be seen in the game (walls and top in the style of an original wall of the track,
see "Making obstacles visible"). With `visible: false` they stay invisible as in part 4.

1. Draw a face on the floor, as its own mesh object (e.g. a plane or circle,
   place the corners in top view). Every face of the object becomes an obstacle; the height of the
   corners does not matter, only x/y.
2. Select the object, **Mark as obstacle**. This sets the property `mm_block = 1`
   and puts the object into the collection `mmtrack`.
3. Optional, the height above the floor: property `mm_height` (whole number, game units,
   default 754 like the original walls).
4. **Build mod**. In `track.json` the obstacles are under `blocks`
   (`{"polygon": [[x, y], …], "height": …}`); you can also enter them there by hand.

Rules:

- The shape may be anything (also L or U shapes), but must not cross itself.
  The build cuts it into convex pieces; every piece is one wall box.
- An obstacle lies completely on **one** floor plane (section). Across a section border:
  split it into two faces. Where two floor planes overlap, give `section` in
  `track.json`.
- **The computer drivers get stuck on it** when their racing line leads through it: they follow
  the line and run into the block. Remedy: lead the racing line around it with **Route racing line
  around obstacles** (see "Racing line"). `build` and `pack` report every
  place where the line runs through an obstacle.
- Always continue from the track folder, not from a built `.GT`: the build
  inserts the obstacles into the original track anew every time.
- Every obstacle costs some memory (a good 150 bytes per piece); the limit from part 3
  applies, `pack` reports when it gets too much.

Messages and what helps:

| Message (part of it) | Remedy |
|---|---|
| "Fewer than 3 corners" / "The area is 0" | Draw a face with at least 3 corners. |
| "The outline crosses or touches itself" | Place the corners so that no edges cross; otherwise split it into two faces. |
| "lies over several sections" | Split it into two faces at the section border. |
| "lies on no horizontal floor plane" | Put the face completely on one floor (ramps and sloping floors do not work). |
| "lies on several floor planes … give a section" | Enter `"section": N` for the obstacle in `track.json`. |
| "… objects (limit 1000)" | Fewer or larger obstacles in this section. |
| "wall pre-filters overlap (limit 16)" | Place the obstacles further apart or merge them into larger faces. |
| "mm_height must be a whole number" / "height …" | Enter a whole number from 1 to 32767. |
| "Unknown track objects" | For a new obstacle "Mark as obstacle"; otherwise remove the object from `mmtrack`. |

## Making obstacles visible (part 5)

Every obstacle is visible by default. The build puts walls all around it from the floor to the
height and a top on it, exactly on the footprint of the collision.

- **Wall style:** the walls copy an original wall of the track, with colour, light and
  texture. You can choose the textures of textured original walls (name as under `textures`,
  e.g. `0015_7fc0`) and `lit`, the untextured walls that the game itself
  lights. On Mice N Easy (RATMAZE1) these are the glass walls; it is the only style there.
  Semi-transparent walls are not offered.
  - In Blender: panel **Wall style**, a menu with the styles of the track; "Automatic" takes
    the style of the nearest original wall.
  - In `track.json`: `"style": "…"` for the obstacle; without it, automatic applies.
  - A tile is as large as the original wall the style comes from. Longer walls
    are tiled, shorter edges get a shortened tile.
- **Invisible:** in Blender **Toggle visible** (wireframe = invisible), in
  `track.json` `"visible": false`. Then part 4 applies: collision only.
- **Height:** visible obstacles are at most 3000 high (checked in the game up to there);
  invisible ones up to 32767.
- **Preview in Blender:** visible obstacles are shown on import as a block of their height.
  For the build only the base still counts. The texture preview on the block
  is only rough.
- **Memory:** a visible obstacle costs clearly more than an invisible one. Example:
  three obstacles on Mice N Easy need 3340 bytes visible, 608 invisible. The
  frame rate did not change in the test, not even with 800 blocks.
- The computer drivers get stuck on obstacles their racing line leads through (see
  above and "Racing line").

### Coloured obstacles (part 6)

With the wall style `color:RRGGBB` (hex as in image programs, e.g. `"style": "color:c05030"`)
an obstacle is shown opaque in this colour. The top has the full colour, the
sides are a little darker depending on the direction, so that the block looks solid. This is the way
to get massive blocks on tracks that only have glass walls, like Mice N Easy.

- In Blender: **Choose colour …** in the panel opens a colour picker; the preview shows the
  block in the colour.
- An opaque original face of the track in a single colour serves as the template. 38 of 41 tracks
  have one; on the others there is a message.
- Tracks without any original wall style but with a colour template: obstacles without `style` become
  grey (`color:a0a0a0`).
- Memory: less than the glass style, because the tiles are larger (example: two coloured
  blocks on Mice N Easy 936 bytes).

| Message (part of it) | Remedy |
|---|---|
| "wall style … does not exist on this track (available: …)" | Take one of the styles named or leave `style` out. |
| "Style … give the colour as color:RRGGBB" | Exactly six hex digits after `color:`. |
| "the track has no template for coloured walls" | On this track (3 of 41) take another style or `visible: false`. |
| "the track has no original wall as a template" | This track has neither a style nor a colour template; set `visible: false`. |
| "visible obstacles are at most 3000 high" | Build it lower or `visible: false`. |
| "visible must be true or false" / "mm_visible must be 0 or 1" | Correct the value (Blender: use the switch). |
| "style must be a name" / "mm_style …" | Choose the style from the menu. |
| "polygon … would lie too far behind the first list" | Too many new faces in this section (roughly 250 KB): fewer or lower visible obstacles, or make some invisible. |

## Racing line (part 7)

The computer drivers follow a line of points (`mm_racing_line` in Blender,
`racing_line` in `track.json`). It is stored in driving direction; the first point is point 0, where
the game counts the laps.

**By hand:** edit the curve in Blender (Tab): move points, add them with Subdivide
or Extrude, delete them with X. The first curve point always stays point 0;
you may move it, but not delete it. A new point takes the other values
(width, direction) from the point before it. Between 3 and 255 points (the game stores the point number in one byte).

**Automatically:** the button **Route racing line around obstacles** (or
`python3 -m tools.mmtrack line <cue> <FOLDER>`) first writes the scene to the folder and then
lays the line around every obstacle at a distance of 300 units: on the shorter side that lies
completely on the floor of the obstacle and crosses no original wall and no other obstacle.
Points too close to the obstacle are dropped. Obstacles close to each other
are passed together. Pressing it a second time changes nothing more. The curve in Blender is
rebuilt afterwards.

What happens in the background: for every floor cell the game stores which
line point you are heading for there; the computer drivers only get on through these numbers.
When points are added or deleted, the build relabels these cells as well. Without
a change to the number of points the built track stays byte-identical to the original.

Folders from parts 1–6 (line with `next`) keep working as long as the number of points stays the same; the
first export from Blender or `line` writes them in the new format.

| Message | What helps |
|---|---|
| "Note: the racing line runs through obstacle N (between point i and j)" | Button **Route racing line around obstacles**, or lead the curve around it by hand. Only a note, the build works anyway. |
| "Obstacle N blocks the racing line, no room to get around it" | On neither side are there 300 units of room to the wall or the edge of the floor. Make the obstacle narrower or move it, or lay the line by hand. |
| "Point 0 … lies in obstacle N or closer than 300 to it" | Move the obstacle or the first curve point. |
| "Point 0 … must be the first point in the list" / "… is missing" | Do not delete the first curve point in Blender; in `track.json` put the entry with `id: 0` first. |
| "… in the old format (with next) and has N points instead of M" | Export the folder again, or import it in Blender and export it again. |
| "The line of this track has a branch" | NURSERY and RATMAZE2: only move points. |
| "The line needs at least 3 and at most 255 points" | Add or delete points. |

In the test (RATMAZE1, block 400 × 400 on the line): without a detour the computer drivers get stuck on the
block; with the detour they drive three laps to the finish, and none touches the block. Netplay
with two players runs the same.

## Start grid (part 8)

The whole start grid hangs on one point: the arrow `mm_start` in Blender (`start` in
`track.json`: `x`, `y`, `z` and `angle` in degrees, 0 = +x, counter-clockwise). When you move
the arrow, all drivers move along; when you turn it around the vertical axis, the grid turns
around it, and the drivers set off in the new direction. The small spheres at the arrow show the
four measured slots (the player stands at sphere 1); they are not exported. Single
slots cannot be moved, the distances are in the game program.

- **Errors** (the build stops): a slot stands in one of your own obstacles on the same
  plane or in a wall of the track. Blender already warns on export.
- **Notes** (the build runs): the start is more than 2048 units away from point 0 of the
  racing line (the lap count starts there), or the start direction differs by more than 90°
  from the racing line.
- The tool does not check whether the drivers stand on floor: the floor detection is not
  reliable enough for that. The height `z` comes from the arrow; put it on the floor.
- Unknown are the slot of the 5th driver and the grid in Vs mode with up to 8 drivers.
- If the arrow stays where it was, nothing changes in the start data.

## Decor (part 9)

Decor is everything you only see: arches, signs, slanted boards, floating plates. You
drive through it, there is no collision (that is what the obstacles are for).

1. Model any mesh in Blender, select it, "Mark as decor" in the panel. It is then
   called `mm_decor_<name>`.
2. The look comes from the material of every face:
   - `mm_tex_<texture>`: a texture of the track (the materials exist after the import). The UVs
     count: 0..1 is the whole texture; without UVs it lies on the face once. UVs outside
     0..1 (tiling) do not work: subdivide the face instead.
   - `mm_color_rrggbb`: a colour, shaded to the light (bright on top, darker sides). "Choose
     colour …" in the panel sets it for all faces of the selected decor.
   - `mm_lit`: the bright glass of the track.
   - no material: the nearest original wall, as for obstacles.
3. Export or "Build mod" as usual.

- Every face is drawn from both sides (otherwise the game shows free faces only from
  the front); so the direction of the faces does not matter.
- **Edges at most 1024 units.** Large faces are drawn, but they hide the
  drivers when these drive over them (the game sorts by the average depth of a face).
  Subdivide large faces in Blender.
- The export itself splits polygons with many corners and bent quads into triangles.
- Every decor object has its own name. If two entries in `track.json` have the same name, Blender
  numbers them on import (`arch`, `arch.001`) and writes them back that way; none is lost.
- Errors (the build stops): edge too long, UV outside the texture, face outside the
  track, unknown texture or colour, face without area, too many faces in one
  section (a few thousand).
- Without decor the track stays byte-identical.

## Your own images (part 10)

Decor and visible obstacles can carry your own images: wood, signs, patterns.

1. In Blender create a material `mm_image_<name>` (name only from a-z, 0-9 and _, up to 32
   characters) and in it an Image Texture node with the image (PNG, JPG, whatever Blender opens).
2. **Decor:** put the material on faces of the decor. UV 0..1 is the whole image; without UVs it lies
   on the face once. Tiling (UV outside 0..1) does not work: subdivide the face.
3. **Obstacles:** choose `image:<name>` in the panel under "Wall style". The walls show the image in pieces
   1024 units wide, once completely in the height (walls over 1024 units in equal
   parts); the top in pieces of 1024.
4. Export: the image ends up as a PNG under `textures/custom/<name>.png`, the entry in
   `track.json` under `images` (with the size after shrinking). Only images that decor or
   obstacles use are written.

What the build makes of it:

- **Size:** at most 256 × 256 pixels. Larger images are shrunk (the longer side
  becomes 256, the aspect ratio stays), smaller ones stay as they are.
- **Colours:** depending on the level (see "Colour levels") 15 or 255 colours plus transparent per image.
  Everything with alpha below 128 is transparent; the rest is reduced to the most frequent colour
  groups.
- **Room:** the images go into VRAM places that other original tracks use and this one leaves
  free. RATMAZE1 has 172 free tiles: 8 images 256 × 256, 5 images 256 × 128 and a small one
  (128 × 96) fit in together. An image needs one tile per 128 pixels of width and 32 rows,
  the palettes need one together. SCALECTR has 8 free tiles in one column (one image up to
  128 wide), DOMESTIC none.
- **Template:** the track needs an opaque textured original polygon (for obstacles a
  quad); almost all tracks have one.

Errors (the build stops), each with "Image <name>: …":

- Image missing or not a readable PNG → export again.
- "is now … , but was exported as …; export again": the PNG was replaced after the export.
- "image … does not exist": a style `image:<name>` without an entry in `images` (material missing).
- "UV is outside the image": subdivide the face instead of tiling.
- "Images: n tiles are missing": take smaller or fewer images.
- "no opaque textured template": choose another style.

Without your own images the track stays byte-identical. `pack` allows additional VRAM tiles only in
the free places.

### Colour levels (part 11)

For the active object with an `mm_image_` material the panel shows the field **Colours**:

| Level | Room (256 × 256) | good for | in `track.json` |
|---|---|---|---|
| 16 colours (default) | 16 tiles | signs, patterns, flat areas | – |
| 16 colours, dithered | 16 tiles | gradients, soft transitions | `"dither": true` |
| 16 colours, blocks | 16 tiles + 16 palettes | photos in little space | `"block_palettes": true` |
| 16 colours, blocks, dithered | 16 tiles + 16 palettes | the same, even softer | `"block_palettes": true, "dither": true` |
| 256 colours | 32 tiles + palette strip | photos | `"colors": 256` |

- **Dithered:** the build mixes in-between tones as a fine dot pattern (Floyd-Steinberg).
  Gradients then have no steps; from close up you see the dots. Very colourful images
  look grainy.
- **256 colours:** one pixel needs one byte instead of half a byte, so one tile per 64 pixels of width
  and 32 rows. The palettes lie in strips of 8 free tiles side by side
  (32 images per strip). RATMAZE1 has room for about 4 images 256 × 256 with 256 colours, or
  a mix (for example one photo 256 × 128 and three images 256 × 256 with 16 colours). SCALECTR
  has no free strip: only 16 colours there.
- **Build time:** a 256 × 256 image with 256 colours takes a few seconds.

Additional messages:

- "Image x (256 colours, w × h) finds no room; set it to 16 colours or make it smaller."
- "Images: no 8 free tiles side by side for the 256-colour palette; set the images to 16
  colours."
- "colors must be 16 or 256." / "dither must be true or false." (only with a `track.json` edited
  by hand).

Without `colors` and `dither` a track from part 10 builds byte-identically.

### Block palettes (part 12)

With **16 colours, blocks** the image is divided into blocks of 64 × 64 pixels (smaller at the right and
bottom edge); every block gets its own palette with 15 colours. A block only needs
the colours of its area, so photos and colourful gradients look almost like 256 colours but take
only the room of a 16-colour image plus one palette per block (64 palettes fit into one
tile). This also works where 256 colours do not (SCALECTR); DOMESTIC still has no
room for your own images.

- Neighbouring blocks choose their colours with a margin of 8 pixels into the neighbour, so that there are
  no hard steps at the borders; dithering blurs the borders further.
- On the PS1 a face has only one palette. So the build cuts every face with a
  block image (decor, walls, top) into pieces at the block borders; in Blender there is nothing to do. A
  wall piece with a whole 256 × 256 image becomes 16 faces, decor counts double (both sides).
- More faces need more of the track's memory. If it is not enough with 2 MB, the package requires
  8 MB of RAM; if that is not enough either, `pack` stops. In both cases it also says: "Images
  with blocks need many faces; use fewer block images, smaller images or 16 colours without
  blocks."

Additional messages (only with a `track.json` edited by hand): "block_palettes must be true or
false." / "block_palettes works only with 16 colours."

Without `block_palettes` a track from part 10 or 11 builds byte-identically.

## Drivable floors and surface (part 13)

Your own plateaus, ramps, jumps and traps: the figures drive on these faces. Every upward-facing
face of a marked mesh becomes floor.

### In Blender

1. Model a mesh: a plane, a wedge as a ramp, a box as a platform. Put the lower edge
   of a ramp flush on the floor of the track.
2. Select it and press **Mark as drivable** in the panel. It is then called `mm_drive_<name>`.
3. Set in the panel (applies to the whole object; for a different surface use a separate
   object):
   - **Surface:** Normal, Small jump, Medium jump, Large jump or Deadly;
   - **Material:** number in the material table of the track, default 0;
   - **Visible:** 1 = drawn, 0 = invisible (the floor stays drivable anyway);
   - **Section:** appears only when one is set, see "Which section?". The X next to it removes it.
4. As with decor, the look comes from the material of every face: `mm_tex_…`, `mm_color_rrggbb`,
   `mm_lit` or your own image `mm_image_…`.
5. **Build mod**. This also shows the notes from the table below, each as its own warning. The
   status bar shows only the last one, all of them are in the Info editor. **Write to track folder** does
   not show them.

Every object has its own name. If two entries in `track.json` have the same name, Blender numbers them on
import (`ramp`, `ramp.001`) and writes them back that way; none is lost. The same applies when an object `ramp`
exists in Blender next to `mm_drive_ramp`: `mm_drive_ramp` keeps the name. Blender shortens very long names.

### In `track.json`

```json
"drivable": [
  {"name": "ramp", "faces": [
    {"v": [[11000, 9650, -4194], [11000, 10350, -4194], [11700, 10350, -4344], [11700, 9650, -4344]],
     "style": "color:c07030"}]},
  {"name": "plateau", "material": 2, "faces": [
    {"v": [[11700, 9650, -4344], [11700, 10350, -4344], [12400, 10350, -4344], [12400, 9650, -4344]],
     "style": "color:30a050"}]},
  {"name": "leap", "visible": false, "special": "jump", "faces": [
    {"v": [[13300, 9560, -4224], [13300, 10900, -4224], [13600, 10900, -4224], [13600, 9560, -4224]]}]}
]
```

The example belongs to Mice N Easy (RATMAZE1, floor z −4194; smaller z = higher): a ramp onto a
plateau 150 above the floor, and behind it an invisible jump.

| Field | Meaning |
|---|---|
| `name` | Name in the messages; best used only once each |
| `faces` | Faces as for decor: `v` with 3 or 4 corners [x, y, z] in whole numbers, plus `style` and `uv` if wanted. The order of the corners decides which way is up: as in the example; the other way round the face points down. |
| `visible` | `true` (default) or `false` |
| `special` | `normal` (default), `jump`, `jump2`, `jump3` or `deadly` |
| `material` | whole number, default 0 |
| `section` | normally leave it out, see "Which section?" |

Without `drivable` the track stays byte-identical.

### Surface and material

- **Jump:** throws the figure up when it drives over it, the faster the higher; at very low speed it has no
  effect. On RATMAZE1 at almost full speed the figure flew about 100 (small), 210 (medium) and
  350 (large) high.
- **Deadly:** the figure is eliminated on touching it and starts again shortly after. Do **not put deadly
  faces on start or respawn points**; the build does not check this.
- **Material** is an entry of the track's table (3 to 25 entries depending on the track). Among other things
  it sets the top speed. "Material 0" means **entry 0 of this table**, not "like the floor
  underneath". The build refuses a number that is too large and names the allowed ones. Most entries do not
  change the speed (on RATMAZE1 none). These slow you down (calculated from the data on the disc, not driven):

  | Top speed about | Track and material |
  |---|---|
  | 5 % | HANDHURD 17, RAMPSTEP 13, ROLLERCO 14, SK8BOARD 1, TRAIN1 10, WARGAME 13 |
  | 44 % | GREENHOU 12, WEBWARS 2 |
  | 75 % | RESTAURA 4, SCAFFOLD 11, STUDENT 22, TRAIN2 14, WARGAME 9 |
  | 83 % | CROQUET 5, JAP 1 |

- New materials do not work yet, and neither do springs: they have no effect when driving.

### Rules

- **What becomes floor:** faces that point up and are at most 60° steep. All others (sides and
  underside of a box) are only drawn, not driven on.
- **Size:** visible faces have at most 1024 units per edge. **At most about 700 is
  recommended:** larger ones can hide the legs of the figure in the far corner. Subdivide larger faces in
  Blender.
- **Steps:** the figure drives up steps of up to 75 units, from 90 the edge acts as a wall (not checked in between).
- **No bridges:** every floor is a block down to the ground, nobody can drive through underneath.
  Two drivable faces must not lie on top of each other in top view; they may touch at edges and
  corners.
- **Below the floor of the track** a face has no effect, and the build says nothing about it. Exactly at
  floor height it works; this way a piece of floor can be made deadly (proven on horizontal floor planes).
- **High floors** are allowed; the build adapts the height limit of the track itself (driven at 3000 above the
  ground).
- **The computer drivers do not know the floors:** they follow their racing line and get stuck on edges that
  act as a wall.
- Obstacles and the start grid cannot be put on your own floors. Extras of the track stay at their
  old height and can be stuck inside a floor.

### Care with large and long floors

The game remembers at which point of the racing line a figure is. If the drive over a floor does not match
that, it can **count it as a shortcut: the figure is then eliminated**, on the face or when
landing behind it. The build avoids this as well as it can and warns in some cases. **Rarely it happens
anyway, often without a note.**

Calculated on straight paths, not driven:

| Face | Paths | Eliminated on the face | afterwards |
|---|---|---|---|
| 400 × 400 | 1070 | 1 | 3 |
| 1400 × 1400 (only possible invisible) | 813 | 5 | 22 |

What helps:

- keep single faces small, split long floors into several faces;
- always test-drive long floors yourself, including the stretch behind them;
- if the figure is eliminated for no reason: move the face, split it further or set `section` by hand.

The note about deadly ground next to a face has gaps too: it can miss narrow deadly
strips.

**Changed racing line:** the choice of the section and the note about the shortcut use the racing line of the
original track, not a rerouted one ("Route racing line around obstacles" or by hand). Your own floors together
with a rerouted racing line have not been driven: test-drive especially thoroughly there.

### Which section?

A track consists of parts, the sections, which often overlap. Every floor belongs to one of them,
and the game reads from it whether the figure has hold, whether the ground is deadly and where on the lap it
is. **Normally you give nothing.** The build chooses for every face itself:

1. Only sections come into question where the figure has hold everywhere on the face and whose ground is not
   deadly there. If there is none, it stops with a message.
2. Of those it prefers one that belongs to the same point of the racing line as the real floor underneath.
3. If several are equally good after that, the one whose floor grid is nearest below the face wins.

By hand it works with `"section": N` in the entry; it applies to all its faces. The build checks
this choice too, but never replaces it. The numbers are in the names of the floor planes: `mm_floor_s4_o0` belongs
to section 4. Blender keeps the entry: it is on the object as the property `mm_section` and in the panel as
**Section**. There you can change it, and remove it with the X. You can set it anew in `track.json` before the
import or in Blender under Object Properties → Custom Properties (name `mm_section`, whole number).

### Messages

Every message starts with "Drivable <name>:", for single faces "Drivable <name>, face <n>:".
Numbers and names are examples.

**Errors** (the build stops):

| Message | Cause | Remedy |
|---|---|---|
| "no face is drivable (flatter than 60° and facing up)" | All faces are too steep or point down. | Build it flatter; flip the faces in Blender (normals up). |
| "covers itself (bridges are not possible yet)." | Two faces of the object lie on top of each other in top view. Also with concave polygons with more than 4 corners, such as an L. | Separate the faces; split polygons with many corners into triangles or quads in Blender. |
| "covers Drivable plateau (bridges are not possible yet)." | Two objects lie on top of each other. | Move or shorten one of them. |
| "the edges cross." | The corners of a quad are in the wrong order. | Give the corners in order around the face. |
| "the track's ground is deadly here (section 0); move the face." | In every section that could carry the face, the ground under it is deadly. A normal face or a jump would take that over. | Move the face. |
| "… move the face or give another section." | Only the section chosen by hand is deadly there. | Leave `section` out or change it. |
| "no section carries the whole face (the figure would have no hold); split the face or move it." | On a part of the face the figure could not accelerate. | Split or move the face. |
| "section 0 has no floor grid here (the figure would have no hold); give another section or move the face." | The same for a section given by hand. | Leave `section` out or change it. |
| "sticks out over section 1; split the face or give a section." | The face reaches too far over the edge of the section or lies too deep below it; the figure would fall through. | Split the face. |
| "sticks out over section 1; split the face, give another section or leave it out." | The same for a section given by hand. | Split the face; leave `section` out or change it. |
| "lies outside the track." | There is no section at the centre of the face. | Move the face onto the track. |
| "section 99 does not exist or has no polygons." | Wrong number for `section`. | Leave `section` out or change it. |
| "section 1 would have 1036 objects (limit 1000)." | Too many faces in one section; obstacles and original walls count too. | Fewer but larger faces. |
| "material 9 does not exist (the track has 0 to 2)." | The number is not in the table. | Take one of those named. |
| "material must be a whole number (1.5)." | Wrong value in `track.json`. | Enter a whole number. |
| "special must be normal, jump, jump2, jump3 or deadly." | Typing error, also with capital letters. | Enter one of the names. |
| "visible must be true or false ('yes')." | Wrong value in `track.json`. | `true` or `false` without quotation marks. |
| "section must be a whole number ('1')." | Wrong value in `track.json`. | A number without quotation marks, or leave it out. |
| "v must have 3 or 4 corners [x, y, z] with whole numbers." | Corner incomplete, decimal number or value outside −32768..32767. | Correct the corners. |
| "field faces (list of faces) is missing." / "drivable must be a list." | Wrong structure in `track.json`. | Structure as in the example. |
| "Drivable: the track has no invisible triangle as a template." | The track lacks the template for new floors. | Your own floors do not work on this track. |
| "Drivable: section 1: polygon at 0x… lies too far behind the polygon base (index over 0xFFFF)" | The section has too many polygons. | Fewer faces, decor or visible obstacles there. |

For visible faces, once the floor is right, the messages about the look are added, as for decor. The
most frequent one: "edge 1500 units long (limit 1024); subdivide the face in Blender."
Blender already reports wrong values for `special`, `material` and `section` on import.

**Notes** (the build runs through):

| Message | Cause | Remedy |
|---|---|---|
| "the edge at (12050, 9650) is 150 above the floor and acts as a wall." | A free edge lies more than 75 above the floor plane. Only the first one per entry is named. It is measured to the horizontal **floor plane**, not to floors made of polygons: on tracks with such floors the number is often far too large, and without a floor plane the note is missing altogether. | Normal at the sides of a plateau. Where you should drive up: put a ramp flush against it. |
| "the ground beside the face is deadly; the figure can be eliminated when driving off it." | Up to 400 units beside the face the floor of the track is deadly or missing. | Test-drive; move the face if the figure is supposed to drive off there. Next to track edges the note is normal, also for the example above. |
| "the game can count driving over this face as a shortcut, and the figure is then eliminated; move the face or split it." | The floor names another part of the racing line than the real floor underneath. | Take it seriously: in the test the figure really was eliminated. Move or split the face. |
| "… move the face, split it or give another section." | The same, but the section chosen by hand is to blame. | Leave `section` out or change it. |
| "face 1 is only partly drivable (a part is steeper than 60°)." | A bent quad is split into two triangles, one of which is too steep. | Move the corners so that the face becomes flatter or level. |

### State of part 13

Driven in the game (proven): ramps, plateaus up to a height of 3000, all three jumps, deadly faces and material
on RATMAZE1, a ramp on BARBEQUE, plus single floors on 14 more tracks, among them 2800 long ones
through curves (FROZENPO, TURBOTUR). Vs in netplay with two players on RATMAZE1 and GREENHOU: no desync.

Not driven: netplay with more than two players and your own floors, your own floors with a rerouted racing line, the
remaining tracks. Details:
`NOTES.md`, "Track editor part 13: evidence".

## Larger tracks (part 3a)

`pack` also accepts a `.GT` that is larger than the original, for example from another
tool. The editor itself creates such files only from a later part on.

- **Limit:** only the data block may grow; the VRAM and sound parts may not. How much is listed per
  track in `tools/mmtrack/limits.py`: measured free memory in the worst mode
  (netplay with 8 players), minus what the heaviest choice of figures needs in addition,
  and 16 KB of reserve. Bunk Bed Burnout (SCALECTR), Hoops-A-Daisy (CROQUET) and Straight N Marrow
  (GREENHOU) may not grow at all, because the original already does not leave the reserve free;
  19 tracks have less than 32 KB. Plenty of room have, for example, Mice N Easy (RATMAZE1, 278 860)
  and the bonus tracks (over 270 000).
  Above that `pack` stops with a message that names the excess, the original and the limit.
- **Game build:** a larger track is loaded through the plugin `mmr_tracks`, which is built
  into the game. So you need a game build from this state on. In netplay
  every player needs it, plus the same package; peers that differ are refused.
- Up to the original size the package stays a disc overlay as in part 2.
- If an overlay package (original size) and a plugin package (larger) are turned on
  for the same track, the plugin wins. There is no warning for that; turn on only one.

## Even larger tracks with 8 MB of RAM (part 3b)

If the data block grows beyond the limit above, `pack` builds a package that requires 8 MB of RAM
and says so with a note.

- **Second limit:** 6 291 456 bytes more than the 2 MB limit (heap and stack move up by exactly
  that much). With it Bunk Bed Burnout, Hoops-A-Daisy and Straight N Marrow may also
  grow by a good 6 MB. Above that `pack` stops; the message says "with 8 MB of RAM".
- **What happens:** the package requires the package `mmr.ram8` that comes with the game (hidden), and that
  turns on the 8 MB expansion of the framework. You do not have to turn anything on by hand.
  Without such a package the game stays at 2 MB.
- **Netplay:** all players need the same package; anyone who has another one (such as the 2 MB version
  of the same track) or none is refused. Save states fit only the
  same RAM setting.
- **Game build:** from this state on (plugin `mmr_ram8`, built into the game).

## Limits (part 2)

The build checks the following and reports it in plain words:

- Coordinates outside -32768..32767.
- Adding or removing polygons or lists.
- Moving a list into a grid cell that already holds another one. Example: the
  end wall of Mice N Easy can be moved inwards by 350, but not by 400.
- A wall footprint that is no longer convex or changes its winding.
- Footprints of large edge trees (BSP): they may only be moved together by the same
  vector.
- Textures:
  - a wrong image size is an error;
  - foreign colours are set to the nearest palette colour;
  - texels that another texture with another palette also uses must not change;
  - palettes stay unchanged.
- A wall box that the move would push out of -32768..32767.
- A floor that is moved so far that a wall of its section no longer works.
  The wall works from 1960 above to 245 below its box. If you raise the wall footprints
  too, the box moves along.
- Swapping the material or texture of a face. Changing UVs works; they then point to other
  texels of the same texture, the image itself stays unchanged.
- Racing lines with a branch (NURSERY, RATMAZE2): points can only be moved, not
  added or deleted; the automatic routing does not work there.
- In the editor a track becomes larger than the original through obstacles, decor, your own images and
  drivable floors; `pack` checks the limit.

Not possible yet:

- bridges and overhangs: drivable floors (part 13) always reach down to the ground;
- springs: their trigger is not understood;
- new materials (grip, sound); you can choose among the entries of the track;
- another surface for the original floors (way out: put a drivable face on top).

Evidence and open questions: `NOTES.md`, section "Track editor – evidence".
