/* See mmr_decomp_core.h. Each function names the original it reproduces and keeps its
 * exact edge cases (masking, out-of-range results). */
#include "mmr_decomp_core.h"

int mmr_pattern_byte(const MmrGuest* g, uint32_t table, uint32_t pattern, uint32_t sub,
                     uint32_t* out)
{
    uint32_t base = g->read_word(table);              /* lw a2, pointer */
    if (base == 0)
        return 0;                                     /* original: break, then 0 */
    pattern &= 0xFFFFu;                               /* andi a0, a0, 0xFFFF */
    if (pattern >= g->read_half(table + 4u)) {        /* sltu against the u16 count */
        *out = 0;
        return 1;
    }
    *out = g->read_byte(base + (pattern << 6) + (sub & 0xFFu));
    return 1;
}
