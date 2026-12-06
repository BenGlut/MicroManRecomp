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

/* ---- Batch 2 ---------------------------------------------------------------------- */

/* The MIPS fixed-point step used by the vector helpers: mult (signed 32 x 32 -> hi:lo),
 * then (hi << 20) | (lo >> 12), i.e. bits 12..43 of the product. */
static uint32_t fx12(uint32_t a, uint32_t b)
{
    uint64_t p = (uint64_t)((int64_t)(int32_t)a * (int64_t)(int32_t)b);
    uint32_t hi = (uint32_t)(p >> 32), lo = (uint32_t)p;
    return (hi << 20) | (lo >> 12);
}

/* 0x80019CDC FixDiv: lui t0,0x100 ; div t0,a1 ; mflo t1 ; mult a0,t1 ; the result is
 * fx12(a0, 0x01000000 / a1). Division by zero leaves hi/lo to the hardware: decline. */
int mmr_fix_div(uint32_t a, uint32_t b, uint32_t* out)
{
    if (b == 0)
        return 0;
    *out = fx12(a, (uint32_t)((int32_t)0x01000000 / (int32_t)b));
    return 1;
}

/* 0x8001A60C VecScale: loads the three components first (so out may alias in), then
 * mult / mfhi / mflo / sll 20 / srl 12 / or per component and sw out[i]; v0 = a2. */
uint32_t mmr_vec_scale(const MmrGuest* g, uint32_t out, uint32_t in, uint32_t s)
{
    uint32_t x = g->read_word(in), y = g->read_word(in + 4u), z = g->read_word(in + 8u);
    g->write_word(out, fx12(x, s));
    g->write_word(out + 4u, fx12(y, s));
    g->write_word(out + 8u, fx12(z, s));
    return s;                                         /* addu v0,a2,zero */
}

/* 0x8001A684 VecDiv: lui t0,0x100 ; div t0,a2 ; mflo a2 ; then jumps into VecScale
 * (0x8001A614) with a2 = the quotient, so v0 = the quotient. */
int mmr_vec_div(const MmrGuest* g, uint32_t out, uint32_t in, uint32_t d, uint32_t* quotient)
{
    uint32_t q;
    if (d == 0)
        return 0;
    q = (uint32_t)((int32_t)0x01000000 / (int32_t)d);
    mmr_vec_scale(g, out, in, q);
    *quotient = q;
    return 1;
}

/* 0x8001A6A0 VecDot: three fx12 products added with addu (wraps). */
uint32_t mmr_vec_dot(const MmrGuest* g, uint32_t a, uint32_t b)
{
    uint32_t t0 = fx12(g->read_word(a), g->read_word(b));
    uint32_t t1 = fx12(g->read_word(a + 4u), g->read_word(b + 4u));
    uint32_t t2 = fx12(g->read_word(a + 8u), g->read_word(b + 8u));
    return t0 + t1 + t2;
}

/* 0x8001A520 VecCross: all six components are loaded before the first store (out may alias
 * a or b). out[0] = ay*bz - az*by ; out[1] = az*bx - ax*bz ; out[2] = ax*by - ay*bx, each
 * product through fx12 and the differences with subu. */
void mmr_vec_cross(const MmrGuest* g, uint32_t out, uint32_t a, uint32_t b)
{
    uint32_t ax = g->read_word(a), ay = g->read_word(a + 4u), az = g->read_word(a + 8u);
    uint32_t bx = g->read_word(b), by = g->read_word(b + 4u), bz = g->read_word(b + 8u);
    g->write_word(out, fx12(ay, bz) - fx12(az, by));
    g->write_word(out + 4u, fx12(az, bx) - fx12(ax, bz));
    g->write_word(out + 8u, fx12(ax, by) - fx12(ay, bx));
}

/* 0x8002FB10 FeatureOn. a3 = ((words[0x394] & words[0x398] & (1 << n)) != 0) is the plain
 * answer (0x8002FB1C-0x8002FB34). For n != 5 that is the result (0x8002FB3C). Feature 5
 * (0x8002FB44-0x8002FC1C) first returns 0 when (state+4 >> 6) & 7 is 3 or 4, then computes
 * an index (state+4 & 0x3F, optionally remapped through the table 0x80067FB8 when
 * state+0xC bit 1 is set and mode < 4), minus 1, and uses it in the 31-entry jump table
 * at 0x80063C24: target 0x8002FB68 returns 0, target 0x8002FC18 (and any index >= 31)
 * returns a3. */
