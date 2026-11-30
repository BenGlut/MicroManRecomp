/* Hand-decompiled Micro Maniacs (PAL, SLES-01921) functions: pure C, no runtime
 * dependency, so the same code runs in the game (mmr_decomp.c) and in offline tests
 * (tools/tests/test_decomp.py builds it as a shared library).
 * Formats: docs/agent/formats/floor-grid.md. */
#ifndef MMR_DECOMP_CORE_H
#define MMR_DECOMP_CORE_H

#include <stdint.h>

typedef struct {
    uint32_t (*read_word)(uint32_t address);
    uint16_t (*read_half)(uint32_t address);
    uint8_t (*read_byte)(uint32_t address);
} MmrGuest;

/* Registered 64-byte pattern tables of the floor grid: {pointer, u16 count}. */
#define MMR_TRIGGER_TABLE  0x80065338u  /* chunk 20, read by 0x80029330 */
#define MMR_MATERIAL_TABLE 0x80065340u  /* chunk 21, read by 0x800293AC */

/* 0x80029330 / 0x800293AC: byte `sub` (an 8x8 sub-cell) of pattern `pattern` of the
 * table registered at `table`. Returns 0 (decline: let the original run, which hits a
 * `break`) when no table is registered; otherwise 1 with *out = the byte, or 0 when the
 * pattern index is out of range. */
int mmr_pattern_byte(const MmrGuest* g, uint32_t table, uint32_t pattern, uint32_t sub,
                     uint32_t* out);

#endif
