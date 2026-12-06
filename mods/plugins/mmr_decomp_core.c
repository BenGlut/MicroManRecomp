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

/* ---- Batch 3 ---------------------------------------------------------------------- */

/* 0x80039260 RacerPartNode. model = [racer+0x2E4]; count = [model+0x38] >> 26 (logical).
 * Pass 1 (0x80039280-0x800392A8): walk `count` 8-byte entries of the list at [[model+12]+4]
 * and remember the index (t0, -1 = none) of the first one whose byte +6 equals the id
 * (compared as a full 32-bit register). None: return 0 (0x800392B8). Pass 2
 * (0x800392C8-0x80039304): start at a0 = [[model+4]+8] with v1 = count - 1 and follow the
 * +12 links, v1 counting down, until v1 equals the index (return that node); v1 < 0 first:
 * return 0. */
uint32_t mmr_racer_part_node(const MmrGuest* g, uint32_t racer, uint32_t id)
{
    uint32_t model = g->read_word(racer + 0x2E4u);
    uint32_t count = g->read_word(model + 0x38u) >> 26;
    int32_t found = -1, v1, i;
    uint32_t node;
    if (count != 0u) {
        uint32_t entry = g->read_word(g->read_word(model + 12u) + 4u);
        for (i = 0; (uint32_t)i < count; ++i, entry += 8u) {
            if ((uint32_t)g->read_byte(entry + 6u) == id) {   /* beq v0,a1 */
                found = i;
                break;
            }
        }
    }
    if (found == -1)
        return 0;
    model = g->read_word(racer + 0x2E4u);                     /* lw v1,740(a0) again */
    count = g->read_word(model + 0x38u) >> 26;
    node = g->read_word(g->read_word(model + 4u) + 8u);
    v1 = (int32_t)count - 1;
    if (v1 == found)
        return node;
    for (;;) {
        node = g->read_word(node + 12u);
        --v1;
        if (v1 < 0)
            return 0;                                         /* bltz v1 -> jr ra, v0 = 0 */
        if (v1 == found)
            return node;
    }
}

/* 0x80038EE0 RacerAtRank. n = ([0x80065A10] >> 9) & 0xF; result starts as the first racer
 * pointer [0x800682C8]; walks the n pointers of the table (4 bytes each) and takes the first
 * whose byte +0x258 equals the rank (full register compare). n = 0: the first pointer. */
uint32_t mmr_racer_at_rank(const MmrGuest* g, uint32_t rank)
{
    uint32_t first = g->read_word(MMR_RACER_TABLE);
    uint32_t n = (g->read_word(MMR_RACE_FLAGS) >> 9) & 0xFu;
    uint32_t i;
    for (i = 0; i < n; ++i) {
        uint32_t racer = g->read_word(MMR_RACER_TABLE + 4u * i);
        if ((uint32_t)g->read_byte(racer + 0x258u) == rank)
            return racer;
    }
    return first;
}

/* 0x80039040 RacerRootMatrix: lw v0,740(a0) ; lw v0,4(v0) ; addiu v0,v0,16. */
uint32_t mmr_racer_root_matrix(const MmrGuest* g, uint32_t racer)
{
    return g->read_word(g->read_word(racer + 0x2E4u) + 4u) + 16u;
}

/* 0x8003976C RacerHeadingToNode: v1 = [a0+0x30C] ; v0 = lhu 0x13E(a0) ; sh v0,0x58(v1). */
uint32_t mmr_racer_heading_to_node(const MmrGuest* g, uint32_t racer)
{
    uint32_t node = g->read_word(racer + 0x30Cu);
    uint16_t heading = g->read_half(racer + 0x13Eu);
    g->write_half(node + 0x58u, heading);
    return heading;
}

/* 0x8002E6A8 PadIsConnected: lw [0x80076540] ; srlv by a0 (low 5 bits) ; andi 1. */
uint32_t mmr_pad_is_connected(const MmrGuest* g, uint32_t slot)
{
    return (g->read_word(MMR_PAD_CONNECTED_MASK) >> (slot & 31u)) & 1u;
}

/* 0x8002E720 PadPortType: lhu 2(0x800764E8 + (a0 << 2)). */
uint32_t mmr_pad_port_type(const MmrGuest* g, uint32_t port)
{
    return g->read_half(MMR_PAD_PORT_RECORDS + (port << 2) + 2u);
}

/* 0x8002E73C PlayerPort: a0 = (s16) a0 (sll 16 ; sra 16) ; lbu 0x80076488(a0). */
uint32_t mmr_player_port(const MmrGuest* g, uint32_t player)
{
    return g->read_byte(MMR_PLAYER_PORT_TABLE + (uint32_t)(int32_t)(int16_t)player);
}

