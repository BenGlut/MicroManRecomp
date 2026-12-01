# Racer structure (GAME.BIN; one per racer, pointer passed in s0/s1/s3 to the race code)

Fields seen so far (offset: type, meaning, where it was read). "(?)" = read from one code
site, meaning not confirmed. Grow this table first: most
race functions take a racer.

| Offset | Type | Meaning | Source |
|---|---|---|---|
| +0x6C | u32 | current block pointer for collision (copy) (?) | 0x800893EC |
| +0x7C..+0x84 | 3 x s32 | position used by the collision response (?) | 0x800893D8 |
| +0x94 | u32 | flags (bit 2 tested before volume tests) (?) | 0x80087B00 |
| +0x124 (+124 dec) | vector | contact normal from `ContactNormal` | 0x80087444 |
| +0x17C | u32 | pointer used with `CameraZoneGet` setup (object/model?) (?) | 0x800A328C |
| +0x184..+0x18C | 3 x s32 | position (>> 5 gives the camera target) (?) | 0x800941D8 |
| +0x1D4..+0x1E4 | words | copies of previous positions/states (?) | 0x80094198 |
| +0x1F0 | u32 | floor block (chunk 0 block pointer) | `RacerFloorUpdate` |
| +0x1F4, +0x1FC, +0x210 | u32 | other contact objects (moving props?) (?) | 0x80093574 |
| +0x2E0 | u32 | floor cell pointer | `RacerFloorUpdate` |
| +0x31C | u32 | state flags (bit 3: on a floor grid, bit 4: skip surface, 0x8000: falling) | 0x80093518, 0x8008FBF8 |
| +0x320 | u32 | more flags (0x800 set by item code) (?) | 0x800B52B8 |
| +0x336 | u16 | player/slot index (bit selects in a 16-bit mask) (?) | 0x80093A04 |
| +0x36A | u8 | floor sub-cell (0-63) | `RacerFloorUpdate` |
| +0x36E, +0x36F | u8 | counters used around trigger 31 (?) | 0x8008E4B4 |
| +0x374 | u8 | trigger code under the racer (0-63) | `RacerSurfaceUpdate` |
| +0x375 | u8 | material index under the racer (chunk 14) | `RacerSurfaceUpdate` |
| +0x376 | u8 | material of another contact (?) | 0x80093634 |
| +0x382 | u16 | floor cell byte 5 (some states) | 0x80093FD4 |
| +0x3B4 | u32 | state for a 14-way switch (racer mode?) (?) | 0x80093B08 |

Next: find where racers are allocated (size) and the per-frame update that calls
`RacerFloorUpdate`, then fill speed, heading, input, lap and position fields.