int mmr_feature_on(const MmrGuest* g, uint32_t n, uint32_t* out)
{
    uint32_t a3 = ((g->read_word(MMR_STATE_BASE + 0x394u) & g->read_word(MMR_STATE_BASE + 0x398u)
                    & (1u << (n & 31u))) != 0u) ? 1u : 0u;
    uint32_t w4, mode, a0, idx, target;
    if (n != 5u) {
        *out = a3;
        return 1;
    }
    w4 = g->read_word(MMR_STATE_BASE + 4u);
    mode = (w4 >> 6) & 7u;                            /* srl 6 ; andi 7 */
    if (mode >= 3u && mode < 5u) {                    /* slti 5 / slti 3 */
        *out = 0;
        return 1;
    }
    a0 = w4 & 0x3Fu;                                  /* andi a0,v1,0x3F */
    if (a0 >= 41u)
        idx = 11u;                                    /* addiu v1,zero,12 ; addiu v1,v1,-1 */
    else if (((g->read_word(MMR_STATE_BASE + 0xCu) >> 1) & 1u) && mode < 4u)
        idx = g->read_word(MMR_FEATURE_CAP_TABLE + 4u * a0) - 1u;
    else
        idx = a0 - 1u;
    if (idx >= 31u) {                                 /* sltiu v0,v1,31 */
        *out = a3;
        return 1;
    }
    target = g->read_word(MMR_FEATURE_JUMP_TABLE + 4u * idx);
    if (target == 0x8002FB68u)
        *out = 0;                                     /* return 0 */
    else if (target == 0x8002FC18u)
        *out = a3;                                    /* return a3 */
    else
        return 0;                                     /* a case the original code has not */
    return 1;
}

/* 0x8002E500 PadAction: offset = action + 21 * player (mod 2^32); current byte at
 * 0x800763C8 + offset, previous at 0x80076308 + offset; lbu, sll 24 / sra 24. */
uint32_t mmr_pad_action(const MmrGuest* g, uint32_t player, uint32_t action, uint32_t edge)
{
    uint32_t off = action + player * 21u;
    uint8_t cur = g->read_byte(MMR_PAD_NOW + off);
    uint8_t prev = g->read_byte(MMR_PAD_PREV + off);
    if ((edge & 0xFFu) != 0u && cur == prev)
        return 0;                                     /* beq on the shifted bytes */
    return (uint32_t)(int32_t)(int8_t)cur;
}

/* 0x800294C4 NodeGet: base = [0x80065350] (0 -> 0), count = [0x80065354], sltu a0,count,
 * result base + i * 20 (sll 2 ; addu ; sll 2). */
uint32_t mmr_node_get(const MmrGuest* g, uint32_t i)
{
    uint32_t base = g->read_word(MMR_LINE_NODES);
    if (base == 0u || !(i < g->read_word(MMR_LINE_NODES + 4u)))
        return 0;
    return base + i * 20u;
}

/* 0x8002A678 MaterialGet: base = [0x800655A0]; 0 when unset, else base + (i << 4). */
uint32_t mmr_material_get(const MmrGuest* g, uint32_t i)
{
    uint32_t base = g->read_word(MMR_MATERIALS_PTR);
    return base == 0u ? 0u : base + (i << 4);
}

/* 0x80039204 RacerSetMoveMode: lbu old,872(a0) ; sb a1,872(a0) ; sb old,873(a0) ;
 * if (a1 & 0xFF) == 1: sw 4096,308(a0). The delay slot leaves v0 = 4096 in both cases. */
uint32_t mmr_racer_set_move_mode(const MmrGuest* g, uint32_t racer, uint32_t mode)
{
    uint8_t old = g->read_byte(racer + 0x368u);
    g->write_byte(racer + 0x368u, (uint8_t)mode);
    g->write_byte(racer + 0x369u, old);
    if ((mode & 0xFFu) == 1u)
        g->write_word(racer + 0x134u, 4096u);
    return 4096u;
}

/* GAME.BIN 0x80093DD0: lhu v0,30(a0) ; andi v0,v0,0x3F */
uint32_t mmr_poly_trigger(const MmrGuest* g, uint32_t poly)
{
    return g->read_half(poly + 0x1Eu) & 0x3Fu;
}

/* GAME.BIN 0x80093DDC: lhu v0,30(a0) ; srl v0,v0,6 ; andi v0,v0,0x3F */
uint32_t mmr_poly_material(const MmrGuest* g, uint32_t poly)
{
    return (g->read_half(poly + 0x1Eu) >> 6) & 0x3Fu;
}