/* 0x8002E8F4 PadConfig: lbu 0x80076488(a0) (no sign extension) ; lhu 2(0x800764E8 + (v0 << 2)). */
uint32_t mmr_pad_config(const MmrGuest* g, uint32_t player)
{
    uint32_t port = g->read_byte(MMR_PLAYER_PORT_TABLE + player);
    return g->read_half(MMR_PAD_PORT_RECORDS + (port << 2) + 2u);
}

/* The state machine context: [ctx+4] = 12-byte entries per slot, [ctx+0xC] = 16-byte state
 * records. entry(slot) = [ [ctx+4] + 12 * slot ]. */
static uint32_t state_entry(const MmrGuest* g, uint32_t ctx, uint32_t slot)
{
    return g->read_word(g->read_word(ctx + 4u) + slot * 12u);
}

/* 0x80053360 StateGet: srl 7 ; andi 0x7F. */
uint32_t mmr_state_get(const MmrGuest* g, uint32_t ctx, uint32_t slot)
{
    return (state_entry(g, ctx, slot) >> 7) & 0x7Fu;
}

/* 0x80053388 StatePending: priority = (e >> 21) & 7; 0 -> 255 (0x800533BC), else (e >> 14) & 0x7F. */
uint32_t mmr_state_pending(const MmrGuest* g, uint32_t ctx, uint32_t slot)
{
    uint32_t e = state_entry(g, ctx, slot);
    if (((e >> 21) & 7u) == 0u)
        return 255u;
    return (e >> 14) & 0x7Fu;
}

/* 0x800533C4 StateInfoFlags: lbu 3([ctx+12] + (a1 << 4)). */
uint32_t mmr_state_info_flags(const MmrGuest* g, uint32_t ctx, uint32_t state)
{
    return g->read_byte(g->read_word(ctx + 12u) + (state << 4) + 3u);
}

/* 0x800533DC StateFlagsOfSlot: lbu 3([ctx+12] + ((e >> 3) & 0x7F0)), i.e. 16 * StateGet. */
uint32_t mmr_state_flags_of_slot(const MmrGuest* g, uint32_t ctx, uint32_t slot)
{
    uint32_t e = state_entry(g, ctx, slot);   /* the original reads [ctx+4] part first, then [ctx+12] */
    return g->read_byte(g->read_word(ctx + 12u) + ((e >> 3) & 0x7F0u) + 3u);
}

/* 0x80053540 StateJustEntered: slot = ([ctx] >> 12) & 0xFFF ; entry as above ; slti v0,0 (bit 31). */
uint32_t mmr_state_just_entered(const MmrGuest* g, uint32_t ctx)
{
    uint32_t slot = (g->read_word(ctx) >> 12) & 0xFFFu;
    return (int32_t)state_entry(g, ctx, slot) < 0 ? 1u : 0u;
}

/* 0x8001A960 MatrixIdentity: sh 4096 at +0, +8, +16 ; sh 0 at +2,+4,+6,+10,+12,+14 ; sw 0 at +20,+24,+28. */
uint32_t mmr_matrix_identity(const MmrGuest* g, uint32_t m)
{
    g->write_half(m, 4096u);
    g->write_half(m + 2u, 0);
    g->write_half(m + 4u, 0);
    g->write_half(m + 6u, 0);
    g->write_half(m + 8u, 4096u);
    g->write_half(m + 10u, 0);
    g->write_half(m + 12u, 0);
    g->write_half(m + 14u, 0);
    g->write_half(m + 16u, 4096u);
    g->write_word(m + 20u, 0);
    g->write_word(m + 24u, 0);
    g->write_word(m + 28u, 0);
    return m;
}

/* 0x80026840 InstanceSetPosition: v0 = a0 ; a0 = [v0+4] ; sh a1,24(v0) ; sh a2,26(v0) ;
 * sh a3,28(v0) ; v1 = lhu 82(a0) (read after the stores) & 0xFFFE ; sh v1,82(a0). */
uint32_t mmr_instance_set_position(const MmrGuest* g, uint32_t inst, uint32_t x, uint32_t y, uint32_t z)
{
    uint32_t root = g->read_word(inst + 4u);
    uint16_t flags;
    g->write_half(inst + 24u, (uint16_t)x);
    g->write_half(inst + 26u, (uint16_t)y);
    g->write_half(inst + 28u, (uint16_t)z);
    flags = g->read_half(root + 82u);
    g->write_half(root + 82u, (uint16_t)(flags & 0xFFFEu));
    return inst;
}

/* 0x8003356C RacerAddExternalPush: three load / add / store steps in order (the vector may
 * overlap the racer record); v0 is the last sum. */
uint32_t mmr_racer_add_external_push(const MmrGuest* g, uint32_t racer, uint32_t vec)
{
    uint32_t v;
    v = g->read_word(racer + 0x3C8u) + g->read_word(vec);
    g->write_word(racer + 0x3C8u, v);
    v = g->read_word(racer + 0x3CCu) + g->read_word(vec + 4u);
    g->write_word(racer + 0x3CCu, v);
    v = g->read_word(racer + 0x3D0u) + g->read_word(vec + 8u);
    g->write_word(racer + 0x3D0u, v);
    return v;
}

/* ---- Batch 4: race code (GAME.BIN) -------------------------------------------------- */

/* GAME.BIN 0x80093FD4 RacerCellSpeedHint: a1 = [a0+0x2E0] ; v1 = 0 ; when a1 != 0 and bit 3 of
 * [a0+0x31C]: v1 = lbu 5(a1) ; sh v1,0x382(a0) ; v0 = v1. */
uint32_t mmr_racer_cell_speed_hint(const MmrGuest* g, uint32_t racer)
{
    uint32_t cell = g->read_word(racer + 0x2E0u);
    uint32_t hint = 0;
    if (cell != 0u && ((g->read_word(racer + 0x31Cu) >> 3) & 1u))
        hint = g->read_byte(cell + 5u);
    g->write_half(racer + 0x382u, (uint16_t)hint);
    return hint;
}

/* GAME.BIN 0x8009449C ObjectPositionGet: three times lw a1+0x24 ; lh 0x18/0x1A/0x1C ; sw out[0..2].
 * The instance pointer is read again before each load (out may overlap the object); v0 = last lh. */
uint32_t mmr_object_position_get(const MmrGuest* g, uint32_t obj, uint32_t out)
{
    uint32_t v;
    v = (uint32_t)(int32_t)(int16_t)g->read_half(g->read_word(obj + 0x24u) + 0x18u);
    g->write_word(out, v);
    v = (uint32_t)(int32_t)(int16_t)g->read_half(g->read_word(obj + 0x24u) + 0x1Au);
    g->write_word(out + 4u, v);
    v = (uint32_t)(int32_t)(int16_t)g->read_half(g->read_word(obj + 0x24u) + 0x1Cu);
    g->write_word(out + 8u, v);
    return v;
}

/* GAME.BIN 0x80094594 TriggerFallReason: (a0 - 51) < 2 (unsigned) -> 5 ; (a0 - 53) < 2 -> 6 ;
 * a0 == 11 or 63 -> 1 ; a0 == 15 -> 12 ; else 0. */
uint32_t mmr_trigger_fall_reason(uint32_t code)
{
    if (code - 51u < 2u)
        return 5u;
    if (code - 53u < 2u)
        return 6u;
    if (code == 11u || code == 63u)
        return 1u;
    if (code == 15u)
        return 12u;
    return 0u;
}

/* GAME.BIN 0x800A2EE8 BestLapCompare: v1 = table[lbu a0], v0 = table[lbu a1] (table 0x800682C8),
 * result = [v1+0x240] - [v0+0x240] (subu). */
uint32_t mmr_best_lap_compare(const MmrGuest* g, uint32_t a, uint32_t b)
{
    uint32_t ra = g->read_byte(a), rb = g->read_byte(b);
    uint32_t pa = g->read_word(MMR_RACER_TABLE + 4u * ra);
    uint32_t pb = g->read_word(MMR_RACER_TABLE + 4u * rb);
    return g->read_word(pa + 0x240u) - g->read_word(pb + 0x240u);
}

/* GAME.BIN 0x800AB85C AngleMidpoint. a, b as s16. Pass 1 (0x800AB874-0x800AB8A4): when
 * a + 2048 < b, b -= 4096 at least once and again while (s16) b > a + 2048. Pass 2
 * (0x800AB8A8-0x800AB8DC): when (s16) b < a - 2048, b += 4096 at least once and again while
 * (s16) b < a - 2048. Then (a + (s16) b) / 2 as ((s + (s >>> 31)) << 15) >> 16 (sll 15 ; sra 16).
 * b is kept as the full register: only its low 16 bits are read, always sign extended.
 * The original loops forever for some inputs (a near 0x7FFF or 0x8000: the 16 values b takes,
 * 4096 apart, never satisfy the exit test). A loop that has not ended after 16 steps never
 * will: DECLINE (return 0, nothing written), the original then runs exactly as before. */
int mmr_angle_midpoint(uint32_t a, uint32_t b, uint32_t* out)
{
    int32_t sa = (int16_t)a, sb = (int16_t)b, hi, lo, sum;
    uint32_t reg = b, t;
    int steps;
    hi = sa + 2048;                                   /* addiu v0,a0,2048 */
    if (hi < sb) {                                    /* slt a1,v0,a1 */
        steps = 0;
        do {
            if (++steps > 16)
                return 0;
            reg -= 4096u;                             /* addiu v0,a2,-4096 ; addu a2,v0,zero */
        } while (hi < (int16_t)reg);                  /* slt v0,a0,v0 ; bne */
    }
    lo = (int16_t)a - 2048;                           /* addiu v0,v0,-2048 */
    if ((int16_t)reg < lo) {                          /* slt v1,v1,v0 */
        steps = 0;
        do {
            if (++steps > 16)
                return 0;
            reg += 4096u;                             /* addiu v0,a2,4096 ; addu a2,v0,zero */
        } while ((int16_t)reg < lo);
    }
    sum = (int16_t)a + (int16_t)reg;
    t = (uint32_t)sum + ((uint32_t)sum >> 31);        /* srl 31 ; addu */
    *out = (uint32_t)((int32_t)(t << 15) >> 16);      /* sll 15 ; sra 16 */
    return 1;
}

/* GAME.BIN 0x800ABD58 RacerEffectUnlink: v0 = [a0+0x2AC] ; if v0 == a1: sw zero ; v0 stays the old value. */
uint32_t mmr_racer_effect_unlink(const MmrGuest* g, uint32_t racer, uint32_t effect)
{
    uint32_t held = g->read_word(racer + 0x2ACu);
    if (held == effect)
        g->write_word(racer + 0x2ACu, 0);
    return held;
}

/* GAME.BIN 0x800AD160 DustEffectUpdate: v0 = [a1+0x60] ; if 0: sw zero,4(a1). */
uint32_t mmr_dust_effect_update(const MmrGuest* g, uint32_t fx)
{
    uint32_t fade = g->read_word(fx + 0x60u);
    if (fade == 0u)
        g->write_word(fx + 4u, 0);
    return fade;
}

/* GAME.BIN 0x800B7804 GhostIsNewBest. best = [racer+0x240] ; 0x7FFFFFFF (no lap) -> 0.
 * Mode ([state+4] bits 13-16) == 1 (time trial): same = ([racer+0x23C] == best); when
 * [state+8] bit 21 is clear the result is `same`, else `same` and (s32) last < [0x800BF9B8].
 * Other modes: n = [state+8] bits 12-15; 0 -> 1 ; else 1 when best < the best lap of each of the
 * first n racers of the table (signed compare, 0 at the first racer that is not slower). */
uint32_t mmr_ghost_is_new_best(const MmrGuest* g, uint32_t racer)
{
    uint32_t best = g->read_word(racer + 0x240u);
    uint32_t n, i;
    if (best == 0x7FFFFFFFu)
        return 0;
    if (((g->read_word(MMR_STATE_BASE + 4u) >> 13) & 0xFu) == 1u) {
        uint32_t last = g->read_word(racer + 0x23Cu);
        uint32_t same = (last == best) ? 1u : 0u;     /* xor ; sltiu 1 */
        if (((g->read_word(MMR_STATE_BASE + 8u) >> 21) & 1u) == 0u)
            return same;
        if (!same)
            return 0;
        return (int32_t)last < (int32_t)g->read_word(MMR_GHOST_BEST) ? 1u : 0u;
    }
    n = (g->read_word(MMR_STATE_BASE + 8u) >> 12) & 0xFu;
    if (n == 0u)
        return 1u;
    i = 0;
    do {
        uint32_t other = g->read_word(g->read_word(MMR_RACER_TABLE + 4u * i) + 0x240u);
        if (!((int32_t)best < (int32_t)other))
            return 0;
    } while (++i < n);
    return 1u;
}

/* GAME.BIN 0x800B7F6C GhostDisarm: a0 = [0x800BF9B4] ; v0 = [a0+4] & 0xFFFEFFFF ; sw ; v1 = [0x800BF9B0]
 * (read before the store) ; v0 = [v1+4] & 0xFFFEFFFF ; sw ; v0 is that last value. */
uint32_t mmr_ghost_disarm(const MmrGuest* g)
{
    uint32_t b = g->read_word(MMR_GHOST_PTR_B);
    uint32_t flags = g->read_word(b + 4u) & 0xFFFEFFFFu;
    uint32_t a = g->read_word(MMR_GHOST_PTR_A);
    g->write_word(b + 4u, flags);
    flags = g->read_word(a + 4u) & 0xFFFEFFFFu;
    g->write_word(a + 4u, flags);
    return flags;
}

/* GAME.BIN 0x800B7210 TargetMarksAge. n = [0x80065A10] bits 9-12 (read again every pass); for each
 * of the first n table entries that is non-zero: w = [racer+0x2A0] ; w = (w & 0x3FFFFFFF) |
 * ((w >> 28) << 30) ; store ; then the word is read back and bits 28-29 cleared (& 0xCFFFFFFF).
 * v0 is 0 on every path. */
uint32_t mmr_target_marks_age(const MmrGuest* g)
{
    uint32_t i = 0;
    if (((g->read_word(MMR_RACE_FLAGS) >> 9) & 0xFu) == 0u)
        return 0;
    do {
        uint32_t racer = g->read_word(MMR_RACER_TABLE + 4u * i);
        if (racer != 0u) {
            uint32_t w = g->read_word(racer + 0x2A0u);
            g->write_word(racer + 0x2A0u, (w & 0x3FFFFFFFu) | ((w >> 28) << 30));
            racer = g->read_word(MMR_RACER_TABLE + 4u * i);
            g->write_word(racer + 0x2A0u, g->read_word(racer + 0x2A0u) & 0xCFFFFFFFu);
        }
        ++i;
    } while ((int32_t)i < (int32_t)((g->read_word(MMR_RACE_FLAGS) >> 9) & 0xFu));
    return 0;
}

/* The six EffectOldestFind* callbacks are one routine with a different tag byte offset (and, for
 * Beatbox, a different tag test) and age word offset. fx = a0 ; the effect record is fx + 32.
 * v0 of every path: 3 (not kind 3), the wanted id word, the wanted tag word / 1 (Beatbox:
 * tag too high), 0 (not older), or the age that was stored. The record at 0x80076604:
 * +0 best effect, +8 wanted id (byte compare), +12 tag, +0x14 best age. */
static uint32_t effect_oldest_find(const MmrGuest* g, uint32_t fx, uint32_t tag_off,
                                   uint32_t age_off, int tag_at_most)
{
    uint32_t e, want, tag, age;
    if (g->read_word(fx + 28u) != 3u)
        return 3u;
    e = fx + 32u;
    want = g->read_word(MMR_OLDEST_KEY + 8u);
    if ((uint32_t)g->read_byte(e + 0xF8u) != want)    /* lbu v1,248 ; bne v1,v0 */
        return want;
    tag = (uint32_t)(int32_t)(int8_t)g->read_byte(e + tag_off);   /* lb */
    want = g->read_word(MMR_OLDEST_KEY + 12u);
    if (!tag_at_most) {
        if (tag != want)
            return want;
    } else if ((int32_t)want < (int32_t)tag) {        /* slt v0,v0,v1 ; bne -> v0 = 1 */
        return 1u;
    }
    if (g->read_word(MMR_OLDEST_KEY) != 0u) {         /* a best is already kept */
        age = g->read_word(e + age_off);
        if (!((int32_t)age < (int32_t)g->read_word(MMR_OLDEST_KEY + 0x14u)))
            return 0;
    }
    g->write_word(MMR_OLDEST_KEY, e);
    age = g->read_word(e + age_off);
    g->write_word(MMR_OLDEST_KEY + 0x14u, age);
    return age;
}

uint32_t mmr_effect_oldest_find_roach1(const MmrGuest* g, uint32_t fx) { return effect_oldest_find(g, fx, 0x146u, 0x10Cu, 0); }
uint32_t mmr_effect_oldest_find_waldo(const MmrGuest* g, uint32_t fx)  { return effect_oldest_find(g, fx, 0x116u, 0x104u, 0); }
uint32_t mmr_effect_oldest_find_beatbox(const MmrGuest* g, uint32_t fx){ return effect_oldest_find(g, fx, 0x11Cu, 0x104u, 1); }
uint32_t mmr_effect_oldest_find_toxin(const MmrGuest* g, uint32_t fx)  { return effect_oldest_find(g, fx, 0x108u, 0x104u, 0); }
uint32_t mmr_effect_oldest_find_roach2(const MmrGuest* g, uint32_t fx) { return effect_oldest_find(g, fx, 0x138u, 0x104u, 0); }
uint32_t mmr_effect_oldest_find_vortex(const MmrGuest* g, uint32_t fx) { return effect_oldest_find(g, fx, 0x10Eu, 0x104u, 0); }
