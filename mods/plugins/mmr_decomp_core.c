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

/* ---- Batch 5: functions that call other functions (the callees are already C above) ---------
 * Each C function calls the C of its callees directly, with the arguments the original passes.
 * The stack frames of the originals (saved ra / s registers) are not reproduced: nothing the
 * caller can read lives there. v0 is what the MIPS leaves on every path (a few "void" functions
 * leave a loaded value). */

#define MMR_RACE_STATE_CTX  0x800BE434u  /* state-machine context of the racers (StateGet & co.) */
#define MMR_PLAYER_RECORDS  0x80065A0Cu  /* game state block; 48 bytes per player, word +0x3C = pad lock */
#define MMR_PORT_MOTORS     0x80078DE8u  /* 16-byte port records: u16 +0 = motor */
#define MMR_PAUSE_OWNER     0x800BDED4u  /* byte: slot that owns the pause, 255 = none */
#define MMR_PAUSE_MODE_BYTE 0x80068A9Cu  /* byte tested by RacerIsRacing (meaning unknown) */

/* racer pointer of slot `idx`: sll a1,a1,2 ; addu a1,a1,0x800682C8 ; lw */
static uint32_t racer_of_slot(const MmrGuest* g, uint32_t idx)
{
    return g->read_word(MMR_RACER_TABLE + (idx << 2));
}

/* GAME.BIN 0x8009412C RacerSetBraking(racer): jal 0x80039204 with a1 = 2; returns its v0 (4096). */
uint32_t mmr_racer_set_braking(const MmrGuest* g, uint32_t racer)
{
    return mmr_racer_set_move_mode(g, racer, 2u);
}

/* EXE 0x800449DC VibrationIsOn(player): port = PlayerPort((s16) player); u16 at 0x80078DE8 + 16 * port
 * (sll 16 ; sra 12) is the motor value; v0 = (motor != 0), sltu v0,zero,v0. */
uint32_t mmr_vibration_is_on(const MmrGuest* g, uint32_t player)
{
    uint32_t port = mmr_player_port(g, (uint32_t)(int32_t)(int16_t)player);
    uint32_t off = (uint32_t)((int32_t)(port << 16) >> 12);
    return g->read_half(MMR_PORT_MOTORS + off) != 0u ? 1u : 0u;
}

/* EXE 0x800390B0 RacerPartPositionGet(racer, out, id): node = RacerPartNode(racer, id) (a1 = a2);
 * no node: v0 = 0. Else out[0..2] = node words +0x44, +0x48, +0x4C (each load then its store, in
 * that order) and v0 = 1. */
uint32_t mmr_racer_part_position_get(const MmrGuest* g, uint32_t racer, uint32_t out, uint32_t id)
{
    uint32_t node = mmr_racer_part_node(g, racer, id);
    if (node == 0u)
        return 0;
    g->write_word(out, g->read_word(node + 0x44u));
    g->write_word(out + 4u, g->read_word(node + 0x48u));
    g->write_word(out + 8u, g->read_word(node + 0x4Cu));
    return 1u;
}

/* EXE 0x80039650 PadDigitalSteerGet(player): the record word at 0x80065A0C + 48 * player + 0x3C
 * non-zero: 0. Else PadAction(player, 7, 0) | PadAction(player, 8, 0), both as signed bytes. */
uint32_t mmr_pad_digital_steer_get(const MmrGuest* g, uint32_t player)
{
    uint32_t left, right;
    if (g->read_word(MMR_PLAYER_RECORDS + player * 48u + 0x3Cu) != 0u)
        return 0;
    left = (uint32_t)(int32_t)(int8_t)mmr_pad_action(g, player, 7u, 0u);
    right = (uint32_t)(int32_t)(int8_t)mmr_pad_action(g, player, 8u, 0u);
    return left | right;
}

/* GAME.BIN 0x800ACD10 FallEffect14Update(racer, effect): state = StateGet(ctx, u16 [racer+0x336]);
 * when it is not 17 the effect word +4 is cleared (the effect ends). Returns the state. */
uint32_t mmr_fall_effect14_update(const MmrGuest* g, uint32_t racer, uint32_t effect)
{
    uint32_t state = mmr_state_get(g, MMR_RACE_STATE_CTX, g->read_half(racer + 0x336u));
    if (state != 17u)
        g->write_word(effect + 4u, 0);
    return state;
}

/* GAME.BIN 0x800ABA98 State34FxUpdate(racer, effect): the effect ends (word +4 = 0) unless the
 * current state (StateGet) or the pending one (StatePending, the slot re-read) is 34.
 * v0 = the last callee result. */
uint32_t mmr_state34_fx_update(const MmrGuest* g, uint32_t racer, uint32_t effect)
{
    uint32_t v = mmr_state_get(g, MMR_RACE_STATE_CTX, g->read_half(racer + 0x336u));
    if (v == 34u)
        return v;
    v = mmr_state_pending(g, MMR_RACE_STATE_CTX, g->read_half(racer + 0x336u));
    if (v != 34u)
        g->write_word(effect + 4u, 0);
    return v;
}

/* GAME.BIN 0x800B34C0 State54Exit / 0x800B350C State55Exit (identical code): racer = table[idx];
 * when racer +0x31C bit 0 is set, RacerSetMoveMode(racer, 1) (v0 = 4096), else v0 = 0. */
static uint32_t state_exit_restore_move_mode(const MmrGuest* g, uint32_t idx)
{
    uint32_t racer = racer_of_slot(g, idx);
    if ((g->read_word(racer + 0x31Cu) & 1u) == 0u)
        return 0;
    return mmr_racer_set_move_mode(g, racer, 1u);
}
uint32_t mmr_state54_exit(const MmrGuest* g, uint32_t idx) { return state_exit_restore_move_mode(g, idx); }
uint32_t mmr_state55_exit(const MmrGuest* g, uint32_t idx) { return state_exit_restore_move_mode(g, idx); }

/* GAME.BIN 0x800B24C4 State13_53Exit: racer = table[idx]; w = [racer+0x31C]; [racer+0x31C] = w with
 * bits 23 and 24 cleared (stored before the test); bit 0 of the OLD w set: RacerSetMoveMode(racer, 1).
 * v0 = 4096 or (w & 1) = 0. */
uint32_t mmr_state13_53_exit(const MmrGuest* g, uint32_t idx)
{
    uint32_t racer = racer_of_slot(g, idx);
    uint32_t w = g->read_word(racer + 0x31Cu);
    g->write_word(racer + 0x31Cu, w & 0xFF7FFFFFu & 0xFEFFFFFFu);
    if ((w & 1u) == 0u)
        return 0;
    return mmr_racer_set_move_mode(g, racer, 1u);
}

/* GAME.BIN 0x800B1D94 State37Enter(ctx, idx): racer = table[idx]; StateJustEntered(ctx) & 0xFF
 * non-zero: [racer+0x31C] |= 0x01880000 (bits 19, 23, 24), v0 = the new word; else v0 = 0. */
uint32_t mmr_state37_enter(const MmrGuest* g, uint32_t ctx, uint32_t idx)
{
    uint32_t racer = racer_of_slot(g, idx);
    uint32_t w;
    if ((mmr_state_just_entered(g, ctx) & 0xFFu) == 0u)
        return 0;
    w = g->read_word(racer + 0x31Cu) | 0x01000000u | 0x00080000u | 0x00800000u;
    g->write_word(racer + 0x31Cu, w);
    return w;
}

/* GAME.BIN 0x800B2B2C State33Exit: racer = table[idx]; [+0x31C] loses bits 24, 20, 21, 22, 17, 23 and 19;
 * v = [+0x320] & ~bit 17 (loaded before the next step); bit 0 of +0x31C is re-read from memory; then
 * +0x320 = v; bit 0 set: RacerSetMoveMode(racer, 1). v0 = 4096 or v. */
uint32_t mmr_state33_exit(const MmrGuest* g, uint32_t idx)
{
    uint32_t racer = racer_of_slot(g, idx);
    uint32_t w = g->read_word(racer + 0x31Cu);
    uint32_t v, bit0;
    w &= 0xFEFFFFFFu;                                 /* bit 24 */
    w &= 0xFFEFFFFFu;                                 /* bit 20 */
    w &= 0xFFDFFFFFu;                                 /* bit 21 */
    w &= 0xFFBFFFFFu;                                 /* bit 22 */
    w &= 0xFFFDFFFFu;                                 /* bit 17 */
    w &= 0xFF7FFFFFu;                                 /* bit 23 */
    w &= 0xFFF7FFFFu;                                 /* bit 19 */
    g->write_word(racer + 0x31Cu, w);
    v = g->read_word(racer + 0x320u) & 0xFFFDFFFFu;
    bit0 = g->read_word(racer + 0x31Cu) & 1u;
    g->write_word(racer + 0x320u, v);
    if (bit0 == 0u)
        return v;
    return mmr_racer_set_move_mode(g, racer, 1u);
}

/* GAME.BIN 0x800B3320 State48Exit: racer = table[idx]; w = [+0x31C] & ~bit 19 (loaded first); +0x124 = 4096;
 * +0x31C = w; v = [+0x320] & ~0x40 ; bit 0 of +0x31C (re-read) ; +0x320 = v ; bit 0 set:
 * RacerSetMoveMode(racer, 1). v0 = 4096 or v. */
uint32_t mmr_state48_exit(const MmrGuest* g, uint32_t idx)
{
    uint32_t racer = racer_of_slot(g, idx);
    uint32_t w = g->read_word(racer + 0x31Cu);
    uint32_t v, bit0;
    g->write_word(racer + 0x124u, 4096u);
    g->write_word(racer + 0x31Cu, w & 0xFFF7FFFFu);
    v = g->read_word(racer + 0x320u) & 0xFFFFFFBFu;
    bit0 = g->read_word(racer + 0x31Cu) & 1u;
    g->write_word(racer + 0x320u, v);
    if (bit0 == 0u)
        return v;
    return mmr_racer_set_move_mode(g, racer, 1u);
}

/* GAME.BIN 0x800B32AC State45Exit: racer = table[idx]; [+0x31C] &= ~(bits 24, 19); v = [+0x324] & ~8
 * (read after that store); bit 0 of +0x31C (re-read); +0x324 = v; bit 0 set: RacerSetMoveMode(racer, 1).
 * v0 = 4096 or v. */
uint32_t mmr_state45_exit(const MmrGuest* g, uint32_t idx)
{
    uint32_t racer = racer_of_slot(g, idx);
    uint32_t w = g->read_word(racer + 0x31Cu);
    uint32_t v, bit0;
    g->write_word(racer + 0x31Cu, w & 0xFEFFFFFFu & 0xFFF7FFFFu);
    v = g->read_word(racer + 0x324u) & 0xFFFFFFF7u;
    bit0 = g->read_word(racer + 0x31Cu) & 1u;
    g->write_word(racer + 0x324u, v);
    if (bit0 == 0u)
        return v;
    return mmr_racer_set_move_mode(g, racer, 1u);
}

/* GAME.BIN 0x8009DDDC RacerPauseOwnerClaim(slot): an owner already set (byte 0x800BDED4 != 255): v0 = 255.
 * Racer table[slot] with +0x31C bit 10 set: v0 = 1. Else v0 = StateFlagsOfSlot(ctx, slot) & 1 and, when
 * it is 1, the slot becomes the owner (byte store). */
uint32_t mmr_racer_pause_owner_claim(const MmrGuest* g, uint32_t slot)
{
    uint32_t v;
    if (g->read_byte(MMR_PAUSE_OWNER) != 255u)
        return 255u;
    if (((g->read_word(racer_of_slot(g, slot) + 0x31Cu) >> 10) & 1u) != 0u)
        return 1u;
    v = mmr_state_flags_of_slot(g, MMR_RACE_STATE_CTX, slot) & 1u;
    if (v != 0u)
        g->write_byte(MMR_PAUSE_OWNER, (uint8_t)slot);
    return v;
}

/* GAME.BIN 0x800A2F20 RacerInAttackOrRespawnState(racer): s = StateGet and p = StatePending of the
 * slot u16 [racer+0x336] (read again for the second call); 1 when either is 12, 13, 55 or 22. */
uint32_t mmr_racer_in_attack_or_respawn_state(const MmrGuest* g, uint32_t racer)
{
    uint32_t s = mmr_state_get(g, MMR_RACE_STATE_CTX, g->read_half(racer + 0x336u));
    uint32_t p = mmr_state_pending(g, MMR_RACE_STATE_CTX, g->read_half(racer + 0x336u));
    return (s == 12u || p == 12u || s == 13u || p == 13u || s == 55u || p == 55u || s == 22u || p == 22u) ? 1u : 0u;
}

/* The racing test shared by RacerIsRacing and the inline copy in RacersStillRacing, from
 * the racer's +0x31C word and the game mode word at 0x80065A10: byte 0x80068A9C zero: bit 6
 * of +0x31C; else mode (bits 6-8) 3: bit 6; mode != 0 and bits 13-16 >= 2: 1; mode 0: 1; else bit 6. */
static uint32_t racing_test(const MmrGuest* g, uint32_t racer)
{
    uint32_t mode, w;
    if (g->read_byte(MMR_PAUSE_MODE_BYTE) != 0u) {
        w = g->read_word(MMR_PLAYER_RECORDS + 4u);
        mode = (w >> 6) & 7u;
        if (mode != 3u) {
            if (((w >> 13) & 0xFu) >= 2u)
                return 1u;
            if (mode == 0u)
                return 1u;
        }
    }
    return (g->read_word(racer + 0x31Cu) >> 6) & 1u;
}

/* GAME.BIN 0x800A2D88 RacerIsRacing(racer): 0 unless StateFlagsOfSlot(ctx, u16 [racer+0x336]) has bit 2,
 * then the racing test above. */
uint32_t mmr_racer_is_racing(const MmrGuest* g, uint32_t racer)
{
    if ((mmr_state_flags_of_slot(g, MMR_RACE_STATE_CTX, g->read_half(racer + 0x336u)) & 4u) == 0u)
        return 0;
    return racing_test(g, racer);
}

/* GAME.BIN 0x800A2214 RacersStillRacing(exclude): number of racers (count = bits 9-12 of 0x80065A10,
 * re-read every pass) other than `exclude` that pass the same test as RacerIsRacing (inline). */
uint32_t mmr_racers_still_racing(const MmrGuest* g, uint32_t exclude)
{
    uint32_t count = 0, i = 0;
    while ((int32_t)i < (int32_t)((g->read_word(MMR_PLAYER_RECORDS + 4u) >> 9) & 0xFu)) {
        uint32_t racer = g->read_word(MMR_RACER_TABLE + 4u * i);
        if (racer != exclude) {
            if ((mmr_state_flags_of_slot(g, MMR_RACE_STATE_CTX, g->read_half(racer + 0x336u)) & 4u) != 0u &&
                (racing_test(g, racer) & 0xFFu) != 0u)
                ++count;
        }
        ++i;
    }
    return count;
}

/* GAME.BIN 0x800B7100 AttackButtonsRead(racer, out_a, out_b): both outputs = 0 (b first). When bits 21-23 of
 * [racer+0x2A0] are 0 or [racer+0x320] bit 11 is set: out_a = PadAction(slot, 14, 1) and out_b =
 * PadAction(slot, 15, 1) as signed bytes (slot = u16 [racer+0x336], re-read); v0 = the last one.
 * Otherwise v0 = 0. */
uint32_t mmr_attack_buttons_read(const MmrGuest* g, uint32_t racer, uint32_t out_a, uint32_t out_b)
{
    uint32_t v;
    g->write_word(out_b, 0);
    g->write_word(out_a, 0);
    if (((g->read_word(racer + 0x2A0u) >> 21) & 7u) != 0u &&
        ((g->read_word(racer + 0x320u) >> 11) & 1u) == 0u)
        return 0;
    v = (uint32_t)(int32_t)(int8_t)mmr_pad_action(g, g->read_half(racer + 0x336u), 14u, 1u);
    g->write_word(out_a, v);
    v = (uint32_t)(int32_t)(int8_t)mmr_pad_action(g, g->read_half(racer + 0x336u), 15u, 1u);
    g->write_word(out_b, v);
    return v;
}

/* GAME.BIN 0x80093DF0 RacerMaterialUpdate(racer): s = 0; when [racer+0x31C] bit 3: contact polygon [+0x1F4]
 * non-zero: s = PolyMaterial(it); else when [+0x1F0] and the floor cell [+0x2E0] exist: s =
 * MaterialPattern(cell byte +7, byte [+0x36A]) & 0xFF (the floor-grid pattern table; declines, with nothing
 * written, when it is not registered: the original then breaks). byte [+0x375] = s. When [+0x210] is
 * non-zero: polygon [+0x1FC] non-zero: byte [+0x376] = PolyMaterial(it); else byte [+0x20C] non-zero:
 * byte [+0x376] = it; else byte [+0x376] = s. Returns 1 with *out = s. */
int mmr_racer_material_update(const MmrGuest* g, uint32_t racer, uint32_t* out)
{
    uint32_t s = 0, poly, cell, v;
    if (((g->read_word(racer + 0x31Cu) >> 3) & 1u) != 0u) {
        poly = g->read_word(racer + 0x1F4u);
        if (poly != 0u) {
            s = mmr_poly_material(g, poly);
        } else if (g->read_word(racer + 0x1F0u) != 0u) {
            cell = g->read_word(racer + 0x2E0u);
            if (cell != 0u) {
                if (!mmr_pattern_byte(g, MMR_MATERIAL_TABLE, g->read_byte(cell + 7u),
                                      g->read_byte(racer + 0x36Au), &v))
                    return 0;
                s = v & 0xFFu;
            }
        }
    }
    g->write_byte(racer + 0x375u, (uint8_t)s);
    if (g->read_word(racer + 0x210u) != 0u) {
        poly = g->read_word(racer + 0x1FCu);
        if (poly != 0u) {
            g->write_byte(racer + 0x376u, (uint8_t)mmr_poly_material(g, poly));
        } else {
            v = g->read_byte(racer + 0x20Cu);
            g->write_byte(racer + 0x376u, v != 0u ? (uint8_t)v : (uint8_t)s);
        }
    }
    *out = s;
    return 1;
}

/* GAME.BIN 0x80093C88 RacerTriggerCode(racer): t = 0. [+0x210] and polygon [+0x1FC] non-zero: t = PolyTrigger.
 * Still 0: polygon [+0x1F4] non-zero: t = PolyTrigger. Still 0: t = byte [+0x20D]. Still 0: when [+0x1F0], the
 * cell [+0x2E0] exist and [+0x31C] bit 4 is clear: t = TriggerPattern(cell byte +3, byte [+0x36A]) & 0xFF
 * (declines, nothing written, when the pattern table is not registered). Still 0: when [+0x210] is non-zero and
 * [+0x31C] bit 4 clear: p = PolyTrigger([+0x1FC]) (called even for a null polygon, like the original) and t = p
 * when p is 0x30 or 0x1E. byte [+0x374] = t. Returns 1 with *out = t. */
int mmr_racer_trigger_code(const MmrGuest* g, uint32_t racer, uint32_t* out)
{
    uint32_t t = 0, poly, cell, v;
    if (g->read_word(racer + 0x210u) != 0u) {
        poly = g->read_word(racer + 0x1FCu);
        if (poly != 0u)
            t = mmr_poly_trigger(g, poly);
    }
    if (t == 0u) {
        poly = g->read_word(racer + 0x1F4u);
        if (poly != 0u)
            t = mmr_poly_trigger(g, poly);
        if (t == 0u) {
            v = g->read_byte(racer + 0x20Du);
            if (v != 0u)
                t = v;
            if (t == 0u) {
                if (g->read_word(racer + 0x1F0u) != 0u) {
                    cell = g->read_word(racer + 0x2E0u);
                    if (cell != 0u && ((g->read_word(racer + 0x31Cu) >> 4) & 1u) == 0u) {
                        if (!mmr_pattern_byte(g, MMR_TRIGGER_TABLE, g->read_byte(cell + 3u),
                                              g->read_byte(racer + 0x36Au), &v))
                            return 0;
                        t = v & 0xFFu;
                    }
                }
                if (t == 0u && g->read_word(racer + 0x210u) != 0u &&
                    ((g->read_word(racer + 0x31Cu) >> 4) & 1u) == 0u) {
                    v = mmr_poly_trigger(g, g->read_word(racer + 0x1FCu));
                    if (v == 0x30u || v == 0x1Eu)
                        t = v;
                }
            }
        }
    }
    g->write_byte(racer + 0x374u, (uint8_t)t);
    *out = t;
    return 1;
}

/* ---- Batch 6: racer physics, locomotion states, laps and progress ----------------------------------------
 * 20 functions. FixMul (0x80019CC0) is the only callee that is not C: it is computed inline (`fixmul`, bits
 * 12..43 of the signed product). The gravity mod replaces FixMul for the calls whose first argument is 6021,
 * so a function whose first argument is data DECLINES (returns 0, nothing written, the original runs) when
 * that argument is 6021: the original then calls the real FixMul and the mod sees the call as before. */

static uint32_t fixmul(uint32_t a, uint32_t b)
{
    return fx12(a, b);
}

#define MMR_GRAVITY_ARG 6021u            /* first FixMul argument the gravity mod rescales */
#define MMR_FRAME_TICKS 0x80079270u      /* u16: ticks of the logic frame */
#define MMR_SIN_TABLE   0x80017CC0u      /* s16 sine, 4096 per turn, 4096 = 1.0 */
#define MMR_AVG_PROGRESS 0x80065D9Cu     /* word written by RaceAverageProgress */
#define MMR_PROGRESS_SCALE 0x80065358u   /* word: progress per lap */
#define MMR_FORK_TABLE  0x80063DB8u      /* s16, 2^(i/32) * 4096 for the 32 entries */

/* EXE 0x800334B8 RacerExternalPush(racer): +0x108 / +0x10C / +0x110 (the force sum of the motion block) are
 * cut to units of 32 (divide by 32 rounding towards zero), the external push words +0x3C8 / +0x3CC / +0x3D0 are
 * added, and the sums are stored multiplied by 32. All reads come before the first store. v0 = the value
 * stored at +0x110. */
uint32_t mmr_racer_external_push(const MmrGuest* g, uint32_t racer)
{
    uint32_t x = g->read_word(racer + 0x108u);
    uint32_t y = g->read_word(racer + 0x10Cu);
    uint32_t z = g->read_word(racer + 0x110u);
    x = (uint32_t)((int32_t)((int32_t)x < 0 ? x + 31u : x) >> 5);          /* bgez / addiu 31 / sra 5 */
    y = (uint32_t)((int32_t)((int32_t)y < 0 ? y + 31u : y) >> 5);
    z = (uint32_t)((int32_t)((int32_t)z < 0 ? z + 31u : z) >> 5);
    x += g->read_word(racer + 0x3C8u);
    y += g->read_word(racer + 0x3CCu);
    z += g->read_word(racer + 0x3D0u);
    g->write_word(racer + 0x108u, x << 5);
    g->write_word(racer + 0x10Cu, y << 5);
    g->write_word(racer + 0x110u, z << 5);
    return z << 5;
}

/* EXE 0x80038AD0 RacerStopMotion(racer): zeroes +0x1E0..+0x1E8, +0x1D4..+0x1DC, the nine words +0x1A8..+0x1C8,
 * the half +0x1CC, the words +0x1D0, +0x108, +0x10C, +0x110, +0x120; then +0x31C (loaded before the stores) with
 * bit 4 cleared. v0 = the new +0x31C. */
uint32_t mmr_racer_stop_motion(const MmrGuest* g, uint32_t racer)
{
    uint32_t w = g->read_word(racer + 0x31Cu);
    uint32_t off;
    g->write_word(racer + 0x1E0u, 0);
    g->write_word(racer + 0x1E4u, 0);
    g->write_word(racer + 0x1E8u, 0);
    g->write_word(racer + 0x1D4u, 0);
    g->write_word(racer + 0x1D8u, 0);
    g->write_word(racer + 0x1DCu, 0);
    for (off = 0x1A8u; off <= 0x1C8u; off += 4u)
        g->write_word(racer + off, 0);
    g->write_half(racer + 0x1CCu, 0);
    g->write_word(racer + 0x1D0u, 0);
    g->write_word(racer + 0x108u, 0);
    g->write_word(racer + 0x10Cu, 0);
    g->write_word(racer + 0x110u, 0);
    g->write_word(racer + 0x120u, 0);
    w &= 0xFFFFFFEFu;
    g->write_word(racer + 0x31Cu, w);
    return w;
}

/* EXE 0x8002963C CellRacingNode(cell, out): 0 for a null cell. node = [0x80065350] + 20 * byte [cell+2]; when
 * out is not null, [out] = node (stored before the flag byte is read). Byte [cell] bit 0 set: returns 0, else the node. */
uint32_t mmr_cell_racing_node(const MmrGuest* g, uint32_t cell, uint32_t out)
{
    uint32_t node;
    if (cell == 0u)
        return 0;
    node = g->read_word(MMR_LINE_NODES) + 20u * g->read_byte(cell + 2u);
    if (out != 0u)
        g->write_word(out, node);
    if ((g->read_byte(cell) & 1u) != 0u)
        return 0;
    return node;
}

/* EXE 0x8002968C RacingNodeIndex(node): -1 when the node table is unset or node is null, else
 * (node - table) / 20 as the multiply by the inverse of 5 and a shift (exact for 20-byte steps; the same
 * wrapping arithmetic for any other difference). */
uint32_t mmr_racing_node_index(const MmrGuest* g, uint32_t node)
{
    uint32_t base = g->read_word(MMR_LINE_NODES);
    uint32_t d, v;
    if (base == 0u || node == 0u)
        return 0xFFFFFFFFu;
    d = node - base;
    v = (d << 1) + d;                                 /* x3 */
    v += v << 4;                                      /* x17 */
    v += v << 8;                                      /* x257 */
    v += v << 16;                                     /* x65537: d * 0x33333333 */
    v = 0u - v;
    return (uint32_t)((int32_t)v >> 2);
}

/* EXE 0x800296DC CellProgressState(cell): byte [cell] bit 0 set: 2; else bit 1 set: 1; else 0. */
uint32_t mmr_cell_progress_state(const MmrGuest* g, uint32_t cell)
{
    uint32_t b = g->read_byte(cell);
    if ((b & 1u) != 0u)
        return 2u;
    return (b & 2u) != 0u ? 1u : 0u;
}

/* EXE 0x80031F64 ObjectExpire(object): [object+4] = 0. A leaf that never writes v0: the override leaves it alone. */
void mmr_object_expire(const MmrGuest* g, uint32_t object)
{
    g->write_word(object + 4u, 0);
}

/* EXE 0x80037680 ForkChoiceProbability(costA, costB): chance (4.12) to take branch A, 1 / (1 + 2^(10 (A - B))).
 * d = |A - B| (signed compare), r = FixMul(d, 0xA000); t = table[((-r) & 0xFFF) >> 7] shifted by (-r) >> 12
 * (left when -r >= 0, else right by ((r - 1) >> 12) + 1, the shift counts taken mod 32 like sllv / srav);
 * A < B... : FixDiv(t, t + 4096) when costB < costA, FixDiv(4096, 4096 + t) otherwise.
 * Declines (returns 0) when the first FixMul argument is 6021 (gravity mod) or the FixDiv divisor is 0. */
int mmr_fork_choice_probability(const MmrGuest* g, uint32_t a, uint32_t b, uint32_t* out)
{
    int a_first = (int32_t)b < (int32_t)a;
    uint32_t d = a_first ? a - b : b - a;
    uint32_t r, n, t, num, den;
    if (d == MMR_GRAVITY_ARG)
        return 0;
    r = fixmul(d, 0xA000u);
    n = 0u - r;
    t = (uint32_t)(int32_t)(int16_t)g->read_half(MMR_FORK_TABLE + 2u * ((n & 0xFFFu) >> 7));
    if ((int32_t)n >= 0)
        t <<= ((uint32_t)((int32_t)n >> 12) & 31u);
    else
        t = (uint32_t)((int32_t)t >> ((((uint32_t)((int32_t)(r - 1u) >> 12)) + 1u) & 31u));
    num = a_first ? t : 4096u;
    den = a_first ? t + 4096u : 4096u + t;
    return mmr_fix_div(num, den, out);
}

/* GAME.BIN 0x800BBCAC RacerMotionClear(racer): zeroes +0x1D4..+0x1DC and +0x1E0..+0x1E8. Touches no register. */
void mmr_racer_motion_clear(const MmrGuest* g, uint32_t racer)
{
    g->write_word(racer + 0x1D4u, 0);
    g->write_word(racer + 0x1D8u, 0);
    g->write_word(racer + 0x1DCu, 0);
    g->write_word(racer + 0x1E0u, 0);
    g->write_word(racer + 0x1E4u, 0);
    g->write_word(racer + 0x1E8u, 0);
}

/* GAME.BIN 0x80093C34 RacerSplashRelease(racer): the emitter object [racer+0x3A4], unless null or the locomotion
 * state (+0x17C) is 4, ends (ObjectExpire) and the pointer is cleared. v0 = 4 on every path. */
uint32_t mmr_racer_splash_release(const MmrGuest* g, uint32_t racer)
{
    uint32_t emitter = g->read_word(racer + 0x3A4u);
    if (emitter != 0u && g->read_word(racer + 0x17Cu) != 4u) {
        mmr_object_expire(g, emitter);
        g->write_word(racer + 0x3A4u, 0);
    }
    return 4u;
}

/* GAME.BIN 0x80086274 State11Exit(_, idx): racer = table[idx]; +0x31C loses bits 17-22 (stored first); +0x320 loses
 * bit 17 (read after that store, stored); then the model root's node flags: u16 [[[racer+0x2E4]+4]+0x50] &= ~2,
 * the pointer chain read after the +0x320 store. v0 = the new half. */
uint32_t mmr_state11_exit(const MmrGuest* g, uint32_t idx)
{
    uint32_t racer = racer_of_slot(g, idx);
    uint32_t w = g->read_word(racer + 0x31Cu);
    uint32_t v, model, node, h;
    g->write_word(racer + 0x31Cu, w & 0xFF81FFFFu);   /* bits 17..22 */
    v = g->read_word(racer + 0x320u);
    model = g->read_word(racer + 0x2E4u);
    g->write_word(racer + 0x320u, v & 0xFFFDFFFFu);
    node = g->read_word(model + 4u);
    h = (uint32_t)g->read_half(node + 0x50u) & 0xFFFDu;
    g->write_half(node + 0x50u, (uint16_t)h);
    return h;
}

/* GAME.BIN 0x800B264C State22Exit(_, idx): racer = table[idx]; byte +0xF6 = 0; +0x31C loses bits 23 and 31
 * (loaded before the byte store); +0x320 loses bits 6, 7, 8, 17; +0x360 = [+0x1A4] + 3072 (read after the +0x320
 * store). v0 = +0x360. (The original also copies +0x19C..+0x1A4 to its stack frame: no effect.) */
uint32_t mmr_state22_exit(const MmrGuest* g, uint32_t idx)
{
    uint32_t racer = racer_of_slot(g, idx);
    uint32_t w = g->read_word(racer + 0x31Cu);
    uint32_t v;
    g->write_byte(racer + 0xF6u, 0);
    g->write_word(racer + 0x31Cu, w & 0xFF7FFFFFu & 0x7FFFFFFFu);
    v = g->read_word(racer + 0x320u) & 0xFFFFFFBFu & 0xFFFFFF7Fu & 0xFFFFFEFFu & 0xFFFDFFFFu;
    g->write_word(racer + 0x320u, v);
    v = g->read_word(racer + 0x1A4u) + 3072u;
    g->write_word(racer + 0x360u, v);
    return v;
}

/* GAME.BIN 0x800B2998 State24Exit(_, idx): +0x31C loses bits 19, 21, 22; +0x320 loses bit 0. v0 = the new +0x320. */
uint32_t mmr_state24_exit(const MmrGuest* g, uint32_t idx)
{
    uint32_t racer = racer_of_slot(g, idx);
    uint32_t w = g->read_word(racer + 0x31Cu);
    uint32_t v;
    g->write_word(racer + 0x31Cu, w & 0xFFF7FFFFu & 0xFFDFFFFFu & 0xFFBFFFFFu);
    v = g->read_word(racer + 0x320u) & 0xFFFFFFFEu;
    g->write_word(racer + 0x320u, v);
    return v;
}

/* GAME.BIN 0x800B306C State40Exit(_, idx): +0x31C loses bits 19, 21, 22; +0x324 loses bit 3. v0 = the new +0x324. */
uint32_t mmr_state40_exit(const MmrGuest* g, uint32_t idx)
{
    uint32_t racer = racer_of_slot(g, idx);
    uint32_t w = g->read_word(racer + 0x31Cu);
    uint32_t v;
    g->write_word(racer + 0x31Cu, w & 0xFFF7FFFFu & 0xFFDFFFFFu & 0xFFBFFFFFu);
    v = g->read_word(racer + 0x324u) & 0xFFFFFFF7u;
    g->write_word(racer + 0x324u, v);
    return v;
}

/* GAME.BIN 0x800B310C State42Exit(_, idx): +0x31C loses bits 19, 21, 22 (stored), +0x320 loses bit 0 (stored),
 * then +0x324 (loaded) and +0x31C (re-read) lose bit 3 and bit 24: +0x324 is stored first, +0x31C last.
 * v0 = the new +0x324. */
uint32_t mmr_state42_exit(const MmrGuest* g, uint32_t idx)
{
    uint32_t racer = racer_of_slot(g, idx);
    uint32_t w = g->read_word(racer + 0x31Cu);
    uint32_t v, f;
    g->write_word(racer + 0x31Cu, w & 0xFFF7FFFFu & 0xFFDFFFFFu & 0xFFBFFFFFu);
    v = g->read_word(racer + 0x320u) & 0xFFFFFFFEu;
    g->write_word(racer + 0x320u, v);
    v = g->read_word(racer + 0x324u);
    f = g->read_word(racer + 0x31Cu);
    v &= 0xFFFFFFF7u;
    f &= 0xFEFFFFFFu;
    g->write_word(racer + 0x324u, v);
    g->write_word(racer + 0x31Cu, f);
    return v;
}

/* GAME.BIN 0x800AC810 FallEffect8End(racer, _): the node of the racer's part 1 (RacerPartNode), when it has a
 * node object [node+8], u16 [obj+0x50] &= ~2; then +0x31C loses bit 23. v0 = the new +0x31C. A null racer leaves v0
 * as the caller had it: declined (returns 0, original runs). Returns 1 with *out = v0. */
int mmr_fall_effect8_end(const MmrGuest* g, uint32_t racer, uint32_t* out)
{
    uint32_t node, obj, w;
    if (racer == 0u)
        return 0;
    node = mmr_racer_part_node(g, racer, 1u);
    if (node != 0u) {
        obj = g->read_word(node + 8u);
        if (obj != 0u)
            g->write_half(obj + 0x50u, (uint16_t)(g->read_half(obj + 0x50u) & 0xFFFDu));
    }
    w = g->read_word(racer + 0x31Cu) & 0xFF7FFFFFu;
    g->write_word(racer + 0x31Cu, w);
    *out = w;
    return 1;
}

/* GAME.BIN 0x800AC6FC FallEffect8Update(racer, effect): racer non-null: control state (StateGet) 17: phase
 * [effect+0x104] = (phase + 2 * u16 [0x80079270]) & 0xFFF, then the part node's value at [[[[effect+0xC]+0x2E4]+4]+0x2C] +=
 * FixMul(sine[phase], 122); any other state: like FallEffect8End on the part node and +0x31C (bit 23), and
 * [effect+0xC] = 0. Then, when [effect+0xDC] is 0 and the racer is null, [effect+4] = 0. v0 = [effect+0xDC].
 * Declines (returns 0, memory as it was) when the sine value is 6021 (gravity mod; the table never holds it). */
int mmr_fall_effect8_update(const MmrGuest* g, uint32_t racer, uint32_t effect, uint32_t* out)
{
    uint32_t v;
    if (racer != 0u) {
        if (mmr_state_get(g, MMR_RACE_STATE_CTX, g->read_half(racer + 0x336u)) == 17u) {
            uint32_t old = g->read_word(effect + 0x104u);
            uint32_t phase = (old + 2u * g->read_half(MMR_FRAME_TICKS)) & 0xFFFu;
            uint32_t s, node, p;
            g->write_word(effect + 0x104u, phase);
            s = (uint32_t)(int32_t)(int16_t)g->read_half(MMR_SIN_TABLE + 2u * phase);
            if (s == MMR_GRAVITY_ARG) {
                g->write_word(effect + 0x104u, old);
                return 0;
            }
            v = fixmul(s, 122u);
            node = g->read_word(g->read_word(g->read_word(effect + 0xCu) + 0x2E4u) + 4u);
            p = g->read_word(node + 0x2Cu);
            g->write_word(node + 0x2Cu, p + v);
        } else {
            uint32_t n = mmr_racer_part_node(g, racer, 1u), obj;
            if (n != 0u) {
                obj = g->read_word(n + 8u);
                if (obj != 0u)
                    g->write_half(obj + 0x50u, (uint16_t)(g->read_half(obj + 0x50u) & 0xFFFDu));
            }
            g->write_word(racer + 0x31Cu, g->read_word(racer + 0x31Cu) & 0xFF7FFFFFu);
            g->write_word(effect + 0xCu, 0);
        }
    }
    v = g->read_word(effect + 0xDCu);
    if (v == 0u && racer == 0u)
        g->write_word(effect + 4u, 0);
    *out = v;
    return 1;
}

/* GAME.BIN 0x80086828 RacerShadowTintUpdate(racer): bytes +0x308..+0x30A (0..96) ease towards a target:
 * no floor block ([+0x1F0] = 0) or +0x318 > 0x7FFFFF (signed): the byte is reset to 0 and the target is 0;
 * locomotion state +0x17C == 1: 48; byte +0x374 == 6: 0; polygon [+0x1F8] with PolyTrigger 6 (or, read again, 3): 0;
 * else 96 - |(+0x318 * 96) / 2048| (division towards zero). The byte moves by (target - byte) / 8 when the locomotion
 * state is 1, else / 4 (towards zero), clamped to 0..96, and all three bytes get it. v0 = 1 when the unclamped
 * value was below 97, else 0 (slti left in v0). */
uint32_t mmr_racer_shadow_tint_update(const MmrGuest* g, uint32_t racer)
{
    uint32_t cur = g->read_byte(racer + 0x308u);
    int32_t target, d, step, v;
    uint32_t poly, w;
    uint32_t below;
    if (g->read_word(racer + 0x1F0u) == 0u || (int32_t)g->read_word(racer + 0x318u) > 0x7FFFFF) {
        cur = 0u;
        target = 0;
    } else if (g->read_word(racer + 0x17Cu) == 1u) {
        target = 48;
    } else if (g->read_byte(racer + 0x374u) == 6u) {
        target = 0;
    } else {
        poly = g->read_word(racer + 0x1F8u);
        if (poly != 0u && mmr_poly_trigger(g, poly) == 6u) {
            target = 0;
        } else if (poly != 0u && mmr_poly_trigger(g, g->read_word(racer + 0x1F8u)) == 3u) {
            target = 0;
        } else {
            w = g->read_word(racer + 0x318u);
            w = ((w << 1) + w) << 5;                  /* * 96, wrapping */
            v = (int32_t)((int32_t)w < 0 ? w + 2047u : w) >> 11;
            target = v < 0 ? v + 96 : 96 - v;
        }
    }
    d = target - (int32_t)cur;
    if (g->read_word(racer + 0x17Cu) == 1u)
        step = (int32_t)((d < 0 ? d + 7 : d)) >> 3;
    else
        step = (int32_t)((d < 0 ? d + 3 : d)) >> 2;
    v = (int32_t)cur + step;
    if (v < 0)
        v = 0;
    below = v < 97 ? 1u : 0u;
    if (!below)
        v = 96;
    g->write_byte(racer + 0x308u, (uint8_t)v);
    g->write_byte(racer + 0x309u, (uint8_t)v);
    g->write_byte(racer + 0x30Au, (uint8_t)v);
    return below;
}

/* The "is this racer racing" value used by the rank comparators: 0 unless StateFlagsOfSlot has bit 2, then the shared
 * racing test (low byte). */
static uint32_t racer_racing_flag(const MmrGuest* g, uint32_t racer)
{
    if ((mmr_state_flags_of_slot(g, MMR_RACE_STATE_CTX, g->read_half(racer + 0x336u)) & 4u) == 0u)
        return 0u;
    return racing_test(g, racer) & 0xFFu;
}

/* GAME.BIN 0x800A26CC RaceAverageProgress(): over the racers (count in bits 9-12 of 0x80065A10, re-read each pass)
 * that are racing (same test as RacersStillRacing), n = how many and sum = sum of byte [racer+0x25A] *
 * [0x80065358] + [racer+0x230]; [0x80065D9C] = sum / n (signed), or 0 when n = 0. v0 = 0x80060000 on every path. */
uint32_t mmr_race_average_progress(const MmrGuest* g)
{
    uint32_t i = 0, sum = 0;
    int32_t n = 0;
    while ((int32_t)i < (int32_t)((g->read_word(MMR_PLAYER_RECORDS + 4u) >> 9) & 0xFu)) {
        uint32_t racer = g->read_word(MMR_RACER_TABLE + 4u * i);
        if (racer_racing_flag(g, racer) != 0u) {
            sum += g->read_byte(racer + 0x25Au) * g->read_word(MMR_PROGRESS_SCALE) + g->read_word(racer + 0x230u);
            ++n;
        }
        ++i;
    }
    g->write_word(MMR_AVG_PROGRESS, n > 0 ? (uint32_t)((int32_t)sum / n) : 0u);
    return 0x80060000u;
}

/* The part of the rank comparators before the progress keys: stopped racers (+0x31C bit 12) first. Returns 1 with
 * *result when decided. */
static int rank_stopped(const MmrGuest* g, uint32_t a, uint32_t b, uint32_t* result)
{
    uint32_t wa = g->read_word(a + 0x31Cu), wb = g->read_word(b + 0x31Cu);
    if (((wa >> 12) & 1u) != 0u) {
        *result = ((wb >> 12) & 1u) == 0u ? 0xFFFFFFFFu
                                          : (uint32_t)g->read_byte(a + 0x258u) - (uint32_t)g->read_byte(b + 0x258u);
        return 1;
    }
    if (((wb >> 12) & 1u) != 0u) {
        *result = 1u;
        return 1;
    }
    return 0;
}

/* bit 11 of +0x31C (lap line crossed): racer a with it, b without: -1; the opposite: 1. */
static int rank_line(const MmrGuest* g, uint32_t a, uint32_t b, uint32_t* result)
{
    uint32_t wa = (g->read_word(a + 0x31Cu) >> 11) & 1u, wb = (g->read_word(b + 0x31Cu) >> 11) & 1u;
    if (wa != 0u && wb == 0u) {
        *result = 0xFFFFFFFFu;
        return 1;
    }
    if (wa == 0u && wb != 0u) {
        *result = 1u;
        return 1;
    }
    return 0;
}

/* byte +0x259 (a larger: 1, smaller: -1) and, when it is 15, byte +0x25B (a smaller: 1, larger: -1). */
static int rank_laps(const MmrGuest* g, uint32_t a, uint32_t b, uint32_t* result)
{
    uint32_t x = g->read_byte(a + 0x259u), y = g->read_byte(b + 0x259u);
    if (y < x) { *result = 1u; return 1; }
    if (x < y) { *result = 0xFFFFFFFFu; return 1; }
    if (x == 15u) {
        x = g->read_byte(a + 0x25Bu);
        y = g->read_byte(b + 0x25Bu);
        if (x < y) { *result = 1u; return 1; }
        if (y < x) { *result = 0xFFFFFFFFu; return 1; }
    }
    return 0;
}

/* GAME.BIN 0x800A2850 RacerRankCompare(pa, pb): sort comparator on two slot bytes (racers table[*pa], table[*pb]).
 * Keys in order: stopped racers first (ties: byte +0x258 difference); racing before not racing (-1 when only a races,
 * 1 when only b); lap line crossed (+0x31C bit 11); byte +0x259 (a larger: 1); with +0x259 = 15, byte +0x25B (a smaller:
 * 1); then [b+0x230] - [a+0x230]. Pure: reads only. */
uint32_t mmr_racer_rank_compare(const MmrGuest* g, uint32_t pa, uint32_t pb)
{
    uint32_t a = g->read_word(MMR_RACER_TABLE + ((uint32_t)g->read_byte(pa) << 2));
    uint32_t b = g->read_word(MMR_RACER_TABLE + ((uint32_t)g->read_byte(pb) << 2));
    uint32_t ra = racer_racing_flag(g, a), rb = racer_racing_flag(g, b), r;
    if (rank_stopped(g, a, b, &r))
        return r;
    if (ra == 0u) {
        if (rb != 0u)
            return 1u;
    } else if (rb == 0u) {
        return 0xFFFFFFFFu;
    }
    if (rank_line(g, a, b, &r) || rank_laps(g, a, b, &r))
        return r;
    return g->read_word(b + 0x230u) - g->read_word(a + 0x230u);
}

/* GAME.BIN 0x800A2AD0 RacerRankCompareCircuit12(pa, pb): same keys in another order (lap line, laps, +0x25B, then bytes
 * +0x262 (a smaller: 1) and +0x261 (a larger: 1), then racing before not racing, then the progress difference). */
uint32_t mmr_racer_rank_compare_circuit12(const MmrGuest* g, uint32_t pa, uint32_t pb)
{
    uint32_t a = g->read_word(MMR_RACER_TABLE + ((uint32_t)g->read_byte(pa) << 2));
    uint32_t b = g->read_word(MMR_RACER_TABLE + ((uint32_t)g->read_byte(pb) << 2));
    uint32_t ra = racer_racing_flag(g, a), rb = racer_racing_flag(g, b), r, x, y;
    if (rank_stopped(g, a, b, &r) || rank_line(g, a, b, &r) || rank_laps(g, a, b, &r))
        return r;
    x = g->read_byte(a + 0x262u);
    y = g->read_byte(b + 0x262u);
    if (x < y) return 1u;
    if (y < x) return 0xFFFFFFFFu;
    x = g->read_byte(a + 0x261u);
    y = g->read_byte(b + 0x261u);
    if (y < x) return 1u;
    if (x < y) return 0xFFFFFFFFu;
    if (ra != 0u) {
        if (rb == 0u)
            return 0xFFFFFFFFu;
    } else if (rb != 0u) {
        return 1u;
    }
    return g->read_word(b + 0x230u) - g->read_word(a + 0x230u);
}

/* ---- Batch 7: functions that run in an ordinary race (20 functions) ------------------------------------------
 * The clock and the state machine (every racer, every frame), the pad words, the pickup test, a few vector / camera
 * helpers. Same convention as batch 6: every callee is C (called directly) except FixMul (inline, and the one
 * function that passes data to it, RacerPickupCheck, DECLINES when that argument is 6021, before it wrote anything).
 * A function that returns 0 through `int` declined: nothing was written and the original must run. */

#define MMR_CLOCK_MASK   0x80069574u     /* word: bit n set = stopwatch n runs */
#define MMR_CLOCK_BASE   0x80069554u     /* 4 words: value of the stopwatches while stopped */
#define MMR_CLOCK_START  0x80069564u     /* 4 words: free counter when stopwatch n started */
#define MMR_CLOCK_FREE   0x80069584u     /* word: the free running counter */
#define MMR_PAD_HELD     0x80076548u     /* 8 u16: buttons held, one per port */
#define MMR_PAD_NOT_HELD 0x80076568u     /* 8 u16: buttons not held on the previous frame */
#define MMR_PAD_STICKS   0x80076588u     /* 4 bytes per port: left x, left y, right x, right y */
#define MMR_PAD_STICK_DIRS 0x800765B8u   /* 8 u16: directions already decoded by PadStickDecode */
#define MMR_CAMERA_REC   0x800702C0u     /* camera record: position at +0x14 .. +0x1C */
#define MMR_TRANSITION_PHASE 0x800681B4u /* byte: menu transition phase */
#define MMR_PAUSE_FLAG  0x800BDED6u      /* byte: a human has the pause menu open */
#define MMR_PICKUPS     0x80065444u      /* {pointer, count}: 16-byte pickup records (chunk 6) */

/* EXE 0x8004A5A0 ClockNow(id): stopwatch id (0-3): base[id], plus (free - start[id]) while its bit of the run mask
 * is set. An id of 4 or more reaches a `break` in the original: declines (returns 0, nothing written). */
int mmr_clock_now(const MmrGuest* g, uint32_t id, uint32_t* out)
{
    uint32_t v;
    if (id >= 4u)
        return 0;                                     /* sltiu v0,a1,4 ; bne ... ; break */
    v = g->read_word(MMR_CLOCK_BASE + (id << 2));
    if ((g->read_word(MMR_CLOCK_MASK) & (1u << id)) != 0u)
        v += g->read_word(MMR_CLOCK_FREE) - g->read_word(MMR_CLOCK_START + (id << 2));
    *out = v;
    return 1;
}

/* EXE 0x8001A4AC VecScaleXY(out, v, s): out.x = v.x * s >> 12 ; out.y = v.y * s >> 12 ; returns s. Both inputs are
 * read before the first store (out may alias v). */
uint32_t mmr_vec_scale_xy(const MmrGuest* g, uint32_t out, uint32_t v, uint32_t s)
{
    uint32_t x = g->read_word(v), y = g->read_word(v + 4u);
    g->write_word(out, fx12(x, s));
    g->write_word(out + 4u, fx12(y, s));
    return s;
}

/* EXE 0x8001A71C VecLengthSq(v): (x*x >> 12) + (y*y >> 12) + (z*z >> 12), each product cut like VecScale, the sum wraps
 * (`add`, which would trap on overflow on real hardware; the recompiler wraps). */
uint32_t mmr_vec_length_sq(const MmrGuest* g, uint32_t v)
{
    uint32_t x = g->read_word(v), y = g->read_word(v + 4u), z = g->read_word(v + 8u);
    return fx12(x, x) + fx12(y, y) + fx12(z, z);
}

/* EXE 0x80023384 CameraRelative(out, pos): out[i] = pos[i] - camera[i] (camera record 0x800702C0 +0x14 / +0x18 / +0x1C).
 * Per component: load pos, load camera, store (so an out that overlaps pos or the camera record behaves as the
 * original). Returns the last difference. */
uint32_t mmr_camera_relative(const MmrGuest* g, uint32_t out, uint32_t pos)
{
    uint32_t d;
    d = g->read_word(pos);
    d -= g->read_word(MMR_CAMERA_REC + 0x14u);
    g->write_word(out, d);
    d = g->read_word(pos + 4u);
    d -= g->read_word(MMR_CAMERA_REC + 0x18u);
    g->write_word(out + 4u, d);
    d = g->read_word(pos + 8u);
    d -= g->read_word(MMR_CAMERA_REC + 0x1Cu);
    g->write_word(out + 8u, d);
    return d;
}

/* The direction bits of one analog stick pair: byte x (>= 93: 0x20, < -92: 0x80), byte y (>= 93: 0x40, < -92: 0x10). */
static uint32_t stick_dirs(const MmrGuest* g, uint32_t addr)
{
    int32_t x = (int8_t)g->read_byte(addr), y = (int8_t)g->read_byte(addr + 1u);
    uint32_t bits = 0u;
    if (x >= 93)
        bits = 0x20u;
    else if (x < -92)
        bits = 0x80u;
    if (y >= 93)
        bits |= 0x40u;
    else if (y < -92)
        bits |= 0x10u;
    return bits;
}

/* EXE 0x8002CE0C PadStickDirections(pad, edge): the stick bytes of the pad (4 bytes per pad at 0x80076588, index cut
 * to 16 bits) as d-pad bits. Pad 9 = the OR over the 8 pads, and with edge (low byte) != 0 the bits already in any of
 * the 8 u16 of 0x800765B8 are removed; a single pad removes the bits of its own u16 (index NOT cut: pad * 2). Returns the
 * low 16 bits. */
uint32_t mmr_pad_stick_directions(const MmrGuest* g, uint32_t pad, uint32_t edge)
{
    uint32_t bits = 0u, seen = 0u, i;
    if (pad == 9u) {
        for (i = 0; i < 8u; ++i) {
            bits |= stick_dirs(g, MMR_PAD_STICKS + ((i & 0xFFFFu) << 2));
            seen |= g->read_half(MMR_PAD_STICK_DIRS + 2u * i);
        }
        if ((edge & 0xFFu) != 0u)
            bits &= ~seen;
        return bits & 0xFFFFu;
    }
    bits = stick_dirs(g, MMR_PAD_STICKS + ((pad & 0xFFFFu) << 2));
    if ((edge & 0xFFu) != 0u)
        bits &= ~(uint32_t)g->read_half(MMR_PAD_STICK_DIRS + 2u * pad);
    return bits & 0xFFFFu;
}

/* EXE 0x8002CF94 PadButtonsGet(port, mask): buttons held (u16 at 0x80076548 + 2 port), plus PadStickDirections(port,
 * mask & 0xFF) when the port record (0x800764E8 + 4 port) has type 1 in its second half; the bits of the mask give only
 * the new presses (held now AND not held last frame, word 0x80076568), the other bits give the held state. Port 9 ORs the
 * 8 ports. Returns the low 16 bits. */
uint32_t mmr_pad_buttons_get(const MmrGuest* g, uint32_t port, uint32_t mask)
{
    uint32_t acc = 0u, i, held, prev, sel;
    if (port == 9u) {
        for (i = 0; i < 8u; ++i) {
            held = g->read_half(MMR_PAD_HELD + 2u * i);
            if (g->read_half(MMR_PAD_PORT_RECORDS + 4u * i + 2u) == 1u)
                held |= mmr_pad_stick_directions(g, i, mask & 0xFFu);
            prev = g->read_half(MMR_PAD_NOT_HELD + 2u * i);
            sel = held & mask;
            acc |= (prev & sel) | (held & ~mask);
        }
        return acc & 0xFFFFu;
    }
    held = g->read_half(MMR_PAD_HELD + (port << 1));
    if (g->read_half(MMR_PAD_PORT_RECORDS + (port << 2) + 2u) == 1u)
        held |= mmr_pad_stick_directions(g, port, mask & 0xFFu);
    prev = g->read_half(MMR_PAD_NOT_HELD + (port << 1));
    sel = held & mask;
    return ((prev & sel) | (held & ~mask)) & 0xFFFFu;
}

/* EXE 0x8002E568 PlayerButtonsGet(player, mask): PadButtonsGet(port byte 0x80076488[player] (no sign extension, the index
 * is not cut), mask & 0xFFFF) & 0xFFFF. */
uint32_t mmr_player_buttons_get(const MmrGuest* g, uint32_t player, uint32_t mask)
{
    return mmr_pad_buttons_get(g, g->read_byte(MMR_PLAYER_PORT_TABLE + player), mask & 0xFFFFu) & 0xFFFFu;
}

/* EXE 0x8002FCA0 CircuitCurrent(): c = state word +4 bits 0-5. State word +0xC bit 1 clear: c below 41 stays, else 12.
 * Bit 1 set: c >= 41 gives 12; else with mode (bits 6-8) below 4 the remap table 0x80067FB8[c], else c. */
uint32_t mmr_circuit_current(const MmrGuest* g)
{
    uint32_t w4 = g->read_word(MMR_STATE_BASE + 4u), wc = g->read_word(MMR_STATE_BASE + 0xCu);
    uint32_t c = w4 & 0x3Fu;
    if (((wc >> 1) & 1u) == 0u)
        return c < 41u ? c : 12u;
    if (c >= 41u)
        return 12u;
    if (((w4 >> 6) & 7u) < 4u)
        return g->read_word(MMR_FEATURE_CAP_TABLE + 4u * c);
    return c;
}

/* EXE 0x80053410 StateCount(ctx, state): how many of the [ctx] & 0xFFF slots (12-byte entries at [ctx+4]) are in that
 * state (bits 7-13 of the entry, compared with the full 32-bit argument). */
uint32_t mmr_state_count(const MmrGuest* g, uint32_t ctx, uint32_t state)
{
    uint32_t n = g->read_word(ctx) & 0xFFFu, count = 0u, i, e;
    uint32_t p;
    if (n == 0u)
        return 0u;
    p = g->read_word(ctx + 4u);
    for (i = 0; (int32_t)i < (int32_t)n; ++i, p += 12u) {
        e = g->read_word(p);
        if (((e >> 7) & 0x7Fu) == state)
            ++count;
    }
    return count;
}

/* EXE 0x80053468 StateElapsed(ctx): ClockNow(clock id = [ctx] bits 24-27) - [entry+4] of the slot being run (bits 12-23).
 * Declines when the clock id is 4 or more (ClockNow breaks). */
int mmr_state_elapsed(const MmrGuest* g, uint32_t ctx, uint32_t* out)
{
    uint32_t w = g->read_word(ctx), entry = g->read_word(ctx + 4u) + ((w >> 12) & 0xFFFu) * 12u, now;
    if (!mmr_clock_now(g, (w >> 24) & 0xFu, &now))
        return 0;
    *out = now - g->read_word(entry + 4u);
    return 1;
}

/* EXE 0x800534B8 StateTimeLeft(ctx): of the slot being run: entry bit 30 set: 0x7FFFFFFF (no deadline); priority bits
 * 21-23 not 0: 0; else [entry+8] - ClockNow(clock id). Declines on a clock id of 4 or more, only on that last path. */
int mmr_state_time_left(const MmrGuest* g, uint32_t ctx, uint32_t* out)
{
    uint32_t w = g->read_word(ctx), entry = g->read_word(ctx + 4u) + ((w >> 12) & 0xFFFu) * 12u;
    uint32_t e = g->read_word(entry), now;
    if (((e >> 30) & 1u) != 0u) {
        *out = 0x7FFFFFFFu;
        return 1;
    }
    if (((e >> 21) & 7u) != 0u) {
        *out = 0u;
        return 1;
    }
    if (!mmr_clock_now(g, (w >> 24) & 0xFu, &now))
        return 0;
    *out = g->read_word(entry + 8u) - now;
    return 1;
}

/* EXE 0x80053570 StateFirstOfState(ctx): 1 when no lower slot (0 .. slot being run - 1) is in the same state as the slot
 * being run (the slot index is re-read every pass), else 0. */
uint32_t mmr_state_first_of_state(const MmrGuest* g, uint32_t ctx)
{
    uint32_t mine = mmr_state_get(g, ctx, (g->read_word(ctx) >> 12) & 0xFFFu), i = 0u;
    if (((g->read_word(ctx) >> 12) & 0xFFFu) == 0u)
        return 1u;
    do {
        if (mmr_state_get(g, ctx, i++) == mine)
            return 0u;
    } while ((int32_t)i < (int32_t)((g->read_word(ctx) >> 12) & 0xFFFu));
    return 1u;
}

/* EXE 0x80053608 StateSlotsInSync(ctx): 0 when a slot above the one being run is in the same state as it, else 1 (the
 * symbol note says the opposite; the code is what this follows). The slot count is re-read every pass. */
uint32_t mmr_state_slots_in_sync(const MmrGuest* g, uint32_t ctx)
{
    uint32_t w = g->read_word(ctx), mine = mmr_state_get(g, ctx, (w >> 12) & 0xFFFu), i;
    w = g->read_word(ctx);
    i = ((w >> 12) & 0xFFFu) + 1u;
    if (!((int32_t)i < (int32_t)(w & 0xFFFu)))
        return 1u;
    do {
        if (mmr_state_get(g, ctx, i++) == mine)
            return 0u;
    } while ((int32_t)i < (int32_t)(g->read_word(ctx) & 0xFFFu));
    return 1u;
}

/* EXE 0x80052B7C StateSlotEvent(ctx, slot, event, priority): entry = [ctx+4] + 12 slot; refused (0) when the priority is not
 * above the queued one (entry bits 21-23). Event 1 queues the previous state (bits 0-6), event 2 queues the current state
 * again (bits 7-13); another event is looked up in the rule list [ctx+8] ({u8 event, from state, from group, to state}, 255 =
 * any, a word of -1 ends): the first rule whose event, state (bits 7-13) and group (bits 24-29) match queues its target.
 * Queueing = priority into bits 21-23, target into bits 14-20 (stored twice, as the original does). Returns 1 / 0. */
uint32_t mmr_state_slot_event(const MmrGuest* g, uint32_t ctx, uint32_t slot, uint32_t event, uint32_t prio)
{
    uint32_t t0 = g->read_word(ctx + 4u) + slot * 12u;
    uint32_t e = g->read_word(t0), queued = (e >> 21) & 7u, w, rules, p, cur, group;
    if (prio <= queued)
        return 0u;
    if (event == 1u || event == 2u) {
        w = (e & 0xFF1FFFFFu) | ((prio & 7u) << 21);
        cur = (event == 1u) ? (w & 0x7Fu) : ((w >> 7) & 0x7Fu);
        g->write_word(t0, (w & 0xFFE03FFFu) | (cur << 14));
        return 1u;
    }
    cur = (e >> 7) & 0x7Fu;
    group = (e >> 24) & 0x3Fu;
    rules = g->read_word(ctx + 8u);
    if (g->read_word(rules) == 0xFFFFFFFFu)
        return 0u;
    p = rules;
    do {
        if (g->read_byte(p) == event) {
            uint32_t from = g->read_byte(p + 1u), fgroup = g->read_byte(p + 2u);
            if ((from == 255u || from == cur) && (fgroup == 255u || fgroup == group)) {
                uint32_t a = g->read_word(t0);
                a = (a & 0xFF1FFFFFu) | ((prio & 7u) << 21);
                g->write_word(t0, a);
                g->write_word(t0, (a & 0xFFE03FFFu) | ((uint32_t)(g->read_byte(p + 3u) & 0x7Fu) << 14));
                return 1u;
            }
        }
        p += 4u;
    } while (g->read_word(p) != 0xFFFFFFFFu);
    return 0u;
}

/* EXE 0x800532A0 StateMachineRequest(ctx, slot, event, priority): slot -1 = every slot ([ctx] & 0xFFF, re-read each pass):
 * 1 when all accepted the event, else 0; any other slot: StateSlotEvent(...) & 0xFF. */
uint32_t mmr_state_machine_request(const MmrGuest* g, uint32_t ctx, uint32_t slot, uint32_t event, uint32_t prio)
{
    uint32_t all = 1u, i;
    if (slot != 0xFFFFFFFFu)
        return mmr_state_slot_event(g, ctx, slot, event, prio) & 0xFFu;
    if ((g->read_word(ctx) & 0xFFFu) == 0u)
        return 1u;
    i = 0u;
    do {
        if ((mmr_state_slot_event(g, ctx, i, event, prio) & 0xFFu) == 0u)
            all = 0u;
        ++i;
    } while ((int32_t)i < (int32_t)(g->read_word(ctx) & 0xFFFu));
    return all;
}

/* EXE 0x8003419C TransitionActive(): byte 0x800681B4 not 0. */
uint32_t mmr_transition_active(const MmrGuest* g)
{
    return g->read_byte(MMR_TRANSITION_PHASE) != 0u ? 1u : 0u;
}

/* GAME.BIN 0x8009DE60 PauseFlagGet(): the byte 0x800BDED6. */
uint32_t mmr_pause_flag_get(const MmrGuest* g)
{
    return g->read_byte(MMR_PAUSE_FLAG);
}

/* GAME.BIN 0x800A44E8 RacerControlState(racer, event, priority): 0 unless RacerIsRacing(racer); else
 * StateMachineRequest(0x800BE434, u16 [racer+0x336], event, priority) & 0xFF. */
uint32_t mmr_racer_control_state(const MmrGuest* g, uint32_t racer, uint32_t event, uint32_t prio)
{
    if ((mmr_racer_is_racing(g, racer) & 0xFFu) == 0u)
        return 0u;
    return mmr_state_machine_request(g, MMR_RACE_STATE_CTX, g->read_half(racer + 0x336u), event, prio) & 0xFFu;
}

/* GAME.BIN 0x800A448C RacerControlStateLow(racer, event): RacerControlState with priority 1. */
uint32_t mmr_racer_control_state_low(const MmrGuest* g, uint32_t racer, uint32_t event)
{
    return mmr_racer_control_state(g, racer, event, 1u);
}

/* EXE 0x80029D48 RacerPickupCheck(racer): the first pickup record (16 bytes at [0x80065444], count [0x80065448]) that is
 * not kind 3, not taken (u16 +0xC bit 0) and within 163 of the racer in z (|s16 +4 - [racer+0x18C] / 32| < 163, or
 * |s16 +4 - [racer+0x1A4]| < 163) and whose squared x / y distance to ([racer+0x184] / 32, [racer+0x188] / 32) is below
 * 163 * 163 (FixMul): marks it taken (+0xC bit 0), stamps +8 with the race clock (ClockNow(1)), minus 1800 unless the racer
 * item nibbles allow it or the kind is 12..21; returns the kind (+6), or 0 for a kind 12..21 in a race mode other than
 * 0 / 1, and 0 when nothing was found, no table, or race mode 3. DECLINES (nothing written) when a FixMul first argument
 * is 6021. */
int mmr_racer_pickup_check(const MmrGuest* g, uint32_t racer, uint32_t* out)
{
    uint32_t now, cx, cy, cz, z2, i, rec, kind, d, a, b, c, mode;
    int32_t t;
    (void)mmr_clock_now(g, 1u, &now);
    t = (int32_t)g->read_word(racer + 0x184u);
    cx = (uint32_t)((t < 0 ? t + 31 : t) >> 5);
    t = (int32_t)g->read_word(racer + 0x188u);
    cy = (uint32_t)((t < 0 ? t + 31 : t) >> 5);
    t = (int32_t)g->read_word(racer + 0x18Cu);
    cz = (uint32_t)((t < 0 ? t + 31 : t) >> 5);
    z2 = g->read_word(racer + 0x1A4u);
    if (g->read_word(MMR_PICKUPS) == 0u) {
        *out = 0u;
        return 1;
    }
    if (((g->read_word(MMR_RACE_FLAGS) >> 6) & 7u) == 3u) {
        *out = 0u;
        return 1;
    }
    for (i = 0u; i < g->read_word(MMR_PICKUPS + 4u); ++i) {      /* the count is re-read every pass */
        rec = g->read_word(MMR_PICKUPS) + 16u * i;
        if (g->read_byte(rec + 6u) == 3u || (g->read_half(rec + 0xCu) & 1u) != 0u)
            continue;
        d = (uint32_t)(int32_t)(int16_t)g->read_half(rec + 4u);
        if (!(((int32_t)(d - cz) >= 0 ? (int32_t)(d - cz) : (int32_t)(cz - d)) < 163)) {
            rec = g->read_word(MMR_PICKUPS) + 16u * i;
            d = (uint32_t)(int32_t)(int16_t)g->read_half(rec + 4u);
            if (!(((int32_t)(d - z2) >= 0 ? (int32_t)(d - z2) : (int32_t)(z2 - d)) < 163))
                continue;
        }
        rec = g->read_word(MMR_PICKUPS) + 16u * i;
        a = (uint32_t)(int32_t)(int16_t)g->read_half(rec) - cx;
        if (a == MMR_GRAVITY_ARG)
            return 0;
        b = fixmul(a, a);
        rec = g->read_word(MMR_PICKUPS) + 16u * i;
        c = (uint32_t)(int32_t)(int16_t)g->read_half(rec + 2u) - cy;
        if (c == MMR_GRAVITY_ARG)
            return 0;
        b += fixmul(c, c);
        if (!((int32_t)b < (int32_t)fixmul(163u, 163u)))
            continue;
        mode = g->read_word(racer + 0x2A0u);
        rec = g->read_word(MMR_PICKUPS) + 16u * i;
        if ((int32_t)(mode & 0xFu) < (int32_t)((mode >> 4) & 0xFu) || (uint32_t)(g->read_byte(rec + 6u) - 12u) < 10u)
            g->write_word(rec + 8u, now);
        else
            g->write_word(rec + 8u, now - 1800u);
        rec = g->read_word(MMR_PICKUPS) + 16u * i;
        g->write_half(rec + 0xCu, (uint16_t)(g->read_half(rec + 0xCu) | 1u));
        rec = g->read_word(MMR_PICKUPS) + 16u * i;
        kind = g->read_byte(rec + 6u);
        if ((uint32_t)(kind - 12u) < 10u) {
            mode = (g->read_word(MMR_RACE_FLAGS) >> 6) & 7u;
            if (mode != 0u && mode != 1u) {
                *out = 0u;
                return 1;
            }
        }
        rec = g->read_word(MMR_PICKUPS) + 16u * i;
        *out = g->read_byte(rec + 6u);
        return 1;
    }
    *out = 0u;
    return 1;
}

/* ---- Batch 8: instances and nodes (show / hide / rotation), racer visibility, tweens, vibration, pad and sound words ------- */

#define MMR_VOICE_RECORDS   0x80078EF8u  /* 28-byte sound voice records (24): u16 +0 volume, u8 +0x17 flags, word +0x18 owner */
#define MMR_PORT_RECORDS    0x80078DE8u  /* 16-byte port records: motor bytes +0 / +1, end time +8, start time +0xC */
#define MMR_BLUR_STATE      0x800BDD58u  /* word: 1 while the motion blur runs */
#define MMR_RUMBLE_TABLE    0x800BF050u  /* GAME.BIN: one word per rumble line (read at run time, never copied here) */
#define MMR_TRANSITION_RESULT 0x800681B0u /* word stored by TransitionStart */
#define MMR_RUMBLE_ENABLE   0x80065DABu  /* byte: bit n set = player slot n has vibration on (state block + 0x39F) */

static uint32_t sext16(uint32_t v)
{
    return (uint32_t)(int32_t)(int16_t)v;
}

/* EXE 0x800268A8 InstanceSetRotation(inst, a, b, c): when bit 0 of the u16 +0x38 (up vector in use) is set, only c is
 * stored (s16 +0x10); else a, b, c at +0x10 / +0x12 / +0x14. Then bit 0 of the u16 at [inst+4]+0x52 is cleared (pointer
 * read after the stores). Returns inst. */
uint32_t mmr_instance_set_rotation(const MmrGuest* g, uint32_t inst, uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t node, v;
    if ((g->read_half(inst + 0x38u) & 1u) != 0u) {
        g->write_half(inst + 0x10u, (uint16_t)c);
    } else {
        g->write_half(inst + 0x10u, (uint16_t)a);
        g->write_half(inst + 0x12u, (uint16_t)b);
        g->write_half(inst + 0x14u, (uint16_t)c);
    }
    node = g->read_word(inst + 4u);
    v = g->read_half(node + 0x52u) & 0xFFFEu;
    g->write_half(node + 0x52u, (uint16_t)v);
    return inst;
}

/* EXE 0x800268F0 InstanceSetUpVector(inst, x, y, z): s16 +0x12 / +0x14 / +0x16 = x, y, z; bit 0 of the u16 +0x38 set (read
 * before the stores). Returns inst. */
uint32_t mmr_instance_set_up_vector(const MmrGuest* g, uint32_t inst, uint32_t x, uint32_t y, uint32_t z)
{
    uint32_t flags = g->read_half(inst + 0x38u);
    g->write_half(inst + 0x12u, (uint16_t)x);
    g->write_half(inst + 0x14u, (uint16_t)y);
    g->write_half(inst + 0x16u, (uint16_t)z);
    g->write_half(inst + 0x38u, (uint16_t)(flags | 1u));
    return inst;
}

/* EXE 0x80026984 InstanceHide(inst): u16 +0x38 bit 4 cleared (the node pointer [inst+4] is read before that store), then
 * u16 +0x50 of the node gets bit 1 (read after the store). Returns the new node flags. */
uint32_t mmr_instance_hide(const MmrGuest* g, uint32_t inst)
{
    uint32_t flags = g->read_half(inst + 0x38u), node = g->read_word(inst + 4u), v;
    g->write_half(inst + 0x38u, (uint16_t)(flags & 0xFFEFu));
    v = g->read_half(node + 0x50u) | 2u;
    g->write_half(node + 0x50u, (uint16_t)v);
    return v;
}

/* EXE 0x800269A8 InstanceShow(inst): u16 +0x38 bit 4 set (node pointer read before the store), then bit 1 of the node's
 * u16 +0x50 cleared. Returns the new node flags. */
uint32_t mmr_instance_show(const MmrGuest* g, uint32_t inst)
{
    uint32_t flags = g->read_half(inst + 0x38u), node = g->read_word(inst + 4u), v;
    g->write_half(inst + 0x38u, (uint16_t)(flags | 0x10u));
    v = g->read_half(node + 0x50u) & 0xFFFDu;
    g->write_half(node + 0x50u, (uint16_t)v);
    return v;
}

/* EXE 0x80026EB8 NodeHide(node): a null node does nothing and leaves v0 as the caller had it (returns 0, the override must
 * not touch v0); else u16 +0x50 |= 2, v0 = the new value (returns 1, *v0 set). Never declines. */
int mmr_node_hide(const MmrGuest* g, uint32_t node, uint32_t* v0)
{
    uint32_t v;
    if (node == 0u)
        return 0;
    v = g->read_half(node + 0x50u) | 2u;
    g->write_half(node + 0x50u, (uint16_t)v);
    *v0 = v;
    return 1;
}

/* EXE 0x80026ED8 NodeShow(node): the same with bit 1 cleared. */
int mmr_node_show(const MmrGuest* g, uint32_t node, uint32_t* v0)
{
    uint32_t v;
    if (node == 0u)
        return 0;
    v = g->read_half(node + 0x50u) & 0xFFFDu;
    g->write_half(node + 0x50u, (uint16_t)v);
    *v0 = v;
    return 1;
}

/* EXE 0x80038830 RacerSetRotation(racer, rx, ry, yaw): no model ([racer+0x2E4] = 0): returns 0, nothing written. Else
 * InstanceSetRotation(model, s16 rx, s16 ry, s16 yaw) (jal), then u16 racer+0x13E = yaw; returns the racer. */
uint32_t mmr_racer_set_rotation(const MmrGuest* g, uint32_t racer, uint32_t rx, uint32_t ry, uint32_t yaw)
{
    uint32_t inst = g->read_word(racer + 0x2E4u);
    if (inst == 0u)
        return 0u;
    mmr_instance_set_rotation(g, inst, sext16(rx), sext16(ry), sext16(yaw));
    g->write_half(racer + 0x13Eu, (uint16_t)yaw);
    return racer;
}

/* EXE 0x80038DB4 RacerShowAll(racer): null racer: nothing, v0 untouched (returns 0). Else +0x31C |= 0x20 (the model pointer
 * +0x2E4 is read before that store), InstanceShow(+0x2E4) if set, NodeShow(+0x30C) if set, then the second instance +0x2E8 if
 * set: InstanceShow when +0x320 bit 30 else InstanceHide (every pointer is read after the previous callee ran); +0x324 |= 1,
 * v0 = that new word (returns 1). */
int mmr_racer_show_all(const MmrGuest* g, uint32_t racer, uint32_t* v0)
{
    uint32_t flags, inst, node, d;
    if (racer == 0u)
        return 0;
    flags = g->read_word(racer + 0x31Cu);
    inst = g->read_word(racer + 0x2E4u);
    g->write_word(racer + 0x31Cu, flags | 0x20u);
    if (inst != 0u)
        mmr_instance_show(g, inst);
    node = g->read_word(racer + 0x30Cu);
    if (node != 0u)
        (void)mmr_node_show(g, node, &d);
    inst = g->read_word(racer + 0x2E8u);
    if (inst != 0u) {
        if (((g->read_word(racer + 0x320u) >> 30) & 1u) != 0u)
            mmr_instance_show(g, inst);
        else
            mmr_instance_hide(g, inst);
    }
    *v0 = g->read_word(racer + 0x324u) | 1u;
    g->write_word(racer + 0x324u, *v0);
    return 1;
}

/* EXE 0x80038E5C RacerHideAll(racer): the mirror image: +0x31C &= ~0x20, InstanceHide(+0x2E4), NodeHide(+0x30C),
 * InstanceHide(+0x2E8), +0x324 &= ~1; null racer: nothing, v0 untouched (returns 0). */
int mmr_racer_hide_all(const MmrGuest* g, uint32_t racer, uint32_t* v0)
{
    uint32_t flags, inst, node, d;
    if (racer == 0u)
        return 0;
    flags = g->read_word(racer + 0x31Cu);
    inst = g->read_word(racer + 0x2E4u);
    g->write_word(racer + 0x31Cu, flags & 0xFFFFFFDFu);
    if (inst != 0u)
        mmr_instance_hide(g, inst);
    node = g->read_word(racer + 0x30Cu);
    if (node != 0u)
        (void)mmr_node_hide(g, node, &d);
    inst = g->read_word(racer + 0x2E8u);
    if (inst != 0u)
        mmr_instance_hide(g, inst);
    *v0 = g->read_word(racer + 0x324u) & 0xFFFFFFFEu;
    g->write_word(racer + 0x324u, *v0);
    return 1;
}

/* EXE 0x8003A784 TweenSet16(tween, value): u16 +0xC = value, byte +0xE = 0, the word +0xC is read back, u16 +8 and +0xA =
 * value, words +4 and +0 = 0, then word +0xC = the word read masked with 0x00FFFFFF (the curve nibbles cleared). Returns the
 * masked word. */
uint32_t mmr_tween_set16(const MmrGuest* g, uint32_t tween, uint32_t value)
{
    uint32_t w;
    g->write_half(tween + 0xCu, (uint16_t)value);
    g->write_byte(tween + 0xEu, 0u);
    w = g->read_word(tween + 0xCu);
    g->write_half(tween + 8u, (uint16_t)value);
    g->write_half(tween + 0xAu, (uint16_t)value);
    g->write_word(tween + 4u, 0u);
    g->write_word(tween, 0u);
    w = (w & 0xF0FFFFFFu) & 0x0FFFFFFFu;
    g->write_word(tween + 0xCu, w);
    return w;
}

/* EXE 0x8003AA38 ColorTweenSet(tween, rgb): three bytes of rgb copied to +8 / +0xC / +0x10 (rgb re-read for every copy: a
 * copy that overlaps rgb changes the next one), bytes +0xB, +0xF, +0x13 = 0, words +4 and +0 = 0. Returns the first byte of the
 * last read, sign extended. */
uint32_t mmr_color_tween_set(const MmrGuest* g, uint32_t tween, uint32_t rgb)
{
    uint32_t dst, r = 0u, gr, b;
    for (dst = 8u; dst <= 0x10u; dst += 4u) {
        r = g->read_byte(rgb);
        gr = g->read_byte(rgb + 1u);
        b = g->read_byte(rgb + 2u);
        g->write_byte(tween + dst, (uint8_t)r);
        g->write_byte(tween + dst + 1u, (uint8_t)gr);
        g->write_byte(tween + dst + 2u, (uint8_t)b);
    }
    r = (uint32_t)(int32_t)(int8_t)r;
    g->write_byte(tween + 0xBu, 0u);
    g->write_byte(tween + 0xFu, 0u);
    g->write_byte(tween + 0x13u, 0u);
    g->write_word(tween + 4u, 0u);
    g->write_word(tween, 0u);
    return r;
}

/* EXE 0x800341AC TransitionResult(): the word 0x800681B0. The original first tests the address of TransitionActive
 * (a link-time constant, never 0) and would return 2 otherwise: that path cannot run. */
uint32_t mmr_transition_result(const MmrGuest* g)
{
    return g->read_word(MMR_TRANSITION_RESULT);
}

/* EXE 0x80033C5C PointInTriangle2D(point, tri): 1 when the (x +0, y +4) point is on the inner side of all three edges of the
 * triangle of 12-byte vertices (x +0, y +4), (+12, +16), (+24, +28): each edge is a comparison of two 32-bit products
 * (products cut to 32 bits, compared signed, strictly: a point exactly on an edge gives 0, so the edges are OUTSIDE; the
 * symbol note says included). */
uint32_t mmr_point_in_triangle_2d(const MmrGuest* g, uint32_t point, uint32_t tri)
{
    uint32_t y0 = g->read_word(tri + 4u), px = g->read_word(point), x0 = g->read_word(tri), y1 = g->read_word(tri + 0x10u);
    uint32_t a, b, x1, py, y2, x2;
    a = (y1 - y0) * (px - x0);
    x1 = g->read_word(tri + 0xCu);
    py = g->read_word(point + 4u);
    b = (x1 - x0) * (py - y0);
    if (!((int32_t)b < (int32_t)a))
        return 0u;
    y2 = g->read_word(tri + 0x1Cu);
    a = (y2 - y1) * (px - x1);
    x2 = g->read_word(tri + 0x18u);
    b = (x2 - x1) * (py - y1);
    if (!((int32_t)b < (int32_t)a))
        return 0u;
    a = (y0 - y2) * (px - x2);
    b = (x0 - x2) * (py - y2);
    return (int32_t)b < (int32_t)a ? 1u : 0u;
}

/* EXE 0x8002D0DC PadButtonsAllPorts(pad, edge): pad 9: the OR of the 8 held words 0x80076548; with edge != 0 (whole word)
 * only the buttons held on a port AND new (not held last frame, 0x80076568) on ANY port: OR of held[i] & (OR of
 * new[i] & held[i]). Any other pad: its own held word (index pad * 2, not cut), or held & not-held-last-frame with edge.
 * Low 16 bits. (The symbol note says other pads return 0: the code returns their word.) */
uint32_t mmr_pad_buttons_all_ports(const MmrGuest* g, uint32_t pad, uint32_t edge)
{
    uint32_t i, any = 0u, acc = 0u;
    if (pad == 9u) {
        if (edge != 0u) {
            for (i = 0u; i < 8u; ++i)
                any |= g->read_half(MMR_PAD_NOT_HELD + 2u * i) & g->read_half(MMR_PAD_HELD + 2u * i);
            for (i = 0u; i < 8u; ++i)
                acc |= g->read_half(MMR_PAD_HELD + 2u * i) & any;
        } else {
            for (i = 0u; i < 8u; ++i)
                acc |= g->read_half(MMR_PAD_HELD + 2u * i);
        }
        return acc & 0xFFFFu;
    }
    acc = g->read_half(MMR_PAD_HELD + (pad << 1));
    if (edge == 0u)
        return acc;
    return g->read_half(MMR_PAD_NOT_HELD + (pad << 1)) & acc;
}

/* EXE 0x8004667C SoundVoiceSetParam(owner, voice, value): voice >= 24 (unsigned): -1. Voice record 0x80078EF8 + 28 voice: owner
 * word +0x18 must equal owner unless owner is 0, and byte +0x17 bit 4 must be set, else -1; then u16 +0 = value, returns voice. */
uint32_t mmr_sound_voice_set_param(const MmrGuest* g, uint32_t owner, uint32_t voice, uint32_t value)
{
    uint32_t rec;
    if (voice >= 24u)
        return 0xFFFFFFFFu;
    rec = MMR_VOICE_RECORDS + voice * 28u;
    if (g->read_word(rec + 0x18u) != owner && owner != 0u)
        return 0xFFFFFFFFu;
    if ((g->read_byte(rec + 0x17u) & 0x10u) == 0u)
        return 0xFFFFFFFFu;
    g->write_half(rec, (uint16_t)value);
    return voice;
}

/* EXE 0x80044840 VibrationSet(motors, port): port record 0x80078DE8 + 16 * s16 port: byte +0 = motors >> 8, byte +1 = motors.
 * Returns motors >> 8 (the full logical shift). */
uint32_t mmr_vibration_set(const MmrGuest* g, uint32_t motors, uint32_t port)
{
    uint32_t rec = MMR_PORT_RECORDS + (uint32_t)((int32_t)(port << 16) >> 12);
    g->write_byte(rec, (uint8_t)(motors >> 8));
    g->write_byte(rec + 1u, (uint8_t)motors);
    return motors >> 8;
}

/* EXE 0x80044864 VibrationStart(motors, player, ms): starts when no pulse runs (VibrationIsOn(s16 player) is 0), or when a pulse
 * runs and both: the word at ABSOLUTE ADDRESS 8 (the original reads `8(s1)` with s1 still 0, not the port record) is not below
 * ClockNow(1), and (that word - ClockNow(1)) < s16 ms. Start: port record of PlayerPort(s16 player): bytes +0 / +1 = motors
 * >> 8 / motors, word +8 = ClockNow(1) + s16 ms (stored before the second clock read), word +0xC = ClockNow(1). v0 = that last
 * clock value, 0 when it does not start. */
uint32_t mmr_vibration_start(const MmrGuest* g, uint32_t motors, uint32_t player, uint32_t ms)
{
    uint32_t p = sext16(player), now, rec, start = 0u;
    if ((mmr_vibration_is_on(g, p) & 0xFFu) == 0u) {
        start = 1u;
    } else {
        (void)mmr_clock_now(g, 1u, &now);
        if (!((int32_t)g->read_word(8u) < (int32_t)now)) {
            (void)mmr_clock_now(g, 1u, &now);
            if ((int32_t)(g->read_word(8u) - now) < (int32_t)sext16(ms))
                start = 1u;
        }
    }
    if (!start)
        return 0u;
    rec = MMR_PORT_RECORDS + (uint32_t)((int32_t)((mmr_player_port(g, p) & 0xFFu) << 16) >> 12);
    g->write_byte(rec, (uint8_t)(motors >> 8));
    g->write_byte(rec + 1u, (uint8_t)motors);
    (void)mmr_clock_now(g, 1u, &now);
    g->write_word(rec + 8u, now + sext16(ms));
    (void)mmr_clock_now(g, 1u, &now);
    g->write_word(rec + 0xCu, now);
    return now;
}

/* EXE 0x8003917C RacerRumbleRaw(racer, motors, ms): v0 is whatever ends it: racer +0x31C & 0x401 non zero (busy: the delay slot of
 * that branch has loaded 0x80060000 into v0), the word +0x3C of the player record 0x80065A0C + 48 * u16 racer+0x336 when it is
 * not 0 (pad lock), 0 when bit (slot & 31) of the byte 0x80065DAB is clear; else VibrationStart(s16 motors,
 * u16 racer+0x334 >> 8, s16 ms) and its v0. No null test. */
uint32_t mmr_racer_rumble_raw(const MmrGuest* g, uint32_t racer, uint32_t motors, uint32_t ms)
{
    uint32_t v = g->read_word(racer + 0x31Cu) & 0x401u, slot, rec;
    if (v != 0u)
        return 0x80060000u;
    slot = g->read_half(racer + 0x336u);
    rec = MMR_PLAYER_RECORDS + slot * 48u;
    v = g->read_word(rec + 0x3Cu);
    if (v != 0u)
        return v;
    if (((g->read_byte(MMR_RUMBLE_ENABLE) >> (slot & 31u)) & 1u) == 0u)
        return 0u;
    return mmr_vibration_start(g, sext16(motors), g->read_half(racer + 0x334u) >> 8, sext16(ms));
}

/* GAME.BIN 0x800B3B70 RacerRumble(racer, line): null racer: v0 untouched (returns 0). Else the same gates as the raw one (busy:
 * v0 = 0x80060000, pad lock: that word, bit clear: 0), but the bit tested is (s8 byte +0x4A of the player record) & 31; then the
 * table word t = [0x800BF050 + 4 line]: VibrationStart(((t & 1) << 8) | ((t >> 1) & 0xFF), u16 racer+0x334 >> 8,
 * s16 of bits 9..24 of t). Returns 1 with *v0. */
int mmr_racer_rumble(const MmrGuest* g, uint32_t racer, uint32_t line, uint32_t* v0)
{
    uint32_t v, rec, t;
    if (racer == 0u)
        return 0;
    v = g->read_word(racer + 0x31Cu) & 0x401u;
    if (v != 0u) {
        *v0 = 0x80060000u;
        return 1;
    }
    rec = MMR_PLAYER_RECORDS + g->read_half(racer + 0x336u) * 48u;
    v = g->read_word(rec + 0x3Cu);
    if (v != 0u) {
        *v0 = v;
        return 1;
    }
    v = g->read_byte(MMR_RUMBLE_ENABLE);
    if (((v >> ((uint32_t)(int32_t)(int8_t)g->read_byte(rec + 0x4Au) & 31u)) & 1u) == 0u) {
        *v0 = 0u;
        return 1;
    }
    t = g->read_word(MMR_RUMBLE_TABLE + (line << 2));
    *v0 = mmr_vibration_start(g, ((t & 1u) << 8) | ((t >> 1) & 0xFFu), g->read_half(racer + 0x334u) >> 8,
                              (uint32_t)((int32_t)(t << 7) >> 16));
    return 1;
}

/* GAME.BIN 0x8009A9EC MotionBlurSet(on): low byte of the argument 0: the blur word 0x800BDD58 = 0, v0 = 0x800C0000 (the
 * leftover of the address build); else the word is set to 1 when it was 0, v0 = 1. */
uint32_t mmr_motion_blur_set(const MmrGuest* g, uint32_t on)
{
    if ((on & 0xFFu) == 0u) {
        g->write_word(MMR_BLUR_STATE, 0u);
        return 0x800C0000u;
    }
    if (g->read_word(MMR_BLUR_STATE) == 0u)
        g->write_word(MMR_BLUR_STATE, 1u);
    return 1u;
}

/* ---- Batch 9: animation, state machine init, split pad buttons, fixed-point math, camera presets, vibration power budget,
 * text lookup, menu item setup, two empty racer hooks, the motion blur packets, ghost arming. ---- */

#define MMR_ARCSIN_TABLE    0x80015CBCu  /* u16, 4097 entries: angle (4096 per turn) of a sine 0..4096 */
#define MMR_SPLIT_MASKS_1   0x80065804u  /* 6 u16: button masks of the left half of a split pad */
#define MMR_SPLIT_MASKS_2   0x80065810u  /* 6 u16: button masks of the right half */
#define MMR_SPLIT_RESULTS   0x800657F8u  /* 6 u16: the button each mask turns into */
#define MMR_CAMERA_PRESET   0x8006FFACu  /* word: current camera preset */
#define MMR_CAMERA_TARGETS  0x800700B0u  /* 36-byte preset records: target position +0 +4 +8, screen centre +32 */
#define MMR_CAMERA_BLENDS   0x80070000u  /* word +0 / +0x1C / +0x38: blend time of the x / y / z target */
#define MMR_POWER_USED      0x80078DC4u  /* u16: vibration power budget in use (limit 60) */
#define MMR_TEXT_COUNT      0x800698D6u  /* u16: texts per language */
#define MMR_TEXT_LANGUAGE   0x800698D4u  /* byte: language */
#define MMR_TEXT_TABLE      0x800698D0u  /* pointer: text pointers, language-major */
#define MMR_TEXT_MISSING    0x80064570u  /* what TextGet returns for an id out of range */
#define MMR_BLUR_ENV        0x800BDDB4u  /* GAME.BIN: pointer to the display environment record */
#define MMR_PACKET_PTR      0x80068AFCu  /* word: next free packet of the pool */
#define MMR_PACKET_COUNT    0x80068B00u  /* word: packets allocated */
#define MMR_DRAW_CTX        0x8007924Cu  /* draw context: +4 buffer record, +8 pool limit, +0xC / +0xE width / height (s16) */
#define MMR_GHOST_REC       0x800BF9B0u  /* GAME.BIN: pointer to the recording buffer A; +4 = 0x800BF9B4 holds the ghost buffer B */

/* EXE 0x80024B78 AnimPlay(anim, index, force, fps): returns 1 when the animation (re)starts, else 0. anim +8 = animation set,
 * set +0x208 bit 1 = the set has tracks (else only the "playing" flag u16 +0x38 bit 5 is cleared); an index at or past the
 * count [set+0x20C], or whose entry (table [set], 4 bytes per animation) has a zero byte at +2, becomes the default [anim+0x44].
 * The same animation without force only refreshes the speed bits (18-24 of +0x38); an animation whose flag byte +3 bit 0
 * is set is not left unless forced. A start sets the speed and the playing flag, zeroes +0x4A / +0x4E / +0x4C, stamps +0x54 / +0x58
 * with ClockNow(1), +0x40 = old +0x44, +0x3C = index, and loads the first frame data (+0x48, +0x50, +0x52 from the track tables). */
uint32_t mmr_anim_play(const MmrGuest* g, uint32_t anim, uint32_t index, uint32_t force, uint32_t fps)
{
    uint32_t set = g->read_word(anim + 8u), tab, cur, w, now = 0u, old, frame, a0, v;
    if ((g->read_word(set + 0x208u) & 2u) == 0u) {
        g->write_half(anim + 0x38u, (uint16_t)(g->read_half(anim + 0x38u) & 0xFFDFu));
        return 0u;
    }
    if (!(index < g->read_word(set + 0x20Cu)))
        index = g->read_word(anim + 0x44u);
    tab = g->read_word(set);
    if (g->read_byte(tab + (index << 2) + 2u) == 0u)
        index = g->read_word(anim + 0x44u);
    cur = g->read_word(anim + 0x3Cu);
    if (cur == index && (force & 0xFFu) == 0u) {
        w = g->read_word(anim + 0x38u);
        g->write_word(anim + 0x38u, (w & 0xFE03FFFFu) | ((fps & 0x7Fu) << 18));
        return 0u;
    }
    if ((g->read_byte(tab + (cur << 2) + 3u) & 1u) != 0u && (force & 0xFFu) == 0u)
        return 0u;
    w = g->read_word(anim + 0x38u);
    g->write_word(anim + 0x38u, (w & 0xFE03FFFFu) | ((fps & 0x7Fu) << 18));
    v = g->read_half(anim + 0x38u);
    g->write_half(anim + 0x4Au, 0u);
    g->write_half(anim + 0x4Eu, 0u);
    g->write_half(anim + 0x38u, (uint16_t)(v | 0x20u));
    (void)mmr_clock_now(g, 1u, &now);
    old = g->read_word(anim + 0x44u);
    g->write_word(anim + 0x54u, now);
    g->write_word(anim + 0x58u, now);
    g->write_word(anim + 0x3Cu, index);
    g->write_word(anim + 0x40u, old);
    set = g->read_word(anim + 8u);
    g->write_half(anim + 0x4Cu, 0u);
    tab = g->read_word(set);
    a0 = g->read_half(anim + 0x4Au);
    v = g->read_half(tab + (index << 2));
    set = g->read_word(anim + 8u);
    g->write_half(anim + 0x48u, (uint16_t)v);
    tab = g->read_word(set);
    v = (uint32_t)(int32_t)(int8_t)g->read_byte(tab + (index << 2) + 2u);
    frame = g->read_half(anim + 0x48u) + a0;
    g->write_half(anim + 0x50u, (uint16_t)v);
    set = g->read_word(anim + 8u);
    v = (uint32_t)(int32_t)(int8_t)g->read_byte(g->read_word(set + 4u) + frame * 12u + 0xAu);
    g->write_half(anim + 0x52u, (uint16_t)v);
    return 1u;
}

/* EXE 0x8005313C StateMachineInit(ctx, slots, state, group): ctx word +0 bits 0-11 = slots; each of the 12-byte slot entries
 * (pointer ctx+4) gets state in bits 0-6 and 7-13 (current and previous), group in bits 24-29, bit 31 set, bit 30 = "the state
 * has no duration" (u16 0xFFFF in the 16-byte state records at [ctx+0xC], read at 16 * state), +4 = ClockNow(clock id = byte
 * ctx+3 & 15), +8 = +4 plus the state's duration unless bit 30. v0 = the new ctx word when slots <= 0, else 0.
 * Returns 0 (decline, nothing written) when the clock id is 4 or more (the original hits the `break` in ClockNow), and when the
 * entries overlap byte ctx+3 (then the id could change during the loop; the game never lays them out so). */
int mmr_state_machine_init(const MmrGuest* g, uint32_t ctx, uint32_t slots, uint32_t state, uint32_t group, uint32_t* v0)
{
    uint32_t w = g->read_word(ctx), ent = g->read_word(ctx + 4u), s4, s7, s6, i, now = 0u, a0, tab;
    w = (w & 0xFFFFF000u) | (slots & 0xFFFu);
    if ((int32_t)slots <= 0) {
        g->write_word(ctx, w);
        *v0 = w;
        return 1;
    }
    if ((g->read_byte(ctx + 3u) & 0xFu) >= 4u)
        return 0;
    if ((uint64_t)(uint32_t)(ctx + 3u - ent) < 12ull * (uint64_t)slots)
        return 0;
    g->write_word(ctx, w);
    s4 = state & 0x7Fu;
    s7 = s4 << 7;
    s6 = (group & 0x3Fu) << 24;
    for (i = 0u; (int32_t)i < (int32_t)slots; ++i, ent += 12u) {
        a0 = g->read_word(ent);
        a0 = ((((a0 & 0xFF1FFFFFu & 0xFFFFFF80u) | s4) & 0xFFFFC07Fu) | s7) & 0xC0FFFFFFu;
        g->write_word(ent, a0 | s6);
        (void)mmr_clock_now(g, g->read_byte(ctx + 3u) & 0xFu, &now);
        g->write_word(ent + 4u, now);
        a0 = g->read_word(ent);
        tab = g->read_word(ctx + 0xCu);
        a0 = (a0 & 0xBFFFFFFFu) | ((g->read_half(tab + ((a0 >> 3) & 0x7F0u)) == 0xFFFFu ? 1u : 0u) << 30);
        a0 |= 0x80000000u;
        g->write_word(ent, a0);
        if (((a0 >> 30) & 1u) == 0u) {
            tab = g->read_word(ctx + 0xCu);
            g->write_word(ent + 8u, g->read_word(ent + 4u) + g->read_half(tab + ((a0 >> 3) & 0x7F0u)));
        }
    }
    *v0 = 0u;
    return 1;
}

/* EXE 0x8002E0A4 PlayerButtonsMapped(slot, edge): buttons of a player slot's pad (port = signed byte +0x4A of the 48-byte player
 * record, slot taken as s16): s0 = PadButtonsAllPorts(port, edge & 0xFF) & 0xFFFF. Player record word +0x3C = 1 or 2 (a split
 * pad, left or right half): each of the six masks (0x80065804 or 0x80065810) hit by s0 adds its result button (0x800657F8), and
 * the stick bytes of the half (x at +0 / +2: >= 93 gives 0x20, < -92 gives 0x80; y at +1 / +3: >= 93 gives 0x40, < -92 gives
 * 0x10) add d-pad bits that are NOT already in the decoded directions of the port (0x800765B8, applied whatever the edge flag).
 * Any other value of +0x3C: s0, ORed with PadStickDirections(port, edge & 0xFF) when the port record type is 1. Nothing is
 * written. The `+0x3C` word is the pad lock of the batch-8 rumble gates. */
uint32_t mmr_player_buttons_mapped(const MmrGuest* g, uint32_t slot, uint32_t edge)
{
    uint32_t rec = MMR_PLAYER_RECORDS + sext16(slot) * 48u, e = edge & 0xFFu;
    uint32_t port = (uint32_t)(int32_t)(int8_t)g->read_byte(rec + 0x4Au);
    uint32_t s0 = mmr_pad_buttons_all_ports(g, port, e) & 0xFFFFu;
    uint32_t split = g->read_word(rec + 0x3Cu), a3 = 0u, a2, i, mask, off, x, y;
    if (split == 1u || split == 2u) {
        mask = split == 1u ? MMR_SPLIT_MASKS_1 : MMR_SPLIT_MASKS_2;
        for (i = 0u; i < 6u; ++i)
            if ((s0 & g->read_half(mask + 2u * i)) != 0u)
                a3 |= g->read_half(MMR_SPLIT_RESULTS + 2u * i);
        off = split == 1u ? 0u : 2u;
        x = (uint32_t)(int32_t)(int8_t)g->read_byte(MMR_PAD_STICKS + ((port & 0xFFFFu) << 2) + off);
        a2 = (int32_t)x >= 93 ? 0x20u : ((int32_t)x < -92 ? 0x80u : 0u);
        y = (uint32_t)(int32_t)(int8_t)g->read_byte(MMR_PAD_STICKS + ((port & 0xFFFFu) << 2) + off + 1u);
        a2 |= (int32_t)y >= 93 ? 0x40u : ((int32_t)y < -92 ? 0x10u : 0u);
        a3 |= (a2 & 0xFFFFu) & ~(uint32_t)g->read_half(MMR_PAD_STICK_DIRS + (port << 1));
        return a3;
    }
    if (g->read_half(MMR_PAD_PORT_RECORDS + (port << 2) + 2u) == 1u)
        s0 |= mmr_pad_stick_directions(g, port, e) & 0xFFFFu;
    return s0;
}

/* EXE 0x80019E18 FixTan(angle): sin / cos from the 4096-per-turn table (cos index = angle + 1024), as the FixDiv of the two
 * (tail jump into FixDiv, its result returned); 0x7FFFFFFF when the cosine is 0. Declines angle >= 0x7FFFFC00 up to 0x7FFFFFFF:
 * the original's `addi` overflows there (an exception on hardware). */
int mmr_fix_tan(const MmrGuest* g, uint32_t angle, uint32_t* out)
{
    uint32_t s, c;
    if (angle >= 0x7FFFFC00u && angle <= 0x7FFFFFFFu)
        return 0;
    c = sext16(g->read_half(MMR_SIN_TABLE + (((angle + 1024u) & 0xFFFu) << 1)));
    s = sext16(g->read_half(MMR_SIN_TABLE + ((angle & 0xFFFu) << 1)));
    if (c == 0u) {
        *out = 0x7FFFFFFFu;
        return 1;
    }
    return mmr_fix_div(s, c, out);
}

/* EXE 0x80019D94 ArcSin(s): angle whose sine is s: the table 0x80015CBC (u16, index = |s| clamped to 4096); a negative s gives
 * (-table value) & 0xFFF. Declines s = 0x80000000: the original's `sub t0,zero,t0` overflows (an exception on hardware). */
int mmr_arc_sin(const MmrGuest* g, uint32_t s, uint32_t* out)
{
    uint32_t t = s, v;
    if (s == 0x80000000u)
        return 0;
    if ((int32_t)s < 0)
        t = 0u - s;
    if ((int32_t)(t - 4096u) > 0)
        t = 4096u;
    v = g->read_half(MMR_ARCSIN_TABLE + (t << 1));
    *out = (int32_t)s < 0 ? (0u - v) & 0xFFFu : v;
    return 1;
}

/* EXE 0x80019D0C FixReciprocal(x): 0x01000000 / x (signed divide, truncated). Declines x = 0 (hardware divide by zero). */
int mmr_fix_reciprocal(uint32_t x, uint32_t* out)
{
    if (x == 0u)
        return 0;
    *out = (uint32_t)((int32_t)0x01000000 / (int32_t)x);
    return 1;
}

/* EXE 0x8002315C CameraPresetSetTargetPos(preset, blend, pos): record 0x800700B0 + 36 preset. For x, y, z in turn: when the record
 * word differs from the s32 of `pos`, the blend time word (0x80070000 + 0 / 0x1C / 0x38) is stored, then the record word
 * (pos re-read after that store). The z blend is 300 instead of `blend` when blend is 0, preset is 6 and the mode (state word +4 bits 6-8)
 * is 2 or more (the symbol note says "blend not 0": the delay slots make it the other way round). v0 = the new z word when z
 * changed, else 0x80070000. */
uint32_t mmr_camera_preset_set_target_pos(const MmrGuest* g, uint32_t preset, uint32_t blend, uint32_t pos)
{
    uint32_t rec = MMR_CAMERA_TARGETS + preset * 36u, zblend = blend, v;
    if (((g->read_word(MMR_STATE_BASE + 4u) >> 6) & 7u) >= 2u && preset == 6u && blend == 0u)
        zblend = 300u;
    if (g->read_word(rec) != g->read_word(pos)) {
        g->write_word(MMR_CAMERA_BLENDS, blend);
        g->write_word(rec, g->read_word(pos));
    }
    if (g->read_word(rec + 4u) != g->read_word(pos + 4u)) {
        g->write_word(MMR_CAMERA_BLENDS + 0x1Cu, blend);
        g->write_word(rec + 4u, g->read_word(pos + 4u));
    }
    if (g->read_word(rec + 8u) != g->read_word(pos + 8u)) {
        g->write_word(MMR_CAMERA_BLENDS + 0x38u, zblend);
        v = g->read_word(pos + 8u);
        g->write_word(rec + 8u, v);
        return v;
    }
    return MMR_CAMERA_BLENDS;
}

/* EXE 0x8002333C CameraPresetGet(): the current preset word. */
uint32_t mmr_camera_preset_get(const MmrGuest* g)
{
    return g->read_word(MMR_CAMERA_PRESET);
}

/* EXE 0x8002345C CameraPresetTargetGet(out): the three words of the current preset's target position copied to out (all read
 * first); v0 = the record address. */
uint32_t mmr_camera_preset_target_get(const MmrGuest* g, uint32_t out)
{
    uint32_t rec = MMR_CAMERA_TARGETS + g->read_word(MMR_CAMERA_PRESET) * 36u, a, b, c;
    a = g->read_word(rec);
    b = g->read_word(rec + 4u);
    c = g->read_word(rec + 8u);
    g->write_word(out, a);
    g->write_word(out + 4u, b);
    g->write_word(out + 8u, c);
    return rec;
}

/* EXE 0x80023498 CameraPresetScreenOffsetGet(out): the four bytes at +32 of the current preset record (the screen centre x, y
 * halfwords; unaligned lwl / lwr) copied to out (unaligned swl / swr; no return value: v0 is the record address, not the data;
 * the symbol note says it returns the pair). */
uint32_t mmr_camera_preset_screen_offset_get(const MmrGuest* g, uint32_t out)
{
    uint32_t rec = MMR_CAMERA_TARGETS + g->read_word(MMR_CAMERA_PRESET) * 36u, i, b[4];
    for (i = 0u; i < 4u; ++i)
        b[i] = g->read_byte(rec + 32u + i);
    for (i = 0u; i < 4u; ++i)
        g->write_byte(out + i, (uint8_t)b[i]);
    return rec;
}

/* EXE 0x80043DCC VibrationPowerBudget(port): the shared motor power (u16 0x80078DC4, limit 60) for the port record
 * 0x80078DE8 + 16 s16 port. Small motor (flag bit 0 of u16 +4; strength byte +0): off and strength != 0 and used + 10 < 61:
 * used += 10, flag set; off otherwise: -1; on and strength 0: used -= 10, flag cleared. Large motor (bit 1; strength byte +1):
 * off and used + 20 < 61 and strength >= 31: used += 20, flag set; off otherwise -1; on and strength < 30: used -= 20, flag
 * cleared. Returns 0, or -1 when a motor that is asked for does not fit. */
uint32_t mmr_vibration_power_budget(const MmrGuest* g, uint32_t port)
{
    uint32_t rec = MMR_PORT_RECORDS + (uint32_t)((int32_t)(port << 16) >> 12), used, v, fail = 0u;
    if ((g->read_half(rec + 4u) & 1u) == 0u) {
        used = g->read_half(MMR_POWER_USED) + 10u;
        if ((int32_t)used < 61 && g->read_byte(rec) != 0u) {
            v = g->read_half(rec + 4u);
            g->write_half(MMR_POWER_USED, (uint16_t)used);
            g->write_half(rec + 4u, (uint16_t)(v | 1u));
        } else {
            fail = 0xFFFFFFFFu;
        }
    } else if (g->read_byte(rec) == 0u) {
        used = g->read_half(MMR_POWER_USED);
        v = g->read_half(rec + 4u);
        g->write_half(MMR_POWER_USED, (uint16_t)(used - 10u));
        g->write_half(rec + 4u, (uint16_t)(v & 0xFFFEu));
    }
    if ((g->read_half(rec + 4u) & 2u) == 0u) {
        used = g->read_half(MMR_POWER_USED) + 20u;
        if ((int32_t)used < 61 && g->read_byte(rec + 1u) >= 31u) {
            v = g->read_half(rec + 4u);
            g->write_half(MMR_POWER_USED, (uint16_t)used);
            g->write_half(rec + 4u, (uint16_t)(v | 2u));
        } else {
            fail = 0xFFFFFFFFu;
        }
    } else if (g->read_byte(rec + 1u) < 30u) {
        used = g->read_half(MMR_POWER_USED);
        v = g->read_half(rec + 4u);
        g->write_half(MMR_POWER_USED, (uint16_t)(used - 20u));
        g->write_half(rec + 4u, (uint16_t)(v & 0xFFFDu));
    }
    return fail;
}

/* EXE 0x80052974 TextGet(id): pointer to text `id` of the current language: table 0x800698D0, index = language byte * count
 * (u16 0x800698D6) + id, 4 bytes each. A signed id at or above the count gives the constant 0x80064570 (a negative id is "in
 * range" and reads before the language's block, as the original does). */
uint32_t mmr_text_get(const MmrGuest* g, uint32_t id)
{
    uint32_t count = g->read_half(MMR_TEXT_COUNT), lang;
    if (!((int32_t)id < (int32_t)count))
        return MMR_TEXT_MISSING;
    lang = g->read_byte(MMR_TEXT_LANGUAGE);
    return g->read_word(g->read_word(MMR_TEXT_TABLE) + ((lang * count + id) << 2));
}

/* EXE 0x80062390 MenuItemSetup(screen, drawCb, confirmCb, id): the item count is bits 20-25 of [screen+8]; when it is above 0
 * the last item (screen + 32 (count - 1)) gets the id byte +0x54, the draw callback +0x68 and the confirm callback +0x6C (the
 * count is re-read before each store). Then the original spins in an empty `for` loop (count - 1 turns, no effect). v0 = count - 1
 * when that is 0 or less (0, or -1 for an empty menu), else 0. */
uint32_t mmr_menu_item_setup(const MmrGuest* g, uint32_t screen, uint32_t draw, uint32_t confirm, uint32_t id)
{
    uint32_t n = (g->read_word(screen + 8u) >> 20) & 0x3Fu;
    if ((int32_t)n > 0) {
        g->write_byte(screen + ((n - 1u) << 5) + 0x54u, (uint8_t)id);
        n = (g->read_word(screen + 8u) >> 20) & 0x3Fu;
        g->write_word(screen + ((n - 1u) << 5) + 0x68u, draw);
        n = (g->read_word(screen + 8u) >> 20) & 0x3Fu;
        g->write_word(screen + ((n - 1u) << 5) + 0x6Cu, confirm);
    }
    n = ((g->read_word(screen + 8u) >> 20) & 0x3Fu) - 1u;
    return (int32_t)n <= 0 ? n : 0u;
}

/* GAME.BIN 0x80093C2C RacerEmptyHookA and 0x80093C80 RacerEmptyHookB: `jr ra ; nop`, nothing is written, v0 stays as the caller
 * had it (returns 0 = "untouched"). */
int mmr_racer_empty_hook(const MmrGuest* g, uint32_t* v0)
{
    (void)g;
    (void)v0;
    return 0;
}

/* GAME.BIN 0x800B7660 GhostArm(racer, ghost): ghost != 0: buffer B (pointer 0x800BF9B4): kind (byte +7 & 15) 2 or 3: when the
 * sample count u16 +2 is not 0, index u16 +0 = 0 and flag word +4 gets bit 16; kind other: both halves +0 / +2 cleared, flag
 * bit 16 cleared. racer != 0: buffer A (pointer 0x800BF9B0): the character (byte racer+0x334 & 15) goes in flag bits 20-23, index
 * +0 = 0, the locomotion (word racer+0x17C & 7, read after the first store) in bits 17-19, then bit 16 set, bits 24-27 = 3.
 * Returns 1 with *v0 = the last value the MIPS leaves in v0 (the last flag word written, or 0 on the "count is 0" path), 0
 * (v0 untouched) when both pointers are 0. */
int mmr_ghost_arm(const MmrGuest* g, uint32_t racer, uint32_t ghost, uint32_t* v0)
{
    uint32_t buf, flags, kind, w;
    int wrote = 0;
    if (ghost != 0u) {
        buf = g->read_word(MMR_GHOST_REC + 4u);
        kind = g->read_byte(buf + 7u) & 0xFu;
        if (kind - 2u < 2u) {
            w = g->read_half(buf + 2u);
            if (w == 0u) {
                *v0 = 0u;
            } else {
                flags = g->read_word(buf + 4u);
                g->write_half(buf, 0u);
                *v0 = flags | 0x10000u;
                g->write_word(buf + 4u, *v0);
            }
        } else {
            flags = g->read_word(buf + 4u);
            g->write_half(buf + 2u, 0u);
            g->write_half(buf, 0u);
            *v0 = flags & 0xFFFEFFFFu;
            g->write_word(buf + 4u, *v0);
        }
        wrote = 1;
    }
    if (racer != 0u) {
        buf = g->read_word(MMR_GHOST_REC);
        w = (g->read_byte(racer + 0x334u) & 0xFu) << 20;
        flags = g->read_word(buf + 4u);
        flags = (flags & 0xFF0FFFFFu) | w;
        g->write_word(buf + 4u, flags);
        w = (g->read_word(racer + 0x17Cu) & 7u) << 17;
        flags &= 0xFFF1FFFFu;
        g->write_half(buf, 0u);
        flags |= w;
        g->write_word(buf + 4u, flags);
        *v0 = ((flags | 0x10000u) & 0xF0FFFFFFu) | 0x03000000u;
        g->write_word(buf + 4u, *v0);
        wrote = 1;
    }
    return wrote;
}

/* Packet pool of MotionBlurDraw: takes `size` bytes at [0x80068AFC]; the pointer moves on and the count is raised whether or not
 * the packet fits (limit = [draw context +8], unsigned); returns the packet, 0 when it does not fit. */
static uint32_t blur_alloc(const MmrGuest* g, uint32_t size)
{
    uint32_t cur = g->read_word(MMR_PACKET_PTR), next = cur + size, limit = g->read_word(MMR_DRAW_CTX + 8u), n;
    n = g->read_word(MMR_PACKET_COUNT);
    g->write_word(MMR_PACKET_PTR, next);
    g->write_word(MMR_PACKET_COUNT, n + 1u);
    return limit < next ? 0u : cur;
}

/* Links packet `pkt` at the head of ordering table entry 0xA4 of the buffer record [draw context +4]: the packet's tag keeps its
 * size byte and takes the old head address (24 bits), the head takes the packet address. */
static void blur_link(const MmrGuest* g, uint32_t pkt)
{
    uint32_t buf = g->read_word(MMR_DRAW_CTX + 4u), tag = g->read_word(pkt), head = g->read_word(buf + 0xA4u);
    g->write_word(pkt, (tag & 0xFF000000u) | (head & 0x00FFFFFFu));
    buf = g->read_word(MMR_DRAW_CTX + 4u);
    head = g->read_word(buf + 0xA4u);
    g->write_word(buf + 0xA4u, (head & 0xFF000000u) | (pkt & 0x00FFFFFFu));
}

/* GAME.BIN 0x80099614 MotionBlurDraw(): the blur state word 0x800BDD58 (see MotionBlurSet). State 1: one 40-byte textured quad
 * (code 0x2E, 9 words, colour = display offset + 32) covering [buffer +0x60 / +0x62] (u16 pair), texture window from the display
 * environment [0x800BDDB4] (+0xC / +0xE / +0x16), linked into the ordering table; the state becomes 2 (word re-read + 1).
 * State 2: a grid of 128 x 128 semi-transparent sprites (code 0x66, 28-byte packets with a texpage word 0xE1000200 | page bits
 * from the buffer position +0x5C / +0x5E), x from 0 to the width u16... s16 +0xC, y to s16 +0xE of the draw context 0x8007924C,
 * each linked into the ordering table. A packet that does not fit in the pool is skipped, the pool pointer moving on anyway.
 * Other states: nothing. v0: 0x80080000 for other states, the new state word for state 1, 0 after the grid (or the s16 height
 * when it is 0 or less). */
uint32_t mmr_motion_blur_draw(const MmrGuest* g)
{
    uint32_t state = g->read_word(MMR_BLUR_STATE), env, buf, a1, a3, pkt, v, v1, x, y, w, h, tpage, ty;
    if (state == 1u) {
        env = g->read_word(MMR_BLUR_ENV);
        a1 = g->read_byte(env + 0x18u) + 32u;
        a3 = g->read_byte(env + 0x19u) + 32u;
        pkt = blur_alloc(g, 40u);
        if (pkt != 0u) {
            g->write_byte(pkt + 3u, 9u);
            g->write_byte(pkt + 7u, 0x2Eu);
            g->write_byte(pkt + 4u, 0u);
            g->write_byte(pkt + 5u, 0u);
            g->write_byte(pkt + 6u, 0u);
            g->write_half(pkt + 8u, 0u);
            g->write_half(pkt + 0xAu, 0u);
            buf = g->read_word(MMR_DRAW_CTX + 4u);
            v = g->read_half(buf + 0x60u);
            g->write_half(pkt + 0x12u, 0u);
            g->write_half(pkt + 0x18u, 0u);
            g->write_half(pkt + 0x10u, (uint16_t)v);
            buf = g->read_word(MMR_DRAW_CTX + 4u);
            v = g->read_half(buf + 0x62u);
            g->write_half(pkt + 0x1Au, (uint16_t)v);
            buf = g->read_word(MMR_DRAW_CTX + 4u);
            v = g->read_half(buf + 0x60u);
            g->write_half(pkt + 0x20u, (uint16_t)v);
            buf = g->read_word(MMR_DRAW_CTX + 4u);
            v = g->read_half(buf + 0x62u);
            g->write_byte(pkt + 0xCu, (uint8_t)a1);
            g->write_byte(pkt + 0x14u, (uint8_t)a1);
            g->write_byte(pkt + 0x1Cu, (uint8_t)a1);
            g->write_byte(pkt + 0x24u, (uint8_t)a1);
            g->write_byte(pkt + 0xDu, (uint8_t)a3);
            g->write_byte(pkt + 0x15u, (uint8_t)a3);
            g->write_byte(pkt + 0x1Du, (uint8_t)a3);
            g->write_byte(pkt + 0x25u, (uint8_t)a3);
            env = g->read_word(MMR_BLUR_ENV);
            g->write_half(pkt + 0x22u, (uint16_t)v);
            v1 = g->read_half(env + 0xEu);
            v = g->read_half(env + 0xCu);
            g->write_half(pkt + 0xEu, (uint16_t)((v1 << 6) | ((v >> 4) & 0x3Fu)));
            v = g->read_half(env + 0x16u);
            g->write_half(pkt + 0x16u, (uint16_t)((v & 0xFF9Fu) | 0x20u));
            blur_link(g, pkt);
        }
        v = g->read_word(MMR_BLUR_STATE) + 1u;
        g->write_word(MMR_BLUR_STATE, v);
        return v;
    }
    if (state != 2u)
        return 0x80080000u;
    h = sext16(g->read_half(MMR_DRAW_CTX + 0xEu));
    if ((int32_t)h <= 0)
        return h;
    y = 0u;
    do {
        w = sext16(g->read_half(MMR_DRAW_CTX + 0xCu));
        if ((int32_t)w > 0) {
            x = 0u;
            ty = y & 0xFFFFFF80u;
            do {
                buf = g->read_word(MMR_DRAW_CTX + 4u);
                v1 = sext16(g->read_half(buf + 0x5Cu));
                v = sext16(g->read_half(buf + 0x5Eu));
                v1 += x;
                a3 = v + y;
                pkt = blur_alloc(g, 28u);
                if (pkt != 0u) {
                    g->write_byte(pkt + 3u, 6u);
                    g->write_byte(pkt + 0xFu, 100u);
                    g->write_half(pkt + 0x18u, 128u);
                    g->write_half(pkt + 0x1Au, 128u);
                    tpage = ((a3 & 0x100u) >> 4) | (((v1 & 0x3FFu) >> 6) | 0x100u) | ((a3 & 0x200u) << 2);
                    v = g->read_byte(pkt + 0xFu);
                    tpage |= 0xE1000200u;
                    g->write_word(pkt + 4u, 0xE1000200u);
                    g->write_word(pkt + 8u, 0u);
                    g->write_byte(pkt + 0xCu, 128u);
                    g->write_byte(pkt + 0xDu, 128u);
                    g->write_byte(pkt + 0xEu, 128u);
                    g->write_half(pkt + 0x10u, (uint16_t)x);
                    g->write_half(pkt + 0x12u, (uint16_t)y);
                    g->write_byte(pkt + 0x14u, 0u);
                    g->write_byte(pkt + 0x15u, (uint8_t)ty);
                    g->write_word(pkt + 4u, tpage);
                    g->write_byte(pkt + 0xFu, (uint8_t)(v | 2u));
                    blur_link(g, pkt);
                }
                w = sext16(g->read_half(MMR_DRAW_CTX + 0xCu));
                x += 128u;
            } while ((int32_t)x < (int32_t)w);
        }
        h = sext16(g->read_half(MMR_DRAW_CTX + 0xEu));
        y += 128u;
    } while ((int32_t)y < (int32_t)h);
    return 0u;
}

/* ---- Batch 10: square root, vector lengths, atan2, racer distances, shape pushes, heading / grip / AI steering ----------
 * The original Sqrt (0x80019D20) is the only code that touches the GTE here: `mtc2 a0,$30` always runs, and the
 * hardware derives LZCR (register 31) from LZCS (register 30). Every function that calls Sqrt leaves the last argument it
 * passed in those two registers (psxrecomp runtime/src/gte.cpp: LZCR = count of leading bits equal to bit 31, 32 for 0 and
 * for -1). The C collects that last value in a `Gte` and hands it to MmrGuest.gte_set ONLY when it handles the call, so a
 * decline leaves the registers alone. The tables the originals read (square root, atan, jump tables) are read from guest
 * memory at run time. FixMul is inline: a function whose first FixMul argument is data declines when it is 6021 (gravity mod),
 * a FixDiv with a zero divisor declines (undefined on hardware). Stack locals of the originals are C locals. */

#define MMR_SQRT_TABLE   0x80068BB0u     /* s16, 192 entries: sqrt mantissa */
#define MMR_ATAN_TABLE   0x80068D44u     /* s16: angle of a ratio in 4.10 */
#define MMR_LAP_LENGTH   0x80065358u     /* word: progress per lap */
#define MMR_CAMERA_POS   0x800702D4u     /* 3 words: camera position */
#define MMR_FLOOR_REMAP_PTR 0x800652B0u  /* pointer to the 64-byte remap blocks */
#define MMR_FLOOR_REMAP_CNT 0x800652B4u  /* u16 count of blocks */
#define MMR_FLOOR_DIR_TABLE 0x800652B8u  /* 16-byte rows indexed by (flags >> 2) & 7 */
#define MMR_SHAPE_JUMP_TABLE 0x80063CACu /* 12 words: code address of each shape kind */
#define MMR_OBJECT_LIST  0x80064F5Cu     /* head of the moving objects */
#define MMR_AI_WOBBLE_TABLE 0x800851E8u  /* GAME.BIN: 8 words, code address of each wobble value */

typedef struct { uint32_t lzcs; int set; } Gte;

uint32_t mmr_gte_lzcr(uint32_t lzcs)
{
    uint32_t bits = (lzcs & 0x80000000u) ? ~lzcs : lzcs, n = 0u;
    if (bits == 0u)
        return 32u;
    while ((bits & 0x80000000u) == 0u) {
        bits <<= 1;
        ++n;
    }
    return n;
}

static void gte_flush(const MmrGuest* g, const Gte* gt)
{
    if (gt->set && g->gte_set)
        g->gte_set(gt->lzcs, mmr_gte_lzcr(gt->lzcs));
}

static int fixmul_ok(uint32_t first)
{
    return first != MMR_GRAVITY_ARG;
}

/* 0x80019D20 Sqrt(a): mtc2 a0,$30; a == 0 returns 0; else lzcr = mfc2 $31, t2 = lzcr & ~1, shift the argument so its top bit
 * sits at bit 7 (even shifts only: srav / sllv by |t2 - 24|), table index (that - 64) * 2 (the shifted value is in -256..255
 * for every a: the `addi` cannot overflow), s16 mantissa, shifted by (19 - t2) >> 1 (left, or logically right when negative). */
static uint32_t sqrt_calc(const MmrGuest* g, Gte* gt, uint32_t a)
{
    uint32_t t2, t4, t5;
    int32_t t1, t3;
    gt->lzcs = a;
    gt->set = 1;
    if (a == 0u)
        return 0u;
    t2 = mmr_gte_lzcr(a) & 0xFFFEu;
    t1 = (int32_t)(0x13u - t2) >> 1;
    t3 = (int32_t)t2 - 24;
    if (t3 >= 0)
        t4 = a << ((uint32_t)t3 & 31u);
    else
        t4 = (uint32_t)((int32_t)a >> ((24u - t2) & 31u));
    t4 = (t4 - 64u) << 1;
    t5 = sext16(g->read_half(MMR_SQRT_TABLE + t4));
    if (t1 < 0)
        return t5 >> ((0u - (uint32_t)t1) & 31u);
    return t5 << ((uint32_t)t1 & 31u);
}

uint32_t mmr_sqrt(const MmrGuest* g, uint32_t a)
{
    Gte gt;
    uint32_t r;
    gt.set = 0;
    r = sqrt_calc(g, &gt, a);
    gte_flush(g, &gt);
    return r;
}

/* VecLengthSq of a local vector, then Sqrt: the body of 0x8001A78C VecLength. */
static uint32_t vec3_len(const MmrGuest* g, Gte* gt, const uint32_t v[3])
{
    return sqrt_calc(g, gt, fx12(v[0], v[0]) + fx12(v[1], v[1]) + fx12(v[2], v[2]));
}

/* 0x8001A78C VecLength: VecLengthSq (0x8001A71C), then Sqrt. */
uint32_t mmr_vec_length(const MmrGuest* g, uint32_t v)
{
    Gte gt;
    uint32_t w[3], r;
    gt.set = 0;
    w[0] = g->read_word(v);
    w[1] = g->read_word(v + 4u);
    w[2] = g->read_word(v + 8u);
    r = vec3_len(g, &gt, w);
    gte_flush(g, &gt);
    return r;
}

/* 0x8001A44C VecLengthXY: Sqrt(x*x>>12 + y*y>>12) (z is not read). */
uint32_t mmr_vec_length_xy(const MmrGuest* g, uint32_t v)
{
    Gte gt;
    uint32_t x = g->read_word(v), y = g->read_word(v + 4u), r;
    gt.set = 0;
    r = sqrt_calc(g, &gt, fx12(x, x) + fx12(y, y));
    gte_flush(g, &gt);
    return r;
}

/* Signed divide of the original's `div`: 0 where it ends in a `break` (zero divisor, INT_MIN / -1). */
static int sdiv_checked(uint32_t a, uint32_t b, uint32_t* q)
{
    if (b == 0u || (b == 0xFFFFFFFFu && a == 0x80000000u))
        return 0;
    *q = (uint32_t)((int32_t)a / (int32_t)b);
    return 1;
}

/* 0x80049EC8 Atan2(x = a0, y = a1): signs folded into a2 (y) / a3 (x) and the arguments made positive (INT_MIN stays negative);
 * both 0 returns 0; else the smaller over the larger (4.10 ratio: the dividend << 10, or the divisor >> 10 and the dividend as is
 * when it has bits in 0x7FE00000) indexes the s16 table at 0x80068D44: x < y gives the table value, else 1024 - value; y < 0
 * gives 2048 - that; x < 0 negates it. Each `div` is followed by the original's break checks: declined. */
int mmr_atan2(const MmrGuest* g, uint32_t x, uint32_t y, uint32_t* out)
{
    uint32_t a0 = x, a1 = y, a2 = 0u, a3 = 0u, num, den, q, v1;
    if ((int32_t)a1 < 0) {
        a2 = 1u;
        a1 = 0u - a1;
    }
    if ((int32_t)a0 < 0) {
        a3 = 1u;
        a0 = 0u - a0;
    }
    if (a1 == 0u && a0 == 0u) {
        *out = 0u;
        return 1;
    }
    if ((int32_t)a0 < (int32_t)a1) {
        if ((a0 & 0x7FE00000u) == 0u) {
            num = a0 << 10;
            den = a1;
        } else {
            num = a0;
            den = (uint32_t)((int32_t)a1 >> 10);
        }
        if (!sdiv_checked(num, den, &q))
            return 0;
        v1 = sext16(g->read_half(MMR_ATAN_TABLE + (q << 1)));
    } else {
        if ((a1 & 0x7FE00000u) == 0u) {
            num = a1 << 10;
            den = a0;
        } else {
            num = a1;
            den = (uint32_t)((int32_t)a0 >> 10);
        }
        if (!sdiv_checked(num, den, &q))
            return 0;
        v1 = 1024u - sext16(g->read_half(MMR_ATAN_TABLE + (q << 1)));
    }
    if (a2 != 0u)
        v1 = 2048u - v1;
    if (a3 != 0u)
        v1 = 0u - v1;
    *out = v1;
    return 1;
}

/* 0x8002958C NodeTrackDistance(node, pos): no node: the lap length (word 0x80065358). Else the vector (s16 node x / y / z) -
 * pos (words) goes through VecLength; v1 = word node+12 - length, wrapped into 0..lap (the lap length is read again for the
 * wrap): negative + lap, else - lap when not below it (signed). */
uint32_t mmr_node_track_distance(const MmrGuest* g, uint32_t node, uint32_t pos)
{
    Gte gt;
    uint32_t d[3], v1, lap;
    if (node == 0u)
        return g->read_word(MMR_LAP_LENGTH);
    gt.set = 0;
    d[0] = sext16(g->read_half(node)) - g->read_word(pos);
    d[1] = sext16(g->read_half(node + 2u)) - g->read_word(pos + 4u);
    d[2] = sext16(g->read_half(node + 4u)) - g->read_word(pos + 8u);
    v1 = g->read_word(node + 12u) - vec3_len(g, &gt, d);
    if ((int32_t)v1 >= 0) {
        lap = g->read_word(MMR_LAP_LENGTH);
        if (!((int32_t)v1 < (int32_t)lap))
            v1 -= lap;
    } else {
        v1 += g->read_word(MMR_LAP_LENGTH);
    }
    gte_flush(g, &gt);
    return v1;
}

static uint32_t racer_count(const MmrGuest* g)
{
    return (g->read_word(MMR_RACE_FLAGS) >> 9) & 0xFu;
}

/* The distance from `own` to the racer `other`: VecLength of (other +0x190 / +0x194 / +0x198) - own. */
static uint32_t racer_distance(const MmrGuest* g, Gte* gt, const uint32_t own[3], uint32_t other)
{
    uint32_t d[3];
    d[0] = g->read_word(other + 0x190u) - own[0];
    d[1] = g->read_word(other + 0x194u) - own[1];
    d[2] = g->read_word(other + 0x198u) - own[2];
    return vec3_len(g, gt, d);
}

/* 0x80038B38 RacerDistancesUpdate(racer): position +0x190 / +0x194 / +0x198 read once; for each of the n racers of the table
 * 0x800682C8 (n re-read after each step) that is neither null nor the racer: distance to it, STORED at racer + 0x338 + 4 j
 * whether or not it is the smallest (the delay slot of the original's compare: the symbol note says "when smaller"), the
 * smallest unsigned kept. Returns it (0x7FFFFFFF when n is 0 or no other racer). */
uint32_t mmr_racer_distances_update(const MmrGuest* g, uint32_t racer)
{
    Gte gt;
    uint32_t own[3], best = 0x7FFFFFFFu, j = 0u, other, dist;
    gt.set = 0;
    own[0] = g->read_word(racer + 0x190u);
    own[1] = g->read_word(racer + 0x194u);
    own[2] = g->read_word(racer + 0x198u);
    if (racer_count(g) == 0u)
        return best;
    do {
        other = g->read_word(MMR_RACER_TABLE + 4u * j);
        if (other != 0u && other != racer) {
            dist = racer_distance(g, &gt, own, other);
            g->write_word(racer + 0x338u + 4u * j, dist);
            if (dist < best)
                best = dist;
        }
        ++j;
    } while ((int32_t)j < (int32_t)racer_count(g));
    gte_flush(g, &gt);
    return best;
}

/* 0x800363EC RacerDistancesAll(): RacerDistancesUpdate for every racer of the table (a null entry skipped), the racer count
 * re-read at every step; v0 is always 0 (the last loop test). */
uint32_t mmr_racer_distances_all(const MmrGuest* g)
{
    Gte gt;
    uint32_t i = 0u, j, racer, own[3], other, dist;
    gt.set = 0;
    if (racer_count(g) == 0u)
        return 0u;
    do {
        racer = g->read_word(MMR_RACER_TABLE + 4u * i);
        if (racer != 0u) {
            own[0] = g->read_word(racer + 0x190u);
            own[1] = g->read_word(racer + 0x194u);
            own[2] = g->read_word(racer + 0x198u);
            if (racer_count(g) != 0u) {
                j = 0u;
                do {
                    other = g->read_word(MMR_RACER_TABLE + 4u * j);
                    if (other != 0u && other != racer) {
                        dist = racer_distance(g, &gt, own, other);
                        g->write_word(racer + 0x338u + 4u * j, dist);
                    }
                    ++j;
                } while ((int32_t)j < (int32_t)racer_count(g));
            }
        }
        ++i;
    } while ((int32_t)i < (int32_t)racer_count(g));
    gte_flush(g, &gt);
    return 0u;
}

/* 0x800233CC ModelCameraDistance(vec): VecLength of vec - the camera position (words 0x800702D4 / D8 / DC). */
uint32_t mmr_model_camera_distance(const MmrGuest* g, uint32_t vec)
{
    Gte gt;
    uint32_t d[3], r, k;
    gt.set = 0;
    for (k = 0u; k < 3u; ++k)
        d[k] = g->read_word(vec + 4u * k) - g->read_word(MMR_CAMERA_POS + 4u * k);
    r = vec3_len(g, &gt, d);
    gte_flush(g, &gt);
    return r;
}

/* 0x80029258 FloorDirection(cell, sub, dir): no cell: the s16 of `dir`. Else byte 0 >> 2 & 7 selects a 16-byte row; byte 1 under
 * 16 is the direction code itself, from 16 up it indexes the block list (pointer 0x800652B0, u16 count 0x800652B4; the block
 * is used when the index is below the count, 64 bytes each) and the byte `sub & 0xFF` of it goes through the row table at
 * 0x800652B8. Result = (2048 - (code << 8)) & 0xF00. A missing block list is a `break`: declined. */
int mmr_floor_direction(const MmrGuest* g, uint32_t cell, uint32_t sub, uint32_t dir, uint32_t* out)
{
    uint32_t b1, row, code, blocks, idx;
    if (cell == 0u) {
        *out = (uint32_t)((int32_t)(dir << 16) >> 16);
        return 1;
    }
    row = (g->read_byte(cell) >> 2) & 7u;
    b1 = g->read_byte(cell + 1u);
    if (b1 < 16u) {
        code = b1;
    } else {
        blocks = g->read_word(MMR_FLOOR_REMAP_PTR);
        if (blocks == 0u)
            return 0;
        idx = (b1 - 16u) & 0xFFFFu;
        if (idx < g->read_half(MMR_FLOOR_REMAP_CNT))
            blocks += idx << 6;
        code = g->read_byte(blocks + (sub & 0xFFu));
        code = g->read_byte(MMR_FLOOR_DIR_TABLE + code + (row << 4));
    }
    *out = (2048u - (code << 8)) & 0xF00u;
    return 1;
}

/* ---- the shape push (EXE 0x80032A10 and the two callers that feed it) ---- */

/* batch 11 (MatrixApply, used by the kind-2 push with a matrix): defined with the rest of that batch below */
static int gte_usable(const MmrGuest* g);
static void gte_mark(const MmrGuest* g);
static void gte_undo(const MmrGuest* g);
static void matrix_words(const MmrGuest* g, uint32_t m, uint32_t w[5]);
static void matrix_apply_calc(const MmrGuest* g, const uint32_t m[5], const uint32_t v[3], uint32_t r[3]);

/* VecDiv on locals: out = in * (0x01000000 / d) >> 12; 0 (declined) for d == 0. out may be in. */
static int vec_div3(const uint32_t in[3], uint32_t d, uint32_t out[3])
{
    uint32_t q, a, b, c;
    if (d == 0u)
        return 0;
    q = (uint32_t)((int32_t)0x01000000 / (int32_t)d);
    a = fx12(in[0], q);
    b = fx12(in[1], q);
    c = fx12(in[2], q);
    out[0] = a;
    out[1] = b;
    out[2] = c;
    return 1;
}

/* EXE 0x80049C04 (a vector length that survives large components): all components within +-409600: when they are also within
 * +-2048 the vector is scaled up by 128 before VecLength (result / 128, rounded towards zero); otherwise VecLength as is. A
 * component outside +-409600: the vector divided by 512 (towards zero), VecLength, the result * 512. */
static uint32_t vec_len_big(const MmrGuest* g, Gte* gt, const uint32_t v[3])
{
    uint32_t w[3], r, i;
    if (0xC8000u < v[0] + 0x64000u || (int32_t)v[1] > 409600 || (int32_t)v[1] < -409600 ||
        (int32_t)v[2] > 409600 || (int32_t)v[2] < -409600) {
        for (i = 0u; i < 3u; ++i)
            w[i] = (uint32_t)((int32_t)v[i] / 512);
        return vec3_len(g, gt, w) << 9;
    }
    if (v[0] + 2048u < 4097u && (int32_t)v[1] < 2049 && (int32_t)v[1] >= -2048 && (int32_t)v[2] < 2049 &&
        (int32_t)v[2] >= -2048) {
        for (i = 0u; i < 3u; ++i)
            w[i] = v[i] << 7;
        r = vec3_len(g, gt, w);
        return (uint32_t)(((int32_t)r >= 0 ? (int32_t)r : (int32_t)(r + 127u)) >> 7);
    }
    return vec3_len(g, gt, v);
}

/* EXE 0x80049D54 (normalise): the same three cases, then VecDiv(out, the (scaled) vector, its length). Declined for a zero length. */
static int vec_normalize(const MmrGuest* g, Gte* gt, uint32_t out[3], const uint32_t v[3])
{
    uint32_t w[3], i, len;
    const uint32_t* in = v;
    if (0xC8000u < v[0] + 0x64000u || (int32_t)v[1] > 409600 || (int32_t)v[1] < -409600 ||
        (int32_t)v[2] > 409600 || (int32_t)v[2] < -409600) {
        for (i = 0u; i < 3u; ++i)
            w[i] = (uint32_t)((int32_t)v[i] / 512);
        in = w;
    } else if (v[0] + 2048u < 4097u && (int32_t)v[1] < 2049 && (int32_t)v[1] >= -2048 && (int32_t)v[2] < 2049 &&
               (int32_t)v[2] >= -2048) {
        for (i = 0u; i < 3u; ++i)
            w[i] = v[i] << 7;
        in = w;
    }
    len = vec3_len(g, gt, in);
    return vec_div3(in, len, out);
}

static void push_diff(const MmrGuest* g, uint32_t shape, const uint32_t pos[3], uint32_t d[3])
{
    d[0] = pos[0] - g->read_word(shape + 4u);
    d[1] = pos[1] - g->read_word(shape + 8u);
    d[2] = pos[2] - g->read_word(shape + 12u);
}

/* The ending of most kinds (0x8003300C): normalise the offset, scale it by the strength: out = n * s >> 12; the push is 1. */
static int push_tail(const MmrGuest* g, Gte* gt, const uint32_t d[3], uint32_t s, uint32_t out[3], uint32_t* pushed)
{
    uint32_t n[3];
    if (!vec_normalize(g, gt, n, d))
        return 0;
    out[0] = fx12(n[0], s);
    out[1] = fx12(n[1], s);
    out[2] = fx12(n[2], s);
    *pushed = 1u;
    return 1;
}

/* 0x80032FE0: strength = FixMul(word shape+28, FixDiv(FixDiv(a0, a1), div)). */
static int push_strength(const MmrGuest* g, uint32_t shape, uint32_t a0, uint32_t a1, uint32_t div, uint32_t* s)
{
    uint32_t q, a = g->read_word(shape + 28u);
    if (!mmr_fix_div(a0, a1, &q) || !mmr_fix_div(q, div, &q) || !fixmul_ok(a))
        return 0;
    *s = fixmul(a, q);
    return 1;
}

/* EXE 0x80032A10 ShapePushOut(shape, pos, div, out) on local position / output: byte 0 of the shape selects the code through
 * the jump table 0x80063CAC (12 words, read here; every target other than the ones listed is declined, so is a kind of 12 or
 * more: the original breaks). *pushed is the original's v0 (0 / 1). Nothing outside `out` is produced, and the GTE state is
 * left in `gt` for the caller to flush; returns 0 (declined) for what the header says. Targets:
 *   0x80033034 no push (kinds 1, 3, 4)       0x80032A6C kind 2: the vector at +16 / div (turned first by MatrixApply when flags
 *                                            0x1800 are set and word +0x2C points at a matrix: GTE, batch 11; declined while PGXP is on)
 *   0x80032B24 kind 0 sphere                 0x80032B0C kind 9: the same above the centre only
 *   0x80032BB4 kind 5 inner / outer falloff  0x80032E7C kind 6 height-band ring (pulls)
 *   0x80032D08 kind 7 growing                0x80032F64 kind 8 vertical cylinder
 *   0x80032D64 kind 10 falloff               0x80032DF4 kind 11 interpolated strength */
static int shape_push_out_calc(const MmrGuest* g, Gte* gt, uint32_t shape, const uint32_t pos[3], uint32_t div,
                               uint32_t out[3], uint32_t* pushed)
{
    uint32_t kind = g->read_byte(shape), target, d[3], a2, a1, v1, s, q, in[3];
    *pushed = 0u;
    if (kind >= 12u)
        return 0;                                      /* break */
    target = g->read_word(MMR_SHAPE_JUMP_TABLE + 4u * kind);
    switch (target) {
    case 0x80033034u:
        return 1;
    case 0x80032A6Cu:                                  /* kind 2 */
        in[0] = g->read_word(shape + 16u);
        in[1] = g->read_word(shape + 20u);
        in[2] = g->read_word(shape + 24u);
        if ((g->read_word(shape) & 0x1800u) == 0x1800u && g->read_word(shape + 0x2Cu) != 0u) {
            /* batch 11: the vector is turned by the matrix at word +0x2C (MatrixApply, GTE) first: the first five of the
             * eight words the original copies to the stack; a zero divisor is declined before the GTE is touched */
            uint32_t mw[5], turned[3];
            if (div == 0u || !gte_usable(g))
                return 0;
            matrix_words(g, g->read_word(shape + 0x2Cu), mw);
            matrix_apply_calc(g, mw, in, turned);
            in[0] = turned[0];
            in[1] = turned[1];
            in[2] = turned[2];
        }
        if (!vec_div3(in, div, out))
            return 0;
        *pushed = 1u;
        return 1;
    case 0x80032B0Cu:                                  /* kind 9: below the centre no push, else as kind 0 */
        if ((int32_t)g->read_word(shape + 12u) < (int32_t)pos[2])
            return 1;
        /* fall through */
    case 0x80032B24u:                                  /* kind 0 */
        push_diff(g, shape, pos, d);
        a2 = vec_len_big(g, gt, d);
        a1 = sext16(g->read_half(shape + 0x24u));
        if ((int32_t)a1 < (int32_t)a2)
            return 1;
        if (!push_strength(g, shape, a1 - a2, a1, div, &s))
            return 0;
        return push_tail(g, gt, d, s, out, pushed);
    case 0x80032BB4u: {                                /* kind 5 */
        uint32_t outer, inner, span, d1;
        push_diff(g, shape, pos, d);
        a2 = vec_len_big(g, gt, d);
        outer = sext16(g->read_half(shape + 0x26u));
        inner = sext16(g->read_half(shape + 0x24u));
        if ((int32_t)inner < (int32_t)outer) {
            if (!((int32_t)inner < (int32_t)a2)) {      /* inside the inner radius: FixDiv(+28, div), at most 1228 */
                if (!mmr_fix_div(g->read_word(shape + 28u), div, &s))
                    return 0;
                if (!((int32_t)s < 1228))
                    s = 1228u;
                return push_tail(g, gt, d, s, out, pushed);
            }
            if ((int32_t)outer < (int32_t)a2)
                return 1;
            d1 = outer - a2;                            /* between the radii: ((outer - dist)^2 / (outer - inner)^2) */
            span = outer - inner;
            if (!fixmul_ok(d1))
                return 0;
            s = fixmul(d1, d1);
            if (!fixmul_ok(span))
                return 0;
            if (!mmr_fix_div(s, fixmul(span, span), &q) || !mmr_fix_div(q, div, &q) ||
                !fixmul_ok(g->read_word(shape + 28u)))
                return 0;
            s = fixmul(g->read_word(shape + 28u), q);
        } else {
            if ((int32_t)inner < (int32_t)a2)
                return 1;
            d1 = inner - a2;                            /* inner not below outer: ((inner - dist)^2 / inner^2) */
            if (!fixmul_ok(d1))
                return 0;
            s = fixmul(d1, d1);
            if (!fixmul_ok(inner))
                return 0;
            if (!mmr_fix_div(s, fixmul(inner, inner), &q) || !mmr_fix_div(q, div, &q) ||
                !fixmul_ok(g->read_word(shape + 28u)))
                return 0;
            s = fixmul(g->read_word(shape + 28u), q);
        }
        if (!((int32_t)s < 1228))
            s = 1228u;
        return push_tail(g, gt, d, s, out, pushed);
    }
    case 0x80032D08u:                                  /* kind 7 */
        push_diff(g, shape, pos, d);
        a2 = vec_len_big(g, gt, d);
        a1 = sext16(g->read_half(shape + 0x24u));
        if ((int32_t)a1 < (int32_t)a2)
            return 1;
        if (!push_strength(g, shape, a2, a1, div, &s))
            return 0;
        return push_tail(g, gt, d, s, out, pushed);
    case 0x80032F64u:                                  /* kind 8: vertical cylinder, z of the offset dropped */
        push_diff(g, shape, pos, d);
        a2 = vec_len_big(g, gt, d);
        a1 = sext16(g->read_half(shape + 0x24u));
        if ((int32_t)a1 < (int32_t)a2)
            return 1;
        if (!(d[2] + 203u < 407u))
            return 1;
        d[2] = 0u;
        if (!push_strength(g, shape, a2, a1, div, &s))
            return 0;
        return push_tail(g, gt, d, s, out, pushed);
    case 0x80032D64u: {                                /* kind 10 */
        uint32_t outer;
        push_diff(g, shape, pos, d);
        a2 = vec_len_big(g, gt, d);
        v1 = sext16(g->read_half(shape + 0x24u));
        if (!((int32_t)v1 < (int32_t)a2)) {
            if (!mmr_fix_div(g->read_word(shape + 28u), div, &s))
                return 0;
            return push_tail(g, gt, d, s, out, pushed);
        }
        outer = sext16(g->read_half(shape + 0x26u));
        if ((int32_t)outer < (int32_t)a2 || !((int32_t)v1 < (int32_t)outer))
            return 1;
        if (!push_strength(g, shape, outer - a2, outer - v1, div, &s))
            return 0;
        return push_tail(g, gt, d, s, out, pushed);
    }
    case 0x80032DF4u: {                                /* kind 11 */
        uint32_t a, b;
        push_diff(g, shape, pos, d);
        a2 = vec_len_big(g, gt, d);
        v1 = sext16(g->read_half(shape + 0x24u));
        if ((int32_t)v1 < (int32_t)a2)
            return 1;
        a = g->read_word(shape + 28u);
        b = g->read_word(shape + 32u) - a;
        if (!fixmul_ok(b))
            return 0;
        if (!mmr_fix_div(fixmul(b, a2), v1, &q) || !mmr_fix_div(a + q, div, &s))
            return 0;
        return push_tail(g, gt, d, s, out, pushed);
    }
    case 0x80032E7Cu: {                                /* kind 6 */
        uint32_t dx, dy, dz, outer, inner, hd, sq;
        dx = pos[0] - g->read_word(shape + 4u);
        dy = pos[1] - g->read_word(shape + 8u);
        dz = pos[2] - g->read_word(shape + 12u);
        if ((int32_t)dz > 0 || (int32_t)dz < (int32_t)sext16(g->read_half(shape + 0x28u)))
            return 1;
        if (!fixmul_ok(dx))
            return 0;
        sq = fixmul(dx, dx);
        if (!fixmul_ok(dy))
            return 0;
        hd = sqrt_calc(g, gt, sq + fixmul(dy, dy));
        outer = sext16(g->read_half(shape + 0x26u));
        inner = sext16(g->read_half(shape + 0x24u));
        if ((int32_t)outer < (int32_t)hd || (int32_t)hd < (int32_t)inner)
            return 1;
        if (!mmr_fix_div(outer - hd, outer - inner, &q) || !mmr_fix_div(q, div, &q) ||
            !fixmul_ok(0u - g->read_word(shape + 28u)))
            return 0;
        s = fixmul(0u - g->read_word(shape + 28u), q);
        d[0] = dx;
        d[1] = dy;
        d[2] = dz;
        return push_tail(g, gt, d, s, out, pushed);
    }
    default:
        return 0;                                      /* a jump-table target the original has no code for */
    }
}

/* ShapePushOut as a function of guest memory: the position is read first (nothing is written before the push), `out` gets
 * three words when there is a push. */
int mmr_shape_push_out(const MmrGuest* g, uint32_t shape, uint32_t pos, uint32_t div, uint32_t out, uint32_t* v0)
{
    Gte gt;
    uint32_t p[3], o[3], pushed;
    gt.set = 0;
    p[0] = g->read_word(pos);
    p[1] = g->read_word(pos + 4u);
    p[2] = g->read_word(pos + 8u);
    if (!shape_push_out_calc(g, &gt, shape, p, div, o, &pushed))
        return 0;
    if (pushed) {
        g->write_word(out, o[0]);
        g->write_word(out + 4u, o[1]);
        g->write_word(out + 8u, o[2]);
    }
    gte_flush(g, &gt);
    *v0 = pushed;
    return 1;
}

/* 0x800332AC on locals: ShapePushOut into a temporary, added to acc when it pushes; *v0 = the new acc[2] then, else 0. */
static int shape_push_add_calc(const MmrGuest* g, Gte* gt, uint32_t shape, const uint32_t pos[3], uint32_t acc[3],
                               uint32_t radius, uint32_t* v0)
{
    uint32_t o[3], pushed;
    if (!shape_push_out_calc(g, gt, shape, pos, radius, o, &pushed))
        return 0;
    *v0 = 0u;
    if (pushed) {
        acc[0] += o[0];
        acc[1] += o[1];
        acc[2] += o[2];
        *v0 = acc[2];
    }
    return 1;
}

/* 0x800332AC ShapePushAdd(shape, pos, acc, radius): the three words of acc (a guest vector) += the push. v0 = the last sum, 0 without a push. */
int mmr_shape_push_add(const MmrGuest* g, uint32_t shape, uint32_t pos, uint32_t acc, uint32_t radius, uint32_t* v0)
{
    Gte gt;
    uint32_t p[3], o[3], pushed;
    gt.set = 0;
    p[0] = g->read_word(pos);
    p[1] = g->read_word(pos + 4u);
    p[2] = g->read_word(pos + 8u);
    if (!shape_push_out_calc(g, &gt, shape, p, radius, o, &pushed))
        return 0;
    *v0 = 0u;
    if (pushed) {
        g->write_word(acc, g->read_word(acc) + o[0]);
        g->write_word(acc + 4u, g->read_word(acc + 4u) + o[1]);
        *v0 = g->read_word(acc + 8u) + o[2];
        g->write_word(acc + 8u, *v0);
    }
    gte_flush(g, &gt);
    return 1;
}

/* The racer's push words +0x108 / +0x10C / +0x110 in units (divided by 32, towards zero), and back (times 32). */
static void racer_push_unpack(const MmrGuest* g, uint32_t racer, uint32_t acc[3])
{
    uint32_t k;
    for (k = 0u; k < 3u; ++k)
        acc[k] = (uint32_t)((int32_t)g->read_word(racer + 0x108u + 4u * k) / 32);
}

static void racer_sphere(const MmrGuest* g, uint32_t racer, uint32_t pos[3])
{
    pos[0] = g->read_word(racer + 0x190u);
    pos[1] = g->read_word(racer + 0x194u);
    pos[2] = g->read_word(racer + 0x198u);
}

/* 0x80033390 ZonePushApply(zone, racer): skipped (v0 = 1) when bit (u16 racer+0x336 & 31) of the u16 zone+2 is set; v0 = 0
 * when racer +0x31C bit 22 is clear, or when the zone word has 0x2000 and bit 20 is clear. Else the racer's push words
 * (/ 32) take ShapePushAdd(zone, sphere +0x190, radius +0x138) and go back * 32; v0 = the stored +0x110. */
int mmr_zone_push_apply(const MmrGuest* g, uint32_t zone, uint32_t racer, uint32_t* v0)
{
    Gte gt;
    uint32_t acc[3], pos[3], flags, unused, k;
    gt.set = 0;
    if (((g->read_half(zone + 2u) >> (g->read_half(racer + 0x336u) & 31u)) & 1u) != 0u) {
        *v0 = 1u;
        return 1;
    }
    flags = g->read_word(racer + 0x31Cu);
    if (((flags >> 22) & 1u) == 0u) {
        *v0 = 0u;
        return 1;
    }
    if ((g->read_word(zone) & 0x2000u) != 0u && ((flags >> 20) & 1u) == 0u) {
        *v0 = 0u;
        return 1;
    }
    racer_push_unpack(g, racer, acc);
    racer_sphere(g, racer, pos);
    if (!shape_push_add_calc(g, &gt, zone, pos, acc, g->read_word(racer + 0x138u), &unused))
        return 0;
    for (k = 0u; k < 3u; ++k)
        g->write_word(racer + 0x108u + 4u * k, acc[k] << 5);
    gte_flush(g, &gt);
    *v0 = acc[2] << 5;
    return 1;
}

/* GAME.BIN 0x800B89D0 RacerObjectPushes(racer): the list at [0x80064F5C] (next pointer at +0); each object whose word +8 is 22
 * pushes the racer: ZonePushApply's body with the shape at object + 0x4C. v0 = 0x80060000 for an empty list, else 22 after an
 * object of another type, else the last stored +0x110. A decline in a later object undoes the earlier objects' stores. */
int mmr_racer_object_pushes(const MmrGuest* g, uint32_t racer, uint32_t* v0)
{
    Gte gt;
    uint32_t obj = g->read_word(MMR_OBJECT_LIST), acc[3], pos[3], unused, k, v = 22u, saved[3];
    if (obj == 0u) {
        *v0 = 0x80060000u;
        return 1;
    }
    gt.set = 0;
    for (k = 0u; k < 3u; ++k)
        saved[k] = g->read_word(racer + 0x108u + 4u * k);
    gte_mark(g);                                       /* an object after a kind-2 matrix push may decline: the GTE goes back too */
    do {
        v = 22u;
        if (g->read_word(obj + 8u) == 22u) {
            racer_push_unpack(g, racer, acc);
            racer_sphere(g, racer, pos);
            if (!shape_push_add_calc(g, &gt, obj + 0x4Cu, pos, acc, g->read_word(racer + 0x138u), &unused)) {
                for (k = 0u; k < 3u; ++k)
                    g->write_word(racer + 0x108u + 4u * k, saved[k]);
                gte_undo(g);
                return 0;
            }
            for (k = 0u; k < 3u; ++k)
                g->write_word(racer + 0x108u + 4u * k, acc[k] << 5);
            v = acc[2] << 5;
        }
        obj = g->read_word(obj);
    } while (obj != 0u);
    gte_flush(g, &gt);
    *v0 = v;
    return 1;
}

/* GAME.BIN 0x8008DEF0 RacerHeadingVector(racer): the surface up vector (words +0x200 when racer +0x31C bit 3 is set, else the
 * s16 +0x12 / +0x14 / +0x16 of the model [+0x2E4]) crossed with (sin, cos, 0) of the heading u16 +0x13E (table 0x80017CC0, 4096 per
 * turn), normalised (VecLength, VecDiv: a zero length is declined), crossed with up again, and scaled by the speed word +0x120
 * (x 4 / 3 for locomotion 8 at +0x17C, by the compiler's multiply-by-reciprocal) into +0x1E0..+0x1E8. v0 = the scale. */
int mmr_racer_heading_vector(const MmrGuest* g, uint32_t racer, uint32_t* v0)
{
    Gte gt;
    uint32_t up[3], h[3], c[3], model = g->read_word(racer + 0x2E4u), ang, len, s, x, k, hi;
    gt.set = 0;
    if ((g->read_word(racer + 0x31Cu) >> 3) & 1u) {
        up[0] = g->read_word(racer + 0x200u);
        up[1] = g->read_word(racer + 0x204u);
        up[2] = g->read_word(racer + 0x208u);
    } else {
        up[0] = sext16(g->read_half(model + 0x12u));
        up[1] = sext16(g->read_half(model + 0x14u));
        up[2] = sext16(g->read_half(model + 0x16u));
    }
    ang = g->read_half(racer + 0x13Eu);
    h[0] = sext16(g->read_half(MMR_SIN_TABLE + ((ang & 0xFFFu) << 1)));
    h[1] = sext16(g->read_half(MMR_SIN_TABLE + (((ang + 1024u) & 0xFFFu) << 1)));
    h[2] = 0u;
    c[0] = fx12(up[1], h[2]) - fx12(up[2], h[1]);
    c[1] = fx12(up[2], h[0]) - fx12(up[0], h[2]);
    c[2] = fx12(up[0], h[1]) - fx12(up[1], h[0]);
    len = vec3_len(g, &gt, c);
    if (!vec_div3(c, len, c))
        return 0;
    h[0] = fx12(c[1], up[2]) - fx12(c[2], up[1]);
    h[1] = fx12(c[2], up[0]) - fx12(c[0], up[2]);
    h[2] = fx12(c[0], up[1]) - fx12(c[1], up[0]);
    s = g->read_word(racer + 0x120u);
    if (g->read_word(racer + 0x17Cu) == 8u) {
        x = s << 2;
        hi = (uint32_t)(((int64_t)(int32_t)x * (int64_t)0x55555556) >> 32);
        s = hi - (uint32_t)((int32_t)x >> 31);
    }
    for (k = 0u; k < 3u; ++k)
        g->write_word(racer + 0x1E0u + 4u * k, fx12(h[k], s));
    gte_flush(g, &gt);
    *v0 = s;
    return 1;
}

/* GAME.BIN 0x800932D4 RacerSurfaceGrip(racer): clock 1 now; the material record of byte +0x375 (MaterialGet, 0 = none):
 *  - byte 6 under 255: s = (byte 6 of the remembered material (+0x377, when +0x320 bit 9 and it exists) else of this record)
 *    << 12 >> 7; +0x128 = FixMul(+0x12C, s), +0x144 = FixMul(+0x148, s);
 *  - byte 7 under 255: +0x114 = FixMul(+0x11C, (256 - byte 7) << 12 >> 7);
 *  - byte 15 under 255 and +0x31C bit 3: +0x400 = now + 3000, +0x320 |= 0x200, byte +0x377 = byte +0x375.
 * Then a remembered material (+0x320 bit 9) older than +0x400 (signed, against now) is forgotten (bit cleared, +0x377 = 0).
 * v0: 0 (no memory), 0xFFFFFDFF (still remembered) or the new +0x320. The three FixMul first arguments are data: 6021 is declined,
 * the stores already made are undone. */
int mmr_racer_surface_grip(const MmrGuest* g, uint32_t racer, uint32_t* v0)
{
    uint32_t now = 0u, rec, m, s, a0, a1, f, b7, o128, o144;
    mmr_clock_now(g, 1u, &now);
    rec = mmr_material_get(g, g->read_byte(racer + 0x375u));
    o128 = g->read_word(racer + 0x128u);
    o144 = g->read_word(racer + 0x144u);
    if (rec != 0u) {
        if (g->read_byte(rec + 6u) < 255u) {
            s = g->read_byte(rec + 6u) << 12;
            if ((g->read_word(racer + 0x320u) >> 9) & 1u) {
                m = mmr_material_get(g, g->read_byte(racer + 0x377u));
                if (m != 0u)
                    s = g->read_byte(m + 6u) << 12;
                else
                    s = g->read_byte(rec + 6u) << 12;
            }
            s = (uint32_t)((int32_t)s >> 7);
            a0 = g->read_word(racer + 0x12Cu);
            if (!fixmul_ok(a0))
                return 0;
            f = fixmul(a0, s);
            a1 = g->read_word(racer + 0x148u);
            if (!fixmul_ok(a1))
                return 0;
            g->write_word(racer + 0x128u, f);
            g->write_word(racer + 0x144u, fixmul(a1, s));
        }
        if (g->read_byte(rec + 7u) < 255u) {
            b7 = g->read_byte(rec + 7u);
            a1 = (uint32_t)((int32_t)((256u - b7) << 12) >> 7);
            a0 = g->read_word(racer + 0x11Cu);
            if (!fixmul_ok(a0)) {
                g->write_word(racer + 0x128u, o128);
                g->write_word(racer + 0x144u, o144);
                return 0;
            }
            g->write_word(racer + 0x114u, fixmul(a0, a1));
        }
        if (g->read_byte(rec + 15u) < 255u && ((g->read_word(racer + 0x31Cu) >> 3) & 1u)) {
            g->write_word(racer + 0x400u, now + 3000u);
            f = g->read_word(racer + 0x320u) | 0x200u;
            a0 = g->read_byte(racer + 0x375u);
            g->write_word(racer + 0x320u, f);
            g->write_byte(racer + 0x377u, (uint8_t)a0);
        }
    }
    f = g->read_word(racer + 0x320u);
    if (((f >> 9) & 1u) == 0u) {
        *v0 = 0u;
    } else if (!((int32_t)g->read_word(racer + 0x400u) < (int32_t)now)) {
        *v0 = 0xFFFFFDFFu;
    } else {
        *v0 = f & 0xFFFFFDFFu;
        g->write_word(racer + 0x320u, *v0);
        g->write_byte(racer + 0x377u, 0u);
    }
    return 1;
}

/* EXE 0x80062CD0 AngleFold(p, q) (called by AiSteerToTarget; not an override of its own): both u16 angles masked to 12 bits and stored;
 * p is moved by +-4096 so that it is within 2048 of q. Returns the last v0: p - 4096 (stored) when q + 2048 < s16 p, else
 * p + 4096 (stored only when p + 2048 < q); p as read after the mask. */
static uint32_t angle_fold(const MmrGuest* g, uint32_t p, uint32_t q)
{
    uint32_t v, a2, a1, v1;
    v = g->read_half(p) & 0xFFFu;
    g->write_half(p, (uint16_t)v);
    v = g->read_half(q) & 0xFFFu;
    a2 = v;
    g->write_half(q, (uint16_t)v);
    a1 = sext16(g->read_half(p));
    v1 = g->read_half(p);
    if ((int32_t)(a2 + 2048u) < (int32_t)a1) {
        v = v1 - 4096u;
        g->write_half(p, (uint16_t)v);
        return v;
    }
    v = v1 + 4096u;
    if ((int32_t)(a1 + 2048u) < (int32_t)a2)
        g->write_half(p, (uint16_t)v);
    return v;
}

/* GAME.BIN 0x8008E050 AiSteerToTarget(racer): d = target (+0xE0 / +0xE4) minus the model position (s16 +0x18 / +0x1A of [+0x2E4]);
 * u16 +0xEC = Atan2(dx, dy); while +0x320 bit 0 (confused): once per 1000 ticks of clock 1 (+0x37C) a wobble from the 8-entry
 * jump table at 0x800851E8 (682, -682, 512, -512, 341, -341, 170, -170, picked by the clock's low 3 bits) goes to s16 +0x380, and
 * +0xEC += +0x380 (12 bits). +0xF8 = Sqrt(dx*dx>>12 + dy*dy>>12); then AngleFold(+0xEC, +0x13E) and its result is v0. Declined:
 * Atan2's break, FixMul first arguments dx / dy of 6021, a wobble target the original has no code for. Every store comes
 * after the last decline. */
int mmr_ai_steer_to_target(const MmrGuest* g, uint32_t racer, uint32_t* v0)
{
    Gte gt;
    uint32_t model = g->read_word(racer + 0x2E4u), dx, dy, ang, now = 0u, v, target, wobble = 0u, last, w380, dist;
    int stamp = 0, store380 = 0;
    gt.set = 0;
    dx = g->read_word(racer + 0xE0u) - sext16(g->read_half(model + 0x18u));
    dy = g->read_word(racer + 0xE4u) - sext16(g->read_half(model + 0x1Au));
    if (!mmr_atan2(g, dx, dy, &ang))
        return 0;
    ang &= 0xFFFFu;
    w380 = g->read_half(racer + 0x380u);
    last = g->read_word(racer + 0x37Cu);
    if (g->read_word(racer + 0x320u) & 1u) {
        mmr_clock_now(g, 1u, &now);
        if ((int32_t)1000 < (int32_t)(now - last)) {
            target = g->read_word(MMR_AI_WOBBLE_TABLE + 4u * (now & 7u));
            switch (target) {
            case 0x8008E104u: wobble = 682u; break;
            case 0x8008E10Cu: wobble = 0xFFFFFD56u; break;
            case 0x8008E114u: wobble = 512u; break;
            case 0x8008E11Cu: wobble = 0xFFFFFE00u; break;
            case 0x8008E124u: wobble = 341u; break;
            case 0x8008E12Cu: wobble = 0xFFFFFEABu; break;
            case 0x8008E134u: wobble = 170u; break;
            case 0x8008E13Cu: wobble = 0xFFFFFF56u; break;
            default: return 0;
            }
            stamp = 1;
            store380 = 1;
            w380 = wobble & 0xFFFFu;                    /* FixMul(wobble, 4096) = wobble */
        }
        ang = (ang + w380) & 0xFFFu;
    }
    if (!fixmul_ok(dx) || !fixmul_ok(dy))
        return 0;
    dist = sqrt_calc(g, &gt, fixmul(dx, dx) + fixmul(dy, dy));
    g->write_half(racer + 0xECu, (uint16_t)ang);
    if (stamp)
        g->write_word(racer + 0x37Cu, now);
    if (store380)
        g->write_half(racer + 0x380u, (uint16_t)w380);
    g->write_word(racer + 0xF8u, dist);
    v = angle_fold(g, racer + 0xECu, racer + 0x13Eu);
    gte_flush(g, &gt);
    *v0 = v;
    return 1;
}

/* ---- Batch 11: MatrixApply and what is built on it, rotation matrices, sound pan, camera blend, attack areas, tweens ----------
 * MatrixApply (EXE 0x8001A7C0) is the only code of the game that runs a GTE command on guest data other than the leading-zero
 * count of Sqrt. The C does not re-implement the GTE: it issues the same instructions through MmrGuest.gte_ctc2 / gte_mtc2 /
 * gte_mfc2 / gte_cop2, in the same order and form, and the plugin maps each of them to the call the recompiled code makes, so
 * the runtime leaves every GTE word as the original leaves it (the C computes only what the original computes in registers:
 * the sign / magnitude split of the vector and the final sum). The original also drives host-only PGXP shadows that C cannot
 * reach: while the PGXP engine is on (MmrGuest.gte_ok == 0) every path that would issue a GTE instruction declines. A function
 * that can decline after it issued GTE instructions brackets them with gte_mark / gte_undo. */

#define MMR_MVMVA_HIGH 0x0043E012u       /* sf 0, mx 1 (light matrix), v 3 (IR), cv 3 (none), lm 0: M * high parts */
#define MMR_MVMVA_LOW  0x004BA012u       /* sf 1, mx 1, v 3, cv 1 (BK = 0): M * low parts, shifted by 12 */

static int gte_usable(const MmrGuest* g)
{
    return g->gte_ok == 0 || g->gte_ok() != 0;
}

static void gte_mark(const MmrGuest* g)
{
    if (g->gte_mark)
        g->gte_mark();
}

static void gte_undo(const MmrGuest* g)
{
    if (g->gte_undo)
        g->gte_undo();
}

static uint32_t sext8(uint32_t v)
{
    return (uint32_t)(int32_t)(int8_t)v;
}

/* v = hi * 32768 + lo, both with the sign of v (the magnitude is split, so lo is in 0..32767 or its negative): 0x8001A800 ... */
static void split15(uint32_t v, uint32_t* hi, uint32_t* lo)
{
    uint32_t n;
    if ((int32_t)v >= 0) {
        *hi = (uint32_t)((int32_t)v >> 15);
        *lo = v & 0x7FFFu;
    } else {
        n = 0u - v;                                    /* INT_MIN stays negative: its high part comes out as +65536 */
        *hi = 0u - (uint32_t)((int32_t)n >> 15);
        *lo = 0u - (n & 0x7FFFu);
    }
}

/* The body of 0x8001A7F4 (MatrixApply after its ctc2 head, also the tail MatrixMul jumps to) on locals: v = the three input
 * words, r = out[3] = M * v + BK >> 12 per row (each row: the sum of the two commands, M * high * 8 + (M * low + BK >> 12)), for
 * the matrix and BK the GTE already holds. */
static void matrix_apply_vec(const MmrGuest* g, const uint32_t v[3], uint32_t r[3])
{
    uint32_t hi[3], lo[3], a[3], b[3], k;
    for (k = 0u; k < 3u; ++k)
        split15(v[k], &hi[k], &lo[k]);
    for (k = 0u; k < 3u; ++k)
        g->gte_mtc2(9u + k, hi[k]);
    g->gte_cop2(MMR_MVMVA_HIGH);
    for (k = 0u; k < 3u; ++k)
        a[k] = g->gte_mfc2(25u + k);
    for (k = 0u; k < 3u; ++k)
        g->gte_mtc2(9u + k, lo[k]);
    g->gte_cop2(MMR_MVMVA_LOW);
    for (k = 0u; k < 3u; ++k)
        b[k] = g->gte_mfc2(25u + k);
    for (k = 0u; k < 3u; ++k)
        r[k] = b[k] + (a[k] << 3);
}

/* The head of MatrixApply and the whole of it: the matrix words go to ctrl 8..12, BK (13..15) is zeroed, then matrix_apply_vec. */
static void matrix_apply_calc(const MmrGuest* g, const uint32_t m[5], const uint32_t v[3], uint32_t r[3])
{
    uint32_t k;
    for (k = 0u; k < 5u; ++k)
        g->gte_ctc2(8u + k, m[k]);
    for (k = 13u; k < 16u; ++k)
        g->gte_ctc2(k, 0u);
    matrix_apply_vec(g, v, r);
}

/* The matrix words of a guest 3x3 s16 matrix (the five loads MatrixApply makes: 4 words and the half at +16). */
static void matrix_words(const MmrGuest* g, uint32_t m, uint32_t w[5])
{
    w[0] = g->read_word(m);
    w[1] = g->read_word(m + 4u);
    w[2] = g->read_word(m + 8u);
    w[3] = g->read_word(m + 12u);
    w[4] = sext16(g->read_half(m + 16u));
}

/* The same five words of a matrix kept as nine halves (a stack matrix of the original, little endian pairs). */
static void matrix_words_from_halves(const uint32_t h[9], uint32_t w[5])
{
    w[0] = (h[0] & 0xFFFFu) | ((h[1] & 0xFFFFu) << 16);
    w[1] = (h[2] & 0xFFFFu) | ((h[3] & 0xFFFFu) << 16);
    w[2] = (h[4] & 0xFFFFu) | ((h[5] & 0xFFFFu) << 16);
    w[3] = (h[6] & 0xFFFFu) | ((h[7] & 0xFFFFu) << 16);
    w[4] = sext16(h[8]);
}

static void vec_words(const MmrGuest* g, uint32_t v, uint32_t w[3])
{
    w[0] = g->read_word(v);
    w[1] = g->read_word(v + 4u);
    w[2] = g->read_word(v + 8u);
}

/* EXE 0x8001A7C0 MatrixApply(out, v, m): out[3] = M * v >> 12 for the 3x3 s16 matrix at m (nine halves) and the three words at v;
 * v0 = out. Five matrix loads, three vector loads, then the GTE sequence, then three stores (out may be v). Declines while
 * the PGXP engine is on. */
int mmr_matrix_apply(const MmrGuest* g, uint32_t out, uint32_t v, uint32_t m, uint32_t* v0)
{
    uint32_t w[5], x[3], r[3];
    if (!gte_usable(g))
        return 0;
    matrix_words(g, m, w);
    vec_words(g, v, x);
    matrix_apply_calc(g, w, x, r);
    g->write_word(out, r[0]);
    g->write_word(out + 4u, r[1]);
    g->write_word(out + 8u, r[2]);
    *v0 = out;
    return 1;
}

/* GAME.BIN 0x8009234C RacerSidePoints(racer): the points (-200, 0, 0) and (200, 0, 0) at +0x3D8 / +0x3E4 turned by the heading
 * (s16 +0x13E; matrix (cos, sin, 0, -sin, cos, 0, 0, 0, 4096) from the sine table 0x80017CC0, built in a stack frame) through
 * MatrixApply, then + the position words +0x184 / +0x188 / +0x18C divided by 32 (towards zero). v0 = the last sum (+0x3EC). */
int mmr_racer_side_points(const MmrGuest* g, uint32_t racer, uint32_t* v0)
{
    uint32_t h, s, c, hv[9], w[5], x[3], r[3], p[3], k, t;
    if (!gte_usable(g))
        return 0;
    g->write_word(racer + 0x3D8u, 0xFFFFFF38u);            /* -200 */
    g->write_word(racer + 0x3DCu, 0u);
    g->write_word(racer + 0x3E0u, 0u);
    g->write_word(racer + 0x3E4u, 200u);
    g->write_word(racer + 0x3E8u, 0u);
    g->write_word(racer + 0x3ECu, 0u);
    h = sext16(g->read_half(racer + 0x108u + 0x36u));
    c = g->read_half(MMR_SIN_TABLE + 2u * ((h + 1024u) & 0xFFFu));
    s = g->read_half(MMR_SIN_TABLE + 2u * (h & 0xFFFu));
    hv[0] = c;
    hv[1] = s;
    hv[2] = 0u;
    hv[3] = 0u - s;
    hv[4] = c;
    hv[5] = hv[6] = hv[7] = 0u;
    hv[8] = 4096u;
    matrix_words_from_halves(hv, w);
    vec_words(g, racer + 0x3D8u, x);
    matrix_apply_calc(g, w, x, r);
    for (k = 0u; k < 3u; ++k)
        g->write_word(racer + 0x3D8u + 4u * k, r[k]);
    vec_words(g, racer + 0x3E4u, x);
    matrix_apply_calc(g, w, x, r);
    for (k = 0u; k < 3u; ++k)
        g->write_word(racer + 0x3E4u + 4u * k, r[k]);
    for (k = 0u; k < 3u; ++k) {
        t = g->read_word(racer + 0x184u + 4u * k);
        p[k] = (uint32_t)((int32_t)(((int32_t)t < 0) ? t + 31u : t) >> 5);
    }
    for (k = 0u; k < 3u; ++k)
        g->write_word(racer + 0x3D8u + 4u * k, g->read_word(racer + 0x3D8u + 4u * k) + p[k]);
    for (k = 0u; k < 3u; ++k)
        g->write_word(racer + 0x3E4u + 4u * k, g->read_word(racer + 0x3E4u + 4u * k) + p[k]);
    *v0 = g->read_word(racer + 0x3ECu);
    return 1;
}

/* EXE 0x800366BC RacerStickHeadingBuild(racer): the stick of the player slot u16 +0x336 (PadAction 5 and 6: x negated * 32, y
 * negated sign-extended * 32) is turned by a matrix made of the camera record 0x800702C0 (rows: the s16 pairs at +0 and +6 each
 * normalised by VecLength / VecDiv, and (0, 0, -4096)) through MatrixApply, then normalised again. Stores the heading
 * Atan2(x, y) of it (the previous heading, u16 +0x13E, when the clamped stick length is not positive) at u16 +0x3B0 and the
 * length (at most 4096) at u16 +0x3B2; with player word +0x3C == 2 and a positive 16-bit length the heading turns by 2048.
 * v0 is the length shifted by 16 when that is not positive, else 2, else the turned heading. Declines (nothing written, the GTE
 * state as it was): PGXP on, a zero length in one of the three VecDiv (the stick centred is the usual one), Atan2's break. */
int mmr_racer_stick_heading_build(const MmrGuest* g, uint32_t racer, uint32_t* v0)
{
    Gte gt;
    uint32_t pad, v, stick[3], cam[3], row2[3], hv[9], w[5], len, s2, r[3], heading, rec;
    if (!gte_usable(g))
        return 0;
    gt.set = 0;
    pad = g->read_half(racer + 0x336u);
    v = mmr_pad_action(g, pad, 5u, 0u);
    stick[0] = (0u - sext8(v)) << 5;
    v = mmr_pad_action(g, g->read_half(racer + 0x336u), 6u, 0u);
    stick[1] = 0u - (sext8(v) << 5);
    stick[2] = 0u;
    s2 = vec3_len(g, &gt, stick);
    cam[0] = sext16(g->read_half(MMR_CAMERA_REC));
    cam[1] = sext16(g->read_half(MMR_CAMERA_REC + 2u));
    cam[2] = 0u;
    len = vec3_len(g, &gt, cam);
    if (!vec_div3(cam, len, row2))
        return 0;
    hv[0] = row2[0];
    hv[1] = row2[1];
    hv[2] = row2[2];
    cam[0] = sext16(g->read_half(MMR_CAMERA_REC + 6u));
    cam[1] = sext16(g->read_half(MMR_CAMERA_REC + 8u));
    cam[2] = 0u;
    len = vec3_len(g, &gt, cam);
    if (!vec_div3(cam, len, row2))
        return 0;
    hv[3] = row2[0];
    hv[4] = row2[1];
    hv[5] = row2[2];
    hv[6] = 0u;
    hv[7] = 0u;
    hv[8] = 0xF000u;                                   /* -4096 */
    matrix_words_from_halves(hv, w);
    gte_mark(g);
    matrix_apply_calc(g, w, stick, r);
    if ((int32_t)s2 >= 4097)
        s2 = 4096u;
    len = vec3_len(g, &gt, r);
    if (!vec_div3(r, len, stick)) {
        gte_undo(g);
        return 0;
    }
    if ((int32_t)s2 > 0) {
        if (!mmr_atan2(g, stick[0], stick[1], &heading)) {
            gte_undo(g);
            return 0;
        }
    } else {
        heading = g->read_half(racer + 0x13Eu);
    }
    g->write_half(racer + 0x3B0u, (uint16_t)heading);
    g->write_half(racer + 0x3B2u, (uint16_t)s2);
    *v0 = s2 << 16;
    if ((int32_t)(s2 << 16) > 0) {
        *v0 = 2u;
        rec = g->read_word(MMR_PLAYER_RECORDS + 48u * g->read_half(racer + 0x336u) + 0x3Cu);
        if (rec == 2u) {
            heading = (g->read_half(racer + 0x3B0u) + 2048u) & 0xFFFu;
            g->write_half(racer + 0x3B0u, (uint16_t)heading);
            *v0 = heading;
        }
    }
    gte_flush(g, &gt);
    return 1;
}

/* FixMul on a first argument that may be 6021: *bad is set (the caller then declines before it writes anything). */
static uint32_t fm_chk(uint32_t a, uint32_t b, int* bad)
{
    if (a == MMR_GRAVITY_ARG)
        *bad = 1;
    return fixmul(a, b);
}

/* EXE 0x800491B8 MatrixInverse(out, m): the 3x3 s16 matrix at m (nine halves) and the translation words at +20 / +24 / +28.
 * out = the inverse of the rotation by cofactors (each product a FixMul, each cofactor a difference) times FixReciprocal of the
 * determinant (halves stored at out +0..+16); out words +20 / +24 / +28 = -translation turned by the new matrix (MatrixApply).
 * A zero determinant gives MatrixIdentity(out) (v0 = out). v0 otherwise = the last word stored. Declines (nothing written,
 * GTE untouched): a FixMul first argument of 6021 on the way (the nine reciprocal products included), PGXP on (the
 * translation goes through MatrixApply). */
int mmr_matrix_inverse(const MmrGuest* g, uint32_t out, uint32_t m, uint32_t* v0)
{
    uint32_t h[9], f[9], c48, c52, c56, c60, det, r, k, w[5], vt[3], t[3];
    uint32_t fp, s4, s5, s6, s7, f1, f2, f3, f4, f5, f6, f7, f8, f9;
    int bad = 0;
    for (k = 0u; k < 9u; ++k)
        h[k] = sext16(g->read_half(m + 2u * k));
    f1 = fm_chk(h[4], h[8], &bad);
    f2 = fm_chk(h[7], h[5], &bad);
    fp = f1 - f2;                                      /* cofactor 0 */
    f3 = fm_chk(h[6], h[5], &bad);
    f4 = fm_chk(h[3], h[8], &bad);
    c48 = f3 - f4;
    f5 = fm_chk(h[3], h[7], &bad);
    f6 = fm_chk(h[6], h[4], &bad);
    c52 = f5 - f6;
    f7 = fm_chk(h[7], h[2], &bad);
    f8 = fm_chk(h[1], h[8], &bad);
    s5 = f7 - f8;
    f9 = fm_chk(h[0], h[8], &bad);
    f1 = fm_chk(h[6], h[2], &bad);
    c56 = f9 - f1;
    f2 = fm_chk(h[6], h[1], &bad);
    f3 = fm_chk(h[0], h[7], &bad);
    c60 = f2 - f3;
    f4 = fm_chk(h[1], h[5], &bad);
    f5 = fm_chk(h[4], h[2], &bad);
    s4 = f4 - f5;
    f6 = fm_chk(h[3], h[2], &bad);
    f7 = fm_chk(h[0], h[5], &bad);
    s6 = f6 - f7;
    f8 = fm_chk(h[0], h[4], &bad);
    f9 = fm_chk(h[3], h[1], &bad);
    s7 = f8 - f9;
    f1 = fm_chk(fp, h[0], &bad);
    f2 = fm_chk(s5, h[3], &bad);
    f3 = fm_chk(s4, h[6], &bad);
    det = f1 + f2 + f3;
    if (det == 0u) {
        if (bad)
            return 0;
        *v0 = mmr_matrix_identity(g, out);
        return 1;
    }
    if (!mmr_fix_reciprocal(det, &r))
        return 0;
    f[0] = fm_chk(r, fp, &bad);
    f[1] = fm_chk(r, s5, &bad);
    f[2] = fm_chk(r, s4, &bad);
    f[3] = fm_chk(r, c48, &bad);
    f[4] = fm_chk(r, c56, &bad);
    f[5] = fm_chk(r, s6, &bad);
    f[6] = fm_chk(r, c52, &bad);
    f[7] = fm_chk(r, c60, &bad);
    f[8] = fm_chk(r, s7, &bad);
    if (bad || !gte_usable(g))
        return 0;
    for (k = 0u; k < 9u; ++k)
        g->write_half(out + 2u * k, (uint16_t)f[k]);
    vt[0] = 0u - g->read_word(m + 20u);
    vt[1] = 0u - g->read_word(m + 24u);
    vt[2] = 0u - g->read_word(m + 28u);
    matrix_words(g, out, w);
    matrix_apply_calc(g, w, vt, t);
    g->write_word(out + 20u, t[0]);
    g->write_word(out + 24u, t[1]);
    g->write_word(out + 28u, t[2]);
    *v0 = t[2];
    return 1;
}

/* The sine table 0x80017CC0 as the rotation code reads it: s16 entry of an angle (4096 per turn). */
static uint32_t sin_entry(const MmrGuest* g, uint32_t angle)
{
    return sext16(g->read_half(MMR_SIN_TABLE + 2u * (angle & 0xFFFu)));
}

/* EXE 0x80048FAC RotMatrixYXZ(out, rx, ry, rz): the 3x3 s16 matrix at out (nine halves) of Rz(-rz) * Rx(-rx) * Ry(-ry), angles
 * 4096 per turn (the low 16 bits, sign-extended, negated), from the sine table 0x80017CC0 and fourteen FixMuls; v0 = the last
 * FixMul (the half at +16). Declines (nothing written) when a FixMul first argument would be 6021 (they are table values
 * and their negations: never in the real table, checked anyway since the table is read at run time). */
int mmr_rot_matrix_yxz(const MmrGuest* g, uint32_t out, uint32_t rx, uint32_t ry, uint32_t rz, uint32_t* v0)
{
    uint32_t nx = 0u - sext16(rx), ny = 0u - sext16(ry), nz = 0u - sext16(rz);
    uint32_t sx = sin_entry(g, nx), cx = sin_entry(g, nx + 1024u);
    uint32_t sy = sin_entry(g, ny), cy = sin_entry(g, ny + 1024u);
    uint32_t sz = sin_entry(g, nz), cz = sin_entry(g, nz + 1024u);
    uint32_t nsy = 0u - sy, nsx = 0u - sx, nsz = 0u - sz;
    uint32_t m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, o[9];
    int bad = 0;
    m1 = fm_chk(nsy, nsx, &bad);                       /* fp */
    m2 = fm_chk(cy, nsx, &bad);                        /* s7 */
    m3 = fm_chk(cz, cy, &bad);
    m4 = fm_chk(nsz, m1, &bad);
    o[0] = m3 + m4;
    m5 = fm_chk(nsz, cx, &bad);
    o[1] = m5;
    m6 = fm_chk(cz, sy, &bad);
    m7 = fm_chk(nsz, m2, &bad);
    o[2] = m6 + m7;
    m8 = fm_chk(sz, cy, &bad);
    m9 = fm_chk(cz, m1, &bad);
    o[3] = m8 + m9;
    m10 = fm_chk(cz, cx, &bad);
    o[4] = m10;
    m11 = fm_chk(sz, sy, &bad);
    m12 = fm_chk(cz, m2, &bad);
    o[5] = m11 + m12;
    m13 = fm_chk(cx, nsy, &bad);
    o[6] = m13;
    m14 = fm_chk(cx, cy, &bad);
    o[7] = sx;                                         /* the low half of the word stored at sp+16 */
    o[8] = m14;
    if (bad)
        return 0;
    for (m1 = 0u; m1 < 9u; ++m1)
        g->write_half(out + 2u * m1, (uint16_t)o[m1]);
    *v0 = m14;
    return 1;
}

/* EXE 0x80026D94 NodeSetPose(key, mat): RotMatrixYXZ(mat, key[0] << 4, key[1] << 4, key[2] << 4) (bytes), then the three s16 at
 * key +4 / +6 / +8 (read after the matrix stores: the key may overlap the matrix) go to the words mat +20 / +24 / +28. v0 = the
 * s16 at +4. Declines when RotMatrixYXZ does. */
int mmr_node_set_pose(const MmrGuest* g, uint32_t key, uint32_t mat, uint32_t* v0)
{
    uint32_t a = g->read_byte(key) << 4, b = g->read_byte(key + 1u) << 4, c = g->read_byte(key + 2u) << 4, unused, t[3];
    if (!mmr_rot_matrix_yxz(g, mat, a, b, c, &unused))
        return 0;
    t[0] = sext16(g->read_half(key + 4u));
    t[1] = sext16(g->read_half(key + 6u));
    t[2] = sext16(g->read_half(key + 8u));
    g->write_word(mat + 20u, t[0]);
    g->write_word(mat + 24u, t[1]);
    g->write_word(mat + 28u, t[2]);
    *v0 = t[0];
    return 1;
}

/* EXE 0x80026D24 NodeSetPoseBytes(key, mat): as NodeSetPose with the translation from three signed bytes at key +3 / +4 / +5,
 * doubled; v0 = the first. */
int mmr_node_set_pose_bytes(const MmrGuest* g, uint32_t key, uint32_t mat, uint32_t* v0)
{
    uint32_t a = g->read_byte(key) << 4, b = g->read_byte(key + 1u) << 4, c = g->read_byte(key + 2u) << 4, unused, t[3];
    if (!mmr_rot_matrix_yxz(g, mat, a, b, c, &unused))
        return 0;
    t[0] = sext8(g->read_byte(key + 3u)) << 1;
    t[1] = sext8(g->read_byte(key + 4u)) << 1;
    t[2] = sext8(g->read_byte(key + 5u)) << 1;
    g->write_word(mat + 20u, t[0]);
    g->write_word(mat + 24u, t[1]);
    g->write_word(mat + 28u, t[2]);
    *v0 = t[0];
    return 1;
}

#define MMR_SOUND_STEREO 0x80078EF2u     /* byte: 0 = mono sound option */

/* EXE 0x8004521C SoundDistancePan(volume, vec, left, right): the distance of the sound source vec (three words) is the Sqrt
 * of the sum of its FixMul squares. Beyond 8192 both gains (s16 at left / right) are 0 (v0 = 0). The volume (s16) is kept
 * inside 2048, and between 2048 and 8192 reduced linearly (a0 - a0 * (d - 2048) / 6144, by the multiplier 0x2AAAAAAB). Without
 * the stereo option (byte 0x80078EF2 == 0) both gains are that volume and v0 is Atan2(-x, z); else the angle (Atan2(-x, z)
 * & 0xFFF, in four ranges 0..1024, 1025..3071, 3072..4095) picks two entries of the sine table and each gain is
 * FixMul(volume << 12, entry) >> 12 (v0 = the right one). The last Sqrt leaves GTE LZCS / LZCR. Declines (nothing written):
 * a component of vec equal to 6021 (the first FixMul argument), Atan2's break. */
int mmr_sound_distance_pan(const MmrGuest* g, uint32_t volume, uint32_t vec, uint32_t left, uint32_t right, uint32_t* v0)
{
    Gte gt;
    uint32_t x = g->read_word(vec), y = g->read_word(vec + 4u), z = g->read_word(vec + 8u);
    uint32_t dist, s2, ang, a0, p, q, hi, s0, gl, gr, vl, vr, i;
    if (!fixmul_ok(x) || !fixmul_ok(y) || !fixmul_ok(z))
        return 0;
    gt.set = 0;
    dist = sqrt_calc(g, &gt, fixmul(x, x) + fixmul(y, y) + fixmul(z, z));
    if ((int32_t)dist >= 8193) {
        g->write_half(left, 0u);
        g->write_half(right, 0u);
        gte_flush(g, &gt);
        *v0 = 0u;
        return 1;
    }
    if ((int32_t)dist < 2049) {
        s2 = sext16(volume);
    } else {
        a0 = sext16(volume);
        p = a0 * (dist - 2048u);                        /* mult / mflo: the low 32 bits */
        hi = (uint32_t)((uint64_t)((int64_t)(int32_t)p * 0x2AAAAAABLL) >> 32);
        q = (uint32_t)((int32_t)hi >> 10) - (uint32_t)((int32_t)p >> 31);
        s2 = a0 - q;
    }
    if (!mmr_atan2(g, 0u - x, z, &ang))
        return 0;
    if (g->read_byte(MMR_SOUND_STEREO) == 0u) {
        g->write_half(left, (uint16_t)s2);
        g->write_half(right, (uint16_t)s2);
        gte_flush(g, &gt);
        *v0 = ang;
        return 1;
    }
    s0 = ang & 0xFFFu;
    s2 <<= 12;
    if ((int32_t)s0 < 1025) {
        s0 = (s0 + 1024u) >> 1;
        i = s0 + 1024u;
        gl = sext16(g->read_half(MMR_SIN_TABLE + 2u * (i & 0xFFFu)));
        vl = (uint32_t)((int32_t)fixmul(s2, gl) >> 12);
        gr = sext16(g->read_half(MMR_SIN_TABLE + 2u * s0));
    } else if ((int32_t)s0 >= 3072) {
        i = sext16(s0 - 3072u);
        s0 = (uint32_t)((int32_t)(i + ((s0 - 3072u) << 16 >> 31)) >> 1);
        gl = sext16(g->read_half(MMR_SIN_TABLE + 2u * ((s0 + 1024u) & 0xFFFu)));
        vl = (uint32_t)((int32_t)fixmul(s2, gl) >> 12);
        gr = sext16(g->read_half(MMR_SIN_TABLE + 2u * (s0 & 0xFFFu)));
    } else {
        i = sext16(s0 - 1024u);
        s0 = i + ((s0 - 1024u) << 16 >> 31);
        gl = sext16(g->read_half(MMR_SIN_TABLE + (s0 & 0x1FFEu)));
        s0 = (uint32_t)((int32_t)s0 >> 1);
        vl = (uint32_t)((int32_t)fixmul(s2, gl) >> 12);
        gr = sext16(g->read_half(MMR_SIN_TABLE + 2u * ((s0 + 1024u) & 0xFFFu)));
    }
    g->write_half(left, (uint16_t)vl);
    vr = (uint32_t)((int32_t)fixmul(s2, gr) >> 12);
    g->write_half(right, (uint16_t)vr);
    gte_flush(g, &gt);
    *v0 = vr;
    return 1;
}

#define MMR_CAMERA_BLEND_OFF  0x8006FFB1u /* byte: nonzero = blends are cut (every slot snaps) */
#define MMR_CAMERA_FRAME_MS   0x80070098u /* word: the frame time subtracted from the clock */

/* EXE 0x80021C30 CameraBlendSlotStep(slot, now): one 28-byte blend slot of words {0 accel, 4 vel, 8 value, 12 target, 16, 20 mid
 * time, 24 end time} (4 fraction bits). Snaps (value = target & ~15, the other words 0; v0 = that) when the blend flag byte is
 * set, the end time is 0 or not after `now`; before the mid time it accelerates (value += FixMul(vel, dt), vel += FixMul(accel,
 * dt), dt = (now - frame time) * 4); from the mid time it recomputes accel = FixDiv(-FixMul(vel, vel), (target - value) * 2) and
 * the end time (now + FixDiv(-vel, accel) / 4) once, then brakes the same way, snapping when the end time has passed. v0 = the
 * last FixMul (the new vel step) or the snapped value. Declines (nothing written): FixMul first arguments of 6021 (vel, accel),
 * a zero FixDiv divisor. */
int mmr_camera_blend_slot_step(const MmrGuest* g, uint32_t slot, uint32_t now, uint32_t* v0)
{
    uint32_t s0 = g->read_word(slot), s4 = g->read_word(slot + 4u), s8 = g->read_word(slot + 8u), s12 = g->read_word(slot + 12u);
    uint32_t s20 = g->read_word(slot + 20u), s24 = g->read_word(slot + 24u);
    uint32_t frame, dt, f1, f2, q, r, d, snapped;
    int reset = 1;
    if (g->read_byte(MMR_CAMERA_BLEND_OFF) == 0u && s24 != 0u && (int32_t)now < (int32_t)s24) {
        frame = g->read_word(MMR_CAMERA_FRAME_MS);
        dt = (now - frame) << 2;
        if ((int32_t)now < (int32_t)s20) {
            reset = 0;
        } else {
            if (!fixmul_ok(s4))
                return 0;
            f1 = fixmul(s4, s4);
            d = (s12 - s8) << 1;
            if (!mmr_fix_div(0u - f1, d, &q))
                return 0;
            s0 = q;
            if (q != 0u) {
                if (!mmr_fix_div(0u - s4, q, &r))
                    return 0;
                s24 = now + (uint32_t)((int32_t)r >> 2);
            }
            reset = !((int32_t)now < (int32_t)s24);
        }
        if (!reset) {
            if (!fixmul_ok(s4))
                return 0;
            f1 = fixmul(s4, dt);
            s8 += f1;
            if (!fixmul_ok(s0))
                return 0;
            f2 = fixmul(s0, dt);
            s4 += f2;
            g->write_word(slot, s0);
            g->write_word(slot + 4u, s4);
            g->write_word(slot + 8u, s8);
            g->write_word(slot + 24u, s24);
            *v0 = f2;
            return 1;
        }
    }
    snapped = (uint32_t)((int32_t)s12 >> 4) << 4;
    g->write_word(slot, 0u);
    g->write_word(slot + 4u, 0u);
    g->write_word(slot + 16u, 0u);
    g->write_word(slot + 20u, 0u);
    g->write_word(slot + 24u, 0u);
    g->write_word(slot + 8u, snapped);
    g->write_word(slot + 12u, snapped);
    *v0 = snapped;
    return 1;
}

#define MMR_ATTACK_RECORDS    0x800BF170u /* GAME.BIN: attack records, 176 bytes per character, 88 per variant, 20 per level */

/* GAME.BIN 0x800B4C54 AttackAreaHasTargets(racer, radius, height, half angle, mode): clears bit 27 of the racer word +0x2A0, then
 * looks at the other racers of the table 0x800682C8 (count: bits 9..12 of the word 0x80065A10, read again at every step) for
 * one that is targetable (word +0x31C bit 20), whose z (+0x198) is within `height` of the racer's, whose distance entry
 * (racer +0x338 + 4 j) is not above `radius` (unsigned) and, in the modes 2 and 3 (mode 1: no angle test; any other mode: no
 * hit), whose bearing Atan2(dx, dy) (+2048 for mode 3) relative to the heading (+0x13E) is within +-half angle after being
 * folded into -2048..2048. The first hit sets bit 27 of +0x2A0 and returns 1; 0 without a hit. Declines (the word +0x2A0 as it
 * was): Atan2's break. */
int mmr_attack_area_has_targets(const MmrGuest* g, uint32_t racer, uint32_t radius, uint32_t height, uint32_t half,
                                uint32_t mode, uint32_t* v0)
{
    uint32_t old = g->read_word(racer + 0x2A0u), z = g->read_word(racer + 0x198u), lo, hi, h3, h5, i, other, e, dx, dy, ang;
    lo = z - height;
    hi = z + height;
    g->write_word(racer + 0x2A0u, old & 0xF7FFFFFFu);
    h3 = sext16(half);
    h5 = 0u - h3;
    for (i = 0u; i < ((g->read_word(0x80065A10u) >> 9) & 0xFu); ++i) {
        other = g->read_word(MMR_RACER_TABLE + 4u * i);
        if (other == racer)
            continue;
        if (((g->read_word(other + 0x31Cu) >> 20) & 1u) == 0u)
            continue;
        e = g->read_word(other + 0x198u);
        if ((int32_t)e < (int32_t)lo || (int32_t)hi < (int32_t)e)
            continue;
        if (radius < g->read_word(racer + 0x338u + 4u * i))
            continue;
        if (mode != 1u) {
            if (mode - 2u >= 2u)
                continue;
            dx = g->read_word(other + 0x190u) - g->read_word(racer + 0x190u);
            dy = g->read_word(other + 0x194u) - g->read_word(racer + 0x194u);
            if (!mmr_atan2(g, dx, dy, &ang)) {
                g->write_word(racer + 0x2A0u, old);
                return 0;
            }
            if (mode == 3u)
                ang += 2048u;
            e = ang - g->read_half(racer + 0x13Eu);
            while ((int32_t)sext16(e) >= 2049)
                e -= 4096u;
            while ((int32_t)sext16(e) < -2048)
                e += 4096u;
            e = sext16(e);
            if ((int32_t)h3 < (int32_t)e || (int32_t)e < (int32_t)h5)
                continue;
        }
        g->write_word(racer + 0x2A0u, g->read_word(racer + 0x2A0u) | 0x08000000u);
        *v0 = 1u;
        return 1;
    }
    *v0 = 0u;
    return 1;
}

/* GAME.BIN 0x800B4B1C AttackVariantHasTargets(racer, level, variant): the attack record at 0x800BF170 + 176 * (byte +0x334) +
 * 88 * (variant & 0xFF) + 20 * ((level - 1) & 0xFF): area mode 2 when its low nibble of word +16 is positive, else from the
 * flag word +0: bits 3 and 4 -> 1, bit 4 -> 3, bit 3 -> 2 (neither: no area); AttackAreaHasTargets(racer, s16 +4, +6, +8,
 * mode). v0 = the variant (low byte) when the area has a target, else -1. Declines when AttackAreaHasTargets does. */
int mmr_attack_variant_has_targets(const MmrGuest* g, uint32_t racer, uint32_t level, uint32_t variant, uint32_t* v0)
{
    uint32_t s0 = variant & 0xFFu, lv = (level - 1u) & 0xFFu, ch = g->read_byte(racer + 0x334u), rec, flags, mode, hit;
    rec = MMR_ATTACK_RECORDS + 176u * ch + 88u * s0 + 20u * lv;
    if ((int32_t)(g->read_word(rec + 16u) & 0xFu) > 0) {
        mode = 2u;
    } else {
        flags = g->read_word(rec);
        if ((flags & 0x18u) == 0x18u) {
            mode = 1u;
        } else if ((flags & 0x10u) != 0u) {
            mode = 3u;
        } else if ((flags & 0x8u) != 0u) {
            mode = 2u;
        } else {
            *v0 = 0xFFFFFFFFu;
            return 1;
        }
    }
    if (!mmr_attack_area_has_targets(g, racer, sext16(g->read_half(rec + 4u)), sext16(g->read_half(rec + 6u)),
                                     sext16(g->read_half(rec + 8u)), mode, &hit))
        return 0;
    *v0 = (hit & 0xFFu) != 0u ? s0 : 0xFFFFFFFFu;
    return 1;
}

/* EXE 0x8003A7C0 TweenStart16(tween, from, to, duration, curve, a, b): the three arguments after a3 are stack bytes (the low
 * byte of the words at sp+16 / +20 / +24). u16 +0xC = to, u16 +0xA and +8 = from, the word +0xC read back (its upper half is
 * whatever was there) with the curve nibble (bits 24..27) replaced by curve & 15; curve 1..2: bits 28..31 = a, byte +0xE = 0;
 * curve 5: bits 28..31 and byte +0xE cleared / 0; any other curve (0, 3, 4, 6 and up): bits 28..31 = a, byte +0xE = b. Then
 * word +4 = duration and word +0 = ClockNow(1), which is also v0. */
uint32_t mmr_tween_start16(const MmrGuest* g, uint32_t t, uint32_t from, uint32_t to, uint32_t duration, uint32_t curve,
                           uint32_t a, uint32_t b)
{
    uint32_t w, now;
    curve &= 0xFFu;
    a &= 0xFFu;
    b &= 0xFFu;
    g->write_half(t + 12u, (uint16_t)to);
    w = g->read_word(t + 12u);
    g->write_half(t + 10u, (uint16_t)from);
    g->write_half(t + 8u, (uint16_t)from);
    w = (w & 0xF0FFFFFFu) | ((curve & 0xFu) << 24);
    g->write_word(t + 12u, w);
    if (curve == 0u || (curve >= 3u && curve != 5u)) {
        g->write_word(t + 12u, (g->read_word(t + 12u) & 0x0FFFFFFFu) | (a << 28));
        g->write_byte(t + 14u, (uint8_t)b);
    } else if (curve < 3u) {
        g->write_word(t + 12u, (w & 0x0FFFFFFFu) | (a << 28));
        g->write_byte(t + 14u, 0u);
    } else {
        g->write_word(t + 12u, w & 0x0FFFFFFFu);
        g->write_byte(t + 14u, 0u);
    }
    g->write_word(t + 4u, duration);
    (void)mmr_clock_now(g, 1u, &now);
    g->write_word(t, now);
    return now;
}

/* EXE 0x8003AA98 ColorTweenStart(tween, from rgb, to rgb, duration, curve, a, b): three stack arguments (the low bytes of the
 * words at sp+16 / +20 and the byte at sp+24). Three bytes from `to` go to +0x10..+0x12, then three from `from` to +0xC..+0xE and
 * the same three again (read after those stores) to +8..+0xA; byte +0xF = curve; byte +0x13 = a and +0xB = b for curve 0, 3, 4
 * and 6 and up; a and 0 for curves 1..2; 0 and 0 for curve 5; then word +4 = duration and word +0 = ClockNow(1), which is v0. */
uint32_t mmr_color_tween_start(const MmrGuest* g, uint32_t t, uint32_t from, uint32_t to, uint32_t duration, uint32_t curve,
                               uint32_t a, uint32_t b)
{
    uint32_t k, now;
    uint8_t c[3];
    curve &= 0xFFu;
    for (k = 0u; k < 3u; ++k)
        c[k] = g->read_byte(to + k);
    for (k = 0u; k < 3u; ++k)
        g->write_byte(t + 16u + k, c[k]);
    for (k = 0u; k < 3u; ++k)
        c[k] = g->read_byte(from + k);
    for (k = 0u; k < 3u; ++k)
        g->write_byte(t + 12u + k, c[k]);
    for (k = 0u; k < 3u; ++k)
        c[k] = g->read_byte(from + k);
    for (k = 0u; k < 3u; ++k)
        g->write_byte(t + 8u + k, c[k]);
    g->write_byte(t + 15u, (uint8_t)curve);
    if (curve == 0u || (curve >= 3u && curve != 5u)) {
        g->write_byte(t + 19u, (uint8_t)a);
        g->write_byte(t + 11u, (uint8_t)b);
    } else if (curve < 3u) {
        g->write_byte(t + 19u, (uint8_t)a);
        g->write_byte(t + 11u, 0u);
    } else {
        g->write_byte(t + 19u, 0u);
        g->write_byte(t + 11u, 0u);
    }
    g->write_word(t + 4u, duration);
    (void)mmr_clock_now(g, 1u, &now);
    g->write_word(t, now);
    return now;
}

#define MMR_PRIM_PTR     0x80068AFCu     /* word: where the next primitive goes */
#define MMR_PRIM_COUNT   0x80068B00u     /* word: primitives built */
#define MMR_OT_BASE_PTR  0x80079250u     /* word: the ordering table base (record 0x8007924C + 4) */

/* True where the original's `add` / `addi` would raise an overflow exception (the recompiler would wrap). */
static int add_overflows(uint32_t a, uint32_t b)
{
    int64_t s = (int64_t)(int32_t)a + (int64_t)(int32_t)b;
    return s > 2147483647LL || s < -2147483648LL;
}

/* EXE 0x80048D48 SpriteQuadBuild(desc, sub, points, colour, ot): a textured quad (GPU code 0x2C opaque, 0x2E blended, 10 words)
 * added to the ordering table slot `ot` (the stack word at sp+16) of [0x80079250]: the slot's head (+0xA4) becomes the packet
 * (24 bits), the tag of the packet (0x09 << 24) carries the old head. The colour word's top byte is the mode (0: nothing is
 * built, v0 = 0): 128 opaque, above 128 blended with the tpage's blend bits and (mode - 129) << 5, below 128 two packets (an
 * extra one before: colour mode^2 / 128, clut + 0x40, tpage + 0x20; the main one with the colour scaled by mode / 128). The
 * texture rectangle is the descriptor's bytes +24 (u0 v0 u1 v1), or inside it the `sub` rectangle (x y w h words). The primitive
 * count and the write pointer (words 0x80068B00 / 0x80068AFC) advance. v0 = 0. Declines (nothing written): every `add` /
 * `addi` of the original that would overflow (the table slot address, the counter, the pointer, the clut / tpage words). */
int mmr_sprite_quad_build(const MmrGuest* g, uint32_t desc, uint32_t sub, uint32_t points, uint32_t colour, uint32_t ot,
                          uint32_t* v0)
{
    uint32_t t1 = g->read_word(colour), a3 = t1 >> 24, t5, code, t3, t7, t2, t4, t6, t8, t9, at, p[4];
    uint32_t cnt, ptr, base, slot, head, tag, s0, s1, e1, e2, e3, bv, gv, rv, packet, tail, w;
    int blended;
    if (a3 == 0u) {
        *v0 = 0u;
        return 1;
    }
    t1 = ((t1 << 8) >> 9) & 0x007F7F7Fu;
    if (a3 == 128u) {
        code = 0x2C000000u;
        t5 = 0u;
    } else if ((int32_t)a3 < 128) {
        code = 0x2E000000u;
        t5 = 0x20u;
    } else {
        code = 0x2E000000u;
        t5 = (a3 - 129u) << 5;
    }
    t1 |= code;
    t3 = g->read_word(desc + 20u);
    t7 = g->read_word(desc + 24u);
    at = (t3 >> 16) & 0xFF9Fu;
    t5 = (t5 | at) << 16;
    t3 <<= 16;
    t2 = t7 & 0xFFu;
    t4 = t7 & 0xFF00u;
    if (sub == 0u) {
        t6 = t7 >> 16;
        t8 = t6 & 0xFF00u;
        t6 &= 0xFFu;
    } else {
        uint32_t wv = g->read_word(sub), hv = g->read_word(sub + 4u);
        t2 += wv & 0xFFu;
        t4 += (wv >> 8) & 0xFF00u;
        t6 = (t2 + (hv & 0xFFu) - 1u) & 0xFFu;
        t8 = (t4 + ((hv >> 8) & 0xFF00u) - 1u) & 0xFF00u;
    }
    t3 |= t2;
    t3 |= t4;
    t5 |= t6;
    t5 |= t4;
    t7 = t2 | t8;
    t9 = t6 | t8;
    p[0] = g->read_word(points);
    p[1] = g->read_word(points + 4u);
    p[2] = g->read_word(points + 8u);
    p[3] = g->read_word(points + 12u);
    cnt = g->read_word(MMR_PRIM_COUNT);
    ptr = g->read_word(MMR_PRIM_PTR);
    base = g->read_word(MMR_OT_BASE_PTR);
    at = ot << 2;
    if (add_overflows(base, at))
        return 0;
    slot = base + at;
    blended = (int32_t)(a3 - 128u) < 0;                /* mode below 128: two packets */
    if (add_overflows(cnt, 1u) || (blended && add_overflows(cnt + 1u, 1u)))
        return 0;
    if (blended && (add_overflows(ptr, 40u) || add_overflows(ptr + 40u, 40u) || add_overflows(t5, 0x00200000u) ||
                    add_overflows(0x00400000u, t3)))
        return 0;
    if (!blended && add_overflows(ptr, 40u))
        return 0;
    head = g->read_word(slot + 164u);
    g->write_word(slot + 164u, (ptr << 8) >> 8);
    tag = ((head << 8) >> 8) | 0x09000000u;
    cnt += 1u;
    packet = ptr;
    if (blended) {
        cnt += 1u;
        packet = ptr + 40u;
        s0 = (a3 * a3) >> 7;
        bv = (t1 >> 16) & 0xFFu;
        gv = (t1 >> 8) & 0xFFu;
        rv = t1 & 0xFFu;
        s1 = ((((s0 | 0x2E00u) << 8) | s0) << 8) | s0;
        e1 = (bv * a3) >> 7;
        e2 = (gv * a3) >> 7;
        e3 = (rv * a3) >> 7;
        g->write_word(packet - 32u, p[0]);
        g->write_word(packet - 24u, p[1]);
        g->write_word(packet - 16u, p[2]);
        g->write_word(packet - 12u, t7);
        g->write_word(packet - 8u, p[3]);
        g->write_word(packet - 4u, t9);
        g->write_word(packet - 20u, t5 + 0x00200000u);
        g->write_word(packet - 28u, 0x00400000u + t3);
        g->write_word(packet - 40u, ((packet << 8) >> 8) | 0x09000000u);
        g->write_word(packet - 36u, s1);
        t1 = ((((e1 | 0x2E00u) << 8) | e2) << 8) | e3;
    }
    tail = packet;
    w = tail;
    g->write_word(w, tag);
    g->write_word(w + 4u, t1);
    g->write_word(w + 8u, p[0]);
    g->write_word(w + 12u, t3);
    g->write_word(w + 16u, p[1]);
    g->write_word(w + 20u, t5);
    g->write_word(w + 24u, p[2]);
    g->write_word(w + 28u, t7);
    g->write_word(w + 32u, p[3]);
    g->write_word(w + 36u, t9);
    g->write_word(MMR_PRIM_COUNT, cnt);
    g->write_word(MMR_PRIM_PTR, w + 40u);
    *v0 = 0u;
    return 1;
}

/* ---- Batch 12: the GTE matrix product and setters, tweens, animation tracks, model show / hide, a path walker, effect anchors,
 * a floor cell lookup, the HUD fade -------------------------------------------------------------------------------------------
 * The GTE functions issue the same instructions as the original through MmrGuest.gte_* (see batch 11): `ctc2` of the aliased
 * control words (4, 12, 20, 26, 27, 29, 30, 31) and `mtc2` of the aliased data words (1, 3, 5, 7..19, 23, 28..31) are what the
 * runtime's helpers do, the others are plain stores. Every path that issues a GTE instruction declines while PGXP is on.
 * Stack frames (saved ra / s registers, locals) are not reproduced; the stack arguments are explicit. */

#define MMR_MVMVA_ROT 0x004A6012u        /* sf 1, mx 1 (light matrix), v 0 (V0), cv 3 (none), lm 0: M * V0 >> 12 */
#define MMR_GTE_OFFSET_SAVE 0x8001ABCCu  /* the two halves GteSetProjection keeps (x, y), inside the EXE's text image */
#define MMR_HUD_FADE_TWEEN  0x800C1158u

/* EXE 0x8001A8E0 GteSetMatrix(m): ctrl 0..7 (rotation RT: four words and the half at +16 sign-extended, then TR) from the eight
 * loads t0..t7 of the guest matrix (words +0..+12, half +16, words +20..+28). Does not write v0. Declines while PGXP is on. */
int mmr_gte_set_matrix(const MmrGuest* g, uint32_t m)
{
    uint32_t w[8], k;
    if (!gte_usable(g))
        return 0;
    for (k = 0u; k < 4u; ++k)
        w[k] = g->read_word(m + 4u * k);
    w[4] = sext16(g->read_half(m + 16u));
    for (k = 5u; k < 8u; ++k)
        w[k] = g->read_word(m + 4u * k);
    for (k = 0u; k < 8u; ++k)
        g->gte_ctc2(k, w[k]);
    return 1;
}

/* EXE 0x8001AC00 GteSetProjection(x, y, h): ctrl 26 (H) = h (sign-extended by the helper), then it falls into the code of
 * GteSetScreenOffset (0x8001AC04): the halves x, y are kept at 0x8001ABCC / 0x8001ABCE (a data store into the EXE's text image,
 * as the original does), ctrl 24 / 25 (OFX / OFY) = x << 16, y << 16. Does not write v0. Declines while PGXP is on. */
int mmr_gte_set_projection(const MmrGuest* g, uint32_t x, uint32_t y, uint32_t h)
{
    if (!gte_usable(g))
        return 0;
    g->gte_ctc2(26u, h);
    g->write_half(MMR_GTE_OFFSET_SAVE, (uint16_t)x);
    g->write_half(MMR_GTE_OFFSET_SAVE + 2u, (uint16_t)y);
    g->gte_ctc2(24u, x << 16);
    g->gte_ctc2(25u, y << 16);
    return 1;
}

/* The body of 0x8001AA6C MatrixMul(out, a, b) with the eight words of b given (rotation words 0..3, the sign-extended ninth
 * half, translation words): b goes to the light matrix ($8..$12) and BK ($13..$15); each column of a (V0 = (a[0][j], a[1][j],
 * a[2][j]) as the three mtc2 pairs) goes through MVMVA (rotation part, sf 1); the nine halves are stored; then the translation of
 * a (words +20..+28, read after those stores) goes through the MatrixApply tail 0x8001A7F4 (BK = b's translation). v0 = out + 20. */
static int matrix_mul_run(const MmrGuest* g, uint32_t out, uint32_t a, const uint32_t bw[8], uint32_t* v0)
{
    uint32_t w0, w1, w2, w3, h8, t1, t2, k;
    uint32_t c0[3], c1[3], c2[3], x[3], r[3];
    if (!gte_usable(g))
        return 0;
    for (k = 0u; k < 8u; ++k)
        g->gte_ctc2(8u + k, bw[k]);
    w0 = g->read_word(a);
    w1 = g->read_word(a + 4u);
    w2 = g->read_word(a + 8u);
    w3 = g->read_word(a + 12u);
    h8 = sext16(g->read_half(a + 16u));
    t1 = ((w1 >> 16) << 16) | (w0 & 0xFFFFu);          /* V0 = (a0, a3, a6) */
    t2 = w3 & 0xFFFFu;
    g->gte_mtc2(0u, t1);
    g->gte_mtc2(1u, t2);
    g->gte_cop2(MMR_MVMVA_ROT);
    t1 = (w2 << 16) | (w0 >> 16);                      /* V0 = (a1, a4, a7) */
    t2 = w3 >> 16;
    g->gte_mtc2(0u, t1);
    g->gte_mtc2(1u, t2);
    for (k = 0u; k < 3u; ++k)
        c0[k] = g->gte_mfc2(25u + k);
    g->gte_cop2(MMR_MVMVA_ROT);
    t1 = ((w2 >> 16) << 16) | (w1 & 0xFFFFu);          /* V0 = (a2, a5, a8) */
    t2 = h8 & 0xFFFFu;
    g->gte_mtc2(0u, t1);
    g->gte_mtc2(1u, t2);
    for (k = 0u; k < 3u; ++k)
        c1[k] = g->gte_mfc2(25u + k);
    g->gte_cop2(MMR_MVMVA_ROT);
    g->write_half(out, (uint16_t)c0[0]);
    g->write_half(out + 2u, (uint16_t)c1[0]);
    g->write_half(out + 12u, (uint16_t)c0[2]);
    g->write_half(out + 14u, (uint16_t)c1[2]);
    for (k = 0u; k < 3u; ++k)
        c2[k] = g->gte_mfc2(25u + k);
    g->write_half(out + 8u, (uint16_t)c1[1]);
    g->write_half(out + 10u, (uint16_t)c2[1]);
    g->write_half(out + 4u, (uint16_t)c2[0]);
    g->write_half(out + 6u, (uint16_t)c0[1]);
    g->write_half(out + 16u, (uint16_t)c2[2]);
    vec_words(g, a + 20u, x);
    matrix_apply_vec(g, x, r);
    g->write_word(out + 20u, r[0]);
    g->write_word(out + 24u, r[1]);
    g->write_word(out + 28u, r[2]);
    *v0 = out + 20u;
    return 1;
}

/* EXE 0x8001AA6C MatrixMul(out, a, b): out rotation = b x a, out translation = b rotation x a translation + b translation
 * (three 32-bit words at +20..+28 through the MatrixApply tail). v0 = out + 20. Declines while PGXP is on. */
int mmr_matrix_mul(const MmrGuest* g, uint32_t out, uint32_t a, uint32_t b, uint32_t* v0)
{
    uint32_t bw[8], k;
    if (!gte_usable(g))
        return 0;
    for (k = 0u; k < 4u; ++k)
        bw[k] = g->read_word(b + 4u * k);
    bw[4] = sext16(g->read_half(b + 16u));
    for (k = 5u; k < 8u; ++k)
        bw[k] = g->read_word(b + 4u * k);
    return matrix_mul_run(g, out, a, bw, v0);
}

/* EXE 0x8001A9A0 MatrixScaleByVec(out, m, vec): MatrixMul(out, m, b) with b = the diagonal matrix of the three words at vec (low
 * halves), no translation (the original builds b in the dead stack words just below sp). v0 = out + 20. Declines while PGXP is on. */
int mmr_matrix_scale_by_vec(const MmrGuest* g, uint32_t out, uint32_t m, uint32_t vec, uint32_t* v0)
{
    uint32_t bw[8], t1, t2, t3;
    if (!gte_usable(g))
        return 0;
    t1 = g->read_word(vec);
    t2 = g->read_word(vec + 4u);
    t3 = g->read_word(vec + 8u);
    bw[0] = t1 & 0xFFFFu;
    bw[1] = 0u;
    bw[2] = t2 & 0xFFFFu;
    bw[3] = 0u;
    bw[4] = sext16(t3);
    bw[5] = bw[6] = bw[7] = 0u;
    return matrix_mul_run(g, out, m, bw, v0);
}

/* EXE 0x8003AB60 Tween32Set(t, value): byte +0x14 = 0, the word +0x14 read back, words +0xC / +8 / +0x10 = value, +4 / +0 = 0,
 * then word +0x14 = (word read) & 0xFFFF00FF (the curve byte cleared). Returns that word. */
uint32_t mmr_tween32_set(const MmrGuest* g, uint32_t t, uint32_t value)
{
    uint32_t w;
    g->write_byte(t + 0x14u, 0u);
    w = g->read_word(t + 0x14u);
    g->write_word(t + 0xCu, value);
    g->write_word(t + 8u, value);
    g->write_word(t + 0x10u, value);
    g->write_word(t + 4u, 0u);
    g->write_word(t, 0u);
    w = (w & 0xFFFFF0FFu) & 0xFFFF0FFFu;
    g->write_word(t + 0x14u, w);
    return w;
}

/* EXE 0x8003AB98 Tween32Start(t, from, to, duration, curve, a, b): the last three are the low bytes of the stack words at sp+16 /
 * +20 / +24. Words +8 / +0xC = from, +0x10 = to; word +0x14 = (word read first) with bits 8..11 = curve & 15; curve 1..2: bits
 * 12..15 = a & 15 and byte +0x14 = 0; curve 5: bits 12..15 cleared and byte +0x14 = 0; any other curve (0, 3, 4, 6 and up): bits
 * 12..15 = a & 15 (the word read again) and byte +0x14 = b. Then word +4 = duration and word +0 = ClockNow(1), which is v0. */
uint32_t mmr_tween32_start(const MmrGuest* g, uint32_t t, uint32_t from, uint32_t to, uint32_t duration, uint32_t curve,
                           uint32_t a, uint32_t b)
{
    uint32_t w0, w, now;
    curve &= 0xFFu;
    a &= 0xFFu;
    b &= 0xFFu;
    w0 = g->read_word(t + 0x14u);
    g->write_word(t + 8u, from);
    g->write_word(t + 0xCu, from);
    g->write_word(t + 0x10u, to);
    w = (w0 & 0xFFFFF0FFu) | ((curve & 0xFu) << 8);
    g->write_word(t + 0x14u, w);
    if (curve >= 1u && curve < 3u) {
        g->write_word(t + 0x14u, (w & 0xFFFF0FFFu) | ((a & 0xFu) << 12));
        g->write_byte(t + 0x14u, 0u);
    } else if (curve == 5u) {
        g->write_word(t + 0x14u, w & 0xFFFF0FFFu);
        g->write_byte(t + 0x14u, 0u);
    } else {
        g->write_word(t + 0x14u, (g->read_word(t + 0x14u) & 0xFFFF0FFFu) | ((a & 0xFu) << 12));
        g->write_byte(t + 0x14u, (uint8_t)b);
    }
    g->write_word(t + 4u, duration);
    (void)mmr_clock_now(g, 1u, &now);
    g->write_word(t, now);
    return now;
}

/* EXE 0x8003A92C Vec16TweenStart(t, from, to, duration, mode, curve, b): the last three are the low bytes of the stack words at
 * sp+16 / +20 / +24. The three halves at from go to +0xE/+8, +0x10/+0xA, +0x12/+0xC (each load after the previous stores), the
 * three at to to +0x14 / +0x16 / +0x18; the word +0x18 (read back) gets bits 24..27 = mode & 15; mode 1..2: bits 28..31 = curve and
 * byte +0x1A = 0; mode 5: bits 28..31 cleared and byte +0x1A = 0; any other mode (0, 3, 4, 6 and up): bits 28..31 = curve (word
 * read again) and byte +0x1A = b. Then word +4 = duration and word +0 = ClockNow(1), which is v0. */
uint32_t mmr_vec16_tween_start(const MmrGuest* g, uint32_t t, uint32_t from, uint32_t to, uint32_t duration, uint32_t mode,
                               uint32_t curve, uint32_t b)
{
    uint32_t v, w, now, k;
    mode &= 0xFFu;
    curve &= 0xFFu;
    b &= 0xFFu;
    for (k = 0u; k < 3u; ++k) {
        v = g->read_half(from + 2u * k);
        g->write_half(t + 0xEu + 2u * k, (uint16_t)v);
        g->write_half(t + 8u + 2u * k, (uint16_t)v);
    }
    for (k = 0u; k < 3u; ++k)
        g->write_half(t + 0x14u + 2u * k, g->read_half(to + 2u * k));
    w = (g->read_word(t + 0x18u) & 0xF0FFFFFFu) | ((mode & 0xFu) << 24);
    g->write_word(t + 0x18u, w);
    if (mode >= 1u && mode < 3u) {
        g->write_word(t + 0x18u, (w & 0x0FFFFFFFu) | (curve << 28));
        g->write_byte(t + 0x1Au, 0u);
    } else if (mode == 5u) {
        g->write_word(t + 0x18u, w & 0x0FFFFFFFu);
        g->write_byte(t + 0x1Au, 0u);
    } else {
        g->write_word(t + 0x18u, (g->read_word(t + 0x18u) & 0x0FFFFFFFu) | (curve << 28));
        g->write_byte(t + 0x1Au, (uint8_t)b);
    }
    g->write_word(t + 4u, duration);
    (void)mmr_clock_now(g, 1u, &now);
    g->write_word(t, now);
    return now;
}

/* EXE 0x80026910 InstanceSetScale(inst, x, y, z): words +0x2C / +0x30 / +0x34 = x, y, z; then bit 0 of the u16 at [inst+4] +0x52
 * is cleared (the pointer read before the stores, the half after). Returns inst. */
uint32_t mmr_instance_set_scale(const MmrGuest* g, uint32_t inst, uint32_t x, uint32_t y, uint32_t z)
{
    uint32_t node = g->read_word(inst + 4u);
    g->write_word(inst + 0x2Cu, x);
    g->write_word(inst + 0x30u, y);
    g->write_word(inst + 0x34u, z);
    g->write_half(node + 0x52u, (uint16_t)(g->read_half(node + 0x52u) & 0xFFFEu));
    return inst;
}

/* EXE 0x80025288 AnimSetFps(inst, fps): bits 18..24 of the word +0x38 = fps & 0x7F. Returns the new word. */
uint32_t mmr_anim_set_fps(const MmrGuest* g, uint32_t inst, uint32_t fps)
{
    uint32_t w = (g->read_word(inst + 0x38u) & 0xFE03FFFFu) | ((fps & 0x7Fu) << 18);
    g->write_word(inst + 0x38u, w);
    return w;
}

/* The flags halfword (+8 of the 12-byte records at [model+4]) of track `index` of the animator. */
static uint32_t anim_track_flags(const MmrGuest* g, uint32_t model, uint32_t index)
{
    return g->read_half(g->read_word(model + 4u) + index * 12u + 8u);
}

/* EXE 0x800250EC AnimSetTrack(inst, track, force): 0 when the animation set (word +8, flags word +0x208) lacks bit 1, when
 * (u16) track is not below the u16 count at +0x50, or when the current track (u16 +0x48 + u16 +0x4A) has flag bit 5 and the low
 * byte of force is 0. Else u16 +0x4A = track, u16 +0x4E = 0, s16 +0x52 = the signed byte +10 of the new track record, words
 * +0x54 and +0x58 = ClockNow(1); returns 1. */
uint32_t mmr_anim_set_track(const MmrGuest* g, uint32_t inst, uint32_t track, uint32_t force)
{
    uint32_t model = g->read_word(inst + 8u);
    uint32_t cur, idx, b, now;
    if ((g->read_word(model + 0x208u) & 2u) == 0u)
        return 0u;
    if (!((track & 0xFFFFu) < g->read_half(inst + 0x50u)))
        return 0u;
    cur = g->read_half(inst + 0x48u) + g->read_half(inst + 0x4Au);
    if ((anim_track_flags(g, model, cur) & 0x20u) != 0u && (force & 0xFFu) == 0u)
        return 0u;
    g->write_half(inst + 0x4Au, (uint16_t)track);
    idx = g->read_half(inst + 0x48u) + (track & 0xFFFFu);
    model = g->read_word(inst + 8u);
    b = g->read_byte(g->read_word(model + 4u) + idx * 12u + 10u);
    g->write_half(inst + 0x4Eu, 0u);
    g->write_half(inst + 0x52u, (uint16_t)sext8(b));
    (void)mmr_clock_now(g, 1u, &now);
    g->write_word(inst + 0x54u, now);
    g->write_word(inst + 0x58u, now);
    return 1u;
}

/* EXE 0x80024D38 AnimTrackNext(inst): 0 when the animation set lacks bit 1 of its flags word (+0x208) or the current track has flag
 * bit 5. Else u16 +0x4A += 1; when that is not below the track count (u16 +0x50) the next animation starts: +0x40 <- +0x44,
 * +0x3C <- old +0x40, u16 +0x4C <- 0 and +0x4A <- old +0x4C, u16 +0x48 = the first track of animation +0x3C (u16 at table[4 * +0x3C]),
 * s16 +0x50 = signed byte +2 of that table entry. Then s16 +0x52 = the signed byte +10 of the current track record, u16 +0x4E = 0,
 * words +0x54 and +0x58 = ClockNow(1); returns 1. */
uint32_t mmr_anim_track_next(const MmrGuest* g, uint32_t inst)
{
    uint32_t model, v0, v1, a0, a1, now;
    model = g->read_word(inst + 8u);
    if ((g->read_word(model + 0x208u) & 2u) == 0u)
        return 0u;
    v1 = g->read_half(inst + 0x48u);
    a1 = g->read_half(inst + 0x4Au);
    v1 += a1;
    if ((anim_track_flags(g, model, v1) & 0x20u) != 0u)
        return 0u;
    v1 = g->read_half(inst + 0x50u);
    v0 = a1 + 1u;
    g->write_half(inst + 0x4Au, (uint16_t)v0);
    if (!((v0 & 0xFFFFu) < v1)) {
        v1 = g->read_word(inst + 0x44u);
        v0 = g->read_word(inst + 0x40u);
        a0 = g->read_half(inst + 0x4Cu);
        g->write_word(inst + 0x40u, v1);
        v1 = g->read_word(inst + 8u);
        g->write_half(inst + 0x4Cu, 0u);
        g->write_word(inst + 0x3Cu, v0);
        g->write_half(inst + 0x4Au, (uint16_t)a0);
        v1 = g->read_word(v1);
        v0 = g->read_half((v0 << 2) + v1);
        v1 = g->read_word(inst + 8u);
        a0 &= 0xFFFFu;
        g->write_half(inst + 0x48u, (uint16_t)v0);
        v0 = g->read_word(inst + 0x3Cu);
        v1 = g->read_word(v1);
        v0 = sext8(g->read_byte((v0 << 2) + v1 + 2u));
        v1 = g->read_half(inst + 0x48u) + a0;
        g->write_half(inst + 0x50u, (uint16_t)v0);
        a0 = g->read_word(inst + 8u);
    } else {
        v1 = g->read_half(inst + 0x48u) + g->read_half(inst + 0x4Au);
        a0 = g->read_word(inst + 8u);
    }
    v0 = sext8(g->read_byte(g->read_word(a0 + 4u) + v1 * 12u + 10u));
    g->write_half(inst + 0x52u, (uint16_t)v0);
    g->write_half(inst + 0x4Eu, 0u);
    (void)mmr_clock_now(g, 1u, &now);
    g->write_word(inst + 0x54u, now);
    g->write_word(inst + 0x58u, now);
    return 1u;
}

/* EXE 0x800230F4 CameraPresetSetScreenOffset(preset, blend, xy): record = 0x800700B0 + 36 * preset; when s16 [record+0x20] differs
 * from s16 xy[0], the word 0x8006FFC8 = blend and [record+0x20] = xy[0]; the same for [record+0x22] / xy[1] with the word
 * 0x8006FFE4. v0 is the original's scratch: the signed xy[1] when equal, the unsigned one when it was stored. */
uint32_t mmr_camera_preset_set_screen_offset(const MmrGuest* g, uint32_t preset, uint32_t blend, uint32_t xy)
{
    uint32_t rec = 0x800700B0u + 36u * preset;
    uint32_t v0;
    if (sext16(g->read_half(rec + 0x20u)) != sext16(g->read_half(xy))) {
        g->write_word(0x8006FFC8u, blend);
        g->write_half(rec + 0x20u, g->read_half(xy));
    }
    v0 = sext16(g->read_half(xy + 2u));
    if (sext16(g->read_half(rec + 0x22u)) != v0) {
        g->write_word(0x8006FFE4u, blend);
        v0 = g->read_half(xy + 2u);
        g->write_half(rec + 0x22u, (uint16_t)v0);
    }
    return v0;
}

#define MMR_SHADING_CAP 1024u            /* nodes one call walks before it declines (the original never ends on a cyclic list) */

/* EXE 0x80039568 RacerSetShading(racer, shade): byte +0x6D = shade on every node of the list [[[racer+0x2E4]+4]+8] linked by
 * the word +0xC (read after each store). v0 = 0. Declines (the stores undone) when the list has MMR_SHADING_CAP nodes without an
 * end: a cycle, on which the original never returns. */
int mmr_racer_set_shading(const MmrGuest* g, uint32_t racer, uint32_t shade)
{
    uint32_t node, n = 0u, i;
    uint32_t at[MMR_SHADING_CAP];
    uint8_t old[MMR_SHADING_CAP];
    node = g->read_word(g->read_word(g->read_word(racer + 0x2E4u) + 4u) + 8u);
    while (node != 0u) {
        if (n == MMR_SHADING_CAP) {
            for (i = n; i > 0u; --i)
                g->write_byte(at[i - 1u], old[i - 1u]);
            return 0;
        }
        at[n] = node + 0x6Du;
        old[n] = g->read_byte(at[n]);
        ++n;
        g->write_byte(node + 0x6Du, (uint8_t)shade);
        node = g->read_word(node + 0xCu);
    }
    return 1;
}

/* EXE 0x80038D50 RacerShowModel(racer): a null racer returns with v0 untouched (returns 0 here). Else the word +0x31C gets bit 6,
 * then the u16 +0x38 of the instance [racer+0x2E4] (read after that store) gets bit 4; v0 = that u16. Returns 1 with *v0 set. */
int mmr_racer_show_model(const MmrGuest* g, uint32_t racer, uint32_t* v0)
{
    uint32_t w, model, h;
    if (racer == 0u)
        return 0;
    w = g->read_word(racer + 0x31Cu);
    model = g->read_word(racer + 0x2E4u);
    g->write_word(racer + 0x31Cu, w | 0x40u);
    h = g->read_half(model + 0x38u) | 0x10u;
    g->write_half(model + 0x38u, (uint16_t)h);
    *v0 = h;
    return 1;
}

/* EXE 0x80038D80 RacerHideModel(racer): as RacerShowModel with bit 6 of +0x31C and bit 4 of the u16 cleared. v0 = that u16. */
int mmr_racer_hide_model(const MmrGuest* g, uint32_t racer, uint32_t* v0)
{
    uint32_t w, model, h;
    if (racer == 0u)
        return 0;
    w = g->read_word(racer + 0x31Cu);
    model = g->read_word(racer + 0x2E4u);
    g->write_word(racer + 0x31Cu, w & 0xFFFFFFBFu);
    h = g->read_half(model + 0x38u) & 0xFFEFu;
    g->write_half(model + 0x38u, (uint16_t)h);
    *v0 = h;
    return 1;
}

/* EXE 0x800280CC PathAdvance(state, delta, end mode, stride mode): state = {+0 position (20.12), +4 direction (1 = forward),
 * +8 previous position, +12 path data (s16 key count at +0, keys of 36 bytes from +0x24 and 68 bytes from +0x44)}. The position
 * moves by delta in the direction; past either end (index >= count - 1 or < 0): end mode 0 clamps (to 0, or to count * 4096 -
 * 4097), 1 wraps by (count - 1) * 4096, 2 and 3 bounce (and flip the direction word), anything else leaves the position. Then
 * +0 and +8 = the new position and the u16 tag of every key crossed going up (stride mode 0: +0x24 of 36-byte keys, 1: +0x44 of
 * 68-byte keys, else none) is kept (the last non-zero one); v0 = tag | 0x8000 when an end was passed. */
uint32_t mmr_path_advance(const MmrGuest* g, uint32_t state, uint32_t delta, uint32_t endmode, uint32_t stride)
{
    uint32_t a1 = delta, a2 = endmode, v0, v1, t0, t2, t1, t3 = 0u, t4 = 0u;
    v0 = sext16(g->read_half(g->read_word(state + 12u)));
    v1 = g->read_word(state + 4u);
    t0 = (v0 - 1u) << 12;
    if (v1 != 1u)
        a1 = g->read_word(state) - a1;
    else
        a1 = g->read_word(state) + a1;
    v0 = sext16(g->read_half(g->read_word(state + 12u)));
    v1 = (uint32_t)((int32_t)a1 >> 12);
    v0 -= 1u;
    if ((int32_t)v1 < (int32_t)v0) {
        if ((int32_t)v1 < 0)
            t3 = 0xFFFFFFFFu;
    } else {
        t3 = 1u;
    }
    if (t3 != 0u) {
        if (a2 == 1u) {                                   /* wrap */
            v0 = sext16(g->read_half(g->read_word(state + 12u)));
            v0 = (v0 - 1u) << 12;
            if (t3 == a2)
                a1 -= v0;
            else
                a1 += v0;
        } else if ((int32_t)a2 < 2) {
            if (a2 == 0u) {                               /* clamp */
                a1 = 0u;
                if (t3 == 1u) {
                    v0 = sext16(g->read_half(g->read_word(state + 12u)));
                    a1 = (v0 << 12) - 4097u;
                }
            }
        } else if ((int32_t)a2 < 4) {                     /* bounce */
            v0 = a1 - t0;
            if (t3 == 1u) {
                v0 += 1u;
                a1 = t0 - v0;
            } else {
                a1 = 0u - a1;
            }
            g->write_word(state + 4u, 0u - g->read_word(state + 4u));
        }
    }
    v0 = g->read_word(state + 8u);
    t0 = (uint32_t)((int32_t)a1 >> 12);
    v0 = (uint32_t)((int32_t)v0 >> 12);
    g->write_word(state, a1);
    if (v0 != t0) {
        v1 = v0 + 1u;
        t2 = t0;
        if (!((int32_t)t2 < (int32_t)v1)) {
            a2 = 0u;
            t1 = 68u * v1;
            t0 = 36u * v1;
            for (;;) {
                if (stride == 0u)
                    a2 = g->read_half(g->read_word(state + 12u) + t0 + 0x24u);
                else if (stride == 1u)
                    a2 = g->read_half(g->read_word(state + 12u) + t1 + 0x44u);
                if (a2 != 0u)
                    t4 = a2;
                t1 += 68u;
                v1 += 1u;
                t0 += 36u;
                if ((int32_t)t2 < (int32_t)v1)
                    break;
            }
        }
    }
    g->write_word(state + 8u, a1);
    if (t3 != 0u)
        t4 |= 0x8000u;
    return t4 & 0xFFFFu;
}

/* EXE 0x8002FF54 EffectFollowOwner(effect body, owner racer): a null owner returns with v0 untouched (returns 2). Else the anchor
 * is chosen by bits 4-6 of the u16 body+0xFA: 0x30 the previous position owner+0x190..+0x198, 0x20 the current one
 * +0x19C..+0x1A4, 0x40 / 0x50 the position of model part 1 / 2 when bit 2 of owner+0x31C is set (else the same as 0x20 / 0x30),
 * anything else (0, 0x10, 0x60, 0x70) the x32 position owner+0x184..+0x18C divided by 32 (towards zero). The three words go to
 * body+0x3C..+0x44 (all three read before the first store); v0 = the third. Returns 1 with *v0 set. Declines (0) when the part has
 * no node: the original then copies the three words its own stack frame happens to hold. */
int mmr_effect_follow_owner(const MmrGuest* g, uint32_t body, uint32_t owner, uint32_t* v0)
{
    uint32_t kind, p[3], node, k, src = 0u;
    if (owner == 0u)
        return 2;
    kind = g->read_half(body + 0xFAu) & 0x70u;
    if (kind == 0x30u) {
        src = 0x190u;
    } else if (kind == 0x20u) {
        src = 0x19Cu;
    } else if (kind == 0x40u || kind == 0x50u) {
        if (((g->read_word(owner + 0x31Cu) >> 2) & 1u) != 0u) {
            node = mmr_racer_part_node(g, owner, kind == 0x40u ? 1u : 2u);
            if (node == 0u)
                return 0;
            p[0] = g->read_word(node + 0x44u);
            p[1] = g->read_word(node + 0x48u);
            p[2] = g->read_word(node + 0x4Cu);
        } else {
            src = kind == 0x40u ? 0x19Cu : 0x190u;
        }
    }
    if (src != 0u) {
        for (k = 0u; k < 3u; ++k)
            p[k] = g->read_word(owner + src + 4u * k);
    } else if (kind != 0x40u && kind != 0x50u) {
        for (k = 0u; k < 3u; ++k) {
            uint32_t v = g->read_word(owner + 0x184u + 4u * k);
            if ((int32_t)v < 0)
                v += 31u;
            p[k] = (uint32_t)((int32_t)v >> 5);
        }
    }
    g->write_word(body + 0x3Cu, p[0]);
    g->write_word(body + 0x40u, p[1]);
    g->write_word(body + 0x44u, p[2]);
    *v0 = p[2];
    return 1;
}

/* EXE 0x800276AC FloorCellInBlock(block, point, sub): a null block returns 0. Else the point (s32 x 3) is turned by the matrix
 * at block+0x3C (MatrixApply, GTE) and moved by the block origin (words +0x50 / +0x54 / +0x58) and the offset halves (+0xBC / +0xBE
 * / +0xC0). A negative x or y returns 0. cell = (x / u16 +0xB0, y / u16 +0xB2); when sub is not 0, the byte at sub gets
 * (8 * (y mod cell height) / cell height) * 8 + (8 * (x mod width) / width) (0 when either index is 8 or more: never). Then 0 when
 * the cell is outside the u16 columns +0xB4 / rows +0xB6, else the pointer [block+0xB8] + 8 * (row * columns + column). Declines
 * (the GTE words restored) while PGXP is on, and when a division by zero (the cell width or height 0, with x and y not negative)
 * would run into the original's break. */
/* The body of FloorCellInBlock for a non-null block, GTE already checked and marked by the caller: 0 = the original's break
 * (a zero cell width or height), with the GTE words and memory as the caller must restore them (only `sub` can have been
 * written, never before the break), 1 = *v0 set. */
static int floor_cell_core(const MmrGuest* g, uint32_t block, uint32_t point, uint32_t sub, uint32_t* v0)
{
    uint32_t w[5], vx[3], r[3], x, y, cw, ch, cx, cy, t, sx, sy, cols, rows;
    matrix_words(g, block + 0x3Cu, w);
    vec_words(g, point, vx);
    matrix_apply_calc(g, w, vx, r);
    x = r[0] + (g->read_word(block + 0x50u) + sext16(g->read_half(block + 0xBCu)));
    y = r[1] + (g->read_word(block + 0x54u) + sext16(g->read_half(block + 0xBEu)));
    if ((int32_t)x < 0 || (int32_t)y < 0) {
        *v0 = 0u;
        return 1;
    }
    cw = g->read_half(block + 0xB0u);
    if (cw == 0u)
        return 0;
    cx = x / cw;
    ch = g->read_half(block + 0xB2u);
    if (ch == 0u)
        return 0;
    cy = y / ch;
    if (sub != 0u) {
        t = cx * cw;
        sx = (((x - t) << 3)) / cw;
        t = cy * ch;
        sy = (((y - t) << 3)) / ch;
        if ((int32_t)sx < 8 && (int32_t)sy < 8)
            g->write_byte(sub, (uint8_t)((sy << 3) + sx));
        else
            g->write_byte(sub, 0u);
    }
    cols = g->read_half(block + 0xB4u);
    if ((int32_t)cx < 0 || !((int32_t)cx < (int32_t)cols) || (int32_t)cy < 0) {
        *v0 = 0u;
        return 1;
    }
    rows = g->read_half(block + 0xB6u);
    if (!((int32_t)cy < (int32_t)rows)) {
        *v0 = 0u;
        return 1;
    }
    *v0 = g->read_word(block + 0xB8u) + (((cy * cols) + cx) << 3);
    return 1;
}

int mmr_floor_cell_in_block(const MmrGuest* g, uint32_t block, uint32_t point, uint32_t sub, uint32_t* v0)
{
    if (block == 0u) {
        *v0 = 0u;
        return 1;
    }
    if (!gte_usable(g))
        return 0;
    gte_mark(g);
    if (!floor_cell_core(g, block, point, sub, v0)) {
        gte_undo(g);
        return 0;
    }
    return 1;
}

/* GAME.BIN 0x8009ADA4 HudFadeSet(mode): the fade tween at 0x800C1158: 0 = TweenSet16(2048), 1 = TweenSet16(0), 2 = TweenStart16
 * 2048 -> 0 in 1000 (curve 0, a 0, b 1), 3 = TweenStart16 0 -> 2048 in 1000. v0 = the callee's. Declines any other mode (break). */
int mmr_hud_fade_set(const MmrGuest* g, uint32_t mode, uint32_t* v0)
{
    switch (mode) {
    case 0u:
        *v0 = mmr_tween_set16(g, MMR_HUD_FADE_TWEEN, 2048u);
        return 1;
    case 1u:
        *v0 = mmr_tween_set16(g, MMR_HUD_FADE_TWEEN, 0u);
        return 1;
    case 2u:
        *v0 = mmr_tween_start16(g, MMR_HUD_FADE_TWEEN, 2048u, 0u, 1000u, 0u, 0u, 1u);
        return 1;
    case 3u:
        *v0 = mmr_tween_start16(g, MMR_HUD_FADE_TWEEN, 0u, 2048u, 1000u, 0u, 0u, 1u);
        return 1;
    default:
        return 0;
    }
}

/* GAME.BIN 0x8009AF30 RacerTargetableUpdate(racer): now = ClockNow(1). Before the signed time word +0x28C: bit 20 of +0x31C is
 * cleared (stored first) and, when bit 20 of +0x2A0 is clear, bit 17 too; v0 = 1 when bit 20 of +0x2A0 is set, else the new word.
 * From then on: v0 = 0x100000 when bit 20 of +0x31C is already set, else bits 20 and 17 are set and v0 = the new word. */
uint32_t mmr_racer_targetable_update(const MmrGuest* g, uint32_t racer)
{
    uint32_t now, limit, flags, v;
    (void)mmr_clock_now(g, 1u, &now);
    limit = g->read_word(racer + 0x28Cu);
    if ((int32_t)now < (int32_t)limit) {
        flags = g->read_word(racer + 0x31Cu) & 0xFFEFFFFFu;
        v = (g->read_word(racer + 0x2A0u) >> 20) & 1u;
        g->write_word(racer + 0x31Cu, flags);
        if (v != 0u)
            return v;
        v = flags & 0xFFFDFFFFu;
        g->write_word(racer + 0x31Cu, v);
        return v;
    }
    flags = g->read_word(racer + 0x31Cu);
    if (((flags >> 20) & 1u) != 0u)
        return 0x00100000u;                         /* the delay slot of the branch, lui v0,0x0010, still runs */
    v = flags | 0x00100000u | 0x00020000u;
    g->write_word(racer + 0x31Cu, v);
    return v;
}

/* ---- Batch 13: the 3D sprite macros (Begin / Point / Triangle / TriangleAdd / End), a sprite packet, the camera matrix, the floor
 * search over blocks, the sway, clocks, and small setters / getters ---------------------------------------------------------------
 * The five Sprite3D functions are leaf macros of the hand-written code: they keep their state in the dead stack words just below the
 * caller's sp (sp - 16 .. sp - 1) and the projected points just below sp - 56, so each takes the caller's sp (`sp`). The original
 * End saves ten registers at sp - 56 .. sp - 17; those are dead stores and are not reproduced. A function that can run into the
 * original's overflow trap or break after it stored (or issued GTE work) undoes its stores from a log and restores the GTE words
 * (gte_mark / gte_undo) before it declines, so a decline always leaves memory and the GTE exactly as they were.
 * Registers the original clobbers besides v0 (t0..t9, a0..a3, at, v1) are not set: no call site reads one of them after the call
 * (checked on every jal to these entries), except the Sprite3DEnd packet word stored from t9 on a path that never sets it, which
 * is why End takes the caller's t9. */

#define MMR_RTPS_SF1   0x0180001u        /* RTPS, sf 1, lm 0 */
#define MMR_AVSZ3      0x0158002Du       /* AVSZ3 */
#define MMR_SPRITE_BIAS 0x80064C54u      /* three u16: the depth shift mask table of Sprite3D (add, mask, base) */
#ifndef MMR_B13_LOG_MAX
#define MMR_B13_LOG_MAX 33000u          /* batch 16: ModelLoadParts logs the stores of the primitive lists it prepares; batch 17: PolysTransform logs its packet stores (a call checks its room first); the tests build copies with smaller values */
#endif

typedef struct {
    uint32_t addr, old;
    uint8_t size;
} B13Store;
static B13Store g_b13_log[MMR_B13_LOG_MAX];
static uint32_t g_b13_log_n;

static void b13_log_reset(void)
{
    g_b13_log_n = 0u;
}

static void b13_st(const MmrGuest* g, uint32_t addr, uint32_t size, uint32_t v)
{
    if (g_b13_log_n < MMR_B13_LOG_MAX) {
        B13Store* e = &g_b13_log[g_b13_log_n++];
        e->addr = addr;
        e->size = (uint8_t)size;
        e->old = size == 4u ? g->read_word(addr) : size == 2u ? g->read_half(addr) : g->read_byte(addr);
    }
    if (size == 4u)
        g->write_word(addr, v);
    else if (size == 2u)
        g->write_half(addr, (uint16_t)v);
    else
        g->write_byte(addr, (uint8_t)v);
}

static void b15_log_word(uint32_t a, uint32_t v);
static const MmrGuest* g_b15_base;

static void b13_undo(const MmrGuest* g)
{
    if (g->write_word == b15_log_word)               /* a logging copy (batch 15 / 16): put the stores back through the real writers */
        g = g_b15_base;
    while (g_b13_log_n > 0u) {
        const B13Store* e = &g_b13_log[--g_b13_log_n];
        if (e->size == 4u)
            g->write_word(e->addr, e->old);
        else if (e->size == 2u)
            g->write_half(e->addr, (uint16_t)e->old);
        else
            g->write_byte(e->addr, (uint8_t)e->old);
    }
}

/* True where the original's `sub` would raise an overflow exception. */
static int sub_overflows(uint32_t a, uint32_t b)
{
    int64_t s = (int64_t)(int32_t)a - (int64_t)(int32_t)b;
    return s > 2147483647LL || s < -2147483648LL;
}

/* EXE 0x80038D44 RaceViewRacerSet(racer): word 0x800682EC = racer. v0 = 0x80070000. */
uint32_t mmr_race_view_racer_set(const MmrGuest* g, uint32_t racer)
{
    g->write_word(0x800682ECu, racer);
    return 0x80070000u;
}

/* EXE 0x80023668 CameraZoneSetCurrent(zone): word 0x800700A8 = zone. v0 = 0x80070000. */
uint32_t mmr_camera_zone_set_current(const MmrGuest* g, uint32_t zone)
{
    g->write_word(0x800700A8u, zone);
    return 0x80070000u;
}

/* EXE 0x80029428 CameraZoneGet(i): the table at [0x80065348] (8-byte records, count [0x8006534C], signed): the record i when
 * 0 <= i < count, else the table itself. Declines a null table (break). */
int mmr_camera_zone_get(const MmrGuest* g, uint32_t i, uint32_t* v0)
{
    uint32_t base = g->read_word(0x80065348u);
    if (base == 0u)
        return 0;
    if ((int32_t)i >= 0 && (int32_t)i < (int32_t)g->read_word(0x8006534Cu))
        base += i << 3;
    *v0 = base;
    return 1;
}

#define MMR_CLOCK_MASK 0x80069574u      /* word: bit n set = clock n is running */

/* EXE 0x8004A630 ClockIsRunning(clock): bit `clock` of the running mask. Declines a clock id of 4 or more (break). */
int mmr_clock_is_running(const MmrGuest* g, uint32_t clock, uint32_t* v0)
{
    if (clock >= 4u)
        return 0;
    *v0 = (g->read_word(MMR_CLOCK_MASK) & (1u << clock)) != 0u ? 1u : 0u;
    return 1;
}

/* EXE 0x8004A424 ClockStop(clock): clocks 1..3 only (0 and 4 or more return at once, v0 untouched). A clock that is not running
 * leaves v0 = 0. A running one: its accumulated time (word 0x80069554 + 4 clock) += now (word 0x80069584) - its start time (word
 * 0x80069564 + 4 clock), and its bit leaves the running mask; v0 = ~(1 << clock). Returns 1 when v0 is written, 0 when it is not. */
int mmr_clock_stop(const MmrGuest* g, uint32_t clock, uint32_t* v0)
{
    uint32_t acc, now, start, cur;
    if (clock >= 4u || clock == 0u)
        return 0;
    if ((g->read_word(MMR_CLOCK_MASK) & (1u << clock)) == 0u) {
        *v0 = 0u;
        return 1;
    }
    now = g->read_word(0x80069584u);
    start = g->read_word(0x80069564u + 4u * clock);
    acc = g->read_word(0x80069554u + 4u * clock);
    g->write_word(0x80069554u + 4u * clock, acc + (now - start));
    cur = g->read_word(MMR_CLOCK_MASK);
    *v0 = ~(1u << clock);
    g->write_word(MMR_CLOCK_MASK, cur & *v0);
    return 1;
}

/* EXE 0x8003A890 TweenStop(t): words +0 and +4 = 0. v0 untouched. */
void mmr_tween_stop(const MmrGuest* g, uint32_t t)
{
    g->write_word(t, 0u);
    g->write_word(t + 4u, 0u);
}

/* EXE 0x80026BDC NodeSetPosition(node, x, y, z): words +0x24 / +0x28 / +0x2C = x / y / z, bit 0 of the u16 +0x52 cleared (read
 * before the stores). v0 = node. */
uint32_t mmr_node_set_position(const MmrGuest* g, uint32_t node, uint32_t x, uint32_t y, uint32_t z)
{
    uint32_t flags = g->read_half(node + 0x52u);
    g->write_word(node + 0x24u, x);
    g->write_word(node + 0x28u, y);
    g->write_word(node + 0x2Cu, z);
    g->write_half(node + 0x52u, (uint16_t)(flags & 0xFFFEu));
    return node;
}

/* EXE 0x800269F4 InstanceSizeGet(inst): 140 * (u16 [[inst+12] + 2 * word [inst+0x14] + 0x214] + 1) + 128. */
uint32_t mmr_instance_size_get(const MmrGuest* g, uint32_t inst)
{
    uint32_t idx = g->read_word(inst + 0x14u);
    uint32_t base = g->read_word(inst + 0xCu);
    uint32_t n = g->read_half(base + (idx << 1) + 0x214u) + 1u;
    return n * 140u + 128u;
}

/* EXE 0x800283D8 PathStateInit(a, state, b): words state+8 = -1, +0xC = a, +0 = b, +4 = 1. v0 = 1. */
uint32_t mmr_path_state_init(const MmrGuest* g, uint32_t a, uint32_t state, uint32_t b)
{
    g->write_word(state + 8u, 0xFFFFFFFFu);
    g->write_word(state + 0xCu, a);
    g->write_word(state, b);
    g->write_word(state + 4u, 1u);
    return 1u;
}

/* GAME.BIN 0x8009A9A4 ScreenCoverSet(colour): byte 0x800BDD80 = 1; with a null colour pointer byte 0x800BDD81 = 0, else 1 and the four
 * bytes at `colour` (any alignment, read after those stores) go to the word 0x800BDD84. v0 = 0x800C0000. */
uint32_t mmr_screen_cover_set(const MmrGuest* g, uint32_t colour)
{
    g->write_byte(0x800BDD80u, 1u);
    if (colour == 0u) {
        g->write_byte(0x800BDD81u, 0u);
    } else {
        uint32_t w;
        g->write_byte(0x800BDD81u, 1u);
        w = (uint32_t)g->read_byte(colour) | ((uint32_t)g->read_byte(colour + 1u) << 8) | ((uint32_t)g->read_byte(colour + 2u) << 16) |
            ((uint32_t)g->read_byte(colour + 3u) << 24);
        g->write_word(0x800BDD84u, w);
    }
    return 0x800C0000u;
}

/* GAME.BIN 0x8009AFE4 OsdSpriteEntry(a, b): the 28-byte entry (9 a + b + 81) of the table at [0x800BDE60]; 0 for no table. */
uint32_t mmr_osd_sprite_entry(const MmrGuest* g, uint32_t a, uint32_t b)
{
    uint32_t table = g->read_word(0x800BDE60u), n;
    if (table == 0u)
        return 0u;
    n = a * 9u + (b + 81u);
    return table + n * 28u;
}

/* GAME.BIN 0x800B932C SpriteRectCopy(dst, src): dst+0x14 / +0x16 = u16 src+2 / src+0, dst+0x18 / +0x19 = bytes src+4 / src+5, dst+0x1A
 * = src+4 + src+7 - 1, dst+0x1B = src+5 + src+6 - 1 (bytes), each field loaded after the stores before it. v0 = the last sum
 * (before the byte cut). */
uint32_t mmr_sprite_rect_copy(const MmrGuest* g, uint32_t dst, uint32_t src)
{
    uint32_t v;
    g->write_half(dst + 20u, g->read_half(src + 2u));
    g->write_half(dst + 22u, g->read_half(src));
    g->write_byte(dst + 24u, g->read_byte(src + 4u));
    g->write_byte(dst + 25u, g->read_byte(src + 5u));
    v = g->read_byte(src + 4u);
    v = v + g->read_byte(src + 7u) - 1u;
    g->write_byte(dst + 26u, (uint8_t)v);
    v = g->read_byte(src + 5u);
    v = v + g->read_byte(src + 6u) - 1u;
    g->write_byte(dst + 27u, (uint8_t)v);
    return v;
}

#define MMR_CAMERA_DEFAULT_MATRIX 0x800702A0u
#define MMR_CAMERA_SCALE_VEC      0x80064C5Cu

/* EXE 0x80023628 CameraMatrixSet(m): the matrix m (default 0x800702A0 when 0) scaled by the vector at 0x80064C5C
 * (MatrixScaleByVec into a local at sp - 40, as the original does) goes to the GTE (GteSetMatrix). v0 = MatrixScaleByVec's =
 * sp - 20. Declines while PGXP is on. */
/* The body of CameraMatrixSet without its own gte_mark / gte_undo (batch 15: SpriteDraw3D calls it inside its own mark, and the
 * plugin keeps a single mark). The caller checked gte_usable. */
static int camera_matrix_set_run(const MmrGuest* g, uint32_t sp, uint32_t m, uint32_t* v0)
{
    uint32_t local = sp - 56u + 16u, r;
    if (m == 0u)
        m = MMR_CAMERA_DEFAULT_MATRIX;
    if (!mmr_matrix_scale_by_vec(g, local, m, MMR_CAMERA_SCALE_VEC, &r) || !mmr_gte_set_matrix(g, local))
        return 0;
    *v0 = r;
    return 1;
}

int mmr_camera_matrix_set(const MmrGuest* g, uint32_t sp, uint32_t m, uint32_t* v0)
{
    if (!gte_usable(g))
        return 0;
    gte_mark(g);
    if (!camera_matrix_set_run(g, sp, m, v0)) {
        gte_undo(g);
        return 0;
    }
    return 1;
}

#define MMR_FLOOR_BLOCKS 0x80065050u     /* word: the first block of the list (the link is the first word of a block) */
#define MMR_FLOOR_FIND_MAX 400u          /* blocks the C walks (six logged stores each, inside the log's size) before it gives up */

/* EXE 0x800278AC FloorFind(point, out, blockOut, sub): walks the list of floor blocks [0x80065050]. For every block with a non-zero
 * s16 +0xC2 the point is turned by its matrix (+0x3C, MatrixApply into a local at sp - 48) and moved by the block origin (+0x50 /
 * +0x54 / +0x58) plus the offset halves (+0xBC / +0xBE / +0xC0); the block is a candidate when z is not above 0, x and y are
 * not negative, x < u16 +0xB0 * u16 +0xB4 and y < u16 +0xB2 * u16 +0xB6 (the products as signed 32 bits), and z is above the
 * best z kept in `out`+8 (preset to 0xFD8F0000); the candidate's x, y, z go to `out` (a local at sp - 80 when null). The last
 * candidate is stored at blockOut (when not null) and FloorCellInBlock(block, point, sub) is v0 (0 with no candidate).
 * Declines (memory and GTE as they were) while PGXP is on and the list has a block, on the original's break in FloorCellInBlock,
 * and on a list with more than 400 blocks (or one that never ends). */
int mmr_floor_find(const MmrGuest* g, uint32_t sp, uint32_t point, uint32_t out, uint32_t block_out, uint32_t sub, uint32_t* v0)
{
    uint32_t frame = sp - 96u, s0, s1, s2 = 0u, tmp = sp - 96u + 48u, n = 0u, r;
    if (out == 0u)
        out = frame + 16u;
    s1 = out;
    if (s1 == 0u)
        s1 = frame + 32u;
    s0 = g->read_word(MMR_FLOOR_BLOCKS);
    if (s0 != 0u && !gte_usable(g))
        return 0;
    b13_log_reset();
    gte_mark(g);
    b13_st(g, s1 + 8u, 4u, 0xFD8F0000u);
    /* the temporaries the original keeps on the stack are written through the log too, so a decline leaves no trace */
    b13_st(g, tmp, 4u, g->read_word(tmp));
    b13_st(g, tmp + 4u, 4u, g->read_word(tmp + 4u));
    b13_st(g, tmp + 8u, 4u, g->read_word(tmp + 8u));
    while (s0 != 0u) {
        if (++n > MMR_FLOOR_FIND_MAX)
            goto fail;
        if ((int16_t)g->read_half(s0 + 0xC2u) != 0) {
            uint32_t a0, a1, a2, v, t0;
            (void)mmr_matrix_apply(g, tmp, point, s0 + 60u, &r);
            a0 = sext16(g->read_half(s0 + 0xBCu));
            a2 = g->read_word(tmp) + (g->read_word(s0 + 0x50u) + a0);
            b13_st(g, tmp, 4u, a2);
            a0 = sext16(g->read_half(s0 + 0xBEu));
            a1 = g->read_word(tmp + 4u) + (g->read_word(s0 + 0x54u) + a0);
            b13_st(g, tmp + 4u, 4u, a1);
            a0 = sext16(g->read_half(s0 + 0xC0u));
            a0 = g->read_word(tmp + 8u) + (g->read_word(s0 + 0x58u) + a0);
            b13_st(g, tmp + 8u, 4u, a0);
            if (!(0 < (int32_t)a0) && (int32_t)a2 >= 0 && (int32_t)a1 >= 0) {
                t0 = (uint32_t)g->read_half(s0 + 0xB0u) * (uint32_t)g->read_half(s0 + 0xB4u);
                if ((int32_t)a2 < (int32_t)t0) {
                    t0 = (uint32_t)g->read_half(s0 + 0xB2u) * (uint32_t)g->read_half(s0 + 0xB6u);
                    if ((int32_t)a1 < (int32_t)t0) {
                        v = g->read_word(s1 + 8u);
                        if ((int32_t)v < (int32_t)a0) {
                            uint32_t t1, t2, t3;
                            s2 = s0;
                            t1 = g->read_word(tmp);
                            t2 = g->read_word(tmp + 4u);
                            t3 = g->read_word(tmp + 8u);
                            b13_st(g, s1, 4u, t1);
                            b13_st(g, s1 + 4u, 4u, t2);
                            b13_st(g, s1 + 8u, 4u, t3);
                        }
                    }
                }
            }
        }
        s0 = g->read_word(s0);
    }
    if (block_out != 0u)
        b13_st(g, block_out, 4u, s2);
    if (s2 != 0u) {
        if (!floor_cell_core(g, s2, point, sub, &r))
            goto fail;
        *v0 = r;
    } else {
        *v0 = 0u;
    }
    return 1;
fail:
    b13_undo(g);
    gte_undo(g);
    return 0;
}

#define MMR_SWAY_STATE 0x80064F80u       /* the sway block: +0 started flag, +4 / +0x14 phases, +8 / +0x18 steps, +0xC / +0x1C rates */

/* One division of SwayApply: the original `div` with its two breaks (zero divisor, INT_MIN / -1). */
static int sway_div(uint32_t a, uint32_t b, uint32_t* q)
{
    if (b == 0u || ((int32_t)b == -1 && a == 0x80000000u))
        return 0;
    *q = (uint32_t)((int32_t)a / (int32_t)b);
    return 1;
}

/* EXE 0x80023990 SwayApply(state, out): `state` holds two phase words (+0, +4) and an accumulator (+8). The first call (word
 * 0x80064F80 is 0) sets it to 1 and adds the steps 0x80064F8C / 0x80064F9C to the phases 0x80064F84 / 0x80064F94. Then each
 * phase word p of the state is divided by 0x80064F90 / 0x80064FA0, added to 0x80064F84 / 0x80064F94 and looked up in the sine
 * table (4096 per turn): FixMul(sin(x), [0x80064F88]) FixMul-ed with FixMul(sin(y), [0x80064F98]), then with [0x80064FA4]; the result is
 * added to the word state+8. With a non-null `out`: s16 out+2 = -cos(x) / 32 and s16 out+0 = cos(y) / 32 (both rounded towards
 * zero), s16 out+4 = 0; v0 = the last one. Without `out` v0 = the accumulated result. Declines (every store undone) a zero
 * divisor, INT_MIN / -1 and a first FixMul argument of 6021 (gravity mod). */
int mmr_sway_apply(const MmrGuest* g, uint32_t state, uint32_t out, uint32_t* v0)
{
    uint32_t v1, d, q, a0, a1, s0, r2, r3, r4, x, y;
    b13_log_reset();
    if (g->read_word(MMR_SWAY_STATE) == 0u) {
        uint32_t p0, step0, p1, step1;
        b13_st(g, MMR_SWAY_STATE, 4u, 1u);
        p0 = g->read_word(MMR_SWAY_STATE + 4u);
        step0 = g->read_word(MMR_SWAY_STATE + 0xCu);
        p1 = g->read_word(MMR_SWAY_STATE + 0x14u);
        step1 = g->read_word(MMR_SWAY_STATE + 0x1Cu);
        b13_st(g, MMR_SWAY_STATE + 4u, 4u, p0 + step0);
        b13_st(g, MMR_SWAY_STATE + 0x14u, 4u, p1 + step1);
    }
    v1 = g->read_word(state);
    d = g->read_word(MMR_SWAY_STATE + 0x10u);
    if (!sway_div(v1, d, &q))
        goto fail;
    a1 = g->read_word(MMR_SWAY_STATE + 8u);
    x = g->read_word(MMR_SWAY_STATE + 4u) + q;
    a0 = sext16(g->read_half(MMR_SIN_TABLE + 2u * (x & 0xFFFu)));
    if (!fixmul_ok(a0))
        goto fail;
    s0 = fixmul(a0, a1);
    a0 = g->read_word(state + 4u);
    d = g->read_word(MMR_SWAY_STATE + 0x20u);
    if (!sway_div(a0, d, &q))
        goto fail;
    v1 = g->read_word(MMR_SWAY_STATE + 0x14u);
    a1 = g->read_word(MMR_SWAY_STATE + 0x18u);
    y = v1 + q;
    a0 = sext16(g->read_half(MMR_SIN_TABLE + 2u * (y & 0xFFFu)));
    if (!fixmul_ok(a0))
        goto fail;
    r2 = fixmul(a0, a1);
    if (!fixmul_ok(s0))
        goto fail;
    r3 = fixmul(s0, r2);
    a1 = g->read_word(MMR_SWAY_STATE + 0x24u);
    if (!fixmul_ok(r3))
        goto fail;
    r4 = fixmul(r3, a1);
    b13_st(g, state + 8u, 4u, g->read_word(state + 8u) + r4);
    if (out == 0u) {
        *v0 = r4;
        return 1;
    }
    v1 = g->read_word(state);
    d = g->read_word(MMR_SWAY_STATE + 0x10u);
    if (!sway_div(v1, d, &q))
        goto fail;
    r2 = sext16(g->read_half(MMR_SIN_TABLE + 2u * ((g->read_word(MMR_SWAY_STATE + 4u) + q + 1024u) & 0xFFFu)));
    r2 = 0u - r2;
    if ((int32_t)r2 < 0)
        r2 += 31u;
    r2 = (uint32_t)((int32_t)r2 >> 5);
    b13_st(g, out + 2u, 2u, r2);
    v1 = g->read_word(state + 4u);
    d = g->read_word(MMR_SWAY_STATE + 0x20u);
    if (!sway_div(v1, d, &q))
        goto fail;
    r2 = sext16(g->read_half(MMR_SIN_TABLE + 2u * ((g->read_word(MMR_SWAY_STATE + 0x14u) + q + 1024u) & 0xFFFu)));
    if ((int32_t)r2 < 0)
        r2 += 31u;
    r2 = (uint32_t)((int32_t)r2 >> 5);
    b13_st(g, out, 2u, r2);
    b13_st(g, out + 4u, 2u, 0u);
    *v0 = r2;
    return 1;
fail:
    b13_undo(g);
    return 0;
}

/* EXE 0x80048B58 SpritePacketBuild(desc, sub, points, colour, ot): a flat-coloured textured rectangle (GPU code 0x64 opaque, 0x66
 * blended, 7 words) in the ordering table slot `ot` (the stack word at sp+16) of [0x80079250], like SpriteQuadBuild (batch 11):
 * the colour word's top byte is the mode (0: nothing, v0 = 0; 128 opaque; above 128 blended with (mode - 129) << 5; below 128 two
 * packets, the first with colour mode^2 / 128 and the tpage + 0x20, the second with the colour scaled by mode / 128). The size is
 * the descriptor's bytes +24 .. +27 (width and height words (b - a + 1)), or the words at `sub` (x y offsets added to the
 * origin, w h as the size). The primitive count and the write pointer (0x80068B00 / 0x80068AFC) advance. v0 = 0 on every path.
 * Declines (nothing written) where an add / addi of the original would trap. */
int mmr_sprite_packet_build(const MmrGuest* g, uint32_t desc, uint32_t sub, uint32_t points, uint32_t colour, uint32_t ot,
                            uint32_t* v0)
{
    uint32_t t7 = g->read_word(colour), a3 = t7 >> 24, t1, t3, at, t4, t5, t6, cnt, ptr, a0, a1, a2, t0, p, p2;
    int blended;
    if (a3 == 0u) {
        *v0 = 0u;
        return 1;
    }
    t7 <<= 8;
    t1 = 0xE1000000u;
    t3 = 0x64000000u;
    at = a3 - 128u;
    if (at != 0u) {
        t3 = 0x66000000u;
        if ((int32_t)at < 0)
            t1 |= 0x20u;
        else
            t1 |= (a3 - 129u) << 5;
    }
    t7 >>= 9;
    t3 |= t7;
    t3 &= 0xFF7F7F7Fu;
    t5 = g->read_half(desc + 24u);
    t7 = g->read_word(desc + 20u);
    t4 = g->read_word(points);
    if (sub == 0u) {
        at = g->read_half(desc + 26u);
        at -= t5;
        t6 = (at & 0xFFu) + 1u;
        at = ((at >> 8) + 1u) << 16;
        t6 |= at;
    } else {
        t6 = g->read_word(sub + 4u);
        a1 = g->read_word(sub);
        at = a1 & 0xFFu;
        a1 = (a1 >> 8) | at;
        if (add_overflows(t5, a1))
            return 0;
        t5 += a1;
    }
    t5 |= t7 << 16;
    at = (t7 >> 16) & 0xFF9Fu;
    cnt = g->read_word(MMR_PRIM_COUNT);
    ptr = g->read_word(MMR_PRIM_PTR);
    t1 |= at;
    a0 = g->read_word(MMR_OT_BASE_PTR);
    a1 = (ptr << 8) >> 8;
    a2 = ot << 2;
    if (add_overflows(a0, a2))
        return 0;
    a0 += a2;
    t0 = g->read_word(a0 + 164u);
    t0 = ((t0 << 8) >> 8) | 0x06000000u;
    blended = (int32_t)(a3 - 128u) < 0;
    if (add_overflows(cnt, 1u))
        return 0;
    cnt += 1u;
    p = ptr;
    if (blended) {
        uint32_t t2, s7, ca, cb, cc;
        if (add_overflows(ptr, 28u))
            return 0;
        p2 = ptr + 28u;
        if (add_overflows(cnt, 1u) || add_overflows(t1, 32u) || add_overflows(0x00400000u, t5))
            return 0;
        if (add_overflows(p2, 28u))
            return 0;
        cnt += 1u;
        t2 = (a3 * a3) >> 7;
        s7 = (((t2 | 0x6600u) << 8 | t2) << 8) | t2;
        ca = (((t3 >> 16) & 0xFFu) * a3) >> 7;
        cb = (((t3 >> 8) & 0xFFu) * a3) >> 7;
        cc = ((t3 & 0xFFu) * a3) >> 7;
        g->write_word(a0 + 164u, a1);
        g->write_word(p + 8u, 0u);
        g->write_word(p + 16u, t4);
        g->write_word(p + 24u, t6);
        g->write_word(p + 4u, t1 + 32u);
        g->write_word(p + 20u, 0x00400000u + t5);
        g->write_word(p, ((p2 << 8) >> 8) | 0x06000000u);
        g->write_word(p + 12u, s7);
        t3 = ((((ca | 0x6600u) << 8) | cb) << 8) | cc;
        p = p2;
    } else {
        if (add_overflows(ptr, 28u))
            return 0;
        g->write_word(a0 + 164u, a1);
    }
    g->write_word(p, t0);
    g->write_word(p + 4u, t1);
    g->write_word(p + 8u, 0u);
    g->write_word(p + 12u, t3);
    g->write_word(p + 16u, t4);
    g->write_word(p + 20u, t5);
    g->write_word(p + 24u, t6);
    g->write_word(MMR_PRIM_COUNT, cnt);
    g->write_word(MMR_PRIM_PTR, p + 28u);
    *v0 = 0u;
    return 1;
}

/* EXE 0x8002121C Sprite3DBegin(vec, base, tex, idx): starts a batch of 3D sprite points in the dead stack words below the caller's
 * sp. The vector (three words at `vec`: x y z) goes through RTPS; the depth word SZ3 (>> 5, + [0x80064C58], & [0x80064C56],
 * + [0x80064C54]) must lie in 129..1919 (else the original's break: declined) and goes to the half at sp - 16 with `base` at sp -
 * 12; with a non-null `tex` the word tex+20 + (idx << 6) goes to sp - 8 and the half tex+24 to sp - 4; then the half sp - 2 and the
 * bytes sp - 14 / sp - 13 (point count and triangle count) are 0. Does not write v0. Declines (memory and GTE as they were) while
 * PGXP is on, on the break, and on the `add` that overflows. */
int mmr_sprite3d_begin(const MmrGuest* g, uint32_t sp, uint32_t vec, uint32_t base, uint32_t tex, uint32_t idx)
{
    uint32_t t0, t1, t2, t3, t4, t5, t6, at;
    if (!gte_usable(g))
        return 0;
    t0 = g->read_word(vec);
    t1 = g->read_word(vec + 4u);
    t2 = g->read_word(vec + 8u);
    b13_log_reset();
    gte_mark(g);
    g->gte_mtc2(0u, (t1 << 16) | (t0 & 0xFFFFu));
    g->gte_mtc2(1u, t2);
    g->gte_cop2(MMR_RTPS_SF1);
    t4 = g->read_half(MMR_SPRITE_BIAS);
    t5 = g->read_half(MMR_SPRITE_BIAS + 2u);
    t6 = g->read_half(MMR_SPRITE_BIAS + 4u);
    t3 = g->gte_mfc2(19u);
    at = ((t3 >> 5) + t6) & t5;
    t4 = at + t4;
    if (t4 <= 128u || t4 >= 1920u)
        goto fail;
    b13_st(g, sp - 16u, 2u, t4);
    b13_st(g, sp - 12u, 4u, base);
    if (tex != 0u) {
        t0 = g->read_word(tex + 20u);
        t1 = g->read_half(tex + 24u);
        at = idx << 6;
        if (add_overflows(t0, at))
            goto fail;
        t0 += at;
        b13_st(g, sp - 8u, 4u, t0);
        b13_st(g, sp - 4u, 2u, t1);
    }
    g->write_half(sp - 2u, 0u);
    g->write_byte(sp - 14u, 0u);
    g->write_byte(sp - 13u, 0u);
    return 1;
fail:
    b13_undo(g);
    gte_undo(g);
    return 0;
}

/* EXE 0x800212C8 Sprite3DPoint(vec, val): adds a projected point to the batch (n = the byte at sp - 14 + 1): the vector goes
 * through RTPS; the 8-byte point record at sp - 56 - 8 n gets SXY2 and a word whose top byte is the depth (SZ2 >> 5 + val + the
 * bias words of Sprite3DBegin, & mask, + base - the half at sp - 16) over the low 24 bits of the word at `val`. The half at sp - 2
 * = 8 n, the byte sp - 14 = n; v0 = the record address. Declines a batch that already has triangles (the byte sp - 13 is not 0:
 * the original breaks), PGXP on, and an add / sub that overflows (memory and GTE as they were). */
int mmr_sprite3d_point(const MmrGuest* g, uint32_t sp, uint32_t vec, uint32_t val, uint32_t* v0)
{
    uint32_t t0, t1, t2, t3, t4, t5, t6, v, v1, at;
    if (g->read_byte(sp - 13u) != 0u)
        return 0;
    if (!gte_usable(g))
        return 0;
    b13_log_reset();
    gte_mark(g);
    g->gte_mtc2(0u, g->read_word(vec));
    g->gte_mtc2(1u, g->read_word(vec + 4u));
    t3 = sext16(g->read_half(sp - 16u));
    if (add_overflows(sp, 0xFFFFFFC8u))
        goto fail;
    v = sp - 56u;
    g->gte_cop2(MMR_RTPS_SF1);
    t0 = g->read_byte(sp - 14u);
    t1 = g->read_word(val);
    t0 += 1u;
    at = t0 << 3;
    b13_st(g, sp - 2u, 2u, at);
    if (sub_overflows(v, at))
        goto fail;
    v -= at;
    t2 = g->gte_mfc2(18u);
    b13_st(g, v, 4u, g->gte_mfc2(14u));
    v1 = g->read_word(sp - 12u);
    t4 = g->read_half(MMR_SPRITE_BIAS);
    t5 = g->read_half(MMR_SPRITE_BIAS + 2u);
    t6 = g->read_half(MMR_SPRITE_BIAS + 4u);
    at = t2 >> 5;
    if (add_overflows(at, v1))
        goto fail;
    at += v1;
    if (add_overflows(at, t6))
        goto fail;
    at += t6;
    at &= t5;
    t2 = at + t4;
    t2 -= t3;
    t2 <<= 24;
    t1 = (t1 << 8) >> 8;
    t1 |= t2;
    b13_st(g, v + 4u, 4u, t1);
    g->write_byte(sp - 14u, (uint8_t)t0);
    *v0 = v;
    return 1;
fail:
    b13_undo(g);
    gte_undo(g);
    return 0;
}

/* EXE 0x80021370 Sprite3DTriangle(a, b, c): adds a 4-byte triangle record (indices a | b << 8 | c << 16 of three points) to the batch:
 * byte sp - 13 += 1, half sp - 2 += 4, the record at sp - 56 - (that half). Does not write v0. Declines an overflowing addi / sub. */
int mmr_sprite3d_triangle(const MmrGuest* g, uint32_t sp, uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t t0, t1, t2;
    if (add_overflows(sp, 0xFFFFFFC8u))
        return 0;
    t0 = sp - 56u;
    t2 = g->read_byte(t0 + 43u);
    t1 = g->read_half(t0 + 54u);
    t2 += 1u;
    b13_log_reset();
    b13_st(g, t0 + 43u, 1u, t2);
    t1 += 4u;
    b13_st(g, t0 + 54u, 2u, t1);
    if (sub_overflows(t0, t1)) {
        b13_undo(g);
        return 0;
    }
    t0 -= t1;
    g->write_word(t0, a | (b << 8) | (c << 16));
    return 1;
}

/* EXE 0x800213A8 Sprite3DTriangleAdd(a, b, c): the 8-byte record of an additive triangle (the three words packed into two: bit 31
 * set, the low 7 bits of each field and the high bits spread over both words), appended as Sprite3DTriangle does with half
 * sp - 2 += 8. v0 = the first word. Declines an overflowing addi / sub. */
int mmr_sprite3d_triangle_add(const MmrGuest* g, uint32_t sp, uint32_t a, uint32_t b, uint32_t c, uint32_t* v0)
{
    uint32_t t0, t1, t2, w0, w1;
    if (add_overflows(sp, 0xFFFFFFC8u))
        return 0;
    t0 = sp - 56u;
    t2 = g->read_byte(t0 + 43u);
    t1 = g->read_half(t0 + 54u);
    t2 += 1u;
    b13_log_reset();
    b13_st(g, t0 + 43u, 1u, t2);
    t1 += 8u;
    b13_st(g, t0 + 54u, 2u, t1);
    if (sub_overflows(t0, t1)) {
        b13_undo(g);
        return 0;
    }
    t0 -= t1;
    w0 = 0x80000000u | (a & 0x7Fu) | (((a >> 8) & 0x7Fu) << 8);
    w1 = (b & 0x7Fu) | (((b >> 8) & 0x7Fu) << 8);
    w1 |= (c & 0x7Fu) << 15;
    w1 |= ((c >> 8) & 0x7Fu) << 23;
    w0 |= ((a >> 16) & 0x3Fu) << 15;
    w0 |= ((b >> 16) & 0x3Fu) << 21;
    w0 |= ((c >> 16) & 0xFu) << 27;
    w1 |= ((c >> 20) & 3u) << 30;
    g->write_word(t0, w0);
    g->write_word(t0 + 4u, w1);
    *v0 = w0;
    return 1;
}

/* EXE 0x80021464 Sprite3DEnd(type, t9): ends the batch and links its primitives into the ordering table. The batch's triangle
 * count n is the byte at sp - 13, the record bytes the half at sp - 2; the room left is [0x8007924C + 8] - 40 n - [0x80068AFC]
 * (nothing is built when it is not above 0, or when `type` is 0). `type` below 128 is the original's break (declined); 128 and
 * above set the GPU code (0x30 for 128, 0x32 above, with the blend bits (type - 129) << 5 in the clut word). For each of the n
 * records (n - 1 passes with the loop test at the end: a batch of zero still builds one) the three point records are fetched
 * (indices from the record), their depths go to SZ1..SZ3 and AVSZ3 gives the ordering table slot; a record with bit 31 set is a
 * 10-word additive packet (tag 0x09), else a 9-word one (tag 0x08, whose last word is the caller's t9 or the last one set, a word
 * beyond the packet). The slot's head becomes the packet, the primitive count (0x80068B00) and write pointer (0x80068AFC) are
 * stored. Then the byte sp - 14 * 8 goes to the half at sp - 2 and the byte sp - 13 is 0. v0 = the new primitive count when
 * packets were built (return 1), else untouched (return 2). Declines (memory and GTE as they were) while PGXP is on and packets
 * would be built, on the break, on any add / addi / sub of the original that would trap, and when a record to read lies on the
 * ten words at sp - 56 where the original has just saved its registers (a batch with no triangles, or record bytes that reach
 * them; also the table slot and the four fixed words it reads): the original then reads its callers' register values back, which
 * the C does not have. */
int mmr_sprite3d_end(const MmrGuest* g, uint32_t caller_sp, uint32_t type, uint32_t t9, uint32_t* v0)
{
    uint32_t sp = caller_sp - 56u, a2, at, s0, s1, a3, gp = MMR_PRIM_PTR, fp = MMR_PRIM_COUNT, v1, a1, vcount, s2, s3, s4, s5, n, t0;
    int built = 0;
    if (add_overflows(caller_sp, 0xFFFFFFC8u))
        return 0;
#define B13_ON_SAVES(x) ((uint32_t)(x) - (sp - 3u) < 43u)      /* a word read at x touches the ten words the original saves at sp */
    if (B13_ON_SAVES(0x8007924Cu) || B13_ON_SAVES(0x80079254u) || B13_ON_SAVES(gp) || B13_ON_SAVES(fp))
        return 0;
    a2 = g->read_byte(sp + 43u);
    at = g->read_half(sp + 54u);
    a3 = 0x8007924Cu;
    s0 = g->read_word(a3 + 8u);
    v1 = g->read_word(gp);
    s1 = a2 * 40u;
    if (sub_overflows(s0, s1))
        return 0;
    s0 -= s1;
    if (sub_overflows(s0, v1))
        return 0;
    s0 -= v1;
    if (sub_overflows(sp, at))
        return 0;
    a1 = sp - at;
    b13_log_reset();
    if ((int32_t)s0 > 0 && type != 0u) {
        if (!gte_usable(g))
            return 0;
        gte_mark(g);
        s0 = 0x30000000u;
        a3 = g->read_word(a3);
        at = sext16(g->read_half(sp + 40u));
        vcount = g->read_word(fp);
        at <<= 2;
        if (add_overflows(a3, at))
            goto fail;
        a3 += at;
        s3 = g->read_word(sp + 48u);
        at = g->read_half(sp + 52u);
        s4 = (((s3 >> 16) & 0xFF9Fu) | 0x200u) << 16 | at;
        s3 = (s3 << 16) | at;
        s2 = 0xE1000000u;
        if (type != 128u) {
            s0 = 0x32000000u;
            if ((int32_t)type < 128)
                goto fail;
            s2 |= (type - 129u) << 5;
        }
        s2 |= s4 >> 16;
        s4 |= s2 << 16;
        s5 = s0 | 0x34000000u;
        n = a2;
        for (;;) {
            uint32_t a0, t1, t2, t3, t4, t5, t6, t7, t8, p, packet_s1, packet_s6, tag_hi, slot, head;
            if (B13_ON_SAVES(a1))                               /* the word read touches the original's own register saves */
                goto fail;
            a0 = g->read_word(a1);
            n -= 1u;
            if ((a0 >> 31) != 0u) {
                if (B13_ON_SAVES(a1 + 4u))
                    goto fail;
                t0 = g->read_word(a1 + 4u);
                packet_s1 = 0x28u;
                packet_s6 = 8u;
                tag_hi = 0x09000000u;
                if (add_overflows(a0 & 0x7FFFu, s3))
                    goto fail;
                t3 = (a0 & 0x7FFFu) + s3;
                if (add_overflows(t0 & 0x7FFFu, s4))
                    goto fail;
                t6 = (t0 & 0x7FFFu) + s4;
                if (add_overflows((t0 >> 15) & 0x7FFFu, s3))
                    goto fail;
                t9 = ((t0 >> 15) & 0x7FFFu) + s3;
                p = (a0 >> 12) & 0x1F8u;
                if (sub_overflows(sp, p))
                    goto fail;
                p = sp - p;
                t1 = g->read_word(p - 4u);
                t2 = g->read_word(p - 8u);
                at = (uint32_t)((int32_t)t1 >> 24) + 256u;
                t1 = (t1 << 8) >> 8;
                g->gte_mtc2(17u, at);
                p = (a0 >> 18) & 0x1F8u;
                if (sub_overflows(sp, p))
                    goto fail;
                p = sp - p;
                t4 = g->read_word(p - 4u);
                t5 = g->read_word(p - 8u);
                at = (uint32_t)((int32_t)t4 >> 24) + 256u;
                g->gte_mtc2(18u, at);
                t8 = (a0 >> 24) & 0x78u;
                t8 |= (t0 >> 23) & 0x180u;
                if (sub_overflows(sp, t8))
                    goto fail;
                p = sp - t8;
                t7 = g->read_word(p - 4u);
                t8 = g->read_word(p - 8u);
                at = (uint32_t)((int32_t)t7 >> 24) + 256u;
                t7 = (t7 << 8) >> 8;
                g->gte_mtc2(19u, at);
                t1 |= s5;
            } else {
                t2 = 0u;
                packet_s1 = 0x24u;
                packet_s6 = 4u;
                tag_hi = 0x08000000u;
                t1 = s2;
                p = (a0 << 3) & 0x7F8u;
                if (sub_overflows(sp, p))
                    goto fail;
                p = sp - p;
                t3 = g->read_word(p - 4u);
                t4 = g->read_word(p - 8u);
                at = (uint32_t)((int32_t)t3 >> 24) + 256u;
                t3 <<= 8;
                g->gte_mtc2(17u, at);
                p = (a0 >> 5) & 0x7F8u;
                if (sub_overflows(sp, p))
                    goto fail;
                p = sp - p;
                t5 = g->read_word(p - 4u);
                t6 = g->read_word(p - 8u);
                at = (uint32_t)((int32_t)t5 >> 24) + 256u;
                g->gte_mtc2(18u, at);
                p = (a0 >> 13) & 0x7F8u;
                if (sub_overflows(sp, p))
                    goto fail;
                p = sp - p;
                t7 = g->read_word(p - 4u);
                t8 = g->read_word(p - 8u);
                at = (uint32_t)((int32_t)t7 >> 24) + 256u;
                g->gte_mtc2(19u, at);
                t3 = (t3 >> 8) | s0;
            }
            g->gte_cop2(MMR_AVSZ3);
            a0 = g->gte_mfc2(7u);
            a0 = (a0 - 256u) << 3;
            if (add_overflows(a0, a3))
                goto fail;
            slot = a0 + a3;
            if (B13_ON_SAVES(slot))
                goto fail;
            head = g->read_word(slot);
            head = ((head << 8) >> 8) | tag_hi;
            at = (v1 << 8) >> 8;
            b13_st(g, slot, 4u, at);
            b13_st(g, v1, 4u, head);
            b13_st(g, v1 + 4u, 4u, t1);
            b13_st(g, v1 + 8u, 4u, t2);
            b13_st(g, v1 + 12u, 4u, t3);
            b13_st(g, v1 + 16u, 4u, t4);
            b13_st(g, v1 + 20u, 4u, t5);
            b13_st(g, v1 + 24u, 4u, t6);
            b13_st(g, v1 + 28u, 4u, t7);
            b13_st(g, v1 + 32u, 4u, t8);
            b13_st(g, v1 + 36u, 4u, t9);
            if (add_overflows(vcount, 1u))
                goto fail;
            vcount += 1u;
            if (add_overflows(v1, packet_s1))
                goto fail;
            v1 += packet_s1;
            if (add_overflows(a1, packet_s6))
                goto fail;
            if (!((int32_t)n > 0)) {
                a1 += packet_s6;
                break;
            }
            a1 += packet_s6;
        }
        g->write_word(fp, vcount);
        g->write_word(gp, v1);
        built = 1;
    }
    t0 = g->read_byte(sp + 42u);
    g->write_byte(sp + 43u, 0u);
    g->write_half(sp + 54u, (uint16_t)(t0 << 3));
#undef B13_ON_SAVES
    if (built) {
        *v0 = vcount;
        return 1;
    }
    return 2;
fail:
    b13_undo(g);
    gte_undo(g);
    return 0;
}

/* ---- Batch 14: small getters and setters, the object / message lists, the sphere visibility test, the node setters built on the
 * matrix layer, a key blend, a path curve and the ghost / charge-level helpers ---------------------------------------------------
 * Same conventions as batch 13: every int function returns 0 = declined (nothing written, the GTE words and completion time as they
 * were), 1 = done (*v0 = the original's v0), and `sp` is the caller's stack pointer where the original keeps data in its own frame
 * (the dead stores of the frame, the saved ra and s registers, are not reproduced, except the words a callee reads back). Registers
 * other than v0 that the originals clobber are not set: no call site reads one after the call (checked on every jal). */

#define MMR_B14_LOG_MAX 3000u            /* stores a looping function may make before it gives up (every store is logged and undone) */
#define MMR_B14_WALK_MAX 2000u           /* iterations of a list walk / outer loop before the C gives up (the original would not end in practice) */

/* EXE 0x80023430 CameraZAxisGet(out): out[0..2] = the s16 at 0x800702C4 / 0x800702CA / 0x800702D0 (the third column of the camera
 * matrix at 0x800702C0), each load after the stores before it. v0 = the last value. */
uint32_t mmr_camera_z_axis_get(const MmrGuest* g, uint32_t out)
{
    uint32_t v;
    v = sext16(g->read_half(0x800702C4u));
    g->write_word(out, v);
    v = sext16(g->read_half(0x800702CAu));
    g->write_word(out + 4u, v);
    v = sext16(g->read_half(0x800702D0u));
    g->write_word(out + 8u, v);
    return v;
}

#define MMR_BACK_COLOR_SAVE 0x80019E54u  /* three halves GteSetBackColor keeps, inside the EXE image */

/* EXE 0x8001A338 GteSetBackColor(rgb): the three bytes at rgb << 4 (read first) go to the halves at 0x80019E54 / +2 / +4 and to the
 * GTE background colour (ctc2 $13 / $14 / $15). v0 untouched. Declines while PGXP is on. */
int mmr_gte_set_back_color(const MmrGuest* g, uint32_t rgb)
{
    uint32_t r, gr, b;
    if (!gte_usable(g))
        return 0;
    r = (uint32_t)g->read_byte(rgb) << 4;
    gr = (uint32_t)g->read_byte(rgb + 1u) << 4;
    b = (uint32_t)g->read_byte(rgb + 2u) << 4;
    g->write_half(MMR_BACK_COLOR_SAVE, (uint16_t)r);
    g->write_half(MMR_BACK_COLOR_SAVE + 2u, (uint16_t)gr);
    g->write_half(MMR_BACK_COLOR_SAVE + 4u, (uint16_t)b);
    g->gte_ctc2(13u, r);
    g->gte_ctc2(14u, gr);
    g->gte_ctc2(15u, b);
    return 1;
}

/* EXE 0x8004A3D4 ClockStart(clock): clocks 0..3 (4 or more: nothing, v0 = 1). A clock already running leaves v0 = mask | its bit (= the mask); else its
 * bit joins the running mask (word 0x80069574) and its start time (word 0x80069564 + 4 clock) = now (word 0x80069584), v0 = the
 * address of that start time. */
uint32_t mmr_clock_start(const MmrGuest* g, uint32_t clock)
{
    uint32_t mask, bit, now;
    if (clock >= 4u)
        return 1u;
    mask = g->read_word(MMR_CLOCK_MASK);
    bit = 1u << clock;
    if ((mask & bit) != 0u)
        return mask | bit;                           /* the delay slot of the branch: the or runs either way */
    g->write_word(MMR_CLOCK_MASK, mask | bit);
    now = g->read_word(0x80069584u);
    g->write_word(0x80069564u + 4u * clock, now);
    return 0x80069564u + 4u * clock;
}

/* EXE 0x8003A89C Vec16TweenSet(t, p): the three halves at p go to t+8..+0xC, +0xE..+0x12 and +0x14..+0x18 (each half read just
 * before its store, in the original's order); byte +0x1A = 0; words +4 and +0 = 0; the word +0x18 (read after the half stores) is
 * stored back with its top byte cleared (& 0x00FFFFFF). v0 = that word. */
uint32_t mmr_vec16_tween_set(const MmrGuest* g, uint32_t t, uint32_t p)
{
    uint32_t w;
    g->write_half(t + 8u, g->read_half(p));
    g->write_half(t + 10u, g->read_half(p + 2u));
    g->write_half(t + 12u, g->read_half(p + 4u));
    g->write_half(t + 14u, g->read_half(p));
    g->write_half(t + 16u, g->read_half(p + 2u));
    g->write_half(t + 18u, g->read_half(p + 4u));
    g->write_half(t + 20u, g->read_half(p));
    g->write_half(t + 22u, g->read_half(p + 2u));
    {
        uint32_t last = g->read_half(p + 4u);
        g->write_byte(t + 26u, 0u);
        g->write_half(t + 24u, (uint16_t)last);
    }
    w = g->read_word(t + 24u);
    g->write_word(t + 4u, 0u);
    g->write_word(t, 0u);
    w = (w & 0xF0FFFFFFu) & 0x0FFFFFFFu;
    g->write_word(t + 24u, w);
    return w;
}

/* EXE 0x800242D8 ObjectFindByKind(kind, id): the first node of the list at [0x80064F5C] (link in word +0) whose words +8 / +0xC are
 * kind / id, else 0. Declines a list longer than the walk limit (the original would not end on a cycle). */
int mmr_object_find_by_kind(const MmrGuest* g, uint32_t kind, uint32_t id, uint32_t* v0)
{
    uint32_t n = g->read_word(0x80064F5Cu), steps = 0u;
    while (n != 0u) {
        if (++steps > MMR_B14_WALK_MAX * 8u)
            return 0;
        if (g->read_word(n + 8u) == kind && g->read_word(n + 12u) == id) {
            *v0 = n;
            return 1;
        }
        n = g->read_word(n);
    }
    *v0 = 0u;
    return 1;
}

/* EXE 0x80024238 ObjectBlockSizeGet(inst, base): base + InstanceSizeGet(inst). */
uint32_t mmr_object_block_size_get(const MmrGuest* g, uint32_t inst, uint32_t base)
{
    return base + mmr_instance_size_get(g, inst);
}

/* EXE 0x80025D8C ModelPartsSize(p, n): (n + the three u16 at p + 12) << 4. */
uint32_t mmr_model_parts_size(const MmrGuest* g, uint32_t p, uint32_t n)
{
    n += g->read_half(p + 12u);
    n += g->read_half(p + 14u);
    n += g->read_half(p + 16u);
    return n << 4;
}

/* EXE 0x80025328 MessagePost(msg): the list of the channel s8 [0x80074FEC + (msg & 0xFFFF)] (head word [0x80064FB0 + 8 channel +
 * 4], link in word +0): every listener whose u16 +8 is 0xFFFF or msg >> 16 gets the word msg at +4. v0 = 1 when one was posted, else
 * 0. Declines (stores undone) on a list longer than the walk limit. */
int mmr_message_post(const MmrGuest* g, uint32_t msg, uint32_t* v0)
{
    uint32_t chan = (uint32_t)(int32_t)(int8_t)g->read_byte(0x80074FECu + (msg & 0xFFFFu));
    uint32_t n = g->read_word(0x80064FB0u + (chan << 3) + 4u), posted = 0u, steps = 0u, id = msg >> 16;
    b13_log_reset();
    while (n != 0u) {
        uint32_t k = g->read_half(n + 8u);
        if (++steps > MMR_B14_WALK_MAX) {
            b13_undo(g);
            return 0;
        }
        if (k == 0xFFFFu || k == id) {
            b13_st(g, n + 4u, 4u, msg);
            posted++;
        }
        n = g->read_word(n);
    }
    *v0 = posted > 0u ? 1u : 0u;
    return 1;
}

/* EXE 0x800253A4 MessageListen(channel, id, node): node +4 = -1, +8 = id & 0xFFFF, +0 = the head of the channel list (word
 * [0x80064FB0 + 8 channel + 4], read after those stores), and the node becomes the head. v0 = the old head. */
uint32_t mmr_message_listen(const MmrGuest* g, uint32_t channel, uint32_t id, uint32_t node)
{
    uint32_t head;
    g->write_word(node + 4u, 0xFFFFFFFFu);
    g->write_word(node + 8u, id & 0xFFFFu);
    head = g->read_word(0x80064FB0u + (channel << 3) + 4u);
    g->write_word(node, head);
    g->write_word(0x80064FB0u + (channel << 3) + 4u, node);
    return head;
}

/* EXE 0x80026868 InstanceMove(inst, dx, dy, dz): the halves +0x18 / +0x1A / +0x1C += dx / dy / dz (each load in the original's
 * order), then bit 0 of the u16 +0x52 of [inst+4] is cleared. v0 = inst. */
uint32_t mmr_instance_move(const MmrGuest* g, uint32_t inst, uint32_t dx, uint32_t dy, uint32_t dz)
{
    uint32_t x = g->read_half(inst + 0x18u), y = g->read_half(inst + 0x1Au), z, root;
    x += dx;
    g->write_half(inst + 0x18u, (uint16_t)x);
    z = g->read_half(inst + 0x1Cu);
    y += dy;
    g->write_half(inst + 0x1Au, (uint16_t)y);
    root = g->read_word(inst + 4u);
    z += dz;
    g->write_half(inst + 0x1Cu, (uint16_t)z);
    g->write_half(root + 0x52u, (uint16_t)(g->read_half(root + 0x52u) & 0xFFFEu));
    return inst;
}

/* EXE 0x80024140 ModelSlotDescBuild(desc, slot): the descriptor: word +0 = 8, +0x14 / +0x24 = 0, half +0x18 = 0, +8 = [0x80065048],
 * +0xC = 0x800702EC + 616 slot, +4 = word +4 of the slot record 0x800702E4 + 616 slot, and eight bytes (any alignment) from
 * [record + 0] + 24 to desc + 28. v0 = InstanceSizeGet(desc). Every load is made after the stores before it. */
uint32_t mmr_model_slot_desc_build(const MmrGuest* g, uint32_t desc, uint32_t slot)
{
    uint32_t bias = g->read_word(0x80065048u), rec = slot * 616u + 0x800702E4u, a1, src, lo, hi, k;
    g->write_word(desc, 8u);
    g->write_word(desc + 0x14u, 0u);
    g->write_half(desc + 0x18u, 0u);
    g->write_word(desc + 0x24u, 0u);
    g->write_word(desc + 8u, bias);
    a1 = g->read_word(rec + 4u);
    g->write_word(desc + 0xCu, slot * 616u + 0x800702ECu);
    g->write_word(desc + 4u, a1);
    src = g->read_word(rec);
    lo = hi = 0u;
    for (k = 0u; k < 4u; ++k) {
        lo |= (uint32_t)g->read_byte(src + 24u + k) << (8u * k);
        hi |= (uint32_t)g->read_byte(src + 28u + k) << (8u * k);
    }
    for (k = 0u; k < 4u; ++k)
        g->write_byte(desc + 28u + k, (uint8_t)(lo >> (8u * k)));
    for (k = 0u; k < 4u; ++k)
        g->write_byte(desc + 32u + k, (uint8_t)(hi >> (8u * k)));
    return mmr_instance_size_get(g, desc);
}

#define MMR_RACER_MODELS 0x80076664u     /* 616-byte records per racer model id (byte racer+0x334 ... ) */
#define MMR_CHAR_TABLE   0x80065A0Cu     /* 48-byte character records (the state block 0x80065A0C is record 0) */

/* EXE 0x80039404 NodePartBind(node, racer, part, k): the model of the racer's model-id byte +0x334 (record 0x80076664 + 616 id): the
 * entries are 16 bytes, from the word [rec + 4], and the search starts after the first sum(u16 [[rec]+12+2 i], i < k) entries (none
 * for k <= 0) up to that sum + the u16 [[rec]+12+2k] (signed compares). The first entry whose part byte ([entry+4]+6) is `part`
 * binds: node +0x70 = the entry, u16 +0x66 = 0, bits 16..21 of word +0x6C = the u6 of the character record (0x80065A0C + 48 *
 * u16 racer+0x336) +0x34, byte +0x6F = 255; v0 = 1; else v0 = 0. Declines a loop longer than 8192 turns (the original would run
 * nearly forever). */
int mmr_node_part_bind(const MmrGuest* g, uint32_t node, uint32_t racer, uint32_t part, uint32_t k, uint32_t* v0)
{
    uint32_t rec = (uint32_t)g->read_byte(racer + 0x334u) * 616u + MMR_RACER_MODELS, sum = 0u, v1, n, end, i, e, w, ch;
    if ((int32_t)k > 0) {
        v1 = g->read_word(rec);
        for (i = 0u; (int32_t)i < (int32_t)k; ++i) {
            if (i >= 8192u)
                return 0;
            sum += g->read_half(v1 + 12u + 2u * i);
        }
    }
    end = sum + g->read_half(g->read_word(rec) + (k << 1) + 12u);
    for (n = sum; (int32_t)n < (int32_t)end; ++n) {
        if (n - sum >= 8192u)
            return 0;
        e = g->read_word(rec + 4u) + (n << 4);
        if (g->read_byte(g->read_word(e + 4u) + 6u) == part)
            goto bind;
    }
    *v0 = 0u;
    return 1;
bind:
    g->write_word(node + 0x70u, e);
    ch = g->read_half(racer + 0x336u);
    w = g->read_word(node + 0x6Cu);
    ch = g->read_half(ch * 3u * 16u + MMR_CHAR_TABLE + 0x34u);
    g->write_half(node + 0x66u, 0u);
    g->write_word(node + 0x6Cu, (w & 0xFFC0FFFFu) | ((ch & 0x3Fu) << 16));
    g->write_byte(node + 0x6Fu, 0xFFu);
    *v0 = 1u;
    return 1;
}

/* The low word of a signed 32 x 32 multiply (mflo) and an arithmetic shift right by 12. */
static uint32_t mul_lo(uint32_t a, uint32_t b)
{
    return (uint32_t)((int64_t)(int32_t)a * (int64_t)(int32_t)b);
}

static uint32_t sra12(uint32_t v)
{
    return (uint32_t)((int32_t)v >> 12);
}

#define MMR_MVMVA_SPHERE 0x0480012u      /* MVMVA sf 1, rotation matrix, V0, translation TR, lm 0 */
#define MMR_FRUSTUM      0x80076140u     /* the frustum record SphereVisible reads: s16 pairs and words +0 .. +0x18 */

/* The test of SphereVisible after the point is set: the point (x y packed in a0 / a1, z in a2) goes through MVMVA (rotation, V0, TR),
 * then each of the three view-space coordinates is compared with the limits of the frustum record, the radius a3 widening them.
 * Every add / sub of the original (delay slots included) must not overflow, or the function declines. The caller marks the GTE. */
static int sphere_test(const MmrGuest* g, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t* v0)
{
    uint32_t t0, t1, t2, t7, t8, at, v1, w, m8;
    g->gte_mtc2(0u, (a0 & 0xFFFFu) | (a1 << 16));
    g->gte_mtc2(1u, a2);
    g->gte_cop2(MMR_MVMVA_SPHERE);
    t8 = g->read_word(MMR_FRUSTUM);
    t7 = g->read_word(MMR_FRUSTUM + 12u);
    t2 = g->gte_mfc2(27u);
    at = (uint32_t)((int32_t)t8 >> 16);
    if (add_overflows(at, a3))
        return 0;
    at += a3;
    if (sub_overflows(at, t2))
        return 0;
    at -= t2;
    if ((int32_t)at < 0)
        goto outside;
    at = sext16(t8);
    if (sub_overflows(at, a3))
        return 0;
    at -= a3;
    if (sub_overflows(at, t2))
        return 0;
    at -= t2;
    t0 = g->gte_mfc2(25u);                           /* the delay slot of the branch: runs either way */
    if ((int32_t)at > 0)
        goto outside;
    if (add_overflows(t7, a3))
        return 0;
    t7 += a3;
    if (sub_overflows(t0, t7) || add_overflows(t0, t7))
        return 0;
    if ((int32_t)(t0 - t7) > 0)
        goto outside;
    if ((int32_t)(t0 + t7) <= 0)
        goto outside;
    t7 = g->read_word(MMR_FRUSTUM + 24u);            /* the delay slot of the blez */
    t1 = g->gte_mfc2(26u);
    if (add_overflows(t7, a3))
        return 0;
    t7 += a3;
    if (sub_overflows(t1, t7) || add_overflows(t1, t7))
        return 0;
    if ((int32_t)(t1 - t7) > 0)
        goto outside;
    if ((int32_t)(t1 + t7) <= 0)
        goto outside;
    t7 = g->read_word(MMR_FRUSTUM + 4u);
    m8 = g->read_word(MMR_FRUSTUM + 8u);
    v1 = sra12(mul_lo((uint32_t)((int32_t)t7 >> 16), a3));
    w = sra12(mul_lo(sext16(t7), a3));
    if (add_overflows(t2, w))
        return 0;
    w += t2;
    w = sra12(mul_lo(w, m8));
    m8 = g->read_word(MMR_FRUSTUM + 20u);
    t7 = g->read_word(MMR_FRUSTUM + 16u);
    if (sub_overflows(t0, v1))
        return 0;
    at = t0 - v1;
    if (sub_overflows(at, w))
        return 0;
    at -= w;
    if (add_overflows(t0, v1))                       /* the delay slot of the bgtz */
        return 0;
    if ((int32_t)at > 0)
        goto outside;
    at = t0 + v1;
    if (add_overflows(at, w))
        return 0;
    at += w;
    if ((int32_t)at < 0)
        goto outside;
    v1 = sra12(mul_lo((uint32_t)((int32_t)t7 >> 16), a3));
    w = sra12(mul_lo(sext16(t7), a3));
    if (add_overflows(t2, w))
        return 0;
    w += t2;
    w = sra12(mul_lo(w, m8));
    if (sub_overflows(t1, v1))
        return 0;
    at = t1 - v1;
    if (sub_overflows(at, w))
        return 0;
    at -= w;
    if (add_overflows(t1, v1))
        return 0;
    if ((int32_t)at > 0)
        goto outside;
    at = t1 + v1;
    if (add_overflows(at, w))
        return 0;
    at += w;
    if ((int32_t)at < 0)
        goto outside;
    *v0 = 1u;
    return 1;
outside:
    *v0 = 0u;
    return 1;
}

/* EXE 0x80020FAC SphereVisible(x, y, z, radius): 1 when radius <= 0, else the sphere test above. Declines while PGXP is on
 * (radius > 0), on an overflowing add / sub, and when `addi sp, sp, -20` would overflow. */
int mmr_sphere_visible(const MmrGuest* g, uint32_t sp, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t* v0)
{
    int r;
    if ((int32_t)a3 <= 0) {
        *v0 = 1u;
        return 1;
    }
    if (add_overflows(sp, 0xFFFFFFECu) || !gte_usable(g))
        return 0;
    gte_mark(g);
    r = sphere_test(g, a0, a1, a2, a3, v0);
    if (!r)
        gte_undo(g);
    return r;
}

/* EXE 0x80020FC4 SphereVisibleWorld: the same after CameraMatrixSet(0x80070260) (run with the caller's sp - 20). */
int mmr_sphere_visible_world(const MmrGuest* g, uint32_t sp, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t* v0)
{
    uint32_t cm, local = sp - 20u - 56u + 16u, saved[8], k;
    int r;
    if (add_overflows(sp, 0xFFFFFFECu))
        return 0;
    if ((int32_t)a3 <= 0) {
        *v0 = 1u;
        return 1;
    }
    if (!gte_usable(g))
        return 0;
    for (k = 0u; k < 8u; ++k)                        /* the dead words CameraMatrixSet builds its matrix in: put back on a decline */
        saved[k] = g->read_word(local + 4u * k);
    gte_mark(g);
    if (!mmr_camera_matrix_set(g, sp - 20u, 0x80070260u, &cm)) {
        gte_undo(g);
        return 0;
    }
    r = sphere_test(g, a0, a1, a2, a3, v0);
    if (!r) {
        gte_undo(g);
        for (k = 0u; k < 8u; ++k)
            g->write_word(local + 4u * k, saved[k]);
    }
    return r;
}

/* EXE 0x80026BFC NodeSetRotation(node, rx, ry, rz): RotMatrixYXZ(node + 16, s16 rx, s16 ry, s16 rz), then (the flag half read after the
 * matrix stores, before the three stores) the halves +0x54 / +0x56 / +0x58 = rx / ry / rz and bit 0 of the u16 +0x52 cleared. v0 =
 * node. Declines like RotMatrixYXZ (a FixMul argument of 6021). */
int mmr_node_set_rotation(const MmrGuest* g, uint32_t node, uint32_t rx, uint32_t ry, uint32_t rz, uint32_t* v0)
{
    uint32_t r, f;
    if (!mmr_rot_matrix_yxz(g, node + 16u, sext16(rx), sext16(ry), sext16(rz), &r))
        return 0;
    f = g->read_half(node + 0x52u);
    g->write_half(node + 0x54u, (uint16_t)rx);
    g->write_half(node + 0x56u, (uint16_t)ry);
    g->write_half(node + 0x58u, (uint16_t)rz);
    g->write_half(node + 0x52u, (uint16_t)(f & 0xFFFEu));
    *v0 = node;
    return 1;
}

/* EXE 0x80026C7C NodeSetScale(node, x, y, z): the three words are stored in the callee's frame (sp - 24, the vector MatrixScaleByVec
 * reads), the halves +0x5A / +0x5C / +0x5E = x / y / z, MatrixScaleByVec(node + 16, node + 16, vector), then bit 0 of the u16 +0x52
 * cleared. v0 = node. Declines while PGXP is on (stores undone). */
int mmr_node_set_scale(const MmrGuest* g, uint32_t sp, uint32_t node, uint32_t x, uint32_t y, uint32_t z, uint32_t* v0)
{
    uint32_t vec = sp - 40u + 16u, r;
    if (!gte_usable(g))
        return 0;
    b13_log_reset();
    gte_mark(g);
    b13_st(g, vec, 4u, x);
    b13_st(g, vec + 4u, 4u, y);
    b13_st(g, vec + 8u, 4u, z);
    b13_st(g, node + 0x5Au, 2u, x);
    b13_st(g, node + 0x5Cu, 2u, y);
    b13_st(g, node + 0x5Eu, 2u, z);
    if (!mmr_matrix_scale_by_vec(g, node + 16u, node + 16u, vec, &r)) {
        gte_undo(g);
        b13_undo(g);
        return 0;
    }
    g->write_half(node + 0x52u, (uint16_t)(g->read_half(node + 0x52u) & 0xFFFEu));
    *v0 = node;
    return 1;
}

/* EXE 0x80038C64 RacerScreenPositionUpdate(racer, zptr): CameraMatrixSet(0); the racer position halves +0x190 / +0x194 / +0x198
 * (the third replaced by the half at zptr when it is not null) go through RTPS (sf 1); SXY2 is stored at +0x328 / +0x32A; +0x31C
 * bit 2 is cleared, and set again when 0 < x < the half at 0x80079258 and 0 < y < the half at 0x8007925A. v0 is the last value the
 * original computes: the old flag word (x <= 0), 0 (x too big), 1 (y <= 0), new flags | 4 (the rest). Declines while PGXP is on. */
int mmr_racer_screen_position_update(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t zptr, uint32_t* v0)
{
    uint32_t r, x, y, z, old, flags, sx, sy, lim;
    if (!gte_usable(g))
        return 0;
    gte_mark(g);
    if (!mmr_camera_matrix_set(g, sp - 40u, 0u, &r)) {
        gte_undo(g);
        return 0;
    }
    x = g->read_half(racer + 0x190u);
    y = g->read_half(racer + 0x194u);
    z = g->read_half(racer + 0x198u);
    if (zptr != 0u)
        z = g->read_half(zptr);
    g->gte_mtc2(0u, x | (y << 16));
    g->gte_mtc2(1u, z);
    g->gte_cop2(MMR_RTPS_SF1);
    g->write_word(racer + 0x328u, g->gte_mfc2(14u));
    old = g->read_word(racer + 0x31Cu);
    sx = sext16(g->read_half(racer + 0x328u));
    flags = old & 0xFFFFFFFBu;
    g->write_word(racer + 0x31Cu, flags);
    if ((int32_t)sx <= 0) {
        *v0 = old;
        return 1;
    }
    lim = sext16(g->read_half(0x80079258u));
    if (!((int32_t)sx < (int32_t)lim)) {
        *v0 = 0u;
        return 1;
    }
    sy = sext16(g->read_half(racer + 0x32Au));
    if ((int32_t)sy <= 0) {
        *v0 = 1u;
        return 1;
    }
    lim = sext16(g->read_half(0x8007925Au));
    *v0 = flags | 4u;
    if ((int32_t)sy < (int32_t)lim)
        g->write_word(racer + 0x31Cu, flags | 4u);
    return 1;
}

/* EXE 0x80051ED0 SpriteDraw2D(desc, x, y, colour; ot on the stack): SpritePacketBuild(desc, 0, points, colour, ot) with the two halves
 * x / y stored in the callee's frame (sp - 16) as the points. v0 = 0. The stack word `ot` is read first. Declines like
 * SpritePacketBuild (the two halves are put back). */
int mmr_sprite_draw_2d(const MmrGuest* g, uint32_t sp, uint32_t desc, uint32_t x, uint32_t y, uint32_t colour, uint32_t* v0)
{
    uint32_t ot = g->read_word(sp + 16u), pts = sp - 40u + 24u;
    uint32_t ox = g->read_half(pts), oy = g->read_half(pts + 2u);
    g->write_half(pts, (uint16_t)x);
    g->write_half(pts + 2u, (uint16_t)y);
    if (!mmr_sprite_packet_build(g, desc, 0u, pts, colour, ot, v0)) {
        g->write_half(pts + 2u, (uint16_t)oy);
        g->write_half(pts, (uint16_t)ox);
        return 0;
    }
    return 1;
}

/* EXE 0x800246D0 ModelKeyBlend(p, t): walks the key stream at p, which ends at the word 0x80008000: per record three (u16 a, s16 b)
 * pairs give a + ((t * (b - a)) >> 12) (the product's low 32 bits), then the list of s16 offsets (up to 0x7FFF, relative to the
 * address of the first offset) each take the three halves as the half at base + offset and the two after it; a second 0x7FFF, when
 * there is one, is skipped. v0 = 0x80008000. Declines (stores undone) on a stream that does not end within the walk limit. */
int mmr_model_key_blend(const MmrGuest* g, uint32_t p, uint32_t t, uint32_t* v0)
{
    uint32_t outer = 0u, stores = 0u;
    b13_log_reset();
    while (g->read_word(p) != 0x80008000u) {
        uint32_t k[3], a2, b, base, idx, i;
        if (++outer > MMR_B14_WALK_MAX)
            goto fail;
        for (i = 0u; i < 3u; ++i) {
            a2 = g->read_half(p);
            p += 2u;
            b = sext16(g->read_half(p));
            k[i] = a2 + sra12(mul_lo(t, b - sext16(a2)));
            p += 2u;
            if (i == 2u)
                idx = g->read_half(p);
        }
        base = p;
        if (sext16(g->read_half(p)) != 0x7FFFu) {
            for (;;) {
                uint32_t addr = base + sext16(idx);
                if (stores + 3u > MMR_B14_LOG_MAX)
                    goto fail;
                stores += 3u;
                p += 2u;
                b13_st(g, addr, 2u, k[0]);
                b13_st(g, addr + 2u, 2u, k[1]);
                b13_st(g, addr + 4u, 2u, k[2]);
                idx = g->read_half(p);
                if (sext16(idx) == 0x7FFFu)
                    break;
            }
        }
        p += 2u;
        if (sext16(g->read_half(p)) == 0x7FFFu)
            p += 2u;
    }
    *v0 = 0x80008000u;
    return 1;
fail:
    b13_undo(g);
    return 0;
}

/* EXE 0x8001AC78 PathEval(p, out, out2): a cubic curve through the 36-byte segments of the table [p + 12]: p's word is the segment
 * (>> 12) and a 10-bit parameter t ((word & 0xFFF) >> 2). For each of the three axes k (halves +0 / +8 / +16 / +24 of the
 * segment + 4, then +2 per axis): out[k] = h0 + ((h16 * (t^3 >> 14) + h24 * (t^2 >> 4) + h8 * (t << 6)) >> 16) and out2[k] = h8 +
 * ((h24 * (t << 6)) >> 15) + ((3 * (h16 * (t^2 >> 4))) >> 16) (the products' low 32 bits, h* signed halves). Every add / addi of the
 * original must not overflow, or the function declines (stores undone). v0 = the last h16 * (t^2 >> 4). */
/* The body shared with PathEvalDual (batch 16): `stride` is the key size (36 for PathEval, 68 for PathEvalDual) and `off` the byte offset of
 * the curve in the key (a3 of PathEvalDual, 0 for PathEval). Does not reset the store log: the caller does, so that a function calling it
 * twice (PathEvalPair) can undo both calls. */
static int path_eval_core(const MmrGuest* g, uint32_t p, uint32_t out, uint32_t out2, uint32_t stride, uint32_t off, uint32_t* v0)
{
    uint32_t w = g->read_word(p), t0 = (w & 0xFFFu) >> 2, seg = w >> 12, base = g->read_word(p + 12u), t8, t1, t2, k, a1 = out, a2 = out2, r = 0u;
    t8 = mul_lo(seg, stride);
    if (add_overflows(t8, base))
        return 0;
    t8 += base;
    if (add_overflows(t8, 4u))
        return 0;
    t8 += 4u;
    if (add_overflows(t8, off))
        return 0;
    t8 += off;
    t1 = mul_lo(t0, t0);
    t2 = (uint32_t)((int32_t)mul_lo(t1, t0) >> 14);
    t0 <<= 6;
    t1 = (uint32_t)((int32_t)t1 >> 4);
    for (k = 0u; k < 3u; ++k) {
        uint32_t t3, t5, t7, v;
        t3 = mul_lo(sext16(g->read_half(t8 + 16u)), t2);
        t5 = mul_lo(sext16(g->read_half(t8 + 24u)), t1);
        t7 = mul_lo(sext16(g->read_half(t8 + 8u)), t0);
        if (add_overflows(t3, t5))
            goto fail;
        v = t3 + t5;
        if (add_overflows(v, t7))
            goto fail;
        v += t7;
        t7 = sext16(g->read_half(t8));
        v = (uint32_t)((int32_t)v >> 16);
        if (add_overflows(v, t7))
            goto fail;
        v += t7;
        b13_st(g, a1, 4u, v);
        t3 = mul_lo(sext16(g->read_half(t8 + 16u)), t1);
        r = t3;
        t3 = t3 + t3 + r;
        t5 = mul_lo(sext16(g->read_half(t8 + 24u)), t0);
        t3 = (uint32_t)((int32_t)t3 >> 16);
        t7 = sext16(g->read_half(t8 + 8u));
        t5 = (uint32_t)((int32_t)t5 >> 15);
        t7 = t7 + t5 + t3;
        b13_st(g, a2, 4u, t7);
        if (add_overflows(t8, 2u) || add_overflows(a1, 4u) || add_overflows(a2, 4u))
            goto fail;
        t8 += 2u;
        a1 += 4u;
        a2 += 4u;
    }
    *v0 = r;
    return 1;
fail:
    b13_undo(g);
    return 0;
}

int mmr_path_eval(const MmrGuest* g, uint32_t p, uint32_t out, uint32_t out2, uint32_t* v0)
{
    b13_log_reset();
    return path_eval_core(g, p, out, out2, 36u, 0u, v0);
}

/* GAME.BIN 0x800B7EB0 GhostInit(a, b, n): sets up two ghost buffers. The word 0x80065A2C = (u16 b+2 * 1000 * (the high nibble of the
 * byte 0x80079278)) / 100 (the original's multiplicative inverse); a+4 loses bit 16 and its low half becomes n - 8; u16 a+2 = (n - 8)
 * / 10; u16 a+0 = 0; words 0x800BF9B0 / 0x800BF9B4 = a / b and 0x800BF9B8 = the percentage; b+4 loses bit 16 and u16 b+0 = 0. v0 =
 * 0x800C0000. */
uint32_t mmr_ghost_init(const MmrGuest* g, uint32_t a, uint32_t b, uint32_t n)
{
    uint32_t x = (uint32_t)g->read_byte(0x80079278u) >> 4, p, hi, a3, v, q, h2;
    p = mul_lo(g->read_half(b + 2u), x * 1000u);
    hi = (uint32_t)(((int64_t)(int32_t)p * (int64_t)0x51EB851F) >> 32);
    a3 = (uint32_t)((int32_t)hi >> 4) - (uint32_t)((int32_t)p >> 31);
    g->write_word(0x80065A2Cu, a3);
    v = g->read_word(a + 4u);
    n -= 8u;
    v &= 0xFFFEFFFFu;
    g->write_word(a + 4u, v);
    g->write_half(a + 4u, (uint16_t)n);
    q = n & 0xFFFFu;
    h2 = (uint32_t)(((uint64_t)q * 0xCCCCCCCDull) >> 32);
    g->write_half(a, 0u);
    g->write_word(0x800BF9B0u, a);
    g->write_word(0x800BF9B4u, b);
    g->write_half(a + 2u, (uint16_t)(h2 >> 3));
    v = g->read_word(b + 4u);
    g->write_word(0x800BF9B8u, a3);
    g->write_half(b, 0u);
    g->write_word(b + 4u, v & 0xFFFEFFFFu);
    return 0x800C0000u;
}

#define MMR_CAP_TABLE_A 0x80085710u      /* GAME.BIN jump tables of RacerChargeLevelCap: by the record's mode byte, five targets each */
#define MMR_CAP_TABLE_B 0x80085728u
#define MMR_CAP_TO_2    0x800B3CD0u
#define MMR_CAP_TO_3    0x800B3CFCu
#define MMR_CAP_TO_4    0x800B3D74u
#define MMR_CAP_RETURN  0x800B3D9Cu      /* the plain return the cases jump to when nothing is cut */

/* GAME.BIN 0x800B3C60 RacerChargeLevelCap(racer, alt): the charge level (bits 8..10 of word +0x2A0) first takes the value of bits
 * 0..2; then, by the mode byte (+0x50 of the 48-byte record 0x80065A0C + 48 u16 racer+0x336) through the jump table A (alt = 0)
 * or B, a level of 3 / 4 / 5 or more is cut to 2 / 3 / 4. v0: 0x80080000 for a mode of 5 or more, 0xFFFFF8FF when nothing is cut,
 * else the new word (a table entry that points at the plain return 0x800B3D9C leaves v0 = that address). Declines (store undone) on a jump-table target the original has no case for. */
int mmr_racer_charge_level_cap(const MmrGuest* g, uint32_t racer, uint32_t alt, uint32_t* v0)
{
    uint32_t w = g->read_word(racer + 0x2A0u), ch, mode, target, need, val, cur;
    b13_log_reset();
    b13_st(g, racer + 0x2A0u, 4u, (w & 0xFFFFF8FFu) | ((w & 7u) << 8));
    ch = g->read_half(racer + 0x336u);
    mode = g->read_byte(ch * 48u + MMR_CHAR_TABLE + 0x50u);
    if (mode >= 5u) {
        *v0 = 0x80080000u;
        return 1;
    }
    target = g->read_word((alt != 0u ? MMR_CAP_TABLE_B : MMR_CAP_TABLE_A) + 4u * mode);
    if (target == MMR_CAP_TO_2) {
        need = 3u;
        val = 0x200u;
    } else if (target == MMR_CAP_TO_3) {
        need = 4u;
        val = 0x300u;
    } else if (target == MMR_CAP_TO_4) {
        need = 5u;
        val = 0x400u;
    } else if (target == MMR_CAP_RETURN) {
        *v0 = target;                                /* v0 is the loaded target: the jump goes to the return */
        return 1;
    } else {
        b13_undo(g);
        return 0;
    }
    cur = g->read_word(racer + 0x2A0u);
    if (((cur >> 8) & 7u) < need) {
        *v0 = 0xFFFFF8FFu;
        return 1;
    }
    *v0 = (cur & 0xFFFFF8FFu) | val;
    g->write_word(racer + 0x2A0u, *v0);
    return 1;
}

#define MMR_GPL_SF1 0x01A8003Eu          /* GPL, sf 1, lm 0 */

/* EXE 0x8001AE7C BspSegmentCross(out, p1, a, b): where the segment out..p1 (x, y, z words; out is read as the first point, the
 * result is stored over it) crosses the segment a..b in the plane. With dx / dy the deltas of b - a and the first segment:
 * cross = dy1 * dx2 - dy2 * dx1 (low 32 bits); with cross == 0 the fraction t is 0x800; else t = (num << 12) / (cross >> 12) or
 * (num / cross) >> 12 when num is out of +-0x80000 (num = (a.y - out.y) * dx1 - (a.x - out.x) * dy1, low 32 bits). The three
 * results are MAC + IR0 * IR through GPL (IR1..3 = the deltas of b - a in x / y / z, IR0 = t, MAC = a): out = a + t * (b - a) >> 12
 * with the GTE's saturation, stored from MAC1..3 after the command. v0 = t. Declines: every `sub` that would overflow, a zero
 * divisor (cross >> 12 == 0), INT_MIN / -1, and PGXP on. */
int mmr_bsp_segment_cross(const MmrGuest* g, uint32_t out, uint32_t p1, uint32_t a, uint32_t b, uint32_t* v0)
{
    uint32_t s1, s2, s0, s3, t0, t1, t2, t3, t4, t5, t6, t7, v, z1, z0;
    if (!gte_usable(g))
        return 0;
    s2 = g->read_word(a);
    v = g->read_word(b);
    if (sub_overflows(v, s2))
        return 0;
    t2 = v - s2;
    s1 = g->read_word(out + 4u);
    v = g->read_word(p1 + 4u);
    if (sub_overflows(v, s1))
        return 0;
    t1 = v - s1;
    t7 = mul_lo(t1, t2);
    s0 = g->read_word(a + 4u);
    v = g->read_word(b + 4u);
    if (sub_overflows(v, s0))
        return 0;
    t3 = v - s0;
    s3 = g->read_word(out);
    v = g->read_word(p1);
    if (sub_overflows(v, s3))
        return 0;
    t0 = v - s3;
    t5 = t7 - mul_lo(t3, t0);
    if (t5 == 0u) {
        t6 = 0x800u;
    } else {
        if (sub_overflows(s0, s1))
            return 0;
        t4 = mul_lo(s0 - s1, t0);
        if (sub_overflows(s2, s3))
            return 0;
        t4 -= mul_lo(s2 - s3, t1);
        if (sub_overflows(t4, 0x80000u))
            return 0;
        if ((int32_t)(t4 - 0x80000u) >= 0) {
            t5 = (uint32_t)((int32_t)t5 >> 12);
        } else {
            if (sub_overflows(t4, 0xFFF80000u))
                return 0;
            if ((int32_t)(t4 - 0xFFF80000u) < 0)
                t5 = (uint32_t)((int32_t)t5 >> 12);
            else
                t4 <<= 12;
        }
        if (!sdiv_checked(t4, t5, &t6))
            return 0;
    }
    z1 = g->read_word(b + 8u);
    z0 = g->read_word(a + 8u);
    if (sub_overflows(z1, z0))
        return 0;
    g->gte_mtc2(9u, t2);
    g->gte_mtc2(10u, t3);
    g->gte_mtc2(11u, z1 - z0);
    g->gte_mtc2(8u, t6);
    g->gte_mtc2(25u, s2);
    g->gte_mtc2(26u, s0);
    g->gte_mtc2(27u, z0);
    g->gte_cop2(MMR_GPL_SF1);
    g->write_word(out, g->gte_mfc2(25u));
    g->write_word(out + 4u, g->gte_mfc2(26u));
    g->write_word(out + 8u, g->gte_mfc2(27u));
    *v0 = t6;
    return 1;
}

/* ---- Batch 15: small setters / getters, pad and progress tables, the HUD panels on the 2D sprite, a path yaw ----------------------
 * Same conventions as batches 13 and 14: every int function returns 0 = declined (nothing written, GTE words and completion time as
 * they were) or 1 = done (*v0 = the original's v0); the uint32_t ones cannot decline. `sp` is the caller's stack pointer where the
 * original keeps data in its own frame or calls a C function that does (the dead stores of the frame, the saved ra and s registers,
 * are not reproduced, except the words a callee reads back). */

#define MMR_B15_COPY_MAX 16000u          /* words PrimTemplateCopy may copy before the C gives up (declined before any store) */
#define MMR_B15_TYPE_WALK_MAX 4000u      /* bytes ObjectTypeOfModule may look at before the C gives up (declined before any read) */
#define MMR_B15_CHAN_MAX 12000           /* message ids MessageChannelsInit may map before the C gives up (declined before any store) */

/* EXE 0x80052598 ObjectEnd(obj): a null object: v0 = 0; else bit 25 of the word +4 is set and v0 = 1. */
uint32_t mmr_object_end(const MmrGuest* g, uint32_t obj)
{
    if (obj == 0u)
        return 0u;
    g->write_word(obj + 4u, g->read_word(obj + 4u) | 0x02000000u);
    return 1u;
}

/* EXE 0x800525F8 ObjectStart(obj): a null object: nothing at all (v0 untouched, returns 0); else word +4 = (word & 0x07FFFFFF) |
 * 0x09000000 and v0 = that word (returns 1). */
int mmr_object_start(const MmrGuest* g, uint32_t obj, uint32_t* v0)
{
    uint32_t w;
    if (obj == 0u)
        return 0;
    w = (g->read_word(obj + 4u) & 0x07FFFFFFu) | 0x08000000u | 0x01000000u;
    g->write_word(obj + 4u, w);
    *v0 = w;
    return 1;
}

/* EXE 0x80048AE8 ClutRectGet(rect, clut, pos): the rectangle of a palette: halves +0 = (pos & 0x3F) << 4, +2 = (pos & 0xFFFF) >> 6,
 * +4 = 16 (colour mode (clut >> 7) & 3 = 0) or 256 (mode 1), +6 = 1; v0 = 1. Declines a null rectangle and a mode of 2 or 3 (the
 * original's breaks). */
int mmr_clut_rect_get(const MmrGuest* g, uint32_t rect, uint32_t clut, uint32_t pos, uint32_t* v0)
{
    uint32_t mode = (clut >> 7) & 3u;
    if (rect == 0u || mode >= 2u)
        return 0;
    g->write_half(rect, (uint16_t)((pos & 0x3Fu) << 4));
    g->write_half(rect + 2u, (uint16_t)((pos & 0xFFFFu) >> 6));
    g->write_half(rect + 4u, mode == 0u ? 16u : 256u);
    g->write_half(rect + 6u, 1u);
    *v0 = 1u;
    return 1;
}

/* EXE 0x800489E8 ColourScale7(p, q, s): the three bytes at p (read first) become (byte * s) >> 7 (arithmetic, low 32 bits of the
 * product, stored as bytes); the three bytes at q (stored after) all become (s * s) >> 7 (logical). v0 = that value. */
uint32_t mmr_colour_scale7(const MmrGuest* g, uint32_t p, uint32_t q, uint32_t s)
{
    uint32_t r = mul_lo(g->read_byte(p), s), gr = mul_lo(g->read_byte(p + 1u), s), b = mul_lo(g->read_byte(p + 2u), s), sq = mul_lo(s, s) >> 7;
    g->write_byte(p, (uint8_t)((int32_t)r >> 7));
    g->write_byte(p + 1u, (uint8_t)((int32_t)gr >> 7));
    g->write_byte(p + 2u, (uint8_t)((int32_t)b >> 7));
    g->write_byte(q, (uint8_t)sq);
    g->write_byte(q + 1u, (uint8_t)sq);
    g->write_byte(q + 2u, (uint8_t)sq);
    return sq;
}

/* EXE 0x80048940 PrimTemplateCopy(src, dst, bytes, mode): copies bytes / 4 words (forward, each load before its store), then: mode 1:
 * half dst+22 += 0x40, mode 2: half dst+14 += 0x40 and half dst+22 = (half & 0xFF9F) | 0x40 (v0 = that); any other mode, and mode 1
 * after its add: word dst+4 = (word & 0x1EFFFD9F) | 0xE1000240 (v0 = that). Declines (before any store) a copy of more than the limit. */
int mmr_prim_template_copy(const MmrGuest* g, uint32_t src, uint32_t dst, uint32_t bytes, uint32_t mode, uint32_t* v0)
{
    uint32_t words = bytes >> 2, i, v;
    if (words > MMR_B15_COPY_MAX)
        return 0;
    for (i = 0u; i < words; ++i)
        g->write_word(dst + 4u * i, g->read_word(src + 4u * i));
    if (mode == 1u) {
        g->write_half(dst + 22u, (uint16_t)(g->read_half(dst + 22u) + 0x40u));
    } else if (mode == 2u) {
        g->write_half(dst + 14u, (uint16_t)(g->read_half(dst + 14u) + 0x40u));
        v = (g->read_half(dst + 22u) & 0xFF9Fu) | 0x40u;
        g->write_half(dst + 22u, (uint16_t)v);
        *v0 = v;
        return 1;
    }
    v = (g->read_word(dst + 4u) & 0x1EFFFD9Fu) | 0xE1000240u;
    g->write_word(dst + 4u, v);
    *v0 = v;
    return 1;
}

#define MMR_UI_COLOUR_TABLE 0x80063674u  /* jump table of UiColourGet: six code addresses */

/* EXE 0x8002CC6C UiColourGet(i): a pointer to a colour record: i >= 6: 0x80068B10; else the code address from the jump table picks
 * one of 0x80068B2C, 0x800657DC, 0x800657E0, 0x800657D8, 0x80068B28 (the table's last two entries are the same) or the default
 * 0x80068B10. Declines a table entry the original has no case for. */
int mmr_ui_colour_get(const MmrGuest* g, uint32_t i, uint32_t* v0)
{
    uint32_t t;
    if (i >= 6u) {
        *v0 = 0x80068B10u;
        return 1;
    }
    t = g->read_word(MMR_UI_COLOUR_TABLE + (i << 2));
    switch (t) {
    case 0x8002CC94u: *v0 = 0x80068B2Cu; return 1;
    case 0x8002CCA0u: *v0 = 0x800657DCu; return 1;
    case 0x8002CCACu: *v0 = 0x800657E0u; return 1;
    case 0x8002CCB8u: *v0 = 0x800657D8u; return 1;
    case 0x8002CCC4u: *v0 = 0x80068B28u; return 1;
    case 0x8002CCD0u: *v0 = 0x80068B10u; return 1;
    default: return 0;
    }
}

#define MMR_PAD_MAP_COUNT   0x800764DCu  /* u16: entries in the pad maps */
#define MMR_PAD_MAP_TYPES   0x800764E8u  /* 4 bytes per port: {u16 flag, u16 type} (9 records) */
#define MMR_PAD_MAP_WORDS   0x80076518u  /* words, one per entry (9 + 1 slots cleared) */
#define MMR_PAD_MAP_BYTES   0x80076488u  /* bytes, one per entry (= the player port table) */

/* EXE 0x8002E598 PadMapsReset(value): the entry count (u16 0x800764DC) = 0; the first half of the nine 4-byte port records from
 * 0x800764E8 = 0; the nine words from 0x80076518 = value; the half 0x8007653C = 0xFFFF and the word 0x80076540 (the connected mask) =
 * 0. v0 = 0x80070000. */
uint32_t mmr_pad_maps_reset(const MmrGuest* g, uint32_t value)
{
    uint32_t i;
    g->write_half(MMR_PAD_MAP_COUNT, 0u);
    for (i = 0u; i < 9u; ++i)
        g->write_half(MMR_PAD_MAP_TYPES + 32u - 4u * i, 0u);
    for (i = 0u; i < 9u; ++i)
        g->write_word(MMR_PAD_MAP_WORDS + 32u - 4u * i, value);
    g->write_half(0x8007653Cu, 0xFFFFu);
    g->write_word(0x80076540u, 0u);
    return 0x80070000u;
}

/* EXE 0x8002E5F8 PadMapAdd(value, port): the half 0x800764E8 + 4 (port & 0xFFFF) = 1; with n = the entry count (u16 0x800764DC): word
 * 0x80076518 + 4 n = value and byte 0x80076488 + n = port; the count is read again, +1, stored. v0 = the new count (16 bits). */
uint32_t mmr_pad_map_add(const MmrGuest* g, uint32_t value, uint32_t port)
{
    uint32_t n, c;
    g->write_half(MMR_PAD_MAP_TYPES + ((port & 0xFFFFu) << 2), 1u);
    n = g->read_half(MMR_PAD_MAP_COUNT);
    g->write_word(MMR_PAD_MAP_WORDS + (n << 2), value);
    g->write_byte(MMR_PAD_MAP_BYTES + n, (uint8_t)port);
    c = g->read_half(MMR_PAD_MAP_COUNT) + 1u;
    g->write_half(MMR_PAD_MAP_COUNT, (uint16_t)c);
    return c & 0xFFFFu;
}

/* EXE 0x8002E658 PadMultitapPresent(second): 1 when the byte at 0x80076498 + k (k = 0, or 34 when `second` is not 0) is 0 and the byte
 * after it is 0x80; else 0. */
uint32_t mmr_pad_multitap_present(const MmrGuest* g, uint32_t second)
{
    uint32_t k = second != 0u ? 34u : 0u;
    if (g->read_byte(0x80076498u + k) != 0u)
        return 0u;
    return g->read_byte(0x80076498u + k + 1u) == 0x80u ? 1u : 0u;
}

/* EXE 0x8002E87C PadMultitapFlagSet(port, on): bit (s16 port & 31) of the byte 0x800765CA is set (on & 0xFF not 0) or cleared; v0 = the
 * bit mask (1 << n), or its complement when cleared. */
uint32_t mmr_pad_multitap_flag_set(const MmrGuest* g, uint32_t port, uint32_t on)
{
    uint32_t bit = 1u << (sext16(port) & 31u), v = g->read_byte(0x800765CAu);
    if ((on & 0xFFu) != 0u) {
        g->write_byte(0x800765CAu, (uint8_t)(v | bit));
        return bit;
    }
    g->write_byte(0x800765CAu, (uint8_t)(v & ~bit));
    return ~bit;
}

/* EXE 0x8002E920 PadPortSlotByte(i): the byte 0x800657EC + (the byte 0x80076488 + i). */
uint32_t mmr_pad_port_slot_byte(const MmrGuest* g, uint32_t i)
{
    return g->read_byte(0x800657ECu + g->read_byte(0x80076488u + i));
}

/* EXE 0x80048864 BackgroundSet(on, r, g, b): the two background records at 0x8007924C (+0x2100 / +0x4C are `on == 1`); the colour
 * bytes r g b at +0x4C + 0x34 + 25.. and 0x8007B334 + 25..; bytes +0x30 = b, +0x31 = 128; the word +0x2C = (word & ~0x200) | ((on & 1)
 * << 9), then bytes +0x2E = r, +0x2F = g. v0 = that word. */
uint32_t mmr_background_set(const MmrGuest* g, uint32_t on, uint32_t r, uint32_t gr, uint32_t b)
{
    const uint32_t t = 0x8007924Cu;
    uint32_t flag = (on & 0xFFu) == 1u ? 1u : 0u, w;
    g->write_byte(t + 0x2100u, (uint8_t)flag);
    g->write_byte(t + 0x4Cu, (uint8_t)flag);
    g->write_byte(t + 52u + 25u, (uint8_t)r);
    g->write_byte(t + 52u + 26u, (uint8_t)gr);
    g->write_byte(t + 52u + 27u, (uint8_t)b);
    g->write_byte(t + 8424u + 25u, (uint8_t)r);
    g->write_byte(t + 8424u + 26u, (uint8_t)gr);
    g->write_byte(t + 8424u + 27u, (uint8_t)b);
    g->write_byte(t + 49u, 128u);
    w = g->read_word(t + 44u);
    g->write_byte(t + 48u, (uint8_t)b);
    w = (w & 0xFFFFFDFFu) | ((on & 1u) << 9);
    g->write_word(t + 44u, w);
    g->write_byte(t + 46u, (uint8_t)r);
    g->write_byte(t + 47u, (uint8_t)gr);
    return w;
}

/* EXE 0x8004296C ProgressGet and 0x80042B0C ProgressAnyCharacter: the 2-bit progress flags kept per profile in the state block (0x80065A0C +
 * 1080 profile + 144 mode + 12 character, words +0x3C4 / +0x3C8 / +0x3CC for the circuits 0..15 / 16..31 / 32+, two bits per circuit). */
#define MMR_PROGRESS_BASE 0x80065A0Cu

static uint32_t progress_flags(const MmrGuest* g, uint32_t addr, uint32_t circuit)
{
    if ((int32_t)circuit < 16)
        return (g->read_word(addr + 0x3C4u) >> ((circuit << 1) & 31u)) & 3u;
    if ((int32_t)circuit < 32)
        return (g->read_word(addr + 0x3C8u) >> (((circuit - 16u) << 1) & 31u)) & 3u;
    return (g->read_word(addr + 0x3CCu) >> (((circuit - 32u) << 1) & 31u)) & 3u;
}

/* EXE 0x8004296C ProgressGet(circuit, profile, player, mode) (all s16): the flags of the circuit for the character of the player
 * (word +0x24 of the 48-byte player record at 0x80065A0C). */
uint32_t mmr_progress_get(const MmrGuest* g, uint32_t circuit, uint32_t profile, uint32_t player, uint32_t mode)
{
    uint32_t chr = g->read_word(MMR_PROGRESS_BASE + sext16(player) * 48u + 0x24u);
    return progress_flags(g, MMR_PROGRESS_BASE + chr * 12u + sext16(mode) * 144u + sext16(profile) * 1080u, sext16(circuit));
}

/* EXE 0x80042B0C ProgressAnyCharacter(circuit, profile, mode): the OR of the flags of the 12 characters. */
uint32_t mmr_progress_any_character(const MmrGuest* g, uint32_t circuit, uint32_t profile, uint32_t mode)
{
    uint32_t i, acc = 0u;
    for (i = 0u; i < 12u; ++i)
        acc |= progress_flags(g, MMR_PROGRESS_BASE + i * 12u + sext16(mode) * 144u + sext16(profile) * 1080u, sext16(circuit));
    return acc;
}

/* EXE 0x8002A4B0 MarkerForDistance(d): the marker table (pointer word 0x80065570, 20-byte records, count byte 0x80065574): null:
 * 0; else the last record whose key (word +12, low 24 bits) is not above d, looking at records 1 .. count - 2 only (record 0 when
 * none). The original's error call after 10000 turns cannot be reached (at most 253). */
uint32_t mmr_marker_for_distance(const MmrGuest* g, uint32_t d)
{
    uint32_t table = g->read_word(0x80065570u), best, n, i;
    if (table == 0u)
        return 0u;
    best = table;
    n = (uint32_t)g->read_byte(0x80065574u) - 1u;
    for (i = 1u; (int32_t)i < (int32_t)n; ++i) {
        uint32_t rec = best + 20u;
        if (d < (g->read_word(rec + 12u) & 0x00FFFFFFu))
            return best;
        best = rec;
    }
    return best;
}

/* EXE 0x8002A864 ObjectTypeOfModule(kind, from): the first i from `from` (signed, up to 67) whose signed byte at 0x800655A8 + i
 * equals kind, else 68. Only reads memory; declines when the walk has gone on for the limit of 4000 turns without a match (the
 * original would run through up to two billion bytes). */
int mmr_object_type_of_module(const MmrGuest* g, uint32_t kind, uint32_t from, uint32_t* v0)
{
    uint32_t i, turns = 0u;
    for (i = from; (int32_t)i < 68; ++i) {
        if (sext8(g->read_byte(0x800655A8u + i)) == kind) {
            *v0 = i;
            return 1;
        }
        if (++turns >= MMR_B15_TYPE_WALK_MAX && (int32_t)(i + 1u) < 68)
            return 0;
    }
    *v0 = 68u;
    return 1;
}

/* EXE 0x80039A28 CharEntry28Ptr(out, i): the word 0x8006828C null: nothing is stored, v0 = i << 3; else out = table + 28 i = v0. */
uint32_t mmr_char_entry28_ptr(const MmrGuest* g, uint32_t out, uint32_t i)
{
    uint32_t t = g->read_word(0x8006828Cu);
    if (t == 0u)
        return i << 3;
    t += i * 28u;
    g->write_word(out, t);
    return t;
}

/* EXE 0x80039510 CharEntryTableAt(racer, i): the entry table pointer (word +0x234 of the model record 0x80076664 + 616 byte
 * racer+0x334) + 28 i; 0 when the table is null. */
uint32_t mmr_char_entry_table_at(const MmrGuest* g, uint32_t racer, uint32_t i)
{
    uint32_t t = g->read_word((uint32_t)g->read_byte(racer + 0x334u) * 616u + 0x80076664u + 0x234u);
    return t == 0u ? 0u : t + i * 28u;
}

/* EXE 0x800252AC MessageChannelsInit(): the 15 channel records at 0x80064FB0 (count word at +8 of the record, list head +4): every
 * list head = 0; the message id table (bytes at 0x80074FEC) gets the channel number for the ids from the highest count seen so far
 * up to this channel's count. v0 = 0. Declines (before any store) a count above the limit (the original would write that many
 * bytes). */
int mmr_message_channels_init(const MmrGuest* g, uint32_t* v0)
{
    uint32_t c, id = 0u;
    int32_t most = 0;
    for (c = 0u; c < 15u; ++c)
        if ((int32_t)g->read_word(0x80064FB8u + 8u * c) > most)
            most = (int32_t)g->read_word(0x80064FB8u + 8u * c);
    if (most > MMR_B15_CHAN_MAX)
        return 0;
    for (c = 0u; c < 15u; ++c) {
        g->write_word(0x80064FB4u + 8u * c, 0u);
        if ((int32_t)id < (int32_t)g->read_word(0x80064FB8u + 8u * c)) {
            do {
                g->write_byte(0x80074FECu + id, (uint8_t)c);
                ++id;
            } while ((int32_t)id < (int32_t)g->read_word(0x80064FB8u + 8u * c));
        }
    }
    *v0 = 0u;
    return 1;
}

/* GAME.BIN 0x800A2D7C EliminationCounterReset(): byte 0x800BDF34 = 0; v0 = 0x800C0000. */
uint32_t mmr_elimination_counter_reset(const MmrGuest* g)
{
    g->write_byte(0x800BDF34u, 0u);
    return 0x800C0000u;
}

/* EXE 0x80033294 HitAreaEnd(area): word +0 = (word | 0x400) & ~0x200; v0 = that word. */
uint32_t mmr_hit_area_end(const MmrGuest* g, uint32_t area)
{
    uint32_t w = (g->read_word(area) | 0x400u) & 0xFFFFFDFFu;
    g->write_word(area, w);
    return w;
}

/* EXE 0x80033C54 AiHopJumpSpeed(): v0 = -2560 (a constant). */
uint32_t mmr_ai_hop_jump_speed(void)
{
    return 0xFFFFF600u;
}

/* EXE 0x80024654 ModelKeyBlendAt(model, t): ModelKeyBlend(model + word +44, t); declines like it. */
int mmr_model_key_blend_at(const MmrGuest* g, uint32_t model, uint32_t t, uint32_t* v0)
{
    return mmr_model_key_blend(g, model + g->read_word(model + 44u), t, v0);
}

/* EXE 0x8002848C PathYawGet(state, out, ang): PathEval(state, out, frame words sp - 32), then (when ang is not null) halves ang +0 /
 * +2 = 0 and ang +4 = Atan2(frame word 0, frame word 1) + 2048; v0 = the half +36 of the segment (word[state] >> 12 arithmetic) of
 * the table [state + 12] + 36 * segment. Declines like PathEval and Atan2 (stores undone). */
int mmr_path_yaw_get(const MmrGuest* g, uint32_t sp, uint32_t state, uint32_t out, uint32_t ang, uint32_t* v0)
{
    uint32_t tmp = sp - 48u + 16u, r, a, seg;
    if (!mmr_path_eval(g, state, out, tmp, &r))
        return 0;
    if (ang != 0u) {
        b13_st(g, ang, 2u, 0u);
        b13_st(g, ang + 2u, 2u, 0u);
        if (!mmr_atan2(g, g->read_word(tmp), g->read_word(tmp + 4u), &a)) {
            b13_undo(g);
            return 0;
        }
        b13_st(g, ang + 4u, 2u, a + 2048u);
    }
    seg = (uint32_t)((int32_t)g->read_word(state) >> 12);
    *v0 = g->read_half(g->read_word(state + 12u) + seg * 36u + 36u);
    return 1;
}

/* The HUD functions call SpriteDraw2D (and SpritePacketBuild) several times; a call that declines after earlier ones built their packets
 * must leave no trace. The nested C functions write through a copy of the guest whose writers log (and then store) every write, so
 * b13_undo puts everything back. The log holds 3300 stores; the functions below make at most about 60 per call of their callees and are
 * bounded (8 and 93 calls). */
static const MmrGuest* g_b15_base;
static MmrGuest g_b15_logged;

static void b15_log_word(uint32_t a, uint32_t v)
{
    b13_st(g_b15_base, a, 4u, v);
}

static void b15_log_half(uint32_t a, uint16_t v)
{
    b13_st(g_b15_base, a, 2u, v);
}

static void b15_log_byte(uint32_t a, uint8_t v)
{
    b13_st(g_b15_base, a, 1u, v);
}

static const MmrGuest* b15_logging_guest(const MmrGuest* g)
{
    if (g->write_word == b15_log_word)               /* already a logging copy (a batch 16 function calling another one): keep its log */
        return g;
    b13_log_reset();
    g_b15_base = g;
    g_b15_logged = *g;
    g_b15_logged.write_word = b15_log_word;
    g_b15_logged.write_half = b15_log_half;
    g_b15_logged.write_byte = b15_log_byte;
    return &g_b15_logged;
}

#define MMR_HUD_SHEETS  0x800BDE60u      /* word: the base of the HUD sprite descriptors (28 bytes each) */

/* One SpriteDraw2D call of the HUD functions: the stack word `ot` (frame sp + 16) is 0. False = declined. */
static int hud_sprite(const MmrGuest* lg, uint32_t sp, uint32_t desc, uint32_t x, uint32_t y, uint32_t colour)
{
    uint32_t v;
    lg->write_word(sp + 16u, 0u);
    return mmr_sprite_draw_2d(lg, sp, desc, x, y, colour, &v);
}

/* GAME.BIN 0x8009AAA8 HudSpriteShadow(x, y, desc): SpriteDraw2D(desc, x, y, colour 0x800BDD88) and again at (x + 1, y + 1) with the
 * colour 0x800BDD8C; v0 = y + the s16 +10 of the descriptor + 1. `sp` is the caller's. Declines like SpriteDraw2D (stores undone). */
int mmr_hud_sprite_shadow(const MmrGuest* g, uint32_t sp, uint32_t x, uint32_t y, uint32_t desc, uint32_t* v0)
{
    const MmrGuest* lg = b15_logging_guest(g);
    uint32_t hsp = sp - 40u;
    if (!hud_sprite(lg, hsp, desc, x, y, 0x800BDD88u) || !hud_sprite(lg, hsp, desc, x + 1u, y + 1u, 0x800BDD8Cu)) {
        b13_undo(g);
        return 0;
    }
    *v0 = y + sext16(g->read_half(desc + 10u)) + 1u;
    return 1;
}

/* GAME.BIN 0x80098E64 HudRacerPanel(racer, x, y, flag): the panel of a racer: up to nine SpriteDraw2D calls (portrait, the item badge and
 * plate or the character plate, the label, the charge dots) picked by the race mode word 0x80065A10, the racer's item word +0x2A0 and
 * the flag byte; every word the original keeps in its frame is a local here, the sheet pointer word 0x800BDE60 is read where the
 * original reads it. v0 = y. Declines like SpriteDraw2D (stores undone). */
int mmr_hud_racer_panel(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t x, uint32_t y, uint32_t flag, uint32_t* v0)
{
    const MmrGuest* lg = b15_logging_guest(g);
    uint32_t hsp = sp - 88u, mode = g->read_word(0x80065A10u), t0 = 0u, w, s5 = 0u, flag8 = flag & 0xFFu, small, s1, s2, s7, a1, a2, t36, t40;
    uint32_t desc28, desc32, fp, i, half;
    if (((mode >> 6) & 7u) == 0u)
        t0 = ((mode >> 9) & 0xFu) < 3u ? 0u : 1u;
    w = g->read_word(racer + 0x2A0u);
    if (((w >> 21) & 7u) != 0u)
        s5 = ((w >> 19) & 1u) ^ 1u;
    small = ((w >> 11) & 3u) == 0u ? 1u : 0u;
    a2 = g->read_byte(racer + 0x334u);
    if (flag8 != 0u) {
        s1 = 22u;
        s2 = 11u;
        t36 = 0u;
        t40 = 29u;
        a1 = sext8(g->read_byte(0x800BDDC0u + a2)) + 6u;
    } else {
        s1 = 27u;
        s2 = 0xFFFFFFE2u;
        t36 = 0xFFFFFFDFu;
        t40 = 0xFFFFFFBEu;
        a1 = sext8(g->read_byte(0x800BDDCCu + a2)) - 68u;
    }
    if (s5 != 0u) {
        desc28 = g->read_word(MMR_HUD_SHEETS) + s1 * 28u + (small != 0u ? 28u : 56u);
        desc32 = 0x80068B04u;
        fp = g->read_word(racer + 0x2A0u) & 0xFu;
        s7 = flag8 != 0u ? 25u : 0xFFFFFFBCu;
    } else {
        desc32 = 0x800BDDB8u;
        desc28 = g->read_word(MMR_HUD_SHEETS) + s1 * 28u;
        fp = g->read_word(racer + 0x2A0u) & 0xFu;
        s7 = flag8 != 0u ? 22u : 0xFFFFFFBCu;
    }
    if (!hud_sprite(lg, hsp, g->read_word(MMR_HUD_SHEETS) + a2 * 28u + 1316u, x + a1, y + (t0 != 0u ? 3u : 15u), 0x80068B04u))
        goto fail;
    if (s5 != 0u && small != 0u) {
        w = g->read_word(racer + 0x2A0u);
        if (!hud_sprite(lg, hsp, g->read_word(MMR_HUD_SHEETS) + ((w >> 8) & 7u) * 28u + 448u, x + s2 + 2u, y + 9u, 0x800BDDBCu))
            goto fail;
        if (!hud_sprite(lg, hsp, g->read_word(MMR_HUD_SHEETS) + s1 * 28u + 84u, x + t36, y, 0x80068B04u))
            goto fail;
    } else {
        half = g->read_byte(0x80065A0Cu + (uint32_t)g->read_half(racer + 0x336u) * 48u + 0x50u);
        if (!hud_sprite(lg, hsp, g->read_word(MMR_HUD_SHEETS) + ((half + 5u) >> 1) * 28u + 336u, x + s2, y + 9u, 0x800BDDB8u))
            goto fail;
    }
    if (s5 != 0u && small == 0u) {
        w = g->read_word(racer + 0x2A0u);
        if (!hud_sprite(lg, hsp, g->read_word(MMR_HUD_SHEETS) + ((w >> 8) & 7u) * 28u + 448u, x + s2 + 2u, y + 18u, 0x800BDDBCu))
            goto fail;
        if (!hud_sprite(lg, hsp, g->read_word(MMR_HUD_SHEETS) + s1 * 28u + 112u, x + t36 + (flag8 != 0u ? 3u : 0u), y + 17u, 0x80068B04u))
            goto fail;
    } else {
        half = g->read_byte(0x80065A0Cu + (uint32_t)g->read_half(racer + 0x336u) * 48u + 0x50u);
        if (!hud_sprite(lg, hsp, g->read_word(MMR_HUD_SHEETS) + ((half + 4u) >> 1) * 28u + 336u, x + s2, y + 18u, 0x800BDDB8u))
            goto fail;
    }
    if (!hud_sprite(lg, hsp, desc28, x + s7, y + 17u, desc32))
        goto fail;
    for (i = 0u; (int32_t)i < (int32_t)fp; ++i)
        if (!hud_sprite(lg, hsp, g->read_word(MMR_HUD_SHEETS) + 896u, x + t40 + 7u * i, y + 28u, 0x80068B04u))
            goto fail;
    *v0 = y;
    return 1;
fail:
    b13_undo(g);
    return 0;
}

/* GAME.BIN 0x80098878 HudScoreIcons(pos, sprite, iconA, iconB; rect, from, to on the stack): a row of icons at the s16 pair `pos`
 * (x, y): from the state word 0x80065A14 bits 25-29 icons are drawn, each one SpriteDraw2D of `sprite` at (x - 1, y - 2) and, when the
 * icon descriptor is not null, a SpritePacketBuild of it with the rectangle `rect`; icons below min(from, to) use iconA, those from
 * max(from, to) up iconB, those between blink between the two every 250 ms of ClockNow(1). x advances by the rectangle's half +4 + 2
 * per icon. When the rectangle is the record 0x800BDD5C two backdrop sprites are drawn first. The two descriptors are also stored in
 * the caller's argument home words (sp + 8 / + 12). v0 = 0 for no icons, else (icons drawn < min). `rect`, `from`, `to` are the stack arguments
 * (the caller's sp + 16 / + 20 / + 24). Declines like its callees (stores undone). `csp` is the caller's sp. */
int mmr_hud_score_icons(const MmrGuest* g, uint32_t csp, uint32_t pos, uint32_t sprite, uint32_t icon_a, uint32_t icon_b, uint32_t rect,
                        uint32_t from, uint32_t to, uint32_t* v0)
{
    const MmrGuest* lg = b15_logging_guest(g);
    uint32_t hsp = csp - 64u;
    uint32_t step, hi = from, lo = from, n, i, icon, clk, q, r, v;
    if ((int32_t)from < (int32_t)to)
        hi = to;
    if ((int32_t)to < (int32_t)from)
        lo = to;
    lg->write_word(csp + 8u, icon_a);
    lg->write_word(csp + 12u, icon_b);
    step = sext16(g->read_half(rect + 4u)) + 2u;                     /* read after the two home stores, as the original does */
    if (rect == 0x800BDD5Cu) {
        if (!hud_sprite(lg, hsp, g->read_word(MMR_HUD_SHEETS) + 1288u, sext16(g->read_half(pos)) - 1u, sext16(g->read_half(pos + 2u)) + 4u, 0x800BDD7Cu))
            goto fail;
        if (!hud_sprite(lg, hsp, g->read_word(MMR_HUD_SHEETS) + 1288u, sext16(g->read_half(pos)) + 104u, sext16(g->read_half(pos + 2u)) + 4u, 0x800BDD7Cu))
            goto fail;
    }
    v = g->read_half(pos) + 1u;
    r = g->read_half(pos + 2u) + 2u;
    lg->write_half(pos, (uint16_t)v);
    lg->write_half(pos + 2u, (uint16_t)r);
    n = (g->read_word(0x80065A14u) >> 25) & 0x1Fu;
    if (n == 0u) {
        *v0 = 0u;
        return 1;
    }
    i = 0u;
    for (;;) {
        if ((int32_t)i < (int32_t)lo) {
            icon = g->read_word(csp + 8u);
        } else if ((int32_t)i < (int32_t)hi) {
            (void)mmr_clock_now(g, 1u, &clk);
            q = (uint32_t)(((int64_t)(int32_t)clk * (int64_t)0x10624DD3) >> 32);
            q = (uint32_t)((int32_t)q >> 5) - (uint32_t)((int32_t)clk >> 31);
            r = clk - q * 500u;
            icon = (int32_t)r < 250 ? g->read_word(csp + 8u) : g->read_word(csp + 12u);
        } else {
            icon = g->read_word(csp + 12u);
        }
        if (!hud_sprite(lg, hsp, sprite, sext16(g->read_half(pos)) - 1u, sext16(g->read_half(pos + 2u)) - 2u, 0x800BDD7Cu))
            goto fail;
        if (icon != 0u) {
            lg->write_word(hsp + 16u, 0u);
            if (!mmr_sprite_packet_build(lg, icon, rect, pos, 0x80068B04u, 0u, &v))
                goto fail;
        }
        lg->write_half(pos, (uint16_t)(g->read_half(pos) + step));
        ++i;
        n = (g->read_word(0x80065A14u) >> 25) & 0x1Fu;
        if (!((int32_t)i < (int32_t)n))
            break;
    }
    *v0 = (int32_t)i < (int32_t)lo ? 1u : 0u;
    return 1;
fail:
    b13_undo(g);
    return 0;
}

#define MMR_RTPT_SF1   0x0280030u        /* RTPT, sf 1, lm 0 */
#define MMR_SPRITE_ROOM 0x80079254u      /* word: the ordering table size (+8 of the record 0x8007924C), compared with the write pointer */
#define MMR_OT_BIAS     0x80064C54u      /* three u16: the ordering table slot rule of SpriteDraw3D (base, mask, add), as in Sprite3D */

/* The tail of SpriteDraw3D (0x8001B5B8): the ordering table slot is ((depth >> 5) + a2s + u16 0x80064C58) & u16 0x80064C56 + u16
 * 0x80064C54 (every add checked), the slot goes to the frame word sp_c + 16, the sprite descriptor is the word [desc] and
 * SpriteQuadBuild(descriptor, 0, points = sp_c + 20, colour, slot) builds the quad. False = declined. */
static int sprite_draw3d_tail(const MmrGuest* lg, uint32_t sp_b, uint32_t desc, uint32_t colour, uint32_t a2s, uint32_t depth, uint32_t* v0)
{
    uint32_t sp_c, at, t0 = lg->read_half(MMR_OT_BIAS), t1 = lg->read_half(MMR_OT_BIAS + 2u), t2 = lg->read_half(MMR_OT_BIAS + 4u), d;
    if (add_overflows(sp_b, 0xFFFFFFECu))
        return 0;
    sp_c = sp_b - 20u;
    at = (uint32_t)((int32_t)depth >> 5);
    if (add_overflows(at, a2s))
        return 0;
    at += a2s;
    if (add_overflows(at, t2))
        return 0;
    at += t2;
    at &= t1;
    if (add_overflows(at, t0))
        return 0;
    at += t0;
    lg->write_word(sp_c + 16u, at);
    d = lg->read_word(desc);
    if (add_overflows(sp_c, 20u))
        return 0;
    return mmr_sprite_quad_build(lg, d, 0u, sp_c + 20u, colour, at, v0);
}

/* The billboard paths of SpriteDraw3D (0x8001B358): the point (the words desc+4 / +8 / +12 as x y z) goes through RTPS with DQB = 0 and
 * DQA = word desc+24; a depth (MAC3) of 0 or less leaves (v0 = MAC0); else the square of half-size (MAC0 >> 16) turned by the half desc+18
 * (the sine table 0x80017CC0, scaled by the two words 0x80064C5C / 0x80064C60) is stored as four (x, y) point pairs in the frame words
 * sp_b + 0 .. 15, and the tail runs with the depth. Returns 0 declined, 1 = *v0 set. */
static int sprite_draw3d_billboard(const MmrGuest* lg, uint32_t sp1, uint32_t desc, uint32_t colour, uint32_t a2s, uint32_t* v0)
{
    uint32_t t0 = lg->read_word(desc + 4u), t1 = lg->read_word(desc + 8u), t2 = lg->read_word(desc + 12u), t3 = lg->read_word(desc + 24u);
    uint32_t t4, t5, t6, t7, t8, t9, a3, mac0, v1, sp_b, at, sine = MMR_SIN_TABLE, ix;
    lg->gte_mtc2(0u, (t0 & 0xFFFFu) | (t1 << 16));
    lg->gte_mtc2(1u, t2);
    lg->gte_ctc2(28u, 0u);
    lg->gte_ctc2(27u, t3);
    lg->gte_cop2(MMR_RTPS_SF1);
    t8 = lg->read_word(0x80064C5Cu);
    t9 = lg->read_word(0x80064C60u);
    a3 = lg->gte_mfc2(27u);
    mac0 = lg->gte_mfc2(24u);
    v1 = lg->gte_mfc2(14u);
    if ((int32_t)a3 <= 0) {
        *v0 = mac0;
        return 1;
    }
    ix = (sext16(lg->read_half(desc + 18u)) << 1) & 0x1FFEu;
    t6 = sext16(lg->read_half(sine + ix));
    ix = (ix + 0x800u) & 0x1FFEu;
    t7 = sext16(lg->read_half(sine + ix));
    mac0 = (uint32_t)((int32_t)mac0 >> 16);
    t6 = sra12(mul_lo(mac0, t6));
    t7 = sra12(mul_lo(mac0, t7));
    t5 = (uint32_t)((int32_t)v1 >> 16);
    t4 = sext16(v1);
    t0 = sra12(mul_lo(t6, t8));
    if (add_overflows(sp1, 0xFFFFFFF0u))
        return 0;
    sp_b = sp1 - 16u;
    t1 = sra12(mul_lo(t6, t9));
    if (add_overflows(t4, t0))
        return 0;
    lg->write_half(sp_b + 4u, (uint16_t)(t4 + t0));
    if (sub_overflows(t4, t0))
        return 0;
    lg->write_half(sp_b + 8u, (uint16_t)(t4 - t0));
    t2 = sra12(mul_lo(t7, t8));
    if (sub_overflows(t5, t1))
        return 0;
    lg->write_half(sp_b + 2u, (uint16_t)(t5 - t1));
    if (add_overflows(t5, t1))
        return 0;
    lg->write_half(sp_b + 14u, (uint16_t)(t5 + t1));
    t3 = sra12(mul_lo(t7, t9));
    if (sub_overflows(t4, t2))
        return 0;
    lg->write_half(sp_b, (uint16_t)(t4 - t2));
    if (add_overflows(t4, t2))
        return 0;
    lg->write_half(sp_b + 12u, (uint16_t)(t4 + t2));
    if (sub_overflows(t5, t3))
        return 0;
    lg->write_half(sp_b + 6u, (uint16_t)(t5 - t3));
    if (add_overflows(t5, t3))
        return 0;
    at = t5 + t3;
    lg->write_half(sp_b + 10u, (uint16_t)at);
    return sprite_draw3d_tail(lg, sp_b, desc, colour, a2s, a3, v0);
}

/* The two RTPT paths (0x8001B52C): the point (t0 t1 t2) and the half-size (word desc+24) give the three vertices (x - r, y, z - r), (x - r,
 * y, z + r), (x + r, y, z - r) through RTPT, then (x + r, y, z + r) through RTPS; the four SXY words go to the frame words sp_b + 0 .. 12 and
 * the depth is the sum of the SZ1 .. SZ3 of the RTPT and the SZ2 after the RTPS, divided by 4. Every add / sub is checked. */
static int sprite_draw3d_rtpt(const MmrGuest* lg, uint32_t sp1, uint32_t desc, uint32_t colour, uint32_t a2s, uint32_t t0, uint32_t t1,
                              uint32_t t2, uint32_t* v0)
{
    uint32_t t3 = lg->read_word(desc + 24u), t4, t5, t6, t7, at, a3, sp_b, s1, s2, s3;
    t1 <<= 16;
    if (sub_overflows(t0, t3))
        return 0;
    t4 = (t0 - t3) & 0xFFFFu;
    if (add_overflows(t0, t3))
        return 0;
    t5 = (t0 + t3) & 0xFFFFu;
    if (sub_overflows(t2, t3))
        return 0;
    t6 = t2 - t3;
    if (add_overflows(t2, t3))
        return 0;
    t7 = t2 + t3;
    at = t4 | t1;
    lg->gte_mtc2(0u, at);
    lg->gte_mtc2(1u, t6);
    lg->gte_mtc2(2u, at);
    lg->gte_mtc2(3u, t7);
    at = t5 | t1;
    lg->gte_mtc2(4u, at);
    lg->gte_mtc2(5u, t6);
    lg->gte_cop2(MMR_RTPT_SF1);
    if (add_overflows(sp1, 0xFFFFFFF0u))
        return 0;
    sp_b = sp1 - 16u;
    lg->gte_mtc2(0u, at);
    lg->gte_mtc2(1u, t7);
    lg->write_word(sp_b, lg->gte_mfc2(12u));
    lg->write_word(sp_b + 4u, lg->gte_mfc2(13u));
    lg->write_word(sp_b + 8u, lg->gte_mfc2(14u));
    s1 = lg->gte_mfc2(17u);
    s2 = lg->gte_mfc2(18u);
    s3 = lg->gte_mfc2(19u);
    lg->gte_cop2(MMR_RTPS_SF1);
    if (add_overflows(s1, s2))
        return 0;
    a3 = s1 + s2;
    if (add_overflows(a3, s3))
        return 0;
    a3 += s3;
    at = lg->gte_mfc2(18u);
    lg->write_word(sp_b + 12u, lg->gte_mfc2(14u));
    if (add_overflows(a3, at))
        return 0;
    a3 += at;
    a3 = (uint32_t)((int32_t)a3 >> 2);
    return sprite_draw3d_tail(lg, sp_b, desc, colour, a2s, a3, v0);
}

/* EXE 0x8001B2B4 SpriteDraw3D(desc, colour, layer, matrix): a 3D sprite (billboard or flat quad) into the ordering table. `desc`: word +0 =
 * the sprite descriptor, words +4 / +8 / +12 = the position, halves +16 / +18 / +20 = the rotation, half +22 = the flags (low byte: a
 * billboard, one point projected with RTPS; with the high byte clear the camera matrix is set first, from `matrix` times the world matrix
 * 0x800702A0, or from 0x800702A0 alone when `matrix` is 0), word +24 = the size. With no low byte flag the sprite is a quad of four
 * points through RTPT / RTPS: the high byte set uses the current GTE matrix at the position, none builds the rotation matrix (RotMatrixYXZ,
 * times `matrix` when not 0, times 0x800702A0) with the position as its translation, sets it as the camera matrix and projects around the
 * origin. The ordering table slot is built from the average depth and 2 * `layer`. Nothing is built when the write pointer is within 40 bytes
 * of the table size word 0x80079254 (v0 untouched: returns 2). The frame words below the caller's `sp` (the saved a0 / a1 / a2 / a3, the
 * point pairs, the slot word) are written as the original writes them. v0 = SpriteQuadBuild's, or MAC0 when the depth is 0 or less
 * (billboards). Declines (everything undone: memory, GTE words and completion time) while PGXP is on, on any add / sub / addi of the original
 * that would trap, and where a callee declines (FixMul 6021 in RotMatrixYXZ, an overflow in SpriteQuadBuild). Returns 0 declined, 1 = *v0 set,
 * 2 = v0 left alone. */
int mmr_sprite_draw3d(const MmrGuest* g, uint32_t sp0, uint32_t desc, uint32_t colour, uint32_t layer, uint32_t matrix, uint32_t* v0)
{
    uint32_t t0, t1, t2, flags, a2s = layer << 1, sp1, sp2, a3 = matrix, tmp, r;
    const MmrGuest* lg;
    int ok;
    if (add_overflows(sp0, 0xFFFFFFFCu))
        return 0;
    sp1 = sp0 - 4u;
    t0 = g->read_word(MMR_SPRITE_ROOM);
    t1 = g->read_word(MMR_PRIM_PTR);
    if (add_overflows(t0, 0xFFFFFFD8u))
        return 0;
    t0 -= 40u;
    if (sub_overflows(t0, t1))
        return 0;
    t0 -= t1;
    if ((int32_t)t0 <= 0)
        return 2;
    if (!gte_usable(g))
        return 0;
    lg = b15_logging_guest(g);
    gte_mark(g);
    flags = lg->read_half(desc + 22u);
    lg->write_word(sp1 - 16u, desc);
    if ((flags & 0xFFu) != 0u) {
        lg->write_word(sp1 - 12u, colour);
        if ((flags & 0xFF00u) == 0u) {
            lg->write_word(sp1 - 8u, a2s);
            if (a3 == 0u) {
                if (add_overflows(sp1, 0xFFFFFFF0u))
                    goto fail;
                ok = camera_matrix_set_run(lg, sp1 - 16u, 0u, &r);
            } else {
                lg->write_word(sp1 - 4u, a3);
                if (add_overflows(sp1, 0xFFFFFFD0u))
                    goto fail;
                sp2 = sp1 - 48u;
                ok = mmr_matrix_mul(lg, sp2, a3, MMR_CAMERA_DEFAULT_MATRIX, &r) && camera_matrix_set_run(lg, sp2, sp2, &r);
            }
            if (!ok)
                goto fail;
            desc = lg->read_word(sp1 - 16u);
            colour = lg->read_word(sp1 - 12u);
            a2s = lg->read_word(sp1 - 8u);
        }
        ok = sprite_draw3d_billboard(lg, sp1, desc, colour, a2s, v0);
    } else {
        lg->write_word(sp1 - 12u, colour);
        if ((flags & 0xFF00u) != 0u) {
            t0 = lg->read_word(desc + 4u);
            t1 = lg->read_word(desc + 8u);
            t2 = lg->read_word(desc + 12u);
        } else {
            lg->write_word(sp1 - 8u, a2s);
            lg->write_word(sp1 - 4u, a3);
            if (add_overflows(sp1, 0xFFFFFFD0u))
                goto fail;
            sp2 = sp1 - 48u;
            t0 = lg->read_word(desc + 4u);
            t1 = lg->read_word(desc + 8u);
            t2 = lg->read_word(desc + 12u);
            lg->write_word(sp2 + 20u, t0);
            lg->write_word(sp2 + 24u, t1);
            lg->write_word(sp2 + 28u, t2);
            if (!mmr_rot_matrix_yxz(lg, sp2, sext16(lg->read_half(desc + 16u)), sext16(lg->read_half(desc + 18u)), sext16(lg->read_half(desc + 20u)), &r))
                goto fail;
            tmp = lg->read_word(sp2 + 44u);
            if (tmp != 0u && !mmr_matrix_mul(lg, sp2, sp2, tmp, &r))
                goto fail;
            if (!mmr_matrix_mul(lg, sp2, sp2, MMR_CAMERA_DEFAULT_MATRIX, &r) || !camera_matrix_set_run(lg, sp2, sp2, &r))
                goto fail;
            desc = lg->read_word(sp1 - 16u);
            colour = lg->read_word(sp1 - 12u);
            a2s = lg->read_word(sp1 - 8u);
            t0 = t1 = t2 = 0u;
        }
        ok = sprite_draw3d_rtpt(lg, sp1, desc, colour, a2s, t0, t1, t2, v0);
    }
    if (!ok)
        goto fail;
    return 1;
fail:
    gte_undo(g);
    b13_undo(g);
    return 0;
}

#define MMR_PROJ_RECORD  0x80076140u     /* the cull frustum record ProjectionSetup builds (SphereVisible reads it) */
#define MMR_PROJ_TABLE   0x800650A0u     /* 4 pairs of signed bytes: the corner signs of the frustum */
#define MMR_PROJ_FOV     0x80065098u     /* word: the field of view constant (its low half goes to +2 of the record) */
#define MMR_PROJ_SCALE   0x80064C5Cu     /* three words: the scale vector (also CameraMatrixSet's) */

/* Half of the signed half at addr, rounded towards zero (the original's `(h + (h >> 31)) >> 1` of the sign-extended half). */
static uint32_t half_over2(const MmrGuest* g, uint32_t addr)
{
    return (uint32_t)((int32_t)sext16(g->read_half(addr)) / 2);
}

/* |FixMul(a, b)| as ProjectionSetup computes it (the product twice, once to test its sign); false = the first argument is 6021 (decline). */
static int abs_fixmul(uint32_t a, uint32_t b, uint32_t* out)
{
    uint32_t r;
    if (!fixmul_ok(a))
        return 0;
    r = fixmul(a, b);
    *out = (int32_t)r < 0 ? 0u - r : r;
    return 1;
}

/* One entry of the angle table of the frustum record: sine (u16 half) and cosine halves of s3 + the Atan2 of the two scaled sizes,
 * then the tangent and FixMul(fov, tangent). `rec` = the offset of the three words / two halves in the record. */
static int proj_angle(const MmrGuest* lg, uint32_t s3, uint32_t x, uint32_t z, uint32_t rec_sin, uint32_t rec_tan, uint32_t rec_prod)
{
    uint32_t a, ang, tan, fov, prod;
    if (!mmr_atan2(lg, x, z, &a))
        return 0;
    ang = s3 + a;
    lg->write_half(rec_sin, lg->read_half(MMR_SIN_TABLE + ((ang & 0xFFFu) << 1)));
    lg->write_half(rec_sin + 2u, lg->read_half(MMR_SIN_TABLE + (((sext16(ang) + 1024u) & 0xFFFu) << 1)));
    if (!mmr_fix_tan(lg, sext16(ang), &tan))
        return 0;
    lg->write_word(rec_tan, tan);
    fov = lg->read_word(MMR_PROJ_FOV);
    if (!fixmul_ok(fov))
        return 0;
    prod = fixmul(fov, tan);
    lg->write_word(rec_prod, prod);
    return 1;
}

/* EXE 0x80028790 ProjectionSetup(size, h): GteSetProjection(w / 2, h / 2, H) for the s16 pair `size` (w, h) and the cull frustum record at
 * 0x80076140: H (half +0), the half 0x80065098 (+2), sine / cosine / tangent / FixMul(fov, tangent) of the two view angles (+4 .. +0xC and
 * +0x10 .. +0x18, from Atan2 of the scaled half sizes and H, plus 56 for the race modes below 2), the four corner points (+0x24 .. +0x44:
 * (w / 2 + 2337) * sign, (h / 2 + 2048) * sign, H) and the four far corners (the same with fov * w / 2 / H), all eight divided by the scale
 * vector with FixDiv. v0 = 0. Declines (stores and GTE undone) while PGXP is on, on a FixMul first argument of 6021, a zero or -1 divisor
 * of the original's div (H = 0; H = -1 with INT_MIN), and a zero scale-vector word. */
int mmr_projection_setup(const MmrGuest* g, uint32_t size, uint32_t h, uint32_t* v0)
{
    const MmrGuest* lg;
    uint32_t s3 = ((g->read_word(0x80065A10u) >> 6) & 7u) < 2u ? 56u : 0u, w2, h2, s0, s1, s2, x, y, z, k, q, v, a3, dx, dy, rec;
    if (!gte_usable(g))
        return 0;
    lg = b15_logging_guest(g);
    gte_mark(g);
    if (!mmr_gte_set_projection(lg, half_over2(g, size), half_over2(g, size + 2u), h))
        goto fail;
    w2 = half_over2(lg, size);
    s0 = lg->read_word(MMR_PROJ_SCALE);
    if (!abs_fixmul(w2, s0, &x))
        goto fail;
    h2 = half_over2(lg, size + 2u);
    s1 = lg->read_word(MMR_PROJ_SCALE + 4u);
    if (!abs_fixmul(h2, s1, &y))
        goto fail;
    s2 = lg->read_word(MMR_PROJ_SCALE + 8u);
    if (!abs_fixmul(h, s2, &z))
        goto fail;
    v = lg->read_half(MMR_PROJ_FOV);
    lg->write_half(MMR_PROJ_RECORD, (uint16_t)h);
    lg->write_half(MMR_PROJ_RECORD + 2u, (uint16_t)v);
    if (!proj_angle(lg, s3, x, z, MMR_PROJ_RECORD + 4u, MMR_PROJ_RECORD + 8u, MMR_PROJ_RECORD + 12u))
        goto fail;
    if (!proj_angle(lg, s3, y, z, MMR_PROJ_RECORD + 16u, MMR_PROJ_RECORD + 20u, MMR_PROJ_RECORD + 24u))
        goto fail;
    for (k = 0u; k < 4u; ++k) {
        rec = MMR_PROJ_RECORD + 0x24u + 8u * k;
        w2 = half_over2(lg, size);
        dx = sext8(lg->read_byte(MMR_PROJ_TABLE + 2u * k));
        lg->write_half(rec, (uint16_t)mul_lo(w2 + 2337u, dx));
        h2 = half_over2(lg, size + 2u);
        dy = sext8(lg->read_byte(MMR_PROJ_TABLE + 2u * k + 1u));
        lg->write_half(rec + 4u, (uint16_t)h);
        lg->write_half(rec + 2u, (uint16_t)mul_lo(h2 + 2048u, dy));
    }
    for (k = 0u; k < 4u; ++k) {
        rec = MMR_PROJ_RECORD + 0x44u + 8u * k;
        a3 = lg->read_word(MMR_PROJ_FOV);
        v = lg->read_half(MMR_PROJ_FOV);
        if (!sdiv_checked(mul_lo(a3, half_over2(lg, size)), h, &q))
            goto fail;
        dx = sext8(lg->read_byte(MMR_PROJ_TABLE + 2u * k));
        lg->write_half(rec, (uint16_t)mul_lo(q + 2337u, dx));
        if (!sdiv_checked(mul_lo(a3, half_over2(lg, size + 2u)), h, &q))
            goto fail;
        dy = sext8(lg->read_byte(MMR_PROJ_TABLE + 2u * k + 1u));
        lg->write_half(rec + 4u, (uint16_t)v);
        lg->write_half(rec + 2u, (uint16_t)mul_lo(q + 2048u, dy));
    }
    for (k = 0u; k < 8u; ++k) {
        rec = MMR_PROJ_RECORD + 0x24u + 8u * k;
        if (!mmr_fix_div(sext16(lg->read_half(rec)), lg->read_word(MMR_PROJ_SCALE), &q))
            goto fail;
        lg->write_half(rec, (uint16_t)q);
        if (!mmr_fix_div(sext16(lg->read_half(rec + 2u)), lg->read_word(MMR_PROJ_SCALE + 4u), &q))
            goto fail;
        lg->write_half(rec + 2u, (uint16_t)q);
        if (!mmr_fix_div(sext16(lg->read_half(rec + 4u)), lg->read_word(MMR_PROJ_SCALE + 8u), &q))
            goto fail;
        lg->write_half(rec + 4u, (uint16_t)q);
    }
    *v0 = 0u;
    return 1;
fail:
    gte_undo(g);
    b13_undo(g);
    return 0;
}

/* ---- Batch 16: functions that call other functions of the earlier batches (the callee is C, the caller calls it directly): the instance
 * and racer spin, the animation hold, the camera shake, the path pair / dual / tag search, the GTE light and colour matrix setters
 * and the light matrix product, the instance matrix build, the rectangle fill and frame, the VS score panels, the model primitive
 * preparation and the part loader, and the BSP plane offsets.
 * Same conventions as batches 13 to 15: every int function returns 0 = declined (nothing written, GTE words and completion time as they
 * were) or 1 = done (*v0 = the original's v0 where there is a v0 argument); the uint32_t ones cannot decline. `sp` is the caller's stack
 * pointer where the original works in its own frame (the dead stores of the frame, saved registers, are not reproduced, except the words
 * a callee reads back). ---- */

#define MMR_B16_SEEK_MAX 3000u           /* turns PathSeekTag may take before the C gives up (the original runs 11 instructions a turn) */

/* EXE 0x80026964 InstanceClearSpin(inst): spin angles +0x20 / +0x22 / +0x24 = 0, bit 8 of the half +0x38 cleared (read first). v0 = inst. */
uint32_t mmr_instance_clear_spin(const MmrGuest* g, uint32_t inst)
{
    uint32_t f = g->read_half(inst + 56u);
    g->write_half(inst + 32u, 0u);
    g->write_half(inst + 34u, 0u);
    g->write_half(inst + 36u, 0u);
    g->write_half(inst + 56u, (uint16_t)(f & 0xFEFFu));
    return inst;
}

/* EXE 0x80039108 RacerSpinClear(racer): InstanceClearSpin(word [racer + 0x2E4]); v0 = racer. */
uint32_t mmr_racer_spin_clear(const MmrGuest* g, uint32_t racer)
{
    (void)mmr_instance_clear_spin(g, g->read_word(racer + 0x2E4u));
    return racer;
}

/* EXE 0x80026938 InstanceSetSpin(inst, rx, ry, rz): spin angles +0x20 / +0x22 / +0x24 = 0, rates +0x26 / +0x28 / +0x2A = rx / ry / rz (low
 * halves), bit 8 of the half +0x38 set (read first). v0 = inst. */
uint32_t mmr_instance_set_spin(const MmrGuest* g, uint32_t inst, uint32_t rx, uint32_t ry, uint32_t rz)
{
    uint32_t f = g->read_half(inst + 56u);
    g->write_half(inst + 32u, 0u);
    g->write_half(inst + 34u, 0u);
    g->write_half(inst + 36u, 0u);
    g->write_half(inst + 38u, (uint16_t)rx);
    g->write_half(inst + 40u, (uint16_t)ry);
    g->write_half(inst + 42u, (uint16_t)rz);
    g->write_half(inst + 56u, (uint16_t)(f | 0x100u));
    return inst;
}

/* EXE 0x80039138 RacerSpinSet(racer, x, y, z): InstanceSetSpin(word [racer + 0x2E4], x, y, z) (the arguments are sign-extended from 16 bits
 * first, which the half stores do not see); v0 = racer. */
uint32_t mmr_racer_spin_set(const MmrGuest* g, uint32_t racer, uint32_t x, uint32_t y, uint32_t z)
{
    (void)mmr_instance_set_spin(g, g->read_word(racer + 0x2E4u), x, y, z);
    return racer;
}

/* EXE 0x8002521C AnimTrackIsHold(inst): 0 unless bit 1 of the word +0x208 of the animation record [inst + 8]; else the flag word (half +8) of the
 * 12-byte track entry (u16 inst+0x48 + u16 inst+0x4A) of the table [record + 4]: 1 when its bit 4 is set. */
uint32_t mmr_anim_track_is_hold(const MmrGuest* g, uint32_t inst)
{
    uint32_t rec = g->read_word(inst + 8u), idx;
    if ((g->read_word(rec + 0x208u) & 2u) == 0u)
        return 0u;
    idx = g->read_half(inst + 0x48u) + g->read_half(inst + 0x4Au);
    return (g->read_half(g->read_word(rec + 4u) + idx * 12u + 8u) & 0x10u) != 0u ? 1u : 0u;
}

/* EXE 0x800251D8 AnimReleaseHold(inst): when the current track holds its last frame, bit 25 of the word +0x38 is set; v0 = whether it held. */
uint32_t mmr_anim_release_hold(const MmrGuest* g, uint32_t inst)
{
    if (mmr_anim_track_is_hold(g, inst) == 0u)
        return 0u;
    g->write_word(inst + 0x38u, g->read_word(inst + 0x38u) | 0x02000000u);
    return 1u;
}

/* EXE 0x80023674 CameraShake(duration, ax, ay): bytes 0x8007009C / 0x8007009D = ax / ay, word 0x800700A4 = duration, word 0x800700A0 = 0.
 * v0 = 0x8006FFAC (the base register the original leaves). */
uint32_t mmr_camera_shake(const MmrGuest* g, uint32_t duration, uint32_t ax, uint32_t ay)
{
    g->write_byte(0x8007009Cu, (uint8_t)ax);
    g->write_byte(0x8007009Du, (uint8_t)ay);
    g->write_word(0x800700A4u, duration);
    g->write_word(0x800700A0u, 0u);
    return 0x8006FFACu;
}

/* GAME.BIN 0x800B3C20 RaceCameraShake(n): CameraShake with the entry n of the table 0x800BF0DC {u16 duration, s8 ax, s8 ay}. v0 = 0x8006FFAC. */
uint32_t mmr_race_camera_shake(const MmrGuest* g, uint32_t n)
{
    uint32_t e = 0x800BF0DCu + (n << 2);
    return mmr_camera_shake(g, g->read_half(e), g->read_byte(e + 2u), g->read_byte(e + 3u));
}

/* EXE 0x8001AC6C PathEvalDual(p, out, out2, a3): PathEval on 68-byte keys, the curve at the byte offset a3 of the key (0 position, 32 look-at).
 * It sets t1 = 0x44 and jumps into the body of PathEval at 0x8001AC80, skipping the `a3 = 0` of the entry 0x8001AC78. Declines like PathEval
 * (an add that would overflow; stores undone). */
int mmr_path_eval_dual(const MmrGuest* g, uint32_t p, uint32_t out, uint32_t out2, uint32_t a3, uint32_t* v0)
{
    b13_log_reset();
    return path_eval_core(g, p, out, out2, 68u, a3, v0);
}

/* EXE 0x800285B4 PathEvalPair(state, outA, outB): PathEvalDual(state, outA, sp - 32, 0), PathEvalDual(state, outB, sp - 32, 32) (the second
 * output of both goes into the frame, `sp` is the caller's), then v0 = the half +0x44 of the key ([state + 12] + (word [state] >> 12 arithmetic)
 * * 68) (the word and the table pointer are read after the two calls). Declines like PathEval (both calls' stores undone). */
int mmr_path_eval_pair(const MmrGuest* g, uint32_t sp, uint32_t state, uint32_t out_a, uint32_t out_b, uint32_t* v0)
{
    uint32_t tmp = sp - 48u + 16u, r, seg;
    b13_log_reset();
    if (!path_eval_core(g, state, out_a, tmp, 68u, 0u, &r) || !path_eval_core(g, state, out_b, tmp, 68u, 32u, &r)) {
        b13_undo(g);                                 /* a decline before any store of the second call leaves the first call's stores */
        return 0;
    }
    seg = (uint32_t)((int32_t)g->read_word(state) >> 12);
    *v0 = g->read_half(g->read_word(state + 12u) + seg * 68u + 68u);
    return 1;
}

/* The scan of PathSeekTag: the key index i = word [state] >> 12 (arithmetic) up to the count (s16 at [state + 12]); the key at [state + 12] + 36 i
 * has its u16 tag at +36 (+ the 4-byte header). A found tag stores position = i << 12, word +8 = -1, word +4 = 1 and gives v0 = 1; none: v0 = 0. The
 * C looks at MMR_B16_SEEK_MAX keys at most and then declines (before any store). */
static int path_seek_tag_run(const MmrGuest* g, uint32_t state, uint32_t tag, uint32_t* v0)
{
    uint32_t idx = (uint32_t)((int32_t)g->read_word(state) >> 12), a3, tbl, turns = 0u;
    if (!((int32_t)idx < (int32_t)sext16(g->read_half(g->read_word(state + 12u))))) {
        *v0 = 0u;
        return 1;
    }
    a3 = idx * 36u;
    for (;;) {
        tbl = g->read_word(state + 12u);
        if (g->read_half(tbl + a3 + 36u) == tag) {
            g->write_word(state, idx << 12);
            g->write_word(state + 8u, 0xFFFFFFFFu);
            g->write_word(state + 4u, 1u);
            *v0 = 1u;
            return 1;
        }
        ++idx;
        if (!((int32_t)idx < (int32_t)sext16(g->read_half(tbl)))) {
            *v0 = 0u;
            return 1;
        }
        if (++turns >= MMR_B16_SEEK_MAX)
            return 0;
        a3 += 36u;
    }
}

/* EXE 0x80028414 PathSeekTag(state, tag): see path_seek_tag_run. Declines a search longer than the limit (nothing written). */
int mmr_path_seek_tag(const MmrGuest* g, uint32_t state, uint32_t tag, uint32_t* v0)
{
    return path_seek_tag_run(g, state, tag, v0);
}

/* EXE 0x800283F4 PathSeekTagFromStart(state, tag): the position word [state] = 0 (stored first, kept when nothing is found), then PathSeekTag.
 * Declines like it (the position put back). */
int mmr_path_seek_tag_from_start(const MmrGuest* g, uint32_t state, uint32_t tag, uint32_t* v0)
{
    uint32_t old = g->read_word(state);
    g->write_word(state, 0u);
    if (!path_seek_tag_run(g, state, tag, v0)) {
        g->write_word(state, old);
        return 0;
    }
    return 1;
}

/* EXE 0x8001A3D0 GteSetLightMatrix(m): the five words +0 / +4 / +8 / +12 / +16 of m into the GTE control registers 8..12 (the light matrix
 * L11..L33; the last one a whole word, the runtime sign-extends its half). Declines while PGXP is on. v0 is left alone. */
int mmr_gte_set_light_matrix(const MmrGuest* g, uint32_t m)
{
    uint32_t w[5], k;
    if (!gte_usable(g))
        return 0;
    for (k = 0u; k < 5u; ++k)
        w[k] = g->read_word(m + 4u * k);
    for (k = 0u; k < 5u; ++k)
        g->gte_ctc2(8u + k, w[k]);
    return 1;
}

/* EXE 0x8001A3FC GteSetColorMatrix(m): the same five words into the control registers 16..20 (the colour matrix LR1..LB3). */
int mmr_gte_set_color_matrix(const MmrGuest* g, uint32_t m)
{
    uint32_t w[5], k;
    if (!gte_usable(g))
        return 0;
    for (k = 0u; k < 5u; ++k)
        w[k] = g->read_word(m + 4u * k);
    for (k = 0u; k < 5u; ++k)
        g->gte_ctc2(16u + k, w[k]);
    return 1;
}

/* EXE 0x8001A3A8 GteLightsDefault(): light matrix (control 8..12) = 0, back colour (13..15) = 0x1000 each. v0 is left alone. */
int mmr_gte_lights_default(const MmrGuest* g)
{
    uint32_t k;
    if (!gte_usable(g))
        return 0;
    for (k = 8u; k < 13u; ++k)
        g->gte_ctc2(k, 0u);
    for (k = 13u; k < 16u; ++k)
        g->gte_ctc2(k, 0x1000u);
    return 1;
}

/* EXE 0x8001A428 GteRestoreBackColor(): back colour (control 13..15) = the three signed halves GteSetBackColor keeps at 0x80019E54. */
int mmr_gte_restore_back_color(const MmrGuest* g)
{
    uint32_t r, gr, b;
    if (!gte_usable(g))
        return 0;
    r = sext16(g->read_half(MMR_BACK_COLOR_SAVE));
    gr = sext16(g->read_half(MMR_BACK_COLOR_SAVE + 2u));
    b = sext16(g->read_half(MMR_BACK_COLOR_SAVE + 4u));
    g->gte_ctc2(13u, r);
    g->gte_ctc2(14u, gr);
    g->gte_ctc2(15u, b);
    return 1;
}

/* EXE 0x800298E0 BackColorSetIndexed(i): GteSetBackColor(0x8006535E + 3 i), the 3-byte entry i of the circuit lighting table. v0 = 3 i. Declines
 * while PGXP is on. */
int mmr_back_color_set_indexed(const MmrGuest* g, uint32_t i, uint32_t* v0)
{
    uint32_t off = i + (i << 1);
    if (!mmr_gte_set_back_color(g, 0x8006535Eu + off))
        return 0;
    *v0 = off;
    return 1;
}

#define MMR_B16_MVMVA_LIGHT 0x4A6012u   /* MVMVA: sf 1, light matrix, V0, no translation, lm 0 */
#define MMR_LIGHT_MATRIX    0x80068B9Cu /* the light matrix record LightRowsSet rotates into the node frame */
#define MMR_COLOR_MATRIX    0x80068B7Cu /* the colour matrix record it loads when the output is null */

/* The three MVMVA of LightMatrixMul / LightMatrixMulKeep, one per column of b (the s16 matrix, words +0 / +4 / +8 / +12, half +16): the vectors
 * are (m11, m21, m31), (m12, m22, m32), (m13, m23, m33). r1 / r2 receive IR1..3 read after the first two commands; the third command's results
 * stay in the GTE for the caller. Returns the sign-extended half +16 of b (what the original leaves in v0). */
static uint32_t light_mul_columns(const MmrGuest* g, uint32_t b, uint32_t r1[3], uint32_t r2[3])
{
    uint32_t t9 = g->read_word(b), t8 = g->read_word(b + 4u), t7 = g->read_word(b + 8u), t6 = g->read_word(b + 12u);
    uint32_t v0 = sext16(g->read_half(b + 16u)), t0, t1, t2;
    t0 = t9 & 0xFFFFu;
    t1 = ((t8 >> 16) << 16) | t0;
    t2 = t6 & 0xFFFFu;
    g->gte_mtc2(0u, t1);
    g->gte_mtc2(1u, t2);
    g->gte_cop2(MMR_B16_MVMVA_LIGHT);
    t0 = t9 >> 16;
    t1 = (t7 << 16) | t0;
    t2 = t6 >> 16;
    g->gte_mtc2(0u, t1);
    g->gte_mtc2(1u, t2);
    r1[0] = g->gte_mfc2(9u);
    r1[1] = g->gte_mfc2(10u);
    r1[2] = g->gte_mfc2(11u);
    g->gte_cop2(MMR_B16_MVMVA_LIGHT);
    t0 = t8 & 0xFFFFu;
    t1 = ((t7 >> 16) << 16) | t0;
    t2 = v0 & 0xFFFFu;
    g->gte_mtc2(0u, t1);
    g->gte_mtc2(1u, t2);
    r2[0] = g->gte_mfc2(9u);
    r2[1] = g->gte_mfc2(10u);
    r2[2] = g->gte_mfc2(11u);
    g->gte_cop2(MMR_B16_MVMVA_LIGHT);
    return v0;
}

/* The five words of a light-matrix source into the GTE light matrix (control 8..12): four words and the sign-extended half +16. */
static void light_matrix_load(const MmrGuest* g, uint32_t a)
{
    uint32_t t0 = g->read_word(a), t1 = g->read_word(a + 4u), t2 = g->read_word(a + 8u), t3 = g->read_word(a + 12u), t4 = sext16(g->read_half(a + 16u));
    g->gte_ctc2(8u, t0);
    g->gte_ctc2(9u, t1);
    g->gte_ctc2(10u, t2);
    g->gte_ctc2(11u, t3);
    g->gte_ctc2(12u, t4);
}

/* EXE 0x80020798 LightMatrixMul(out, a, b): a goes into the GTE light matrix, the three columns of b are multiplied by it (MVMVA), the 3x3 s16
 * product is stored at out: halves +0 +2 from IR1 of the first two commands, +4 from MAC1 of the third, +6 IR2 first, +8 IR2 second, +10 MAC2
 * third, +12 IR3 first, +14 IR3 second, +16 MAC3 third (the MACs read from the GTE words, cut to 16 bits). v0 = 0. Declines while PGXP is on. */
int mmr_light_matrix_mul(const MmrGuest* g, uint32_t out, uint32_t a, uint32_t b, uint32_t* v0)
{
    uint32_t r1[3], r2[3], m1, m2, m3;
    if (!gte_usable(g))
        return 0;
    light_matrix_load(g, a);
    (void)light_mul_columns(g, b, r1, r2);
    g->write_half(out, (uint16_t)r1[0]);
    g->write_half(out + 2u, (uint16_t)r2[0]);
    g->write_half(out + 12u, (uint16_t)r1[2]);
    g->write_half(out + 14u, (uint16_t)r2[2]);
    m1 = g->gte_mfc2(25u);
    m2 = g->gte_mfc2(26u);
    m3 = g->gte_mfc2(27u);
    g->write_half(out + 8u, (uint16_t)r2[1]);
    g->write_half(out + 10u, (uint16_t)m2);
    g->write_half(out + 4u, (uint16_t)m1);
    g->write_half(out + 6u, (uint16_t)r1[1]);
    g->write_half(out + 16u, (uint16_t)m3);
    *v0 = 0u;
    return 1;
}

/* EXE 0x80020888 LightMatrixMulKeep(a, b): the same product, but the result (all nine halves from the IR registers: the third command's IR1..3
 * too) is loaded back into the GTE light matrix (control 8..12) instead of stored, and the back colour (control 13..15) is reloaded from the three
 * halves at 0x80019E54. v0 = the sign-extended half +16 of b. Declines while PGXP is on. */
int mmr_light_matrix_mul_keep(const MmrGuest* g, uint32_t a, uint32_t b, uint32_t* v0)
{
    uint32_t r1[3], r2[3], i1, i2, i3, w0, w1, w2, w3;
    if (!gte_usable(g))
        return 0;
    light_matrix_load(g, a);
    *v0 = light_mul_columns(g, b, r1, r2);
    w0 = (r2[0] << 16) | (r1[0] & 0xFFFFu);
    w3 = (r2[2] << 16) | (r1[2] & 0xFFFFu);
    i1 = g->gte_mfc2(9u);
    i2 = g->gte_mfc2(10u);
    i3 = g->gte_mfc2(11u);
    w2 = (i2 << 16) | (r2[1] & 0xFFFFu);
    w1 = (i1 & 0xFFFFu) | (r1[1] << 16);
    g->gte_ctc2(8u, w0);
    g->gte_ctc2(9u, w1);
    g->gte_ctc2(10u, w2);
    g->gte_ctc2(11u, w3);
    g->gte_ctc2(12u, i3);
    g->gte_ctc2(13u, sext16(g->read_half(MMR_BACK_COLOR_SAVE)));
    g->gte_ctc2(14u, sext16(g->read_half(MMR_BACK_COLOR_SAVE + 2u)));
    g->gte_ctc2(15u, sext16(g->read_half(MMR_BACK_COLOR_SAVE + 4u)));
    return 1;
}

#define MMR_B16_SQR 0x0A80428u          /* SQR: sf 1, lm 1 */

/* EXE 0x8002054C LightRowsSet(out, m): m (a 3x3 s16 rotation, words +0..+12, half +16) is copied into the frame, each of its three rows (three
 * halves) is squared through the GTE (SQR on IR1..3: MAC1 + MAC2 + MAC3, masked with -256) and when the sum is not 4096 divided by IntSqrtLzcr
 * (sum): every component (c << 12) / length (signed, truncated), stored back as a half. The frame matrix is the right factor of LightMatrixMul
 * (out, light matrix 0x80068B9C, frame) for a non-null out (v0 = 0), else of LightMatrixMulKeep (light matrix, frame), and the colour matrix
 * (control 16..20) is loaded from 0x80068B7C (v0 = LightMatrixMulKeep's). `sp` is the caller's. Declines while PGXP is on and for a zero length
 * (the original divides by zero); the GTE words are restored. */
int mmr_light_rows_set(const MmrGuest* g, uint32_t sp, uint32_t out, uint32_t m, uint32_t* v0)
{
    uint32_t fr = sp - 40u, w[4], h[9], k, row, c, q, a0, v, x[3], mac[3], t[5];
    if (!gte_usable(g))
        return 0;
    gte_mark(g);
    for (k = 0u; k < 4u; ++k)
        w[k] = g->read_word(m + 4u * k);
    h[8] = g->read_half(m + 16u);
    for (k = 0u; k < 4u; ++k) {
        h[2u * k] = w[k] & 0xFFFFu;
        h[2u * k + 1u] = w[k] >> 16;
    }
    for (row = 0u; row < 3u; ++row) {
        for (c = 0u; c < 3u; ++c)
            x[c] = sext16(h[3u * row + c]);
        g->gte_mtc2(9u, x[0]);
        g->gte_mtc2(10u, x[1]);
        g->gte_mtc2(11u, x[2]);
        g->gte_cop2(MMR_B16_SQR);
        mac[0] = g->gte_mfc2(25u);
        mac[1] = g->gte_mfc2(26u);
        mac[2] = g->gte_mfc2(27u);
        a0 = (mac[0] + mac[1] + mac[2]) & 0xFFFFFF00u;
        if (a0 == 4096u)
            continue;
        v = mmr_sqrt(g, a0);
        if (v == 0u) {
            gte_undo(g);
            return 0;
        }
        for (c = 0u; c < 3u; ++c) {
            q = (uint32_t)((int32_t)(x[c] << 12) / (int32_t)v);
            h[3u * row + c] = q & 0xFFFFu;
        }
    }
    for (k = 0u; k < 4u; ++k)
        g->write_word(fr + 4u * k, h[2u * k] | (h[2u * k + 1u] << 16));
    g->write_half(fr + 16u, (uint16_t)h[8]);
    if (out != 0u)
        return mmr_light_matrix_mul(g, out, MMR_LIGHT_MATRIX, fr, v0);
    (void)mmr_light_matrix_mul_keep(g, MMR_LIGHT_MATRIX, fr, v0);
    for (k = 0u; k < 4u; ++k)
        t[k] = g->read_word(MMR_COLOR_MATRIX + 4u * k);
    t[4] = sext16(g->read_half(MMR_COLOR_MATRIX + 16u));
    for (k = 0u; k < 5u; ++k)
        g->gte_ctc2(16u + k, t[k]);
    return 1;
}

/* EXE 0x800240A0 InstanceAttachMatrix(inst, parent): the local matrix of the node [inst + 4] is rebuilt in place at node + 16 from the angles
 * (s16 +0x10 / +0x12 / +0x14: RotMatrixYXZ), its translation words (node +36 / +40 / +44) are the s16 position +0x18 / +0x1A / +0x1C, bit 0 of the
 * half node +0x52 is cleared, and the world matrix at inst + 92 is MatrixMul(node matrix, parent matrix) of the node of `parent` (matrix at node + 16
 * both). The node pointer is read again before each store. v0 = inst + 92 + 20 (MatrixMul's). Declines like RotMatrixYXZ (FixMul 6021) and
 * while PGXP is on; stores undone. */
int mmr_instance_attach_matrix(const MmrGuest* g, uint32_t inst, uint32_t parent, uint32_t* v0)
{
    const MmrGuest* lg;
    uint32_t node, r;
    if (!gte_usable(g))
        return 0;
    lg = b15_logging_guest(g);
    node = g->read_word(inst + 4u);
    if (!mmr_rot_matrix_yxz(lg, node + 16u, sext16(g->read_half(inst + 16u)), sext16(g->read_half(inst + 18u)), sext16(g->read_half(inst + 20u)), &r))
        return 0;
    lg->write_word(g->read_word(inst + 4u) + 36u, sext16(g->read_half(inst + 24u)));
    lg->write_word(g->read_word(inst + 4u) + 40u, sext16(g->read_half(inst + 26u)));
    lg->write_word(g->read_word(inst + 4u) + 44u, sext16(g->read_half(inst + 28u)));
    node = g->read_word(inst + 4u);
    lg->write_half(node + 82u, (uint16_t)(g->read_half(node + 82u) & 0xFFFEu));
    if (!mmr_matrix_mul(lg, inst + 92u, g->read_word(inst + 4u) + 16u, g->read_word(parent + 4u) + 16u, v0)) {
        b13_undo(g);
        return 0;
    }
    return 1;
}

/* EXE 0x80026340 InstanceMatrixBuild(inst): the local matrix of the node n = [inst + 4] (matrix at n + 16): from the angles (RotMatrixYXZ of the s16
 * +0x10 / +0x12 / +0x14) when bit 0 of the half +0x38 is clear; else from a heading and an up vector: the up vector is the s16 +0x12 / +0x14 / +0x16
 * (frame +16), the heading (sin, cos, 0 of the angle +0x10, table 0x80017CC0, frame +48 / +52 / +56) is turned by the spin matrix (angles +0x20 /
 * +0x22 / +0x24 through RotMatrixYXZ and MatrixApply, then the spin rates +0x26 / +0x28 / +0x2A are added to the angles) when bit 8 is set, the
 * side vector is the cross product normalised with VecLength / VecDiv, the third one another cross product, and the nine halves of the matrix are
 * those vectors. Then MatrixScaleByVec(matrix, matrix, inst + 44), the translation words (n + 36 / +40 / +44 = the s16 position +0x18 / +0x1A / +0x1C), and
 * either InstanceAttachMatrix(inst, [inst + 0x7C]) when that pointer is not null, or the eight words n + 16 .. n + 44 copied to inst + 92 .. +120
 * (the first four loaded and stored, then the next four). Bit 0 of the half n + 0x52 is cleared; v0 = that half. `sp` is the caller's (the frame
 * holds the vectors the helpers read). Declines like its callees (RotMatrixYXZ 6021, a zero VecDiv divisor) and while PGXP is on; every store
 * is undone and the GTE words restored. */
int mmr_instance_matrix_build(const MmrGuest* g, uint32_t sp, uint32_t inst, uint32_t* v0)
{
    const MmrGuest* lg;
    uint32_t hsp = sp - 128u, s5, s2, r, k, w[4], len, tbl, a, q;
    uint32_t up = hsp + 16u, side = hsp + 32u, fwd = hsp + 48u, spin = hsp + 64u;
    if (!gte_usable(g))
        return 0;
    lg = b15_logging_guest(g);
    gte_mark(g);
    s5 = g->read_word(inst + 4u);
    s2 = s5 + 16u;
    if ((g->read_half(inst + 56u) & 1u) == 0u) {
        if (!mmr_rot_matrix_yxz(lg, s2, sext16(g->read_half(inst + 16u)), sext16(g->read_half(inst + 18u)), sext16(g->read_half(inst + 20u)), &r))
            goto fail;
    } else {
        lg->write_word(hsp + 32u, sext16(g->read_half(inst + 18u)));
        lg->write_word(hsp + 36u, sext16(g->read_half(inst + 20u)));
        lg->write_word(hsp + 40u, sext16(g->read_half(inst + 22u)));
        for (k = 0u; k < 3u; ++k)
            w[k] = g->read_word(hsp + 32u + 4u * k);
        for (k = 0u; k < 3u; ++k)
            lg->write_word(hsp + 16u + 4u * k, w[k]);
        tbl = MMR_SIN_TABLE;
        lg->write_word(hsp + 48u, sext16(g->read_half(tbl + 2u * (g->read_half(inst + 16u) & 0xFFFu))));
        lg->write_word(hsp + 52u, sext16(g->read_half(tbl + 2u * (((sext16(g->read_half(inst + 16u)) + 1024u)) & 0xFFFu))));
        lg->write_word(hsp + 56u, 0u);
        for (k = 0u; k < 3u; ++k)
            w[k] = g->read_word(hsp + 48u + 4u * k);
        for (k = 0u; k < 3u; ++k)
            lg->write_word(hsp + 32u + 4u * k, w[k]);
        if ((g->read_half(inst + 56u) & 0x100u) != 0u) {
            if (!mmr_rot_matrix_yxz(lg, spin, sext16(g->read_half(inst + 32u)), sext16(g->read_half(inst + 34u)), sext16(g->read_half(inst + 36u)), &r))
                goto fail;
            if (!mmr_matrix_apply(lg, side, side, spin, &r))
                goto fail;
            a = g->read_half(inst + 32u) + g->read_half(inst + 38u);
            k = g->read_half(inst + 40u);
            q = g->read_half(inst + 42u);
            lg->write_half(inst + 32u, (uint16_t)a);
            a = g->read_half(inst + 34u) + k;
            k = g->read_half(inst + 36u) + q;
            lg->write_half(inst + 34u, (uint16_t)a);
            lg->write_half(inst + 36u, (uint16_t)k);
        }
        mmr_vec_cross(lg, fwd, up, side);
        len = mmr_vec_length(lg, fwd);
        if (!mmr_vec_div(lg, fwd, fwd, len, &r))
            goto fail;
        mmr_vec_cross(lg, side, fwd, up);
        lg->write_half(s5 + 16u, g->read_half(fwd));
        lg->write_half(s2 + 6u, g->read_half(fwd + 4u));
        lg->write_half(s2 + 12u, g->read_half(fwd + 8u));
        lg->write_half(s2 + 2u, g->read_half(up));
        lg->write_half(s2 + 8u, g->read_half(up + 4u));
        lg->write_half(s2 + 14u, g->read_half(up + 8u));
        lg->write_half(s2 + 4u, g->read_half(side));
        lg->write_half(s2 + 10u, g->read_half(side + 4u));
        lg->write_half(s2 + 16u, g->read_half(side + 8u));
    }
    if (!mmr_matrix_scale_by_vec(lg, s2, s2, inst + 44u, &r))
        goto fail;
    lg->write_word(s2 + 20u, sext16(g->read_half(inst + 24u)));
    lg->write_word(s2 + 24u, sext16(g->read_half(inst + 26u)));
    lg->write_word(s2 + 28u, sext16(g->read_half(inst + 28u)));
    a = g->read_word(inst + 0x7Cu);
    if (a != 0u) {
        if (!mmr_instance_attach_matrix(lg, inst, a, &r))
            goto fail;
    } else {
        k = g->read_word(inst + 4u);
        for (q = 0u; q < 4u; ++q)
            w[q] = g->read_word(k + 16u + 4u * q);
        for (q = 0u; q < 4u; ++q)
            lg->write_word(inst + 92u + 4u * q, w[q]);
        for (q = 0u; q < 4u; ++q)
            w[q] = g->read_word(k + 32u + 4u * q);
        for (q = 0u; q < 4u; ++q)
            lg->write_word(inst + 108u + 4u * q, w[q]);
    }
    r = g->read_half(s5 + 82u) & 0xFFFEu;
    lg->write_half(s5 + 82u, (uint16_t)r);
    *v0 = r;
    return 1;
fail:
    gte_undo(g);
    b13_undo(g);
    return 0;
}

#define MMR_PRIM_PTR     0x80068AFCu     /* word: the next free byte of the primitive area */
#define MMR_PRIM_COUNT   0x80068B00u     /* word: the number of primitives allocated */
#define MMR_PRIM_LIMIT   0x80079254u     /* word: the end of the primitive area */
#define MMR_OT_RECORD    0x8007924Cu     /* the ordering table record: [+4] = the base of the slot array (slots +0xA4 + 4 n) */

/* One link of RectFill: the primitive `p` is put at the head of the ordering table slot `slot`: p's word +0 keeps its top byte and takes the low 24
 * bits of the slot's head; the slot keeps its top byte and takes the low 24 bits of p. */
static void rect_fill_link(const MmrGuest* g, uint32_t p, uint32_t slot)
{
    uint32_t v1, v0, a1 = slot << 2, t;
    t = g->read_word(MMR_OT_RECORD + 4u);
    v1 = g->read_word(p);
    v0 = g->read_word(a1 + t + 0xA4u);
    g->write_word(p, (v1 & 0xFF000000u) | (v0 & 0x00FFFFFFu));
    t = g->read_word(MMR_OT_RECORD + 4u);
    a1 += t;
    v1 = g->read_word(a1 + 0xA4u);
    g->write_word(a1 + 0xA4u, (v1 & 0xFF000000u) | (p & 0x00FFFFFFu));
}

/* EXE 0x8005146C RectFill(rect, colour, ot): a TILE primitive (24 bytes, GPU code 0x60 + 0x62 when blended, size 5) of the colour (r, g, b = bytes +0 / +1 /
 * +2 of `colour`, mode = byte +3; the rectangle is four halves x, y, w, h) in the ordering table slot `ot`. Mode 0: nothing at all. Else a primitive is
 * taken from the area (0x80068AFC, limit 0x80079254; the pointer and the count 0x80068B00 advance even when it does not fit, then v0 = count and nothing
 * else): word +4 = 0xE1000200, code byte 0x60 (+0xF); mode 128: opaque (code & 0xFD), else the code | 2 and word +4 = 0xE1000220 for modes 1..127 (a
 * second primitive is then taken: a copy of the first through PrimTemplateCopy with word +4 = (word & 0x1EFFFD9F) | 0xE1000240, the colours of the two
 * scaled with ColourScale7 by the mode), or 0xE1000200 | ((mode - 129) << 5 & 0x9FF) for modes 129..: both are linked into the ordering table. v0 = the
 * last primitive's address & 0xFFFFFF (the count when no room for the first). Returns 0 (mode 0, v0 untouched) or 1 (v0 set); never declines. */
int mmr_rect_fill(const MmrGuest* g, uint32_t rect, uint32_t colour, uint32_t ot, uint32_t* v0)
{
    uint32_t mode = g->read_byte(colour + 3u), r, gr, b, p1, p2 = 0u, ptr, cnt, a3, v, tmp;
    if (mode == 0u)
        return 0;
    ptr = g->read_word(MMR_PRIM_PTR);
    r = g->read_byte(colour);
    gr = g->read_byte(colour + 1u);
    b = g->read_byte(colour + 2u);
    a3 = ptr + 24u;
    p1 = g->read_word(MMR_PRIM_LIMIT) < a3 ? 0u : ptr;
    cnt = g->read_word(MMR_PRIM_COUNT) + 1u;
    g->write_word(MMR_PRIM_PTR, a3);
    g->write_word(MMR_PRIM_COUNT, cnt);
    if (p1 == 0u) {
        *v0 = cnt;
        return 1;
    }
    g->write_byte(p1 + 3u, 5u);
    g->write_word(p1 + 4u, 0xE1000200u);
    g->write_byte(p1 + 15u, 0x60u);
    g->write_word(p1 + 8u, 0u);
    g->write_byte(p1 + 12u, (uint8_t)r);
    g->write_byte(p1 + 13u, (uint8_t)gr);
    g->write_byte(p1 + 14u, (uint8_t)b);
    if (mode == 128u) {
        g->write_byte(p1 + 15u, (uint8_t)(g->read_byte(p1 + 15u) & 0xFDu));
    } else {
        g->write_byte(p1 + 15u, (uint8_t)(g->read_byte(p1 + 15u) | 2u));
        if (mode < 128u)
            g->write_word(p1 + 4u, 0xE1000220u);
        else
            g->write_word(p1 + 4u, ((((mode - 129u) << 5) & 0x9FFu)) | 0xE1000200u);
    }
    g->write_half(p1 + 16u, (uint16_t)g->read_half(rect));
    g->write_half(p1 + 18u, (uint16_t)g->read_half(rect + 2u));
    g->write_half(p1 + 20u, (uint16_t)g->read_half(rect + 4u));
    g->write_half(p1 + 22u, (uint16_t)g->read_half(rect + 6u));
    if (mode < 128u) {
        ptr = g->read_word(MMR_PRIM_PTR);
        a3 = ptr + 24u;
        p2 = g->read_word(MMR_PRIM_LIMIT) < a3 ? 0u : ptr;
        cnt = g->read_word(MMR_PRIM_COUNT) + 1u;
        g->write_word(MMR_PRIM_PTR, a3);
        g->write_word(MMR_PRIM_COUNT, cnt);
        if (p2 != 0u) {
            (void)mmr_prim_template_copy(g, p1, p2, 24u, 0u, &v);
            (void)mmr_colour_scale7(g, p1 + 12u, p2 + 12u, mode);
        }
    }
    tmp = p1;
    rect_fill_link(g, p1, ot);
    if (p2 != 0u) {
        rect_fill_link(g, p2, ot);
        tmp = p2;
    }
    *v0 = tmp & 0x00FFFFFFu;
    return 1;
}

/* EXE 0x8002CCDC RectFrameDraw(rect, ot): the outline of the rectangle (x, y, w, h halves) as four one-pixel RectFill calls built in the frame
 * (`sp` is the caller's: frame + 16 .. + 22): top (x + 1, y, w - 1, 1) and left (x, y + 1, 1, h - 1) in the colour record 0x800657E8, bottom (x + 1,
 * y + h, w - 1, 1) and right (x + w, y + 1, 1, h - 1) in 0x800657E4. v0 = the last RectFill's, or (half +6 - 1) when that one leaves it alone. Never
 * declines. */
uint32_t mmr_rect_frame_draw(const MmrGuest* g, uint32_t sp, uint32_t rect, uint32_t ot)
{
    uint32_t f = sp - 48u + 16u, v0 = 0u, r;
    g->write_half(f, (uint16_t)(g->read_half(rect) + 1u));
    g->write_half(f + 2u, g->read_half(rect + 2u));
    g->write_half(f + 6u, 1u);
    v0 = g->read_half(rect + 4u) - 1u;
    g->write_half(f + 4u, (uint16_t)v0);
    if (mmr_rect_fill(g, f, 0x800657E8u, ot, &r))
        v0 = r;
    g->write_half(f, g->read_half(rect));
    g->write_half(f + 4u, 1u);
    g->write_half(f + 2u, (uint16_t)(g->read_half(rect + 2u) + 1u));
    v0 = g->read_half(rect + 6u) - 1u;
    g->write_half(f + 6u, (uint16_t)v0);
    if (mmr_rect_fill(g, f, 0x800657E8u, ot, &r))
        v0 = r;
    g->write_half(f, (uint16_t)(g->read_half(rect) + 1u));
    g->write_half(f + 2u, (uint16_t)(g->read_half(rect + 2u) + g->read_half(rect + 6u)));
    g->write_half(f + 6u, 1u);
    v0 = g->read_half(rect + 4u) - 1u;
    g->write_half(f + 4u, (uint16_t)v0);
    if (mmr_rect_fill(g, f, 0x800657E4u, ot, &r))
        v0 = r;
    g->write_half(f, (uint16_t)(g->read_half(rect) + g->read_half(rect + 4u)));
    g->write_half(f + 4u, 1u);
    g->write_half(f + 2u, (uint16_t)(g->read_half(rect + 2u) + 1u));
    v0 = g->read_half(rect + 6u) - 1u;
    g->write_half(f + 6u, (uint16_t)v0);
    if (mmr_rect_fill(g, f, 0x800657E4u, ot, &r))
        v0 = r;
    return v0;
}

#define MMR_HUD_SCALE        0x800C1162u /* s16: the HUD scale (4096 = 1.0) */
#define MMR_HUD_SCREEN_W     0x80079258u /* s16: the width word of the screen record 0x8007924C (+12), +14 is the height */
#define MMR_HUD_PANEL_RECTS  0x800C1168u /* 8-byte panel rectangles {x, y, w, h}, one per slot */
#define MMR_HUD_PANEL_WORDS  0x800C11A8u /* words, one per slot */

/* GAME.BIN 0x80098A90 HudScorePanel(y, from, to): the shared VS score strip of the two-racer layout. The pos pair (x, y) goes into the frame (`sp` is the
 * caller's): x = (width word - ((s16 0x800BDD60 + 2) * 8)) / 2 toward zero, y = the argument + (HUD scale * the height word >> 12) + 14; the panel
 * slot 0 words 0x800C11A8 = 1, 0x800C11AC = 2 and the rectangle of slot 0 (0x800C1168: x = pos.x + max(from, to) - 1 times (s16 0x800BDD60 + 2) + 8, y = pos.y + 6, w / h =
 * the halves +4 / +6 of the record 0x800BDD5C), then HudScoreIcons(pos, sheets + 924, sheets + 1064, sheets + 1092; rect 0x800BDD5C, from, to). v0 = its v0.
 * The original copies the pos word with lwl / lwr / swl / swr: declines a frame where that is not a plain aligned word copy. Declines like
 * HudScoreIcons (stores undone). */
int mmr_hud_score_panel(const MmrGuest* g, uint32_t sp, uint32_t y0, uint32_t from, uint32_t to, uint32_t* v0)
{
    const MmrGuest* lg;
    uint32_t hsp = sp - 56u, pos = hsp + 32u, scale, v, px, py, t0, a0, a2, a3, w, h, sheets;
    if (((hsp + 40u) & 3u) != 0u)
        return 0;
    lg = b15_logging_guest(g);
    scale = sext16(g->read_half(MMR_HUD_SCALE));
    v = mul_lo(scale, sext16(g->read_half(MMR_HUD_SCREEN_W + 2u)));
    px = sext16(g->read_half(MMR_HUD_SCREEN_W)) - (((sext16(g->read_half(0x800BDD60u)) + 2u)) << 3);
    px = (uint32_t)((int32_t)(px + (px >> 31)) >> 1);
    py = y0 + (uint32_t)((int32_t)v >> 12) + 14u;
    lg->write_half(hsp + 40u, (uint16_t)px);
    lg->write_half(hsp + 42u, (uint16_t)py);
    {                                                /* lwl / lwr + swl / swr: the four bytes at hsp + 40 copied to hsp + 32 */
        uint32_t b0 = g->read_byte(hsp + 40u), b1 = g->read_byte(hsp + 41u), b2 = g->read_byte(hsp + 42u), b3 = g->read_byte(hsp + 43u);
        lg->write_byte(pos, (uint8_t)b0);
        lg->write_byte(pos + 1u, (uint8_t)b1);
        lg->write_byte(pos + 2u, (uint8_t)b2);
        lg->write_byte(pos + 3u, (uint8_t)b3);
    }
    t0 = (int32_t)to < (int32_t)from ? from - 1u : to - 1u;
    lg->write_word(MMR_HUD_PANEL_WORDS, 1u);
    lg->write_word(MMR_HUD_PANEL_WORDS + 4u, 2u);
    a0 = sext16(g->read_half(0x800BDD60u)) + 2u;
    a3 = g->read_half(pos);
    a2 = g->read_half(pos + 2u);
    w = g->read_half(0x800BDD60u);
    h = g->read_half(0x800BDD62u);
    a2 += 6u;
    lg->write_half(MMR_HUD_PANEL_RECTS + 10u, (uint16_t)a2);
    lg->write_half(MMR_HUD_PANEL_RECTS + 2u, (uint16_t)a2);
    lg->write_half(MMR_HUD_PANEL_RECTS + 12u, (uint16_t)w);
    lg->write_half(MMR_HUD_PANEL_RECTS + 4u, (uint16_t)w);
    lg->write_half(MMR_HUD_PANEL_RECTS + 14u, (uint16_t)h);
    lg->write_half(MMR_HUD_PANEL_RECTS + 6u, (uint16_t)h);
    a3 += mul_lo(t0, a0) + 8u;
    lg->write_half(MMR_HUD_PANEL_RECTS + 8u, (uint16_t)a3);
    lg->write_half(MMR_HUD_PANEL_RECTS, (uint16_t)a3);
    sheets = g->read_word(MMR_HUD_SHEETS);
    if (!mmr_hud_score_icons(lg, hsp, pos, sheets + 924u, sheets + 1064u, sheets + 1092u, 0x800BDD5Cu, from, to, v0)) {
        b13_undo(g);
        return 0;
    }
    return 1;
}

/* GAME.BIN 0x80098BC4 HudScoreRow(x, y, mirror, slot; t5, t1, t4 on the stack): the per-racer VS score row. pos = (x +- (HUD scale * the width word >> 12),
 * y + 14) in the frame (`csp` is the caller's sp; minus when the low byte of `mirror` is not 0); the points-to-win value (word 0x80065A14 bits 25-29) picks
 * the layout: 8 / 12 / 16 / 20 (rect record 0x800BDD5C / 64 / 6C / 74, sprite sheets + 924 / 952 / 980 / 1008, x adjusted by +34 / +35 / +35 / +34 or
 * -76 / -92 / -82 / -91, then added -6 / -6 / -4 / -3, y + 6 / 6 / 5 / 5, 2 * t4 more); the panel slot is `slot`, or the word +44 of the state slot
 * (0x80065A0C + 48 slot) when the state word +4 bits 6-8 are 1; its rectangle, 0x800C1168 + 8 * panel, is stored (x, y, w, h) and the word
 * 0x800C11A8 + 4 * panel = the state slot's word +52; then HudScoreIcons(pos, sprite, sheets + 1036 + 28 t5, 0; rect, t1, t4). v0 = its v0. Declines
 * another points-to-win value (the original breaks) before any store, and like HudScoreIcons (stores undone). */
int mmr_hud_score_row(const MmrGuest* g, uint32_t csp, uint32_t x, uint32_t y, uint32_t mirror, uint32_t slot, uint32_t t5, uint32_t t1, uint32_t t4, uint32_t* v0)
{
    const MmrGuest* lg;
    uint32_t hsp = csp - 48u, pos = hsp + 32u, dx, n, rect, sprite, adj_on, adj_off, adj_t0, adj_a1, px, panel, t7, st, sheets, iconA, a2, xs;
    n = (g->read_word(0x80065A14u) >> 25) & 0x1Fu;
    switch (n) {
    case 8u:  rect = 0x800BDD5Cu; sprite = 924u;  adj_on = 34u; adj_off = 0xFFFFFFB4u; adj_t0 = 0xFFFFFFFAu; adj_a1 = 6u; break;
    case 12u: rect = 0x800BDD64u; sprite = 952u;  adj_on = 35u; adj_off = 0xFFFFFFA4u; adj_t0 = 0xFFFFFFFAu; adj_a1 = 6u; break;
    case 16u: rect = 0x800BDD6Cu; sprite = 980u;  adj_on = 35u; adj_off = 0xFFFFFFAEu; adj_t0 = 0xFFFFFFFCu; adj_a1 = 5u; break;
    case 20u: rect = 0x800BDD74u; sprite = 1008u; adj_on = 34u; adj_off = 0xFFFFFFA5u; adj_t0 = 0xFFFFFFFDu; adj_a1 = 5u; break;
    default: return 0;
    }
    lg = b15_logging_guest(g);
    dx = (uint32_t)((int32_t)mul_lo(sext16(g->read_half(MMR_HUD_SCALE)), sext16(g->read_half(MMR_HUD_SCREEN_W))) >> 12);
    px = (mirror & 0xFFu) == 0u ? x + dx : x - dx;
    lg->write_half(pos, (uint16_t)px);
    lg->write_half(pos + 2u, (uint16_t)(y + 14u));
    xs = sext16(g->read_half(pos));
    px = (mirror & 0xFFu) != 0u ? xs + adj_on : xs + adj_off;
    lg->write_half(pos, (uint16_t)px);
    st = 0x80065A0Cu;
    panel = ((g->read_word(st + 4u) >> 6) & 7u) == 1u ? g->read_word(st + 48u * slot + 44u) : slot;
    t7 = mul_lo(t4, sext16(g->read_half(rect + 4u)));
    px = g->read_half(pos) + t7 + mul_lo(t4, 2u) + adj_t0;
    lg->write_half(MMR_HUD_PANEL_RECTS + (panel << 3), (uint16_t)px);
    lg->write_half(MMR_HUD_PANEL_RECTS + (panel << 3) + 2u, (uint16_t)(g->read_half(pos + 2u) + adj_a1));
    lg->write_half(MMR_HUD_PANEL_RECTS + (panel << 3) + 4u, g->read_half(rect + 4u));
    lg->write_half(MMR_HUD_PANEL_RECTS + (panel << 3) + 6u, g->read_half(rect + 6u));
    lg->write_word(MMR_HUD_PANEL_WORDS + (panel << 2), g->read_word(st + 48u * slot + 52u));
    a2 = t5 * 28u + 1036u;
    sheets = g->read_word(MMR_HUD_SHEETS);
    iconA = sheets + a2;
    if (!mmr_hud_score_icons(lg, hsp, pos, sheets + sprite, iconA, 0u, rect, t1, t4, v0)) {
        b13_undo(g);
        return 0;
    }
    return 1;
}

/* GAME.BIN 0x8009AB24 HudPanelBackground(racer, x, y, mirror; t0, t2 on the stack): the VS panel of a racer. With exactly two racers (word 0x80065A10 bits 9-12)
 * only the racer whose slot (half racer +0x336) is 0 draws, the shared HudScorePanel(y, t0, t2); with other counts every racer draws HudScoreRow(x - 68
 * unless the low byte of `mirror` is not 0, y, mirror, slot; the state slot's word +52, t0, t2). v0 = y. Declines like its callees. */
int mmr_hud_panel_background(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t x, uint32_t y, uint32_t mirror, uint32_t t0, uint32_t t2, uint32_t* v0)
{
    uint32_t slot = g->read_half(racer + 0x336u), r;
    if (((g->read_word(0x80065A0Cu + 4u) >> 9) & 0xFu) == 2u) {
        if (slot == 0u && !mmr_hud_score_panel(g, sp - 40u, y, t0, t2, &r))
            return 0;
        *v0 = y;
        return 1;
    }
    if (!mmr_hud_score_row(g, sp - 40u, (mirror & 0xFFu) != 0u ? x : x - 68u, y, mirror & 0xFFu, slot, g->read_word(0x80065A0Cu + 48u * slot + 52u), t0, t2, &r))
        return 0;
    *v0 = y;
    return 1;
}

#define MMR_B16_BSP_MAX 64u              /* hit records BspHitsPlaneOffsets handles (the list holds 33 at most); a count of 0 makes the original run 2^32 turns */
#define MMR_BSP_POLY_TABLE 0x800C10E0u   /* word: the table the polygon index of a hit record points into (4 bytes per index unit) */

/* (a * b) >> 12 of the 64-bit signed product, its low 32 bits: the original's `mult; mfhi; mflo; sll hi, 20; srl lo, 12; or`. */
static uint32_t mul_shift12(uint32_t a, uint32_t b)
{
    int64_t p = (int64_t)(int32_t)a * (int64_t)(int32_t)b;
    uint32_t hi = (uint32_t)((uint64_t)p >> 32), lo = (uint32_t)p;
    return (hi << 20) | (lo >> 12);
}

/* The body of BspPlaneHeightAtPoint 0x8001B1B0, whose arguments are registers set up by BspHitsPlaneOffsets: the point at `pt` (words x, z), the plane
 * base (t1, t2), the height offset t3, the two edge vectors (s0, s1), (s2, s3), the inverse determinant s4, and the two height deltas d32 / d36 the caller
 * keeps in its frame. Two barycentric weights w1 = ((z - t2) * s0 - (x - t1) * s1) * s4 >> 12 and w2 = ((x - t1) * s3 - (z - t2) * s2) * s4 >> 12 (each
 * cut to 32 bits, stored in the frame words +40 / +44 by the original), clamped to >= 0; the result = (w1 * d32 >> 12) + (w2 * d36 >> 12) + t3. out[0..4] =
 * the result, w1, w2 (clamped) and the original's final t4 / t5 / v1 registers. 0 = one of the original's sub / add would overflow. */
typedef struct {
    uint32_t v0, w1, w2, t4, t5, v1;
} BspHeight;

static int bsp_plane_height(const MmrGuest* g, uint32_t pt, uint32_t t1, uint32_t t2, uint32_t t3, uint32_t s0, uint32_t s1, uint32_t s2, uint32_t s3,
                            uint32_t s4, uint32_t d32, uint32_t d36, BspHeight* o)
{
    uint32_t t4 = g->read_word(pt), t5 = g->read_word(pt + 4u), v0, v1, w1, w2, lo;
    if (sub_overflows(t4, t1))
        return 0;
    t4 -= t1;
    if (sub_overflows(t5, t2))
        return 0;
    t5 -= t2;
    v0 = mul_lo(t5, s0);
    v1 = mul_lo(t4, s1);
    if (sub_overflows(v0, v1))
        return 0;
    w1 = mul_shift12(s4, v0 - v1);
    v0 = mul_lo(t4, s3);
    v1 = mul_lo(t5, s2);
    if (sub_overflows(v0, v1))
        return 0;
    w2 = mul_shift12(s4, v0 - v1);
    if ((int32_t)w1 < 0)
        w1 = 0u;
    if ((int32_t)w2 < 0)
        w2 = 0u;
    t4 = mul_shift12(w1, d32);
    lo = (uint32_t)((int64_t)(int32_t)w2 * (int64_t)(int32_t)d36);
    t5 = mul_shift12(w2, d36);
    if (add_overflows(t4, t5))
        return 0;
    t4 += t5;
    if (add_overflows(t4, t3))
        return 0;
    o->v0 = t4 + t3;
    o->w1 = w1;
    o->w2 = w2;
    o->t4 = t4;
    o->t5 = t5;
    o->v1 = lo >> 12;
    return 1;
}

/* EXE 0x8001B1B0 BspPlaneHeightAtPoint, private ABI: v0 = the point pointer; t1, t2, t3, s0..s4 and the caller's frame base t8 (words +32 / +36 in) as
 * above. Writes the frame words t8 + 40 / + 44 (w1, w2) as the original does and gives v0, v1, t4, t5. Declines where an add / sub would overflow. */
int mmr_bsp_plane_height_at_point(const MmrGuest* g, uint32_t pt, uint32_t t1, uint32_t t2, uint32_t t3, uint32_t s0, uint32_t s1, uint32_t s2, uint32_t s3,
                                  uint32_t s4, uint32_t t8, uint32_t* v0, uint32_t* v1, uint32_t* t4, uint32_t* t5)
{
    BspHeight o;
    if (!bsp_plane_height(g, pt, t1, t2, t3, s0, s1, s2, s3, s4, g->read_word(t8 + 32u), g->read_word(t8 + 36u), &o))
        return 0;
    g->write_word(t8 + 40u, o.w1);
    g->write_word(t8 + 44u, o.w2);
    *v0 = o.v0;
    *v1 = o.v1;
    *t4 = o.t4;
    *t5 = o.t5;
    return 1;
}

/* EXE 0x8001AFA4 BspHitsPlaneOffsets(hits, count): the second pass over the BspWalk hit list (56-byte records): for a record whose u16 polygon index +52 is not
 * 0xFFFF the plane (six words at [0x800C10E0] + 4 * index) gives the height above the plane of the two segment end points (+8 and +20) through
 * BspPlaneHeightAtPoint: stored at +24 and +28; the start (+24) of a record whose predecessor had a plane is the predecessor's end (+28), and the
 * start of a record with a plane after one without also becomes the predecessor's +28. A record without a plane gets +24 = the predecessor's +28 (or
 * 0xFFFF for the first) and +28 = 0xFFFF. v0 = the frame base (the original's sp after its `addi sp, sp, -48`): `sp` is the caller's. Declines a count of
 * 0 or above 64 and any add / sub of the original that would overflow, and a zero determinant (the original divides by zero); stores undone. */
int mmr_bsp_hits_plane_offsets(const MmrGuest* g, uint32_t sp, uint32_t hits, uint32_t count, uint32_t* v0)
{
    uint32_t i, a2, a3, pidx, t0, w[6], t1, t2, t3, s0, s1, s2, s3, s4, d32, d36, h, v;
    BspHeight o;
    if (count == 0u || count > MMR_B16_BSP_MAX)
        return 0;
    b13_log_reset();
    for (i = 0u; i < count; ++i) {
        a2 = hits + 56u * i;
        a3 = a2 - 56u;
        pidx = g->read_half(a2 + 52u);
        if (pidx == 0xFFFFu) {
            if (i != 0u)
                b13_st(g, a2 + 24u, 4u, g->read_word(a3 + 28u));
            else
                b13_st(g, a2 + 24u, 4u, 0xFFFFu);
            b13_st(g, a2 + 28u, 4u, 0xFFFFu);
            continue;
        }
        t0 = g->read_word(MMR_BSP_POLY_TABLE);
        if (add_overflows(t0, pidx << 2))
            goto fail;
        t0 += pidx << 2;
        for (v = 0u; v < 6u; ++v)
            w[v] = g->read_word(t0 + 4u * v);
        t1 = sext16(w[0]);
        t2 = (uint32_t)((int32_t)w[0] >> 16);
        t3 = 0u - sext16(w[1]);
        s2 = sext16(w[2]) - t1;
        s3 = (uint32_t)((int32_t)w[2] >> 16) - t2;
        d32 = (0u - sext16(w[3])) - t3;
        s0 = sext16(w[4]) - t1;
        s1 = (uint32_t)((int32_t)w[4] >> 16) - t2;
        d36 = (0u - sext16(w[5])) - t3;
        s4 = mul_lo(s3, s0);
        v = mul_lo(s2, s1);
        if (sub_overflows(s4, v))
            goto fail;
        s4 -= v;
        if (s4 == 0u)
            goto fail;
        s4 = mul_shift12((uint32_t)((int32_t)0x01000000 / (int32_t)s4), 0x1000u);
        if (i == 0u || g->read_half(a3 + 52u) == 0xFFFFu) {
            if (!bsp_plane_height(g, a2, t1, t2, t3, s0, s1, s2, s3, s4, d32, d36, &o))
                goto fail;
            h = g->read_word(a2 + 8u);
            if (sub_overflows(h, o.v0))
                goto fail;
            h -= o.v0;
            b13_st(g, a2 + 24u, 4u, h);
            if (i != 0u)
                b13_st(g, a3 + 28u, 4u, h);
        } else {
            b13_st(g, a2 + 24u, 4u, g->read_word(a3 + 28u));
        }
        if (!bsp_plane_height(g, a2 + 12u, t1, t2, t3, s0, s1, s2, s3, s4, d32, d36, &o))
            goto fail;
        h = g->read_word(a2 + 20u);
        if (sub_overflows(h, o.v0))
            goto fail;
        b13_st(g, a2 + 28u, 4u, h - o.v0);
    }
    *v0 = sp - 48u;
    return 1;
fail:
    b13_undo(g);
    return 0;
}

#define MMR_B16_PRIMS_BLOCKS  600u       /* primitive blocks ModelPrimsPrepare may walk before the C gives up (declined before any store) */
#define MMR_B16_PRIMS_RECORDS 8000u      /* primitive records it may touch in one call */

/* The 24 block types of a model primitive list (the jump table at 0x80063440; the types 8..15 and above 23 are the original's `break`): the record size,
 * the offsets of the texture page half and the CLUT half (0 = the type has none), the colour bytes set to 128 and the GPU code byte. */
typedef struct {
    uint8_t stride, page, clut, ncol, code;
    uint8_t cols[12];
} PrimType;

static const PrimType k_prim_types[24] = {
    /*  0 */ {32, 0, 0, 0, 0, {0}},
    /*  1 */ {40, 0, 0, 0, 0, {0}},
    /*  2 */ {44, 42, 38, 3, 35, {32, 33, 34}},
    /*  3 */ {52, 50, 46, 3, 43, {40, 41, 42}},
    /*  4 */ {40, 0, 0, 0, 0, {0}},
    /*  5 */ {52, 0, 0, 0, 0, {0}},
    /*  6 */ {52, 50, 46, 9, 35, {32, 33, 34, 36, 37, 38, 40, 41, 42}},
    /*  7 */ {64, 62, 58, 12, 43, {40, 41, 42, 44, 45, 46, 48, 49, 50, 52, 53, 54}},
    /*  8 */ {0, 0, 0, 0, 0, {0}},
    /*  9 */ {0, 0, 0, 0, 0, {0}},
    /* 10 */ {0, 0, 0, 0, 0, {0}},
    /* 11 */ {0, 0, 0, 0, 0, {0}},
    /* 12 */ {0, 0, 0, 0, 0, {0}},
    /* 13 */ {0, 0, 0, 0, 0, {0}},
    /* 14 */ {0, 0, 0, 0, 0, {0}},
    /* 15 */ {0, 0, 0, 0, 0, {0}},
    /* 16 */ {32, 0, 0, 0, 0, {0}},
    /* 17 */ {40, 0, 0, 0, 0, {0}},
    /* 18 */ {44, 42, 38, 3, 35, {32, 33, 34}},
    /* 19 */ {52, 50, 46, 3, 43, {40, 41, 42}},
    /* 20 */ {56, 0, 0, 0, 0, {0}},
    /* 21 */ {76, 0, 0, 0, 0, {0}},
    /* 22 */ {68, 66, 62, 9, 51, {48, 49, 50, 52, 53, 54, 56, 57, 58}},
    /* 23 */ {88, 86, 82, 12, 67, {64, 65, 66, 68, 69, 70, 72, 73, 74, 76, 77, 78}}
};

#define MMR_PRIMS_JUMP_TABLE 0x80063440u /* the original's jump table: the code address of each block type's case */
static const uint32_t k_prim_targets[24] = {
    0x800258C4u, 0x8002595Cu, 0x8002544Cu, 0x80025564u, 0x80025910u, 0x800259A8u, 0x800254CCu, 0x800255E4u,
    0x80025B2Cu, 0x80025B2Cu, 0x80025B2Cu, 0x80025B2Cu, 0x80025B2Cu, 0x80025B2Cu, 0x80025B2Cu, 0x80025B2Cu,
    0x800259F4u, 0x80025A8Cu, 0x80025688u, 0x800257A0u, 0x80025A40u, 0x80025AD8u, 0x80025708u, 0x80025820u
};

/* The read-only walk of a primitive list: block headers (u16 type, u16 count) up to a type or a count of 0xFFFF, each block followed by count records of
 * its type's size. 0 = the original would break (a type of 8..15 or above 23) or the walk is longer than the limits. (The stores of the original land
 * inside the records, never on a header, so the walk is the same before and after them.) */
static int prims_scan_stores(const MmrGuest* g, uint32_t list, uint32_t* stores)
{
    uint32_t p = list, blocks = 0u, recs = 0u, type, count;
    *stores = 0u;
    for (;;) {
        type = g->read_half(p);
        if (type == 0xFFFFu)
            return 1;
        count = g->read_half(p + 2u);
        if (count == 0xFFFFu)
            return 1;
        if (type >= 24u || (type >= 8u && type < 16u))
            return 0;
        if (g->read_word(MMR_PRIMS_JUMP_TABLE + 4u * type) != k_prim_targets[type])       /* a table entry the original has no case for: its code runs */
            return 0;
        if (++blocks > MMR_B16_PRIMS_BLOCKS)
            return 0;
        recs += count;
        if (recs > MMR_B16_PRIMS_RECORDS)
            return 0;
        if (k_prim_types[type].page != 0u)
            *stores += count * (3u + k_prim_types[type].ncol);       /* page, CLUT, the colour bytes and the code byte of each record */
        p += 4u + count * k_prim_types[type].stride;
    }
}

static int prims_scan(const MmrGuest* g, uint32_t list)
{
    uint32_t stores;
    return prims_scan_stores(g, list, &stores);
}

/* EXE 0x800253D8 ModelPrimsPrepare(list, pageAdd, clutAdd, mode): walks the blocks of the primitive list and for every record of a type that has them adds
 * pageAdd / clutAdd to the texture page and CLUT halves (cut to 16 bits), sets the colour bytes to 128 and the GPU code byte to (byte & 0xFF) | 0 (mode 0
 * and others), (byte & 0xFE) (mode 2) or (byte & 0xFF) | 2 (mode 1); the half +22 is rewritten with itself. v0 = 0xFFFF. Declines (before any store) a
 * list with a block type the original breaks on, or longer than 600 blocks / 8000 records. */
int mmr_model_prims_prepare(const MmrGuest* g, uint32_t list, uint32_t page_add, uint32_t clut_add, uint32_t mode, uint32_t* v0)
{
    uint32_t p = list, type, count, n, rec, k, t3 = mode == 2u ? 254u : 255u, t4 = mode == 1u ? 2u : 0u, pg, cl;
    const PrimType* d;
    if (!prims_scan(g, list))
        return 0;
    for (;;) {
        type = g->read_half(p);
        if (type == 0xFFFFu)
            break;
        count = g->read_half(p + 2u);
        if (count == 0xFFFFu)
            break;
        d = &k_prim_types[type];
        rec = p + 4u;
        for (n = 0u; n < count; ++n, rec += d->stride) {
            if (d->page != 0u) {
                pg = g->read_half(rec + d->page) + page_add;
                cl = g->read_half(rec + d->clut) + clut_add;
                g->write_half(rec + d->page, (uint16_t)pg);
                g->write_half(rec + d->clut, (uint16_t)cl);
                pg = g->read_byte(rec + d->code);
                for (k = 0u; k < d->ncol; ++k)
                    g->write_byte(rec + d->cols[k], 128u);
                g->write_byte(rec + d->code, (uint8_t)((pg & t3) | t4));
            }
        }
        p = rec;
    }
    *v0 = 0xFFFFu;
    return 1;
}

/* EXE 0x80025B4C ModelLoadParts(chunk, dst, column, mode; extra on the stack): builds the 16-byte part records at dst for the three detail sets of a model
 * chunk and prepares each part's primitive list with ModelPrimsPrepare(list, column & 0xF, (column << 2) & 0x3C, mode). The chunk: word +0 = the offset of
 * the part table (8-byte entries, the word at +0 is a list offset), words +36 / +48 = offsets of two optional tables (0 = none), the u16 counts +12 / +14 /
 * +16 of the three sets, +40 of the extra parts. A part record: +0 = chunk + the list offset, +4 = the table entry's address, +8 = the first optional
 * table's pointer (advanced 16 a part when not null), +12 = 0, or for the first set with the second optional table a pointer into it (s1 + 4), whose
 * entry (kind byte +6 equal to 1, 6 or 7) has its words +60 and +64 relocated (+ its address) when not 0, and the table advances by its first word. The extra
 * parts (the stack word +16 not 0) have both pointers 0. The mode word is kept at the caller's argument home (csp + 12) and read back. v0 = the address after
 * the last part record. Declines (every store undone) when a list is one the original breaks on or longer than the limits, or the logged stores would
 * not fit the undo log. */
int mmr_model_load_parts(const MmrGuest* g, uint32_t csp, uint32_t chunk, uint32_t dst, uint32_t column, uint32_t mode, uint32_t* v0)
{
    const MmrGuest* lg = b15_logging_guest(g);
    uint32_t t0 = chunk, page_add = column & 0xFu, clut_add = (column << 2) & 0x3Cu, s3 = dst, s4, s6, s1, s5, fp = chunk, s7, s2, a0, v, list, stores, r;
    s4 = t0 + g->read_word(t0);
    lg->write_word(csp + 12u, mode);
    v = g->read_word(t0 + 36u);
    s6 = v == 0u ? 0u : t0 + v;
    v = g->read_word(t0 + 48u);
    s1 = v == 0u ? 0u : t0 + v;
    for (s5 = 0u; s5 < 3u; ++s5, fp += 2u) {
        s7 = g->read_half(fp + 12u);
        for (s2 = 0u; s2 < s7; ++s2, s4 += 8u, s3 += 16u) {
            if (g_b13_log_n + 8u > MMR_B13_LOG_MAX)
                goto fail;
            lg->write_word(s3, t0 + g->read_word(s4));
            lg->write_word(s3 + 4u, s4);
            lg->write_word(s3 + 8u, s6);
            if (s1 == 0u || s5 != 0u) {
                lg->write_word(s3 + 12u, 0u);
            } else {
                a0 = s1 + 4u;
                lg->write_word(s3 + 12u, a0);
                v = g->read_byte(a0 + 6u);
                if (v == 1u || (v >= 6u && v < 8u)) {
                    v = g->read_word(a0 + 60u);
                    if (v != 0u)
                        lg->write_word(a0 + 60u, v + a0);
                    a0 = g->read_word(s3 + 12u);
                    v = g->read_word(a0 + 64u);
                    if (v != 0u)
                        lg->write_word(a0 + 64u, v + a0);
                }
            }
            list = g->read_word(s3);
            if (!prims_scan_stores(g, list, &stores) || g_b13_log_n + stores > MMR_B13_LOG_MAX)
                goto fail;
            if (!mmr_model_prims_prepare(lg, list, page_add, clut_add, g->read_word(csp + 12u), &r))
                goto fail;
            if (s6 != 0u)
                s6 += 16u;
            if (s1 != 0u && s5 == 0u)
                s1 += g->read_word(s1);
        }
    }
    if (g->read_word(csp + 16u) != 0u) {
        s7 = g->read_half(t0 + 40u);
        for (s2 = 0u; s2 < s7; ++s2, s3 += 16u) {
            if (g_b13_log_n + 8u > MMR_B13_LOG_MAX)
                goto fail;
            lg->write_word(s3, t0 + g->read_word(s4));
            lg->write_word(s3 + 4u, s4);
            s4 += 8u;
            lg->write_word(s3 + 8u, 0u);
            lg->write_word(s3 + 12u, 0u);
            list = g->read_word(s3);
            if (!prims_scan_stores(g, list, &stores) || g_b13_log_n + stores > MMR_B13_LOG_MAX)
                goto fail;
            if (!mmr_model_prims_prepare(lg, list, page_add, clut_add, g->read_word(csp + 12u), &r))
                goto fail;
        }
    }
    *v0 = s3;
    return 1;
fail:
    b13_undo(g);
    return 0;
}

/* ---- Batch 17: the model and track loaders, the backdrop sprites, the point-win banner and the polygon transform ----------------------
 * Same conventions as batches 13 to 16: every int function returns 0 = declined (nothing written, GTE words and completion time as
 * they were) or 1 = done (*v0 = the original's v0 where there is a v0 argument); the uint32_t ones cannot decline. `sp` / `csp` is the
 * caller's stack pointer where the original works in its own frame (the dead stores of the frame, saved registers, are not reproduced,
 * except the words a callee reads back). ---- */

#ifndef MMR_B17_BLOCKS_MAX
#define MMR_B17_BLOCKS_MAX 400u          /* blocks BlockGroupsPark walks per pass before it gives up (a list that never ends) */
#endif
#ifndef MMR_B17_TRACK_STEPS
#define MMR_B17_TRACK_STEPS 30000u       /* cells / entries TrackLoadBlocks visits before it gives up */
#endif
#define MMR_BACKDROPS 0x80078900u        /* the 60-byte backdrop sprite records */

/* GAME.BIN 0x8009AE54 HudPanelRect(racer): the 8-byte rectangle record at 0x800C1168 of the panel index u16 racer+0x336, which in the mode 1 of the
 * game word 0x80065A10 (state block +4 bits 6-8) is the word +0x2C of the 48-byte entry of that index in the state block. */
static uint32_t hud_panel_index(const MmrGuest* g, uint32_t racer)
{
    uint32_t idx = g->read_half(racer + 0x336u);
    if (((g->read_word(MMR_STATE_BASE + 4u) >> 6) & 7u) == 1u)
        idx = g->read_word(MMR_STATE_BASE + idx * 48u + 0x2Cu);
    return idx;
}

uint32_t mmr_hud_panel_rect(const MmrGuest* g, uint32_t racer)
{
    return 0x800C1168u + (hud_panel_index(g, racer) << 3);
}

/* GAME.BIN 0x8009AEBC HudPanelColour(racer): the word at 0x800C11A8 + 4 * the same panel index. */
uint32_t mmr_hud_panel_colour(const MmrGuest* g, uint32_t racer)
{
    return g->read_word(0x800C11A8u + (hud_panel_index(g, racer) << 2));
}

/* EXE 0x80033AD8 AiHintKill(hint): bit 0 of the half +0x32 set; v0 = 1. */
uint32_t mmr_ai_hint_kill(const MmrGuest* g, uint32_t hint)
{
    g->write_half(hint + 50u, (uint16_t)(g->read_half(hint + 50u) | 1u));
    return 1u;
}

/* GAME.BIN 0x800AB944 EffectObjectRelease(effect): the hint object at +0x10 (when not null) is killed (AiHintKill) and the pointer cleared; the
 * owner [effect + 0xC] (when not null) loses its back pointer word +0x2AC when it points at the effect. v0: with an owner the word +0x2AC read, else
 * 1 when a hint was killed, else left as the caller had it. Returns 1 when v0 is set, 0 when it is left alone. Cannot decline. */
int mmr_effect_object_release(const MmrGuest* g, uint32_t effect, uint32_t* v0)
{
    uint32_t hint = g->read_word(effect + 0x10u), owner, w;
    int set = 0;
    if (hint != 0u) {
        *v0 = mmr_ai_hint_kill(g, hint);
        set = 1;
        g->write_word(effect + 0x10u, 0u);
    }
    owner = g->read_word(effect + 0xCu);
    if (owner != 0u) {
        w = g->read_word(owner + 0x2ACu);
        *v0 = w;
        set = 1;
        if (w == effect)
            g->write_word(owner + 0x2ACu, 0u);
    }
    return set;
}

/* GAME.BIN 0x800A0568 PointWinBannerStart(player): sets up the banner words at 0x800C1218 .. 0x800C12A0: the player, the screen half sizes (the s16 words
 * +12 / +14 of 0x8007924C, halved towards zero), the panel rectangle (HudPanelRect of the player's racer) and its colour (HudPanelColour), the camera
 * scale vector 0x80064C5C negated (and negated again when FeatureOn(8)), and the two reciprocals 0x46000 / y and 0x14000 / y of the second one. v0 =
 * 0x800C0000. Declines (every store undone) a zero divisor, where the original breaks. */
int mmr_point_win_banner_start(const MmrGuest* g, uint32_t player, uint32_t* v0)
{
    const MmrGuest* lg = b15_logging_guest(g);
    uint32_t s0 = MMR_RACER_TABLE + (player << 2), racer, wid, hgt, rect, v, fo, d;
    lg->write_word(0x800C1288u, player);
    lg->write_word(0x800C1248u, 0u);
    lg->write_word(0x800C1260u, 0u);
    lg->write_word(0x800C1238u, 0u);
    racer = g->read_word(s0);
    lg->write_word(0x800C1290u, 0u);
    wid = g->read_half(0x8007924Cu + 12u);
    hgt = g->read_half(0x8007924Cu + 14u);
    lg->write_word(0x800C1268u, 0u);
    wid = sext16(wid);
    v = wid + (wid >> 31);
    lg->write_word(0x800C1278u, (uint32_t)((int32_t)v >> 1));
    hgt = sext16(hgt);
    v = hgt + (hgt >> 31);
    lg->write_word(0x800C1280u, (uint32_t)((int32_t)v >> 1));
    lg->write_word(0x800C1250u, wid);
    rect = mmr_hud_panel_rect(g, racer);
    racer = g->read_word(s0);
    lg->write_word(0x800C1268u, 0xFFFFF000u);
    lg->write_word(0x800C1298u, sext16(g->read_half(rect)));
    v = sext16(g->read_half(rect + 2u));
    lg->write_word(0x800C12A0u, v);
    lg->write_word(0x800C1258u, mmr_hud_panel_colour(g, racer));
    lg->write_word(0x800C1270u, 0u);
    v = sext16(g->read_half(rect + 4u));
    v = v + (v >> 31);
    lg->write_word(0x800C1230u, (uint32_t)((int32_t)v >> 1) - 1u);
    lg->write_word(0x800C1220u, 0u - g->read_word(0x80064C5Cu));
    lg->write_word(0x800C1228u, 0u - g->read_word(0x80064C60u));
    if (!mmr_feature_on(g, 8u, &fo))
        goto fail;
    if ((fo & 0xFFu) != 0u) {
        uint32_t a = g->read_word(0x800C1220u), b = g->read_word(0x800C1228u);
        lg->write_word(0x800C1220u, 0u - a);
        lg->write_word(0x800C1228u, 0u - b);
    }
    d = g->read_word(0x800C1228u);
    if (d == 0u)
        goto fail;
    lg->write_word(0x800C1218u, (uint32_t)((int32_t)0x00046000 / (int32_t)d));
    lg->write_word(0x800C1240u, (uint32_t)((int32_t)0x00014000 / (int32_t)d));
    *v0 = 0x800C0000u;
    return 1;
fail:
    b13_undo(g);
    return 0;
}

/* EXE 0x80024E8C ModelDataParse(data, out): the header of a model data file at `data` into the record `out`: the counts (u16 +12 / +14 / +16 / +20 /
 * +22), the running totals (words out+0x21C / +0x220 / +0x224), the three table pointers (data + word +4 / +8) and, for up to 127 parts, the part
 * pointers (data + the first word of each 12-byte entry of the table) at out+8 + 4 i. v0 = out, or 0 for no parts and for more than 127. Everything
 * the original reads again (the count u16 +22 four times, the loop bound after every part) is read again here. Cannot decline. */
uint32_t mmr_model_data_parse(const MmrGuest* g, uint32_t data, uint32_t out)
{
    uint32_t v0, v1, a0, a2, n;
    v0 = g->read_half(data + 12u);
    g->write_word(out + 0x21Cu, 0u);
    g->write_half(out + 0x214u, (uint16_t)v0);
    a0 = v0 & 0xFFFFu;
    v0 = g->read_word(out + 0x21Cu);
    v1 = g->read_half(data + 14u);
    v0 += a0;
    g->write_half(out + 0x216u, (uint16_t)v1);
    a0 = g->read_half(out + 0x216u);
    g->write_word(out + 0x220u, v0);
    v1 = g->read_half(data + 16u);
    v0 += a0;
    g->write_half(out + 0x218u, (uint16_t)v1);
    g->write_word(out + 0x224u, v0);
    g->write_word(out + 0x20Cu, g->read_half(data + 20u));
    g->write_word(out, data + g->read_word(data + 4u));
    if (g->read_half(data + 22u) == 0u) {
        g->write_word(out + 0x208u, 0u);
        return 0u;
    }
    a2 = data + g->read_word(data + 8u);
    g->write_word(out + 4u, a2);
    v1 = g->read_half(data + 22u);
    g->write_word(out + 0x208u, 2u);
    g->write_word(out + 0x210u, v1);
    if (!(g->read_half(data + 22u) < 128u))
        return 0u;
    if (g->read_half(data + 22u) == 0u)
        return out;
    a0 = out;
    v1 = 0u;
    do {
        ++v1;
        v0 = g->read_word(a2);
        a2 += 12u;
        g->write_word(a0 + 8u, data + v0);
        n = g->read_half(data + 22u);
        a0 += 4u;
    } while (v1 < n);
    return out;
}

/* EXE 0x800341D0 CharacterModelBuild(index, column, dst): the model slot index * 616 + 0x80076664: its chunk (word +0) is loaded with ModelLoadParts(chunk,
 * dst, column, 0; the extra flag 1 on the stack), word +4 = dst; the half +0x238 = (column << 2) & 0x3C, the word +0x238 bits 16-19 = the chunk's u16
 * +0x12 & 0xF, the word +0x23C = the optional table (chunk + word +0x20, when those bits are not 0, else 0); ten words from +0x240: the 288-byte
 * entries of the table after its first 16 bytes while their number (u16 +0x23A & 0xF, read each time) is above the index, else 0; the word +0x238 bits
 * 20-28 set by the jump table 0x80063CF4 of the index (below 12; the other indices clear the bits); then ModelDataParse(chunk, slot + 8). v0 = the
 * result of ModelLoadParts. `csp` is the caller's sp (the frame holds the extra flag). Declines (every store undone) ModelLoadParts' declines and a
 * jump table target that is not one of the eight cases (or the one the original keeps for the others). */
int mmr_character_model_build(const MmrGuest* g, uint32_t csp, uint32_t index, uint32_t column, uint32_t dst, uint32_t* v0)
{
    const MmrGuest* lg = b15_logging_guest(g);
    uint32_t fsp = csp - 48u, s1 = 0x80076664u + index * 616u, s3, s4, v, a0, a1, bits, target, r;
    s3 = g->read_word(s1);
    lg->write_word(s1 + 4u, dst);
    lg->write_word(fsp + 16u, 1u);
    if (!mmr_model_load_parts(lg, fsp, s3, dst, column, 0u, &r))
        goto fail;
    s4 = r;
    if (g_b13_log_n + 16u > MMR_B13_LOG_MAX)                  /* the 13 stores up to the jump table lookup (the last place this can decline) must fit the log */
        goto fail;
    lg->write_half(s1 + 0x238u, (uint16_t)((column << 2) & 0x3Cu));
    v = (g->read_word(s1 + 0x238u) & 0xFFF0FFFFu) | ((g->read_half(s3 + 0x12u) & 0xFu) << 16);
    lg->write_word(s1 + 0x238u, v);
    if ((v & 0x000F0000u) != 0u) {
        v = s3 + g->read_word(s3 + 0x20u);
        a1 = v + 16u;
        lg->write_word(s1 + 0x23Cu, v);
    } else {
        a1 = 0u;
        lg->write_word(s1 + 0x23Cu, 0u);
    }
    for (a0 = 0u; a0 < 10u; ++a0) {
        if (a0 < (g->read_half(s1 + 0x23Au) & 0xFu)) {
            lg->write_word(s1 + 0x240u + 4u * a0, a1);
            a1 += 0x120u;
        } else {
            lg->write_word(s1 + 0x240u + 4u * a0, 0u);
        }
    }
    if (index < 12u) {
        target = g->read_word(0x80063CF4u + 4u * index);
        switch (target) {
        case 0x8003430Cu: bits = 0x00400000u; break;
        case 0x80034324u: bits = 0x00800000u; break;
        case 0x8003433Cu: bits = 0x01800000u; break;
        case 0x80034354u: bits = 0x01000000u; break;
        case 0x8003436Cu: bits = 0x03000000u; break;
        case 0x80034384u: bits = 0x0F000000u; break;
        case 0x8003439Cu: bits = 0x10000000u; break;
        case 0x800343B4u: bits = 0x1C000000u; break;
        case 0x800343D4u: bits = 0u; break;              /* the default: the bits are only cleared */
        default: goto fail;
        }
        lg->write_word(s1 + 0x238u, (g->read_word(s1 + 0x238u) & 0x000FFFFFu) | bits);
    } else {
        lg->write_word(s1 + 0x238u, g->read_word(s1 + 0x238u) & 0x000FFFFFu);
    }
    (void)mmr_model_data_parse(lg, s3, s1 + 8u);
    *v0 = s4;
    return 1;
fail:
    b13_undo(g);
    return 0;
}

/* EXE 0x8003AF54 BackdropSpriteSeek(index): the backdrop record of the s16 index (60 bytes at 0x80078900): of each of the two axes (words +0 / +8 and +4 /
 * +12 against the limits +0x10 / +0x14) the position moves one step (word 0x800788F4) towards the limit when it is within the margin (word
 * 0x800788F0). Every word is read where the original reads it. v0 as the original leaves it on each path. */
uint32_t mmr_backdrop_sprite_seek(const MmrGuest* g, uint32_t index)
{
    uint32_t p = MMR_BACKDROPS + sext16(index) * 60u, v0, v1, c;
    v1 = g->read_word(p);
    c = (int32_t)g->read_word(p + 16u) < (int32_t)v1 ? 1u : 0u;
    v0 = c;
    if (c != 0u) {
        v0 = 0u - g->read_word(0x800788F0u);
        v1 = g->read_word(p + 8u);
        c = (int32_t)v0 < (int32_t)v1 ? 1u : 0u;
        v0 = 0x80080000u;                                 /* the delay slot of the branch: lui v0,0x8008 (the same at every branch below) */
        if (c != 0u) {
            v0 = v1 - g->read_word(0x800788F4u);
            g->write_word(p + 8u, v0);
            goto second;
        }
    }
    v0 = g->read_word(p);
    v1 = g->read_word(p + 16u);
    c = (int32_t)v0 < (int32_t)v1 ? 1u : 0u;
    v0 = 0x80080000u;
    if (c != 0u) {
        v1 = g->read_word(p + 8u);
        c = (int32_t)v1 < (int32_t)g->read_word(0x800788F0u) ? 1u : 0u;
        v0 = 0x80080000u;
        if (c != 0u) {
            v0 = v1 + g->read_word(0x800788F4u);
            g->write_word(p + 8u, v0);
        }
    }
second:
    v1 = g->read_word(p + 4u);
    c = (int32_t)g->read_word(p + 20u) < (int32_t)v1 ? 1u : 0u;
    v0 = 0x80080000u;
    if (c != 0u) {
        v0 = 0u - g->read_word(0x800788F0u);
        v1 = g->read_word(p + 12u);
        c = (int32_t)v0 < (int32_t)v1 ? 1u : 0u;
        v0 = 0x80080000u;
        if (c != 0u) {
            v0 = v1 - g->read_word(0x800788F4u);
            g->write_word(p + 12u, v0);
            return v0;
        }
    }
    v0 = g->read_word(p + 4u);
    v1 = g->read_word(p + 20u);
    c = (int32_t)v0 < (int32_t)v1 ? 1u : 0u;
    v0 = 0x80080000u;
    if (c != 0u) {
        v1 = g->read_word(p + 12u);
        c = (int32_t)v1 < (int32_t)g->read_word(0x800788F0u) ? 1u : 0u;
        v0 = 0x80080000u;
        if (c != 0u) {
            v0 = v1 + g->read_word(0x800788F4u);
            g->write_word(p + 12u, v0);
        }
    }
    return v0;
}

/* The common body of BackdropKindTurnA / B (they differ in the word +0x34: 2 / 3): the quarter-turn counter s16 +0x2A = (n + 1) mod 4 (the original's
 * signed remainder: for a negative n + 1 the quotient is (n + 4) >> 2), the heading word +0x20 = Atan2(word +8, word +12) (an Atan2 decline is a decline
 * here, before any store), the position words +0 / +4 move by +8 / +12, the s16 timer +0x28 counts down, and when it reaches 0 or below the words
 * +0x30 = 1, +0x34 = `kind`, the half +0x24 grows by 2 and the timer is 150; then BackdropSpriteSeek(index). v0 = the seek's. */
static int backdrop_kind_turn(const MmrGuest* g, uint32_t index, uint32_t kind, uint32_t* v0)
{
    uint32_t s1 = sext16(index), s0 = MMR_BACKDROPS + s1 * 60u, a0, v1, v, r, x, y;
    a0 = sext16(g->read_half(s0 + 0x2Au));
    v1 = a0 + 1u;
    v = (int32_t)v1 >= 0 ? v1 : a0 + 4u;
    v = (uint32_t)(((int32_t)v >> 2) * 4);
    x = g->read_word(s0 + 8u);
    y = g->read_word(s0 + 12u);
    if (!mmr_atan2(g, x, y, &r))
        return 0;
    g->write_half(s0 + 0x2Au, (uint16_t)(v1 - v));
    g->write_word(s0 + 0x20u, sext16(r));
    v1 = g->read_word(s0);
    a0 = g->read_word(s0 + 8u);
    v = g->read_half(s0 + 0x28u);
    g->write_word(s0, v1 + a0);
    v1 = g->read_word(s0 + 4u);
    a0 = g->read_word(s0 + 12u);
    v -= 1u;
    g->write_half(s0 + 0x28u, (uint16_t)v);
    g->write_word(s0 + 4u, v1 + a0);
    if (!((int32_t)(v << 16) > 0)) {
        g->write_word(s0 + 0x30u, 1u);
        g->write_word(s0 + 0x34u, kind);
        v = g->read_half(s0 + 0x24u);
        g->write_half(s0 + 0x28u, 150u);
        g->write_half(s0 + 0x24u, (uint16_t)(v + 2u));
    }
    *v0 = mmr_backdrop_sprite_seek(g, s1);
    return 1;
}

/* EXE 0x8003B0E8 BackdropKindTurnA(index), 0x8003B2AC BackdropKindTurnB(index). */
int mmr_backdrop_kind_turn_a(const MmrGuest* g, uint32_t index, uint32_t* v0)
{
    return backdrop_kind_turn(g, index, 2u, v0);
}

int mmr_backdrop_kind_turn_b(const MmrGuest* g, uint32_t index, uint32_t* v0)
{
    return backdrop_kind_turn(g, index, 3u, v0);
}

/* EXE 0x80027FB4 BlockGroupsPark(): the floor blocks (list head word 0x80065050, link = first word): the first pass sets every word +0xC4 that is 1
 * to 0; the second pass moves every block whose +0xC4 is not 0 off the list onto the second list (head word 0x80065058; the block's link becomes the old
 * head). v0 = the last word the original read into v0 (0x80060000 for an empty list). Declines (stores undone) a list of more than 400 blocks (or one
 * that never ends). */
int mmr_block_groups_park(const MmrGuest* g, uint32_t* v0)
{
    const MmrGuest* lg = b15_logging_guest(g);
    uint32_t a0 = g->read_word(MMR_FLOOR_BLOCKS), a1 = 0u, v1, vv, n;
    if (a0 == 0u) {
        *v0 = 0x80060000u;
        return 1;
    }
    vv = 0x80060000u;
    n = 0u;
    for (v1 = a0; v1 != 0u; v1 = g->read_word(v1)) {
        if (++n > MMR_B17_BLOCKS_MAX)
            goto fail;
        vv = g->read_word(v1 + 0xC4u);
        if (vv == 1u)
            lg->write_word(v1 + 0xC4u, 0u);
    }
    n = 0u;
    while (a0 != 0u) {
        if (++n > MMR_B17_BLOCKS_MAX)
            goto fail;
        vv = g->read_word(a0 + 0xC4u);
        v1 = g->read_word(a0);
        if (vv != 0u) {
            vv = g->read_word(0x80065058u);
            lg->write_word(0x80065058u, a0);
            lg->write_word(a0, vv);
            if (a1 != 0u)
                lg->write_word(a1, v1);
            else
                lg->write_word(MMR_FLOOR_BLOCKS, v1);
        } else {
            a1 = a0;
        }
        a0 = v1;
    }
    *v0 = vv;
    return 1;
fail:
    b13_undo(g);
    return 0;
}

/* EXE 0x8002740C TrackLoadBlocks(first, count): `count` floor blocks from `first` (the link at +0 is an offset from the block): word 0x80065050 = first,
 * word 0x80065098 = 0x5000; each block's link, cell table (+0x18) and +0xB8 become absolute (+ the block address), the cell table (u32 +0x10 *
 * +0x14 words) has its non-zero entries relocated the same way (their number t0), and when there are any the grid of words (+0x10 rows of +0x0C columns of
 * +8 each, from the end of the table backwards) gets running indices (a 4-byte offset 0, 4, ... counted per run, restarted by a word with bit 31) in the
 * words that have none; a block with no cells (+0x10 and +0x14 both 0, or no entry) has its half +0x9C cleared; the u16 +0x9E parts at +0xAC
 * (relocated to the block) have their pointer words made absolute and, for kinds 1, 6 and 7, the words +0x3C and +0x40 relocated. After the last
 * block its link word is read (the original's s0) and the link of the last block that was handled (t2) is cleared; then BlockGroupsPark(). v0 = that link
 * word. Declines (every store undone) BlockGroupsPark's declines and more than 30000 cells / entries, or more stores than the log holds. */
int mmr_track_load_blocks(const MmrGuest* g, uint32_t first, uint32_t count, uint32_t* v0)
{
    const MmrGuest* lg = b15_logging_guest(g);
    uint32_t a0 = first, a1 = count, t2 = 0u, t0, t1, a2, a3, v0r, v1, t5, s0, steps = 0u, r;
    lg->write_word(MMR_FLOOR_BLOCKS, a0);
    lg->write_word(0x80065098u, 0x5000u);
    if ((int32_t)a1 > 0) {
        for (;;) {
            if (++steps > MMR_B17_TRACK_STEPS || g_b13_log_n + 16u > MMR_B13_LOG_MAX)
                goto fail;
            t5 = g->read_word(a0 + 0x14u) * g->read_word(a0 + 0x10u);
            a3 = 0u;
            t0 = 0u;
            v0r = g->read_word(a0) + a0;
            lg->write_word(a0, v0r);
            v1 = g->read_word(a0 + 0x18u) + a0;
            v0r = g->read_word(a0 + 0xB8u);
            lg->write_word(a0 + 0x18u, v1);
            lg->write_word(a0 + 0xB8u, v0r + a0);
            if ((int32_t)t5 > 0) {
                do {
                    if (++steps > MMR_B17_TRACK_STEPS || g_b13_log_n + 4u > MMR_B13_LOG_MAX)
                        goto fail;
                    a2 = g->read_word(a0 + 0x18u);
                    v1 = (a3 << 2) + a2;
                    v0r = g->read_word(v1);
                    if (v0r != 0u) {
                        lg->write_word(v1, v0r + a2);
                        ++t0;
                    }
                    ++a3;
                    t5 = g->read_word(a0 + 0x14u) * g->read_word(a0 + 0x10u);
                } while ((int32_t)a3 < (int32_t)t5);
            }
            if ((int32_t)t0 > 0) {
                t1 = 0u;
                v1 = g->read_word(a0 + 0x10u);
                t5 = v1 * g->read_word(a0 + 0xCu);
                t5 = t5 * g->read_word(a0 + 8u);
                t0 = g->read_word(a0 + 0x18u);
                t0 += (t5 << 2) - 4u;
                if ((int32_t)v1 > 0) {
                    for (;;) {
                        a3 = 0u;
                        if ((int32_t)g->read_word(a0 + 0xCu) > 0) {
                            do {
                                if (++steps > MMR_B17_TRACK_STEPS)
                                    goto fail;
                                a2 = 0u;
                                v1 = 0u;
                                if ((int32_t)g->read_word(a0 + 8u) > 0) {
                                    do {
                                        if (++steps > MMR_B17_TRACK_STEPS || g_b13_log_n + 4u > MMR_B13_LOG_MAX)
                                            goto fail;
                                        if ((g->read_word(t0) & 0x80000000u) != 0u) {
                                            a2 = 0u;
                                        } else {
                                            lg->write_word(t0, a2 << 2);
                                            ++a2;
                                        }
                                        ++v1;
                                        t0 -= 4u;
                                    } while ((int32_t)v1 < (int32_t)g->read_word(a0 + 8u));
                                }
                                ++a3;
                            } while ((int32_t)a3 < (int32_t)g->read_word(a0 + 0xCu));
                        }
                        ++t1;
                        if (++steps > MMR_B17_TRACK_STEPS)
                            goto fail;
                        if (!((int32_t)t1 < (int32_t)g->read_word(a0 + 0x10u)))
                            break;
                    }
                }
            } else {
                lg->write_half(a0 + 0x9Cu, 0u);
            }
            t2 = a0;
            if (g->read_word(a0 + 0x14u) == 0u && g->read_word(a0 + 0x10u) == 0u)
                lg->write_half(a0 + 0x9Cu, 0u);
            if (g->read_half(t2 + 0x9Eu) != 0u) {
                v0r = g->read_word(t2 + 0xACu);
                if (v0r != 0u) {
                    t1 = v0r + t2;
                    t0 = g->read_half(t2 + 0x9Eu);
                    a3 = t1;
                    lg->write_word(t2 + 0xACu, t1);
                    if ((int32_t)t0 > 0) {
                        do {
                            if (++steps > MMR_B17_TRACK_STEPS || g_b13_log_n + 8u > MMR_B13_LOG_MAX)
                                goto fail;
                            a2 = g->read_word(a3) + t1;
                            lg->write_word(a3, a2);
                            v1 = g->read_byte(a2 + 6u);
                            if (v1 == 1u || v1 == 6u || v1 == 7u) {
                                v0r = g->read_word(a2 + 0x3Cu);
                                if (v0r != 0u)
                                    lg->write_word(a2 + 0x3Cu, v0r + a2);
                                v1 = g->read_word(a3);
                                v0r = g->read_word(v1 + 0x40u);
                                if (v0r != 0u)
                                    lg->write_word(v1 + 0x40u, v0r + v1);
                            }
                            --t0;
                            a3 += 4u;
                        } while ((int32_t)t0 > 0);
                    }
                }
            }
            --a1;
            if ((int32_t)a1 <= 0)
                break;
            a0 = g->read_word(a0);
        }
    }
    s0 = g->read_word(a0);
    if (t2 != 0u)
        lg->write_word(t2, 0u);
    if (!mmr_block_groups_park(lg, &r)) {
        b13_undo(g);
        return 0;
    }
    *v0 = s0;
    return 1;
fail:
    b13_undo(g);
    return 0;
}

/* ---- PolysTransform (EXE 0x8001B6A0) ---------------------------------------------------------------------------------------------------------
 * The polygon transform of the track renderers. The caller has put primitive lists in the table at 0x800750D4 (word 0x80075070 of them): each list is a run
 * of blocks {u16 count, u16 type} followed by `count` records, ended by the type 0xFFFF; the type is the byte offset (0, 4 ... 28) into the jump table at
 * 0x8001B620 of the eight record kinds (flat / textured triangles and quads, with and without the second-sided word, 32 .. 64 bytes a record). A record's
 * vertices go through RTPT (RTPS for the fourth point of a quad), NCLIP culls the back faces, AVSZ3 / AVSZ4 give the ordering table depth (the OTZ word,
 * `((otz >> 3) - ((word +0x14 >> 13) & 0xF8 - 128) + 1024) & 0x1FFC` bytes into the table at [0x8007924C]), and the visible ones are written as a GPU
 * packet at [0x80068AFC] (the output pointer, 20 to 52 bytes a packet; word 0x80068B00 counts them, at most 3000 including the ones to come) and linked
 * into that ordering table slot. The words 0x80068B00 / 0x80068AFC are written back at the end. The loops of the original are software pipelined (the
 * next record's first words are loaded into a0..a3 / v1 / gp before the loop test and the block header read through a0 after the last record), so the C
 * is the instruction-for-instruction lift of the original (lift.py): named registers, the branch delay slots run before the jump, `add` / `addi` / `sub`
 * overflow is a decline (the original traps), the GTE instructions go through the guest hooks in the original's order, and `jr s1` is a switch on the
 * eight table entries. Registers other than v0 are not given back (the one caller, CircuitFlush, leaves nothing live; a0 .. a3 / t0 .. t9 / s0 .. s7
 * are not read after the call, checked on every jal); v0 enters with the caller's value and leaves as the original leaves it.
 * Declines (every store undone, the GTE words put back): PGXP on, or the widescreen cull engaged (the SXY reads of every record kind are
 * `[widescreen.cull] sxy_read_sites` of game.toml: the generated code reads the X of those words through the runtime's psx_ws_sxy_read_x, a screen
 * edge for a revealed band, which this C does not do), checked at the first block; an add / addi / sub that would overflow; a block type that is not
 * 0 .. 28 (the original breaks, or takes an address error for an odd type); more than 400000 records and block headers; more stores than the undo log
 * holds. An empty list issues no GTE work and is never declined. */
#ifndef MMR_B17_POLYS_STEPS
#define MMR_B17_POLYS_STEPS 400000u
#endif
#define PSW(a, v) do { if (started && g_b13_log_n >= MMR_B13_LOG_MAX) goto fail; lg->write_word((a), (v)); } while (0)
#define STEP() do { if (++steps > MMR_B17_POLYS_STEPS) goto fail; } while (0)

static int add_ovf(uint32_t a, uint32_t b)
{
    int64_t s = (int64_t)(int32_t)a + (int64_t)(int32_t)b;
    return s > 2147483647LL || s < -2147483648LL;
}

static int polys_transform_run(const MmrGuest* g, uint32_t* v0p, int nested)
{
    const MmrGuest* lg = g;
    uint32_t at = 0u, v0 = *v0p, v1 = 0u, a0 = 0u, a1 = 0u, a2 = 0u, a3 = 0u, t0 = 0u, t1 = 0u, t2 = 0u, t3 = 0u, t4 = 0u, t5 = 0u, t6 = 0u, t7 = 0u, t8 = 0u, t9 = 0u;
    uint32_t s0 = 0u, s1 = 0u, s2 = 0u, s3 = 0u, s4 = 0u, s5 = 0u, s6 = 0u, s7 = 0u, fp = 0u, gp = 0u, ra = 0u, tgt = 0u, steps = 0u;
    int started = 0;
    fp = 0xF3000000u;   /* 8001B6D0 */
    fp = fp | 0x8600u;   /* 8001B6D4 */
    t0 = 0x80070000u;   /* 8001B6D8 */
    t0 = g->read_word(t0 - 29952u);   /* 8001B6DC */
    t2 = 0x80080000u;   /* 8001B6E0 */
    t2 = g->read_word(t2 - 28084u);   /* 8001B6E4 */
    t1 = 0x80070000u;   /* 8001B6E8 */
    t1 = g->read_word(t1 - 29956u);   /* 8001B6EC */
    t4 = 0x00FF0000u;   /* 8001B6F0 */
    at = 0u | 0xFFFFu;   /* 8001B6F4 */
    t4 = t4 + at;   /* 8001B6F8 */
    t6 = 0x80070000u;   /* 8001B6FC */
    t6 = g->read_word(t6 + 20592u);   /* 8001B700 */
    t7 = 0x80070000u;   /* 8001B704 */
    t7 = t7 | 0x50D4u;   /* 8001B708 */
    s7 = 0x00000000u;   /* 8001B70C */
    at = 0u | 0xFFFFu;   /* 8001B710 */
    s7 = s7 + at;   /* 8001B714 */
    s6 = 0x00000000u;   /* 8001B718 */
    s6 = s6 + 3000u;   /* 8001B71C */
    /* 8001B720 */ if ((int32_t)t6 <= 0) {
        s0 = g->read_word(t7 + 0u);
        goto L_8001C064;
    }
L_8001B724:
    STEP();
    s0 = g->read_word(t7 + 0u);   /* 8001B724 */
    if (add_ovf(t7, 4u)) goto fail;
    t7 = t7 + 4u;   /* 8001B728 */
    s1 = g->read_word(s0 + 0u);   /* 8001B72C */
L_8001B730:
    STEP();
    s3 = 0x00000000u;   /* 8001B730 */
    s2 = s1 >> 16;   /* 8001B734 */
    s1 = s1 & s7;   /* 8001B738 */
    /* 8001B73C */ if (s1 == s7) {
        if (add_ovf(t0, s2)) goto fail;
        s3 = t0 + s2;
        goto L_8001C058;
    }
    if (add_ovf(t0, s2)) goto fail;
    s3 = t0 + s2;   /* 8001B740 */
    at = (int32_t)s3 < (int32_t)s6 ? 1u : 0u;   /* 8001B744 */
    /* 8001B748 */ if (at == 0u) {
        s3 = 0x80010000u;
        goto L_8001C064;
    }
    s3 = 0x80010000u;   /* 8001B74C */
    s3 = s3 | 0xB620u;   /* 8001B750 */
    if (add_ovf(s1, s3)) goto fail;
    s1 = s1 + s3;   /* 8001B754 */
    if ((s1 & 3u) != 0u) goto fail;                /* lw of an unaligned table address: the original takes an address error */
    s1 = g->read_word(s1 + 0u);   /* 8001B758 */
    t5 = t5 & 0u;   /* 8001B75C */
    /* 8001B760 */ tgt = s1;
    if (add_ovf(s0, 4u)) goto fail;
    s0 = s0 + 4u;
    if (!started) {
        if ((g->ws_cull && g->ws_cull()) || !gte_usable(g))
            return 0;
        started = 1;
        lg = b15_logging_guest(g);
        if (!nested)
            gte_mark(g);
    }
    switch (tgt) {
    case 0x8001B768u: goto L_8001B768;
    case 0x8001B97Cu: goto L_8001B97C;
    case 0x8001B878u: goto L_8001B878;
    case 0x8001BA9Cu: goto L_8001BA9C;
    case 0x8001BBC8u: goto L_8001BBC8;
    case 0x8001BCDCu: goto L_8001BCDC;
    case 0x8001BE14u: goto L_8001BE14;
    case 0x8001BF20u: goto L_8001BF20;
    default: goto fail;
    }
L_8001B768:
    t5 = 0x04000000u;   /* 8001B768 */
    a0 = g->read_word(s0 + 0u);   /* 8001B76C */
    a1 = g->read_word(s0 + 4u);   /* 8001B770 */
    a2 = g->read_word(s0 + 8u);   /* 8001B774 */
    a3 = g->read_word(s0 + 12u);   /* 8001B778 */
    v1 = g->read_word(s0 + 16u);   /* 8001B77C */
    gp = g->read_word(s0 + 20u);   /* 8001B780 */
L_8001B784:
    STEP();
    g->gte_mtc2(0, a0);   /* 8001B784 */
    g->gte_mtc2(1, a1);   /* 8001B788 */
    g->gte_mtc2(2, a2);   /* 8001B78C */
    g->gte_mtc2(3, a3);   /* 8001B790 */
    g->gte_mtc2(4, v1);   /* 8001B794 */
    g->gte_mtc2(5, gp);   /* 8001B798 */
    s5 = a1 >> 16;   /* 8001B79C */
    s4 = a3 >> 16;   /* 8001B7A0 */
    a0 = g->read_word(s0 + 32u);   /* 8001B7A4 */
    g->gte_cop2(0x0280030u);   /* 8001B7A8 */
    a1 = g->read_word(s0 + 36u);   /* 8001B7AC */
    a2 = g->read_word(s0 + 40u);   /* 8001B7B0 */
    a3 = g->read_word(s0 + 44u);   /* 8001B7B4 */
    g->gte_cop2(0x1400006u);   /* 8001B7B8 */
    s4 = s4 << 16;   /* 8001B7BC */
    s5 = s5 | s4;   /* 8001B7C0 */
    v1 = g->read_word(s0 + 48u);   /* 8001B7C4 */
    s3 = g->gte_mfc2(24);   /* 8001B7C8 */
    gp = g->read_word(s0 + 52u);   /* 8001B7CC */
    /* 8001B7D0 */ if ((int32_t)s3 <= 0) {
        if (add_ovf(s2, 4294967295u)) goto fail;
        s2 = s2 + 4294967295u;
        goto L_8001B868;
    }
    if (add_ovf(s2, 4294967295u)) goto fail;
    s2 = s2 + 4294967295u;   /* 8001B7D4 */
    g->gte_cop2(0x158002Du);   /* 8001B7D8 */
    v0 = g->gte_mfc2(12);   /* 8001B7DC */
    s3 = g->gte_mfc2(13);   /* 8001B7E0 */
    s4 = g->gte_mfc2(14);   /* 8001B7E4 */
    v0 = v0 & s3;   /* 8001B7E8 */
    v0 = v0 & s4;   /* 8001B7EC */
    v0 = v0 & fp;   /* 8001B7F0 */
    /* 8001B7F4 */ if (v0 != 0u) {
        s4 = g->read_word(s0 + 20u);
        goto L_8001B868;
    }
    s4 = g->read_word(s0 + 20u);   /* 8001B7F8 */
    s3 = g->gte_mfc2(7);   /* 8001B7FC */
    s4 = (uint32_t)((int32_t)s4 >> 13);   /* 8001B800 */
    s4 = s4 & 0xF8u;   /* 8001B804 */
    if (add_ovf(s4, 4294967168u)) goto fail;
    s4 = s4 + 4294967168u;   /* 8001B808 */
    t8 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001B80C */
    /* 8001B810 */ if (t8 != 0u) {
        s3 = (uint32_t)((int32_t)s3 >> 3);
        goto L_8001B868;
    }
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001B814 */
    if (sub_overflows(s3, s4)) goto fail;
    s3 = s3 - s4;   /* 8001B818 */
    if (add_ovf(s3, 1024u)) goto fail;
    s3 = s3 + 1024u;   /* 8001B81C */
    s3 = s3 & 0x1FFCu;   /* 8001B820 */
    if (add_ovf(t2, s3)) goto fail;
    t8 = t2 + s3;   /* 8001B824 */
    s4 = g->read_word(t8 + 0u);   /* 8001B828 */
    s3 = s5 >> 24;   /* 8001B82C */
    s3 = s3 & 0x2u;   /* 8001B830 */
    /* 8001B834 */ if (s3 != 0u) {
        /* nop */
        goto L_8001C0A8;
    }
    /* nop */   /* 8001B838 */
    PSW(t1 + 4u, s5);   /* 8001B83C */
    PSW(t1 + 8u, g->gte_mfc2(12));   /* 8001B840 */
    PSW(t1 + 12u, g->gte_mfc2(13));   /* 8001B844 */
    PSW(t1 + 16u, g->gte_mfc2(14));   /* 8001B848 */
    s3 = s4 & t4;   /* 8001B84C */
    s3 = s3 | t5;   /* 8001B850 */
    PSW(t1 + 0u, s3);   /* 8001B854 */
    s3 = t1 & t4;   /* 8001B858 */
    PSW(t8 + 0u, s3);   /* 8001B85C */
    if (add_ovf(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001B860 */
    if (add_ovf(t1, 20u)) goto fail;
    t1 = t1 + 20u;   /* 8001B864 */
L_8001B868:
    /* 8001B868 */ if ((int32_t)s2 > 0) {
        if (add_ovf(s0, 32u)) goto fail;
        s0 = s0 + 32u;
        goto L_8001B784;
    }
    if (add_ovf(s0, 32u)) goto fail;
    s0 = s0 + 32u;   /* 8001B86C */
    /* 8001B870 */
    s1 = 0u | a0;
    goto L_8001B730;
L_8001B878:
    t5 = 0x07000000u;   /* 8001B878 */
    a0 = g->read_word(s0 + 0u);   /* 8001B87C */
    a1 = g->read_word(s0 + 4u);   /* 8001B880 */
    a2 = g->read_word(s0 + 8u);   /* 8001B884 */
    a3 = g->read_word(s0 + 12u);   /* 8001B888 */
    gp = g->read_word(s0 + 16u);   /* 8001B88C */
L_8001B890:
    STEP();
    g->gte_mtc2(0, a0);   /* 8001B890 */
    g->gte_mtc2(1, a1);   /* 8001B894 */
    g->gte_mtc2(2, a2);   /* 8001B898 */
    g->gte_mtc2(3, a3);   /* 8001B89C */
    g->gte_mtc2(4, gp);   /* 8001B8A0 */
    g->gte_mtc2(5, g->read_word(s0 + 20u));   /* 8001B8A4 */
    if (add_ovf(s2, 4294967295u)) goto fail;
    s2 = s2 + 4294967295u;   /* 8001B8A8 */
    t9 = a1 >> 16;   /* 8001B8AC */
    g->gte_cop2(0x0280030u);   /* 8001B8B0 */
    a0 = g->read_word(s0 + 44u);   /* 8001B8B4 */
    a1 = g->read_word(s0 + 48u);   /* 8001B8B8 */
    a2 = g->read_word(s0 + 52u);   /* 8001B8BC */
    a3 = g->read_word(s0 + 56u);   /* 8001B8C0 */
    g->gte_cop2(0x1400006u);   /* 8001B8C4 */
    gp = g->read_word(s0 + 60u);   /* 8001B8C8 */
    v0 = g->read_word(s0 + 20u);   /* 8001B8CC */
    s3 = g->gte_mfc2(24);   /* 8001B8D0 */
    v0 = (uint32_t)((int32_t)v0 >> 13);   /* 8001B8D4 */
    /* 8001B8D8 */ if ((int32_t)s3 <= 0) {
        g->gte_cop2(0x158002Du);
        goto L_8001B96C;
    }
    g->gte_cop2(0x158002Du);   /* 8001B8DC */
    s3 = g->gte_mfc2(12);   /* 8001B8E0 */
    s4 = g->gte_mfc2(13);   /* 8001B8E4 */
    s5 = g->gte_mfc2(14);   /* 8001B8E8 */
    s3 = s3 & s4;   /* 8001B8EC */
    s3 = s3 & s5;   /* 8001B8F0 */
    s3 = s3 & fp;   /* 8001B8F4 */
    /* 8001B8F8 */ if (s3 != 0u) {
        s3 = g->gte_mfc2(7);
        goto L_8001B96C;
    }
    s3 = g->gte_mfc2(7);   /* 8001B8FC */
    v0 = v0 & 0xF8u;   /* 8001B900 */
    s5 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001B904 */
    /* 8001B908 */ if (s5 != 0u) {
        if (add_ovf(v0, 4294967168u)) goto fail;
        v0 = v0 + 4294967168u;
        goto L_8001B96C;
    }
    if (add_ovf(v0, 4294967168u)) goto fail;
    v0 = v0 + 4294967168u;   /* 8001B90C */
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001B910 */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001B914 */
    if (add_ovf(s3, 1024u)) goto fail;
    s3 = s3 + 1024u;   /* 8001B918 */
    s3 = s3 & 0x1FFCu;   /* 8001B91C */
    if (add_ovf(t2, s3)) goto fail;
    v1 = t2 + s3;   /* 8001B920 */
    s4 = g->read_word(s0 + 32u);   /* 8001B924 */
    s5 = g->read_word(s0 + 36u);   /* 8001B928 */
    t3 = g->read_word(s0 + 40u);   /* 8001B92C */
    v0 = g->read_word(v1 + 0u);   /* 8001B930 */
    if (add_ovf(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001B934 */
    v0 = v0 & t4;   /* 8001B938 */
    t8 = v0 | t5;   /* 8001B93C */
    v0 = t1 & t4;   /* 8001B940 */
    PSW(v1 + 0u, v0);   /* 8001B944 */
    PSW(t1 + 0u, t8);   /* 8001B948 */
    PSW(t1 + 4u, s4);   /* 8001B94C */
    PSW(t1 + 8u, g->gte_mfc2(12));   /* 8001B950 */
    PSW(t1 + 12u, s5);   /* 8001B954 */
    PSW(t1 + 16u, g->gte_mfc2(13));   /* 8001B958 */
    PSW(t1 + 20u, t3);   /* 8001B95C */
    PSW(t1 + 24u, g->gte_mfc2(14));   /* 8001B960 */
    PSW(t1 + 28u, t9);   /* 8001B964 */
    if (add_ovf(t1, 32u)) goto fail;
    t1 = t1 + 32u;   /* 8001B968 */
L_8001B96C:
    /* 8001B96C */ if ((int32_t)s2 > 0) {
        if (add_ovf(s0, 44u)) goto fail;
        s0 = s0 + 44u;
        goto L_8001B890;
    }
    if (add_ovf(s0, 44u)) goto fail;
    s0 = s0 + 44u;   /* 8001B970 */
    /* 8001B974 */
    s1 = 0u | a0;
    goto L_8001B730;
L_8001B97C:
    t5 = 0x05000000u;   /* 8001B97C */
    a0 = g->read_word(s0 + 0u);   /* 8001B980 */
    a1 = g->read_word(s0 + 4u);   /* 8001B984 */
    a2 = g->read_word(s0 + 8u);   /* 8001B988 */
    a3 = g->read_word(s0 + 12u);   /* 8001B98C */
    gp = g->read_word(s0 + 16u);   /* 8001B990 */
L_8001B994:
    STEP();
    g->gte_mtc2(0, a0);   /* 8001B994 */
    g->gte_mtc2(1, a1);   /* 8001B998 */
    g->gte_mtc2(2, a2);   /* 8001B99C */
    g->gte_mtc2(3, a3);   /* 8001B9A0 */
    g->gte_mtc2(4, gp);   /* 8001B9A4 */
    g->gte_mtc2(5, g->read_word(s0 + 20u));   /* 8001B9A8 */
    s4 = a1 >> 16;   /* 8001B9AC */
    t8 = a3 >> 16;   /* 8001B9B0 */
    g->gte_cop2(0x0280030u);   /* 8001B9B4 */
    a0 = g->read_word(s0 + 40u);   /* 8001B9B8 */
    a1 = g->read_word(s0 + 44u);   /* 8001B9BC */
    a2 = g->read_word(s0 + 48u);   /* 8001B9C0 */
    a3 = g->read_word(s0 + 52u);   /* 8001B9C4 */
    s3 = t8 >> 8;   /* 8001B9C8 */
    s3 = s3 & 0x2u;   /* 8001B9CC */
    /* 8001B9D0 */ if (s3 != 0u) {
        g->gte_cop2(0x1400006u);
        goto L_8001C174;
    }
    g->gte_cop2(0x1400006u);   /* 8001B9D4 */
    gp = g->read_word(s0 + 56u);   /* 8001B9D8 */
    s3 = g->gte_mfc2(24);   /* 8001B9DC */
    if (add_ovf(s2, 4294967295u)) goto fail;
    s2 = s2 + 4294967295u;   /* 8001B9E0 */
    /* 8001B9E4 */ if ((int32_t)s3 <= 0) {
        PSW(t1 + 8u, g->gte_mfc2(12));
        goto L_8001BA8C;
    }
    PSW(t1 + 8u, g->gte_mfc2(12));   /* 8001B9E8 */
    PSW(t1 + 12u, g->gte_mfc2(13));   /* 8001B9EC */
    PSW(t1 + 16u, g->gte_mfc2(14));   /* 8001B9F0 */
    v0 = g->gte_mfc2(12);   /* 8001B9F4 */
    s3 = g->gte_mfc2(13);   /* 8001B9F8 */
    s5 = g->gte_mfc2(14);   /* 8001B9FC */
    v0 = v0 & s3;   /* 8001BA00 */
    v0 = v0 & s5;   /* 8001BA04 */
    g->gte_mtc2(0, g->read_word(s0 + 24u));   /* 8001BA08 */
    g->gte_mtc2(1, g->read_word(s0 + 28u));   /* 8001BA0C */
    t8 = t8 << 16;   /* 8001BA10 */
    s4 = s4 | t8;   /* 8001BA14 */
    g->gte_cop2(0x0180001u);   /* 8001BA18 */
    PSW(t1 + 4u, s4);   /* 8001BA1C */
    s3 = g->gte_mfc2(14);   /* 8001BA20 */
    /* nop */   /* 8001BA24 */
    v0 = v0 & s3;   /* 8001BA28 */
    v0 = v0 & fp;   /* 8001BA2C */
    /* 8001BA30 */ if (v0 != 0u) {
        g->gte_cop2(0x168002Eu);
        goto L_8001BA8C;
    }
    g->gte_cop2(0x168002Eu);   /* 8001BA34 */
    v0 = g->read_word(s0 + 20u);   /* 8001BA38 */
    s3 = g->gte_mfc2(7);   /* 8001BA3C */
    v0 = (uint32_t)((int32_t)v0 >> 13);   /* 8001BA40 */
    v0 = v0 & 0xF8u;   /* 8001BA44 */
    if (add_ovf(v0, 4294967168u)) goto fail;
    v0 = v0 + 4294967168u;   /* 8001BA48 */
    s5 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001BA4C */
    /* 8001BA50 */ if (s5 != 0u) {
        s3 = (uint32_t)((int32_t)s3 >> 3);
        goto L_8001BA8C;
    }
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001BA54 */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001BA58 */
    if (add_ovf(s3, 1024u)) goto fail;
    s3 = s3 + 1024u;   /* 8001BA5C */
    s3 = s3 & 0x1FFCu;   /* 8001BA60 */
    if (add_ovf(t2, s3)) goto fail;
    t8 = t2 + s3;   /* 8001BA64 */
    s4 = g->read_word(t8 + 0u);   /* 8001BA68 */
    if (add_ovf(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001BA6C */
    s5 = s4 & t4;   /* 8001BA70 */
    s5 = s5 | t5;   /* 8001BA74 */
    PSW(t1 + 0u, s5);   /* 8001BA78 */
    s5 = t1 & t4;   /* 8001BA7C */
    PSW(t8 + 0u, s5);   /* 8001BA80 */
    PSW(t1 + 20u, g->gte_mfc2(14));   /* 8001BA84 */
    if (add_ovf(t1, 24u)) goto fail;
    t1 = t1 + 24u;   /* 8001BA88 */
L_8001BA8C:
    /* 8001BA8C */ if ((int32_t)s2 > 0) {
        if (add_ovf(s0, 40u)) goto fail;
        s0 = s0 + 40u;
        goto L_8001B994;
    }
    if (add_ovf(s0, 40u)) goto fail;
    s0 = s0 + 40u;   /* 8001BA90 */
    /* 8001BA94 */
    s1 = 0u | a0;
    goto L_8001B730;
L_8001BA9C:
    t5 = 0x09000000u;   /* 8001BA9C */
    a0 = g->read_word(s0 + 0u);   /* 8001BAA0 */
    a1 = g->read_word(s0 + 4u);   /* 8001BAA4 */
    a2 = g->read_word(s0 + 8u);   /* 8001BAA8 */
    a3 = g->read_word(s0 + 12u);   /* 8001BAAC */
    gp = g->read_word(s0 + 16u);   /* 8001BAB0 */
L_8001BAB4:
    STEP();
    g->gte_mtc2(0, a0);   /* 8001BAB4 */
    g->gte_mtc2(1, a1);   /* 8001BAB8 */
    g->gte_mtc2(2, a2);   /* 8001BABC */
    g->gte_mtc2(3, a3);   /* 8001BAC0 */
    g->gte_mtc2(4, gp);   /* 8001BAC4 */
    g->gte_mtc2(5, g->read_word(s0 + 20u));   /* 8001BAC8 */
    t9 = a1 >> 16;   /* 8001BACC */
    v1 = a3 >> 16;   /* 8001BAD0 */
    g->gte_cop2(0x0280030u);   /* 8001BAD4 */
    a0 = g->read_word(s0 + 52u);   /* 8001BAD8 */
    a1 = g->read_word(s0 + 56u);   /* 8001BADC */
    a2 = g->read_word(s0 + 60u);   /* 8001BAE0 */
    a3 = g->read_word(s0 + 64u);   /* 8001BAE4 */
    g->gte_cop2(0x1400006u);   /* 8001BAE8 */
    if (add_ovf(s2, 4294967295u)) goto fail;
    s2 = s2 + 4294967295u;   /* 8001BAEC */
    s3 = g->gte_mfc2(24);   /* 8001BAF0 */
    gp = g->read_word(s0 + 68u);   /* 8001BAF4 */
    /* 8001BAF8 */ if ((int32_t)s3 <= 0) {
        PSW(t1 + 8u, g->gte_mfc2(12));
        goto L_8001BBB8;
    }
    PSW(t1 + 8u, g->gte_mfc2(12));   /* 8001BAFC */
    PSW(t1 + 16u, g->gte_mfc2(13));   /* 8001BB00 */
    PSW(t1 + 24u, g->gte_mfc2(14));   /* 8001BB04 */
    v0 = g->gte_mfc2(12);   /* 8001BB08 */
    s4 = g->gte_mfc2(13);   /* 8001BB0C */
    s5 = g->gte_mfc2(14);   /* 8001BB10 */
    v0 = v0 & s4;   /* 8001BB14 */
    v0 = v0 & s5;   /* 8001BB18 */
    g->gte_mtc2(0, g->read_word(s0 + 24u));   /* 8001BB1C */
    g->gte_mtc2(1, g->read_word(s0 + 28u));   /* 8001BB20 */
    PSW(t1 + 36u, v1);   /* 8001BB24 */
    /* nop */   /* 8001BB28 */
    g->gte_cop2(0x0180001u);   /* 8001BB2C */
    s5 = g->read_word(s0 + 44u);   /* 8001BB30 */
    t8 = g->read_word(s0 + 48u);   /* 8001BB34 */
    s3 = g->gte_mfc2(14);   /* 8001BB38 */
    /* nop */   /* 8001BB3C */
    v0 = v0 & s3;   /* 8001BB40 */
    v0 = v0 & fp;   /* 8001BB44 */
    /* 8001BB48 */ if (v0 != 0u) {
        s4 = g->read_word(s0 + 40u);
        goto L_8001BBB8;
    }
    s4 = g->read_word(s0 + 40u);   /* 8001BB4C */
    g->gte_cop2(0x168002Eu);   /* 8001BB50 */
    v0 = g->read_word(s0 + 20u);   /* 8001BB54 */
    s3 = g->gte_mfc2(7);   /* 8001BB58 */
    v0 = (uint32_t)((int32_t)v0 >> 13);   /* 8001BB5C */
    v0 = v0 & 0xF8u;   /* 8001BB60 */
    if (add_ovf(v0, 4294967168u)) goto fail;
    v0 = v0 + 4294967168u;   /* 8001BB64 */
    v1 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001BB68 */
    /* 8001BB6C */ if (v1 != 0u) {
        s3 = (uint32_t)((int32_t)s3 >> 3);
        goto L_8001BBB8;
    }
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001BB70 */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001BB74 */
    if (add_ovf(s3, 1024u)) goto fail;
    s3 = s3 + 1024u;   /* 8001BB78 */
    s3 = s3 & 0x1FFCu;   /* 8001BB7C */
    if (add_ovf(t2, s3)) goto fail;
    v1 = t2 + s3;   /* 8001BB80 */
    v0 = g->read_word(v1 + 0u);   /* 8001BB84 */
    PSW(t1 + 32u, g->gte_mfc2(14));   /* 8001BB88 */
    PSW(t1 + 4u, s4);   /* 8001BB8C */
    PSW(t1 + 12u, s5);   /* 8001BB90 */
    PSW(t1 + 20u, t8);   /* 8001BB94 */
    PSW(t1 + 28u, t9);   /* 8001BB98 */
    s5 = v0 & t4;   /* 8001BB9C */
    s5 = s5 | t5;   /* 8001BBA0 */
    PSW(t1 + 0u, s5);   /* 8001BBA4 */
    s5 = t1 & t4;   /* 8001BBA8 */
    PSW(v1 + 0u, s5);   /* 8001BBAC */
    if (add_ovf(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001BBB0 */
    if (add_ovf(t1, 40u)) goto fail;
    t1 = t1 + 40u;   /* 8001BBB4 */
L_8001BBB8:
    /* 8001BBB8 */ if ((int32_t)s2 > 0) {
        if (add_ovf(s0, 52u)) goto fail;
        s0 = s0 + 52u;
        goto L_8001BAB4;
    }
    if (add_ovf(s0, 52u)) goto fail;
    s0 = s0 + 52u;   /* 8001BBBC */
    /* 8001BBC0 */
    s1 = 0u | a0;
    goto L_8001B730;
L_8001BBC8:
    t5 = 0x06000000u;   /* 8001BBC8 */
    a0 = g->read_word(s0 + 0u);   /* 8001BBCC */
    a1 = g->read_word(s0 + 4u);   /* 8001BBD0 */
    a2 = g->read_word(s0 + 8u);   /* 8001BBD4 */
    a3 = g->read_word(s0 + 12u);   /* 8001BBD8 */
    v1 = g->read_word(s0 + 16u);   /* 8001BBDC */
L_8001BBE0:
    STEP();
    g->gte_mtc2(0, a0);   /* 8001BBE0 */
    g->gte_mtc2(1, a1);   /* 8001BBE4 */
    g->gte_mtc2(2, a2);   /* 8001BBE8 */
    g->gte_mtc2(3, a3);   /* 8001BBEC */
    g->gte_mtc2(4, v1);   /* 8001BBF0 */
    g->gte_mtc2(5, g->read_word(s0 + 20u));   /* 8001BBF4 */
    a0 = g->read_word(s0 + 40u);   /* 8001BBF8 */
    t9 = a1 >> 16;   /* 8001BBFC */
    s4 = a3 >> 16;   /* 8001BC00 */
    g->gte_cop2(0x0280030u);   /* 8001BC04 */
    s4 = s4 << 16;   /* 8001BC08 */
    a1 = g->read_word(s0 + 44u);   /* 8001BC0C */
    a2 = g->read_word(s0 + 48u);   /* 8001BC10 */
    a3 = g->read_word(s0 + 52u);   /* 8001BC14 */
    g->gte_cop2(0x1400006u);   /* 8001BC18 */
    s5 = g->read_word(s0 + 32u);   /* 8001BC1C */
    v1 = g->read_word(s0 + 56u);   /* 8001BC20 */
    s3 = g->gte_mfc2(24);   /* 8001BC24 */
    t9 = t9 | s4;   /* 8001BC28 */
    /* 8001BC2C */ if ((int32_t)s3 <= 0) {
        if (add_ovf(s2, 4294967295u)) goto fail;
        s2 = s2 + 4294967295u;
        goto L_8001BCCC;
    }
    if (add_ovf(s2, 4294967295u)) goto fail;
    s2 = s2 + 4294967295u;   /* 8001BC30 */
    g->gte_cop2(0x158002Du);   /* 8001BC34 */
    v0 = g->gte_mfc2(12);   /* 8001BC38 */
    s3 = g->gte_mfc2(13);   /* 8001BC3C */
    t8 = g->gte_mfc2(14);   /* 8001BC40 */
    v0 = v0 & s3;   /* 8001BC44 */
    v0 = v0 & t8;   /* 8001BC48 */
    v0 = v0 & fp;   /* 8001BC4C */
    /* 8001BC50 */ if (v0 != 0u) {
        s3 = g->gte_mfc2(7);
        goto L_8001BCCC;
    }
    s3 = g->gte_mfc2(7);   /* 8001BC54 */
    s4 = g->read_word(s0 + 20u);   /* 8001BC58 */
    t8 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001BC5C */
    /* 8001BC60 */ if (t8 != 0u) {
        s4 = (uint32_t)((int32_t)s4 >> 13);
        goto L_8001BCCC;
    }
    s4 = (uint32_t)((int32_t)s4 >> 13);   /* 8001BC64 */
    s4 = s4 & 0xF8u;   /* 8001BC68 */
    if (add_ovf(s4, 4294967168u)) goto fail;
    s4 = s4 + 4294967168u;   /* 8001BC6C */
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001BC70 */
    if (sub_overflows(s3, s4)) goto fail;
    s3 = s3 - s4;   /* 8001BC74 */
    if (add_ovf(s3, 1024u)) goto fail;
    s3 = s3 + 1024u;   /* 8001BC78 */
    s3 = s3 & 0x1FFCu;   /* 8001BC7C */
    if (add_ovf(t2, s3)) goto fail;
    t8 = t2 + s3;   /* 8001BC80 */
    s4 = g->read_word(t8 + 0u);   /* 8001BC84 */
    s3 = s5 >> 24;   /* 8001BC88 */
    s3 = s3 & 0x2u;   /* 8001BC8C */
    /* 8001BC90 */ if (s3 != 0u) {
        s3 = s4 & t4;
        goto L_8001C108;
    }
    s3 = s4 & t4;   /* 8001BC94 */
    s4 = g->read_word(s0 + 36u);   /* 8001BC98 */
    v0 = s3 | t5;   /* 8001BC9C */
    PSW(t1 + 4u, s5);   /* 8001BCA0 */
    PSW(t1 + 8u, g->gte_mfc2(12));   /* 8001BCA4 */
    PSW(t1 + 16u, g->gte_mfc2(13));   /* 8001BCA8 */
    PSW(t1 + 24u, g->gte_mfc2(14));   /* 8001BCAC */
    PSW(t1 + 0u, v0);   /* 8001BCB0 */
    PSW(t1 + 20u, t9);   /* 8001BCB4 */
    PSW(t1 + 12u, s4);   /* 8001BCB8 */
    s3 = t1 & t4;   /* 8001BCBC */
    PSW(t8 + 0u, s3);   /* 8001BCC0 */
    if (add_ovf(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001BCC4 */
    if (add_ovf(t1, 28u)) goto fail;
    t1 = t1 + 28u;   /* 8001BCC8 */
L_8001BCCC:
    /* 8001BCCC */ if ((int32_t)s2 > 0) {
        if (add_ovf(s0, 40u)) goto fail;
        s0 = s0 + 40u;
        goto L_8001BBE0;
    }
    if (add_ovf(s0, 40u)) goto fail;
    s0 = s0 + 40u;   /* 8001BCD0 */
    /* 8001BCD4 */
    s1 = 0u | a0;
    goto L_8001B730;
L_8001BCDC:
    t5 = 0x08000000u;   /* 8001BCDC */
    a0 = g->read_word(s0 + 0u);   /* 8001BCE0 */
    a1 = g->read_word(s0 + 4u);   /* 8001BCE4 */
    a2 = g->read_word(s0 + 8u);   /* 8001BCE8 */
    a3 = g->read_word(s0 + 12u);   /* 8001BCEC */
    gp = g->read_word(s0 + 16u);   /* 8001BCF0 */
L_8001BCF4:
    STEP();
    g->gte_mtc2(0, a0);   /* 8001BCF4 */
    g->gte_mtc2(1, a1);   /* 8001BCF8 */
    g->gte_mtc2(2, a2);   /* 8001BCFC */
    g->gte_mtc2(3, a3);   /* 8001BD00 */
    g->gte_mtc2(4, gp);   /* 8001BD04 */
    g->gte_mtc2(5, g->read_word(s0 + 20u));   /* 8001BD08 */
    t9 = a1 >> 16;   /* 8001BD0C */
    s4 = a3 >> 16;   /* 8001BD10 */
    g->gte_cop2(0x0280030u);   /* 8001BD14 */
    a0 = g->read_word(s0 + 52u);   /* 8001BD18 */
    a1 = g->read_word(s0 + 56u);   /* 8001BD1C */
    a2 = g->read_word(s0 + 60u);   /* 8001BD20 */
    a3 = g->read_word(s0 + 64u);   /* 8001BD24 */
    g->gte_cop2(0x1400006u);   /* 8001BD28 */
    gp = g->read_word(s0 + 68u);   /* 8001BD2C */
    s4 = s4 << 16;   /* 8001BD30 */
    t9 = t9 | s4;   /* 8001BD34 */
    if (add_ovf(s2, 4294967295u)) goto fail;
    s2 = s2 + 4294967295u;   /* 8001BD38 */
    t8 = g->gte_mfc2(12);   /* 8001BD3C */
    s4 = g->gte_mfc2(13);   /* 8001BD40 */
    s5 = g->gte_mfc2(14);   /* 8001BD44 */
    s3 = g->gte_mfc2(24);   /* 8001BD48 */
    t8 = t8 & s4;   /* 8001BD4C */
    /* 8001BD50 */ if ((int32_t)s3 <= 0) {
        s4 = g->read_word(s0 + 40u);
        goto L_8001BE04;
    }
    s4 = g->read_word(s0 + 40u);   /* 8001BD54 */
    t8 = t8 & s5;   /* 8001BD58 */
    v0 = s4 >> 24;   /* 8001BD5C */
    v0 = v0 & 0x2u;   /* 8001BD60 */
    /* 8001BD64 */ if (v0 != 0u) {
        PSW(t1 + 8u, g->gte_mfc2(12));
        goto L_8001C260;
    }
    PSW(t1 + 8u, g->gte_mfc2(12));   /* 8001BD68 */
    PSW(t1 + 16u, g->gte_mfc2(13));   /* 8001BD6C */
    PSW(t1 + 24u, g->gte_mfc2(14));   /* 8001BD70 */
    g->gte_mtc2(0, g->read_word(s0 + 24u));   /* 8001BD74 */
    g->gte_mtc2(1, g->read_word(s0 + 28u));   /* 8001BD78 */
    /* nop */   /* 8001BD7C */
    v0 = g->read_word(s0 + 20u);   /* 8001BD80 */
    g->gte_cop2(0x0180001u);   /* 8001BD84 */
    v0 = (uint32_t)((int32_t)v0 >> 13);   /* 8001BD88 */
    v0 = v0 & 0xF8u;   /* 8001BD8C */
    s3 = g->gte_mfc2(14);   /* 8001BD90 */
    if (add_ovf(v0, 4294967168u)) goto fail;
    v0 = v0 + 4294967168u;   /* 8001BD94 */
    t8 = t8 & s3;   /* 8001BD98 */
    t8 = t8 & fp;   /* 8001BD9C */
    /* 8001BDA0 */ if (t8 != 0u) {
        g->gte_cop2(0x168002Eu);
        goto L_8001BE04;
    }
    g->gte_cop2(0x168002Eu);   /* 8001BDA4 */
    PSW(t1 + 32u, g->gte_mfc2(14));   /* 8001BDA8 */
    s3 = g->gte_mfc2(7);   /* 8001BDAC */
    PSW(t1 + 4u, s4);   /* 8001BDB0 */
    s5 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001BDB4 */
    /* 8001BDB8 */ if (s5 != 0u) {
        s3 = (uint32_t)((int32_t)s3 >> 3);
        goto L_8001BE04;
    }
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001BDBC */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001BDC0 */
    if (add_ovf(s3, 1024u)) goto fail;
    s3 = s3 + 1024u;   /* 8001BDC4 */
    s3 = s3 & 0x1FFCu;   /* 8001BDC8 */
    if (add_ovf(t2, s3)) goto fail;
    s3 = t2 + s3;   /* 8001BDCC */
    t8 = g->read_word(s0 + 48u);   /* 8001BDD0 */
    s4 = g->read_word(s0 + 44u);   /* 8001BDD4 */
    v0 = g->read_word(s3 + 0u);   /* 8001BDD8 */
    if (add_ovf(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001BDDC */
    s5 = v0 & t4;   /* 8001BDE0 */
    v0 = s5 | t5;   /* 8001BDE4 */
    s5 = t1 & t4;   /* 8001BDE8 */
    PSW(s3 + 0u, s5);   /* 8001BDEC */
    PSW(t1 + 0u, v0);   /* 8001BDF0 */
    PSW(t1 + 12u, s4);   /* 8001BDF4 */
    PSW(t1 + 20u, t8);   /* 8001BDF8 */
    PSW(t1 + 28u, t9);   /* 8001BDFC */
    if (add_ovf(t1, 36u)) goto fail;
    t1 = t1 + 36u;   /* 8001BE00 */
L_8001BE04:
    /* 8001BE04 */ if ((int32_t)s2 > 0) {
        if (add_ovf(s0, 52u)) goto fail;
        s0 = s0 + 52u;
        goto L_8001BCF4;
    }
    if (add_ovf(s0, 52u)) goto fail;
    s0 = s0 + 52u;   /* 8001BE08 */
    /* 8001BE0C */
    s1 = 0u | a0;
    goto L_8001B730;
L_8001BE14:
    t5 = 0x09000000u;   /* 8001BE14 */
    a0 = g->read_word(s0 + 0u);   /* 8001BE18 */
    a1 = g->read_word(s0 + 4u);   /* 8001BE1C */
    a2 = g->read_word(s0 + 8u);   /* 8001BE20 */
    a3 = g->read_word(s0 + 12u);   /* 8001BE24 */
L_8001BE28:
    STEP();
    g->gte_mtc2(0, a0);   /* 8001BE28 */
    g->gte_mtc2(1, a1);   /* 8001BE2C */
    g->gte_mtc2(2, a2);   /* 8001BE30 */
    g->gte_mtc2(3, a3);   /* 8001BE34 */
    g->gte_mtc2(4, g->read_word(s0 + 16u));   /* 8001BE38 */
    g->gte_mtc2(5, g->read_word(s0 + 20u));   /* 8001BE3C */
    if (add_ovf(s2, 4294967295u)) goto fail;
    s2 = s2 + 4294967295u;   /* 8001BE40 */
    t9 = a1 >> 16;   /* 8001BE44 */
    g->gte_cop2(0x0280030u);   /* 8001BE48 */
    a0 = g->read_word(s0 + 52u);   /* 8001BE4C */
    a1 = g->read_word(s0 + 56u);   /* 8001BE50 */
    a2 = g->read_word(s0 + 60u);   /* 8001BE54 */
    a3 = g->read_word(s0 + 64u);   /* 8001BE58 */
    g->gte_cop2(0x1400006u);   /* 8001BE5C */
    gp = g->read_word(s0 + 40u);   /* 8001BE60 */
    v0 = g->read_word(s0 + 20u);   /* 8001BE64 */
    s3 = g->gte_mfc2(24);   /* 8001BE68 */
    v0 = (uint32_t)((int32_t)v0 >> 13);   /* 8001BE6C */
    /* 8001BE70 */ if ((int32_t)s3 <= 0) {
        g->gte_cop2(0x158002Du);
        goto L_8001BF10;
    }
    g->gte_cop2(0x158002Du);   /* 8001BE74 */
    s3 = g->gte_mfc2(12);   /* 8001BE78 */
    s4 = g->gte_mfc2(13);   /* 8001BE7C */
    s5 = g->gte_mfc2(14);   /* 8001BE80 */
    s3 = s3 & s4;   /* 8001BE84 */
    s3 = s3 & s5;   /* 8001BE88 */
    s3 = s3 & fp;   /* 8001BE8C */
    /* 8001BE90 */ if (s3 != 0u) {
        s3 = g->gte_mfc2(7);
        goto L_8001BF10;
    }
    s3 = g->gte_mfc2(7);   /* 8001BE94 */
    v0 = v0 & 0xF8u;   /* 8001BE98 */
    s5 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001BE9C */
    /* 8001BEA0 */ if (s5 != 0u) {
        if (add_ovf(v0, 4294967168u)) goto fail;
        v0 = v0 + 4294967168u;
        goto L_8001BF10;
    }
    if (add_ovf(v0, 4294967168u)) goto fail;
    v0 = v0 + 4294967168u;   /* 8001BEA4 */
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001BEA8 */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001BEAC */
    if (add_ovf(s3, 1024u)) goto fail;
    s3 = s3 + 1024u;   /* 8001BEB0 */
    s3 = s3 & 0x1FFCu;   /* 8001BEB4 */
    if (add_ovf(t2, s3)) goto fail;
    v1 = t2 + s3;   /* 8001BEB8 */
    v0 = g->read_word(v1 + 0u);   /* 8001BEBC */
    s4 = g->read_word(s0 + 32u);   /* 8001BEC0 */
    s5 = g->read_word(s0 + 44u);   /* 8001BEC4 */
    t3 = g->read_word(s0 + 48u);   /* 8001BEC8 */
    s3 = g->read_word(s0 + 36u);   /* 8001BECC */
    v0 = v0 & t4;   /* 8001BED0 */
    t8 = v0 | t5;   /* 8001BED4 */
    v0 = t1 & t4;   /* 8001BED8 */
    PSW(v1 + 0u, v0);   /* 8001BEDC */
    if (add_ovf(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001BEE0 */
    if (add_ovf(t1, 40u)) goto fail;
    t1 = t1 + 40u;   /* 8001BEE4 */
    PSW(t1 - 40u, t8);   /* 8001BEE8 */
    PSW(t1 - 36u, s4);   /* 8001BEEC */
    PSW(t1 - 32u, g->gte_mfc2(12));   /* 8001BEF0 */
    PSW(t1 - 28u, s5);   /* 8001BEF4 */
    PSW(t1 - 24u, s3);   /* 8001BEF8 */
    PSW(t1 - 20u, g->gte_mfc2(13));   /* 8001BEFC */
    PSW(t1 - 16u, t3);   /* 8001BF00 */
    PSW(t1 - 12u, gp);   /* 8001BF04 */
    PSW(t1 - 8u, g->gte_mfc2(14));   /* 8001BF08 */
    PSW(t1 - 4u, t9);   /* 8001BF0C */
L_8001BF10:
    /* 8001BF10 */ if ((int32_t)s2 > 0) {
        if (add_ovf(s0, 52u)) goto fail;
        s0 = s0 + 52u;
        goto L_8001BE28;
    }
    if (add_ovf(s0, 52u)) goto fail;
    s0 = s0 + 52u;   /* 8001BF14 */
    /* 8001BF18 */
    s1 = 0u | a0;
    goto L_8001B730;
L_8001BF20:
    t5 = 0x0C000000u;   /* 8001BF20 */
    a0 = g->read_word(s0 + 0u);   /* 8001BF24 */
    a1 = g->read_word(s0 + 4u);   /* 8001BF28 */
    a2 = g->read_word(s0 + 8u);   /* 8001BF2C */
    a3 = g->read_word(s0 + 12u);   /* 8001BF30 */
L_8001BF34:
    STEP();
    g->gte_mtc2(0, a0);   /* 8001BF34 */
    g->gte_mtc2(1, a1);   /* 8001BF38 */
    g->gte_mtc2(2, a2);   /* 8001BF3C */
    g->gte_mtc2(3, a3);   /* 8001BF40 */
    g->gte_mtc2(4, g->read_word(s0 + 16u));   /* 8001BF44 */
    g->gte_mtc2(5, g->read_word(s0 + 20u));   /* 8001BF48 */
    t9 = a1 >> 16;   /* 8001BF4C */
    s3 = a3 >> 16;   /* 8001BF50 */
    g->gte_cop2(0x0280030u);   /* 8001BF54 */
    a0 = g->read_word(s0 + 64u);   /* 8001BF58 */
    a1 = g->read_word(s0 + 68u);   /* 8001BF5C */
    a2 = g->read_word(s0 + 72u);   /* 8001BF60 */
    a3 = g->read_word(s0 + 76u);   /* 8001BF64 */
    if (add_ovf(s2, 4294967295u)) goto fail;
    s2 = s2 + 4294967295u;   /* 8001BF68 */
    g->gte_cop2(0x1400006u);   /* 8001BF6C */
    PSW(t1 + 48u, s3);   /* 8001BF70 */
    s3 = g->gte_mfc2(24);   /* 8001BF74 */
    v0 = g->gte_mfc2(12);   /* 8001BF78 */
    /* 8001BF7C */ if ((int32_t)s3 <= 0) {
        PSW(t1 + 8u, g->gte_mfc2(12));
        goto L_8001C044;
    }
    PSW(t1 + 8u, g->gte_mfc2(12));   /* 8001BF80 */
    PSW(t1 + 20u, g->gte_mfc2(13));   /* 8001BF84 */
    PSW(t1 + 32u, g->gte_mfc2(14));   /* 8001BF88 */
    s4 = g->gte_mfc2(13);   /* 8001BF8C */
    g->gte_mtc2(0, g->read_word(s0 + 24u));   /* 8001BF90 */
    g->gte_mtc2(1, g->read_word(s0 + 28u));   /* 8001BF94 */
    s5 = g->gte_mfc2(14);   /* 8001BF98 */
    v0 = v0 & s4;   /* 8001BF9C */
    g->gte_cop2(0x0180001u);   /* 8001BFA0 */
    v0 = v0 & s5;   /* 8001BFA4 */
    s5 = g->read_word(s0 + 56u);   /* 8001BFA8 */
    t8 = g->read_word(s0 + 60u);   /* 8001BFAC */
    s3 = g->gte_mfc2(14);   /* 8001BFB0 */
    s4 = g->read_word(s0 + 40u);   /* 8001BFB4 */
    v0 = v0 & s3;   /* 8001BFB8 */
    v0 = v0 & fp;   /* 8001BFBC */
    /* 8001BFC0 */ if (v0 != 0u) {
        g->gte_cop2(0x168002Eu);
        goto L_8001C044;
    }
    g->gte_cop2(0x168002Eu);   /* 8001BFC4 */
    v0 = g->read_word(s0 + 20u);   /* 8001BFC8 */
    s3 = g->gte_mfc2(7);   /* 8001BFCC */
    v0 = (uint32_t)((int32_t)v0 >> 13);   /* 8001BFD0 */
    v0 = v0 & 0xF8u;   /* 8001BFD4 */
    if (add_ovf(v0, 4294967168u)) goto fail;
    v0 = v0 + 4294967168u;   /* 8001BFD8 */
    v1 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001BFDC */
    /* 8001BFE0 */ if (v1 != 0u) {
        s3 = (uint32_t)((int32_t)s3 >> 3);
        goto L_8001C044;
    }
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001BFE4 */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001BFE8 */
    if (add_ovf(s3, 1024u)) goto fail;
    s3 = s3 + 1024u;   /* 8001BFEC */
    s3 = s3 & 0x1FFCu;   /* 8001BFF0 */
    if (add_ovf(t2, s3)) goto fail;
    v1 = t2 + s3;   /* 8001BFF4 */
    v0 = g->read_word(v1 + 0u);   /* 8001BFF8 */
    gp = g->read_word(s0 + 48u);   /* 8001BFFC */
    ra = g->read_word(s0 + 52u);   /* 8001C000 */
    t3 = v0 & t4;   /* 8001C004 */
    t3 = t3 | t5;   /* 8001C008 */
    v0 = t1 & t4;   /* 8001C00C */
    PSW(v1 + 0u, v0);   /* 8001C010 */
    v1 = g->read_word(s0 + 44u);   /* 8001C014 */
    PSW(t1 + 0u, t3);   /* 8001C018 */
    PSW(t1 + 4u, s4);   /* 8001C01C */
    PSW(t1 + 12u, s5);   /* 8001C020 */
    PSW(t1 + 16u, v1);   /* 8001C024 */
    PSW(t1 + 24u, t8);   /* 8001C028 */
    PSW(t1 + 28u, gp);   /* 8001C02C */
    PSW(t1 + 36u, t9);   /* 8001C030 */
    PSW(t1 + 40u, ra);   /* 8001C034 */
    PSW(t1 + 44u, g->gte_mfc2(14));   /* 8001C038 */
    if (add_ovf(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001C03C */
    if (add_ovf(t1, 52u)) goto fail;
    t1 = t1 + 52u;   /* 8001C040 */
L_8001C044:
    /* 8001C044 */ if ((int32_t)s2 > 0) {
        if (add_ovf(s0, 64u)) goto fail;
        s0 = s0 + 64u;
        goto L_8001BF34;
    }
    if (add_ovf(s0, 64u)) goto fail;
    s0 = s0 + 64u;   /* 8001C048 */
    /* 8001C04C */
    s1 = 0u | a0;
    goto L_8001B730;

L_8001C058:
    if (add_ovf(t6, 4294967295u)) goto fail;
    t6 = t6 + 4294967295u;   /* 8001C058 */
    /* 8001C05C */ if ((int32_t)t6 > 0) {
        /* nop */
        goto L_8001B724;
    }
    /* nop */   /* 8001C060 */
L_8001C064:
    at = 0x80070000u;   /* 8001C064 */
    PSW(at - 29952u, t0);   /* 8001C068 */
    at = 0x80070000u;   /* 8001C06C */
    PSW(at - 29956u, t1);   /* 8001C070 */
    goto done;
L_8001C0A8:
    t5 = g->read_word(s0 + 20u);   /* 8001C0A8 */
    s3 = 0xE1000000u;   /* 8001C0AC */
    t5 = (uint32_t)((int32_t)t5 >> 16);   /* 8001C0B0 */
    t5 = t5 & 0x60u;   /* 8001C0B4 */
    t5 = t5 | 0x200u;   /* 8001C0B8 */
    t5 = t5 | s3;   /* 8001C0BC */
    PSW(t1 + 4u, t5);   /* 8001C0C0 */
    t5 = 0x05000000u;   /* 8001C0C4 */
    s3 = s4 & t4;   /* 8001C0C8 */
    s3 = s3 | t5;   /* 8001C0CC */
    PSW(t1 + 0u, s3);   /* 8001C0D0 */
    s3 = t1 & t4;   /* 8001C0D4 */
    PSW(t8 + 0u, s3);   /* 8001C0D8 */
    PSW(t1 + 8u, s5);   /* 8001C0DC */
    PSW(t1 + 12u, g->gte_mfc2(12));   /* 8001C0E0 */
    PSW(t1 + 16u, g->gte_mfc2(13));   /* 8001C0E4 */
    PSW(t1 + 20u, g->gte_mfc2(14));   /* 8001C0E8 */
    t5 = 0x04000000u;   /* 8001C0EC */
    if (add_ovf(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001C0F0 */
    if (add_ovf(t1, 28u)) goto fail;
    t1 = t1 + 28u;   /* 8001C0F4 */
    /* 8001C0F8 */ if ((int32_t)s2 > 0) {
        if (add_ovf(s0, 32u)) goto fail;
        s0 = s0 + 32u;
        goto L_8001B784;
    }
    if (add_ovf(s0, 32u)) goto fail;
    s0 = s0 + 32u;   /* 8001C0FC */
    /* 8001C100 */
    s1 = 0u | a0;
    goto L_8001B730;
L_8001C108:
    t5 = g->read_word(s0 + 20u);   /* 8001C108 */
    s3 = 0xE1000000u;   /* 8001C10C */
    t5 = (uint32_t)((int32_t)t5 >> 16);   /* 8001C110 */
    t5 = t5 & 0x60u;   /* 8001C114 */
    t5 = t5 | 0x200u;   /* 8001C118 */
    t5 = t5 | s3;   /* 8001C11C */
    PSW(t1 + 4u, t5);   /* 8001C120 */
    t5 = 0x07000000u;   /* 8001C124 */
    s3 = s4 & t4;   /* 8001C128 */
    s3 = s3 | t5;   /* 8001C12C */
    PSW(t1 + 0u, s3);   /* 8001C130 */
    s3 = t1 & t4;   /* 8001C134 */
    PSW(t8 + 0u, s3);   /* 8001C138 */
    PSW(t1 + 8u, s5);   /* 8001C13C */
    PSW(t1 + 12u, g->gte_mfc2(12));   /* 8001C140 */
    PSW(t1 + 20u, g->gte_mfc2(13));   /* 8001C144 */
    PSW(t1 + 28u, g->gte_mfc2(14));   /* 8001C148 */
    s4 = g->read_word(s0 + 36u);   /* 8001C14C */
    PSW(t1 + 24u, t9);   /* 8001C150 */
    PSW(t1 + 16u, s4);   /* 8001C154 */
    t5 = 0x06000000u;   /* 8001C158 */
    if (add_ovf(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001C15C */
    if (add_ovf(t1, 36u)) goto fail;
    t1 = t1 + 36u;   /* 8001C160 */
    /* 8001C164 */ if ((int32_t)s2 > 0) {
        if (add_ovf(s0, 40u)) goto fail;
        s0 = s0 + 40u;
        goto L_8001BBE0;
    }
    if (add_ovf(s0, 40u)) goto fail;
    s0 = s0 + 40u;   /* 8001C168 */
    /* 8001C16C */
    s1 = 0u | a0;
    goto L_8001B730;
L_8001C174:
    gp = g->read_word(s0 + 56u);   /* 8001C174 */
    s3 = g->gte_mfc2(24);   /* 8001C178 */
    if (add_ovf(s2, 4294967295u)) goto fail;
    s2 = s2 + 4294967295u;   /* 8001C17C */
    /* 8001C180 */ if ((int32_t)s3 <= 0) {
        PSW(t1 + 12u, g->gte_mfc2(12));
        goto L_8001C250;
    }
    PSW(t1 + 12u, g->gte_mfc2(12));   /* 8001C184 */
    PSW(t1 + 16u, g->gte_mfc2(13));   /* 8001C188 */
    PSW(t1 + 20u, g->gte_mfc2(14));   /* 8001C18C */
    v0 = g->gte_mfc2(12);   /* 8001C190 */
    s3 = g->gte_mfc2(13);   /* 8001C194 */
    s5 = g->gte_mfc2(14);   /* 8001C198 */
    v0 = v0 & s3;   /* 8001C19C */
    v0 = v0 & s5;   /* 8001C1A0 */
    g->gte_mtc2(0, g->read_word(s0 + 24u));   /* 8001C1A4 */
    g->gte_mtc2(1, g->read_word(s0 + 28u));   /* 8001C1A8 */
    t8 = t8 << 16;   /* 8001C1AC */
    s4 = s4 | t8;   /* 8001C1B0 */
    g->gte_cop2(0x0180001u);   /* 8001C1B4 */
    PSW(t1 + 8u, s4);   /* 8001C1B8 */
    s3 = g->gte_mfc2(14);   /* 8001C1BC */
    /* nop */   /* 8001C1C0 */
    v0 = v0 & s3;   /* 8001C1C4 */
    v0 = v0 & fp;   /* 8001C1C8 */
    /* 8001C1CC */ if (v0 != 0u) {
        /* nop */
        goto L_8001C250;
    }
    /* nop */   /* 8001C1D0 */
    g->gte_cop2(0x168002Eu);   /* 8001C1D4 */
    v0 = g->read_word(s0 + 20u);   /* 8001C1D8 */
    s3 = g->gte_mfc2(7);   /* 8001C1DC */
    v0 = (uint32_t)((int32_t)v0 >> 13);   /* 8001C1E0 */
    v0 = v0 & 0xF8u;   /* 8001C1E4 */
    if (add_ovf(v0, 4294967168u)) goto fail;
    v0 = v0 + 4294967168u;   /* 8001C1E8 */
    s5 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001C1EC */
    /* 8001C1F0 */ if (s5 != 0u) {
        s3 = (uint32_t)((int32_t)s3 >> 3);
        goto L_8001C250;
    }
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001C1F4 */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001C1F8 */
    if (add_ovf(s3, 1024u)) goto fail;
    s3 = s3 + 1024u;   /* 8001C1FC */
    s3 = s3 & 0x1FFCu;   /* 8001C200 */
    if (add_ovf(t2, s3)) goto fail;
    t8 = t2 + s3;   /* 8001C204 */
    t5 = g->read_word(s0 + 20u);   /* 8001C208 */
    s3 = 0xE1000000u;   /* 8001C20C */
    t5 = (uint32_t)((int32_t)t5 >> 16);   /* 8001C210 */
    t5 = t5 & 0x60u;   /* 8001C214 */
    t5 = t5 | 0x200u;   /* 8001C218 */
    t5 = t5 | s3;   /* 8001C21C */
    PSW(t1 + 4u, t5);   /* 8001C220 */
    t5 = 0x06000000u;   /* 8001C224 */
    s4 = g->read_word(t8 + 0u);   /* 8001C228 */
    if (add_ovf(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001C22C */
    s5 = s4 & t4;   /* 8001C230 */
    s5 = s5 | t5;   /* 8001C234 */
    PSW(t1 + 0u, s5);   /* 8001C238 */
    s5 = t1 & t4;   /* 8001C23C */
    PSW(t8 + 0u, s5);   /* 8001C240 */
    PSW(t1 + 24u, g->gte_mfc2(14));   /* 8001C244 */
    if (add_ovf(t1, 32u)) goto fail;
    t1 = t1 + 32u;   /* 8001C248 */
    t5 = 0x05000000u;   /* 8001C24C */
L_8001C250:
    /* 8001C250 */ if ((int32_t)s2 > 0) {
        if (add_ovf(s0, 40u)) goto fail;
        s0 = s0 + 40u;
        goto L_8001B994;
    }
    if (add_ovf(s0, 40u)) goto fail;
    s0 = s0 + 40u;   /* 8001C254 */
    /* 8001C258 */
    s1 = 0u | a0;
    goto L_8001B730;
L_8001C260:
    PSW(t1 + 12u, g->gte_mfc2(12));   /* 8001C260 */
    PSW(t1 + 20u, g->gte_mfc2(13));   /* 8001C264 */
    PSW(t1 + 28u, g->gte_mfc2(14));   /* 8001C268 */
    g->gte_mtc2(0, g->read_word(s0 + 24u));   /* 8001C26C */
    g->gte_mtc2(1, g->read_word(s0 + 28u));   /* 8001C270 */
    v0 = g->read_word(s0 + 20u);   /* 8001C274 */
    /* nop */   /* 8001C278 */
    g->gte_cop2(0x0180001u);   /* 8001C27C */
    s3 = g->gte_mfc2(14);   /* 8001C280 */
    v0 = (uint32_t)((int32_t)v0 >> 13);   /* 8001C284 */
    t8 = t8 & s3;   /* 8001C288 */
    t8 = t8 & fp;   /* 8001C28C */
    /* 8001C290 */ if (t8 != 0u) {
        g->gte_cop2(0x168002Eu);
        goto L_8001C320;
    }
    g->gte_cop2(0x168002Eu);   /* 8001C294 */
    v0 = v0 & 0xF8u;   /* 8001C298 */
    s3 = g->gte_mfc2(7);   /* 8001C29C */
    if (add_ovf(v0, 4294967168u)) goto fail;
    v0 = v0 + 4294967168u;   /* 8001C2A0 */
    s5 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001C2A4 */
    /* 8001C2A8 */ if (s5 != 0u) {
        PSW(t1 + 36u, g->gte_mfc2(14));
        goto L_8001C320;
    }
    PSW(t1 + 36u, g->gte_mfc2(14));   /* 8001C2AC */
    PSW(t1 + 8u, s4);   /* 8001C2B0 */
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001C2B4 */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001C2B8 */
    if (add_ovf(s3, 1024u)) goto fail;
    s3 = s3 + 1024u;   /* 8001C2BC */
    s3 = s3 & 0x1FFCu;   /* 8001C2C0 */
    if (add_ovf(t2, s3)) goto fail;
    t8 = t2 + s3;   /* 8001C2C4 */
    t5 = g->read_word(s0 + 20u);   /* 8001C2C8 */
    s3 = 0xE1000000u;   /* 8001C2CC */
    t5 = (uint32_t)((int32_t)t5 >> 16);   /* 8001C2D0 */
    t5 = t5 & 0x60u;   /* 8001C2D4 */
    t5 = t5 | 0x200u;   /* 8001C2D8 */
    t5 = t5 | s3;   /* 8001C2DC */
    PSW(t1 + 4u, t5);   /* 8001C2E0 */
    t5 = 0x09000000u;   /* 8001C2E4 */
    s4 = g->read_word(t8 + 0u);   /* 8001C2E8 */
    if (add_ovf(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001C2EC */
    s5 = s4 & t4;   /* 8001C2F0 */
    s5 = s5 | t5;   /* 8001C2F4 */
    PSW(t1 + 0u, s5);   /* 8001C2F8 */
    s5 = t1 & t4;   /* 8001C2FC */
    PSW(t8 + 0u, s5);   /* 8001C300 */
    s4 = g->read_word(s0 + 44u);   /* 8001C304 */
    s5 = g->read_word(s0 + 48u);   /* 8001C308 */
    PSW(t1 + 16u, s4);   /* 8001C30C */
    PSW(t1 + 24u, s5);   /* 8001C310 */
    PSW(t1 + 32u, t9);   /* 8001C314 */
    if (add_ovf(t1, 44u)) goto fail;
    t1 = t1 + 44u;   /* 8001C318 */
    t5 = 0x08000000u;   /* 8001C31C */
L_8001C320:
    /* 8001C320 */ if ((int32_t)s2 > 0) {
        if (add_ovf(s0, 52u)) goto fail;
        s0 = s0 + 52u;
        goto L_8001BCF4;
    }
    if (add_ovf(s0, 52u)) goto fail;
    s0 = s0 + 52u;   /* 8001C324 */
    /* 8001C328 */
    s1 = 0u | a0;
    goto L_8001B730;

done:
    *v0p = v0;
    (void)at; (void)v1; (void)a0; (void)a1; (void)a2; (void)a3; (void)t3; (void)t8; (void)t9; (void)s6; (void)gp; (void)ra; (void)fp;
    return 1;
fail:
    if (started && !nested) {
        gte_undo(g);
        b13_undo(g);
    }
    return 0;
}

int mmr_polys_transform(const MmrGuest* g, uint32_t* v0)
{
    return polys_transform_run(g, v0, 0);
}

/* EXE 0x80028C48 CircuitFlush(): CameraMatrixSet(0) (its frame is the one below this function's: `sp` is the caller's), then PolysTransform; v0 is
 * PolysTransform's (which starts from CameraMatrixSet's). Declines like PolysTransform, with the camera matrix's GTE work undone. */
int mmr_circuit_flush(const MmrGuest* g, uint32_t sp, uint32_t* v0)
{
    const MmrGuest* lg;
    uint32_t r;
    if (!gte_usable(g))
        return 0;
    lg = b15_logging_guest(g);
    gte_mark(g);
    if (!camera_matrix_set_run(lg, sp - 24u, 0u, &r) || !polys_transform_run(lg, &r, 1)) {
        gte_undo(g);
        b13_undo(g);
        return 0;
    }
    *v0 = r;
    return 1;
}

/* ---- Batch 18 18a: the other matrix products, the uniform scale, FixSqrt, ArcCos, VecDivXY and the two GTE setters -----------------
 * Same conventions as batches 11 to 17: the GTE instructions are issued through MmrGuest.gte_* in the original's order and form; every
 * path that issues one declines while the PGXP engine is on (gte_ok == 0). The int functions return 0 = declined (nothing written, GTE
 * words as they were) or 1 = done. The dead stack words below sp that the original builds its diagonal matrix in are not reproduced.
 * MatrixMul2 / MatrixMul3 (only called from the dead wrapper code at 0x80019E5C), VecDivXY, ArcCos, GteSetRotation and GteSetTranslation
 * have no caller in the game; the C is checked against the original instructions all the same. ---- */

/* EXE 0x8001A11C MatrixMul2(a, b): the product of the s16 matrices a (the light matrix, ctrl 8..12) and b, left in the light matrix
 * (ctrl 8..12 = the nine halves c0[0] c1[0] f[0] c0[1] c1[1] f[1] c0[2] c1[2] f[2], column j of b through MVMVA), the back colour
 * (ctrl 13..15) reloaded from the three halves at 0x80019E54. The columns of b are read as the three mtc2 pairs of MatrixMul;
 * the intermediate columns come back through IR1..3 (mfc2 9..11), as the original does. v0 = the sign-extended half at b + 16. */
int mmr_matrix_mul2(const MmrGuest* g, uint32_t a, uint32_t b, uint32_t* v0)
{
    uint32_t aw[5], w0, w1, w2, w3, h8, t1, t2, k;
    uint32_t c0[3], c1[3], f[3], m[5];
    if (!gte_usable(g))
        return 0;
    matrix_words(g, a, aw);
    for (k = 0u; k < 5u; ++k)
        g->gte_ctc2(8u + k, aw[k]);
    w0 = g->read_word(b);
    w1 = g->read_word(b + 4u);
    w2 = g->read_word(b + 8u);
    w3 = g->read_word(b + 12u);
    h8 = sext16(g->read_half(b + 16u));
    t1 = ((w1 >> 16) << 16) | (w0 & 0xFFFFu);          /* V0 = (b0, b3, b6) */
    t2 = w3 & 0xFFFFu;
    g->gte_mtc2(0u, t1);
    g->gte_mtc2(1u, t2);
    g->gte_cop2(MMR_MVMVA_ROT);
    t1 = (w2 << 16) | (w0 >> 16);                      /* V0 = (b1, b4, b7) */
    t2 = w3 >> 16;
    g->gte_mtc2(0u, t1);
    g->gte_mtc2(1u, t2);
    for (k = 0u; k < 3u; ++k)
        c0[k] = g->gte_mfc2(9u + k);
    g->gte_cop2(MMR_MVMVA_ROT);
    t1 = ((w2 >> 16) << 16) | (w1 & 0xFFFFu);          /* V0 = (b2, b5, b8) */
    t2 = h8 & 0xFFFFu;
    g->gte_mtc2(0u, t1);
    g->gte_mtc2(1u, t2);
    for (k = 0u; k < 3u; ++k)
        c1[k] = g->gte_mfc2(9u + k);
    g->gte_cop2(MMR_MVMVA_ROT);
    for (k = 0u; k < 3u; ++k)
        f[k] = g->gte_mfc2(9u + k);
    m[0] = (c1[0] << 16) | (c0[0] & 0xFFFFu);
    m[1] = (f[0] & 0xFFFFu) | (c0[1] << 16);
    m[2] = (f[1] << 16) | (c1[1] & 0xFFFFu);
    m[3] = (c1[2] << 16) | (c0[2] & 0xFFFFu);
    m[4] = f[2];
    for (k = 0u; k < 5u; ++k)
        g->gte_ctc2(8u + k, m[k]);
    for (k = 0u; k < 3u; ++k)
        g->gte_ctc2(13u + k, sext16(g->read_half(0x80019E54u + 2u * k)));
    *v0 = h8;
    return 1;
}

/* EXE 0x8001A248 MatrixMul3(out, a, b): the same product, a in the light matrix (ctrl 8..12, the back colour is not touched), stored as
 * nine halves at out +0..+16 (the last column through MAC1..3, mfc2 25..27); every load comes before the first store, so out may overlap
 * a or b. v0 = 0. */
int mmr_matrix_mul3(const MmrGuest* g, uint32_t out, uint32_t a, uint32_t b, uint32_t* v0)
{
    uint32_t aw[5], w0, w1, w2, w3, h8, t1, t2, k;
    uint32_t c0[3], c1[3], f[3];
    if (!gte_usable(g))
        return 0;
    matrix_words(g, a, aw);
    for (k = 0u; k < 5u; ++k)
        g->gte_ctc2(8u + k, aw[k]);
    w0 = g->read_word(b);
    w1 = g->read_word(b + 4u);
    w2 = g->read_word(b + 8u);
    w3 = g->read_word(b + 12u);
    h8 = sext16(g->read_half(b + 16u));
    t1 = ((w1 >> 16) << 16) | (w0 & 0xFFFFu);
    t2 = w3 & 0xFFFFu;
    g->gte_mtc2(0u, t1);
    g->gte_mtc2(1u, t2);
    g->gte_cop2(MMR_MVMVA_ROT);
    t1 = (w2 << 16) | (w0 >> 16);
    t2 = w3 >> 16;
    g->gte_mtc2(0u, t1);
    g->gte_mtc2(1u, t2);
    for (k = 0u; k < 3u; ++k)
        c0[k] = g->gte_mfc2(9u + k);
    g->gte_cop2(MMR_MVMVA_ROT);
    t1 = ((w2 >> 16) << 16) | (w1 & 0xFFFFu);
    t2 = h8 & 0xFFFFu;
    g->gte_mtc2(0u, t1);
    g->gte_mtc2(1u, t2);
    for (k = 0u; k < 3u; ++k)
        c1[k] = g->gte_mfc2(9u + k);
    g->gte_cop2(MMR_MVMVA_ROT);
    g->write_half(out, (uint16_t)c0[0]);
    g->write_half(out + 2u, (uint16_t)c1[0]);
    g->write_half(out + 12u, (uint16_t)c0[2]);
    g->write_half(out + 14u, (uint16_t)c1[2]);
    for (k = 0u; k < 3u; ++k)
        f[k] = g->gte_mfc2(25u + k);
    g->write_half(out + 8u, (uint16_t)c1[1]);
    g->write_half(out + 10u, (uint16_t)f[1]);
    g->write_half(out + 4u, (uint16_t)f[0]);
    g->write_half(out + 6u, (uint16_t)c0[1]);
    g->write_half(out + 16u, (uint16_t)f[2]);
    *v0 = 0u;
    return 1;
}

/* EXE 0x8001A9E8 MatrixScaleUniform(out, m, s): MatrixMul(out, m, b) with b = diag(s, s, s) (the low half of s, no translation; the
 * original builds b in the dead stack words just below sp). v0 = out + 20. Declines while PGXP is on. */
int mmr_matrix_scale_uniform(const MmrGuest* g, uint32_t out, uint32_t m, uint32_t s, uint32_t* v0)
{
    uint32_t bw[8];
    if (!gte_usable(g))
        return 0;
    bw[0] = s & 0xFFFFu;
    bw[1] = 0u;
    bw[2] = s & 0xFFFFu;
    bw[3] = 0u;
    bw[4] = sext16(s);
    bw[5] = bw[6] = bw[7] = 0u;
    return matrix_mul_run(g, out, m, bw, v0);
}

/* EXE 0x8001A0A8 FixSqrt(x): instruction for instruction the same as Sqrt 0x80019D20 (LZCS / LZCR set, table 0x80068BB0), so the same C. */
uint32_t mmr_fix_sqrt(const MmrGuest* g, uint32_t x)
{
    return mmr_sqrt(g, x);
}

/* EXE 0x80019E00 ArcCos(c): ArcSin(c) - 1024, masked to 0..4095 (the ArcSin call is a jal; ra is kept in t9). Declines c = 0x80000000
 * like ArcSin. */
int mmr_arc_cos(const MmrGuest* g, uint32_t c, uint32_t* out)
{
    uint32_t v;
    if (!mmr_arc_sin(g, c, &v))
        return 0;
    *out = (v - 1024u) & 0xFFFu;
    return 1;
}

/* EXE 0x8001A508 VecDivXY(out, v, d): out.xy = v.xy * (0x01000000 / d) >> 12, the body of VecScaleXY with the divided scale. v0 = the
 * quotient. Declines d = 0 (the original divides by zero). */
int mmr_vec_div_xy(const MmrGuest* g, uint32_t out, uint32_t v, uint32_t d, uint32_t* v0)
{
    uint32_t q;
    if (d == 0u)
        return 0;
    q = (uint32_t)((int32_t)0x01000000 / (int32_t)d);
    *v0 = mmr_vec_scale_xy(g, out, v, q);
    return 1;
}

/* EXE 0x8001A924 GteSetRotation(?, ?, m): ctrl 0..4 (the rotation matrix RT) from the guest matrix at the third argument: four words
 * and the half at +16 sign-extended. Does not write v0. Declines while PGXP is on. */
int mmr_gte_set_rotation(const MmrGuest* g, uint32_t m)
{
    uint32_t w[5], k;
    if (!gte_usable(g))
        return 0;
    matrix_words(g, m, w);
    for (k = 0u; k < 5u; ++k)
        g->gte_ctc2(k, w[k]);
    return 1;
}

/* EXE 0x8001A950 GteSetTranslation(x, y, z): ctrl 5, 6, 7 (TRX, TRY, TRZ). Does not write v0. Declines while PGXP is on. */
int mmr_gte_set_translation(const MmrGuest* g, uint32_t x, uint32_t y, uint32_t z)
{
    if (!gte_usable(g))
        return 0;
    g->gte_ctc2(5u, x);
    g->gte_ctc2(6u, y);
    g->gte_ctc2(7u, z);
    return 1;
}

/* ---- Batch 18 18b: the racer state exit handlers State10Exit, State12Exit, State14Exit, State50Exit, State51Exit, State52Exit ------------
 * GAME.BIN, reached through the racer state table (entries at 0x800BE144, 0x800BE164, 0x800BE184, 0x800BE3C4, 0x800BE3D4, 0x800BE3E4).
 * Each one takes (ctx, slot) like the batch 5 / 6 exits and works on the racer of the slot, [0x800682C8 + 4 * slot]: it clears bits of the
 * racer's flag words (+0x31C, and +0x320 for State14Exit), most of them then restart the idle animation (AnimPlay on the animator
 * [racer + 0x2E4]) and hand back to RacerSetMoveMode when bit 0 of the flags is set. None of them can decline:
 * AnimPlay and RacerSetMoveMode are C that cannot, and the original has no trap or break on any path. The order of the loads and stores is
 * the original's, because the animator may sit anywhere in guest memory (inside the racer record too), and the dead frame (ra, s0) of the
 * original is not reproduced. The registers the original leaves in a0..a3 / v1 / t0..t2 are scratch for its caller (the state machine
 * dispatcher at 0x80053740 reloads a0 and overwrites v0 right after its jalr). ---- */

/* Restart of the animator [racer + 0x2E4] on its default animation: AnimPlay(anim, [anim + 0x44], 1, 25) (a1 is read after the stores
 * of the caller, as the original does). Returns AnimPlay's v0. */
static uint32_t racer_idle_anim_play(const MmrGuest* g, uint32_t anim)
{
    return mmr_anim_play(g, anim, g->read_word(anim + 0x44u), 1u, 25u);
}

/* then: bit 0 of the racer's flags word +0x31C (read again after AnimPlay) set: RacerSetMoveMode(racer, 1), v0 = 4096, else v0 = 0. */
static uint32_t racer_restore_move_mode_if_flag(const MmrGuest* g, uint32_t racer)
{
    if ((g->read_word(racer + 0x31Cu) & 1u) == 0u)
        return 0u;
    return mmr_racer_set_move_mode(g, racer, 1u);
}

/* GAME.BIN 0x800B7610 State10Exit(ctx, slot): [racer + 0x31C] &= ~(bits 19, 20, 21, 22); v0 = the new word. */
uint32_t mmr_state10_exit(const MmrGuest* g, uint32_t slot)
{
    uint32_t racer = racer_of_slot(g, slot);
    uint32_t w = g->read_word(racer + 0x31Cu) & 0xFFEFFFFFu & 0xFFDFFFFFu & 0xFFBFFFFFu & 0xFFF7FFFFu;
    g->write_word(racer + 0x31Cu, w);
    return w;
}

/* GAME.BIN 0x800A0E1C State50Exit, 0x800A0E88 State51Exit, 0x800A0EF4 State52Exit (identical code): [racer + 0x31C] &= ~(bits 19, 23, 24)
 * (the animator [racer + 0x2E4] is read before the store), then AnimPlay(animator, [animator + 0x44], 1, 25); v0 = its result. */
static uint32_t state_exit_clear_and_idle_anim(const MmrGuest* g, uint32_t slot)
{
    uint32_t racer = racer_of_slot(g, slot);
    uint32_t w = g->read_word(racer + 0x31Cu);
    uint32_t anim = g->read_word(racer + 0x2E4u);
    g->write_word(racer + 0x31Cu, w & 0xFEFFFFFFu & 0xFFF7FFFFu & 0xFF7FFFFFu);
    return racer_idle_anim_play(g, anim);
}
uint32_t mmr_state50_exit(const MmrGuest* g, uint32_t slot) { return state_exit_clear_and_idle_anim(g, slot); }
uint32_t mmr_state51_exit(const MmrGuest* g, uint32_t slot) { return state_exit_clear_and_idle_anim(g, slot); }
uint32_t mmr_state52_exit(const MmrGuest* g, uint32_t slot) { return state_exit_clear_and_idle_anim(g, slot); }

/* GAME.BIN 0x800B2444 State12Exit(ctx, slot): [racer + 0x31C] &= ~(bits 23, 24); AnimPlay on the animator [racer + 0x2E4] (read before the store);
 * then RacerSetMoveMode(racer, 1) when bit 0 of the word is set. v0 = 4096 or 0. */
uint32_t mmr_state12_exit(const MmrGuest* g, uint32_t slot)
{
    uint32_t racer = racer_of_slot(g, slot);
    uint32_t w = g->read_word(racer + 0x31Cu);
    uint32_t anim = g->read_word(racer + 0x2E4u);
    g->write_word(racer + 0x31Cu, w & 0xFF7FFFFFu & 0xFEFFFFFFu);
    (void)racer_idle_anim_play(g, anim);
    return racer_restore_move_mode_if_flag(g, racer);
}

/* GAME.BIN 0x800B2524 State14Exit(ctx, slot): [racer + 0x31C] &= ~(bits 19, 20, 22), stored; then [racer + 0x320] &= ~bit 17 and the word +0x31C
 * (read back) &= ~(bits 23, 24), both stored; then the same AnimPlay and RacerSetMoveMode as State12Exit. v0 = 4096 or 0. */
uint32_t mmr_state14_exit(const MmrGuest* g, uint32_t slot)
{
    uint32_t racer = racer_of_slot(g, slot);
    uint32_t w = g->read_word(racer + 0x31Cu);
    uint32_t anim = g->read_word(racer + 0x2E4u);
    uint32_t w2, w3;
    g->write_word(racer + 0x31Cu, w & 0xFFEFFFFFu & 0xFFBFFFFFu & 0xFFF7FFFFu);
    w2 = g->read_word(racer + 0x320u);
    w3 = g->read_word(racer + 0x31Cu);
    g->write_word(racer + 0x320u, w2 & 0xFFFDFFFFu);
    g->write_word(racer + 0x31Cu, w3 & 0xFEFFFFFFu & 0xFF7FFFFFu);
    (void)racer_idle_anim_play(g, anim);
    return racer_restore_move_mode_if_flag(g, racer);
}

/* ---- Batch 18 18c: the camera: CameraSetAspect, CameraScreenCentreSet, CameraPresetMoveTarget (EXE), RaceFramingBounds,
 * RaceFramingScreenBounds (GAME.BIN) ----
 * Same conventions as batches 13 to 18b: the int functions return 0 = declined (nothing written, GTE words as they were) or 1 = done (*v0 = the
 * original's v0), the uint32_t ones cannot decline. The words the originals keep in their own frames (the saved registers, the new target of
 * CameraPresetMoveTarget, the point of RaceFramingBounds) are locals here: no caller can pass a pointer into the callee's fresh frame.
 * mmr.widescreen patches no guest code (the plugin only selects the host display aspect, and the fork's cull sites sit in PolysTransform only),
 * so none of the five computes anything else under it; CameraSetAspect declines only where ProjectionSetup does (PGXP on, a FixMul 6021, a zero
 * divisor). ---- */

#define MMR_CAM_WIDE_FLAG    0x8006FFB0u     /* byte: the `wide` argument of CameraSetAspect */
#define MMR_CAM_SIZE         0x80079258u     /* s16 pair (w, h): the draw area ProjectionSetup is given */
#define MMR_CAM_PROJ_H       0x80076140u     /* s16: H, the first half of the cull record */
#define MMR_CAM_PRESETS      0x800700B0u     /* 12 preset records of 36 bytes: +0 / +4 / +8 target, +32 / +34 screen centre */
#define MMR_CAM_BLEND        0x80070000u     /* blend slots, 0x1C bytes each: slot 0 / 1 = screen centre x / y, 2 .. 4 = target x / y / z */
#define MMR_CAM_MODE_WORD    0x80065A10u     /* the game mode word: bits 6-8 the mode */
#define MMR_RACER_TABLE      0x800682C8u     /* racer pointers, one word per slot */
#define MMR_RACE_STATE_CTX   0x800BE434u     /* the state table StateFlagsOfSlot reads */

/* EXE 0x800234D4 CameraSetAspect(wide, aussie): byte 0x8006FFB0 = wide; the scale vector word V0 (0x80064C5C) = FixDiv(w * k, h * m) for the draw
 * area (w, h) = s16 0x80079258 / 0x8007925A and (k, m) = (0x9000, 0x10000) when the low byte of wide is set, (12288, 16384) otherwise;
 * V1 (0x80064C60) = |V1|; both are then negated unless the low byte of aussie is set; then ProjectionSetup(0x80079258, s16 [0x80076140]).
 * v0 = ProjectionSetup's (0). Declines (stores undone) on a zero FixDiv divisor and wherever ProjectionSetup does. */
int mmr_camera_set_aspect(const MmrGuest* g, uint32_t wide, uint32_t aussie, uint32_t* v0)
{
    const MmrGuest* lg = b15_logging_guest(g);
    uint32_t wide8 = wide & 0xFFu, k = wide8 != 0u ? 0x9000u : 12288u, m = wide8 != 0u ? 0x10000u : 16384u;
    uint32_t num, den, q, v1, h, pv;
    lg->write_byte(MMR_CAM_WIDE_FLAG, (uint8_t)wide);
    num = k * sext16(lg->read_half(MMR_CAM_SIZE));
    den = m * sext16(lg->read_half(MMR_CAM_SIZE + 2u));
    if (!mmr_fix_div(num, den, &q)) {
        b13_undo(g);
        return 0;
    }
    v1 = lg->read_word(MMR_PROJ_SCALE + 4u);
    lg->write_word(MMR_PROJ_SCALE, q);
    if ((int32_t)v1 < 0)
        v1 = 0u - v1;
    lg->write_word(MMR_PROJ_SCALE + 4u, v1);
    if ((aussie & 0xFFu) == 0u) {
        lg->write_word(MMR_PROJ_SCALE, 0u - q);
        lg->write_word(MMR_PROJ_SCALE + 4u, 0u - v1);
    }
    h = sext16(lg->read_half(MMR_CAM_PROJ_H));
    if (!mmr_projection_setup(lg, MMR_CAM_SIZE, h, &pv)) {
        b13_undo(g);
        return 0;
    }
    *v0 = pv;
    return 1;
}

/* EXE 0x80023598 CameraScreenCentreSet(x, y): the halves x / y at 0x800700AC / 0x800700AE and at +32 / +34 of the 12 preset records; the blend
 * slots 0 and 1 (0x80070000 + 0x1C k) become "at rest": slot 0 = (0, 0, 16 sx, 16 sx, 0, 0, 0, 0) and slot 1 words +4 .. +24 = (0, 16 sy, 16 sy,
 * 0, 0, 0), with 16 s = the s16 of the argument << 4 (the word +0 of slot 1 is the last word of slot 0). v0 = 0x8006FFD4. */
uint32_t mmr_camera_screen_centre_set(const MmrGuest* g, uint32_t x, uint32_t y)
{
    uint32_t k, sx = (uint32_t)((int32_t)(x << 16) >> 12), sy = (uint32_t)((int32_t)(y << 16) >> 12), b0 = MMR_CAM_BLEND - 72u, b1;
    g->write_half(MMR_CAM_PRESETS - 4u, (uint16_t)x);
    g->write_half(MMR_CAM_PRESETS - 2u, (uint16_t)y);
    for (k = 0u; k < 12u; ++k) {
        g->write_half(MMR_CAM_PRESETS + 32u + 36u * k, (uint16_t)x);
        g->write_half(MMR_CAM_PRESETS + 34u + 36u * k, (uint16_t)y);
    }
    g->write_word(b0, 0u);
    g->write_word(b0 + 4u, 0u);
    g->write_word(b0 + 8u, sx);
    g->write_word(b0 + 12u, sx);
    g->write_word(b0 + 16u, 0u);
    g->write_word(b0 + 20u, 0u);
    g->write_word(b0 + 24u, 0u);
    g->write_word(b0 + 28u, 0u);
    b1 = b0 + 28u;
    g->write_word(b1 + 4u, 0u);
    g->write_word(b1 + 8u, sy);
    g->write_word(b1 + 12u, sy);
    g->write_word(b1 + 16u, 0u);
    g->write_word(b1 + 20u, 0u);
    g->write_word(b1 + 24u, 0u);
    return b1;
}

/* EXE 0x80023220 CameraPresetMoveTarget(preset, blend, delta): the target of record `preset` (0x800700B0 + 36 preset: +0 / +4 / +8) += the three
 * words at `delta` (all six loads first). A component that changed also rewrites its blend slot word (0x80070000 / +0x1C / +0x38 = the blend
 * time, 300 for the z of preset 6 when the mode word 0x80065A10 bits 6-8 are 2 or more and the argument is 0) before the target word itself;
 * each comparison re-reads the record word, so a record laid over the blend slots behaves as the original. v0 = the new z when it changed, else
 * 0x80070000. */
uint32_t mmr_camera_preset_move_target(const MmrGuest* g, uint32_t preset, uint32_t blend, uint32_t delta)
{
    uint32_t rec = MMR_CAM_PRESETS + 36u * preset, n0, n1, n2, zt = blend;
    n0 = g->read_word(rec) + g->read_word(delta);
    n1 = g->read_word(rec + 4u) + g->read_word(delta + 4u);
    n2 = g->read_word(rec + 8u) + g->read_word(delta + 8u);
    if (((g->read_word(MMR_CAM_MODE_WORD) >> 6) & 7u) >= 2u && preset == 6u && blend == 0u)
        zt = 300u;
    if (g->read_word(rec) != n0) {
        g->write_word(MMR_CAM_BLEND, blend);
        g->write_word(rec, n0);
    }
    if (g->read_word(rec + 4u) != n1) {
        g->write_word(MMR_CAM_BLEND + 28u, blend);
        g->write_word(rec + 4u, n1);
    }
    if (g->read_word(rec + 8u) != n2) {
        g->write_word(MMR_CAM_BLEND + 56u, zt);
        g->write_word(rec + 8u, n2);
        return n2;
    }
    return MMR_CAM_BLEND;
}

/* Does the walk of RaceFramingBounds / RaceFramingScreenBounds use this racer? flag > 0: bit 1 of StateFlagsOfSlot(0x800BE434, slot); flag == 0:
 * RacerIsRacing (low byte); flag < 0: never. */
static int framing_uses(const MmrGuest* g, uint32_t flag, uint32_t slot, uint32_t racer)
{
    if ((int32_t)flag > 0 && (mmr_state_flags_of_slot(g, MMR_RACE_STATE_CTX, slot) & 2u) != 0u)
        return 1;
    if (flag != 0u)
        return 0;
    return (mmr_racer_is_racing(g, racer) & 0xFFu) != 0u;
}

/* GAME.BIN 0x80096668 RaceFramingBounds(min, max, flag): over the racers of the count in bits 9-12 of the mode word (re-read after each racer)
 * that framing_uses selects, the box of their world positions (words +400 / +404 / +408, signed): the first one is stored to max and then copied
 * from max to min; each later one lowers min or else raises max, per axis. v0 = how many racers were used. Cannot decline. */
uint32_t mmr_race_framing_bounds(const MmrGuest* g, uint32_t pmin, uint32_t pmax, uint32_t flag)
{
    uint32_t used = 0u, i = 0u, racer, x, y, z, a, b, c;
    if (((g->read_word(MMR_CAM_MODE_WORD) >> 9) & 0xFu) == 0u)
        return 0u;
    do {
        racer = g->read_word(MMR_RACER_TABLE + 4u * i);
        if (framing_uses(g, flag, i, racer)) {
            x = g->read_word(racer + 400u);
            y = g->read_word(racer + 404u);
            z = g->read_word(racer + 408u);
            if (used == 0u) {
                g->write_word(pmax, x);
                g->write_word(pmax + 4u, y);
                g->write_word(pmax + 8u, z);
                a = g->read_word(pmax);
                b = g->read_word(pmax + 4u);
                c = g->read_word(pmax + 8u);
                g->write_word(pmin, a);
                g->write_word(pmin + 4u, b);
                g->write_word(pmin + 8u, c);
            } else {
                if ((int32_t)x < (int32_t)g->read_word(pmin))
                    g->write_word(pmin, x);
                else if ((int32_t)g->read_word(pmax) < (int32_t)x)
                    g->write_word(pmax, x);
                if ((int32_t)y < (int32_t)g->read_word(pmin + 4u))
                    g->write_word(pmin + 4u, y);
                else if ((int32_t)g->read_word(pmax + 4u) < (int32_t)y)
                    g->write_word(pmax + 4u, y);
                if ((int32_t)z < (int32_t)g->read_word(pmin + 8u))
                    g->write_word(pmin + 8u, z);
                else if ((int32_t)g->read_word(pmax + 8u) < (int32_t)z)
                    g->write_word(pmax + 8u, z);
            }
            ++used;
        }
        ++i;
    } while ((int32_t)i < (int32_t)((g->read_word(MMR_CAM_MODE_WORD) >> 9) & 0xFu));
    return used;
}

/* The unaligned word at `a` (the lwl / lwr pair of the original reads the four bytes a .. a + 3) and its store (swl / swr). */
static uint32_t unaligned_read(const MmrGuest* g, uint32_t a)
{
    return (uint32_t)g->read_byte(a) | ((uint32_t)g->read_byte(a + 1u) << 8) | ((uint32_t)g->read_byte(a + 2u) << 16) |
           ((uint32_t)g->read_byte(a + 3u) << 24);
}

static void unaligned_write(const MmrGuest* g, uint32_t a, uint32_t v)
{
    g->write_byte(a, (uint8_t)v);
    g->write_byte(a + 1u, (uint8_t)(v >> 8));
    g->write_byte(a + 2u, (uint8_t)(v >> 16));
    g->write_byte(a + 3u, (uint8_t)(v >> 24));
}

/* GAME.BIN 0x80096858 RaceFramingScreenBounds(min, max, flag): the same walk over the projected screen positions (the s16 pair at +808 / +810 of
 * the racer): the first racer's pair is copied as an unaligned word to max, then from max to min; each later one lowers min or else raises max
 * per axis (signed halves, the new value stored as the racer's half). v0 = how many racers were used. Cannot decline. */
uint32_t mmr_race_framing_screen_bounds(const MmrGuest* g, uint32_t pmin, uint32_t pmax, uint32_t flag)
{
    uint32_t used = 0u, i = 0u, racer, v, hx, hy;
    int32_t px, py;
    if (((g->read_word(MMR_CAM_MODE_WORD) >> 9) & 0xFu) == 0u)
        return 0u;
    do {
        racer = g->read_word(MMR_RACER_TABLE + 4u * i);
        if (framing_uses(g, flag, i, racer)) {
            if (used == 0u) {
                v = unaligned_read(g, racer + 808u);
                unaligned_write(g, pmax, v);
                v = unaligned_read(g, pmax);
                unaligned_write(g, pmin, v);
            } else {
                px = (int32_t)sext16(g->read_half(pmin));
                hx = g->read_half(racer + 808u);
                if ((int32_t)sext16(hx) < px)
                    g->write_half(pmin, (uint16_t)hx);
                else if ((int32_t)sext16(g->read_half(pmax)) < (int32_t)sext16(hx))
                    g->write_half(pmax, (uint16_t)hx);
                py = (int32_t)sext16(g->read_half(pmin + 2u));
                hy = g->read_half(racer + 810u);
                if ((int32_t)sext16(hy) < py)
                    g->write_half(pmin + 2u, (uint16_t)hy);
                else if ((int32_t)sext16(g->read_half(pmax + 2u)) < (int32_t)sext16(hy))
                    g->write_half(pmax + 2u, (uint16_t)hy);
            }
            ++used;
        }
        ++i;
    } while ((int32_t)i < (int32_t)((g->read_word(MMR_CAM_MODE_WORD) >> 9) & 0xFu));
    return used;
}

/* ---- Batch 19 19a: the pad input path that runs every frame: PadsScan, PadStickDecode, PadAnalogToActions, PadMapsForRace, PadPlayerOfPort ---------
 * All EXE, none can decline: every path of the originals ends (PadsScan loops while the next two raw bytes read status 0, id 0x80 and every other
 * path moves on by at least 8 bytes of the 8 slots, so memory that is not all 00 80 pairs ends it). The order of the loads and stores is the
 * original's, because the raw buffers, the button words, the stick table and the action table all sit in the same 0x80076xxx block and a test may
 * overlap them. The dead frame of PadMapsForRace (ra, s0..s2) is not reproduced; the registers the originals leave in a0..a3 / t0..t4 are scratch for
 * their callers. PadMapsForRace calls PadMapsReset and PadMapAdd of batch 15, which are C that cannot decline. ---- */

#define MMR_PAD_RAW        0x80076498u   /* 2 ports of 34 raw bytes: {status, id, 2 button bytes, 4 stick bytes, ...} */
#define MMR_PAD_CONNECTED  0x80076540u   /* word: bit n set = pad slot n holds a digital (0x41) or analog (0x73) pad */
#define MMR_PAD_ACTIONS    0x800763C8u   /* the action table: 21 bytes per player slot */
#define MMR_PAD_RACE_WORD  0x80065A10u   /* state block word +4: bits 9-12 the player count, bits 13-16 the human racer count */

/* EXE 0x8002DB1C PadsScan: for each of the 8 slots i (offset t0 into the raw buffers, 0 at first): status = byte [raw + t0], id = byte [raw + t0 + 1]
 * when the status is 0, else 0. Id 0x41 or 0x73: not-held word [0x80076568 + 2 i] = ~held word [0x80076548 + 2 i], held word = ~(the u16 at
 * raw + t0 + 2), bit i of the connected mask set. Id 0x80 (multitap): t0 += 2 and the same slot again. Any other id: both words and their two
 * (identical) copies are cleared. Then t0 += 8, and after slot 3 t0 = 34 (the second port). The mask is stored in the word 0x80076540 at the end.
 * v0 = 0x80070000. */
uint32_t mmr_pads_scan(const MmrGuest* g)
{
    uint32_t t0 = 0u, mask = 0u, i = 0u, a0, id, v, bit;
    do {
        a0 = MMR_PAD_RAW + t0;
        id = 0u;
        if (g->read_byte(a0) == 0u)
            id = g->read_byte(a0 + 1u);
        if (id == 0x41u || id == 0x73u) {
            v = g->read_half(MMR_PAD_HELD + 2u * i);
            g->write_half(MMR_PAD_NOT_HELD + 2u * i, (uint16_t)~v);
            bit = 1u << (i & 31u);
            v = g->read_half(a0 + 2u);
            mask |= bit;
            g->write_half(MMR_PAD_HELD + 2u * i, (uint16_t)~v);
        } else if (id == 0x80u) {
            t0 += 2u;
            continue;
        } else {
            g->write_half(MMR_PAD_NOT_HELD + 2u * i, 0u);
            g->write_half(MMR_PAD_HELD + 2u * i, 0u);
            g->write_half(MMR_PAD_NOT_HELD + 2u * (i & 0xFFFFu), 0u);
            g->write_half(MMR_PAD_HELD + 2u * (i & 0xFFFFu), 0u);
        }
        t0 += 8u;
        if (i == 3u)
            t0 = 34u;
        ++i;
    } while (i < 8u);
    g->write_word(MMR_PAD_CONNECTED, mask);
    return 0x80070000u;
}

/* The stick direction bits of one axis pair: x >= 93 -> 0x20, x < -92 -> 0x80; y >= 93 -> 0x40, y < -92 -> 0x10 (signed bytes). */
static uint32_t pad_dir_x(uint32_t v)
{
    return (int32_t)v >= 93 ? 0x20u : ((int32_t)v < -92 ? 0x80u : 0u);
}
static uint32_t pad_dir_y(uint32_t v)
{
    return (int32_t)v >= 93 ? 0x40u : ((int32_t)v < -92 ? 0x10u : 0u);
}

/* EXE 0x8002D7F8 PadStickDecode(pad, raw): with p = pad & 0xFFFF and the stick bytes s = 0x80076588 + 4 p (signed): the half 0x800765B8 + 2 p =
 * dir_x(s[0]) | dir_y(s[1]) (stored), then |= dir_x(s[2]) | dir_y(s[3]) (read back, stored). Then the four raw bytes b0..b3 become s[2] = f(b0),
 * s[3] = f(b1), s[0] = f(b2), s[1] = f(b3) with f(b) = 0 when b - 81 < 95 (unsigned: b in 81..175), else b - 128 (stored as a byte). Each raw byte is
 * read just before its store. v0 = b3 - 128 (the delay slot of the last branch writes it on both paths). */
uint32_t mmr_pad_stick_decode(const MmrGuest* g, uint32_t pad, uint32_t raw)
{
    uint32_t p = pad & 0xFFFFu, s = MMR_PAD_STICKS + (p << 2), d = MMR_PAD_STICK_DIRS + (p << 1);
    static const uint8_t dest[4] = {2u, 3u, 0u, 1u};
    uint32_t a2, b = 0u, k;
    a2 = pad_dir_x(sext8(g->read_byte(s)));
    a2 |= pad_dir_y(sext8(g->read_byte(s + 1u)));
    g->write_half(d, (uint16_t)a2);
    a2 = pad_dir_x(sext8(g->read_byte(s + 2u)));
    a2 |= pad_dir_y(sext8(g->read_byte(s + 3u)));
    g->write_half(d, (uint16_t)(g->read_half(d) | a2));
    for (k = 0u; k < 4u; ++k) {
        b = g->read_byte(raw + k);
        g->write_byte(s + dest[k], (b - 81u) < 95u ? 0u : (uint8_t)(b - 128u));
    }
    return b - 128u;
}

/* EXE 0x8002DA00 PadAnalogToActions(slot, map): with p = slot & 0xFFFF, port = byte 0x80076488 + p, s = 0x80076588 + 4 port, base = 0x800763C8 +
 * 21 p. A map of 0 does nothing (v0 = 0x80070000). Else byte [[map + 56] + base] = s[0], [[map + 60] + base] = s[1]; then, when the word
 * +0x3C of the player record 0x80065A0C + 48 p is 0: [[map + 64] + base] = s[2], [[map + 68] + base] = s[3] (v0 = that last address); else s[2] and
 * s[3] first become -127 when they are -128 (stored), and [[map + 64] + base] = -s[2], [[map + 68] + base] = -s[3] (v0 = -s[3], 32 bits). */
uint32_t mmr_pad_analog_to_actions(const MmrGuest* g, uint32_t slot, uint32_t map)
{
    uint32_t p = slot & 0xFFFFu, s, base, a, v;
    s = MMR_PAD_STICKS + ((uint32_t)g->read_byte(MMR_PAD_MAP_BYTES + p) << 2);
    if (map == 0u)
        return 0x80070000u;
    base = MMR_PAD_ACTIONS + p * 21u;
    a = g->read_word(map + 56u) + p * 21u + MMR_PAD_ACTIONS;
    g->write_byte(a, g->read_byte(s));
    a = g->read_word(map + 60u) + p * 21u + MMR_PAD_ACTIONS;
    g->write_byte(a, g->read_byte(s + 1u));
    if (g->read_word(MMR_PLAYER_RECORDS + p * 48u + 60u) == 0u) {
        a = g->read_word(map + 64u) + base;
        g->write_byte(a, g->read_byte(s + 2u));
        a = g->read_word(map + 68u) + base;
        g->write_byte(a, g->read_byte(s + 3u));
        return a;
    }
    if (sext8(g->read_byte(s + 2u)) == 0xFFFFFF80u)
        g->write_byte(s + 2u, 0x81u);
    if (sext8(g->read_byte(s + 3u)) == 0xFFFFFF80u)
        g->write_byte(s + 3u, 0x81u);
    a = g->read_word(map + 64u) + base;
    v = 0u - (uint32_t)g->read_byte(s + 2u);
    g->write_byte(a, (uint8_t)v);
    a = g->read_word(map + 68u) + base;
    v = 0u - (uint32_t)g->read_byte(s + 3u);
    g->write_byte(a, (uint8_t)v);
    return v;
}

/* EXE 0x8003AC74 PadMapsForRace: PadMapsReset(0); then for each of the n = bits 13-16 of the word 0x80065A10 (read again after every
 * PadMapAdd) human racers i (record 0x80065A0C + 48 i; at least one pass is skipped when n is 0): PadMapAdd(map, port) with map = 0x800683F8 when the
 * record word +0x3C is 1, 0x80068448 when it is 2, else 0x800683A8, and port = (s8 byte +0x4A) & 0xFFFF. v0 = 0. */
uint32_t mmr_pad_maps_for_race(const MmrGuest* g)
{
    uint32_t i = 0u, rec = MMR_PLAYER_RECORDS, ctl, map, port;
    (void)mmr_pad_maps_reset(g, 0u);
    if (((g->read_word(MMR_PAD_RACE_WORD) >> 13) & 0xFu) == 0u)
        return 0u;
    do {
        ctl = g->read_word(rec + 60u);
        map = ctl == 1u ? 0x800683F8u : (ctl == 2u ? 0x80068448u : 0x800683A8u);
        port = sext8(g->read_byte(rec + 74u)) & 0xFFFFu;
        (void)mmr_pad_map_add(g, map, port);
        ++i;
        rec += 48u;
    } while ((int32_t)i < (int32_t)((g->read_word(MMR_PAD_RACE_WORD) >> 13) & 0xFu));
    return 0u;
}

/* EXE 0x8002E75C PadPlayerOfPort(port): the first index i (0 up to the count n = bits 9-12 of the word 0x80065A10 minus 1; at least index 0 is
 * looked at) with byte 0x80076488 + i == (s16) port, else -1. v0 = the index or 0xFFFFFFFF. */
uint32_t mmr_pad_player_of_port(const MmrGuest* g, uint32_t port)
{
    uint32_t want = sext16(port), i = 0u, hit = 0xFFFFFFFFu;
    int found = 0;
    for (;;) {
        if (g->read_byte(MMR_PAD_MAP_BYTES + sext16(i)) == want) {
            hit = i;
            found = 1;
        }
        ++i;
        if ((int32_t)sext16(i) < (int32_t)((g->read_word(MMR_PAD_RACE_WORD) >> 9) & 0xFu)) {
            if (found)
                break;
        } else {
            break;
        }
    }
    return sext16(hit);
}

/* ---- Batch 19 19b: effect drawing: ParticleClusterDraw, HitAreaUpdate, DustEffectDraw, RacerRingSpritesDraw -------------------------------
 * Three of them call SpriteDraw3D (C, batch 15), which marks the GTE for its own decline; the plugin keeps one saved GTE state, so a function
 * that calls it more than once (or after other work that can decline) marks once itself and hands SpriteDraw3D a copy of the logging guest
 * without the two hooks. A decline of any callee (PGXP on, FixMul 6021 in RotMatrixYXZ, an overflow in SpriteQuadBuild) undoes every store of the
 * function and the GTE words, so the original then runs from scratch. None of the four functions reads or writes a widescreen cull site
 * ([widescreen.cull] sxy_read_sites of game.toml start at 0x8001B7DC, inside PolysTransform; SpriteDraw3D ends before it), so none declines for it.
 * The register saves of the original frame (dead) are not reproduced; the words it keeps live (colour bytes, the descriptor copy, the rotation
 * matrix, the vector) are written where the original writes them, because SpriteDraw3D reads them through pointers. ---- */

static void b19b_nested_guest(const MmrGuest* lg, MmrGuest* out)
{
    *out = *lg;
    out->gte_mark = 0;
    out->gte_undo = 0;
}

/* EXE 0x8003D4BC ParticleClusterDraw(p): the main sprite of a particle, then up to six more (count = the low nibble of the word +0xEC) at the s16
 * offsets +0x100 + 6 i of the particle added to its position, each one SpriteDraw3D(descriptor copy in the frame, colour bytes in the frame,
 * layer = s8 +0xE6, no matrix). The descriptor copy is the seven words +0xC .. +0x24 of the particle; with bit 15 of the word +0xEC set, its word
 * +0 is replaced for each extra sprite by the word +0x28 + 4 * (byte +0xF0 + i). `sp` is the caller's. v0 = 0. Declines like SpriteDraw3D
 * (stores and GTE words undone). */
int mmr_particle_cluster_draw(const MmrGuest* g, uint32_t sp, uint32_t p, uint32_t* v0)
{
    const MmrGuest* lg = b15_logging_guest(g);
    MmrGuest ng;
    uint32_t f = sp - 72u, t0, t1, t2, t3, w, s0, s2, v, r;
    b19b_nested_guest(lg, &ng);
    gte_mark(g);
    lg->write_byte(f + 48u, g->read_byte(p + 188u));
    lg->write_byte(f + 49u, g->read_byte(p + 189u));
    lg->write_byte(f + 50u, g->read_byte(p + 190u));
    lg->write_byte(f + 51u, g->read_byte(p + 208u));
    if (!mmr_sprite_draw3d(&ng, f, p + 12u, f + 48u, sext8(g->read_byte(p + 230u)), 0u, &r))
        goto fail;
    t0 = g->read_word(p + 12u);
    t1 = g->read_word(p + 16u);
    t2 = g->read_word(p + 20u);
    t3 = g->read_word(p + 24u);
    lg->write_word(f + 16u, t0);
    lg->write_word(f + 20u, t1);
    lg->write_word(f + 24u, t2);
    lg->write_word(f + 28u, t3);
    t0 = g->read_word(p + 28u);
    t1 = g->read_word(p + 32u);
    t2 = g->read_word(p + 36u);
    lg->write_word(f + 32u, t0);
    lg->write_word(f + 36u, t1);
    lg->write_word(f + 40u, t2);
    w = g->read_word(p + 236u);
    if ((w & 0xFu) != 0u) {
        s0 = p;
        s2 = 0u;
        do {
            if (((w >> 15) & 1u) != 0u) {
                v = g->read_byte(p + s2 + 240u);
                lg->write_word(f + 16u, g->read_word(p + (v << 2) + 40u));
            }
            v = g->read_word(p + 16u) + sext16(g->read_half(s0 + 256u));
            lg->write_word(f + 20u, v);
            v = g->read_word(p + 20u) + sext16(g->read_half(s0 + 258u));
            lg->write_word(f + 24u, v);
            v = g->read_word(p + 24u) + sext16(g->read_half(s0 + 260u));
            lg->write_word(f + 28u, v);
            if (!mmr_sprite_draw3d(&ng, f, f + 16u, f + 48u, sext8(g->read_byte(p + 230u)), 0u, &r))
                goto fail;
            ++s2;
            w = g->read_word(p + 236u);
            s0 += 6u;
        } while ((int32_t)s2 < (int32_t)(w & 0xFu));
    }
    *v0 = 0u;
    return 1;
fail:
    gte_undo(g);
    b13_undo(g);
    return 0;
}

/* EXE 0x8003313C HitAreaUpdate(obj, run) (descriptor slot +8): the flag word w = obj +0x20. Bit 10 set, or `run` (low byte) non-zero and bit 14
 * set: ObjectEnd(obj), then bit 24 of obj +4 cleared (v0 = that word). Otherwise nothing when run is 0 (v0 = w & 0x4000); with the anchor pointer
 * a = word obj +0x4C zero nothing (v0 = w >> 11); else by bits 11-12 of w: 1 copies the words a +0 / +4 / +8 to obj +0x24 / +0x28 / +0x2C,
 * 2 the same divided by 32 (rounded towards zero), 3 copies the words a +20 / +24 / +28, 0 does nothing (v0 = 1). v0 as the original leaves it
 * (the last word loaded, or the last quotient). Each load and store keeps the original's place (the anchor may overlap the object). */
uint32_t mmr_hit_area_update(const MmrGuest* g, uint32_t obj, uint32_t run)
{
    uint32_t w = g->read_word(obj + 32u), a2 = obj + 32u, a, mode, v = 0u, k;
    if ((w & 0x400u) != 0u || ((run & 0xFFu) != 0u && (w & 0x4000u) != 0u)) {
        mmr_object_end(g, obj);
        v = g->read_word(obj + 4u) & 0xFEFFFFFFu;
        g->write_word(obj + 4u, v);
        return v;
    }
    if ((run & 0xFFu) == 0u)
        return w & 0x4000u;
    a = g->read_word(a2 + 44u);
    if (a == 0u)
        return w >> 11;
    mode = (w >> 11) & 3u;
    if (mode == 2u) {
        for (k = 0u; k < 3u; ++k) {
            v = g->read_word(a + 4u * k);
            if ((int32_t)v < 0)
                v += 31u;
            v = (uint32_t)((int32_t)v >> 5);
            g->write_word(a2 + 4u + 4u * k, v);
        }
        return v;
    }
    if (mode == 1u || mode == 3u) {
        uint32_t base = mode == 1u ? 0u : 20u;
        for (k = 0u; k < 3u; ++k) {
            v = g->read_word(a + base + 4u * k);
            g->write_word(a2 + 4u + 4u * k, v);
        }
        return v;
    }
    return 1u;
}

/* GAME.BIN 0x800A5BB4 DustEffectDraw(racer, obj): effect 2 draw: the descriptor at 0x800765D4 (word +0 = the sheet pointer word 0x800BDE60 + 28 * the
 * sprite: 198 for the racer's character byte +0x334 = 4, 197 for 7, else 7; +4 / +8 / +12 = the words obj +0x3C / +0x40 / +0x44; the half +16 = 0xFC00
 * when obj +0x10C has a bit of 0x30000 else 0x400; +18 = 0; +20 = half obj +0xA2 + 1024; bytes +22 / +23 = 0; the word +24 = 20 with FeatureOn(10), else 40),
 * the colour bytes obj +0x50 / +0x51 / +0x52 / +0x64 in the frame, then SpriteDraw3D(descriptor, colour, s8 obj +0x100, no matrix). `sp` is the caller's.
 * v0 = SpriteDraw3D's, or the byte obj +0x64 when it built nothing. Declines like FeatureOn (a jump table target it does not have) and SpriteDraw3D
 * (stores undone). */
int mmr_dust_effect_draw(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t obj, uint32_t* v0)
{
    const MmrGuest* lg = b15_logging_guest(g);
    uint32_t f = sp - 40u, d = 0x800765D4u, ch = g->read_byte(racer + 820u), idx, fo, v, r;
    idx = ch == 4u ? 198u : (ch == 7u ? 197u : 7u);
    lg->write_word(d, g->read_word(0x800BDE60u) + idx * 28u);
    if (!mmr_feature_on(g, 10u, &fo)) {
        b13_undo(g);
        return 0;
    }
    lg->write_word(d + 24u, (fo & 0xFFu) == 0u ? 40u : 20u);
    lg->write_word(d + 4u, g->read_word(obj + 60u));
    lg->write_word(d + 8u, g->read_word(obj + 64u));
    lg->write_word(d + 12u, g->read_word(obj + 68u));
    lg->write_half(d + 16u, (g->read_word(obj + 268u) & 0x30000u) != 0u ? 0xFC00u : 0x400u);
    lg->write_half(d + 18u, 0u);
    v = g->read_half(obj + 162u);
    lg->write_byte(d + 22u, 0u);
    lg->write_byte(d + 23u, 0u);
    lg->write_half(d + 20u, (uint16_t)(v + 1024u));
    lg->write_byte(f + 16u, g->read_byte(obj + 80u));
    lg->write_byte(f + 17u, g->read_byte(obj + 81u));
    lg->write_byte(f + 18u, g->read_byte(obj + 82u));
    v = g->read_byte(obj + 100u);
    lg->write_byte(f + 19u, (uint8_t)v);
    r = (uint32_t)mmr_sprite_draw3d(lg, f, d, f + 16u, sext8(g->read_byte(obj + 256u)), 0u, &v);
    if (r == 0u) {
        b13_undo(g);                                /* SpriteDraw3D undid the GTE and what it logged; a decline before its log started leaves our stores */
        return 0;
    }
    *v0 = v;
    return 1;
}

/* EXE 0x800382F4 RacerRingSpritesDraw(racer): the character with byte +0x334 = 5 only, when bit 2 of +0x31C and bit 0 of +0x324 are set: finds the
 * model part whose 8-byte record (the list at [[model +0xC] + 4], model = word +0x2E4, count = bits 26-31 of its word +0x38) has the byte +6 equal
 * to 1, takes the part node at that position of the list [[model + 4] + 8] (links at +12), and with bit 1 of its half +0x50 clear builds
 * the Y rotation of the half +0x13E (RotMatrixYXZ into the frame), copies the node translation (+0x44 / +0x48 / +0x4C), scales the node vector
 * (halves +0x32 / +0x38 / +0x3E) by 28 / 4096 in place (VecScale) and draws the 12 sparks of the pool 0x80078574 (20 bytes each: the s16 offsets
 * +0 / +2 / +4 added to the vector, the half +6, the colour bytes at +8, the word +12) as billboards with SpriteDraw3D(frame descriptor with the
 * sprite word of the character table 0x80076664 + 616 * 5 + 0x234, the colour at the spark, layer word +0x3B8 + (-4 when state 4 of the slot at
 * 0x80068A70), the rotation matrix). The original first calls FixDiv for a result it overwrites at once (no side effect: not reproduced). `sp` is the
 * caller's. v0 = the value the original leaves (5, 0, 2, the last loaded word, 0). Declines like RotMatrixYXZ (FixMul 6021) and SpriteDraw3D
 * (stores and GTE undone). */
int mmr_racer_ring_sprites_draw(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t* v0)
{
    const MmrGuest* lg = b15_logging_guest(g);
    MmrGuest ng;
    uint32_t f = sp - 128u, s5 = 0u, w, m, n, a0, a1, v1, a2, s0, s4, i, s1, tab, r;
    if (mmr_state_get(g, 0x80068A70u, 0u) == 4u)
        s5 = 0xFFFFFFFCu;
    if (g->read_byte(racer + 820u) != 5u) {
        *v0 = 5u;
        return 1;
    }
    if (((g->read_word(racer + 796u) >> 2) & 1u) == 0u) {
        *v0 = 0u;
        return 1;
    }
    if ((g->read_word(racer + 804u) & 1u) == 0u) {
        *v0 = 0u;
        return 1;
    }
    a2 = 0xFFFFFFFFu;
    m = g->read_word(racer + 740u);
    n = g->read_word(m + 56u) >> 26;
    if (n != 0u) {
        a0 = g->read_word(g->read_word(m + 12u) + 4u);
        v1 = 0u;
        do {
            if (g->read_byte(a0 + 6u) == 1u) {
                a2 = v1;
                break;
            }
            ++v1;
            a0 += 8u;
        } while ((int32_t)v1 < (int32_t)n);
    }
    s0 = 0u;
    if (a2 != 0xFFFFFFFFu) {
        m = g->read_word(racer + 740u);
        n = g->read_word(m + 56u) >> 26;
        a0 = g->read_word(g->read_word(m + 4u) + 8u);
        v1 = n - 1u;
        s0 = a0;
        if (v1 != a2) {
            for (;;) {
                a0 = g->read_word(a0 + 12u);
                --v1;
                if ((int32_t)v1 < 0) {
                    s0 = 0u;
                    break;
                }
                s0 = a0;
                if (v1 == a2)
                    break;
            }
        }
    }
    w = g->read_half(s0 + 80u) & 2u;
    if (w != 0u) {
        *v0 = w;
        return 1;
    }
    gte_mark(g);
    b19b_nested_guest(lg, &ng);
    if (!mmr_rot_matrix_yxz(lg, f + 64u, 0u, 0u, sext16(g->read_half(racer + 318u)), &r))
        goto fail;
    lg->write_word(f + 84u, g->read_word(s0 + 68u));
    lg->write_word(f + 88u, g->read_word(s0 + 72u));
    a1 = g->read_word(s0 + 76u);
    lg->write_word(f + 92u, a1);
    if (s0 == 0u) {
        *v0 = a1;
        return 1;
    }
    lg->write_word(f + 48u, sext16(g->read_half(s0 + 50u)));
    lg->write_word(f + 52u, sext16(g->read_half(s0 + 56u)));
    lg->write_word(f + 56u, sext16(g->read_half(s0 + 62u)));
    mmr_vec_scale(lg, f + 48u, f + 48u, 28u);
    tab = 0x80076664u + g->read_byte(racer + 820u) * 616u;
    s4 = g->read_word(tab + 564u);
    for (i = 0u; i < 12u; ++i) {
        s1 = 0x80078574u + 20u * i;
        lg->write_word(f + 20u, g->read_word(f + 48u) + sext16(g->read_half(s1)));
        lg->write_word(f + 24u, g->read_word(f + 52u) + sext16(g->read_half(s1 + 2u)));
        v1 = sext16(g->read_half(s1 + 4u));
        w = g->read_word(f + 56u);
        lg->write_word(f + 16u, s4);
        lg->write_half(f + 32u, 0u);
        lg->write_word(f + 28u, w + v1);
        v1 = g->read_half(s1 + 6u);
        lg->write_half(f + 36u, 0u);
        lg->write_byte(f + 38u, 1u);
        lg->write_half(f + 34u, (uint16_t)v1);
        w = g->read_word(s1 + 12u);
        lg->write_byte(f + 39u, 0u);
        lg->write_word(f + 40u, w);
        if (!mmr_sprite_draw3d(&ng, f, f + 16u, s1 + 8u, g->read_word(racer + 952u) + s5, f + 64u, &r))
            goto fail;
    }
    *v0 = 0u;
    return 1;
fail:
    gte_undo(g);
    b13_undo(g);
    return 0;
}

/* ---- Batch 19 19c: the emitter kind presets: EmitterKind0, 1, 2, 3, 4, 7, 9, 10, 11 and 12 Preset ----------------------------------------------
 * EmitterStart (descriptor slot 0 of the object type 0x80068190) calls the preset of the emitter kind through the word table 0x800680B8[kind]
 * with a0 = the emitter record (object +0x20); each preset only fills fields of the record with constants, sets bits in the flag word +0 (not
 * kinds 10 and 12) and rewrites the low byte of the word +0x4C (the upper half of that word is the half +0x4E, the minimum move). One table drives
 * the ten. The presets call nothing and cannot decline. The caller reads no register after them, but they are reached through a function
 * pointer, so the registers the original leaves (v0, v1 and, for the kinds that use it, a1) are returned too and the plugin writes them. ---- */

enum { EP_MOVE = 1u, EP_VX = 2u, EP_VY = 4u, EP_VZ = 8u, EP_SX = 16u, EP_SY = 32u, EP_SZ = 64u, EP_INTERVAL = 128u };

typedef struct {
    uint32_t kind;
    uint32_t has;                /* which of the fields below the preset stores */
    int16_t move;                /* half +0x4E: minimum move */
    int32_t interval;            /* word +0x24 */
    int16_t vx, vy, vz;          /* halves +0x2C, +0x2E, +0x30 */
    int16_t sx, sy, sz;          /* halves +0x32, +0x34, +0x36: spread */
    uint32_t flags;              /* bits set in the word +0 (0: the word is not touched) */
    uint32_t count_set;          /* the low byte of the word +0x4C becomes (byte & ~0xF | this) & ~0xF0 ... */
    uint32_t count_extra;        /* ... then this is or-ed in (kind 11 only) */
} MmrEmitterPreset;

static const MmrEmitterPreset k_emitter_presets[] = {
    {0u, EP_MOVE | EP_INTERVAL | EP_VZ | EP_SX | EP_SY | EP_SZ, 204, 20, 0, 0, -163, 32, 32, 32, 0x200000u, 0x1u, 0u},
    {1u, EP_MOVE | EP_INTERVAL | EP_VZ | EP_SX | EP_SY | EP_SZ, 40, 150, 0, 0, -32, 20, 20, 20, 0x200000u, 0x1u, 0u},
    {2u, EP_MOVE | EP_INTERVAL | EP_SX | EP_SY | EP_SZ, 20, 50, 0, 0, 0, 20, 20, 20, 0x200000u, 0x1u, 0u},
    {3u, EP_MOVE | EP_INTERVAL | EP_SX | EP_SY | EP_SZ, 61, 50, 0, 0, 0, 143, 143, 143, 0x200000u, 0x1u, 0u},
    {4u, EP_MOVE | EP_INTERVAL | EP_VZ, 204, 20, 0, 0, -122, 0, 0, 0, 0x100000u, 0x1u, 0u},
    {7u, EP_INTERVAL | EP_SX | EP_SY | EP_SZ | EP_VZ, 0, 50, 0, 0, -143, 81, 81, 40, 0x8000000u, 0x6u, 0u},
    {9u, EP_INTERVAL | EP_SX | EP_SY | EP_SZ, 0, 50, 0, 0, 0, 81, 81, 40, 0x8000000u, 0x3u, 0u},
    {10u, EP_INTERVAL | EP_VZ | EP_SX | EP_SY | EP_SZ, 0, 150, 0, 0, -286, 81, 81, 40, 0u, 0x3u, 0u},
    {11u, EP_INTERVAL | EP_VZ | EP_SX | EP_SY | EP_SZ, 0, 50, 0, 0, -614, 286, 286, 40, 0x8000000u, 0x3u, 0x20u},
    {12u, EP_VZ | EP_SZ | EP_VX | EP_VY | EP_SX | EP_SY, 0, 0, 0, 0, 409, 0, 0, 122, 0u, 0x1u, 0u},
    {17u, EP_MOVE | EP_INTERVAL | EP_VZ, 40, 10, 0, 0, -122, 0, 0, 0, 0x100000u, 0x3u, 0u},   /* batch 23 23c: EmitterKind17Preset, EXE 0x80032334 */
    {23u, EP_INTERVAL | EP_SX | EP_SY | EP_SZ, 0, 50, 0, 0, 0, 81, 81, 81, 0u, 0x6u, 0u}       /* batch 27 27b: EmitterKind23Preset, EXE 0x80032430 (no flag word: v0 = the count word, v1 = 0xFFFFFF0F) */
};

/* EXE 0x80031F6C .. 0x8003276C EmitterKind<n>Preset(rec), n in 0 1 2 3 4 7 9 10 11 12: the stores of the table row, then the flag word |= flags
 * (when the row has flags), the word +0x4C = ((w & ~0xF) | count_set) & ~0xF0 | count_extra. Returns 0 for a kind that has no row here (the
 * plugin never asks), else 1 with v0 / v1 / a1 as the original leaves them: rows with flags (all but 10 and 12): v0 = 0xFFFFFF0F, v1 = the new
 * count word, a1 = flags (kind 11: v0 = the count word, v1 = the new flag word, a1 = flags); kinds 10 and 12 (no flags): v0 = the count word,
 * v1 = 0xFFFFFF0F, a1 untouched. */
int mmr_emitter_preset(const MmrGuest* g, uint32_t kind, uint32_t rec, uint32_t* v0, uint32_t* v1, uint32_t* a1)
{
    const MmrEmitterPreset* p = 0;
    uint32_t i, w, cnt, fl = 0u;
    for (i = 0u; i < sizeof k_emitter_presets / sizeof k_emitter_presets[0]; ++i)
        if (k_emitter_presets[i].kind == kind)
            p = &k_emitter_presets[i];
    if (!p)
        return 0;
    if (p->has & EP_MOVE)
        g->write_half(rec + 78u, (uint16_t)p->move);
    if (p->has & EP_INTERVAL)
        g->write_word(rec + 36u, (uint32_t)p->interval);
    if (p->has & EP_VX)
        g->write_half(rec + 44u, (uint16_t)p->vx);
    if (p->has & EP_VY)
        g->write_half(rec + 46u, (uint16_t)p->vy);
    if (p->has & EP_VZ)
        g->write_half(rec + 48u, (uint16_t)p->vz);
    if (p->has & EP_SX)
        g->write_half(rec + 50u, (uint16_t)p->sx);
    if (p->has & EP_SY)
        g->write_half(rec + 52u, (uint16_t)p->sy);
    if (p->has & EP_SZ)
        g->write_half(rec + 54u, (uint16_t)p->sz);
    w = g->read_word(rec + 76u);
    cnt = (((w & 0xFFFFFFF0u) | p->count_set) & 0xFFFFFF0Fu) | p->count_extra;
    if (p->flags != 0u) {
        fl = g->read_word(rec) | p->flags;
        g->write_word(rec, fl);
    }
    g->write_word(rec + 76u, cnt);
    if (p->flags == 0u) {
        *v0 = cnt;
        *v1 = 0xFFFFFF0Fu;
    } else if (p->count_extra != 0u) {
        *v0 = cnt;
        *v1 = fl;
        *a1 = p->flags;
    } else {
        *v0 = 0xFFFFFF0Fu;
        *v1 = cnt;
        *a1 = p->flags;
    }
    return 1;
}

/* ---- Batch 20 20a: the remaining emitter kind presets: EmitterKind8, 15, 16, 18, 19, 20, 22, 24 and 26 Preset ----------------------------------
 * Same caller and record as batch 19 19c (EmitterStart through the word table 0x800680B8[kind], a0 = the emitter record). These nine differ from the
 * ten of 19c: they also store the word +0x54 (particle life) and the half +0x50 for some kinds, they CLEAR bits of the flag word +0 (kinds 15, 16,
 * 18-20, 22, 24, 26; kind 8 sets one) and leave other registers (a2 as well), so they have their own table and function. Kind 8 branches on the count
 * word and has its own function. None calls anything or can decline. ---- */

enum { EQ_LIFE = 1u, EQ_INTERVAL = 2u, EQ_VY = 4u, EQ_VZ = 8u, EQ_SX = 16u, EQ_SY = 32u, EQ_SZ = 64u, EQ_MOVE = 128u, EQ_H80 = 256u };
enum { EQR_CLEAR_2 = 0, EQR_COUNT = 1, EQR_CLEAR_1 = 2, EQR_FLAGS = 3 };   /* which registers the original leaves, see below */

typedef struct {
    uint32_t kind;
    uint32_t has;
    int32_t life;                /* word +0x54 */
    int32_t interval;            /* word +0x24 */
    int16_t vy, vz;              /* halves +0x2E, +0x30 (vx, half +0x2C, is always 0) */
    int16_t sx, sy, sz;          /* halves +0x32, +0x34, +0x36 */
    int16_t move;                /* half +0x4E */
    int16_t h80;                 /* half +0x50 */
    uint32_t count_set;          /* low nibble of the count word +0x4C (its high nibble is cleared) */
    uint32_t flag_and;           /* the flag word +0 is and-ed with this (0xFFFFFFFF: not touched) */
    uint32_t flag_or;            /* ... then or-ed with this (kind 26 only, in a second store) */
    int mode;
} MmrEmitterPresetB;

static const MmrEmitterPresetB k_emitter_presets_b[] = {
    {15u, EQ_LIFE | EQ_INTERVAL | EQ_VZ | EQ_SX | EQ_SY | EQ_SZ, 1500, 20, 0, -5529, 614, 614, 1228, 0, 0, 0x2u, 0xFFD7FFFFu, 0u, EQR_CLEAR_2},
    {16u, EQ_LIFE | EQ_INTERVAL | EQ_VZ | EQ_SX | EQ_SY | EQ_SZ | EQ_H80, 240, 20, 0, -491, 409, 409, 204, 0, 102, 0x2u, 0xFFD7FFFFu, 0u, EQR_CLEAR_2},
    {18u, EQ_LIFE | EQ_INTERVAL | EQ_VZ | EQ_SX | EQ_SY | EQ_SZ, 1000, 20, 0, 1638, 81, 81, 1638, 0, 0, 0x1u, 0xFFFFFFFFu, 0u, EQR_COUNT},
    {19u, EQ_INTERVAL | EQ_VZ | EQ_SX | EQ_SY | EQ_SZ | EQ_MOVE, 0, 100, 0, -2048, 40, 40, 409, 40, 0, 0x2u, 0xFFEFFFFFu, 0u, EQR_CLEAR_1},
    {20u, EQ_LIFE | EQ_INTERVAL | EQ_VZ | EQ_SX | EQ_SY | EQ_SZ, 1000, 30, 0, -1638, 1024, 1024, 409, 0, 0, 0x1u, 0xFFFFFFFFu, 0u, EQR_COUNT},
    {22u, EQ_LIFE | EQ_INTERVAL | EQ_VZ | EQ_SX | EQ_SY | EQ_SZ | EQ_H80, 1000, 100, 0, -204, 204, 204, 204, 0, 1638, 0x1u, 0xFFD7FFFFu, 0u, EQR_CLEAR_2},
    {24u, EQ_INTERVAL | EQ_VZ | EQ_SX | EQ_SY | EQ_SZ | EQ_MOVE, 0, 300, 0, -409, 327, 327, 40, 40, 0, 0x1u, 0xFFEFFFFFu, 0u, EQR_CLEAR_1},
    {26u, EQ_LIFE | EQ_INTERVAL | EQ_VZ | EQ_SX | EQ_SY | EQ_SZ, 500, 20, 0, -2457, 20, 20, 204, 0, 0, 0x6u, 0xFFD7FFFFu, 0x8000000u, EQR_FLAGS}
};

/* EXE 0x80032100 .. 0x800327AC EmitterKind<n>Preset(rec), n in 15 16 18 19 20 22 24 26: the table row's stores (vx = 0 and vy = 0 always, vy = the row's
 * only when it says so: in these kinds it is 0), the flag word &= flag_and (then |= flag_or in a second store, kind 26), the count word +0x4C =
 * ((w & ~0xF) | count_set) & ~0xF0. The half +0x4E (kinds 19, 24) is the upper half of the count word, stored first and read back. Returns 0 for a kind
 * not in the table, else 1 | 2 (a1 written) | 4 (a2 written) with the registers the original leaves, reached through a function pointer:
 *   EQR_CLEAR_2 (15 16 22): v0 = 0xFFFFFF0F, v1 = the new count word, a1 = 0xFFDFFFFF, a2 = 0xFFF7FFFF;
 *   EQR_COUNT (18 20): v0 = the new count word, v1 = 0xFFFFFF0F, a1 and a2 untouched;
 *   EQR_CLEAR_1 (19 24): v0 = the new count word, v1 = 0xFFFFFF0F, a1 = 0xFFEFFFFF;
 *   EQR_FLAGS (26): v0 = the new flag word, v1 = 0x08000000, a1 = 0xFFDFFFFF, a2 = 0xFFF7FFFF. */
int mmr_emitter_preset_b(const MmrGuest* g, uint32_t kind, uint32_t rec, uint32_t* v0, uint32_t* v1, uint32_t* a1, uint32_t* a2)
{
    const MmrEmitterPresetB* p = 0;
    uint32_t i, cnt, fl, w;
    int ret = 1;
    for (i = 0u; i < sizeof k_emitter_presets_b / sizeof k_emitter_presets_b[0]; ++i)
        if (k_emitter_presets_b[i].kind == kind)
            p = &k_emitter_presets_b[i];
    if (!p)
        return 0;
    if (p->has & EQ_LIFE)
        g->write_word(rec + 84u, (uint32_t)p->life);
    if (p->has & EQ_INTERVAL)
        g->write_word(rec + 36u, (uint32_t)p->interval);
    g->write_half(rec + 44u, 0u);
    g->write_half(rec + 46u, (uint16_t)p->vy);
    if (p->has & EQ_VZ)
        g->write_half(rec + 48u, (uint16_t)p->vz);
    if (p->has & EQ_SX)
        g->write_half(rec + 50u, (uint16_t)p->sx);
    if (p->has & EQ_SY)
        g->write_half(rec + 52u, (uint16_t)p->sy);
    if (p->has & EQ_SZ)
        g->write_half(rec + 54u, (uint16_t)p->sz);
    if (p->has & EQ_MOVE)
        g->write_half(rec + 78u, (uint16_t)p->move);
    if (p->has & EQ_H80)
        g->write_half(rec + 80u, (uint16_t)p->h80);
    w = g->read_word(rec + 76u);
    cnt = (((w & 0xFFFFFFF0u) | p->count_set) & 0xFFFFFF0Fu);
    fl = 0u;
    if (p->flag_and != 0xFFFFFFFFu) {
        fl = g->read_word(rec) & p->flag_and;
        g->write_word(rec, fl);
    }
    if (p->flag_or != 0u) {
        fl = g->read_word(rec) | p->flag_or;
        g->write_word(rec, fl);
    }
    g->write_word(rec + 76u, cnt);
    switch (p->mode) {
    case EQR_CLEAR_2:
        *v0 = 0xFFFFFF0Fu;
        *v1 = cnt;
        *a1 = 0xFFDFFFFFu;
        *a2 = 0xFFF7FFFFu;
        ret |= 6;
        break;
    case EQR_COUNT:
        *v0 = cnt;
        *v1 = 0xFFFFFF0Fu;
        break;
    case EQR_CLEAR_1:
        *v0 = cnt;
        *v1 = 0xFFFFFF0Fu;
        *a1 = 0xFFEFFFFFu;
        ret |= 2;
        break;
    default:
        *v0 = fl;
        *v1 = 0x08000000u;
        *a1 = 0xFFDFFFFFu;
        *a2 = 0xFFF7FFFFu;
        ret |= 6;
        break;
    }
    return ret;
}

/* EXE 0x80032244 EmitterKind8Preset(rec): interval = 50, the flag word |= 0x08000000, then on the count word w = word +0x4C: when (w & 0xF00) == 0x200
 * vy = 491, vz = -61, spread x = 122, spread y = 204; else vy = 163, vz = -20, spread y = 122 (spread x is NOT stored); both: vx = 0, spread z = 20 and the count
 * word = ((w & ~0xF) | 3) & ~0xF0 | 0x10. Registers left: v0 = 20, v1 = 0xFFFFFF0F, a1 = the old count word; returned in *a1. Returns the path (1 = the
 * 0x200 one, 2 = the other). */
int mmr_emitter_kind8_preset(const MmrGuest* g, uint32_t rec, uint32_t* v0, uint32_t* v1, uint32_t* a1)
{
    uint32_t w, cnt;
    int path;
    g->write_word(rec + 36u, 50u);
    g->write_word(rec, g->read_word(rec) | 0x08000000u);
    w = g->read_word(rec + 76u);
    cnt = (((w & 0xFFFFFFF0u) | 3u) & 0xFFFFFF0Fu) | 0x10u;
    g->write_word(rec + 76u, cnt);
    if ((w & 0x0F00u) == 0x0200u) {
        path = 1;
        g->write_half(rec + 46u, 491u);
        g->write_half(rec + 48u, (uint16_t)-61);
        g->write_half(rec + 50u, 122u);
        g->write_half(rec + 52u, 204u);
    } else {
        path = 2;
        g->write_half(rec + 46u, 163u);
        g->write_half(rec + 48u, (uint16_t)-20);
        g->write_half(rec + 52u, 122u);
    }
    g->write_half(rec + 44u, 0u);
    g->write_half(rec + 54u, 20u);
    *v0 = 20u;
    *v1 = 0xFFFFFF0Fu;
    *a1 = w;
    return path;
}

/* ---- Batch 20 20b: race and physics: RacerAiSpeedZone (GAME.BIN), RacingNodeAt, AiLevelFromCircuit, BspNodeEdge, AnimInit (EXE) ----------------
 * Same conventions as batches 13 to 20a: an int function returns 0 = declined (nothing written, GTE words as they were) or non-zero = done; the
 * registers the original leaves and a caller may read (v0, v1, a0, a1) are returned through pointers. ---- */

/* EXE 0x80024F80 AnimInit(inst): animation 0, track 0, frame 0, 25 fps. Halves +0x4A and +0x4E and words +0x3C, +0x40, +0x44 are cleared, the flag word
 * +0x38 becomes (w & 0xFE03FFFF | 25 << 18) & 0xFDFFFFFF (the fps field, and bit 25 cleared). The model is [inst + 8]; its word +0x20C is the track count.
 * With no tracks the halves +0x48, +0x50 and +0x52 are cleared and bit 1 of the flag half +0x38 is cleared. With tracks bit 1 is SET and the current track
 * 0 is looked up: the half +0x48 = the u16 at [[model] + 4 * word +0x3C] (the track's first frame key), the half +0x50 = the signed byte at +2 of that entry,
 * the half +0x52 = the signed byte +10 of the 12-byte record [model + 4] + 12 * (half +0x48 + half +0x4A). Every read follows the stores before it (the words
 * of the model may overlap the instance). Registers left: no tracks: v0 = the new flag half, v1 = the model, a0 = 0xFDFFFFFF; with tracks: v0 = the signed
 * byte stored at +0x52, v1 = [model + 4], a0 = the model; a1 = inst. Cannot decline. */
void mmr_anim_init(const MmrGuest* g, uint32_t inst, uint32_t* v0, uint32_t* v1, uint32_t* a0)
{
    uint32_t w = g->read_word(inst + 56u), model, tracks, h, d, key, tab, sum;
    g->write_half(inst + 74u, 0u);
    g->write_half(inst + 78u, 0u);
    g->write_word(inst + 60u, 0u);
    g->write_word(inst + 64u, 0u);
    g->write_word(inst + 68u, 0u);
    w = ((w & 0xFE03FFFFu) | 0x00640000u) & 0xFDFFFFFFu;
    g->write_word(inst + 56u, w);
    model = g->read_word(inst + 8u);
    tracks = g->read_word(model + 524u);
    if (tracks == 0u) {
        h = g->read_half(inst + 56u);
        g->write_half(inst + 72u, 0u);
        g->write_half(inst + 80u, 0u);
        g->write_half(inst + 82u, 0u);
        *v0 = h & 0xFFFDu;
        *v1 = model;
        *a0 = 0xFDFFFFFFu;
        g->write_half(inst + 56u, (uint16_t)*v0);
        return;
    }
    h = g->read_half(inst + 56u);
    d = g->read_half(inst + 74u);
    g->write_half(inst + 56u, (uint16_t)(h | 2u));
    key = g->read_word(g->read_word(inst + 8u)) + (g->read_word(inst + 60u) << 2);
    g->write_half(inst + 72u, (uint16_t)g->read_half(key));
    key = g->read_word(g->read_word(inst + 8u)) + (g->read_word(inst + 60u) << 2);
    sum = (uint32_t)g->read_half(inst + 72u) + d;
    g->write_half(inst + 80u, (uint16_t)(uint32_t)(int32_t)(int8_t)g->read_byte(key + 2u));
    *a0 = g->read_word(inst + 8u);
    tab = g->read_word(*a0 + 4u) + sum * 12u;
    *v0 = (uint32_t)(int32_t)(int8_t)g->read_byte(tab + 10u);
    *v1 = g->read_word(*a0 + 4u);
    g->write_half(inst + 82u, (uint16_t)*v0);
}

/* EXE 0x8002E990 AiLevelFromCircuit(): the byte +0x50 of the 48-byte player records of the state block 0x80065A0C, for the players from the first AI
 * index (bits 13-16 of the word +4) up to, not including, the player count (bits 9-12): 4 for a circuit (bits 0-5 of the word +4) of 28 to 31, 3 for 20 to
 * 27, 2 for 12 to 19, 1 for 4 to 11, else 0 (also for 32 and more). Registers left: a1 = the state block; the early exit (no AI player): a0 = the first
 * index, v0 = the count, v1 = 0; else a0 = the count, v0 = 0, v1 = the count. Cannot decline. */
void mmr_ai_level_from_circuit(const MmrGuest* g, uint32_t* v0, uint32_t* v1, uint32_t* a0, uint32_t* a1)
{
    uint32_t w = g->read_word(MMR_STATE_BASE + 4u), i = (w >> 13) & 0xFu, n = (w >> 9) & 0xFu, c = w & 0x3Fu, lv;
    *a1 = MMR_STATE_BASE;
    if (!((int32_t)i < (int32_t)n)) {
        *a0 = i;
        *v0 = n;
        *v1 = 0u;
        return;
    }
    lv = c >= 32u ? 0u : c >= 28u ? 4u : c >= 20u ? 3u : c >= 12u ? 2u : c >= 4u ? 1u : 0u;
    do {
        /* the original re-reads the word each pass; the byte stores (+0x50 + 48 i, i >= 0) cannot reach +4 */
        g->write_byte(MMR_STATE_BASE + (uint32_t)((int32_t)(int16_t)i * 48) + 80u, (uint8_t)lv);
        ++i;
    } while ((int32_t)(int16_t)i < (int32_t)n);
    *a0 = i;
    *v0 = 0u;
    *v1 = n;
}

/* EXE 0x80029504 RacingNodeAt(out, point): FloorFind(point, sp + 16, 0, sp + 32) in the function's own frame (`sp` is the caller's); no cell: v0 = 0 and
 * nothing is written; else v0 = the racing-line node 20 * (byte +2 of the cell) from the table pointer [0x80065350] (no range check) and, when `out`
 * is not null, the word at out = 1 when bit 1 of the cell's byte +0 is set (read after the word is cleared: out may be the cell itself), else 0.
 * Declines where FloorFind does (PGXP, the break, a list of more than 400 blocks). */
int mmr_racing_node_at(const MmrGuest* g, uint32_t sp, uint32_t out, uint32_t point, uint32_t* v0)
{
    uint32_t fsp = sp - 48u, cell, node;
    if (!mmr_floor_find(g, fsp, point, fsp + 16u, 0u, fsp + 32u, &cell))
        return 0;
    if (cell == 0u) {
        *v0 = 0u;
        return 1;
    }
    node = g->read_word(0x80065350u) + (uint32_t)g->read_byte(cell + 2u) * 20u;
    if (out != 0u) {
        g->write_word(out, 0u);
        if (g->read_byte(cell) & 2u)
            g->write_word(out, 1u);
    }
    *v0 = node;
    return 1;
}

/* EXE 0x8001ADE0 BspNodeEdge(a, b, base, node): the edge of a BSP node's polygon. The word at `node`: the low half is the index of the vertex words
 * (base + 4 * index), the bits 16-17 and 22 select a row of the 8-byte offset table 0x8001ADA0 (2 words: where the edge's two end points are, relative to
 * the vertex words); each end point is two words, the x half and the y half of the first and the z half of the second, written as three signed words to a
 * and b. All reads come before the stores (a and b may overlap the vertices). Declines (nothing written) where one of the three `add`s of the original
 * would overflow (base + 4 * index, then that plus each of the two table offsets). No register is read after the call (checked at the call site). */
int mmr_bsp_node_edge(const MmrGuest* g, uint32_t a, uint32_t b, uint32_t base, uint32_t node)
{
    uint32_t w = g->read_word(node), hi = w >> 16, idx = (w & 0xFFFFu) << 2, v, row, o0, o1, p, q, t0, t1, t2, t3;
    if (add_overflows(base, idx))
        return 0;
    v = base + idx;
    row = 0x8001ADA0u + ((((hi & 0x40u) >> 4) | (hi & 3u)) << 3);
    o0 = g->read_word(row);
    o1 = g->read_word(row + 4u);
    if (add_overflows(v, o0) || add_overflows(v, o1))
        return 0;
    p = v + o0;
    q = v + o1;
    t0 = g->read_word(p);
    t1 = g->read_word(p + 4u);
    t2 = g->read_word(q);
    t3 = g->read_word(q + 4u);
    g->write_word(a, (uint32_t)(int32_t)(int16_t)t0);
    g->write_word(a + 4u, (uint32_t)((int32_t)t0 >> 16));
    g->write_word(a + 8u, (uint32_t)(int32_t)(int16_t)t1);
    g->write_word(b, (uint32_t)(int32_t)(int16_t)t2);
    g->write_word(b + 4u, (uint32_t)((int32_t)t2 >> 16));
    g->write_word(b + 8u, (uint32_t)(int32_t)(int16_t)t3);
    return 1;
}

/* GAME.BIN 0x80093688 RacerAiSpeedZone(racer): AI racers only (bit 0 of the word +0x31C). Sets the next move mode through RacerSetMoveMode: with the
 * mode byte +0x368 = 6 nothing; with the state slot (half +0x336) of the context 0x800BE434 current or pending 21 or 22 (StateGet, StatePending, in that
 * order) mode 1; else by the floor cell byte (half +0x382) through the jump table 0x80085368: 17 -> 8, 18 -> 3, 19 -> 4, 20 -> 5, anything else 1. Then, with
 * that byte in 18..20, bit 10 of the word +0x320 forces mode 1; outside 18..20 the bit is cleared. Returns 0 = declined (a jump table target that is not one of
 * the five handlers; nothing written), else 1 (*v0 set) | 2 (*v1 set too; with only 1 v1 is as the caller had it). The registers the callees leave besides
 * v0 and v1 are not reproduced (no reader: checked at the call site). */
int mmr_racer_ai_speed_zone(const MmrGuest* g, uint32_t racer, uint32_t* v0, uint32_t* v1)
{
    const uint32_t ctx = 0x800BE434u;
    uint32_t slot, mode, h, entry, e, t = 0u;
    int hit;
    if (!(g->read_word(racer + 0x31Cu) & 1u)) {
        *v0 = 6u;
        return 1;
    }
    if (g->read_byte(racer + 0x368u) == 6u) {
        *v0 = 0x800C0000u;
        *v1 = 6u;
        return 3;
    }
    slot = g->read_half(racer + 0x336u);
    entry = g->read_word(ctx + 4u) + slot * 12u;
    e = g->read_word(entry);
    /* the four tests in the original's order; v1 is what the last callee left: the entry address after StateGet, the entry word after StatePending */
    hit = 1;
    if (mmr_state_get(g, ctx, slot) == 21u)
        t = entry;
    else if (mmr_state_pending(g, ctx, slot) == 21u)
        t = e;
    else if (mmr_state_get(g, ctx, slot) == 22u)
        t = entry;
    else if (mmr_state_pending(g, ctx, slot) == 22u)
        t = e;
    else
        hit = 0;
    if (hit) {
        *v0 = mmr_racer_set_move_mode(g, racer, 1u);
        *v1 = t;
        return 3;
    }
    h = g->read_half(racer + 0x382u);
    mode = 1u;
    if (h < 21u) {
        t = g->read_word(0x80085368u + (h << 2));
        if (t == 0x80093750u)
            mode = 8u;
        else if (t == 0x8009375Cu)
            mode = 3u;
        else if (t == 0x80093768u)
            mode = 4u;
        else if (t == 0x80093774u)
            mode = 5u;
        else if (t != 0x80093780u)
            return 0;
    }
    *v0 = mmr_racer_set_move_mode(g, racer, mode);
    h = g->read_half(racer + 0x382u);
    *v1 = h;
    if (h >= 21u || h < 18u) {
        *v0 = g->read_word(racer + 0x320u) & 0xFFFFFBFFu;
        g->write_word(racer + 0x320u, *v0);
        *v1 = 0xFFFFFBFFu;
        return 3;
    }
    if (!((g->read_word(racer + 0x320u) >> 10) & 1u)) {
        *v0 = 0u;
        return 3;
    }
    *v0 = mmr_racer_set_move_mode(g, racer, 1u);
    return 3;
}

/* ---- Batch 20 20c: power-up effect handlers (GAME.BIN): PowerUp0EffectStart, PowerUp0EffectEnd, ShrinkEffectStart, FlattenEffectUpdate,
 * BlastVictimTintStart, EffectGrow300 ----------------------------------------------------------------------------------------------
 * They are reached through the effect tables (0x800BE488 + 272 * k + 4 * id, called by jalr from EffectStart, EffectCallSlot4 and the timer slot with
 * the owner racer in a0 and the effect record in a1, the timer slot with the effect in a0), so the callers read no register after them. The v0 each one
 * leaves is still returned. An int function returns 0 = declined (nothing written), 1 = done with *v0 set, 2 = done with v0 left as the caller had it.
 * `sp` is the caller's sp where the original builds a vector or colour in its own frame. ---- */

/* The four racer model parts (ids 5, 6, 16, 17) that effect 19 hides: node = RacerPartNode(racer, id); when there is one, its u16 +0x50 gets bit 1 (hide) or
 * loses it (show). The racer is re-read from the effect word +0x104 before each part but the first, as the original does. */
static void b20c_part_flag(const MmrGuest* g, uint32_t racer, uint32_t id, int hide)
{
    uint32_t node = mmr_racer_part_node(g, racer, id), h;
    if (node != 0u) {
        h = g->read_half(node + 0x50u);
        g->write_half(node + 0x50u, (uint16_t)(hide ? (h | 0x2u) : (h & 0xFFFDu)));
    }
}

/* GAME.BIN 0x800B00A8 PowerUp0EffectStart(racer, effect): a null racer returns at once (v0 untouched). Else the word +0x104 of the effect = racer, the parts 5, 6,
 * 16 and 17 are hidden, the u16 +0x38 of the second instance [racer+0x2E8] loses bit 0, that instance is rotated (1024, 2048, 0), the word +0x17C of the racer
 * = 9 and the tween at effect + 216 starts from 40 to 9216 in 300 ms (curve 0). v0 = the tween's clock word. Cannot decline. */
int mmr_powerup0_effect_start(const MmrGuest* g, uint32_t racer, uint32_t effect, uint32_t* v0)
{
    uint32_t inst, h;
    if (racer == 0u)
        return 2;
    g->write_word(effect + 0x104u, racer);
    b20c_part_flag(g, racer, 5u, 1);
    b20c_part_flag(g, racer, 6u, 1);
    b20c_part_flag(g, racer, 16u, 1);
    b20c_part_flag(g, racer, 17u, 1);
    inst = g->read_word(racer + 0x2E8u);
    h = g->read_half(inst + 0x38u);
    g->write_half(inst + 0x38u, (uint16_t)(h & 0xFFFEu));
    mmr_instance_set_rotation(g, g->read_word(racer + 0x2E8u), 1024u, 2048u, 0u);
    g->write_word(racer + 0x17Cu, 9u);
    *v0 = mmr_tween_start16(g, effect + 216u, 40u, 9216u, 300u, 0u, 0u, 0u);
    return 1;
}

/* GAME.BIN 0x800B020C PowerUp0EffectEnd(_, effect): the word +0x104 of the effect (the racer) null returns at once (v0 untouched). Else the four parts are shown
 * again (bit 1 of the u16 +0x50 cleared), the second instance [racer+0x2E8] is hidden (InstanceHide), gets bit 4 of its u16 +0x38, scale (40, 40, 40) and rotation
 * (1024, 2048, 0), and the word +0x17C of the racer = 0. Every pointer is read again from the effect word +0x104 where the original does. v0 = that racer. */
int mmr_powerup0_effect_end(const MmrGuest* g, uint32_t effect, uint32_t* v0)
{
    uint32_t racer = g->read_word(effect + 0x104u), inst, h;
    if (racer == 0u)
        return 2;
    b20c_part_flag(g, racer, 5u, 0);
    b20c_part_flag(g, g->read_word(effect + 0x104u), 6u, 0);
    b20c_part_flag(g, g->read_word(effect + 0x104u), 16u, 0);
    b20c_part_flag(g, g->read_word(effect + 0x104u), 17u, 0);
    mmr_instance_hide(g, g->read_word(g->read_word(effect + 0x104u) + 0x2E8u));
    inst = g->read_word(g->read_word(effect + 0x104u) + 0x2E8u);
    h = g->read_half(inst + 0x38u);
    g->write_half(inst + 0x38u, (uint16_t)(h | 0x10u));
    mmr_instance_set_scale(g, g->read_word(g->read_word(effect + 0x104u) + 0x2E8u), 40u, 40u, 40u);
    mmr_instance_set_rotation(g, g->read_word(g->read_word(effect + 0x104u) + 0x2E8u), 1024u, 2048u, 0u);
    racer = g->read_word(effect + 0x104u);
    g->write_word(racer + 0x17Cu, 0u);
    *v0 = racer;
    return 1;
}

/* GAME.BIN 0x800AFB1C ShrinkEffectStart(racer, effect): a null racer returns at once (v0 untouched). Else the shared shrink sprite record at 0x800C1318 is reset
 * (word +4 = 0, +8 = 0, +12 = 0, half +0x10 = 1024, halves +0x12 and +0x14 = 0, word +0x18 = 32, bytes +0x1E = 1 and +0x1F = 0, word +0 = the word at 0x800BDDB4),
 * the word +0x160 of the racer = 155 and the half +0x10C of the effect = 0. v0 = 155. Cannot decline. */
int mmr_shrink_effect_start(const MmrGuest* g, uint32_t racer, uint32_t effect, uint32_t* v0)
{
    uint32_t a1;
    if (racer == 0u)
        return 2;
    g->write_word(0x800C131Cu, 0u);
    g->write_half(0x800C1328u, 1024u);
    g->write_word(0x800C1320u, 0u);
    g->write_word(0x800C1324u, 0u);
    g->write_half(0x800C132Au, 0u);
    g->write_half(0x800C132Cu, 0u);
    g->write_word(0x800C1330u, 32u);
    a1 = g->read_word(0x800BDDB4u);
    g->write_byte(0x800C132Eu, 1u);
    g->write_byte(0x800C132Fu, 0u);
    g->write_word(0x800C1318u, a1);
    g->write_word(racer + 0x160u, 155u);
    g->write_half(effect + 0x10Cu, 0u);
    *v0 = 155u;
    return 1;
}

/* GAME.BIN 0x800ACE2C FlattenEffectUpdate(racer, effect): the control state of the racer (StateGet, slot = u16 +0x336) is 17: the matrix m = [[racer+0x2E4]+4] + 16
 * is scaled by (4096, 4096, 0) (MatrixScaleByVec(m, m, vec), the vector in the frame at sp - 64 + 16) and its words +20 / +24 / +28 (read before) are put back;
 * v0 = the word +28. Any other state: the word +4 of the effect = 0, v0 = the state. Declines (nothing written) while PGXP is on and the state is 17. */
int mmr_flatten_effect_update(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t effect, uint32_t* v0)
{
    uint32_t state = mmr_state_get(g, MMR_RACE_STATE_CTX, g->read_half(racer + 0x336u)), m, w20, w24, w28, vec = sp - 64u + 16u, r;
    if (state != 17u) {
        g->write_word(effect + 4u, 0u);
        *v0 = state;
        return 1;
    }
    if (!gte_usable(g))
        return 0;
    m = g->read_word(g->read_word(racer + 0x2E4u) + 4u) + 16u;
    w20 = g->read_word(m + 20u);
    w24 = g->read_word(m + 24u);
    w28 = g->read_word(m + 28u);
    g->write_word(vec + 4u, 4096u);
    g->write_word(vec, 4096u);
    g->write_word(vec + 8u, 0u);
    if (!mmr_matrix_scale_by_vec(g, m, m, vec, &r))
        return 0;
    g->write_word(m + 20u, w20);
    g->write_word(m + 24u, w24);
    g->write_word(m + 28u, w28);
    *v0 = w28;
    return 1;
}

/* GAME.BIN 0x800AD294 BlastVictimTintStart(_, effect): the owner racer is the word +0x108 of the effect (read again before each use). AnimSetFps(the instance
 * [racer+0x2E4], 0); the colour tween at effect + 72 from (31, 11, 1) to (0, 0, 0) in 800 ms (curve 0, the two colours are built in the frame at sp - 64 + 32 and
 * + 40); RacerSetShading(racer, 32); u16 +0x50 of the node [racer+0x30C] gets bit 1; the word +0x104 of the effect = 0. v0 = that half. Declines (every store
 * undone) where RacerSetShading does: the original never returns. */
int mmr_blast_victim_tint_start(const MmrGuest* g, uint32_t sp, uint32_t effect, uint32_t* v0)
{
    const MmrGuest* lg = b15_logging_guest(g);
    uint32_t hsp = sp - 64u, h, node;
    mmr_anim_set_fps(lg, lg->read_word(lg->read_word(effect + 0x108u) + 740u), 0u);
    lg->write_byte(hsp + 32u, 31u);
    lg->write_byte(hsp + 33u, 11u);
    lg->write_byte(hsp + 34u, 1u);
    lg->write_byte(hsp + 40u, 0u);
    lg->write_byte(hsp + 41u, 0u);
    lg->write_byte(hsp + 42u, 0u);
    mmr_color_tween_start(lg, effect + 72u, hsp + 32u, hsp + 40u, 800u, 0u, 0u, 0u);
    if (!mmr_racer_set_shading(lg, lg->read_word(effect + 0x108u), 32u)) {
        b13_undo(g);
        return 0;
    }
    node = lg->read_word(lg->read_word(effect + 0x108u) + 780u);
    h = lg->read_half(node + 80u) | 0x2u;
    lg->write_half(node + 80u, (uint16_t)h);
    lg->write_word(effect + 0x104u, 0u);
    *v0 = h;
    return 1;
}

/* GAME.BIN 0x800B01B8 EffectGrow300(effect): the tween at effect + 216 starts from 9216 to 40 in 300 ms (curve 0), the half +0x10C = 4, the word +4 = 300 and the
 * word +0xC = 0. v0 = 300. Cannot decline. */
int mmr_effect_grow300(const MmrGuest* g, uint32_t effect, uint32_t* v0)
{
    (void)mmr_tween_start16(g, effect + 216u, 9216u, 40u, 300u, 0u, 0u, 0u);
    g->write_half(effect + 0x10Cu, 4u);
    g->write_word(effect + 4u, 300u);
    g->write_word(effect + 12u, 0u);
    *v0 = 300u;
    return 1;
}

/* ---- Batch 21 21a: circuit object handlers (GAME.BIN): ObjKind4Tick, ObjKind54Tick, ObjKind62Tick, ObjKind65Tick, ObjKind61Draw, ObjKind66Draw ------------
 * The tick handlers sit at +0x14 of the object and the draw handlers at +0x18 (the per-type hook table 0x800BF9C8 fills them at creation); ObjectsDraw
 * (0x80023690) and ObjectsCallDraw (0x80023E88) call them by jalr with the object in a0 and read no register after them but the callee-saved s0, so the
 * v0 each one leaves is returned for completeness only. `sp` is the caller's sp where the original builds a vector or colour in its own frame; its own
 * register saves are dead and not reproduced. An int function returns 0 = declined (every store undone, GTE words as they were), 1 = done with *v0 set. ---- */

/* GAME.BIN 0x800BC58C ObjKind4Tick(obj): type 4 (in no circuit): the word +48 = 0 and the half +56 += 11 (both stored before SwayApply, whose out vector
 * obj + 52 covers +56 and sets it back to 0), SwayApply(obj + 40, obj + 52), InstanceSetPosition(inst = [obj+36], the words +40 / +44 / +48 >> 12),
 * InstanceSetRotation(inst re-read, the halves +52 / +54 / +56). v0 = InstanceSetRotation's. Declines where SwayApply does (a zero divisor, INT_MIN / -1, a
 * first FixMul argument of 6021): its two own stores are put back. */
int mmr_obj_kind4_tick(const MmrGuest* g, uint32_t obj, uint32_t* v0)
{
    uint32_t old48 = g->read_word(obj + 48u), old56 = g->read_half(obj + 56u), x, y, z, inst, r;
    g->write_word(obj + 48u, 0u);
    g->write_half(obj + 56u, (uint16_t)(old56 + 11u));
    if (!mmr_sway_apply(g, obj + 40u, obj + 52u, &r)) {
        g->write_half(obj + 56u, (uint16_t)old56);
        g->write_word(obj + 48u, old48);
        return 0;
    }
    x = g->read_word(obj + 40u);
    inst = g->read_word(obj + 36u);
    y = g->read_word(obj + 44u);
    z = g->read_word(obj + 48u);
    (void)mmr_instance_set_position(g, inst, (uint32_t)((int32_t)x >> 12), (uint32_t)((int32_t)y >> 12), (uint32_t)((int32_t)z >> 12));
    inst = g->read_word(obj + 36u);
    x = sext16(g->read_half(obj + 52u));
    y = sext16(g->read_half(obj + 54u));
    z = sext16(g->read_half(obj + 56u));
    *v0 = mmr_instance_set_rotation(g, inst, x, y, z);
    return 1;
}

/* GAME.BIN 0x800BCA04 ObjKind54Tick(obj): a backdrop that follows the camera. With the signed byte +92 = 1 it is cleared and the camera target is read into
 * obj + 80 (words +80 / +84 / +88); then the target is read into the frame (sp - 40 + 16), the instance [obj+36] is moved by half (rounded towards zero) of
 * the difference of the frame's x / y words and the words +80 / +84 (InstanceMove, dz 0) and the three words of the frame are stored at +80 / +84 / +88.
 * v0 = the last word. Cannot decline. */
uint32_t mmr_obj_kind54_tick(const MmrGuest* g, uint32_t sp, uint32_t obj)
{
    uint32_t f = sp - 40u, inst, a1, a2, v;
    if (sext8(g->read_byte(obj + 92u)) == 1u) {
        g->write_byte(obj + 92u, 0u);
        (void)mmr_camera_preset_target_get(g, obj + 80u);
    }
    (void)mmr_camera_preset_target_get(g, f + 16u);
    inst = g->read_word(obj + 36u);
    a1 = g->read_word(f + 16u) - g->read_word(obj + 80u);
    a2 = g->read_word(f + 20u) - g->read_word(obj + 84u);
    a1 += a1 >> 31;
    a2 += a2 >> 31;
    (void)mmr_instance_move(g, inst, (uint32_t)((int32_t)a1 >> 1), (uint32_t)((int32_t)a2 >> 1), 0u);
    v = g->read_word(f + 16u);
    g->write_word(obj + 80u, v);
    v = g->read_word(f + 20u);
    g->write_word(obj + 84u, v);
    v = g->read_word(f + 24u);
    g->write_word(obj + 88u, v);
    return v;
}

/* GAME.BIN 0x800BBD08 ObjKind62Tick(obj): runs until the word +36 is set (then v0 = that word). The record [obj+76] starts with the kind (s16): 1 finds the
 * type 5 object (id 0) and takes its word at + 288 + 52 * the record's s16 +2; 2 finds the type 52 object (id 0) and takes its word +80; either one sets the
 * byte +16 = 1 and the word +36 = that word (v0). Any other kind leaves v0 = 2. A missing object is the address 0 (the read still happens). Declines where
 * ObjectFindByKind does (a list that never ends); nothing has been written by then. */
int mmr_obj_kind62_tick(const MmrGuest* g, uint32_t obj, uint32_t* v0)
{
    uint32_t w = g->read_word(obj + 36u), kind, found;
    if (w != 0u) {
        *v0 = w;
        return 1;
    }
    kind = sext16(g->read_half(g->read_word(obj + 76u)));
    if (kind == 1u) {
        if (!mmr_object_find_by_kind(g, 5u, 0u, &found))
            return 0;
        w = g->read_word(found + sext16(g->read_half(g->read_word(obj + 76u) + 2u)) * 52u + 288u);
    } else if (kind == 2u) {
        if (!mmr_object_find_by_kind(g, 52u, 0u, &found))
            return 0;
        w = g->read_word(found + 80u);
    } else {
        *v0 = 2u;
        return 1;
    }
    g->write_byte(obj + 16u, 1u);
    g->write_word(obj + 36u, w);
    *v0 = w;
    return 1;
}

/* GAME.BIN 0x800BD4BC ObjKind65Tick(obj): once, while no screen transition runs (TransitionActive 0) and the signed byte +80 is 0: BackgroundSet(0, 0, 0, 0)
 * and the byte +80 = 1. v0 = 0 (a transition runs), the byte +80 (already done) or 1. Cannot decline. */
uint32_t mmr_obj_kind65_tick(const MmrGuest* g, uint32_t obj)
{
    uint32_t t = mmr_transition_active(g) & 0xFFu, done;
    if (t == 0u)
        return 0u;
    done = sext8(g->read_byte(obj + 80u));
    if (done != 0u)
        return done;
    (void)mmr_background_set(g, 0u, 0u, 0u, 0u);
    g->write_byte(obj + 80u, 1u);
    return 1u;
}

/* GAME.BIN 0x800BC098 ObjKind61Draw(obj): the darkroom flash, only while the s16 +80 is 1 (else v0 = 1). A rectangle (0, 0, the u16 words at 0x80079258 and
 * 0x8007925A) and a colour (c, c, c, mode 130) are built in the frame (sp - 56 + 16, + 24), c = 255 - 30 * the s16 +82 (0 when its low 16 bits are negative),
 * and RectFill(rect, colour, 0) darkens the screen. Then the s16 +84 = FixDiv(+84, 6144) (two thirds); at 21 or more a halo is drawn: the shared sprite
 * descriptor 0x800765D4 gets size = that value, flags 0, rotation +20 = 512, sprite word = the word 0x800BDDB4 and position = the s16 x / y / z of the record
 * [obj+76] (read again for each), the colour becomes (255, 255, 255, 130) and SpriteDraw3D(desc, colour, 0, 0) runs. v0 = 1, or SpriteDraw3D's (the last s16
 * of the record when it built nothing). Declines where SpriteDraw3D does (PGXP on, an overflow of the original, FixMul 6021 in a callee): every store
 * undone, the rectangle and the +84 update included. */
int mmr_obj_kind61_draw(const MmrGuest* g, uint32_t sp, uint32_t obj, uint32_t* v0)
{
    const MmrGuest* lg;
    uint32_t f = sp - 56u, d = 0x800765D4u, c, q, s, last, v, r, sheet;
    if (sext16(g->read_half(obj + 80u)) != 1u) {
        *v0 = 1u;
        return 1;
    }
    lg = b15_logging_guest(g);
    c = g->read_half(0x80079258u);
    s = g->read_half(0x8007925Au);
    lg->write_half(f + 16u, 0u);
    lg->write_half(f + 18u, 0u);
    lg->write_half(f + 20u, (uint16_t)c);
    lg->write_half(f + 22u, (uint16_t)s);
    c = 255u - 30u * sext16(g->read_half(obj + 82u));
    if ((int32_t)(c << 16) < 0)
        c = 0u;
    lg->write_byte(f + 24u, (uint8_t)c);
    lg->write_byte(f + 25u, (uint8_t)c);
    lg->write_byte(f + 26u, (uint8_t)c);
    lg->write_byte(f + 27u, 130u);
    (void)mmr_rect_fill(lg, f + 16u, f + 24u, 0u, &r);
    (void)mmr_fix_div(sext16(g->read_half(obj + 84u)), 6144u, &q);
    lg->write_half(obj + 84u, (uint16_t)q);
    s = sext16(q);
    if ((int32_t)s < 21) {
        *v0 = 1u;
        return 1;
    }
    lg->write_word(d + 24u, s);
    lg->write_byte(d + 22u, 0u);
    lg->write_byte(d + 23u, 0u);
    sheet = g->read_word(0x800BDDB4u);
    lg->write_byte(f + 27u, 130u);
    lg->write_byte(f + 24u, 255u);
    lg->write_byte(f + 25u, 255u);
    lg->write_byte(f + 26u, 255u);
    lg->write_half(d + 20u, 512u);
    lg->write_word(d, sheet);
    lg->write_word(d + 4u, sext16(g->read_half(g->read_word(obj + 76u))));
    lg->write_word(d + 8u, sext16(g->read_half(g->read_word(obj + 76u) + 2u)));
    last = sext16(g->read_half(g->read_word(obj + 76u) + 4u));
    lg->write_word(d + 12u, last);
    r = (uint32_t)mmr_sprite_draw3d(lg, f, d, f + 24u, 0u, 0u, &v);
    if (r == 0u) {
        b13_undo(g);                                /* SpriteDraw3D undid the GTE and what it logged; a decline before its log started leaves our stores */
        return 0;
    }
    *v0 = r == 2u ? last : v;
    return 1;
}

/* GAME.BIN 0x800BD528 ObjKind66Draw(obj): SphereVisible(the four s16 of the record [obj+76]: x, y, z, radius) (sp - 32 is its caller's sp); not visible: v0 = 0.
 * Visible: the shared sprite descriptor 0x800765D4 gets flags 1 (byte +22 = 1, +23 = 0), the sprite word = the word 0x800BDDB4, size = the s16 +6 of the record,
 * position = its s16 +0 / +2 / +4 (the record pointer read again for each), the colour (180, 180, 140, mode 130) is built in the frame (sp - 32 + 16) and
 * SpriteDraw3D(desc, colour, 0, 0) runs. v0 = SpriteDraw3D's (the last s16 of the record when it built nothing). SphereVisible and SpriteDraw3D share one GTE
 * mark taken here; declines where either does (PGXP on, an add / sub / addi overflow of the original, a callee's decline): every store undone and the GTE
 * words as they were. */
int mmr_obj_kind66_draw(const MmrGuest* g, uint32_t sp, uint32_t obj, uint32_t* v0)
{
    const MmrGuest* lg = b15_logging_guest(g);
    MmrGuest ng;
    uint32_t f = sp - 32u, d = 0x800765D4u, p = g->read_word(obj + 76u), vis, size, last, v, r;
    b19b_nested_guest(lg, &ng);
    gte_mark(g);
    if (!mmr_sphere_visible(&ng, f, sext16(g->read_half(p)), sext16(g->read_half(p + 2u)), sext16(g->read_half(p + 4u)), sext16(g->read_half(p + 6u)), &vis)) {
        gte_undo(g);
        return 0;
    }
    if ((vis & 0xFFu) == 0u) {
        *v0 = 0u;
        return 1;
    }
    v = g->read_word(0x800BDDB4u);
    lg->write_byte(d + 22u, 1u);
    lg->write_byte(d + 23u, 0u);
    lg->write_word(d, v);
    size = sext16(g->read_half(g->read_word(obj + 76u) + 6u));
    lg->write_byte(f + 19u, 130u);
    lg->write_byte(f + 16u, 180u);
    lg->write_byte(f + 17u, 180u);
    lg->write_byte(f + 18u, 140u);
    lg->write_word(d + 24u, size);
    lg->write_word(d + 4u, sext16(g->read_half(g->read_word(obj + 76u))));
    lg->write_word(d + 8u, sext16(g->read_half(g->read_word(obj + 76u) + 2u)));
    last = sext16(g->read_half(g->read_word(obj + 76u) + 4u));
    lg->write_word(d + 12u, last);
    r = (uint32_t)mmr_sprite_draw3d(&ng, f, d, f + 16u, 0u, 0u, &v);
    if (r == 0u) {
        gte_undo(g);
        b13_undo(g);
        return 0;
    }
    *v0 = r == 2u ? last : v;
    return 1;
}

/* ---- Batch 21 21b: effect handlers of GAME.BIN reached through the effect tables: AttackIndicatorAStart, AttackIndicatorAUpdate, AttackIndicatorBStart,
 * AttackIndicatorBUpdate, StunAreaStart, SplashEffectStart -----------------------------------------------------------------------------------------
 * Called by jalr from EffectStart / the effect update loop with the owner racer in a0 and the effect record in a1; the callers read no register after them,
 * so only the v0 each one leaves is returned. An int function returns 0 = declined (every store undone), 1 = done with *v0 set. `sp` is the caller's sp: the
 * original builds the colour triples it hands to ColorTweenSet / ColorTweenStart in its own frame (the bytes at frame + 32). ---- */

/* Writes the colour triple at frame + 32 (the original's three byte stores, in this order) and starts ColorTweenSet on `t`; returns its v0. */
static uint32_t b21b_color_set(const MmrGuest* g, uint32_t hsp, uint32_t t, uint32_t r, uint32_t gr, uint32_t b)
{
    g->write_byte(hsp + 32u, (uint8_t)r);
    g->write_byte(hsp + 33u, (uint8_t)gr);
    g->write_byte(hsp + 34u, (uint8_t)b);
    return mmr_color_tween_set(g, t, hsp + 32u);
}

/* GAME.BIN 0x800ABB94 AttackIndicatorAStart(_, effect): the rotation tween at effect + 184 from 0 to 4096 in 1500 ms (curve 1), the size tween +216 set to 122,
 * the tween +152 from 4096 to 0 over the life (the word +4), byte +278 = 0, the colour tweens +72 = (32, 32, 32), +92 = (160, 0, 0), +112 = (96, 96, 96), then
 * the sector step = 4096 / the signed byte +279 goes to the half +252 and is v0. Declines (every store undone) on a zero byte +279: the original breaks. */
int mmr_attack_indicator_a_start(const MmrGuest* g, uint32_t sp, uint32_t effect, uint32_t* v0)
{
    const MmrGuest* lg = b15_logging_guest(g);
    uint32_t hsp = sp - 48u, step;
    int32_t d;
    (void)mmr_tween_start16(lg, effect + 184u, 0u, 4096u, 1500u, 1u, 0u, 0u);
    (void)mmr_tween_set16(lg, effect + 216u, 122u);
    (void)mmr_tween_start16(lg, effect + 152u, 4096u, 0u, lg->read_word(effect + 4u), 0u, 0u, 0u);
    lg->write_byte(effect + 278u, 0u);
    (void)b21b_color_set(lg, hsp, effect + 72u, 32u, 32u, 32u);
    (void)b21b_color_set(lg, hsp, effect + 92u, 160u, 0u, 0u);
    (void)b21b_color_set(lg, hsp, effect + 112u, 96u, 96u, 96u);
    d = (int32_t)(int8_t)lg->read_byte(effect + 279u);
    if (d == 0) {
        b13_undo(g);
        return 0;
    }
    step = (uint32_t)(4096 / d);
    lg->write_half(effect + 252u, (uint16_t)step);
    *v0 = step;
    return 1;
}

/* The two indicator updates (0x800ABC98 A, 0x800ABE00 B): the racer byte +952 (the layer) is copied to the byte +256 of the effect; while the flag byte +278 is
 * still 0 and the life (the word +4) is below `limit`, the size tween +216 restarts from its current half +226 to `to` over the life (curve 0) and the colour
 * tweens +72 and +92 fade from their current colour (+80 / +100) to black over the life, and the flag byte +278 is incremented. v0: the layer byte when the
 * flag was set, 0 when the life is not below the limit, else the flag + 1. Cannot decline. */
static uint32_t b21b_indicator_update(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t effect, int32_t limit, uint32_t to)
{
    uint32_t hsp = sp - 48u, v0 = g->read_byte(racer + 952u);
    int32_t flag = (int32_t)(int8_t)g->read_byte(effect + 278u);
    g->write_byte(effect + 256u, (uint8_t)v0);
    if (flag != 0)
        return v0;
    if ((int32_t)g->read_word(effect + 4u) >= limit)
        return 0u;
    (void)mmr_tween_start16(g, effect + 216u, sext16(g->read_half(effect + 226u)), to, g->read_word(effect + 4u), 0u, 0u, 0u);
    g->write_byte(hsp + 32u, 0u);
    g->write_byte(hsp + 33u, 0u);
    g->write_byte(hsp + 34u, 0u);
    (void)mmr_color_tween_start(g, effect + 72u, effect + 80u, hsp + 32u, g->read_word(effect + 4u), 0u, 0u, 0u);
    (void)mmr_color_tween_start(g, effect + 92u, effect + 100u, hsp + 32u, g->read_word(effect + 4u), 0u, 0u, 0u);
    v0 = g->read_byte(effect + 278u) + 1u;
    g->write_byte(effect + 278u, (uint8_t)v0);
    return v0;
}

/* GAME.BIN 0x800ABC98 AttackIndicatorAUpdate(racer, effect): the fade starts at 500 ms left (life < 501) and the size tween goes to 98. */
int mmr_attack_indicator_a_update(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t effect, uint32_t* v0)
{
    *v0 = b21b_indicator_update(g, sp, racer, effect, 501, 98u);
    return 1;
}

/* GAME.BIN 0x800ABD74 AttackIndicatorBStart(_, effect): like A without the +152 tween and the sector step: the rotation tween +184 from 0 to 4096 in 1500 ms
 * (curve 1), the size tween +216 set to 122, byte +278 = 0, the colour tweens +72 = (32, 32, 32) and +92 = (0, 160, 0). v0 = the second ColorTweenSet's. */
int mmr_attack_indicator_b_start(const MmrGuest* g, uint32_t sp, uint32_t effect, uint32_t* v0)
{
    uint32_t hsp = sp - 48u;
    (void)mmr_tween_start16(g, effect + 184u, 0u, 4096u, 1500u, 1u, 0u, 0u);
    (void)mmr_tween_set16(g, effect + 216u, 122u);
    g->write_byte(effect + 278u, 0u);
    (void)b21b_color_set(g, hsp, effect + 72u, 32u, 32u, 32u);
    *v0 = b21b_color_set(g, hsp, effect + 92u, 0u, 160u, 0u);
    return 1;
}

/* GAME.BIN 0x800ABE00 AttackIndicatorBUpdate(racer, effect): the fade starts at 1000 ms left (life < 1001) and the size tween goes to 73. */
int mmr_attack_indicator_b_update(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t effect, uint32_t* v0)
{
    *v0 = b21b_indicator_update(g, sp, racer, effect, 1001, 73u);
    return 1;
}

/* GAME.BIN 0x800ACF04 StunAreaStart(_, effect): the halves +254 = 8 and +252 = 512, the size tween +216 set to 286, the tweens +232 (491 -> 471 in 100 ms) and
 * +200 (-163 -> -204 in 200 ms), both curve 2, the byte +257 = 1, the half +34 = 0, the colour tweens +72 = (240, 240, 240), +92 = (0, 160, 240),
 * +112 = (0, 0, 240), +132 = (0, 0, 0) and the half +276 = 0. v0 = the last ColorTweenSet's. Cannot decline. */
int mmr_stun_area_start(const MmrGuest* g, uint32_t sp, uint32_t effect, uint32_t* v0)
{
    uint32_t hsp = sp - 64u;
    g->write_half(effect + 254u, 8u);
    g->write_half(effect + 252u, 512u);
    (void)mmr_tween_set16(g, effect + 216u, 286u);
    (void)mmr_tween_start16(g, effect + 232u, 491u, 471u, 100u, 2u, 0u, 0u);
    (void)mmr_tween_start16(g, effect + 200u, (uint32_t)-163, (uint32_t)-204, 200u, 2u, 0u, 0u);
    g->write_byte(effect + 257u, 1u);
    g->write_half(effect + 34u, 0u);
    (void)b21b_color_set(g, hsp, effect + 72u, 240u, 240u, 240u);
    (void)b21b_color_set(g, hsp, effect + 92u, 0u, 160u, 240u);
    (void)b21b_color_set(g, hsp, effect + 112u, 0u, 0u, 240u);
    *v0 = b21b_color_set(g, hsp, effect + 132u, 0u, 0u, 0u);
    g->write_half(effect + 276u, 0u);
    return 1;
}

/* GAME.BIN 0x800AD47C SplashEffectStart(_, effect): the tween +232 from 0 to its own s16 +242 and the tween +216 from 12 to its own s16 +226, both over the life
 * (the word +4, curve 0), the colour tween +72 from its current colour (+80) to black over the life, the halves +254 = 15 and +252 = 273. v0 = 273.
 * Cannot decline. */
int mmr_splash_effect_start(const MmrGuest* g, uint32_t sp, uint32_t effect, uint32_t* v0)
{
    uint32_t hsp = sp - 56u;
    (void)mmr_tween_start16(g, effect + 232u, 0u, sext16(g->read_half(effect + 242u)), g->read_word(effect + 4u), 0u, 0u, 0u);
    (void)mmr_tween_start16(g, effect + 216u, 12u, sext16(g->read_half(effect + 226u)), g->read_word(effect + 4u), 0u, 0u, 0u);
    g->write_byte(hsp + 32u, 0u);
    g->write_byte(hsp + 33u, 0u);
    g->write_byte(hsp + 34u, 0u);
    (void)mmr_color_tween_start(g, effect + 72u, effect + 80u, hsp + 32u, g->read_word(effect + 4u), 0u, 0u, 0u);
    g->write_half(effect + 254u, 15u);
    g->write_half(effect + 252u, 273u);
    *v0 = 273u;
    return 1;
}

/* ---- Batch 21 21c: effect handlers of GAME.BIN reached through the effect tables: FallEffect10Update, FallEffect10Draw, FallEffect13Update, FallBurnEffectStart,
 * ReentryAuraEffectStart, ReentryAuraEffectUpdate ---------------------------------------------------------------------------------------------------
 * Called by jalr from EffectStart / the effect update and draw loops with the owner racer in a0 and the effect record in a1; the callers read no register after
 * them, so only the v0 each one leaves is returned. An int function returns 0 = declined (every store undone, GTE words as they were), 1 = done with *v0 set.
 * `sp` is the caller's sp where the original builds a descriptor or a colour triple in its own frame (the words the callees read through a pointer). ---- */

/* GAME.BIN 0x800AC4B4 FallEffect10Update(racer, effect): a null racer does nothing but the end test. While the control state of the racer (StateGet, slot = u16 +822)
 * is 17: with the free clock (ClockNow(1)) 751 ms or more after the word +280, the racer is hidden (RacerHideAll) when that elapsed time / 100 is odd, else shown
 * (RacerShowAll); then the signed flag byte +278: 0 starts the s16 tween +200 from the s16 +210 to 0 in 250 ms (curve 0, a = 5) and increments the byte, unless
 * the word +204 is set; 1 sets the byte to 2 unless +204 is set. Then the z word +44 of the root node [[racer+740]+4] drops by the s16 +210. Any other state: the
 * word +12 = 0. Last, the word +4 = 0 when the word +220 is 0. v0 = the word +220. Cannot decline. */
int mmr_fall_effect10_update(const MmrGuest* g, uint32_t racer, uint32_t effect, uint32_t* v0)
{
    uint32_t now, d, hi, q, flag, old, node, w;
    if (racer != 0u) {
        if (mmr_state_get(g, MMR_RACE_STATE_CTX, g->read_half(racer + 822u)) != 17u) {
            g->write_word(effect + 12u, 0u);
        } else {
            (void)mmr_clock_now(g, 1u, &now);
            d = now - g->read_word(effect + 280u);
            if ((int32_t)d >= 751) {
                hi = (uint32_t)(((int64_t)(int32_t)d * (int64_t)0x51EB851F) >> 32);
                q = (uint32_t)((int32_t)hi >> 5) - (uint32_t)((int32_t)d >> 31);
                if ((q & 1u) != 0u)
                    (void)mmr_racer_hide_all(g, racer, &w);
                else
                    (void)mmr_racer_show_all(g, racer, &w);
            }
            flag = sext8(g->read_byte(effect + 278u));
            old = g->read_byte(effect + 278u);
            if (flag == 0u) {
                if (g->read_word(effect + 204u) == 0u) {
                    (void)mmr_tween_start16(g, effect + 200u, sext16(g->read_half(effect + 210u)), 0u, 250u, 0u, 5u, 0u);
                    g->write_byte(effect + 278u, (uint8_t)(g->read_byte(effect + 278u) + 1u));
                }
            } else if (flag == 1u) {
                if (g->read_word(effect + 204u) == 0u)
                    g->write_byte(effect + 278u, (uint8_t)(old + 1u));
            }
            node = g->read_word(g->read_word(racer + 740u) + 4u);
            w = sext16(g->read_half(effect + 210u));
            g->write_word(node + 44u, g->read_word(node + 44u) - w);
        }
    }
    *v0 = g->read_word(effect + 220u);
    if (*v0 == 0u)
        g->write_word(effect + 4u, 0u);
    return 1;
}

/* GAME.BIN 0x800AC608 FallEffect10Draw(_, effect): two SpriteDraw3D sprites of the sheet word 0x800BDDB4 (descriptors at +84 and +56) at the position words
 * +60 / +64 / +68 of the effect, billboards (byte +22 = 1) with the roll half +162 and +178 and the size s16 +226 and +242, in the colour bytes +80 / +81 / +82
 * with mode 130, on the layer = the signed byte +256, no matrix. The descriptor (frame + 16) and the colour (frame + 48) are built in the frame
 * (sp - 72). v0 = the second SpriteDraw3D's (the half +178 when it built nothing). One GTE mark taken here is shared by both; declines where either SpriteDraw3D
 * does (PGXP on, an overflow of the original, FixMul 6021): every store undone and the GTE words as they were. */
int mmr_fall_effect10_draw(const MmrGuest* g, uint32_t sp, uint32_t effect, uint32_t* v0)
{
    const MmrGuest* lg = b15_logging_guest(g);
    MmrGuest ng;
    uint32_t f = sp - 72u, d = f + 16u, c = f + 48u, sheet, b, h, v, r;
    b19b_nested_guest(lg, &ng);
    gte_mark(g);
    lg->write_byte(c, (uint8_t)g->read_byte(effect + 80u));
    lg->write_byte(c + 1u, (uint8_t)g->read_byte(effect + 81u));
    b = g->read_byte(effect + 82u);
    sheet = g->read_word(0x800BDDB4u);
    lg->write_byte(c + 3u, 130u);
    lg->write_word(d, sheet + 84u);
    lg->write_byte(c + 2u, (uint8_t)b);
    v = sext16(g->read_half(effect + 226u));
    lg->write_byte(d + 22u, 1u);
    lg->write_byte(d + 23u, 0u);
    lg->write_half(d + 16u, 0u);
    lg->write_word(d + 24u, v);
    h = g->read_half(effect + 162u);
    lg->write_half(d + 20u, 0u);
    lg->write_half(d + 18u, (uint16_t)h);
    lg->write_word(d + 4u, g->read_word(effect + 60u));
    lg->write_word(d + 8u, g->read_word(effect + 64u));
    lg->write_word(d + 12u, g->read_word(effect + 68u));
    r = (uint32_t)mmr_sprite_draw3d(&ng, f, d, c, sext8(g->read_byte(effect + 256u)), 0u, &v);
    if (r == 0u) {
        gte_undo(g);
        b13_undo(g);
        return 0;
    }
    sheet = g->read_word(0x800BDDB4u);
    lg->write_word(d, sheet + 56u);
    lg->write_word(d + 24u, sext16(g->read_half(effect + 242u)));
    h = g->read_half(effect + 178u);
    lg->write_half(d + 18u, (uint16_t)h);
    r = (uint32_t)mmr_sprite_draw3d(&ng, f, d, c, sext8(g->read_byte(effect + 256u)), 0u, &v);
    if (r == 0u) {
        gte_undo(g);
        b13_undo(g);
        return 0;
    }
    *v0 = r == 2u ? h : v;
    return 1;
}

/* GAME.BIN 0x800A8764 FallEffect13Update(racer, effect): control state (StateGet, slot = u16 +822) other than 17: the word +4 of the effect = 0, v0 = the state.
 * In 17, with the signed flag byte +278 at 0 or 1 (any other value: v0 = 1, nothing more): when the word +268 holds a node holder, its node [+4] gets NodeSetRotation
 * (1024, 0, the s16 +194), NodeSetScale(the words +44 / +48 / +52 of the instance [racer+740]) and NodeSetPosition(the words +284 / +288 and +292 + the s16 +210)
 * (the holder is read again for each). Then, with the word +204 still 0: flag 0 starts the s16 tween +200 from the s16 +210 to 0 in 500 ms (curve 0, a = 4) and sets
 * the flag to 1 (v0 = 1); flag 1 stops the tween +184 (TweenStop, v0 = 0). With +204 set: v0 = that word. `sp` is the caller's (NodeSetScale builds its vector in
 * its own frame). Declines (nothing written) where NodeSetScale does (PGXP on) or NodeSetRotation does (FixMul 6021). */
int mmr_fall_effect13_update(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t effect, uint32_t* v0)
{
    uint32_t state = mmr_state_get(g, MMR_RACE_STATE_CTX, g->read_half(racer + 822u)), flag, n, inst, x, y, z, r, w;
    if (state != 17u) {
        g->write_word(effect + 4u, 0u);
        *v0 = state;
        return 1;
    }
    flag = sext8(g->read_byte(effect + 278u));
    if (flag != 0u && flag != 1u) {
        *v0 = 1u;
        return 1;
    }
    n = g->read_word(effect + 268u);
    if (n != 0u) {
        if (!gte_usable(g))
            return 0;
        if (!mmr_node_set_rotation(g, n + 4u, 1024u, 0u, sext16(g->read_half(effect + 194u)), &r))
            return 0;
        inst = g->read_word(racer + 740u);
        n = g->read_word(effect + 268u);
        x = g->read_word(inst + 44u);
        y = g->read_word(inst + 48u);
        z = g->read_word(inst + 52u);
        (void)mmr_node_set_scale(g, sp - 48u, n + 4u, x, y, z, &r);
        x = g->read_word(effect + 284u);
        y = g->read_word(effect + 288u);
        n = g->read_word(effect + 268u);
        w = sext16(g->read_half(effect + 210u));
        z = g->read_word(effect + 292u) + w;
        (void)mmr_node_set_position(g, n + 4u, x, y, z);
    }
    w = g->read_word(effect + 204u);
    if (w != 0u) {
        *v0 = w;
        return 1;
    }
    if (flag == 0u) {
        (void)mmr_tween_start16(g, effect + 200u, sext16(g->read_half(effect + 210u)), 0u, 500u, 0u, 4u, 0u);
        g->write_byte(effect + 278u, 1u);
        *v0 = 1u;
    } else {
        mmr_tween_stop(g, effect + 184u);
        *v0 = 0u;
    }
    return 1;
}

/* GAME.BIN 0x800AC940 FallBurnEffectStart(racer, effect): effect 12 start: the half +250 = 80, the byte +278 = 0, RacerSetShading(racer, 32), the half +80 of the node
 * [racer+780] gets bit 1, the word +804 of the racer loses bit 0, and when RacerPartNode(racer, 1) has a node whose pointer +8 is set, the half +80 there gets bit 1
 * too. Then the colour tweens +112 from (31, 31, 31) to (0, 0, 0) in 250 ms and +132 from (31, 0, 0) to (1, 0, 0) in 850 ms (curve 0), the two colours built in
 * the frame (sp - 64 + 32 and + 40). v0 = the second ColorTweenStart's. Declines (every store undone) where RacerSetShading does (a node list that never ends). */
int mmr_fall_burn_effect_start(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t effect, uint32_t* v0)
{
    const MmrGuest* lg = b15_logging_guest(g);
    uint32_t hsp = sp - 64u, node, part, m;
    lg->write_half(effect + 250u, 80u);
    lg->write_byte(effect + 278u, 0u);
    if (!mmr_racer_set_shading(lg, racer, 32u)) {
        b13_undo(g);
        return 0;
    }
    node = g->read_word(racer + 780u);
    g->write_half(node + 80u, (uint16_t)(g->read_half(node + 80u) | 0x2u));
    g->write_word(racer + 804u, g->read_word(racer + 804u) & 0xFFFFFFFEu);
    part = mmr_racer_part_node(g, racer, 1u);
    if (part != 0u) {
        m = g->read_word(part + 8u);
        if (m != 0u)
            g->write_half(m + 80u, (uint16_t)(g->read_half(m + 80u) | 0x2u));
    }
    g->write_byte(hsp + 32u, 31u);
    g->write_byte(hsp + 33u, 31u);
    g->write_byte(hsp + 34u, 31u);
    g->write_byte(hsp + 40u, 0u);
    g->write_byte(hsp + 41u, 0u);
    g->write_byte(hsp + 42u, 0u);
    (void)mmr_color_tween_start(g, effect + 112u, hsp + 32u, hsp + 40u, 250u, 0u, 0u, 0u);
    g->write_byte(hsp + 32u, 31u);
    g->write_byte(hsp + 33u, 0u);
    g->write_byte(hsp + 34u, 0u);
    g->write_byte(hsp + 40u, 1u);
    g->write_byte(hsp + 41u, 0u);
    g->write_byte(hsp + 42u, 0u);
    *v0 = mmr_color_tween_start(g, effect + 132u, hsp + 32u, hsp + 40u, 850u, 0u, 0u, 0u);
    return 1;
}

/* GAME.BIN 0x800AC2B0 ReentryAuraEffectStart(_, effect): effect 7 start: the bytes +278 and +279 = 0, the colour tweens +72 = (64, 64, 64) and +92 = (96, 96, 96)
 * (ColorTweenSet), the size tween +216 set to 81, the s16 tween +200 from 0 to -307 in 300 ms (curve 2, a = 1) and +152 from 0 to 4096 in 1500 ms (curve 1).
 * v0 = the last TweenStart16's. Cannot decline. */
int mmr_reentry_aura_effect_start(const MmrGuest* g, uint32_t sp, uint32_t effect, uint32_t* v0)
{
    uint32_t hsp = sp - 56u;
    g->write_byte(effect + 278u, 0u);
    g->write_byte(effect + 279u, 0u);
    (void)b21b_color_set(g, hsp, effect + 72u, 64u, 64u, 64u);
    (void)b21b_color_set(g, hsp, effect + 92u, 96u, 96u, 96u);
    (void)mmr_tween_set16(g, effect + 216u, 81u);
    (void)mmr_tween_start16(g, effect + 200u, 0u, (uint32_t)-307, 300u, 2u, 1u, 0u);
    *v0 = mmr_tween_start16(g, effect + 152u, 0u, 4096u, 1500u, 1u, 0u, 0u);
    return 1;
}

/* GAME.BIN 0x800AC36C ReentryAuraEffectUpdate(racer, effect): effect 7 update: the racer layer byte +952 is copied to the byte +256 of the effect; the word +4 = 0
 * (the end) when the control state (StateGet, slot = u16 +822) is outside 7 .. 11 (signed). The signed byte +279 counts down to 1 (it becomes 4 from 0 or a
 * negative value). Then the signed flag byte +278: 0 waits for the free clock (ClockNow(1)) to reach the signed word +652 of the racer (v0 = 1 before), then both
 * colour tweens +72 and +92 fade from their current colour (+80 / +100) to black in 300 ms and the flag is incremented (v0 = the new flag); 1 ends the effect
 * (+4 = 0) when the word +76 is 0 (v0 = that word); any other flag: v0 = 1. `sp` is the caller's. Cannot decline. */
int mmr_reentry_aura_effect_update(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t effect, uint32_t* v0)
{
    uint32_t hsp = sp - 56u, state, d, flag, now, w;
    g->write_byte(effect + 256u, (uint8_t)g->read_byte(racer + 952u));
    state = mmr_state_get(g, MMR_RACE_STATE_CTX, g->read_half(racer + 822u));
    if ((int32_t)state >= 12 || (int32_t)state < 7)
        g->write_word(effect + 4u, 0u);
    d = sext8(g->read_byte(effect + 279u));
    w = g->read_byte(effect + 279u);
    g->write_byte(effect + 279u, (int32_t)d > 0 ? (uint8_t)(w - 1u) : 4u);
    flag = sext8(g->read_byte(effect + 278u));
    if (flag == 0u) {
        (void)mmr_clock_now(g, 1u, &now);
        if ((int32_t)now < (int32_t)g->read_word(racer + 652u)) {
            *v0 = 1u;
            return 1;
        }
        g->write_byte(hsp + 32u, 0u);
        g->write_byte(hsp + 33u, 0u);
        g->write_byte(hsp + 34u, 0u);
        (void)mmr_color_tween_start(g, effect + 72u, effect + 80u, hsp + 32u, 300u, 0u, 0u, 0u);
        (void)mmr_color_tween_start(g, effect + 92u, effect + 100u, hsp + 32u, 300u, 0u, 0u, 0u);
        w = g->read_byte(effect + 278u) + 1u;
        g->write_byte(effect + 278u, (uint8_t)w);
        *v0 = w;
    } else if (flag == 1u) {
        w = g->read_word(effect + 76u);
        if (w == 0u)
            g->write_word(effect + 4u, 0u);
        *v0 = w;
    } else {
        *v0 = 1u;
    }
    return 1;
}

/* ---- Batch 22 22a: the racer state exit handlers State15Exit, State16Exit, State17Exit, State21Exit, State25Exit, State26Exit, State27Exit,
 * State28Exit ----
 * GAME.BIN, reached through the racer state table like the batch 18b exits: (ctx, slot), the racer is [0x800682C8 + 4 * slot]. Each clears bits of the
 * racer's flag words +0x31C / +0x320 / +0x324, most then restart the idle animation (AnimPlay on the animator [racer + 0x2E4]) and hand back to
 * RacerSetMoveMode when bit 0 of +0x31C is set. State16Exit and State27Exit first ask StatePending(ctx, slot) and stop at 17 (v0 = 17). None of the eight can
 * decline: the callees (AnimPlay, RacerSetMoveMode, RacerStopMotion, RacerSpinClear, StatePending) cannot and the originals hold no trap or break. The
 * order of the loads and stores is the original's; the dead frame (ra, s0) is not reproduced. ---- */

/* [racer + 0x31C] &= ~(bits 24, 23, 19), stored (State25Exit .. State28Exit). */
static void state22_clear_flags_24_23_19(const MmrGuest* g, uint32_t racer)
{
    uint32_t w = g->read_word(racer + 0x31Cu);
    g->write_word(racer + 0x31Cu, w & 0xFEFFFFFFu & 0xFF7FFFFFu & 0xFFF7FFFFu);
}

/* GAME.BIN 0x800B3390 State15Exit(ctx, slot): [racer + 0x31C] &= ~(bits 19, 20, 22); [racer + 0x320] &= ~bit 17; v0 = the new +0x31C word. */
uint32_t mmr_state15_exit(const MmrGuest* g, uint32_t slot)
{
    uint32_t racer = racer_of_slot(g, slot);
    uint32_t w = g->read_word(racer + 0x31Cu) & 0xFFEFFFFFu & 0xFFBFFFFFu & 0xFFF7FFFFu;
    uint32_t w2 = g->read_word(racer + 0x320u);
    g->write_word(racer + 0x31Cu, w);
    g->write_word(racer + 0x320u, w2 & 0xFFFDFFFFu);
    return w;
}

/* GAME.BIN 0x800B2BD8 State16Exit(ctx, slot): [racer + 0x31C] &= ~(bits 8, 24, 23); StatePending(ctx, slot) = 17: v0 = 17, nothing more; else AnimPlay on the
 * animator [racer + 0x2E4], then RacerSetMoveMode(racer, 1) when bit 0 of +0x31C (read again) is set. v0 = 17, 4096 or 0. */
uint32_t mmr_state16_exit(const MmrGuest* g, uint32_t ctx, uint32_t slot)
{
    uint32_t racer = racer_of_slot(g, slot);
    uint32_t w = g->read_word(racer + 0x31Cu);
    uint32_t pending;
    g->write_word(racer + 0x31Cu, w & 0xFFFFFEFFu & 0xFEFFFFFFu & 0xFF7FFFFFu);
    pending = mmr_state_pending(g, ctx, slot);
    if (pending == 17u)
        return 17u;
    (void)racer_idle_anim_play(g, g->read_word(racer + 0x2E4u));
    return racer_restore_move_mode_if_flag(g, racer);
}

/* GAME.BIN 0x800B33E8 State17Exit(ctx, slot): [racer + 0x31C] &= ~(bits 8, 24, 23) (the word +0x3B4 is read before this store); when that word is 12: AnimPlay on
 * the animator [racer + 0x2E4]; then +0x3B4 = 0 and [racer + 0x320] &= ~bit 23. v0 = the new +0x320 word. */
uint32_t mmr_state17_exit(const MmrGuest* g, uint32_t slot)
{
    uint32_t racer = racer_of_slot(g, slot);
    uint32_t w = g->read_word(racer + 0x31Cu);
    uint32_t mode = g->read_word(racer + 0x3B4u);
    uint32_t w2;
    g->write_word(racer + 0x31Cu, w & 0xFFFFFEFFu & 0xFEFFFFFFu & 0xFF7FFFFFu);
    if (mode == 12u)
        (void)racer_idle_anim_play(g, g->read_word(racer + 0x2E4u));
    g->write_word(racer + 0x3B4u, 0u);
    w2 = g->read_word(racer + 0x320u) & 0xFF7FFFFFu;
    g->write_word(racer + 0x320u, w2);
    return w2;
}

/* GAME.BIN 0x800B25E4 State21Exit(ctx, slot): [racer + 0x31C] &= ~(bits 23, 31); [racer + 0x320] &= ~(bits 6, 8); RacerStopMotion(racer); v0 = its v0. */
uint32_t mmr_state21_exit(const MmrGuest* g, uint32_t slot)
{
    uint32_t racer = racer_of_slot(g, slot);
    uint32_t w = g->read_word(racer + 0x31Cu);
    uint32_t w2;
    g->write_word(racer + 0x31Cu, w & 0xFF7FFFFFu & 0x7FFFFFFFu);
    w2 = g->read_word(racer + 0x320u);
    g->write_word(racer + 0x320u, w2 & 0xFFFFFFBFu & 0xFFFFFEFFu);
    return mmr_racer_stop_motion(g, racer);
}

/* GAME.BIN 0x800B26E4 State25Exit(ctx, slot): [racer + 0x31C] &= ~(bits 24, 23, 19); RacerSetMoveMode(racer, 1) when bit 0 of the word read before the store is
 * set; then AnimPlay on the animator [racer + 0x2E4]. v0 = AnimPlay's. */
uint32_t mmr_state25_exit(const MmrGuest* g, uint32_t slot)
{
    uint32_t racer = racer_of_slot(g, slot);
    uint32_t w = g->read_word(racer + 0x31Cu);
    g->write_word(racer + 0x31Cu, w & 0xFEFFFFFFu & 0xFF7FFFFFu & 0xFFF7FFFFu);
    if ((w & 1u) != 0u)
        (void)mmr_racer_set_move_mode(g, racer, 1u);
    return racer_idle_anim_play(g, g->read_word(racer + 0x2E4u));
}

/* GAME.BIN 0x800B2768 State26Exit(ctx, slot): [racer + 0x31C] &= ~(bits 24, 23, 19); [racer + 0x324] &= ~bit 3 (the words +0x324 and +0x31C are read before the
 * second store); RacerSetMoveMode(racer, 1) when bit 0 of +0x31C is set; then AnimPlay on the animator [racer + 0x2E4]. v0 = AnimPlay's. */
uint32_t mmr_state26_exit(const MmrGuest* g, uint32_t slot)
{
    uint32_t racer = racer_of_slot(g, slot);
    uint32_t w4, w3;
    state22_clear_flags_24_23_19(g, racer);
    w4 = g->read_word(racer + 0x324u);
    w3 = g->read_word(racer + 0x31Cu);
    g->write_word(racer + 0x324u, w4 & 0xFFFFFFF7u);
    if ((w3 & 1u) != 0u)
        (void)mmr_racer_set_move_mode(g, racer, 1u);
    return racer_idle_anim_play(g, g->read_word(racer + 0x2E4u));
}

/* GAME.BIN 0x800B2A80 State27Exit(ctx, slot): [racer + 0x31C] &= ~(bits 24, 23, 19); [racer + 0x324] &= ~bit 3; StatePending(ctx, slot) = 17: v0 = 17, nothing
 * more; else RacerSetMoveMode(racer, 1) when bit 0 of +0x31C (read again) is set, then AnimPlay on the animator [racer + 0x2E4]. v0 = 17 or AnimPlay's. */
uint32_t mmr_state27_exit(const MmrGuest* g, uint32_t ctx, uint32_t slot)
{
    uint32_t racer = racer_of_slot(g, slot);
    state22_clear_flags_24_23_19(g, racer);
    g->write_word(racer + 0x324u, g->read_word(racer + 0x324u) & 0xFFFFFFF7u);
    if (mmr_state_pending(g, ctx, slot) == 17u)
        return 17u;
    if ((g->read_word(racer + 0x31Cu) & 1u) != 0u)
        (void)mmr_racer_set_move_mode(g, racer, 1u);
    return racer_idle_anim_play(g, g->read_word(racer + 0x2E4u));
}

/* GAME.BIN 0x800B29EC State28Exit(ctx, slot): [racer + 0x31C] &= ~(bits 24, 23, 19); RacerSpinClear(racer); AnimPlay on the animator [racer + 0x2E4]; then
 * RacerSetMoveMode(racer, 1) when bit 0 of +0x31C (read again) is set. v0 = 4096 or 0. */
uint32_t mmr_state28_exit(const MmrGuest* g, uint32_t slot)
{
    uint32_t racer = racer_of_slot(g, slot);
    state22_clear_flags_24_23_19(g, racer);
    (void)mmr_racer_spin_clear(g, racer);
    (void)racer_idle_anim_play(g, g->read_word(racer + 0x2E4u));
    return racer_restore_move_mode_if_flag(g, racer);
}

/* ---- Batch 22 22b: the racer state exit handlers State29Exit, State30Exit, State31Exit, State32Exit, State35Exit, State36Exit, State37Exit,
 * State38Exit ----
 * GAME.BIN, reached through the racer state table like the 22a exits: (ctx, slot), the racer is [0x800682C8 + 4 * slot]. Each clears bits of the racer's
 * flag words +0x31C / +0x324; all but State35Exit then restart the idle animation (AnimPlay on the animator [racer + 0x2E4]) and hand back to
 * RacerSetMoveMode when bit 0 of +0x31C is set (v0 = 4096 or 0, the last test result, not AnimPlay's). State30Exit, State31Exit, State32Exit and
 * State37Exit are the same code word for word and share one body. State36Exit asks StatePending(ctx, slot) three times. None of the eight can decline:
 * the callees (AnimPlay, RacerSetMoveMode, StatePending) cannot and the originals hold no trap or break. The order of the loads and stores is the
 * original's; the dead frame (ra, s0..s3) is not reproduced. ---- */

/* The idle animation restart that ends State29Exit, State30Exit .. State32Exit, State37Exit and State38Exit: [racer + 0x31C] &= ~(bits 24, 23) (and bit 19
 * when `also19`), stored; AnimPlay on the animator [racer + 0x2E4]; RacerSetMoveMode(racer, 1) when bit 0 of +0x31C (read again) is set. v0 = 4096 or 0. */
static uint32_t state22b_clear_and_restart(const MmrGuest* g, uint32_t racer, int also19)
{
    uint32_t w = g->read_word(racer + 0x31Cu) & 0xFEFFFFFFu & 0xFF7FFFFFu;
    if (also19)
        w &= 0xFFF7FFFFu;
    g->write_word(racer + 0x31Cu, w);
    (void)racer_idle_anim_play(g, g->read_word(racer + 0x2E4u));
    return racer_restore_move_mode_if_flag(g, racer);
}

/* GAME.BIN 0x800B2918 State29Exit(ctx, slot): [racer + 0x31C] &= ~(bits 24, 23); AnimPlay on the animator [racer + 0x2E4]; RacerSetMoveMode(racer, 1) when
 * bit 0 of +0x31C (read again) is set. v0 = 4096 or 0. */
uint32_t mmr_state29_exit(const MmrGuest* g, uint32_t slot)
{
    return state22b_clear_and_restart(g, racer_of_slot(g, slot), 0);
}

/* GAME.BIN 0x800B2800 State30Exit(ctx, slot), 0x800B2D10 State31Exit, 0x800B288C State32Exit, 0x800B2EA4 State37Exit (identical code):
 * [racer + 0x31C] &= ~(bits 24, 23, 19); AnimPlay on the animator [racer + 0x2E4]; RacerSetMoveMode(racer, 1) when bit 0 of +0x31C (read again) is set.
 * v0 = 4096 or 0. */
uint32_t mmr_state30_exit(const MmrGuest* g, uint32_t slot)
{
    return state22b_clear_and_restart(g, racer_of_slot(g, slot), 1);
}

uint32_t mmr_state31_exit(const MmrGuest* g, uint32_t slot)
{
    return state22b_clear_and_restart(g, racer_of_slot(g, slot), 1);
}

uint32_t mmr_state32_exit(const MmrGuest* g, uint32_t slot)
{
    return state22b_clear_and_restart(g, racer_of_slot(g, slot), 1);
}

uint32_t mmr_state37_exit(const MmrGuest* g, uint32_t slot)
{
    return state22b_clear_and_restart(g, racer_of_slot(g, slot), 1);
}

/* GAME.BIN 0x800B2CCC State35Exit(ctx, slot): [racer + 0x31C] &= ~(bits 19, 21, 22); leaf; v0 = the new +0x31C word. */
uint32_t mmr_state35_exit(const MmrGuest* g, uint32_t slot)
{
    uint32_t racer = racer_of_slot(g, slot);
    uint32_t w = g->read_word(racer + 0x31Cu) & 0xFFF7FFFFu & 0xFFDFFFFFu & 0xFFBFFFFFu;
    g->write_word(racer + 0x31Cu, w);
    return w;
}

/* GAME.BIN 0x800B2D9C State36Exit(ctx, slot): [racer + 0x31C] &= ~(bits 24, 19); [racer + 0x324] &= ~(bits 1, 3); then StatePending(ctx, slot): when it is not
 * 17, [racer + 0x31C] (read again) &= ~bit 23; StatePending again: 37 -> v0 = 37, nothing more; StatePending a third time: 17 -> v0 = 17, nothing more;
 * else AnimPlay on the animator [racer + 0x2E4] and RacerSetMoveMode(racer, 1) when bit 0 of +0x31C (read again) is set. v0 = 37, 17, 4096 or 0. */
uint32_t mmr_state36_exit(const MmrGuest* g, uint32_t ctx, uint32_t slot)
{
    uint32_t racer = racer_of_slot(g, slot);
    uint32_t w = g->read_word(racer + 0x31Cu) & 0xFEFFFFFFu & 0xFFF7FFFFu;
    uint32_t w4;
    g->write_word(racer + 0x31Cu, w);
    w4 = g->read_word(racer + 0x324u) & 0xFFFFFFFDu & 0xFFFFFFF7u;
    g->write_word(racer + 0x324u, w4);
    if (mmr_state_pending(g, ctx, slot) != 17u)
        g->write_word(racer + 0x31Cu, g->read_word(racer + 0x31Cu) & 0xFF7FFFFFu);
    if (mmr_state_pending(g, ctx, slot) == 37u)
        return 37u;
    if (mmr_state_pending(g, ctx, slot) == 17u)
        return 17u;
    (void)racer_idle_anim_play(g, g->read_word(racer + 0x2E4u));
    return racer_restore_move_mode_if_flag(g, racer);
}

/* GAME.BIN 0x800B2F30 State38Exit(ctx, slot): [racer + 0x31C] &= ~(bits 24, 23); [racer + 0x324] &= ~bit 3 (read after the first store); AnimPlay on the
 * animator [racer + 0x2E4]; RacerSetMoveMode(racer, 1) when bit 0 of +0x31C (read again) is set. v0 = 4096 or 0. */
uint32_t mmr_state38_exit(const MmrGuest* g, uint32_t slot)
{
    uint32_t racer = racer_of_slot(g, slot);
    g->write_word(racer + 0x31Cu, g->read_word(racer + 0x31Cu) & 0xFF7FFFFFu & 0xFEFFFFFFu);
    g->write_word(racer + 0x324u, g->read_word(racer + 0x324u) & 0xFFFFFFF7u);
    (void)racer_idle_anim_play(g, g->read_word(racer + 0x2E4u));
    return racer_restore_move_mode_if_flag(g, racer);
}

/* ---- Batch 22 22c: engine functions: PadButtonsToActions, FrameDeltaTicks, VSyncPadScan, SetOtWindow, CircuitCellsAll ----
 * All EXE. PadButtonsToActions (called by PadsUpdate with the player, the control map and the button word), FrameDeltaTicks (ObjectsDraw), SetOtWindow
 * (the race screen set-up and PRERACE.BIN) and CircuitCellsAll (the circuit draw loop) are plain calls. VSyncPadScan is not an interrupt callback: its
 * address is stored by 0x8004D9B8 in 0x80069674 and 0x8004D8B8 calls it with `jalr` from an ordinary polling loop that reads only its v0 (s0 = v0, then
 * s0 & [0x80069678]), so the override is consulted like any other call. The order of the loads and stores is the original's. The dead frames (ra, s0,
 * s1) and the caller-saved scratch registers are not reproduced (no caller reads them; livecheck22c.py). ---- */
#define MMR_B22C_ACTIONS     0x800763C8u   /* 21 bytes of actions per player */
#define MMR_B22C_ANALOG_FLAG 0x800657ECu   /* byte per player: analog sticks drive the action bytes */
#define MMR_B22C_FRAME_PREV  0x80064DD4u   /* ClockNow(1) of the previous call of FrameDeltaTicks */
#define MMR_B22C_OT_BASE     0x8007924Cu   /* ordering table base pointer */
#define MMR_B22C_OT_WORDS    0x80064C48u   /* window: first entry, byte length, last entry offset (words), then the halves */
#define MMR_B22C_CELL_COUNT  0x80075070u   /* visible cell lists: count */
#define MMR_B22C_CELL_LISTS  0x800750D4u   /* visible cell lists: pointers */

/* One digital button of PadButtonsToActions: the action byte at [map + off] + the player's record is 127 when the bit is held, else 0. */
static void b22c_action_digital(const MmrGuest* g, uint32_t rec, uint32_t map, uint32_t off, uint32_t buttons, uint32_t bit)
{
    uint32_t cell = g->read_word(map + off) + rec;
    g->write_byte(cell, (buttons & bit) != 0u ? 127u : 0u);
}

/* One analog-driven direction: the byte there (signed) is pushed 24 further in the direction while the button is held (clamped to -128 / 127), and
 * with the button released the dead zone of 42 is taken off it (anything inside it, and on the other side of zero, is kept as it is, inside it is 0). */
static void b22c_action_analog(const MmrGuest* g, uint32_t rec, uint32_t map, uint32_t off, uint32_t buttons, uint32_t bit, int negative)
{
    uint32_t cell = g->read_word(map + off) + rec;
    int32_t a = (int8_t)g->read_byte(cell);
    int32_t v;
    if (negative) {
        if ((buttons & bit) != 0u)
            v = a < -103 ? -128 : a - 24;
        else if (a >= 0)
            v = a;
        else
            v = a < -42 ? a + 42 : 0;
    } else {
        if ((buttons & bit) != 0u)
            v = a < 103 ? a + 24 : 127;
        else if (a <= 0)
            v = a;
        else
            v = a < 43 ? 0 : a - 42;
    }
    g->write_byte(cell, (uint8_t)v);
}

/* EXE 0x8002D1D8 PadButtonsToActions(player, map, buttons): rec = 0x800763C8 + 21 * (player & 0xFFFF). Map 0: nothing at all (v0 left). Else the 12
 * digital buttons 0x1 -> map+32, 0x8 -> +36, 0x1000 -> +24, 0x2000 -> +20, 0x800 -> +48, 0x200 -> +52, 0x400 -> +40, 0x100 -> +44, 0x10 -> +8,
 * 0x40 -> +12, 0x2 -> +72, 0x4 -> +76, each a store of 127 / 0 at [map + off] + rec; then the four direction buttons 0x80 -> +0, 0x20 -> +4,
 * 0x4000 -> +28, 0x8000 -> +16 either the same way (byte 0x800657EC[player] zero) or as the analog push above; at last rec[0] = 127. v0 = rec.
 * Returns 0 when the map is not word aligned (the first `lw` of the original takes an address error: declined), 2 for map 0 (v0 left as the caller had it),
 * else 1 with *v0 = rec. */
int mmr_pad_buttons_to_actions(const MmrGuest* g, uint32_t player, uint32_t map, uint32_t buttons, uint32_t* v0)
{
    uint32_t p = player & 0xFFFFu, rec = MMR_B22C_ACTIONS + 21u * p;
    int analog;
    if (map == 0u)
        return 2;
    if ((map & 3u) != 0u)
        return 0;
    b22c_action_digital(g, rec, map, 32u, buttons, 0x1u);
    b22c_action_digital(g, rec, map, 36u, buttons, 0x8u);
    b22c_action_digital(g, rec, map, 24u, buttons, 0x1000u);
    b22c_action_digital(g, rec, map, 20u, buttons, 0x2000u);
    b22c_action_digital(g, rec, map, 48u, buttons, 0x800u);
    b22c_action_digital(g, rec, map, 52u, buttons, 0x200u);
    b22c_action_digital(g, rec, map, 40u, buttons, 0x400u);
    b22c_action_digital(g, rec, map, 44u, buttons, 0x100u);
    b22c_action_digital(g, rec, map, 8u, buttons, 0x10u);
    b22c_action_digital(g, rec, map, 12u, buttons, 0x40u);
    b22c_action_digital(g, rec, map, 72u, buttons, 0x2u);
    b22c_action_digital(g, rec, map, 76u, buttons, 0x4u);
    analog = g->read_byte(MMR_B22C_ANALOG_FLAG + p) != 0u;
    if (analog) {
        b22c_action_analog(g, rec, map, 0u, buttons, 0x80u, 1);
        b22c_action_analog(g, rec, map, 4u, buttons, 0x20u, 0);
        b22c_action_analog(g, rec, map, 28u, buttons, 0x4000u, 1);
        b22c_action_analog(g, rec, map, 16u, buttons, 0x8000u, 0);
    } else {
        b22c_action_digital(g, rec, map, 0u, buttons, 0x80u);
        b22c_action_digital(g, rec, map, 4u, buttons, 0x20u);
        b22c_action_digital(g, rec, map, 28u, buttons, 0x4000u);
        b22c_action_digital(g, rec, map, 16u, buttons, 0x8000u);
    }
    g->write_byte(rec, 127u);
    *v0 = rec;
    return 1;
}

/* EXE 0x800241E4 FrameDeltaTicks(): now = ClockNow(1); prev = [0x80064DD4]; v0 = FixDiv((now - prev) << 12, 0x14000) >> 12 (arithmetic) and [0x80064DD4]
 * = now (stored after the divide). Cannot decline (clock 1, divisor 0x14000). */
uint32_t mmr_frame_delta_ticks(const MmrGuest* g)
{
    uint32_t now = 0u, prev, q = 0u;
    (void)mmr_clock_now(g, 1u, &now);
    prev = g->read_word(MMR_B22C_FRAME_PREV);
    (void)mmr_fix_div((now - prev) << 12, 0x14000u, &q);
    g->write_word(MMR_B22C_FRAME_PREV, now);
    return (uint32_t)((int32_t)q >> 12);
}

/* EXE 0x80047294 VSyncPadScan(): PadsScan, then held = PadButtonsGet(0, 0) and edge = PadButtonsGet(0, 0xFFFF); v0 = edge << 16 | held (low 16 bits). */
uint32_t mmr_vsync_pad_scan(const MmrGuest* g)
{
    uint32_t held, edge;
    (void)mmr_pads_scan(g);
    held = mmr_pad_buttons_get(g, 0u, 0u);
    edge = mmr_pad_buttons_get(g, 0u, 0xFFFFu);
    return (edge << 16) | (held & 0xFFFFu);
}

/* EXE 0x8001FF80 SetOtWindow(start, size): ordering table window: halves 0x80064C54 = start, 0x80064C58 = size >> 3 (arithmetic), 0x80064C56 = size - 1; words
 * 0x80064C48 = [0x8007924C] + 4 start, 0x80064C4C = (size >> 3) * 4, 0x80064C50 = (size - 1) * 4, in that order. v0 untouched. The original adds with `add` / `addi`
 * (the base plus 4 start, and size - 1): when either overflows as a signed 32-bit number it takes an arithmetic overflow exception (the second one after two
 * stores). Declines (returns 0, nothing written) on those inputs; 1 = done. */
int mmr_set_ot_window(const MmrGuest* g, uint32_t start, uint32_t size)
{
    uint32_t base = g->read_word(MMR_B22C_OT_BASE), step = start << 2, first = base + step;
    uint32_t eighth = (uint32_t)((int32_t)size >> 3), last = size - 1u;
    if ((((base ^ first) & (step ^ first)) & 0x80000000u) != 0u)
        return 0;                                    /* add t0,t0,t9 overflows */
    if (size == 0x80000000u)
        return 0;                                    /* addi t2,a1,-1 overflows */
    g->write_half(MMR_B22C_OT_WORDS + 0xCu, (uint16_t)start);
    g->write_half(MMR_B22C_OT_WORDS + 0x10u, (uint16_t)eighth);
    g->write_half(MMR_B22C_OT_WORDS + 0xEu, (uint16_t)last);
    g->write_word(MMR_B22C_OT_WORDS, first);
    g->write_word(MMR_B22C_OT_WORDS + 4u, eighth << 2);
    g->write_word(MMR_B22C_OT_WORDS + 8u, last << 2);
    return 1;
}

/* EXE 0x80028044 CircuitCellsAll(block): left = ([block+20] * [block+16]) * 4 bytes of coarse cell list at p = [block+24]. While left > 0 and the count
 * [0x80075070] is below 1024 (signed): the word at p; p += 4; left -= 4; a negative word (a list pointer) is stored at 0x800750D4 + 4 count and the count
 * becomes count + 1; a non-negative word is a run of that many bytes to skip: p += word & ~3, left -= word. v0 as the original leaves it: [block+16] when
 * nothing runs, 0 when the count stops the walk, else count + 1 (a push) or word & ~3 (a skip) of the last step. Declines (0) a block or a list pointer that is
 * not word aligned (the `lw` of the original takes an address error; no store has happened by then). */
int mmr_circuit_cells_all(const MmrGuest* g, uint32_t block, uint32_t* v0)
{
    uint32_t w, h, p, left, count, word;
    if ((block & 3u) != 0u)
        return 0;
    w = g->read_word(block + 20u);
    h = g->read_word(block + 16u);
    p = g->read_word(block + 24u);
    left = (w * h) << 2;
    *v0 = h;
    if ((int32_t)left <= 0)
        return 1;
    for (;;) {
        count = g->read_word(MMR_B22C_CELL_COUNT);
        if ((int32_t)count >= 1024) {
            *v0 = 0u;
            return 1;
        }
        if ((p & 3u) != 0u)
            return 0;
        word = g->read_word(p);
        p += 4u;
        left -= 4u;
        if ((int32_t)word < 0) {
            g->write_word(MMR_B22C_CELL_LISTS + (count << 2), word);
            *v0 = count + 1u;
            g->write_word(MMR_B22C_CELL_COUNT, count + 1u);
        } else {
            p += word & ~3u;
            left -= word;
            *v0 = word & ~3u;
        }
        if ((int32_t)left <= 0)
            return 1;
    }
}

/* ---- Batch 23 23a: the racer state exit handlers State23Exit, State39Exit, State41Exit, State43Exit, State44Exit, State46Exit, State47Exit,
 * State49Exit ----
 * GAME.BIN, reached through the racer state table like the 22a / 22b exits: (ctx, slot), the racer is [0x800682C8 + 4 * slot]. State39Exit is State27Exit
 * word for word, State44Exit is State30Exit (another register allocation and schedule), State47Exit and State49Exit are State35Exit; they share those bodies. State43Exit and State46Exit are the same
 * code and share one new body. State23Exit leaves the slide zone (+0x31C, +0x320, flag 2 of the object at +0x30C, then animation 12, or animations 5
 * and track 2). None of the eight can decline: the callees (AnimPlay, AnimSetTrack, RacerSetMoveMode, StatePending, PadPortSlotByte) cannot and the
 * originals hold no trap or break. The order of the loads and stores is the original's; the dead frame (ra, s0, s1) is not reproduced. ---- */

/* GAME.BIN 0x800B0F58 State23Exit(ctx, slot): [racer + 0x31C] &= ~0x80C80000 (bits 31, 23, 22, 19); [racer + 0x320] &= ~0x40; flag 2 of the halfword +80 of the
 * object [racer + 0x30C] cleared; PadPortSlotByte(the halfword [racer + 0x336]) (result unused); StatePending(0x800BE434, the halfword [racer + 0x336]) of
 * 50, 51 or 52: AnimPlay(animator [racer + 0x2E4], 12, 0, 25), v0 = its v0; else AnimPlay(.., 5, 0, 25) then AnimSetTrack([racer + 0x2E4] read again, 2, 0),
 * v0 = its v0. Nothing is stored between the three StatePending calls of the original, so they are one here. */
uint32_t mmr_state23_exit(const MmrGuest* g, uint32_t slot)
{
    uint32_t racer = racer_of_slot(g, slot);
    uint32_t obj, pending;
    g->write_word(racer + 0x31Cu, g->read_word(racer + 0x31Cu) & 0x7F37FFFFu);
    g->write_word(racer + 0x320u, g->read_word(racer + 0x320u) & 0xFFFFFFBFu);
    obj = g->read_word(racer + 0x30Cu);
    g->write_half(obj + 80u, (uint16_t)(g->read_half(obj + 80u) & 0xFFFDu));
    (void)mmr_pad_port_slot_byte(g, g->read_half(racer + 0x336u));
    pending = mmr_state_pending(g, 0x800BE434u, g->read_half(racer + 0x336u));
    if (pending == 50u || pending == 51u || pending == 52u)
        return mmr_anim_play(g, g->read_word(racer + 0x2E4u), 12u, 0u, 25u);
    (void)mmr_anim_play(g, g->read_word(racer + 0x2E4u), 5u, 0u, 25u);
    return mmr_anim_set_track(g, g->read_word(racer + 0x2E4u), 2u, 0u);
}

/* GAME.BIN 0x800B2FC0 State39Exit(ctx, slot) = State27Exit word for word (0x800B2A80). */
uint32_t mmr_state39_exit(const MmrGuest* g, uint32_t ctx, uint32_t slot)
{
    return mmr_state27_exit(g, ctx, slot);
}

/* GAME.BIN 0x800B30C0 State41Exit(ctx, slot): [racer + 0x124] = 4096 (stored after the +0x31C word is read); [racer + 0x31C] &= ~(bits 19, 21, 22), stored;
 * leaf; v0 = the new +0x31C word. */
uint32_t mmr_state41_exit(const MmrGuest* g, uint32_t slot)
{
    uint32_t racer = racer_of_slot(g, slot);
    uint32_t w = g->read_word(racer + 0x31Cu) & 0xFFF7FFFFu & 0xFFDFFFFFu & 0xFFBFFFFFu;
    g->write_word(racer + 0x124u, 4096u);
    g->write_word(racer + 0x31Cu, w);
    return w;
}

/* The restart that ends State43Exit and State46Exit: [racer + 0x31C] &= ~(bits 24, 19, 23), stored; [racer + 0x324] &= ~bit 3, stored; AnimPlay on the animator
 * [racer + 0x2E4] (read before the first store); RacerSetMoveMode(racer, 1) when bit 0 of +0x31C (read again) is set. v0 = 4096 or 0. */
static uint32_t state23a_clear_324_and_restart(const MmrGuest* g, uint32_t racer)
{
    uint32_t anim = g->read_word(racer + 0x2E4u);
    g->write_word(racer + 0x31Cu, g->read_word(racer + 0x31Cu) & 0xFEFFFFFFu & 0xFFF7FFFFu & 0xFF7FFFFFu);
    g->write_word(racer + 0x324u, g->read_word(racer + 0x324u) & 0xFFFFFFF7u);
    (void)racer_idle_anim_play(g, anim);
    return racer_restore_move_mode_if_flag(g, racer);
}

/* GAME.BIN 0x800B3184 State43Exit(ctx, slot) and 0x800B3558 State46Exit (identical code). */
uint32_t mmr_state43_exit(const MmrGuest* g, uint32_t slot)
{
    return state23a_clear_324_and_restart(g, racer_of_slot(g, slot));
}

uint32_t mmr_state46_exit(const MmrGuest* g, uint32_t slot)
{
    return state23a_clear_324_and_restart(g, racer_of_slot(g, slot));
}

/* GAME.BIN 0x800B3220 State44Exit(ctx, slot) = State30Exit (0x800B2800), the same code in another schedule. */
uint32_t mmr_state44_exit(const MmrGuest* g, uint32_t slot)
{
    return mmr_state30_exit(g, slot);
}

/* GAME.BIN 0x800B35F4 State47Exit(ctx, slot) and 0x800B347C State49Exit = State35Exit word for word (0x800B2CCC). */
uint32_t mmr_state47_exit(const MmrGuest* g, uint32_t slot)
{
    return mmr_state35_exit(g, slot);
}

uint32_t mmr_state49_exit(const MmrGuest* g, uint32_t slot)
{
    return mmr_state35_exit(g, slot);
}

/* ---- Batch 23 23b: racer and race state handlers of GAME.BIN reached through tables: State14Enter, State15Enter, State33Enter, State2Enter, State1Update,
 * RaceObjType2Draw ----
 * The enter handlers run as (ctx, slot), the racer is [0x800682C8 + 4 * slot]; the race state handlers as (ctx). State14Enter and State15Enter are the same code and
 * share one body. Callees (StateJustEntered, StateFirstOfState, StateElapsed, StateMachineRequest, PadButtonsGet, AnimTrackNext, RacerControlStateLow,
 * ScreenCoverSet, CameraMatrixSet, SphereVisible) are all C already. Declines: State33Enter and State2Enter where StateElapsed does (a clock id of 4 or more:
 * the original reaches the `break` of ClockNow); RaceObjType2Draw where CameraMatrixSet / SphereVisible do (PGXP on, an overflow of the original). The order of
 * the loads and stores is the original's; the dead frame (ra, s0 .. s3) is not reproduced. ---- */

/* The set-bits tail of State14Enter / State15Enter: [racer + 0x31C] |= bits 20, 22, 19 stored, then [racer + 0x320] |= bit 17 stored (loaded after the first
 * store). v0 = the new +0x320 word, or 0 when StateJustEntered(ctx) is 0. */
static uint32_t state23b_enter_set_bits(const MmrGuest* g, uint32_t ctx, uint32_t slot)
{
    uint32_t racer = racer_of_slot(g, slot), w;
    if ((mmr_state_just_entered(g, ctx) & 0xFFu) == 0u)
        return 0u;
    g->write_word(racer + 0x31Cu, g->read_word(racer + 0x31Cu) | 0x00100000u | 0x00400000u | 0x00080000u);
    w = g->read_word(racer + 0x320u) | 0x00020000u;
    g->write_word(racer + 0x320u, w);
    return w;
}

/* GAME.BIN 0x800B139C State14Enter(ctx, slot) and 0x800B21E8 State15Enter (identical code). */
uint32_t mmr_state14_enter(const MmrGuest* g, uint32_t ctx, uint32_t slot)
{
    return state23b_enter_set_bits(g, ctx, slot);
}

uint32_t mmr_state15_enter(const MmrGuest* g, uint32_t ctx, uint32_t slot)
{
    return state23b_enter_set_bits(g, ctx, slot);
}

/* GAME.BIN 0x800B1A14 State33Enter(ctx, slot): when StateJustEntered(ctx): [racer + 0x31C] |= 0x01FA0000 and [racer + 0x320] |= bit 17 (both loaded before
 * either store, +0x31C stored first). Then, with the animator A = [racer + 0x2E4] (the word at racer + 740): A+60 = 27 and the half A+74 = 1: StateElapsed(ctx) not
 * below (signed) the hold word +0x378: AnimTrackNext(A, read again). Then the animation id [[racer + 740] + 60] (read again) outside 26..29: v0 =
 * RacerControlStateLow(racer, 6); inside: v0 = 0. Declines (the two stores put back) where StateElapsed does. */
int mmr_state33_enter(const MmrGuest* g, uint32_t ctx, uint32_t slot, uint32_t* v0)
{
    uint32_t racer = racer_of_slot(g, slot), anim, id;
    uint32_t old1 = 0u, old2 = 0u;
    int stored = 0;
    if ((mmr_state_just_entered(g, ctx) & 0xFFu) != 0u) {
        old1 = g->read_word(racer + 0x31Cu);
        old2 = g->read_word(racer + 0x320u);
        g->write_word(racer + 0x31Cu, old1 | 0x01000000u | 0x00100000u | 0x00200000u | 0x00400000u | 0x00800000u | 0x00020000u | 0x00080000u);
        g->write_word(racer + 0x320u, old2 | 0x00020000u);
        stored = 1;
    }
    anim = g->read_word(racer + 740u);
    if (g->read_word(anim + 60u) == 27u && g->read_half(anim + 74u) == 1u) {
        uint32_t elapsed;
        if (!mmr_state_elapsed(g, ctx, &elapsed)) {
            if (stored) {
                g->write_word(racer + 0x320u, old2);
                g->write_word(racer + 0x31Cu, old1);
            }
            return 0;
        }
        if (!((int32_t)elapsed < (int32_t)g->read_word(racer + 888u)))
            (void)mmr_anim_track_next(g, g->read_word(racer + 740u));
    }
    id = g->read_word(g->read_word(racer + 740u) + 60u);
    if (id >= 30u || id < 26u)
        *v0 = mmr_racer_control_state_low(g, racer, 6u);
    else
        *v0 = 0u;
    return 1;
}

/* GAME.BIN 0x8009B3C4 State2Enter(ctx): v0 = 0x80060000 (a delay-slot lui) unless StateFirstOfState(ctx). G = the race word block 0x80065A0C; time trial = (G[+4] >> 6) & 7 is 3, then the
 * player slot is (G[+8] >> 12) & 15 and the pad port the signed byte G[+48 * slot + 74], else port 9 (all). A pressed button (PadButtonsGet(port, 0) & 0xFFF9) or
 * G[+8] bit 22 (demo): StateMachineRequest(ctx, s, 5, 3) for s = 0 .. [ctx] & 0xFFF - 1 (count re-read each pass), skipping every slot but the player's in a time
 * trial; v0 = 0. No button: time trial: v0 = 3 (nothing else); else StateElapsed(ctx) < 2000 (signed): v0 = 1; else the same loop with event 0, priority 3; v0 = 0.
 * Declines (nothing written yet) where StateElapsed does. */
static void state2_enter_loop(const MmrGuest* g, uint32_t ctx, uint32_t event)
{
    uint32_t s = 0u;
    if ((g->read_word(ctx) & 0xFFFu) == 0u)
        return;
    do {
        if (((g->read_word(0x80065A0Cu + 4u) >> 6) & 7u) != 3u || ((g->read_word(0x80065A0Cu + 8u) >> 12) & 0xFu) == s)
            (void)mmr_state_machine_request(g, ctx, s, event, 3u);
        ++s;
    } while ((int32_t)s < (int32_t)(g->read_word(ctx) & 0xFFFu));
}

int mmr_state2_enter(const MmrGuest* g, uint32_t ctx, uint32_t* v0)
{
    const uint32_t G = 0x80065A0Cu;
    uint32_t port, pressed, elapsed;
    if ((mmr_state_first_of_state(g, ctx) & 0xFFu) == 0u) {
        *v0 = 0x80060000u;                            /* the `lui v0, 0x8006` in the delay slot of the branch */
        return 1;
    }
    if (((g->read_word(G + 4u) >> 6) & 7u) == 3u)
        port = sext8(g->read_byte(G + 48u * ((g->read_word(G + 8u) >> 12) & 0xFu) + 74u));
    else
        port = 9u;
    pressed = (mmr_pad_buttons_get(g, port, 0u) & 0xFFF9u) != 0u;
    if (((g->read_word(G + 8u) >> 22) & 1u) != 0u || pressed) {
        state2_enter_loop(g, ctx, 5u);
        *v0 = 0u;
        return 1;
    }
    if (((g->read_word(G + 4u) >> 6) & 7u) == 3u) {
        *v0 = 3u;
        return 1;
    }
    if (!mmr_state_elapsed(g, ctx, &elapsed))
        return 0;
    if ((int32_t)elapsed < 2000) {
        *v0 = 1u;
        return 1;
    }
    state2_enter_loop(g, ctx, 0u);
    *v0 = 0u;
    return 1;
}

/* GAME.BIN 0x8009C26C State1Update(ctx), `sp` the caller's: when StateFirstOfState(ctx): the colour (c, c, c, 131), c = the byte 0x800C11E0 (read first), is built in the
 * frame (sp - 32 + 16, the bytes stored 131, c, c, c) and ScreenCoverSet(frame + 16) copies it; v0 = ScreenCoverSet's. Else v0 = 0. */
uint32_t mmr_state1_update(const MmrGuest* g, uint32_t sp, uint32_t ctx)
{
    uint32_t f = sp - 32u + 16u, c;
    if ((mmr_state_first_of_state(g, ctx) & 0xFFu) == 0u)
        return 0u;
    c = g->read_byte(0x800C11E0u);
    g->write_byte(f + 3u, 131u);
    g->write_byte(f, (uint8_t)c);
    g->write_byte(f + 1u, (uint8_t)c);
    g->write_byte(f + 2u, (uint8_t)c);
    return mmr_screen_cover_set(g, f);
}

/* GAME.BIN 0x800BB0A4 RaceObjType2Draw(obj), `sp` the caller's: the emitter pointer E = [obj + 76] is read, CameraMatrixSet(0), SphereVisible(the words [obj + 80],
 * +84, +88, radius 819), then the word [E] gets bit 16 set when visible, cleared otherwise; v0 = the stored word. CameraMatrixSet and SphereVisible run with the
 * draw's frame (sp - 32) and share one GTE mark. Declines where either does (PGXP on, an overflow of the original); the words of the matrix local that
 * CameraMatrixSet builds are put back. */
int mmr_race_obj_type2_draw(const MmrGuest* g, uint32_t sp, uint32_t obj, uint32_t* v0)
{
    uint32_t f = sp - 32u, local = f - 56u + 16u, emitter = g->read_word(obj + 76u), saved[8], cm, vis, w, k;
    MmrGuest ng;
    if (!gte_usable(g) || add_overflows(local, 20u) || add_overflows(local + 20u, 20u))   /* the `addi a0, a0, 20` of MatrixScaleByVec on the local */
        return 0;
    for (k = 0u; k < 8u; ++k)
        saved[k] = g->read_word(local + 4u * k);
    gte_mark(g);
    b19b_nested_guest(g, &ng);
    if (!mmr_camera_matrix_set(&ng, f, 0u, &cm) ||
        !mmr_sphere_visible(&ng, f, g->read_word(obj + 80u), g->read_word(obj + 84u), g->read_word(obj + 88u), 819u, &vis)) {
        gte_undo(g);
        for (k = 0u; k < 8u; ++k)
            g->write_word(local + 4u * k, saved[k]);
        return 0;
    }
    w = g->read_word(emitter);
    w = (vis & 0xFFu) != 0u ? (w | 0x10000u) : (w & 0xFFFEFFFFu);
    g->write_word(emitter, w);
    *v0 = w;
    return 1;
}

/* ---- Batch 23 23c: the last emitter presets and hooks, three particle type handlers (EXE) ---------------------------------------------------------
 * EmitterKind17Preset (0x80032334) is one more row of the 19c table (k_emitter_presets, kind 17: min move 40, interval 10, vz -122, flags |= 0x100000, low
 * byte of the count word 0x3; the registers it leaves are those of the other flag-setting kinds): mmr_emitter_preset(g, 17, rec, ...). Kinds 21 and 25 fit
 * neither table (21 clears one flag bit and sets another in ONE store and leaves a2 alone; 25 stores the count word BEFORE the half +0x4E, which then
 * replaces the upper half of that word, and leaves a different set of registers), so they have their own functions. EmitterKind6Hook (0x800325B8) is the
 * post-emission hook of kind 6, called by jalr with a0 = the emitter record after each emission. The three particle handlers are reached through the
 * particle type tables (start 0x80068608, update 0x8006868C): they build a frame on the stack (`sp` is the caller's, the frame is at sp - 56 or sp - 48), whose
 * stores are reproduced (the arguments of the tween starts and the colour bytes); the saved s0 / ra words of the original are dead. None can decline. ---- */

/* EXE 0x800324BC EmitterKind21Preset(rec): half +0x4E = 40 (stored first), word +0x24 = 10, the flag word +0 = (flags & 0xFFEFFFFF) | 0x200000, then the
 * count word +0x4C (read after the half store, which is its upper half) = ((w & ~0xF) | 1) & ~0xF0. Registers left: v0 = 0xFFFFFF0F, v1 = the new count
 * word, a1 = 0x200000; a2 untouched. Cannot decline. */
void mmr_emitter_kind21_preset(const MmrGuest* g, uint32_t rec, uint32_t* v0, uint32_t* v1, uint32_t* a1)
{
    uint32_t w, cnt, fl;
    g->write_half(rec + 78u, 40u);
    w = g->read_word(rec + 76u);
    g->write_word(rec + 36u, 10u);
    fl = (g->read_word(rec) & 0xFFEFFFFFu) | 0x00200000u;
    g->write_word(rec, fl);
    cnt = (((w & 0xFFFFFFF0u) | 1u) & 0xFFFFFF0Fu);
    g->write_word(rec + 76u, cnt);
    *v0 = 0xFFFFFF0Fu;
    *v1 = cnt;
    *a1 = 0x00200000u;
}

/* EXE 0x80032728 EmitterKind25Preset(rec): word +0x24 = 100, then the count word +0x4C = ((w & ~0xF) | 1) & ~0xF0 (read before any other store of the preset),
 * then the half +0x4E = 40 (the upper half of that word, stored AFTER it), then the flag word +0 = flags & 0xFFEFFFFF (read before the count store). Registers
 * left: v0 = 40, v1 = the new flag word, a1 = 0xFFFFFF0F, a2 = 0xFFEFFFFF. Cannot decline. */
void mmr_emitter_kind25_preset(const MmrGuest* g, uint32_t rec, uint32_t* v0, uint32_t* v1, uint32_t* a1, uint32_t* a2)
{
    uint32_t w, cnt, fl;
    g->write_word(rec + 36u, 100u);
    w = g->read_word(rec + 76u);
    fl = g->read_word(rec);
    cnt = (((w & 0xFFFFFFF0u) | 1u) & 0xFFFFFF0Fu);
    g->write_word(rec + 76u, cnt);
    g->write_half(rec + 78u, 40u);
    fl &= 0xFFEFFFFFu;
    g->write_word(rec, fl);
    *v0 = 40u;
    *v1 = fl;
    *a1 = 0xFFFFFF0Fu;
    *a2 = 0xFFEFFFFFu;
}

/* EXE 0x800325B8 EmitterKind6Hook(rec): the post-emission hook of emitter kind 6. The count nibble 8-11 of the word +0x4C is decremented (mod 16) and the word
 * stored; then the half +0x4C is read back and its nibble 0-3 decremented (mod 16) and the word stored again; when bits 8-11 of that word are 0 the flag word +0
 * gets bit 27 set (the one-shot flag). Registers left (reached by jalr): v0 = the new flag word when bits 8-11 reached 0, else the new low nibble; v1 = 0x08000000
 * (the delay slot of the branch sets it on both paths); a0 = 0xFFFFFFF0; a1 = rec. Returns the path: 1 = bits 8-11 non-zero, 2 = the flag was set. Cannot decline. */
int mmr_emitter_kind6_hook(const MmrGuest* g, uint32_t rec, uint32_t* v0, uint32_t* v1, uint32_t* a0, uint32_t* a1)
{
    uint32_t w = g->read_word(rec + 76u), x, low, fl;
    x = (w & 0xFFFFF0FFu) | ((((w >> 8) & 0xFu) - 1u) & 0xFu) << 8;
    g->write_word(rec + 76u, x);
    low = ((g->read_half(rec + 76u) & 0xFu) - 1u) & 0xFu;
    x = (x & 0xFFFFFFF0u) | low;
    g->write_word(rec + 76u, x);
    *v1 = 0x08000000u;
    *a0 = 0xFFFFFFF0u;
    *a1 = rec;
    if ((x & 0x0F00u) != 0u) {
        *v0 = low;
        return 1;
    }
    fl = g->read_word(rec) | 0x08000000u;
    g->write_word(rec, fl);
    *v0 = fl;
    return 2;
}

/* EXE 0x80040C28 ParticleType9Start(p), `sp` the caller's (frame at sp - 56): word +12 = word +40; TweenStart16(p + 116, 16, 49, 800, curve 0) with the stack
 * words +16 / +20 / +24 of the frame stored 0; the colour bytes (32, 32, 32) at frame +32 and (16, 16, 16) at +40; ColorTweenStart(p + 180, frame + 32, frame + 40,
 * 800, 0) with the same three stack words stored 0 again; Tween32Set(p + 200, 130). v0 = Tween32Set's. Cannot decline (ClockNow(1) is valid). */
uint32_t mmr_particle_type9_start(const MmrGuest* g, uint32_t sp, uint32_t p)
{
    uint32_t f = sp - 56u, k;
    g->write_word(p + 12u, g->read_word(p + 40u));
    g->write_word(f + 16u, 0u);
    g->write_word(f + 20u, 0u);
    g->write_word(f + 24u, 0u);
    (void)mmr_tween_start16(g, p + 116u, 16u, 49u, 800u, 0u, 0u, 0u);
    for (k = 0u; k < 3u; ++k)
        g->write_byte(f + 32u + k, 32u);
    for (k = 0u; k < 3u; ++k)
        g->write_byte(f + 40u + k, 16u);
    g->write_word(f + 16u, 0u);
    g->write_word(f + 20u, 0u);
    g->write_word(f + 24u, 0u);
    (void)mmr_color_tween_start(g, p + 180u, f + 32u, f + 40u, 800u, 0u, 0u, 0u);
    return mmr_tween32_set(g, p + 200u, 130u);
}

/* EXE 0x800410A4 ParticleType21Start(p), `sp` the caller's (frame at sp - 48): the flag word +8 |= 0x22000 and word +12 = word +40 (both read before the stores);
 * TweenStart16(p + 116, 16, 49, 800, curve 0) with the stack words of the frame stored 0; the colour bytes (0, 16, 32) at frame +32; ColorTweenSet(p + 180, frame
 * + 32); Tween32Set(p + 200, 130). v0 = Tween32Set's. Cannot decline. */
uint32_t mmr_particle_type21_start(const MmrGuest* g, uint32_t sp, uint32_t p)
{
    uint32_t f = sp - 48u, flags = g->read_word(p + 8u), w40 = g->read_word(p + 40u);
    g->write_word(p + 8u, flags | 0x00022000u);
    g->write_word(p + 12u, w40);
    g->write_word(f + 16u, 0u);
    g->write_word(f + 20u, 0u);
    g->write_word(f + 24u, 0u);
    (void)mmr_tween_start16(g, p + 116u, 16u, 49u, 800u, 0u, 0u, 0u);
    g->write_byte(f + 33u, 16u);
    g->write_byte(f + 32u, 0u);
    g->write_byte(f + 34u, 32u);
    (void)mmr_color_tween_set(g, p + 180u, f + 32u);
    return mmr_tween32_set(g, p + 200u, 130u);
}

/* EXE 0x80040E18 ParticleType28Update(p), `sp` the caller's (frame at sp - 48): when the signed word +4 (the life, ms) is below 201 the colour bytes (0, 0, 0) at frame
 * +32 and the stack words of the frame are stored 0 and ColorTweenStart(p + 180, p + 188, frame + 32, 500, 0) restarts the tween; then in every case the half
 * +102 += 122. v0 = the new half before truncation (the u16 read plus 122). Cannot decline. */
uint32_t mmr_particle_type28_update(const MmrGuest* g, uint32_t sp, uint32_t p)
{
    uint32_t f = sp - 48u, v;
    if ((int32_t)g->read_word(p + 4u) < 201) {
        g->write_byte(f + 32u, 0u);
        g->write_byte(f + 33u, 0u);
        g->write_byte(f + 34u, 0u);
        g->write_word(f + 16u, 0u);
        g->write_word(f + 20u, 0u);
        g->write_word(f + 24u, 0u);
        (void)mmr_color_tween_start(g, p + 180u, p + 188u, f + 32u, 500u, 0u, 0u, 0u);
    }
    v = (uint32_t)g->read_half(p + 102u) + 122u;
    g->write_half(p + 102u, (uint16_t)v);
    return v;
}

/* ---- Batch 24 24a: the chunk handlers Set / Clear of five circuit tables (EXE), reached by jalr through the chunk table 0x800650AC (descriptor +8) of the loader
 * 0x8003C718, which calls handler(a0 = payload, a1 = word +4 of the chunk header, a2 = the end so far) and reads only v0 after the call (a3 = v0 is the end of the
 * chunk, rounded up to 4 and compared with the next header). The Clear functions are also called by jal, one after the other, from the circuit unload at
 * 0x80028F40..0x80028F90; they leave only v0 (and v1, a1 as listed), the argument registers a0..a3 reach the next callee unchanged. None can decline.
 *   chunk 4  0x80029224 FloorDirPatternsSet(records, count)       pointer 0x800652B0, u16 count 0x800652B4, records of 64 bytes
 *   chunk 5  0x800293F8 CameraZonesSet(records, count)            pointer 0x80065348, word count 0x8006534C, records of 8 bytes
 *   chunk 14 0x8002A648 MaterialsSet(records, count)              pointer 0x800655A0, word count 0x800655A4, records of 16 bytes
 *   chunk 20 0x80029300 FloorTriggerPatternsSet(records, count)   pointer 0x80065338, u16 count 0x8006533C, records of 64 bytes
 *   chunk 21 0x8002937C FloorMaterialPatternsSet(records, count)  pointer 0x80065340, u16 count 0x80065344, records of 64 bytes
 * Set returns v0 = the end of the table (records + size * count) and leaves the registers the original leaves through the pointers; Clear stores 0 in the pointer and
 * in the count (the half or the word the Set wrote) and returns v0 (the constant the original's last lui / addiu leaves). ---- */

/* EXE 0x80029224 FloorDirPatternsSet(records, count): half [0x800652B4] = count (low 16 bits), word [0x800652B0] = records; v0 = records + ((count & 0xFFFF) << 6)
 * (the count is masked here, unlike the two other pattern tables); v1 = 0x80060000 (the last lui). a1 is untouched. */
uint32_t mmr_floor_dir_patterns_set(const MmrGuest* g, uint32_t records, uint32_t count, uint32_t* v1)
{
    g->write_half(0x800652B4u, (uint16_t)count);
    g->write_word(0x800652B0u, records);
    *v1 = 0x80060000u;
    return records + ((count & 0xFFFFu) << 6);
}

/* EXE 0x80029244 FloorDirPatternsClear(): word [0x800652B0] = 0, half [0x800652B4] = 0; v0 = 0x80060000. */
uint32_t mmr_floor_dir_patterns_clear(const MmrGuest* g)
{
    g->write_word(0x800652B0u, 0u);
    g->write_half(0x800652B4u, 0u);
    return 0x80060000u;
}

/* EXE 0x800293F8 CameraZonesSet(records, count): word [0x8006534C] = count, word [0x80065348] = records; v0 = records + (count << 3) (all 32 bits of count);
 * a1 = count << 3. */
uint32_t mmr_camera_zones_set(const MmrGuest* g, uint32_t records, uint32_t count, uint32_t* a1)
{
    g->write_word(0x8006534Cu, count);
    g->write_word(0x80065348u, records);
    *a1 = count << 3;
    return records + (count << 3);
}

/* EXE 0x80029414 CameraZonesClear(): word [0x80065348] = 0, word [0x8006534C] = 0; v0 = 0x80060000. */
uint32_t mmr_camera_zones_clear(const MmrGuest* g)
{
    g->write_word(0x80065348u, 0u);
    g->write_word(0x8006534Cu, 0u);
    return 0x80060000u;
}

/* EXE 0x80029300 FloorTriggerPatternsSet(records, count): half [0x8006533C] = count (low 16 bits), word [0x80065338] = records; v0 = records + (count << 6) with
 * all 32 bits of count; a1 = count << 6. */
uint32_t mmr_floor_trigger_patterns_set(const MmrGuest* g, uint32_t records, uint32_t count, uint32_t* a1)
{
    g->write_half(0x8006533Cu, (uint16_t)count);
    g->write_word(0x80065338u, records);
    *a1 = count << 6;
    return records + (count << 6);
}

/* EXE 0x8002931C FloorTriggerPatternsClear(): word [0x80065338] = 0, half [0x8006533C] = 0; v0 = 0x80060000. */
uint32_t mmr_floor_trigger_patterns_clear(const MmrGuest* g)
{
    g->write_word(0x80065338u, 0u);
    g->write_half(0x8006533Cu, 0u);
    return 0x80060000u;
}

/* EXE 0x8002937C FloorMaterialPatternsSet(records, count): half [0x80065344] = count (low 16 bits), word [0x80065340] = records; v0 = records + (count << 6) with
 * all 32 bits of count; a1 = count << 6. */
uint32_t mmr_floor_material_patterns_set(const MmrGuest* g, uint32_t records, uint32_t count, uint32_t* a1)
{
    g->write_half(0x80065344u, (uint16_t)count);
    g->write_word(0x80065340u, records);
    *a1 = count << 6;
    return records + (count << 6);
}

/* EXE 0x80029398 FloorMaterialPatternsClear(): word [0x80065340] = 0, half [0x80065344] = 0; v0 = 0x80060000. */
uint32_t mmr_floor_material_patterns_clear(const MmrGuest* g)
{
    g->write_word(0x80065340u, 0u);
    g->write_half(0x80065344u, 0u);
    return 0x80060000u;
}

/* EXE 0x8002A648 MaterialsSet(records, count): word [0x800655A0] = records, word [0x800655A4] = count; v0 = records + (count << 4) (all 32 bits of count);
 * a1 = count << 4. */
uint32_t mmr_materials_set(const MmrGuest* g, uint32_t records, uint32_t count, uint32_t* a1)
{
    g->write_word(0x800655A0u, records);
    g->write_word(0x800655A4u, count);
    *a1 = count << 4;
    return records + (count << 4);
}

/* EXE 0x8002A664 MaterialsClear(): word [0x800655A0] = 0, word [0x800655A4] = 0; v0 = 0x800655A0 (the address of the pair). */
uint32_t mmr_materials_clear(const MmrGuest* g)
{
    g->write_word(0x800655A0u, 0u);
    g->write_word(0x800655A4u, 0u);
    return 0x800655A0u;
}

/* ---- Batch 24 24b: the chunk handlers Set / Clear of the markers, the racing line and the pickups, and the race tuning record (EXE). Same calling pattern as 24a: the Set
 * handlers are reached by jalr through the chunk table 0x800650AC (descriptor +8) of the loader 0x8003C718, which reads only v0 after the call (a3 = v0, the end of the
 * chunk); the Clear functions and RaceTuningDefault are called by jal, one after the other, from the circuit unload 0x80028F20..0x80028F90 with the argument registers
 * passed on untouched (the delay slot is a nop). None can decline.
 *   chunk 6  0x8002A050 PickupsSet(records, count)       pointer 0x80065444, word count 0x80065448, records of 16 bytes, resets the effect state 0x800761B8..0x800761EC
 *   chunk 9  0x80029474 RacingLineSet(points, count)     pointer 0x80065350, word count 0x80065354, word 0x80065358 = points[0].+12, points of 20 bytes
 *   chunk 11 0x8002A474 MarkersSet(markers, count)       pointer 0x80065570, byte count 0x80065574 (low 8 bits), markers of 20 bytes
 *   chunk 18 0x80029910 RaceTuningLoad(record, words)    pointer 0x80065440, 44 words converted in place by the type bytes at 0x80065414, v0 = record + 176
 * Set returns v0 = the end of the table and leaves the one other register the original clobbers through the pointer; Clear stores 0 in the pointer and the count and
 * returns v0 (the constant the original's last lui / addiu leaves). ---- */

/* EXE 0x8002A474 MarkersSet(markers, count): byte [0x80065574] = count (low 8 bits), word [0x80065570] = markers; v1 = count & 0xFF; v0 = markers + 20 * (count & 0xFF). */
uint32_t mmr_markers_set(const MmrGuest* g, uint32_t markers, uint32_t count, uint32_t* v1)
{
    uint32_t n = count & 0xFFu;
    g->write_byte(0x80065574u, (uint8_t)count);
    g->write_word(0x80065570u, markers);
    *v1 = n;
    return markers + n * 20u;
}

/* EXE 0x8002A49C MarkersClear(): word [0x80065570] = 0, byte [0x80065574] = 0; v0 = 0x80060000. */
uint32_t mmr_markers_clear(const MmrGuest* g)
{
    g->write_word(0x80065570u, 0u);
    g->write_byte(0x80065574u, 0u);
    return 0x80060000u;
}

/* EXE 0x80029474 RacingLineSet(points, count): word [0x80065350] = points, word [0x80065354] = count; when count > 0 (signed) word [0x80065358] = word [points + 12]
 * (read after the two stores) and *v1 gets it; DECLINES (returns 0, writes nothing) when count > 0 and points is not 4-aligned (unaligned lw); v0 = points + 20 * count (all 32 bits; a count <= 0 gives a v0 below points). v1 is left as it was when count <= 0. */
int mmr_racing_line_set(const MmrGuest* g, uint32_t points, uint32_t count, uint32_t* v0, uint32_t* v1)
{
    if ((int32_t)count > 0 && ((points + 12u) & 3u) != 0u)
        return 0;                                       /* the lw of points[0].+12 would raise an address error: decline before any store */
    g->write_word(0x80065350u, points);
    g->write_word(0x80065354u, count);
    if ((int32_t)count > 0) {
        uint32_t w = g->read_word(points + 12u);
        g->write_word(0x80065358u, w);
        *v1 = w;
    }
    *v0 = points + count * 20u;
    return 1;
}

/* EXE 0x800294A8 RacingLineClear(): words [0x80065350], [0x80065354], [0x80065358] = 0; v0 = 0x80060000 (the last lui). */
uint32_t mmr_racing_line_clear(const MmrGuest* g)
{
    g->write_word(0x80065350u, 0u);
    g->write_word(0x80065354u, 0u);
    g->write_word(0x80065358u, 0u);
    return 0x80060000u;
}

/* EXE 0x8002A050 PickupsSet(records, count): word [0x80065444] = records, word [0x80065448] = count; then the two pickup effect slots are reset (the stores in the
 * original's order):
 *   slot 1 at 0x800761BC: word +0 = 0, +4 = 0, +8 = 0, half +12 = 1024, half +14 = 0, half +16 = 0, word 0x800761D0 = 81, bytes 0x800761CE / CF = 0
 *   slot 2 at 0x800761D8: word +0 = 0, +4 = 0, +8 = 0, half +12 = 0,    half +14 = 0, half +16 = 0, word 0x800761EC = 61, byte 0x800761EA = 1, byte 0x800761EB = 0
 * v0 = records + (count << 4) (all 32 bits); *a1 = count << 4; v1 = 1 (the last constant). */
uint32_t mmr_pickups_set(const MmrGuest* g, uint32_t records, uint32_t count, uint32_t* a1, uint32_t* v1)
{
    g->write_word(0x80065444u, records);
    g->write_word(0x80065448u, count);
    g->write_word(0x800761BCu, 0u);
    g->write_half(0x800761C8u, 1024u);
    g->write_word(0x800761C0u, 0u);
    g->write_word(0x800761C4u, 0u);
    g->write_half(0x800761CAu, 0u);
    g->write_half(0x800761CCu, 0u);
    g->write_word(0x800761D0u, 81u);
    g->write_byte(0x800761CEu, 0u);
    g->write_byte(0x800761CFu, 0u);
    g->write_word(0x800761D8u, 0u);
    g->write_word(0x800761DCu, 0u);
    g->write_word(0x800761E0u, 0u);
    g->write_half(0x800761E4u, 0u);
    g->write_half(0x800761E6u, 0u);
    g->write_half(0x800761E8u, 0u);
    g->write_word(0x800761ECu, 61u);
    g->write_byte(0x800761EAu, 1u);
    g->write_byte(0x800761EBu, 0u);
    *a1 = count << 4;
    *v1 = 1u;
    return records + (count << 4);
}

/* EXE 0x8002A0E4 PickupsClear(): word [0x80065444] = 0, word [0x80065448] = 0; v0 = 0x80065444. */
uint32_t mmr_pickups_clear(const MmrGuest* g)
{
    g->write_word(0x80065444u, 0u);
    g->write_word(0x80065448u, 0u);
    return 0x80065444u;
}

/* EXE 0x80027D50 CircuitPointersClear(): words [0x80065050], [0x80065054], [0x80065058] = 0; v0 = 0x80060000. */
uint32_t mmr_circuit_pointers_clear(const MmrGuest* g)
{
    g->write_word(0x80065050u, 0u);
    g->write_word(0x80065054u, 0u);
    g->write_word(0x80065058u, 0u);
    return 0x80060000u;
}

/* EXE 0x800299F8 RaceTuningDefault(): word [0x80065440] = 0x80065364 (the built-in record); v0 = 0x80065364; v1 = 0x80060000. */
uint32_t mmr_race_tuning_default(const MmrGuest* g, uint32_t* v1)
{
    g->write_word(0x80065440u, 0x80065364u);
    *v1 = 0x80060000u;
    return 0x80065364u;
}

/* EXE 0x80029910 RaceTuningLoad(record, words): DECLINES (returns 0, writes nothing) unless words == 44: the original runs on only for 44 and executes a `break` for any
 * other count (below 44 at 0x8002991C, above at 0x80029930), and when record is not 4-aligned (the first lw would raise an address error; checked before the pointer store). Word [0x80065440] = record;
 * then the 44 words record[i] are converted in place by the type byte [0x80065414 + i] (a jump table of five entries at 0x8006350C, any larger type leaves the word):
 *   0 raw, 1 (w << 5) >> 12 (arithmetic), 2 the signed division by 360 as the compiler's multiply by 0xB60B60B7 (high word + w, >> 8, minus the sign) cut to 16 bits
 *   and sign-extended, 3 (w * 1000) >> 12 computed as ((w * 31 << 2) + w) << 3, 4 w >> 12 (arithmetic).
 * Every byte and word is read from the guest at its turn (the record may overlap the type bytes or the pointer, the original reads what the earlier stores left).
 * *v0 = [0x80065440] + 176, read after the loop. The registers v1, a0..a3, t0..t2, hi and lo the original leaves are read by nobody after the jalr and not written here. */
int mmr_race_tuning_load(const MmrGuest* g, uint32_t record, uint32_t words, uint32_t* v0)
{
    uint32_t i;
    if (words != 44u || (record & 3u) != 0u)
        return 0;
    g->write_word(0x80065440u, record);
    for (i = 0; i < 44u; ++i) {
        uint32_t type = g->read_byte(0x80065414u + i);
        uint32_t w = g->read_word(record + 4u * i);
        switch (type) {
        case 1u:
            w = (uint32_t)((int32_t)(w << 5) >> 12);
            break;
        case 2u: {
            int64_t p = (int64_t)(int32_t)w * (int64_t)(int32_t)0xB60B60B7u;
            uint32_t hi = (uint32_t)((uint64_t)p >> 32);
            uint32_t q = (uint32_t)((int32_t)(hi + w) >> 8) - (uint32_t)((int32_t)w >> 31);
            w = (uint32_t)(int32_t)(int16_t)(uint16_t)q;
            break;
        }
        case 3u: {
            uint32_t m = ((((w << 5) - w) << 2) + w) << 3;
            w = (uint32_t)((int32_t)m >> 12);
            break;
        }
        case 4u:
            w = (uint32_t)((int32_t)w >> 12);
            break;
        default:
            break;
        }
        g->write_word(record + 4u * i, w);
    }
    *v0 = g->read_word(0x80065440u) + 176u;
    return 1;
}

/* ---- Batch 24 24c: seven more chunk handlers of the circuit and vehicle loaders (EXE), all reached by jalr through a handler array from the one loader 0x8003C570 (the jalr
 * at 0x8003C718: a0 = payload, a1 = the chunk's word +4, a2 = the chunk header; it reads only v0 afterwards, a3 = v0 = the end of the chunk), plus the one function called by
 * jal from CircuitUnload (0x80028F70). The arrays: chunk table 0x800650AC (index 15 ChunkBlobsRegister, 19 ChunkPathsRegister), 0x80065254 (TtChunkHandler), 0x800655EC (index 1
 * ObjectModulesCount), 0x800681B8 (index 2 ChunkSetCharRecordPtr, 3 ChunkSetPtr_800682A4). A handler that would reach a `break`, or a load that would take an address error (a
 * chunk header that is not 4-aligned: the final lw of [chunk + 8]), DECLINES: it returns 0 before any store and the original runs. ObjectRecordsSet (0x80023FA0) is not done: it
 * calls ClockNow and MessageChannelsInit. v1, a0..a3 and t0..t4 that the originals clobber are read by nobody after the jalr and are not written here. ---- */

/* EXE 0x80028380 ChunkBlobTablesClear(): the chunk 15 table (8 pointers 0x8007611C.., count word 0x8007613C) and the chunk 19 table (4 pointers 0x80076108.., count word 0x80076118)
 * are zeroed, the count first, then the pointers from the last down. v0 = 0x80076104, v1 = -1 (the loop counters at the end). */
uint32_t mmr_chunk_blob_tables_clear(const MmrGuest* g, uint32_t* v1)
{
    uint32_t i;
    g->write_word(0x8007613Cu, 0u);
    for (i = 8u; i > 0u; --i)
        g->write_word(0x8007611Cu + 4u * (i - 1u), 0u);
    g->write_word(0x80076118u, 0u);
    for (i = 4u; i > 0u; --i)
        g->write_word(0x80076108u + 4u * (i - 1u), 0u);
    *v1 = 0xFFFFFFFFu;
    return 0x80076104u;
}

/* The stores of a register loop done so far, so that a later load sees them (the loop reads its own count word and may read a size word it has just written). */
typedef struct {
    uint32_t addr[16];
    uint32_t val[16];
    unsigned n;
} MmrChunkShadow;

/* The 2 MB of main RAM answer at the same offset through KUSEG, KSEG0 and KSEG1 and four times over the first 8 MB; any other address is its own place (-1 here). */
static uint32_t chunk_ram_offset(uint32_t addr)
{
    uint32_t phys = addr & 0x1FFFFFFFu;
    return phys < 0x00800000u ? (phys & 0x001FFFFFu) : 0xFFFFFFFFu;
}

static uint32_t chunk_shadow_read(const MmrGuest* g, const MmrChunkShadow* s, uint32_t addr)
{
    unsigned k;
    uint32_t off = chunk_ram_offset(addr);
    for (k = s->n; k > 0u; --k)
        if (chunk_ram_offset(s->addr[k - 1u]) == off && off != 0xFFFFFFFFu)
            return s->val[k - 1u];
        else if (s->addr[k - 1u] == addr)
            return s->val[k - 1u];
    return g->read_word(addr);
}

/* The body shared by ChunkBlobsRegister and ChunkPathsRegister: up to `limit - 1` blobs {u32 size including itself, payload}; blob i's payload address p + 4 goes in
 * table[count word] and the count word is incremented (it is NOT zeroed first: it adds to what is there). The sizes are read at their turn. DECLINES (nothing written) when the
 * count is >= limit (signed: a `break`), when the chunk header is not 4-aligned, or when a size word is at an unaligned address (the first lw at the payload, then at each p + size);
 * the loop is first run on a copy of its stores so that a late fault leaves no store behind. v0 = chunk + [chunk + 8], read after the stores. A count <= 0 only reads v0. */
static int chunk_register(const MmrGuest* g, uint32_t payload, uint32_t count, uint32_t chunk, int32_t limit, uint32_t table, uint32_t count_word, uint32_t* v0)
{
    MmrChunkShadow s;
    unsigned k;
    int32_t i;
    uint32_t p = payload;
    if ((int32_t)count >= limit || (chunk & 3u) != 0u)
        return 0;
    s.n = 0u;
    for (i = 0; i < (int32_t)count; ++i) {
        uint32_t size, idx;
        if ((p & 3u) != 0u)
            return 0;
        size = chunk_shadow_read(g, &s, p);
        idx = chunk_shadow_read(g, &s, count_word);
        s.addr[s.n] = table + 4u * idx;
        s.val[s.n++] = p + 4u;
        s.addr[s.n] = count_word;
        s.val[s.n++] = idx + 1u;
        p += size;
    }
    for (k = 0u; k < s.n; ++k)
        g->write_word(s.addr[k], s.val[k]);
    *v0 = chunk + g->read_word(chunk + 8u);
    return 1;
}

/* EXE 0x800282C0 ChunkBlobsRegister(payload, count, chunk) (chunk 15): table 0x8007611C[8], count word 0x8007613C; declines count >= 8, see chunk_register. */
int mmr_chunk_blobs_register(const MmrGuest* g, uint32_t payload, uint32_t count, uint32_t chunk, uint32_t* v0)
{
    return chunk_register(g, payload, count, chunk, 8, 0x8007611Cu, 0x8007613Cu, v0);
}

/* EXE 0x80028320 ChunkPathsRegister(payload, count, chunk) (chunk 19): table 0x80076108[4], count word 0x80076118; declines count >= 4, see chunk_register. */
int mmr_chunk_paths_register(const MmrGuest* g, uint32_t payload, uint32_t count, uint32_t chunk, uint32_t* v0)
{
    return chunk_register(g, payload, count, chunk, 4, 0x80076108u, 0x80076118u, v0);
}

/* EXE 0x800291E8 TtChunkHandler(payload, kind, chunk): chunk type 0 of a .TT. DECLINES kind != 1 (a `break`) and an unaligned chunk. end = chunk + [chunk + 8] (read first);
 * word [0x8006527C] = payload, word [0x80065280] = end - payload; v0 = end. */
int mmr_tt_chunk_handler(const MmrGuest* g, uint32_t payload, uint32_t kind, uint32_t chunk, uint32_t* v0)
{
    uint32_t end;
    if (kind != 1u || (chunk & 3u) != 0u)
        return 0;
    end = chunk + g->read_word(chunk + 8u);
    g->write_word(0x8006527Cu, payload);
    g->write_word(0x80065280u, end - payload);
    *v0 = end;
    return 1;
}

/* EXE 0x80039A94 ChunkSetPtr_800682A4(payload, _, chunk): v0 = chunk + [chunk + 8] (read first), then word [0x800682A4] = payload. Declines an unaligned chunk. */
int mmr_chunk_set_ptr_800682a4(const MmrGuest* g, uint32_t payload, uint32_t chunk, uint32_t* v0)
{
    uint32_t end;
    if ((chunk & 3u) != 0u)
        return 0;
    end = chunk + g->read_word(chunk + 8u);
    g->write_word(0x800682A4u, payload);
    *v0 = end;
    return 1;
}

/* EXE 0x80039A54 ChunkSetCharRecordPtr(payload, _, chunk): word [0x80076664 + 616 * byte [0x800682B0]] = payload (the character slot; 616 = ((5 * 4 - 1) * 4 + 1) * 8, all 32
 * bits), then v0 = chunk + [chunk + 8] read after the store. Declines an unaligned chunk. */
int mmr_chunk_set_char_record_ptr(const MmrGuest* g, uint32_t payload, uint32_t chunk, uint32_t* v0)
{
    uint32_t idx;
    if ((chunk & 3u) != 0u)
        return 0;
    idx = g->read_byte(0x800682B0u);
    g->write_word(0x80076664u + 616u * idx, payload);
    *v0 = chunk + g->read_word(chunk + 8u);
    return 1;
}

/* A 16-bit load at `a` touches the two words the function writes (0x80065654 and 0x80065658, at any of their RAM mirrors). */
static int modules_hits_words(uint32_t a)
{
    uint32_t off = chunk_ram_offset(a);
    return off >= 0x00065654u && off < 0x0006565Cu;
}

/* EXE 0x8002A8A8 ObjectModulesCount(records, count, chunk): chunk 1 of the .GT. The records {u16 type, u16 size} (count of them, signed: none when <= 0) are walked from `records`,
 * each step adding the size; the type (1..68) selects the signed byte [0x800655A8 + type] and, when it is not negative, the bit (byte & 31) of the mask [0x80065658] (stored 0
 * first); then the bits of the mask are counted into [0x80065654]. DECLINES (nothing written): a type outside 1..68 and a bit count of 6 or more (both `break`), an unaligned
 * chunk or an unaligned record (the lhu of type and size would take an address error), and a record whose halves lie on the two words the function writes (the original would read
 * its own stores). v0 = chunk + [chunk + 8] read after the stores. */
int mmr_object_modules_count(const MmrGuest* g, uint32_t records, uint32_t count, uint32_t chunk, uint32_t* v0)
{
    uint32_t mask = 0u, bits = 0u, p = records, type;
    int32_t i, b;
    if ((chunk & 3u) != 0u)
        return 0;
    for (i = 0; i < (int32_t)count; ++i) {
        if ((p & 1u) != 0u || modules_hits_words(p) || modules_hits_words(p + 2u))
            return 0;
        type = g->read_half(p);
        if (type - 1u >= 68u)
            return 0;
        b = (int8_t)g->read_byte(0x800655A8u + type);
        if (b >= 0)
            mask |= 1u << (b & 31);
        p += g->read_half(p + 2u);
    }
    for (i = 0; i < 32; ++i)
        bits += (mask >> i) & 1u;
    if (bits >= 6u)
        return 0;
    g->write_word(0x80065658u, mask);
    g->write_word(0x80065654u, bits);
    *v0 = chunk + g->read_word(chunk + 8u);
    return 1;
}

/* ---- Batch 25 25a: seven small menu builder setters (EXE 0x80062xxx; called by jal from the menu builders of GAME.BIN and the overlays CHARSEL / FRONTEND / MEMOIRS / RESULTS / TOURNSEL / TRACKSEL (203 sites), after
 * MenuCreate; no jalr, no j, no address word). Each one stores into the screen record (a0) or the input mask table 0x8006FDA0..0x8006FDB4 and leaves in v0 / v1 / a1 / a3 / t0 whatever
 * the original's instructions leave there (some callers read a1 or a3 afterwards as the next callee's argument), so the C returns every register the original writes.
 * Where the original takes an address error (an unaligned lw or sw) the C DECLINES (returns 0, nothing written): a screen pointer that is not 4-aligned, a stack pointer that
 * makes sp + 16 unaligned.
 *   0x8006248C MenuSetStyle(screen, style)            word [screen + 72] = style
 *   0x800625F0 MenuSetParent(screen, parent)          word [screen + 32] = parent
 *   0x800624F4 MenuSetVertical(screen, flag)          bit 12 of word [screen + 8] = flag & 1 (read, modified, stored)
 *   0x800624D0 MenuSetWrap(screen, flag)              bit 17 of word [screen + 8] = flag & 1
 *   0x800628C8 MenuSetScreenCallbacks(screen, c34, c38, c3C, [sp+16] = c40, [sp+20] = c44)   words [screen + 52 .. + 68]
 *   0x80062AE4 MenuSetInputMasks(up, down, left, right, [sp+16] = confirm, [sp+20] = cancel) words 0x8006FDA0 .. 0x8006FDB4
 *   0x800625F8 MenuSetItemLink(screen, id, target)    item whose id byte (+4) is (id & 255): when its kind (bits 18-20 of word +4) is 2, word item+8 = target ---- */

/* EXE 0x8006248C MenuSetStyle(screen, style): word [screen + 72] = style. No register is written. DECLINES a screen that is not 4-aligned (the sw would take an address error). */
int mmr_menu_set_style(const MmrGuest* g, uint32_t screen, uint32_t style)
{
    if ((screen & 3u) != 0u)
        return 0;
    g->write_word(screen + 72u, style);
    return 1;
}

/* EXE 0x800625F0 MenuSetParent(screen, parent): word [screen + 32] = parent. No register is written. DECLINES an unaligned screen. */
int mmr_menu_set_parent(const MmrGuest* g, uint32_t screen, uint32_t parent)
{
    if ((screen & 3u) != 0u)
        return 0;
    g->write_word(screen + 32u, parent);
    return 1;
}

/* EXE 0x800624F4 MenuSetVertical(screen, flag): word [screen + 8] = ([screen + 8] & ~0x1000) | ((flag & 1) << 12). Registers: a1 = (flag & 1) << 12, v1 = 0xFFFFEFFF, v0 = the new word.
 * DECLINES an unaligned screen (the lw takes the address error before any store). */
int mmr_menu_set_vertical(const MmrGuest* g, uint32_t screen, uint32_t flag, uint32_t* v0, uint32_t* v1, uint32_t* a1)
{
    uint32_t bit = (flag & 1u) << 12;
    uint32_t w;
    if ((screen & 3u) != 0u)
        return 0;
    w = (g->read_word(screen + 8u) & 0xFFFFEFFFu) | bit;
    g->write_word(screen + 8u, w);
    *v0 = w;
    *v1 = 0xFFFFEFFFu;
    *a1 = bit;
    return 1;
}

/* EXE 0x800624D0 MenuSetWrap(screen, flag): same as MenuSetVertical with bit 17: a1 = (flag & 1) << 17, v1 = 0xFFFDFFFF, v0 = the new word. DECLINES an unaligned screen. */
int mmr_menu_set_wrap(const MmrGuest* g, uint32_t screen, uint32_t flag, uint32_t* v0, uint32_t* v1, uint32_t* a1)
{
    uint32_t bit = (flag & 1u) << 17;
    uint32_t w;
    if ((screen & 3u) != 0u)
        return 0;
    w = (g->read_word(screen + 8u) & 0xFFFDFFFFu) | bit;
    g->write_word(screen + 8u, w);
    *v0 = w;
    *v1 = 0xFFFDFFFFu;
    *a1 = bit;
    return 1;
}

/* EXE 0x800628C8 MenuSetScreenCallbacks(screen, c34, c38, c3C, [sp + 16] = c40, [sp + 20] = c44): both stack words are read first, then words screen +52 = c34, +56 = c38, +60 = c3C,
 * +64 = c40, +68 = c44 (in that order, so a screen on top of the stack words stores the loaded values). Registers: v0 = c40, v1 = c44. DECLINES an unaligned screen or sp + 16. */
int mmr_menu_set_screen_callbacks(const MmrGuest* g, uint32_t screen, uint32_t c34, uint32_t c38, uint32_t c3c, uint32_t sp, uint32_t* v0, uint32_t* v1)
{
    uint32_t c40, c44;
    if ((screen & 3u) != 0u || ((sp + 16u) & 3u) != 0u)
        return 0;
    c40 = g->read_word(sp + 16u);
    c44 = g->read_word(sp + 20u);
    g->write_word(screen + 52u, c34);
    g->write_word(screen + 56u, c38);
    g->write_word(screen + 60u, c3c);
    g->write_word(screen + 64u, c40);
    g->write_word(screen + 68u, c44);
    *v0 = c40;
    *v1 = c44;
    return 1;
}

/* EXE 0x80062AE4 MenuSetInputMasks(up, down, left, right, [sp + 16] = confirm, [sp + 20] = cancel): both stack words are read first, then words 0x8006FDA0 = up, FDA4 = down, FDA8 = left,
 * FDAC = right, FDB0 = confirm, FDB4 = cancel. Registers: v1 = confirm, t0 = cancel, v0 = 0x80070000 (the last lui). DECLINES an sp that makes sp + 16 unaligned. */
int mmr_menu_set_input_masks(const MmrGuest* g, uint32_t up, uint32_t down, uint32_t left, uint32_t right, uint32_t sp, uint32_t* v0, uint32_t* v1, uint32_t* t0)
{
    uint32_t confirm, cancel;
    if (((sp + 16u) & 3u) != 0u)
        return 0;
    confirm = g->read_word(sp + 16u);
    cancel = g->read_word(sp + 20u);
    g->write_word(0x8006FDA0u, up);
    g->write_word(0x8006FDA4u, down);
    g->write_word(0x8006FDA8u, left);
    g->write_word(0x8006FDACu, right);
    g->write_word(0x8006FDB0u, confirm);
    g->write_word(0x8006FDB4u, cancel);
    *v0 = 0x80070000u;
    *v1 = confirm;
    *t0 = cancel;
    return 1;
}

/* EXE 0x800625F8 MenuSetItemLink(screen, id, target): the item count is bits 20-25 of word [screen + 8]; the items are 32 bytes from screen + 80, their id byte at +4. The first item whose
 * byte equals (id & 255) is the one (none when the count is 0: the byte is not compared). When it exists and bits 18-20 of its word +4 (the kind) are 2, word [item + 8] = target.
 * Registers the original leaves (in / out: a1 and t0 keep the caller's value when the count is 0):
 *   a3 = the index found, or the count (0 when the count is 0) when none; a1 = id & 255 and t0 = count when the count is not 0; v1 = 2;
 *   a0 = the item pointer (0 when none); v0 = the kind (word >> 18 & 7) when the item exists and is not 0, else 0xFFFFFFE0 when none was found, else 32 * index + 80 (a found item at address 0).
 * DECLINES an unaligned screen (the first lw takes the address error). */
int mmr_menu_set_item_link(const MmrGuest* g, uint32_t screen, uint32_t id, uint32_t target, uint32_t* v0, uint32_t* v1, uint32_t* a0, uint32_t* a1, uint32_t* a3, uint32_t* t0)
{
    uint32_t count, i, item, w0;
    if ((screen & 3u) != 0u)
        return 0;
    count = (g->read_word(screen + 8u) >> 20) & 0x3Fu;
    i = 0;
    if (count != 0u) {
        id &= 0xFFu;
        *a1 = id;
        *t0 = count;
        while (i < count && g->read_byte(screen + 84u + 32u * i) != id)
            ++i;
    }
    *a3 = i;
    *v1 = 2u;
    if (i < count) {                                            /* found: a0 = screen + 80 + 32 * i */
        w0 = 32u * i + 80u;
        item = screen + w0;
    } else {                                                    /* none (also count 0): v1 = -1, v0 = v1 << 5 */
        w0 = 0xFFFFFFE0u;
        item = 0u;
    }
    *a0 = item;
    if (item == 0u) {
        *v0 = w0;
        return 1;
    }
    *v0 = (g->read_word(item + 4u) >> 18) & 7u;
    if (*v0 == 2u)
        g->write_word(item + 8u, target);
    return 1;
}

/* ---- Batch 25 25b: five menu item builders (EXE 0x80060B40..0x80061410; called by jal only, 137 sites in GAME.BIN and the overlays CHARSEL / FRONTEND / MEMOIRS / RESULTS / TOURNSEL / TRACKSEL;
 * no jalr, no j, no address word). Each appends one item to the screen record (a0): the item count is bits 20-25 of word [screen + 8], the new item is the 32 bytes at screen + 80 + 32 * count,
 * and the count goes up by one (modulo 64) at the end. Layout of the item (little endian): +0 ptr, +4 word (id byte 0-7, text id bits 8-17, kind bits 18-20, bits 21-28 a count, bit 22 the toggle
 * mark, bit 29 a flag, bit 31 set), +8 link / target word, +12 and +13 = 0xFF, +14..+21 eight value bytes, +24 and +28 = 0. The original first wipes the item (word +4 becomes 0x8003FF00 whatever
 * it was, bytes +14..+21 = 0), then writes the fields; the C stores each word once.
 * The liveness scan after the 137 call sites finds NO register read after any of the five calls (a0..a3, t0..t7, v0, v1 are all rewritten by the callers before use), so the C returns nothing
 * but 1; the original leaves only dead registers (checked: it never writes s0..s7, gp, sp, fp).
 * Where the original takes an address error (an unaligned lw: the screen, and sp + 16 for MenuAddChoice) the C DECLINES (returns 0, nothing written).
 *   0x800612C0 MenuAddBack(screen, ptr, textId)                        kind 1
 *   0x80061410 MenuAddLink(screen, ptr, textId, target)                kind 2, word +8 = target
 *   0x80060F10 MenuAddButton(screen, ptr, textId)                      kind 2
 *   0x800610EC MenuAddToggle(screen, ptr, textId, value)               kind 3, bit 22, bit 29, value bytes = (value & 255) != 0
 *   0x80060B40 MenuAddChoice(screen, ptr, textId, count, [sp+16] = default, [sp+20] = flag)   kind 3, bits 21-28 = count & 255, bit 29 = flag & 1, value bytes = default & 255 ---- */
static void mmr_b25b_add_item(const MmrGuest* g, uint32_t screen, uint32_t count, uint32_t ptr, uint32_t word4, uint32_t link, uint32_t fill)
{
    uint32_t item = screen + 80u + 32u * count;
    uint32_t i;
    g->write_word(item, ptr);
    g->write_word(item + 4u, word4);
    g->write_word(item + 8u, link);
    g->write_byte(item + 12u, 0xFFu);
    g->write_byte(item + 13u, 0xFFu);
    for (i = 14u; i < 22u; ++i)
        g->write_byte(item + i, (uint8_t)fill);
    g->write_word(item + 24u, 0u);
    g->write_word(item + 28u, 0u);
    g->write_word(screen + 8u, (g->read_word(screen + 8u) & 0xFC0FFFFFu) | (((count + 1u) & 0x3Fu) << 20));
}

/* EXE 0x800612C0 MenuAddBack(screen, ptr, textId): item kind 1 (go back). DECLINES an unaligned screen. */
int mmr_menu_add_back(const MmrGuest* g, uint32_t screen, uint32_t ptr, uint32_t text_id)
{
    uint32_t count;
    if ((screen & 3u) != 0u)
        return 0;
    count = (g->read_word(screen + 8u) >> 20) & 0x3Fu;
    mmr_b25b_add_item(g, screen, count, ptr, 0x80000000u | ((text_id & 0x3FFu) << 8) | (1u << 18), 0u, 0u);
    return 1;
}

/* EXE 0x80061410 MenuAddLink(screen, ptr, textId, target): item kind 2, word +8 = target. DECLINES an unaligned screen. */
int mmr_menu_add_link(const MmrGuest* g, uint32_t screen, uint32_t ptr, uint32_t text_id, uint32_t target)
{
    uint32_t count;
    if ((screen & 3u) != 0u)
        return 0;
    count = (g->read_word(screen + 8u) >> 20) & 0x3Fu;
    mmr_b25b_add_item(g, screen, count, ptr, 0x80000000u | ((text_id & 0x3FFu) << 8) | (2u << 18), target, 0u);
    return 1;
}

/* EXE 0x80060F10 MenuAddButton(screen, ptr, textId): item kind 2 with no link (word +8 = 0). DECLINES an unaligned screen. */
int mmr_menu_add_button(const MmrGuest* g, uint32_t screen, uint32_t ptr, uint32_t text_id)
{
    uint32_t count;
    if ((screen & 3u) != 0u)
        return 0;
    count = (g->read_word(screen + 8u) >> 20) & 0x3Fu;
    mmr_b25b_add_item(g, screen, count, ptr, 0x80000000u | ((text_id & 0x3FFu) << 8) | (2u << 18), 0u, 0u);
    return 1;
}

/* EXE 0x800610EC MenuAddToggle(screen, ptr, textId, value): item kind 3, bit 22 and bit 29 set, value bytes +14..+21 = 1 when (value & 255) != 0, else 0. DECLINES an unaligned screen. */
int mmr_menu_add_toggle(const MmrGuest* g, uint32_t screen, uint32_t ptr, uint32_t text_id, uint32_t value)
{
    uint32_t count;
    if ((screen & 3u) != 0u)
        return 0;
    count = (g->read_word(screen + 8u) >> 20) & 0x3Fu;
    mmr_b25b_add_item(g, screen, count, ptr, 0x80000000u | ((text_id & 0x3FFu) << 8) | (3u << 18) | 0x00400000u | 0x20000000u, 0u, (value & 0xFFu) != 0u ? 1u : 0u);
    return 1;
}

/* EXE 0x80060B40 MenuAddChoice(screen, ptr, textId, count, [sp+16] = default, [sp+20] = flag): item kind 3, bits 21-28 = count & 255, bit 29 = (byte [sp+20]) & 1, the eight value bytes
 * +14..+21 = low byte of the word [sp+16]. Both stack values are read before any store (a screen over the stack words stores the loaded values). DECLINES an unaligned screen or sp + 16. */
int mmr_menu_add_choice(const MmrGuest* g, uint32_t screen, uint32_t ptr, uint32_t text_id, uint32_t count_arg, uint32_t sp)
{
    uint32_t count, def, flag;
    if ((screen & 3u) != 0u || ((sp + 16u) & 3u) != 0u)
        return 0;
    count = (g->read_word(screen + 8u) >> 20) & 0x3Fu;
    def = g->read_word(sp + 16u);
    flag = g->read_byte(sp + 20u);
    mmr_b25b_add_item(g, screen, count, ptr, 0x80000000u | ((text_id & 0x3FFu) << 8) | (3u << 18) | ((count_arg & 0xFFu) << 21) | ((flag & 1u) << 29), 0u, def & 0xFFu);
    return 1;
}

/* ---- Batch 25 25c: four small mixed EXE helpers (pad flag, pad port, GTE screen offset, a VRAM rectangle). The other four functions of the group are DROPPED: PadMapsForMenu 0x8003AD3C (jal PadMapsReset
 * and PadMapAdd), NodeLightMaskGet 0x80029890 (jal 0x800495F4, the light sort), RacersDestroy 0x80038960 (jal InstanceRemove 0x800269CC / 0x80026E98 and the free 0x8004AE44), MusicVolumeSet 0x80046624
 * (jal 0x8002C148, the CD volume call): the C core cannot call a guest function. All four done here are called by jal only (EXE 0x800228C8 / 0x80043BAC, GAME.BIN 0x8009DC14 / 0x8009DC50 / 0x800BB7E4 /
 * 0x800BB808, PRERACE.BIN 0x800C2BFC; no jalr, no j, no address word). The adapters set each register the original writes, as the liveness scan finds v0, a0..a3 read after some of the calls.
 *   0x8002E8D4 PadMultitapFlagGet(port)     v0 = flag byte 0x800765CA & (1 << (port & 31)), v1 = the flag byte, a0 = port sign-extended from 16 bits
 *   0x8002E948 PadPortInUse(port)           v0 = (u16 [0x800764E8 + 4 * port] == 1), a0 = that address (port sign-extended from 16 bits)
 *   0x8001AC04 GteSetScreenOffset(x, y)     halves x, y kept at 0x8001ABCC / 0x8001ABCE, ctrl 24 / 25 = x << 16, y << 16; at = 0x80020000, a0 = x << 16, a1 = y << 16; declines while PGXP is on
 *   0x80048A54 Rect8ToVram(out, page, u, v, [sp+16] = w, [sp+20] = h)   writes the RECT out (4 halves); DECLINES out = 0 (the original `break`s) and an odd out (sh / lhu address error) ---- */
int mmr_pad_multitap_flag_get(const MmrGuest* g, uint32_t port, uint32_t* v0, uint32_t* v1, uint32_t* a0)
{
    uint32_t p = (uint32_t)(int32_t)(int16_t)port;
    uint32_t flags = g->read_byte(0x800765CAu);
    *a0 = p;
    *v1 = flags;
    *v0 = flags & (1u << (p & 31u));
    return 1;
}

int mmr_pad_port_in_use(const MmrGuest* g, uint32_t port, uint32_t* v0, uint32_t* a0)
{
    uint32_t addr = 0x800764E8u + ((uint32_t)(int32_t)(int16_t)port << 2);
    *a0 = addr;
    *v0 = g->read_half(addr) == 1u ? 1u : 0u;
    return 1;
}

int mmr_gte_set_screen_offset(const MmrGuest* g, uint32_t x, uint32_t y, uint32_t* at, uint32_t* a0, uint32_t* a1)
{
    if (!gte_usable(g))
        return 0;
    g->write_half(MMR_GTE_OFFSET_SAVE, (uint16_t)x);
    g->write_half(MMR_GTE_OFFSET_SAVE + 2u, (uint16_t)y);
    g->gte_ctc2(24u, x << 16);
    g->gte_ctc2(25u, y << 16);
    *at = 0x80020000u;
    *a0 = x << 16;
    *a1 = y << 16;
    return 1;
}

int mmr_rect8_to_vram(const MmrGuest* g, uint32_t out, uint32_t page, uint32_t u, uint32_t v, uint32_t sp,
                      uint32_t* v0, uint32_t* v1, uint32_t* a0, uint32_t* a1, uint32_t* t0, uint32_t* t1, uint32_t* t2)
{
    uint32_t w, h, mode, shift, x, y;
    if (out == 0u || (out & 1u) != 0u)
        return 0;
    w = g->read_byte(sp + 16u);
    h = g->read_byte(sp + 20u);
    mode = (page >> 7) & 3u;
    shift = 2u - mode;                                    /* 2, 1, 0, or -1 (a shift count of 31) */
    x = (page << 6) & 0x3FFu;
    y = ((page << 4) & 0x100u) | ((page >> 2) & 0x200u);
    g->write_half(out, (uint16_t)(x + ((u & 0xFFu) >> (shift & 31u))));
    g->write_half(out + 2u, (uint16_t)(y + (v & 0xFFu)));
    g->write_half(out + 4u, (uint16_t)(w >> (shift & 31u)));
    g->write_half(out + 6u, (uint16_t)h);
    *v0 = y + (v & 0xFFu);                                /* the sum before the 16-bit store (y < 0x400) */
    *v1 = v & 0xFFu;
    *a0 = mode;
    *a1 = shift;
    *t0 = out;
    *t1 = w;
    *t2 = h;
    return 1;
}

/* ---- Batch 26 26a: six GAME.BIN item effect callbacks (RacerSetConfused 0x800AFD98, RacerSetConfused2 0x800AFDB8, SizeEffectEnd 0x800AFD60, ConfusedEffectEnd 0x800AFF10, FloatEffectStart 0x800AFFBC,
 * RacerEffectUnlink2 0x800ABEC0). None is called by jal or j and none is built by a lui / addiu pair: each address sits only in the callback tables of the effect model sets (words at 0x800BE4CC /
 * 0x800BE5DC / 0x800BE5E0 / 0x800BE7C8 / 0x800BE7F8 / 0x800BE7FC and the second set 0x800BEA1C .. 0x800BED4C), and is entered by jalr from the effect dispatchers of the EXE: EffectStart (0x80031200,
 * table +0), the per-frame update of 0x800308B8 (0x80030C78, table +8) and EffectCallSlot4 (0x80031278, table +4), always with a0 = [effect + 12] (the owner racer, possibly 0) and a1 = the effect.
 * After the jalr the dispatchers read no v register (EffectStart overwrites v1 and reloads v0; the update stores s1 and returns; the end dispatcher returns at once, so its caller sees v0 / v1 as the
 * callee left them), hence each adapter sets EXACTLY the registers the original writes (v0, and v1 for two of them) and nothing else.
 * Where the original takes an address error (an unaligned lw / sw / lhu) the C DECLINES (returns 0, nothing written). The others of the group are dropped: they call a guest function
 * (EffectFadeOut250 / 500 and EffectGrow327 jump to the tween setters, BlastWaveEffectEnd to the pool release, State34FxEnd to two releases and the event sender). ---- */

/* GAME.BIN 0x800AFD98 RacerSetConfused(racer) and 0x800AFDB8 RacerSetConfused2(racer, effect) (the same code): racer 0: nothing (v0 untouched); else word [racer + 800] |= 1, v0 = the new
 * word. DECLINES a racer that is not 4-aligned (the lw takes the address error before the store). */
int mmr_racer_set_confused(const MmrGuest* g, uint32_t racer, uint32_t* v0)
{
    uint32_t w;
    if (racer == 0u)
        return 1;
    if ((racer & 3u) != 0u)
        return 0;
    w = g->read_word(racer + 800u) | 1u;
    g->write_word(racer + 800u, w);
    *v0 = w;
    return 1;
}

/* GAME.BIN 0x800AFD60 SizeEffectEnd(racer, effect): racer 0: nothing. Else [racer + 684] = 0 when it holds the effect; [racer + 380] = 0; word [racer + 352] = [[0x80065440] + 84]
 * (the pointer is read after the first store, the word after the second); v0 = that word. DECLINES a racer that is not 4-aligned and a pointer p with p + 84 unaligned (checked before any
 * store, with the pointer as it will be after the first store). */
int mmr_size_effect_end(const MmrGuest* g, uint32_t racer, uint32_t effect, uint32_t* v0)
{
    uint32_t held, p, w;
    int clear;
    if (racer == 0u)
        return 1;
    if ((racer & 3u) != 0u)
        return 0;
    held = g->read_word(racer + 684u);
    clear = (held == effect);
    p = (clear && racer + 684u == 0x80065440u) ? 0u : g->read_word(0x80065440u);
    if (((p + 84u) & 3u) != 0u)
        return 0;
    if (clear)
        g->write_word(racer + 684u, 0);
    g->write_word(racer + 380u, 0);
    w = g->read_word(p + 84u);
    g->write_word(racer + 352u, w);
    *v0 = w;
    return 1;
}

/* GAME.BIN 0x800AFF10 ConfusedEffectEnd(racer, effect): racer 0: nothing. Else [racer + 684] = 0 when it holds the effect; word [racer + 800] &= ~1; v0 = the new word, v1 = 0xFFFFFFFE.
 * DECLINES a racer that is not 4-aligned. */
int mmr_confused_effect_end(const MmrGuest* g, uint32_t racer, uint32_t effect, uint32_t* v0, uint32_t* v1)
{
    uint32_t w;
    if (racer == 0u)
        return 1;
    if ((racer & 3u) != 0u)
        return 0;
    if (g->read_word(racer + 684u) == effect)
        g->write_word(racer + 684u, 0);
    w = g->read_word(racer + 800u) & 0xFFFFFFFEu;
    g->write_word(racer + 800u, w);
    *v0 = w;
    *v1 = 0xFFFFFFFEu;
    return 1;
}

/* GAME.BIN 0x800AFFBC FloatEffectStart(racer): racer 0: v0 = 8 (the delay slot), nothing else. Else v1 = [racer + 744] (the model node); [racer + 380] = 8 (locomotion 8); half [v1 + 56] |= 0x10
 * (read after the store); v0 = the new half, v1 = the node. DECLINES a racer that is not 4-aligned and an odd v1 + 56 (the lhu takes the address error after the first store, so the check is made
 * on the node as read before it). */
int mmr_float_effect_start(const MmrGuest* g, uint32_t racer, uint32_t* v0, uint32_t* v1)
{
    uint32_t node;
    uint16_t h;
    if (racer == 0u) {
        *v0 = 8u;
        return 1;
    }
    if ((racer & 3u) != 0u)
        return 0;
    node = g->read_word(racer + 744u);
    if (((node + 56u) & 1u) != 0u)
        return 0;
    g->write_word(racer + 380u, 8u);
    h = (uint16_t)(g->read_half(node + 56u) | 0x10u);
    g->write_half(node + 56u, h);
    *v0 = h;
    *v1 = node;
    return 1;
}

/* GAME.BIN 0x800ABEC0 RacerEffectUnlink2(racer, effect): same code as RacerEffectUnlink (0x800ABD58): [racer + 684] = 0 when it holds the effect; v0 = the old word. No null test (racer 0 reads
 * address 684). DECLINES a racer that is not 4-aligned. */
int mmr_racer_effect_unlink2(const MmrGuest* g, uint32_t racer, uint32_t effect, uint32_t* v0)
{
    uint32_t held;
    if ((racer & 3u) != 0u)
        return 0;
    held = g->read_word(racer + 684u);
    if (held == effect)
        g->write_word(racer + 684u, 0);
    *v0 = held;
    return 1;
}

/* ---- Batch 26 26a, second part: five item effect callbacks that call other core functions (the callees run as C, as in batch 5): EffectFadeOut250 0x800AFEBC and EffectFadeOut500 0x800AFFE4
 * (timer callbacks, ColorTweenStart), EffectGrow327 0x800B040C (TweenStart16), BlastWaveEffectEnd 0x800AD270 (HitAreaEnd), State34FxEnd 0x800ABB0C (ObjectExpire, StateGet, RacerControlStateLow).
 * Same callers as the six above (callback tables of the effect model sets, jalr from the effect dispatchers; the timer ones through EffectCallSlot16, which rewrites v0 itself). Only v0 is returned: the
 * registers the callees leave (a0..a3, v1, t) are dead after the dispatchers' jalr (the update / end callers reload a0 / a1 before their next call, EffectCallSlot16 returns v0 = 1).
 * The original's stack frame is not reproduced, except the three zero bytes ColorTweenStart reads as its `to` colour (written below sp as the original does).
 * Where the original takes an address error the C DECLINES (returns 0, nothing written; State34FxEnd undoes its two stores when only the entry address of the state slot turns out unaligned): an
 * effect / racer / sp that is not 4-aligned (the lw / sw / sb-then-sw of the original), an unaligned object. ---- */

/* The two fade-outs: ColorTweenStart(effect + 72, effect + 80, frame + 32 (three zero bytes), duration, curve 0, a 0, b 0), then word [effect + 4] = duration; v0 = duration. */
static int effect_fade_out(const MmrGuest* g, uint32_t effect, uint32_t sp, uint32_t duration, uint32_t* v0)
{
    uint32_t frame = sp - 48u;
    if (((effect | sp) & 3u) != 0u)
        return 0;
    g->write_byte(frame + 32u, 0);
    g->write_byte(frame + 33u, 0);
    g->write_byte(frame + 34u, 0);
    (void)mmr_color_tween_start(g, effect + 72u, effect + 80u, frame + 32u, duration, 0u, 0u, 0u);
    g->write_word(effect + 4u, duration);
    *v0 = duration;
    return 1;
}

/* GAME.BIN 0x800AFEBC EffectFadeOut250(effect): fade to black in 250 ms, lifetime 250. */
int mmr_effect_fade_out250(const MmrGuest* g, uint32_t effect, uint32_t sp, uint32_t* v0)
{
    return effect_fade_out(g, effect, sp, 250u, v0);
}

/* GAME.BIN 0x800AFFE4 EffectFadeOut500(effect): the same with 500 ms. */
int mmr_effect_fade_out500(const MmrGuest* g, uint32_t effect, uint32_t sp, uint32_t* v0)
{
    return effect_fade_out(g, effect, sp, 500u, v0);
}

/* GAME.BIN 0x800B040C EffectGrow327(effect): half [effect + 268] = 4, word +4 = 327, word +12 = 0, TweenStart16(effect + 216, 409, 0, 327, 0, 0, 0); v0 = its result (ClockNow(1)).
 * DECLINES an effect or sp that is not 4-aligned (the sw to +4 / the stack stores trap, and the sh before them would already have been done). */
int mmr_effect_grow327(const MmrGuest* g, uint32_t effect, uint32_t sp, uint32_t* v0)
{
    if (((effect | sp) & 3u) != 0u)
        return 0;
    g->write_half(effect + 268u, 4u);
    g->write_word(effect + 4u, 327u);
    g->write_word(effect + 12u, 0);
    *v0 = mmr_tween_start16(g, effect + 216u, 409u, 0u, 327u, 0u, 0u, 0u);
    return 1;
}

/* GAME.BIN 0x800AD270 BlastWaveEffectEnd(racer, effect): HitAreaEnd([effect + 260]); v0 = its result. No null test (area 0 would be read at address 0). DECLINES an unaligned effect, sp or area. */
int mmr_blast_wave_effect_end(const MmrGuest* g, uint32_t effect, uint32_t sp, uint32_t* v0)
{
    uint32_t area;
    if (((effect | sp) & 3u) != 0u)
        return 0;
    area = g->read_word(effect + 260u);
    if ((area & 3u) != 0u)
        return 0;
    *v0 = mmr_hit_area_end(g, area);
    return 1;
}

/* GAME.BIN 0x800ABB0C State34FxEnd(racer, effect): ObjectExpire([effect + 260]) and ObjectExpire([effect + 264]) for the non-null pointers (the second read after the first store), then
 * v = StateGet(0x800BE434, half [racer + 822]); v == 34: v = RacerControlStateLow(racer, 6); v0 = v. DECLINES an unaligned effect, sp, racer (stricter than the lhu: the control state code
 * reads words of the racer), a non-null object that is not 4-aligned (checked before any store, the second pointer as it is after the first store), and a state entry address that is
 * unaligned (found after the two stores: they are undone). */
int mmr_state34_fx_end(const MmrGuest* g, uint32_t racer, uint32_t effect, uint32_t sp, uint32_t* v0)
{
    uint32_t o1, o2, old1 = 0u, old2 = 0u, slot, v;
    if (((racer | effect | sp) & 3u) != 0u)
        return 0;
    o1 = g->read_word(effect + 260u);
    o2 = g->read_word(effect + 264u);
    if (o1 != 0u && o1 + 4u == effect + 264u)
        o2 = 0u;
    if (((o1 | o2) & 3u) != 0u)
        return 0;
    if (o1 != 0u) {
        old1 = g->read_word(o1 + 4u);
        mmr_object_expire(g, o1);
    }
    o2 = g->read_word(effect + 264u);
    if (o2 != 0u) {
        old2 = g->read_word(o2 + 4u);
        mmr_object_expire(g, o2);
    }
    slot = g->read_half(racer + 822u);
    if (((g->read_word(0x800BE438u) + slot * 12u) & 3u) != 0u) {
        if (o2 != 0u)
            g->write_word(o2 + 4u, old2);
        if (o1 != 0u)
            g->write_word(o1 + 4u, old1);
        return 0;
    }
    v = mmr_state_get(g, 0x800BE434u, slot);
    if (v == 34u)
        v = mmr_racer_control_state_low(g, racer, 6u);
    *v0 = v;
    return 1;
}

/* ---- Batch 26 26b: GAME.BIN object, HUD and state callbacks: HudClockIcon 0x8009AD0C, ObjKind17Reset 0x800BA7CC, ObjKind53Draw 0x800BC930, ObjKind64Draw 0x800BD3F4,
 * ObjKind65Draw 0x800BD51C, State0Update 0x800A4550. Where they are entered: HudClockIcon by jal from HudTimeTrial (0x800B74DC; the caller passes a0 again to the next jal and reads no result),
 * the two draws and ObjKind65Draw by jalr from ObjectsCallDraw (0x80023E88, slot +0x18 of the object module; the table words are 0x800C021C / 0x800C03D4 / 0x800C03FC; after the jalr it
 * reloads v0 / s0 and its caller RaceDraw sets a0 and calls on), ObjKind17Reset by jalr from ObjectsCallReset (0x80024368, slot +0x20, word 0x800BFC74; RacerPlaceOnTrack reads no
 * v register after it), State0Update by jalr from StateMachineTick (0x80052D04, word 0x800BE0A0; it reloads a0 and v0 after the call). So only v0 is returned and the registers the callees leave
 * are dead. The original's own register saves are not reproduced (dead frame); the words it keeps live (the colour bytes the draws build for SpriteDraw3D, the zero `ot` word of SpriteDraw2D)
 * are written where it writes them. Each DECLINES (returns 0, every store undone, GTE words as they were) where the original takes an address error (an unaligned sp for the register save,
 * an unaligned object for a lw / sw, an odd half address) and where its callee does (PGXP on, an add / sub overflow, FixMul 6021 in SpriteDraw3D; SpriteDraw2D's declines). ---- */

/* GAME.BIN 0x8009AD0C HudClockIcon(y): the clock icon of the time trial HUD: x = ((s16 0x800C1162 * s16 0x80079258) >> 12) (the HUD scale) + 488; SpriteDraw2D of the sheet sprite
 * [0x800BDE60] + 5320 at (x, y) with the colour 0x800BDD88, then again at (x + 1, y + 1) with 0x800BDD8C (the one pixel shadow). v0 = y. `sp` is the caller's. Declines like SpriteDraw2D (the stores
 * are put back) and an unaligned sp. */
int mmr_hud_clock_icon(const MmrGuest* g, uint32_t sp, uint32_t y, uint32_t* v0)
{
    const MmrGuest* lg;
    uint32_t hsp = sp - 40u, desc, x;
    if ((sp & 3u) != 0u)
        return 0;
    lg = b15_logging_guest(g);
    x = sra12(mul_lo(sext16(g->read_half(0x800C1162u)), sext16(g->read_half(0x80079258u))));
    desc = g->read_word(MMR_HUD_SHEETS) + 5320u;
    if (!hud_sprite(lg, hsp, desc, x + 488u, y, 0x800BDD88u) || !hud_sprite(lg, hsp, desc, x + 489u, y + 1u, 0x800BDD8Cu)) {
        b13_undo(g);
        return 0;
    }
    *v0 = y;
    return 1;
}

/* GAME.BIN 0x800BA7CC ObjKind17Reset(obj): next time word +80 = ClockNow(1) + the s16 +8 of the record [obj + 84]; v0 = that sum. DECLINES an unaligned sp or obj (the register save, the lw of the
 * record pointer, the sw of the time) and an odd record + 8 (the lh); ClockNow(1) cannot decline. */
int mmr_obj_kind17_reset(const MmrGuest* g, uint32_t sp, uint32_t obj, uint32_t* v0)
{
    uint32_t rec, now, sum;
    if (((sp | obj) & 3u) != 0u)
        return 0;
    rec = g->read_word(obj + 84u);
    if (((rec + 8u) & 1u) != 0u || !mmr_clock_now(g, 1u, &now))
        return 0;
    sum = now + sext16(g->read_half(rec + 8u));
    g->write_word(obj + 80u, sum);
    *v0 = sum;
    return 1;
}

/* GAME.BIN 0x800BC930 ObjKind53Draw(obj): word [obj + 136] >= 0: nothing is drawn, v0 = that word. Else SpriteDraw3D(obj + 108, colour, layer -4, no matrix) with the colour (bytes [obj + 144] /
 * +145 / +146, mode 130) built in the frame (sp - 32 + 16); v0 = SpriteDraw3D's (130, the value the original holds, when it built nothing). One GTE mark taken here (the batch 21a pattern).
 * DECLINES an unaligned sp or obj (the register save, the lw) and where SpriteDraw3D does: every store undone and the GTE words as they were. */
int mmr_obj_kind53_draw(const MmrGuest* g, uint32_t sp, uint32_t obj, uint32_t* v0)
{
    const MmrGuest* lg;
    MmrGuest ng;
    uint32_t f = sp - 32u, w, b, v = 0u, r;
    if (((sp | obj) & 3u) != 0u)
        return 0;
    w = g->read_word(obj + 136u);
    if ((int32_t)w >= 0) {
        *v0 = w;
        return 1;
    }
    lg = b15_logging_guest(g);
    b19b_nested_guest(lg, &ng);
    gte_mark(g);
    lg->write_byte(f + 16u, (uint8_t)g->read_byte(obj + 144u));
    lg->write_byte(f + 17u, (uint8_t)g->read_byte(obj + 145u));
    b = g->read_byte(obj + 146u);                       /* read before the store of the mode byte, as the original does */
    lg->write_byte(f + 19u, 130u);
    lg->write_byte(f + 18u, (uint8_t)b);
    r = (uint32_t)mmr_sprite_draw3d(&ng, f, obj + 108u, f + 16u, 0xFFFFFFFCu, 0u, &v);
    if (r == 0u) {
        gte_undo(g);
        b13_undo(g);
        return 0;
    }
    *v0 = r == 2u ? 130u : v;
    return 1;
}

/* GAME.BIN 0x800BD3F4 ObjKind64Draw(obj): two SpriteDraw3D calls, the sprites at obj + 108 and obj + 136 with the colours at obj + 164 and obj + 168 (read in place), layer -6, no matrix.
 * v0 = 0 (the loop's last slti). One GTE mark shared by both; DECLINES an unaligned sp or obj and where either SpriteDraw3D does (every store undone, the GTE words as they were). */
int mmr_obj_kind64_draw(const MmrGuest* g, uint32_t sp, uint32_t obj, uint32_t* v0)
{
    const MmrGuest* lg;
    MmrGuest ng;
    uint32_t i, v = 0u;
    if (((sp | obj) & 3u) != 0u)
        return 0;
    lg = b15_logging_guest(g);
    b19b_nested_guest(lg, &ng);
    gte_mark(g);
    for (i = 0u; i < 2u; ++i) {
        if (mmr_sprite_draw3d(&ng, sp - 40u, obj + 108u + 28u * i, obj + 164u + 4u * i, 0xFFFFFFFAu, 0u, &v) == 0) {
            gte_undo(g);
            b13_undo(g);
            return 0;
        }
    }
    *v0 = 0u;
    return 1;
}

/* GAME.BIN 0x800BD51C ObjKind65Draw(obj): `jr ra ; nop`: nothing is read or written, every register stays as the caller had it. Returns 1 (done). */
int mmr_obj_kind65_draw(const MmrGuest* g)
{
    (void)g;
    return 1;
}

/* GAME.BIN 0x800A4550 State0Update(): ScreenCoverSet(0x80068B0C), the constant colour; v0 = its result (0x800C0000). DECLINES an unaligned sp (the register save at sp - 8). */
int mmr_state0_update(const MmrGuest* g, uint32_t sp, uint32_t* v0)
{
    if ((sp & 3u) != 0u)
        return 0;
    *v0 = mmr_screen_cover_set(g, 0x80068B0Cu);
    return 1;
}

/* ---- Batch 26 26c: EXE loading and race-setup helpers: CdModeSet 0x8002C3BC, FileLoadStateInit 0x8002FF0C, CircuitFileName 0x8002FDD0, CdTaskField12Set 0x8002C13C, DescriptorFlagClear 0x8002E970,
 * SectorHookStub 0x8002E978, RaceCharacterMaskBuild 0x8002F0A8, RecordTimesFromProfiles 0x8002EBD0. Each is called only by jal, once (0x8002BE94, 0x8002B624, 0x80028DC8, 0x8002BE9C, 0x80028E1C,
 * 0x8002B848, 0x8002F64C, 0x8002F720); no j, no jalr, no address word, no lui / addiu pair. The liveness scan (w26/26c/live26c.txt) reads only v0 after CircuitFileName; the a1..a3 it lists are not
 * written by the function that follows them. Where a register is cheap to give exactly, the C returns every register the original writes (the others keep the caller's value); RecordTimesFromProfiles
 * returns v0 only (its callee CircuitCurrent reads no argument register and the code after the call rewrites a0). RecordTimesFromProfiles saves ra / s0..s3 at sp - 24 .. sp - 4: it DECLINES an
 * unaligned sp (address error of the first sw). CircuitFileName DECLINES an index outside the 41 rows after the remap; CdModeSet DECLINES a jump table entry that is none of the three the EXE holds. ---- */

/* EXE 0x8002C3BC CdModeSet(n): the CD mode byte word 0x8006568C for Setmode. n >= 6: nothing happens (v0 = 0x80060000, the lui of the delay slot, v1 untouched). Else the jump table 0x8006363C[n]:
 * 0x8002C3E4 stores 104 (v0 = 104, v1 = 0x80060000), 0x8002C3F4 stores 232 (v0 = 232, v1 = 0x80060000), 0x8002C400 stores nothing (v0 = the entry, v1 = the table address of the entry). Any other
 * entry is a jump the C does not model: declined (the table is in the EXE data, so this never happens on the disc). */
int mmr_cd_mode_set(const MmrGuest* g, uint32_t n, uint32_t* v0, uint32_t* v1)
{
    uint32_t slot, t;
    if (n >= 6u) {
        *v0 = 0x80060000u;
        return 1;
    }
    slot = 0x8006363Cu + 4u * n;
    t = g->read_word(slot);
    if (t == 0x8002C3E4u || t == 0x8002C3F4u) {
        *v0 = t == 0x8002C3E4u ? 104u : 232u;
        g->write_word(0x8006568Cu, *v0);
        *v1 = 0x80060000u;
        return 1;
    }
    if (t != 0x8002C400u)
        return 0;
    *v0 = t;
    *v1 = slot;
    return 1;
}

/* EXE 0x8002FF0C FileLoadStateInit(dest): the file load state words: 0x800765F8 = 0, 0x800765FC = dest, bytes 0x80068084 / 0x80068085 = 1, half 0x80076600 = 0, byte 0x80076602 = 0,
 * words 0x800765F4 / 0x800765F0 = 0. v0 = 0x80070000, v1 = 1 (the last lui and the constant). Never declines (fixed aligned addresses). */
void mmr_file_load_state_init(const MmrGuest* g, uint32_t dest, uint32_t* v0, uint32_t* v1)
{
    g->write_word(0x800765F8u, 0u);
    g->write_word(0x800765FCu, dest);
    g->write_byte(0x80068084u, 1u);
    g->write_byte(0x80068085u, 1u);
    g->write_half(0x80076600u, 0u);
    g->write_byte(0x80076602u, 0u);
    g->write_word(0x800765F4u, 0u);
    g->write_word(0x800765F0u, 0u);
    *v0 = 0x80070000u;
    *v1 = 1u;
}

/* EXE 0x8002FDD0 CircuitFileName(index, variant): word +4 of the 12-byte row `index` of the circuit table 0x8006581C (41 rows). variant (a1 & 0xFF) zero: index >= 41 (unsigned) gives row 12.
 * variant non zero: index >= 41 gives row 12; else with the mode (bits 6-8 of the state word 0x80065A10) below 4 the row is the word 0x80067FB8[index] (the same remap as CircuitCurrent),
 * otherwise `index`. DECLINES a remapped row above 40 (the original would read whatever follows the table; the real remap holds 0..40). *v0 = the word. */
int mmr_circuit_file_name(const MmrGuest* g, uint32_t index, uint32_t variant, uint32_t* v0)
{
    uint32_t row = index;
    if ((variant & 0xFFu) == 0u) {
        if (row >= 41u)
            row = 12u;
    } else if (row >= 41u) {
        row = 12u;
    } else if (((g->read_word(MMR_STATE_BASE + 4u) >> 6) & 7u) < 4u) {
        row = g->read_word(MMR_FEATURE_CAP_TABLE + 4u * row);
    }
    if (row > 40u)
        return 0;
    *v0 = g->read_word(0x8006581Cu + 12u * row + 4u);
    return 1;
}

/* EXE 0x8002C13C CdTaskField12Set(v): the CD task field +12, word 0x8006566C = v. v0 = 0x80060000 (the lui). */
void mmr_cd_task_field12_set(const MmrGuest* g, uint32_t v, uint32_t* v0)
{
    g->write_word(0x8006566Cu, v);
    *v0 = 0x80060000u;
}

/* EXE 0x8002E970 DescriptorFlagClear(desc): byte +12 of the file descriptor = 0. No register written. */
void mmr_descriptor_flag_clear(const MmrGuest* g, uint32_t desc)
{
    g->write_byte(desc + 12u, 0u);
}

/* EXE 0x8002E978 SectorHookStub(): `jr ra ; addiu v0,zero,1`: v0 = 1, nothing read or written. */
uint32_t mmr_sector_hook_stub(void)
{
    return 1u;
}

/* EXE 0x8002F0A8 RaceCharacterMaskBuild(): state block S = 0x80065A0C. Mode (word +4 bits 6-8) 3: word +0x1A4 (the character mask) = 1 and word +8 gets bits 8-11 = 1; other modes: the mask = 0
 * and bits 8-11 of word +8 cleared. Then for each of the (word +4 bits 9-12) racer records (48 bytes from S, the character is the word +0x24): the bit 1 << (character & 31); when it is not in the
 * mask yet it is added and the count (bits 8-11 of word +8) goes up by one (4 bits, wraps). The records are read in place, as the original does (record 8 covers the mask word itself).
 * `r` holds the nine registers v0 v1 a0 a1 a2 a3 t0 t1 t2 on entry (the caller's values); the C overwrites those the original writes: always v0, v1, a0 (= S), a1; with at least one record
 * also a2 (= S), a3 (= S + 48 * count), t0 (= count), t1 (0xFFFFF0FF), t2 (1). Never declines. */
void mmr_race_character_mask_build(const MmrGuest* g, uint32_t r[9])
{
    const uint32_t S = MMR_STATE_BASE;
    uint32_t w8, count, i, rec, bit, mask, v0 = 0u, v1 = S, a0 = S, a1 = 0u;
    w8 = g->read_word(S + 8u);
    if (((g->read_word(S + 4u) >> 6) & 7u) == 3u) {
        g->write_word(S + 0x1A4u, 1u);
        w8 = (w8 & 0xFFFFF0FFu) | 0x100u;
    } else {
        g->write_word(S + 0x1A4u, 0u);
        w8 &= 0xFFFFF0FFu;
    }
    g->write_word(S + 8u, w8);
    count = (g->read_word(S + 4u) >> 9) & 0xFu;
    r[0] = 0u;
    r[1] = S;
    r[2] = S;
    r[3] = 0u;
    if (count == 0u)
        return;
    for (i = 0u, rec = S; i < count; ++i, rec += 48u) {
        bit = 1u << (g->read_word(rec + 0x24u) & 31u);
        mask = g->read_word(S + 0x1A4u);
        v0 = mask & bit;
        v1 = mask | bit;
        a0 = bit;
        if (v0 == 0u) {
            v0 = g->read_word(S + 8u);
            g->write_word(S + 0x1A4u, v1);
            v1 = (v0 & 0xFFFFF0FFu) | ((((v0 >> 8) & 0xFu) + 1u) & 0xFu) << 8;
            g->write_word(S + 8u, v1);
        }
        a1 = i + 1u;
    }
    r[0] = 0u;                                  /* the loop ends on slt a1 < count, false */
    r[1] = v1;
    r[2] = a0;
    r[3] = a1;
    r[4] = S;
    r[5] = rec;
    r[6] = count;
    r[7] = 0xFFFFF0FFu;
    r[8] = 1u;
}

/* EXE 0x8002EBD0 RecordTimesFromProfiles(): for each human (S = 0x80065A0C, word +4 bits 13-16, counter s16, the count re-read every pass) the profile byte (signed) +0x4A of the 48-byte
 * record i; its best time is the word S + 8 * (135 * profile + circuit) + 0x694 (circuit = word +4 bits 0-5, raw); when that time is neither 0 nor 0x7FFFFFFF and (signed) below the record word
 * S + 0x1A8 + 8 * CircuitCurrent() it replaces that word. CircuitCurrent runs as C (mmr_circuit_current). v0 = 0 (the loop's last slt, or the count test). DECLINES an unaligned sp (the saves of
 * ra / s0..s3 at sp - 8 .. sp - 24). */
int mmr_record_times_from_profiles(const MmrGuest* g, uint32_t sp, uint32_t* v0)
{
    const uint32_t S = MMR_STATE_BASE;
    uint32_t i = 0u, best, rec;
    if ((sp & 3u) != 0u)
        return 0;
    if (((g->read_word(S + 4u) >> 13) & 0xFu) != 0u) {
        do {
            uint32_t p = sext8(g->read_byte(S + 48u * sext16(i) + 0x4Au)), c = g->read_word(S + 4u) & 0x3Fu;
            best = g->read_word(S + 8u * (135u * p + c) + 0x694u);
            rec = g->read_word(S + 8u * mmr_circuit_current(g) + 0x1A8u);
            if ((int32_t)best < (int32_t)rec && best != 0u && best != 0x7FFFFFFFu)
                g->write_word(S + 8u * mmr_circuit_current(g) + 0x1A8u, best);
            ++i;
        } while ((int32_t)sext16(i) < (int32_t)((g->read_word(S + 4u) >> 13) & 0xFu));
    }
    *v0 = 0u;
    return 1;
}

/* ---- Batch 27 27a: EXE node callbacks, sheet list helpers, object records chunk and two effect helpers: NodeSetShadeCallback 0x80027190, NodeSetBiasCallback 0x800271A8,
 * NodeSetMeshFlagsCallback 0x800271C0, SheetsReset 0x80024630, SheetsSet 0x800245F4, ObjectRecordsSet 0x80023FA0, EffectObjectEnd 0x80031290, EffectWalkMatch 0x80031330. Where they are entered: the
 * three node callbacks are passed (lui / addiu) to NodeTreeWalk 0x8004A71C by ModelSetShade / ModelSetDepthBias / ModelSetMeshFlags (0x80027118, 0x80027144, 0x80027170; the walker calls them by jalr with
 * a0 = the node and reads only v0 & 0xFF afterwards); EffectWalkMatch is passed to ObjectWalk 0x8004C6A8 (via 0x80052470) by RacerEffectFind and EffectsEnd (0x80030E0C, 0x80030E7C; the walker ignores
 * the result and reloads every caller-saved register it reads); SheetsReset by jal from CircuitUnload (0x80028F30, a0..a3 pass on untouched); EffectObjectEnd by jal from EffectStart (0x800311A8, v0 / v1
 * live); SheetsSet and ObjectRecordsSet by jalr from the chunk loader 0x8003C718 through the table 0x800650AC (words 0x800650D4, 0x800650B0), which reads only v0. So the C returns only the registers
 * that are read. The frame saves of the original (ra / s0..s2 below sp) are dead and not reproduced. Alignment rule: where the original would raise an address error (an unaligned sp for a function
 * with a frame, an unaligned node / record pointer) the C DECLINES before any store. ---- */

#define MMR_B27_SHEETS_MAX 4096          /* records SheetsSet may link before the C gives up (declined before any store) */

/* 1 when the byte ranges [a, a + alen) and [b, b + blen) share a byte. The originals with a frame of their own save s0 / ra below sp; a word the function then reads or writes inside that frame is
 * the saved register, not the data: the C declines (a real stack never overlaps these objects). */
static int b27_overlap(uint32_t a, uint32_t alen, uint32_t b, uint32_t blen)
{
    return (b - a) < alen || (a - b) < blen;
}

/* EXE 0x80027190 NodeSetShadeCallback(node): byte +0x6D of the node = the byte at 0x8006503C; v0 = 1. Never declines (a byte store). */
uint32_t mmr_node_set_shade_callback(const MmrGuest* g, uint32_t node)
{
    g->write_byte(node + 0x6Du, g->read_byte(0x8006503Cu));
    return 1u;
}

/* EXE 0x800271A8 NodeSetBiasCallback(node): byte +0x6C of the node = the byte at 0x80065038; v0 = 1. Never declines. */
uint32_t mmr_node_set_bias_callback(const MmrGuest* g, uint32_t node)
{
    g->write_byte(node + 0x6Cu, g->read_byte(0x80065038u));
    return 1u;
}

/* EXE 0x800271C0 NodeSetMeshFlagsCallback(node): bits 16-21 of the word +0x6C = the low 6 bits of the half at 0x8006503A; v0 = 1. DECLINES an unaligned node (the lw / sw at +0x6C). */
int mmr_node_set_mesh_flags_callback(const MmrGuest* g, uint32_t node, uint32_t* v0)
{
    uint32_t w;
    if ((node & 3u) != 0u)
        return 0;
    w = (g->read_word(node + 0x6Cu) & 0xFFC0FFFFu) | (((uint32_t)g->read_half(0x8006503Au) & 0x3Fu) << 16);
    g->write_word(node + 0x6Cu, w);
    *v0 = 1u;
    return 1;
}

/* EXE 0x80024630 SheetsReset(): the ground-sheet list head 0x80064FA8, its neighbour 0x80064FAC, the visible-sheet list 0x80074FE4 and its count 0x80074FE8 = 0. v0 = 0x80070000 (the last lui). */
uint32_t mmr_sheets_reset(const MmrGuest* g)
{
    g->write_word(0x80064FA8u, 0u);
    g->write_word(0x80064FACu, 0u);
    g->write_word(0x80074FE4u, 0u);
    g->write_word(0x80074FE8u, 0u);
    return 0x80070000u;
}

static uint32_t b27_overlay_read(const MmrGuest* g, const uint32_t* wa, const uint32_t* wv, uint32_t n, uint32_t addr)
{
    while (n-- > 0u)
        if (wa[n] == addr)
            return wv[n];
    return g->read_word(addr);
}

/* EXE 0x800245F4 SheetsSet(list, count): chunk 10 handler. 0x80064FA8 = list; then (count as a signed number, only above 0 does anything) the record at p (p = list first) has its link word
 * [p] turned from a length into the absolute address [p] + p, and the next record is that address, `count` times; the last record's link is then replaced by 0 and v0 = its old (already absolute)
 * value; with count <= 0 the record is `list` itself (link = 0, v0 = its old word). The stores are planned first (each read sees the plan: records may overlap each other or 0x80064FA8) and applied
 * in the original's order. DECLINES (before any store) a count above MMR_B27_SHEETS_MAX and any record address that is not word aligned (the original takes an address error at its lw). */
int mmr_sheets_set(const MmrGuest* g, uint32_t list, uint32_t count, uint32_t* v0)
{
    static uint32_t wa[MMR_B27_SHEETS_MAX + 2], wv[MMR_B27_SHEETS_MAX + 2];
    uint32_t n = 1u, p = list, nxt, i;
    int32_t k = (int32_t)count;
    if (k > (int32_t)MMR_B27_SHEETS_MAX)
        return 0;
    wa[0] = 0x80064FA8u;
    wv[0] = list;
    while (k > 0) {
        if ((p & 3u) != 0u)
            return 0;
        nxt = b27_overlay_read(g, wa, wv, n, p) + p;
        wa[n] = p;
        wv[n] = nxt;
        ++n;
        if (--k <= 0)
            break;
        p = nxt;
    }
    if ((p & 3u) != 0u)
        return 0;
    *v0 = b27_overlay_read(g, wa, wv, n, p);
    wa[n] = p;
    wv[n] = 0u;
    ++n;
    for (i = 0u; i < n; ++i)
        g->write_word(wa[i], wv[i]);
    return 1;
}

/* EXE 0x80023FA0 ObjectRecordsSet(records, count, chunk): chunk 1 handler. 0x80064F64 = records, 0x80064F68 = count, 0x80064DD4 = ClockNow(1) (mmr_clock_now), then MessageChannelsInit
 * (mmr_message_channels_init), then a delay loop of `count` passes with no effect; v0 = chunk + word [chunk + 8]. The clock and the channel table are read / written at addresses that none of the
 * three stores touch, so the callees run first and the three stores follow: a decline of MessageChannelsInit (a channel count above its limit) or of ClockNow leaves memory as it was.
 * DECLINES also an unaligned sp (the first sw of the frame), an unaligned chunk (the final lw) and a chunk word +8 inside the frame (sp - 32 .. sp - 1: it would read a saved register). */
int mmr_object_records_set(const MmrGuest* g, uint32_t records, uint32_t count, uint32_t chunk, uint32_t sp, uint32_t* v0)
{
    uint32_t now, ignored;
    if ((sp & 3u) != 0u || (chunk & 3u) != 0u || b27_overlap(chunk + 8u, 4u, sp - 32u, 32u))
        return 0;
    if (!mmr_clock_now(g, 1u, &now))
        return 0;
    if (!mmr_message_channels_init(g, &ignored))
        return 0;
    g->write_word(0x80064F64u, records);
    g->write_word(0x80064F68u, count);
    g->write_word(0x80064DD4u, now);
    *v0 = chunk + g->read_word(chunk + 8u);
    return 1;
}

/* EXE 0x80031290 EffectObjectEnd(obj): ObjectEnd(obj) (sets bit 25 of the word +4), then bit 24 of the word +4 is cleared; v0 = that word, v1 = 0xFEFFFFFF. DECLINES an unaligned sp, an unaligned
 * object, a null object (the original would write the word at address 4) and a word +4 inside the frame (sp - 24 .. sp - 1: the saved s0 / ra). */
int mmr_effect_object_end(const MmrGuest* g, uint32_t obj, uint32_t sp, uint32_t* v0, uint32_t* v1)
{
    uint32_t w;
    if ((sp & 3u) != 0u || (obj & 3u) != 0u || obj == 0u || b27_overlap(obj + 4u, 4u, sp - 24u, 24u))
        return 0;
    (void)mmr_object_end(g, obj);
    w = g->read_word(obj + 4u) & 0xFEFFFFFFu;
    g->write_word(obj + 4u, w);
    *v0 = w;
    *v1 = 0xFEFFFFFFu;
    return 1;
}

/* EXE 0x80031330 EffectWalkMatch(node): for a node whose type word +0x1C is 3, whose id byte +0x118 equals the word 0x8007660C (255 = any) and whose owner word +0x2C equals the word 0x80076608
 * (0 = any): the mode word 0x80076614 = 0 stores the record address node + 32 in 0x80076604 (find), 1 calls ObjectEnd(node) (mmr_object_end); any other mode does nothing. Returns nothing (the walker
 * ignores v0). DECLINES an unaligned sp (the sw of ra, first), an unaligned node (the lw at +0x1C) and a node whose first 0x11C bytes touch the frame (sp - 24 .. sp - 1: the saved ra). */
int mmr_effect_walk_match(const MmrGuest* g, uint32_t node, uint32_t sp)
{
    uint32_t id, owner, mode;
    if ((sp & 3u) != 0u || (node & 3u) != 0u || b27_overlap(node, 0x11Cu, sp - 24u, 24u))
        return 0;
    if (g->read_word(node + 0x1Cu) != 3u)
        return 1;
    id = g->read_word(0x8007660Cu);
    if (id != 255u && g->read_byte(node + 0x118u) != id)
        return 1;
    owner = g->read_word(0x80076608u);
    if (owner != 0u && g->read_word(node + 0x2Cu) != owner)
        return 1;
    mode = g->read_word(0x80076614u);
    if (mode == 0u)
        g->write_word(0x80076604u, node + 32u);
    else if (mode == 1u)
        (void)mmr_object_end(g, node);
    return 1;
}

/* ---- Batch 27 27b: EXE particle updates, two emitter presets, and two GAME.BIN effect starts: ParticleType25Update 0x80040B50, ParticleType9Update 0x80040CBC, ParticleFadeEndUpdate 0x800406E8,
 * ParticleType20Update 0x80040F90, EmitterKind23Preset 0x80032430, EmitterKind6Preset 0x80032580, DiscFlashEffect6Start 0x800AD17C, Effect64Start 0x800AD518. Where they are entered: the particle updates are
 * words of the particle update table 0x8006868C (types 0 and 11 share ParticleFadeEndUpdate, entries 0x8006868C and 0x800686B8; type 9 at 0x800686B0, type 20 at 0x800686DC, type 25 at 0x800686F0), called
 * by jalr from ParticleUpdate 0x8003CDD8 with a0 = the particle; the caller reads only s0 / s1 afterwards, so the registers they write (v0, v1) are dead. The two presets are words of the emitter preset
 * table 0x800680B8 (kind 6 at 0x800680D0, kind 23 at 0x80068114), called by jalr from EmitterStart 0x80031F1C with a0 = the emitter record; the caller reads nothing afterwards. The two effect starts are
 * words of the two effect model set tables of GAME.BIN (0x800BE4A0 / 0x800BE9F0 for DiscFlashEffect6Start, 0x800BE588 / 0x800BEAD8 for Effect64Start), entered by jalr from EffectStart 0x80031200 with
 * a0 = the owner, a1 = the effect: EffectStart overwrites v1 and reloads v0 afterwards. No jal, no j. The C returns the registers the original writes (v0 / v1) and not more.
 * EmitterKind23Preset is one more row of the 19c table (k_emitter_presets), reached through a wrapper that declines first. The effect starts have a frame of 56 bytes below `sp` (the caller's): its stack
 * argument words and colour bytes are reproduced, the dead saves of s0 / ra and the frames of the callees (TweenStart16, ColorTweenStart, ColorTweenSet, called as C, as in batch 5) are not.
 * Alignment rule: where the original would raise an address error (an odd particle for a half, a particle or record that is not word aligned, an unaligned sp or effect) the C DECLINES before any store. ---- */

/* ParticleType25Update / ParticleType9Update: the half +102 (the vertical speed) += add (368 / -163), the sum stored truncated to 16 bits; v0 = the sum before truncation (lhu + add). DECLINES an odd particle. */
static int b27b_speed_add(const MmrGuest* g, uint32_t p, uint32_t add, uint32_t* v0)
{
    uint32_t v;
    if ((p & 1u) != 0u)
        return 0;
    v = (uint32_t)g->read_half(p + 102u) + add;
    g->write_half(p + 102u, (uint16_t)v);
    *v0 = v;
    return 1;
}

/* EXE 0x80040B50 ParticleType25Update(p): +368 on the vertical speed every frame. */
int mmr_particle_type25_update(const MmrGuest* g, uint32_t p, uint32_t* v0)
{
    return b27b_speed_add(g, p, 368u, v0);
}

/* EXE 0x80040CBC ParticleType9Update(p): -163 on the vertical speed every frame. */
int mmr_particle_type9_update(const MmrGuest* g, uint32_t p, uint32_t* v0)
{
    return b27b_speed_add(g, p, (uint32_t)-163, v0);
}

/* EXE 0x800406E8 ParticleFadeEndUpdate(p): the life word +4 = 0 when the word +184 (the end of the colour fade) is 0; v0 = the word +184. DECLINES an unaligned particle (the lw). */
int mmr_particle_fade_end_update(const MmrGuest* g, uint32_t p, uint32_t* v0)
{
    uint32_t w;
    if ((p & 3u) != 0u)
        return 0;
    w = g->read_word(p + 184u);
    if (w == 0u)
        g->write_word(p + 4u, 0u);
    *v0 = w;
    return 1;
}

/* EXE 0x80040F90 ParticleType20Update(p): the angle half +158 turns by 5 in the sign of its value (signed read: >= 0 adds 5, else subtracts 5), wrapped to 12 bits. v0 = the new half, v1 = the unsigned old half.
 * DECLINES an odd particle. */
int mmr_particle_type20_update(const MmrGuest* g, uint32_t p, uint32_t* v0, uint32_t* v1)
{
    uint32_t u, v;
    if ((p & 1u) != 0u)
        return 0;
    u = g->read_half(p + 158u);
    v = (((int32_t)sext16(u) >= 0 ? u + 5u : u - 5u)) & 0x0FFFu;
    g->write_half(p + 158u, (uint16_t)v);
    *v0 = v;
    *v1 = u;
    return 1;
}

/* EXE 0x80032430 EmitterKind23Preset(rec): interval +0x24 = 50, spreads +0x32 / +0x34 / +0x36 = 81, count word +0x4C = ((w & ~0xF) | 6) & ~0xF0: the row 23 of the 19c table. v0 = the new count word,
 * v1 = 0xFFFFFF0F. DECLINES an unaligned record (the first sw of the original). */
int mmr_emitter_kind23_preset(const MmrGuest* g, uint32_t rec, uint32_t* v0, uint32_t* v1)
{
    uint32_t a1 = 0u;
    if ((rec & 3u) != 0u)
        return 0;
    return mmr_emitter_preset(g, 23u, rec, v0, v1, &a1);
}

/* EXE 0x80032580 EmitterKind6Preset(rec): interval +0x24 = 10; the count word +0x4C is stored twice by the original ((w & 0xFFFFF0FF) | 0x200, then ((that & ~0xF) | 4) & ~0xF0), the second overwriting the
 * first, so one store of the second value is made: bits 8-11 = 2, bits 4-7 = 0, bits 0-3 = 4, the others kept. v0 = the new count word, v1 = 0xFFFFFF0F. DECLINES an unaligned record. */
int mmr_emitter_kind6_preset(const MmrGuest* g, uint32_t rec, uint32_t* v0, uint32_t* v1)
{
    uint32_t w;
    if ((rec & 3u) != 0u)
        return 0;
    g->write_word(rec + 36u, 10u);
    w = (g->read_word(rec + 76u) & 0xFFFFF0FFu) | 0x200u;
    w = ((w & 0xFFFFFFF0u) | 4u) & 0xFFFFFF0Fu;
    g->write_word(rec + 76u, w);
    *v0 = w;
    *v1 = 0xFFFFFF0Fu;
    return 1;
}

/* GAME.BIN 0x800AD17C DiscFlashEffect6Start(owner, effect), `sp` the caller's (frame at sp - 56): TweenStart16(effect + 232, 40, s16 [effect + 226], word [effect + 4], curve 0, 0, 0), then the colour bytes
 * (0, 0, 0) at frame + 32 and ColorTweenStart(effect + 72, effect + 80, frame + 32, word [effect + 4] read again, 0, 0, 0) (the three stack words of the frame are 0), then half +254 = 12 and half +252 = 341;
 * v0 = 341. DECLINES an unaligned effect or sp, and an effect record (its first 0x100 bytes) that touches the frame (sp - 56 .. sp - 1: the saved s0 / ra would be read). */
int mmr_disc_flash_effect6_start(const MmrGuest* g, uint32_t effect, uint32_t sp, uint32_t* v0)
{
    uint32_t f = sp - 56u, to, dur;
    if (((effect | sp) & 3u) != 0u || b27_overlap(effect, 0x100u, f, 56u))
        return 0;
    to = sext16(g->read_half(effect + 226u));
    dur = g->read_word(effect + 4u);
    g->write_word(f + 16u, 0u);
    g->write_word(f + 20u, 0u);
    g->write_word(f + 24u, 0u);
    (void)mmr_tween_start16(g, effect + 232u, 40u, to, dur, 0u, 0u, 0u);
    g->write_byte(f + 32u, 0u);
    g->write_byte(f + 33u, 0u);
    g->write_byte(f + 34u, 0u);
    dur = g->read_word(effect + 4u);
    (void)mmr_color_tween_start(g, effect + 72u, effect + 80u, f + 32u, dur, 0u, 0u, 0u);
    g->write_half(effect + 254u, 12u);
    g->write_half(effect + 252u, 341u);
    *v0 = 341u;
    return 1;
}

/* GAME.BIN 0x800AD518 Effect64Start(owner, effect), `sp` the caller's (frame at sp - 56): four TweenStart16 (all 400 ms, curve 0, stack words 0): effect + 200 from 40 to -2457, + 216 from 57 to 81, + 232 from 40
 * to 327, + 152 from 61 to 655; the colour bytes (16, 32, 53) at frame + 32 and ColorTweenSet(effect + 72) and ColorTweenSet(effect + 92) from them; then the bytes (0, 0, 0) at frame + 32 and (47, 0, 0) at
 * frame + 40, the stack words (1, 0, 0) and ColorTweenStart(effect + 132, frame + 32, frame + 40, 1000, curve 1, 0, 0). v0 = its result (ClockNow(1)). DECLINES an unaligned effect or sp and an effect record
 * that touches the frame, as DiscFlashEffect6Start. */
int mmr_effect64_start(const MmrGuest* g, uint32_t effect, uint32_t sp, uint32_t* v0)
{
    uint32_t f = sp - 56u;
    if (((effect | sp) & 3u) != 0u || b27_overlap(effect, 0x100u, f, 56u))
        return 0;
    g->write_word(f + 16u, 0u);
    g->write_word(f + 20u, 0u);
    g->write_word(f + 24u, 0u);
    (void)mmr_tween_start16(g, effect + 200u, 40u, (uint32_t)-2457, 400u, 0u, 0u, 0u);
    (void)mmr_tween_start16(g, effect + 216u, 57u, 81u, 400u, 0u, 0u, 0u);
    (void)mmr_tween_start16(g, effect + 232u, 40u, 327u, 400u, 0u, 0u, 0u);
    (void)mmr_tween_start16(g, effect + 152u, 61u, 655u, 400u, 0u, 0u, 0u);
    g->write_byte(f + 32u, 16u);
    g->write_byte(f + 33u, 32u);
    g->write_byte(f + 34u, 53u);
    (void)mmr_color_tween_set(g, effect + 72u, f + 32u);
    (void)mmr_color_tween_set(g, effect + 92u, f + 32u);
    g->write_byte(f + 40u, 47u);
    g->write_byte(f + 32u, 0u);
    g->write_byte(f + 33u, 0u);
    g->write_byte(f + 34u, 0u);
    g->write_byte(f + 41u, 0u);
    g->write_byte(f + 42u, 0u);
    g->write_word(f + 16u, 1u);
    g->write_word(f + 20u, 0u);
    g->write_word(f + 24u, 0u);
    *v0 = mmr_color_tween_start(g, effect + 132u, f + 32u, f + 40u, 1000u, 1u, 0u, 0u);
    return 1;
}

/* ---- Batch 27 27c: four EXE menu backdrop sprite movers, three EXE helpers and one GAME.BIN object hook: BackdropSpriteDrift 0x8003B72C, BackdropSpriteWrap 0x8003AE70, BackdropKindDamp 0x8003B1CC,
 * BackdropKindBounce 0x8003B490, PlayerCircuitOpen 0x80042FBC, OverlaySwitchAllowed 0x80047A18, Record16Clear 0x80044824, RaceObjType1Slot0 0x800BAE48. Where they are entered: the four backdrop functions
 * by jal from MenuBackdropDraw (0x8003BDAC, 0x8003BDA0, 0x8003BB20, 0x8003BB34) with a0 = the s16 sprite index from `lh a0,-30832(s1)`, nothing they leave is read (every path goes on with fresh loads);
 * PlayerCircuitOpen by jal from four sites of the profile code (0x8004231C, 0x8004235C, 0x8004239C, 0x800423DC), which read v0 & 0xFF only; OverlaySwitchAllowed by jal from State56Update (0x800A4644,
 * a0 = 3), which reads v0 & 0xFF only; Record16Clear by jal from the loop at 0x800447D8 (no result); RaceObjType1Slot0 only as a word of a ten-word hook block of GAME.BIN (0x800C0478), no jal, no
 * j, no lui / addiu pair into it. The C returns the registers the original leaves in v0 / v1 (the backdrop functions: both, the others: v0) and not more. The four backdrop records (60 bytes at
 * 0x80078900 + 60 i) are word aligned for every s16 index, so they never raise an address error. Alignment rule: where the original would raise an address error (an unaligned sp for a function with
 * a frame, an unaligned record or object) the C DECLINES before any store; a frame (the dead saves of s0 / s1 / ra) that overlaps a cell the function reads declines too. ---- */

#define MMR_BACKDROPS27 0x80078900u

/* The 60-byte backdrop record of the s16 index (the low half of the argument). */
static uint32_t b27c_rec(uint32_t index)
{
    return MMR_BACKDROPS27 + sext16(index) * 60u;
}

/* EXE 0x8003B72C BackdropSpriteDrift(index): position += the second velocity ((+0, +4) += (+24, +28), both words stored first), then each velocity word of +24 / +28 loses 819 of its magnitude towards 0 (> 0:
 * -819, < 0: +819, 0 untouched; no clamp, so a magnitude below 819 passes through 0). v0 = the new +28 (the +28 that was read, +819 when it was not above 0), v1 = the record. */
int mmr_backdrop_sprite_drift(const MmrGuest* g, uint32_t index, uint32_t* v0, uint32_t* v1)
{
    uint32_t rec = b27c_rec(index), x, y, vx, vy, v;
    x = g->read_word(rec);
    vx = g->read_word(rec + 24u);
    y = g->read_word(rec + 4u);
    vy = g->read_word(rec + 28u);
    g->write_word(rec, x + vx);
    g->write_word(rec + 4u, y + vy);
    if ((int32_t)vx > 0) {
        g->write_word(rec + 24u, vx - 819u);
    } else if ((int32_t)vx < 0) {
        g->write_word(rec + 24u, vx + 819u);
    }
    v = g->read_word(rec + 28u);
    if ((int32_t)v > 0) {
        v -= 819u;
        g->write_word(rec + 28u, v);
    } else {
        v += 819u;
        if ((int32_t)(v - 819u) < 0)
            g->write_word(rec + 28u, v);
    }
    *v0 = v;
    *v1 = rec;
    return 1;
}

/* EXE 0x8003AE70 BackdropSpriteWrap(index): x (word +0) below -0x10000 becomes (s16 [0x80079258] << 12) + 0x10000, above that limit it becomes -0x10000; the same for y (word +4) with the half at 0x8007925A.
 * Every cell is read where the original reads it (the limit half after the word of its axis, the y word after the x store). v0 = the new y when it was below -0x10000, else 1 when it was stored, else 0;
 * v1 = 0x10000. */
int mmr_backdrop_sprite_wrap(const MmrGuest* g, uint32_t index, uint32_t* v0, uint32_t* v1)
{
    uint32_t rec = b27c_rec(index), x, y, lim, v;
    x = g->read_word(rec);
    if ((int32_t)x < -0x10000) {
        g->write_word(rec, (sext16(g->read_half(0x80079258u)) << 12) + 0x10000u);
    } else {
        lim = (sext16(g->read_half(0x80079258u)) << 12) + 0x10000u;
        if ((int32_t)lim < (int32_t)x)
            g->write_word(rec, 0xFFFF0000u);
    }
    y = g->read_word(rec + 4u);
    if ((int32_t)y < -0x10000) {
        v = (sext16(g->read_half(0x8007925Au)) << 12) + 0x10000u;
        g->write_word(rec + 4u, v);
    } else {
        lim = (sext16(g->read_half(0x8007925Au)) << 12) + 0x10000u;
        v = (int32_t)lim < (int32_t)y ? 1u : 0u;
        if (v != 0u)
            g->write_word(rec + 4u, 0xFFFF0000u);
    }
    *v0 = v;
    *v1 = 0x10000u;
    return 1;
}

/* EXE 0x8003B1CC BackdropKindDamp(index): position += velocity ((+0, +4) += (+8, +12)), the timer half +40 counts down (stored before the y word) and when it is not above 0 after that it is 500 again and
 * the word +48 takes the word +52; then each velocity word +8 / +12 loses 81 of its magnitude towards 0 (> 0: -81, < 0: +81, 0 untouched). v0 = the new +12 (+81 when it was not above 0), v1 = the record. */
int mmr_backdrop_kind_damp(const MmrGuest* g, uint32_t index, uint32_t* v0, uint32_t* v1)
{
    uint32_t rec = b27c_rec(index), x, y, vx, vy, t, v;
    x = g->read_word(rec);
    vx = g->read_word(rec + 8u);
    vy = g->read_word(rec + 12u);
    g->write_word(rec, x + vx);
    y = g->read_word(rec + 4u);
    t = g->read_half(rec + 40u) - 1u;
    g->write_half(rec + 40u, (uint16_t)t);
    g->write_word(rec + 4u, y + vy);
    if (!((int32_t)(t << 16) > 0)) {
        v = g->read_word(rec + 52u);
        g->write_half(rec + 40u, 500u);
        g->write_word(rec + 48u, v);
    }
    v = g->read_word(rec + 8u);
    if ((int32_t)v > 0)
        g->write_word(rec + 8u, v - 81u);
    else if ((int32_t)v < 0)
        g->write_word(rec + 8u, v + 81u);
    v = g->read_word(rec + 12u);
    if ((int32_t)v > 0) {
        v -= 81u;
        g->write_word(rec + 12u, v);
    } else {
        v += 81u;
        if ((int32_t)(v - 81u) < 0)
            g->write_word(rec + 12u, v);
    }
    *v0 = v;
    *v1 = rec;
    return 1;
}

/* EXE 0x8003B490 BackdropKindBounce(index), `sp` the caller's (frame at sp - 32): the quarter-turn counter s16 +42 = (n + 1) mod 4 (as BackdropKindTurnA), the heading word +32 = Atan2(+8, +12), position
 * += velocity, then each velocity word is pulled towards the home point (+16, +20) by 819 per call, kept within +-10240: x above the home x: +8 -= 819 unless +8 < -10239, x below it: +8 += 819 unless +8 >= 10240
 * (at most one of the two); the same for y with +12 / +20. The sums are stored before the home point is read. v0 / v1 as the original leaves them on each path (the last slt / slti and loads). DECLINES an
 * unaligned sp, a record touching the frame, and an Atan2 decline (INT_MIN), all before any store. */
int mmr_backdrop_kind_bounce(const MmrGuest* g, uint32_t index, uint32_t sp, uint32_t* v0, uint32_t* v1)
{
    uint32_t rec = b27c_rec(index), n, c, a, r, x, vx, y, vy, lim, xn, o0, o1;
    if ((sp & 3u) != 0u || b27_overlap(rec, 60u, sp - 32u, 32u))
        return 0;
    n = sext16(g->read_half(rec + 42u));
    c = n + 1u;
    a = (int32_t)c >= 0 ? c : n + 4u;
    a = (uint32_t)(((int32_t)a >> 2) * 4);
    if (!mmr_atan2(g, g->read_word(rec + 8u), g->read_word(rec + 12u), &r))
        return 0;
    g->write_half(rec + 42u, (uint16_t)(c - a));
    g->write_word(rec + 32u, sext16(r));
    x = g->read_word(rec);
    vx = g->read_word(rec + 8u);
    g->write_word(rec, x + vx);
    y = g->read_word(rec + 4u);
    vy = g->read_word(rec + 12u);
    g->write_word(rec + 4u, y + vy);
    lim = g->read_word(rec + 16u);
    xn = g->read_word(rec);
    o0 = (int32_t)lim < (int32_t)xn ? 1u : 0u;
    o1 = y + vy;
    if (o0 != 0u) {
        o1 = g->read_word(rec + 8u);
        o0 = (int32_t)o1 < -10239 ? 1u : 0u;
        if (o0 == 0u) {
            o0 = o1 - 819u;
            g->write_word(rec + 8u, o0);
            goto yaxis;
        }
    }
    o0 = g->read_word(rec);
    o1 = g->read_word(rec + 16u);
    o0 = (int32_t)o0 < (int32_t)o1 ? 1u : 0u;
    if (o0 != 0u) {
        o1 = g->read_word(rec + 8u);
        o0 = o1 + 819u;                                    /* the delay slot, run on both paths */
        if ((int32_t)o1 < 10240)
            g->write_word(rec + 8u, o0);
    }
yaxis:
    o1 = g->read_word(rec + 4u);
    o0 = g->read_word(rec + 20u);
    o0 = (int32_t)o0 < (int32_t)o1 ? 1u : 0u;
    if (o0 != 0u) {
        o1 = g->read_word(rec + 12u);
        o0 = o1 - 819u;                                    /* the delay slot, run on both paths */
        if ((int32_t)o1 >= -10239) {
            g->write_word(rec + 12u, o0);
            *v0 = o0;
            *v1 = o1;
            return 1;
        }
    }
    o0 = g->read_word(rec + 4u);
    o1 = g->read_word(rec + 20u);
    o0 = (int32_t)o0 < (int32_t)o1 ? 1u : 0u;
    if (o0 != 0u) {
        o1 = g->read_word(rec + 12u);
        o0 = o1 + 819u;
        if ((int32_t)o1 < 10240)
            g->write_word(rec + 12u, o0);
    }
    *v0 = o0;
    *v1 = o1;
    return 1;
}

/* EXE 0x80042FBC PlayerCircuitOpen(player, circuit), `sp` the caller's (frame at sp - 40): 1 when FeatureOn(1) (the byte of its result), else 1 when the four circuits 8 (circuit - 33) .. + 3 are all
 * won (bit 0 of ProgressAnyCharacter) in the profile of the player (byte +74 of the 48-byte record at 0x80065A0C + 48 (s16) player) for the current mode ((word 0x80065A10 >> 6) & 7), else 0. The circuit
 * and the player are the low halves of the arguments; the circuit numbers passed on are the s16 of 8 (circuit - 33) + k. DECLINES an unaligned sp, a frame touching the two cells it reads, and a FeatureOn
 * decline. */
int mmr_player_circuit_open(const MmrGuest* g, uint32_t player, uint32_t circuit, uint32_t sp, uint32_t* v0)
{
    uint32_t s0 = sext16(circuit) - 33u, s1 = s0 << 3, rec = MMR_STATE_BASE + 48u * sext16(player), fo, k, a2, a1;
    if ((sp & 3u) != 0u || b27_overlap(MMR_STATE_BASE + 4u, 4u, sp - 40u, 40u) || b27_overlap(rec + 74u, 1u, sp - 40u, 40u))
        return 0;
    if (!mmr_feature_on(g, 1u, &fo))
        return 0;
    if ((fo & 0xFFu) != 0u) {
        *v0 = 1u;
        return 1;
    }
    for (k = 0u; k < 4u; ++k) {
        a2 = (g->read_word(MMR_STATE_BASE + 4u) >> 6) & 7u;
        a1 = sext8(g->read_byte(rec + 74u));
        if ((mmr_progress_any_character(g, sext16(s1 + k), a1, a2) & 1u) == 0u) {
            *v0 = 0u;
            return 1;
        }
    }
    *v0 = 1u;
    return 1;
}

/* EXE 0x80047A18 OverlaySwitchAllowed(state), `sp` the caller's (frame at sp - 24): 0 when the byte 0x80068A5A is 0; else 1 when bit (the shift word of the row [0x80068A5C] of the table 0x800689B8, low 5 bits)
 * of the group byte +3 of the row `state` of the table 0x800688F8 (16-byte rows) is set, else 0 when the group byte of the pending state (StatePending(0x80068A70, 0): 0 .. 127 or 255) shares a bit with it,
 * else 1. Reads only. DECLINES an unaligned sp and a frame touching a cell it reads. */
int mmr_overlay_switch_allowed(const MmrGuest* g, uint32_t state, uint32_t sp, uint32_t* v0)
{
    uint32_t pend, grp, sh, a0, p, c;
    if ((sp & 3u) != 0u)
        return 0;
    pend = mmr_state_pending(g, 0x80068A70u, 0u);
    if (b27_overlap(0x80068A5Au, 1u, sp - 24u, 24u))
        return 0;
    if (g->read_byte(0x80068A5Au) == 0u) {
        *v0 = 0u;
        return 1;
    }
    a0 = (state << 4) + 0x800688F8u;
    p = (g->read_word(0x80068A5Cu) << 4) + 0x800689B8u;
    c = (pend << 4) + 0x800688F8u + 3u;
    if (b27_overlap(0x80068A5Cu, 4u, sp - 24u, 24u) || b27_overlap(a0 + 3u, 1u, sp - 24u, 24u) || b27_overlap(p, 4u, sp - 24u, 24u))
        return 0;
    grp = g->read_byte(a0 + 3u);
    sh = g->read_word(p);
    if (((grp >> (sh & 31u)) & 1u) != 0u) {
        *v0 = 1u;
        return 1;
    }
    if (b27_overlap(c, 1u, sp - 24u, 24u))
        return 0;
    *v0 = (g->read_byte(c) & grp) != 0u ? 0u : 1u;
    return 1;
}

/* EXE 0x80044824 Record16Clear(rec): the 16-byte record {u8, u8, u16, u16, u32, u32} is zeroed (bytes +0 / +1, halves +4 / +2, words +8 / +12; the bytes +6 / +7 are padding and keep their value). DECLINES an unaligned record (the sh at +4 or the sw at +8 would
 * raise an address error after the two byte stores). No register is written. */
int mmr_record16_clear(const MmrGuest* g, uint32_t rec)
{
    if ((rec & 3u) != 0u)
        return 0;
    g->write_byte(rec, 0u);
    g->write_byte(rec + 1u, 0u);
    g->write_half(rec + 4u, 0u);
    g->write_half(rec + 2u, 0u);
    g->write_word(rec + 8u, 0u);
    g->write_word(rec + 12u, 0u);
    return 1;
}

/* GAME.BIN 0x800BAE48 RaceObjType1Slot0(obj), `sp` the caller's (frame at sp - 24): MessagePost(word [obj + 96] << 16 | 19), v0 = its result (the original returns what MessagePost left). DECLINES an unaligned
 * obj or sp, the word touching the frame, and a MessagePost decline (its stores undone). */
int mmr_race_obj_type1_slot0(const MmrGuest* g, uint32_t obj, uint32_t sp, uint32_t* v0)
{
    if (((obj | sp) & 3u) != 0u || b27_overlap(obj + 96u, 4u, sp - 24u, 24u))
        return 0;
    return mmr_message_post(g, (g->read_word(obj + 96u) << 16) | 0x13u, v0);
}

/* ---- Batch 28 28a: three EXE functions of the profile and cheat code logic: PlayerLevelSingle 0x80041E58, ProfileFeatureEarned 0x800434F0, CheatCodeDetector 0x8002C634. Where they are entered:
 * PlayerLevelSingle by jal from PlayerLevelsSet (0x80042118), which returns at once (its v0 / v1 are written here as the original leaves them, nothing else); ProfileFeatureEarned by jal from eight sites of
 * the profile code (0x80042410 ..), which read v0 & 0xFF only; CheatCodeDetector by jal from the screen code at 0x80047560 (a0 = 0), nothing read afterwards. PlayerCharacterOpen 0x80042C24 is NOT done:
 * the package mmr.unlocks replaces it (mod_function_entry_funcs of game.toml), see the report. Alignment rule: where the original would raise an address error (an unaligned sp for a function with a
 * frame, an unaligned halfword of a cheat code) the C DECLINES before any store; a stack window (the 512 bytes below sp: the dead saves of the function and the frames of its callees ProgressGet / ProgressAnyCharacter / PadButtonsGet, which clobber whatever lies there) that
 * overlaps a cell the function or a callee reads or writes declines too (the cells of the callees included, the pad tables as one range). ---- */

#define B28A_WINDOW 512u               /* the stack window below sp the originals' frames (and their callees') may overwrite */

#define MMR_PLAYER_LEVEL_CELLS 0x80065A0Cu

/* The word of the progress flags ProgressGet / ProgressAnyCharacter read for the character `chr`: the same cell as progress_flags(). */
static uint32_t b28a_progress_cell(uint32_t chr, uint32_t profile, uint32_t mode, uint32_t circuit)
{
    uint32_t c = sext16(circuit);
    return MMR_PROGRESS_BASE + chr * 12u + sext16(mode) * 144u + sext16(profile) * 1080u + ((int32_t)c < 16 ? 0x3C4u : (int32_t)c < 32 ? 0x3C8u : 0x3CCu);
}

/* 1 when a cell ProgressGet(circuit, profile, player, mode) reads (the character word of the player record, then the flags word) is inside [lo, lo + len). */
static int b28a_get_hits(const MmrGuest* g, uint32_t circuit, uint32_t profile, uint32_t player, uint32_t mode, uint32_t lo, uint32_t len)
{
    uint32_t cell = MMR_PROGRESS_BASE + sext16(player) * 48u + 0x24u;
    return b27_overlap(cell, 4u, lo, len) || b27_overlap(b28a_progress_cell(g->read_word(cell), profile, mode, circuit), 4u, lo, len);
}

/* The same for ProgressAnyCharacter(circuit, profile, mode): the 12 characters. */
static int b28a_any_hits(uint32_t circuit, uint32_t profile, uint32_t mode, uint32_t lo, uint32_t len)
{
    uint32_t i;
    for (i = 0u; i < 12u; ++i)
        if (b27_overlap(b28a_progress_cell(i, profile, mode, circuit), 4u, lo, len))
            return 1;
    return 0;
}

/* 1 when one of ProgressGet(c, prof, 0, 2), (.., 0, 0), (.., 0, 3) (in this order, stopping at the first) is non-zero, 0 when none, -1 when a cell read is inside the frame. */
static int b28a_level_kinds(const MmrGuest* g, uint32_t c, uint32_t prof, uint32_t sp)
{
    static const uint32_t kinds[3] = {2u, 0u, 3u};
    uint32_t k;
    for (k = 0u; k < 3u; ++k) {
        if (b28a_get_hits(g, c, prof, 0u, kinds[k], sp - B28A_WINDOW, B28A_WINDOW))
            return -1;
        if (mmr_progress_get(g, c, prof, 0u, kinds[k]) != 0u)
            return 1;
    }
    return 0;
}

/* EXE 0x80041E58 PlayerLevelSingle(), `sp` the caller's (frame at sp - 64): the special attack level of the single human: the highest circuit s2 (31 down to 0,
 * the loop ends at 0 found or not) for which one of ProgressGet(s2, profile, 0, 2 / 0 / 3) is non-zero, profile = the signed byte +74 of the player record 0x80065A0C; the three calls are made again for
 * that circuit and none non-zero makes it -1. Level = 4 when bit 2 of (word +916 & word +920) of the state block, else by the circuit: -1 -> 0, 0..7 -> 1, 8..15 -> 2, 16..23 -> 3, 24..31 -> 4; stored as the
 * byte +80 of the state block. v0 = the level (1 when the level 0 is stored: the delay slot of the test leaves 1), v1 = word +920 (level 4 by the feature bit) or the s16 circuit. DECLINES an unaligned sp and a stack window touching a cell the function reads (+74, +916, +920,
 * the progress cells) or the byte it writes (+80), all before the store. */
int mmr_player_level_single(const MmrGuest* g, uint32_t sp, uint32_t* v0, uint32_t* v1)
{
    uint32_t prof, s2, level, w;
    int r;
    if ((sp & 3u) != 0u || b27_overlap(MMR_PLAYER_LEVEL_CELLS + 74u, 1u, sp - B28A_WINDOW, B28A_WINDOW) || b27_overlap(MMR_PLAYER_LEVEL_CELLS + 80u, 1u, sp - B28A_WINDOW, B28A_WINDOW)
        || b27_overlap(MMR_PLAYER_LEVEL_CELLS + 916u, 4u, sp - B28A_WINDOW, B28A_WINDOW) || b27_overlap(MMR_PLAYER_LEVEL_CELLS + 920u, 4u, sp - B28A_WINDOW, B28A_WINDOW))
        return 0;
    prof = sext8(g->read_byte(MMR_PLAYER_LEVEL_CELLS + 74u));
    s2 = 31u;
    for (;;) {
        r = b28a_level_kinds(g, s2, prof, sp);
        if (r < 0)
            return 0;
        if (r > 0 || s2 == 0u)
            break;
        --s2;
    }
    r = b28a_level_kinds(g, s2, prof, sp);                         /* the same three calls again for the circuit found (or 0) */
    if (r < 0)
        return 0;
    if (r == 0)
        s2 = 0xFFFFFFFFu;
    w = g->read_word(MMR_PLAYER_LEVEL_CELLS + 916u) & g->read_word(MMR_PLAYER_LEVEL_CELLS + 920u) & 4u;
    if (w != 0u) {
        level = 4u;
        *v1 = g->read_word(MMR_PLAYER_LEVEL_CELLS + 920u);
    } else {
        *v1 = s2;
        level = (int32_t)s2 < 0 ? 0u : (int32_t)s2 < 8 ? 1u : (int32_t)s2 < 16 ? 2u : (int32_t)s2 < 24 ? 3u : 4u;
    }
    g->write_byte(MMR_PLAYER_LEVEL_CELLS + 80u, (uint8_t)level);
    *v0 = (int32_t)s2 < 0 && w == 0u ? 1u : level;               /* circuit -1: the byte 0 is stored but v0 keeps the 1 of the delay slot before it */
    return 1;
}

/* EXE 0x800434F0 ProfileFeatureEarned(feature, profile), `sp` the caller's (frame at sp - 40): feature (s16) 8 / 9 / 10 / 11 -> group 0 / 1 / 2 / 3, any other
 * 0. For the modes 0, 3, 2 in this order the eight circuits group + 4 k (k = 0 .. 7) must all have a non-zero ProgressAnyCharacter(circuit, profile (s16), mode) (stopping at the first that has not): 1 at the
 * first mode where they do, 0 when none. Writes nothing. v0 = 0 / 1. DECLINES an unaligned sp (even for an unknown feature: the first sw) and a stack window touching a cell ProgressAnyCharacter reads. */
int mmr_profile_feature_earned(const MmrGuest* g, uint32_t feature, uint32_t profile, uint32_t sp, uint32_t* v0)
{
    static const uint32_t modes[3] = {0u, 3u, 2u};
    uint32_t f = sext16(feature), s0, s1, m, k, a;
    if ((sp & 3u) != 0u)
        return 0;
    if (f - 8u > 3u) {
        *v0 = 0u;
        return 1;
    }
    s0 = f - 8u;
    s1 = sext16(profile);
    for (m = 0u; m < 3u; ++m) {
        for (k = 0u; k < 8u; ++k) {
            a = sext16(s0 + 4u * k);
            if (b28a_any_hits(a, s1, modes[m], sp - B28A_WINDOW, B28A_WINDOW))
                return 0;
            if (mmr_progress_any_character(g, a, s1, modes[m]) == 0u)
                break;
        }
        if (k == 8u) {
            *v0 = 1u;
            return 1;
        }
    }
    *v0 = 0u;
    return 1;
}

#define MMR_CHEAT_CODES   0x8006579Cu    /* 12 pointers to the halfword sequences of the codes (0 ends a code) */
#define MMR_CHEAT_ENABLE  0x800657CCu    /* byte: the detector is armed */
#define MMR_CHEAT_INDEX   0x800657CDu    /* byte: the position in the codes */
#define MMR_CHEAT_STATE   0x800656D0u    /* word: 0 idle, 1 Select seen, 2 a button group is being matched */
#define MMR_CHEAT_MASK    0x800657D0u    /* word: bit i = code i is still possible */
#define MMR_CHEAT_BUTTONS 0x800657D4u    /* half: the buttons of the last accepted step */

/* EXE 0x8002C634 CheatCodeDetector(port), `sp` the caller's (frame at sp - 24): h = PadButtonsGet(port, 0), t = h & 0xFFF7. The byte 0x800657CC clear or Select (bit 0 of h) not
 * held: the state word 0x800656D0 = 0. Else by the state word: 0 -> index byte 0x800657CD = 0, state = 1, mask word 0x800657D0 = 4095; 1 with t == 1 (Select alone) -> the first code i (0 .. 11) whose mask
 * bit is set and whose halfword at [code pointer i + 2 index] is 0 (the sequence is complete) is earned: state = 0, bit i of the word +916 of the state block 0x80065A0C set; 1 with another t -> every code
 * whose halfword differs from t loses its mask bit (the mask is stored once per code, even unchanged), then the mask non-zero: state = 2, half 0x800657D4 = t, the index byte + 1, else state = 0; 2 with t == 1
 * -> state = 1, with another t and t != the half 0x800657D4 -> state = 0; any other state: nothing. DECLINES an unaligned sp, an odd halfword address of a code, and a stack window touching a cell the function
 * reads or may store (path by path) or the pad tables (0x800764E8 .. 0x800765C7), all before any store. */
int mmr_cheat_code_detector(const MmrGuest* g, uint32_t port, uint32_t sp)
{
    uint32_t fl = sp - B28A_WINDOW, held, t, state, idx2, mask, i, bit, a, a2, v;
#define B28A_FR(addr, n) b27_overlap((addr), (n), fl, B28A_WINDOW)
    if ((sp & 3u) != 0u || B28A_FR(0x800764E8u, 0xE0u))
        return 0;
    held = mmr_pad_buttons_get(g, port, 0u);
    t = held & 0xFFF7u;
    if (B28A_FR(MMR_CHEAT_ENABLE, 1u))
        return 0;
    if (g->read_byte(MMR_CHEAT_ENABLE) == 0u || (held & 1u) == 0u) {
        if (B28A_FR(MMR_CHEAT_STATE, 4u))
            return 0;
        g->write_word(MMR_CHEAT_STATE, 0u);
        return 1;
    }
    if (B28A_FR(MMR_CHEAT_STATE, 4u))
        return 0;
    state = g->read_word(MMR_CHEAT_STATE);
    if (state == 0u) {
        if (B28A_FR(MMR_CHEAT_INDEX, 1u) || B28A_FR(MMR_CHEAT_MASK, 4u))
            return 0;
        g->write_byte(MMR_CHEAT_INDEX, 0u);
        g->write_word(MMR_CHEAT_STATE, 1u);
        g->write_word(MMR_CHEAT_MASK, 0xFFFu);
        return 1;
    }
    if (state == 1u) {
        if (B28A_FR(MMR_CHEAT_INDEX, 1u) || B28A_FR(MMR_CHEAT_MASK, 4u))
            return 0;
        idx2 = (uint32_t)g->read_byte(MMR_CHEAT_INDEX) << 1;
        mask = g->read_word(MMR_CHEAT_MASK);
        if (t == 1u) {
            for (i = 0u; i < 12u; ++i) {
                bit = 1u << i;
                if ((mask & bit) == 0u)
                    continue;
                if (B28A_FR(MMR_CHEAT_CODES + 4u * i, 4u))
                    return 0;
                a = g->read_word(MMR_CHEAT_CODES + 4u * i) + idx2;
                if ((a & 1u) != 0u || B28A_FR(a, 2u))
                    return 0;
                if (g->read_half(a) == 0u) {
                    if (B28A_FR(MMR_STATE_BASE + 916u, 4u))
                        return 0;
                    v = g->read_word(MMR_STATE_BASE + 916u) | bit;
                    g->write_word(MMR_CHEAT_STATE, 0u);
                    g->write_word(MMR_STATE_BASE + 916u, v);
                    return 1;
                }
            }
            return 1;
        }
        if (B28A_FR(MMR_CHEAT_BUTTONS, 2u))                          /* the cells the matching pass may store */
            return 0;
        for (i = 0u; i < 12u; ++i) {                                   /* the halfwords it will read: all checked before the first store */
            if ((mask & (1u << i)) == 0u)
                continue;
            if (B28A_FR(MMR_CHEAT_CODES + 4u * i, 4u))
                return 0;
            a = g->read_word(MMR_CHEAT_CODES + 4u * i) + idx2;
            if ((a & 1u) != 0u || B28A_FR(a, 2u))
                return 0;
        }
        for (i = 0u; i < 12u; ++i) {
            bit = 1u << i;
            a2 = g->read_word(MMR_CHEAT_MASK);
            if ((a2 & bit) != 0u && t == g->read_half(g->read_word(MMR_CHEAT_CODES + 4u * i) + idx2))
                continue;
            g->write_word(MMR_CHEAT_MASK, a2 & ~bit);
        }
        if (g->read_word(MMR_CHEAT_MASK) == 0u) {
            g->write_word(MMR_CHEAT_STATE, 0u);
            return 1;
        }
        g->write_word(MMR_CHEAT_STATE, 2u);
        v = g->read_byte(MMR_CHEAT_INDEX);
        g->write_half(MMR_CHEAT_BUTTONS, (uint16_t)t);
        g->write_byte(MMR_CHEAT_INDEX, (uint8_t)(v + 1u));
        return 1;
    }
    if (state == 2u) {
        if (t == 1u) {
            if (B28A_FR(MMR_CHEAT_STATE, 4u))
                return 0;
            g->write_word(MMR_CHEAT_STATE, 1u);
            return 1;
        }
        if (B28A_FR(MMR_CHEAT_BUTTONS, 2u))
            return 0;
        if (t != g->read_half(MMR_CHEAT_BUTTONS)) {
            if (B28A_FR(MMR_CHEAT_STATE, 4u))
                return 0;
            g->write_word(MMR_CHEAT_STATE, 0u);
        }
        return 1;
    }
    return 1;
#undef B28A_FR
}

/* ---- Batch 28 28b: four EXE functions and one GAME.BIN function: ModelInstanceCopy 0x800260E8, VibrationInit 0x800447AC, PadPortLabelByPort 0x8002F860, CodeJumpsRelocate 0x8002114C, HudNop 0x8009B034. Where they are entered:
 * ModelInstanceCopy by jal from GhostLapDone (GAME.BIN 0x800B7E48; the caller reloads v0 / a0 / a1 at once); VibrationInit by jal from the EXE (0x80047328) and FRONTEND.BIN (0x80086D88), nothing read after;
 * PadPortLabelByPort by jal from 13 sites of FRONTEND / CHARSEL / PRERACE / GAME.BIN, which read v0 (the buffer address) only; CodeJumpsRelocate by jal from the two sites of ObjectModulesHook (GAME.BIN
 * 0x80085858, 0x80085CAC), nothing read after (v0 = 0); HudNop by jal from RaceViewDraw (0x80099CB0), no register read. Alignment rule: where the original would raise an address error (an unaligned
 * sp for a function with a frame, an unaligned instance / node / word, an add / addi that overflows) the C DECLINES before any store. The original's `break` (a node of the destination chain missing) is
 * declined too: the recompiled build runs it as a nop and then spins on the same pair for ever. A frame (the register saves below sp) that overlaps a cell the function reads or writes declines. The
 * callees (Record16Clear, PadMultitapPresent) are leaves without a frame, so the frame is the function's own. ---- */

#define MMR_B28B_NODES_MAX 256u        /* ModelInstanceCopy: node pairs walked before the C declines (a cyclic chain makes the original run for ever) */

#define MMR_VIB_HALVES   0x80078DD8u   /* VibrationInit: 8 halfwords, then the 8 port records of 16 bytes, then the budget cells */
#define MMR_VIB_RECORDS  0x80078DE8u
#define MMR_VIB_BUDGET   0x80078DC4u   /* half; the bytes +2 / +3 follow */

#define MMR_PAD_LABELS   0x80063BC0u   /* 9 labels of 4 bytes: '---', '1-A' .. '1-D', '2-A' .. '2-D' */
#define MMR_PAD_JUMPS    0x80063BE4u   /* 16 words: the jump table of the port code 4 .. 19 (the code addresses of the original) */
#define MMR_PAD_BUFFER   0x800765D0u   /* the 4 byte label buffer the function returns */
#define MMR_PAD_ENABLED  0x800765CCu   /* byte: the label is valid */

/* The 4 bytes at an address of any alignment, as the lwl / lwr pair loads them, and the swl / swr pair that stores them. */
static uint32_t b28b_lw4(const MmrGuest* g, uint32_t a)
{
    return (uint32_t)g->read_byte(a) | ((uint32_t)g->read_byte(a + 1u) << 8) | ((uint32_t)g->read_byte(a + 2u) << 16) | ((uint32_t)g->read_byte(a + 3u) << 24);
}

static void b28b_sw4(const MmrGuest* g, uint32_t a, uint32_t v)
{
    g->write_byte(a, (uint8_t)v);
    g->write_byte(a + 1u, (uint8_t)(v >> 8));
    g->write_byte(a + 2u, (uint8_t)(v >> 16));
    g->write_byte(a + 3u, (uint8_t)(v >> 24));
}

/* One node of the model part list: the fields +80 .. +137 of the source node s copied to the destination node d, loaded and stored in the order of the original (the nodes may overlap). */
static void b28b_copy_node(const MmrGuest* g, uint32_t s, uint32_t d)
{
    uint32_t t2, t3, t4, t5, v1;
    t2 = b28b_lw4(g, s + 84u);
    t3 = sext16(g->read_half(s + 88u));
    b28b_sw4(g, d + 84u, t2);
    g->write_half(d + 88u, (uint16_t)t3);
    t2 = b28b_lw4(g, s + 90u);
    t3 = sext16(g->read_half(s + 94u));
    b28b_sw4(g, d + 90u, t2);
    g->write_half(d + 94u, (uint16_t)t3);
    t2 = b28b_lw4(g, s + 96u);
    t3 = b28b_lw4(g, s + 100u);
    b28b_sw4(g, d + 96u, t2);
    b28b_sw4(g, d + 100u, t3);
    g->write_word(d + 104u, g->read_word(s + 104u));
    g->write_byte(d + 108u, g->read_byte(s + 108u));
    g->write_byte(d + 109u, g->read_byte(s + 109u));
    v1 = (g->read_word(d + 108u) & 0xFFC0FFFFu) | ((uint32_t)(g->read_half(s + 110u) & 0x3Fu) << 16);
    g->write_word(d + 108u, v1);                                                       /* bits 16-21 from the source half +110 ... */
    g->write_word(d + 108u, (v1 & 0xFF3FFFFFu) | (g->read_word(s + 108u) & 0x00C00000u));   /* ... then bits 22-23 from the source word +108 (read after the first store) */
    g->write_byte(d + 111u, g->read_byte(s + 111u));
    g->write_word(d + 112u, g->read_word(s + 112u));
    g->write_word(d + 116u, g->read_word(s + 116u));
    t2 = b28b_lw4(g, s + 120u);
    t3 = b28b_lw4(g, s + 124u);
    t4 = b28b_lw4(g, s + 128u);
    t5 = b28b_lw4(g, s + 132u);
    b28b_sw4(g, d + 120u, t2);
    b28b_sw4(g, d + 124u, t3);
    b28b_sw4(g, d + 128u, t4);
    b28b_sw4(g, d + 132u, t5);
    t2 = sext16(g->read_half(s + 136u));
    g->write_half(d + 136u, (uint16_t)t2);
    g->write_half(d + 80u, g->read_half(s + 80u));
}

/* EXE 0x800260E8 ModelInstanceCopy(dst, src): copies the instance fields +8 .. +59 of src to dst (+56 as the original builds it: the half +56, bits 16-17 from the half +58, bits 26-31 from the word +56
 * of src), then walks the part lists [[src+4]+8] and [[dst+4]+8] together (link word +12 of each node) and copies the node fields +80 .. +137 of every pair (b28b_copy_node). The loop ends when the
 * source list does. v0 and the other registers are not results (the caller reloads them). DECLINES (nothing written): an unaligned dst / src / model pointer / node (an address error in the
 * original), a destination list shorter than the source list (the original's `break`, then a spin), a chain of more than 256 pairs, and a store of the function that could reach a link word of the
 * chains (the nodes overlapping the stores: the link words read after are then not the ones read before). */
int mmr_model_instance_copy(const MmrGuest* g, uint32_t dst, uint32_t src)
{
    uint32_t sm, dm, t1, t0, p, q, v0, v1, t2, t3, t4, n = 0u, i, j;
    uint32_t ps[MMR_B28B_NODES_MAX], qs[MMR_B28B_NODES_MAX];
    if (((dst | src) & 3u) != 0u)
        return 0;
    sm = g->read_word(src + 4u);
    dm = g->read_word(dst + 4u);
    if (((sm | dm) & 3u) != 0u)
        return 0;
    t1 = g->read_word(sm + 8u);
    t0 = g->read_word(dm + 8u);
    for (p = t1, q = t0; p != 0u;) {                  /* the lists, walked before any store */
        if (q == 0u || ((p | q) & 3u) != 0u || n == MMR_B28B_NODES_MAX)
            return 0;
        ps[n] = p;
        qs[n] = q;
        ++n;
        p = g->read_word(p + 12u);
        q = g->read_word(q + 12u);
    }
    for (i = 0u; i < n; ++i) {                        /* no store of the function reaches a link word read at the end of any pair */
        for (j = 0u; j < n; ++j) {
            if (b27_overlap(dst + 8u, 52u, ps[j] + 12u, 4u) || b27_overlap(dst + 8u, 52u, qs[j] + 12u, 4u)
                || b27_overlap(qs[i] + 80u, 58u, ps[j] + 12u, 4u) || b27_overlap(qs[i] + 80u, 58u, qs[j] + 12u, 4u))
                return 0;
        }
    }
    g->write_word(dst + 8u, g->read_word(src + 8u));
    g->write_word(dst + 12u, g->read_word(src + 12u));
    t2 = b28b_lw4(g, src + 16u);
    t3 = b28b_lw4(g, src + 20u);
    b28b_sw4(g, dst + 16u, t2);
    b28b_sw4(g, dst + 20u, t3);
    t2 = b28b_lw4(g, src + 24u);
    t3 = b28b_lw4(g, src + 28u);
    b28b_sw4(g, dst + 24u, t2);
    b28b_sw4(g, dst + 28u, t3);
    t2 = b28b_lw4(g, src + 32u);
    t3 = sext16(g->read_half(src + 36u));
    b28b_sw4(g, dst + 32u, t2);
    g->write_half(dst + 36u, (uint16_t)t3);
    t2 = b28b_lw4(g, src + 38u);
    t3 = sext16(g->read_half(src + 42u));
    b28b_sw4(g, dst + 38u, t2);
    g->write_half(dst + 42u, (uint16_t)t3);
    t2 = g->read_word(src + 44u);
    t3 = g->read_word(src + 48u);
    t4 = g->read_word(src + 52u);
    g->write_word(dst + 44u, t2);
    g->write_word(dst + 48u, t3);
    g->write_word(dst + 52u, t4);
    v0 = g->read_half(src + 56u);
    g->write_half(dst + 56u, (uint16_t)v0);
    v1 = g->read_word(dst + 56u);
    v0 = g->read_half(src + 58u);
    v1 = (v1 & 0xFFFCFFFFu) | ((v0 & 3u) << 16);
    g->write_word(dst + 56u, v1);
    v0 = g->read_word(src + 56u);
    v1 = (v1 & 0x03FFFFFFu) | ((v0 >> 26) << 26);
    g->write_word(dst + 56u, v1);
    for (i = 0u; i < n; ++i)
        b28b_copy_node(g, ps[i], qs[i]);
    return 1;
}

/* EXE 0x800447AC VibrationInit(), `sp` the caller's (frame at sp - 32, saves at sp - 16 .. sp): for the 8 ports i: halfword 0x80078DD8 + 2 i = 0 and Record16Clear(0x80078DE8 + 16 i); then the half
 * 0x80078DC4 and the bytes 0x80078DC6 / 0x80078DC7 = 0 (the budget counters). No result. DECLINES an unaligned sp and a frame touching a cell it writes (the records, the halves, the budget cells). */
int mmr_vibration_init(const MmrGuest* g, uint32_t sp)
{
    uint32_t i;
    if ((sp & 3u) != 0u || b27_overlap(sp - 16u, 16u, MMR_VIB_BUDGET, MMR_VIB_RECORDS + 128u - MMR_VIB_BUDGET))
        return 0;
    for (i = 0u; i < 8u; ++i) {
        g->write_half(MMR_VIB_HALVES + 2u * i, 0u);
        (void)mmr_record16_clear(g, MMR_VIB_RECORDS + 16u * i);      /* an aligned constant record: never declines */
    }
    g->write_half(MMR_VIB_BUDGET, 0u);
    g->write_byte(MMR_VIB_BUDGET + 2u, 0u);
    g->write_byte(MMR_VIB_BUDGET + 3u, 0u);
    return 1;
}

/* 4 bytes of the label table to the label buffer. */
static void b28b_label(const MmrGuest* g, uint32_t n)
{
    b28b_sw4(g, MMR_PAD_BUFFER, b28b_lw4(g, MMR_PAD_LABELS + 4u * n));
}

/* The multitap test the function makes twice: the label is valid (flag byte not 0) and no multitap is present on the pad (second = 0 / 1) and the short flag is 0: the label is cut after its first character. */
static void b28b_label_cut(const MmrGuest* g, uint32_t second, uint32_t short_flag)
{
    if (g->read_byte(MMR_PAD_ENABLED) != 0u && (mmr_pad_multitap_present(g, second) & 0xFFFFu) == 0u && (short_flag & 0xFFu) == 0u)
        g->write_byte(MMR_PAD_BUFFER + 1u, 0u);
}

/* EXE 0x8002F860 PadPortLabelByPort(port, short_flag), `sp` the caller's (frame at sp - 32, saves at sp - 16 .. sp - 4): the 4 byte label of a port code in the buffer 0x800765D0 (v0 = the buffer). The first
 * label is '---' and the flag byte 0x800765CC is 1; port code (s16) 0 / 1 / 2 / 3 = labels 1 / 2 / 3 / 4 of the table 0x80063BC0 ('1-A', '1-B', '1-C', '1-D'; the table is read as 4 bytes at run time),
 * any other code clears the flag; the flag is set again, and when it was set and PadMultitapPresent(0) is 0 and short_flag & 0xFF is 0 the byte +1 of the buffer is zeroed (the label is cut after
 * its first character). Then the code (s16) minus 4, when below 16 (unsigned), is looked up in the word table 0x80063BE4: its target 0x8002FA00 / FA2C / FA58 / FA84 = the labels 5 .. 8 ('2-A' .. '2-D')
 * copied over the buffer, 0x8002FAB0 = the flag cleared; a code outside 4 .. 19 clears the flag; with the flag set the same multitap test (PadMultitapPresent(16)) cuts the label. DECLINES an unaligned
 * sp, a frame touching a cell the function reads or writes, and a jump table target the original does not have (read before any store). */
int mmr_pad_port_label_by_port(const MmrGuest* g, uint32_t port, uint32_t short_flag, uint32_t sp, uint32_t* v0)
{
    uint32_t code = sext16(port), idx = sext16(port - 4u), tgt = 0u;
    if ((sp & 3u) != 0u || b27_overlap(sp - 16u, 12u, MMR_PAD_LABELS, 0x64u) || b27_overlap(sp - 16u, 12u, 0x80076498u, 0x24u)
        || b27_overlap(sp - 16u, 12u, MMR_PAD_ENABLED, 8u))
        return 0;
    if (idx < 16u) {
        tgt = g->read_word(MMR_PAD_JUMPS + 4u * idx);
        if (tgt != 0x8002FA00u && tgt != 0x8002FA2Cu && tgt != 0x8002FA58u && tgt != 0x8002FA84u && tgt != 0x8002FAB0u)
            return 0;
    }
    b28b_label(g, 0u);
    g->write_byte(MMR_PAD_ENABLED, 1u);
    if (code < 4u)
        b28b_label(g, code + 1u);
    else
        g->write_byte(MMR_PAD_ENABLED, 0u);
    b28b_label_cut(g, 0u, short_flag);
    g->write_byte(MMR_PAD_ENABLED, 1u);
    if (idx < 16u && tgt != 0x8002FAB0u)
        b28b_label(g, 5u + ((tgt - 0x8002FA00u) / 0x2Cu));
    else
        g->write_byte(MMR_PAD_ENABLED, 0u);
    b28b_label_cut(g, 16u, short_flag);
    *v0 = MMR_PAD_BUFFER;
    return 1;
}

/* EXE 0x8002114C CodeJumpsRelocate(size, oldBase, words, delta): for the words of the code block (size bytes: a0 > 0 steps by 4 while the count stays positive, a negative size runs once) whose top 5
 * bits are 1 (a j or jal) and whose 26-bit target (word index) lies in [oldBase / 4, (size + oldBase) / 4) (both masked to 26 bits), the word is rewritten with delta / 4 (arithmetic) subtracted. A size of 0 does
 * nothing. v0 = 0. The words are code the game runs afterwards from the heap: they are stored through the same store path as the original's (psx_mod_write_word reaches the executable-page notes of
 * the runtime like a CPU store; psx_mod_write_code_word would only add the "executable" mark that a CPU store does not make). DECLINES (nothing written) an unaligned `words`, a `size + oldBase` that
 * overflows (the original's `add` traps), a size below -0x7FFFFFFC (the original's `addi a0,a0,-4` traps), and a block that leaves the 2 MB of RAM (kuseg / kseg0 / kseg1 images). */
int mmr_code_jumps_relocate(const MmrGuest* g, uint32_t size, uint32_t old_base, uint32_t words, uint32_t delta, uint32_t* v0)
{
    uint32_t t1, t2, t3, cnt, w, v1, k;
    int64_t sum;
    if (size == 0u) {
        *v0 = 0u;
        return 1;
    }
    sum = (int64_t)(int32_t)size + (int64_t)(int32_t)old_base;
    if (sum > 0x7FFFFFFFLL || sum < -0x80000000LL || (int64_t)(int32_t)size - 4 < -0x80000000LL || (words & 3u) != 0u)
        return 0;
    cnt = (int32_t)size < 0 ? 1u : (size + 3u) / 4u;
    if ((words >> 29) != 0u && (words >> 29) != 4u && (words >> 29) != 5u)
        return 0;
    if (cnt > 0x80000u || (words & 0x1FFFFFFFu) + 4u * cnt > 0x00200000u)
        return 0;
    t1 = (old_base >> 2) & 0x03FFFFFFu;
    t2 = ((size + old_base) >> 2) & 0x03FFFFFFu;
    t3 = (uint32_t)((int32_t)delta >> 2);
    *v0 = 0u;
    for (k = 0u; k < cnt; ++k) {
        w = g->read_word(words + 4u * k);
        if ((w >> 27) != 1u)
            continue;
        v1 = w & 0x03FFFFFFu;
        if ((int32_t)(v1 - t2) >= 0 || (int32_t)(v1 - t1) < 0)
            continue;
        g->write_word(words + 4u * k, w - t3);
    }
    return 1;
}

/* GAME.BIN 0x8009B034 HudNop: `jr ra ; nop`, nothing is written, no register changes. */
int mmr_hud_nop(const MmrGuest* g)
{
    (void)g;
    return 1;
}

/* ---- Batch 28 28c: EXE CellPolysCollect 0x8001C330 (544 instructions, drawing). Where it is entered: by jal from CircuitBlockDraw (0x80020EF4, the one call site; that function has just lowered sp by 308 and saved
 * a0, v0, v1, fp, gp in its own frame, and reloads them after the call), arguments a0 = the block record, a1 = the cell row offset (v0 of the caller), a2 = the output pointer into the visible list of cell polygon
 * lists (0x800750D4 + 4 * [0x80070 5070]), a3 = the number of footprint points. Nothing is read after the call (checked on the jal: no caller-saved register, HI / LO not read; the original gives back v0, v1, s0 .. s7, fp, gp
 * and ra as it found them). The original is the lift of its 544 instructions (gen28c.py: named registers, one statement per instruction, the branch delay slots run before the jump, `add` / `addi` / `sub` overflow is
 * a decline, `mult` / `div` / `mflo` through a LO word): the footprint points of the table at 0x80075074 (8 bytes each: x, y) are copied to a local array at frame + 64, the top one (greatest y, then least x) starts a
 * walk of the outline (cross products of the edge vectors choose the next vertex, the byte offsets are kept in the arrays at frame + 160 and + 164), the two sides get their x slope per row (a div, skipped for a
 * zero height), then each row from the top (y >> 14, cut to the block's row count [a0 + 12]) takes the cell columns between the two edges (cut to [a0 + 8]) and walks the cell list of the block ([a0 + 24], index
 * [a0 + 20] * a1 + row * [a0 + 8] + column): a negative entry is a polygon list pointer, stored at a2 (word 0x80070 5070 counts them, at most 1024), a positive one is a count of bytes to skip.
 * The original's own frame (268 bytes: the register saves at sp .. sp + 51 and the local arrays) is real memory here: every load and store goes through the guest, so the locals are the original's bytes. The register
 * saves are dead (the caller's registers come back unchanged) and are not written: a load or store that touches those 52 bytes DECLINES, as does everything the original would fault on or trap on: an unaligned sp
 * (the saves), an unaligned or non-RAM / non-scratchpad load or store address (an address error), an `add` / `addi` / `sub` that overflows, and a turn count above MMR_B28C_STEPS (400000: the original runs for ever on a huge
 * row / column count) or more stores than the undo log holds. A declined call has undone every store (b13_undo). No GTE instruction is issued: the widescreen cull (it only rewrites mfc2 reads of SXY) and PGXP do not
 * touch this function, so neither declines it. The only register the original reads that the caller does not pass is t9 (the offset of the top vertex stays the caller's when the first point is (any x > 0x7FFF0000,
 * y = INT_MIN)): the adapter passes it. ---- */
#ifndef MMR_B28C_STEPS
#define MMR_B28C_STEPS 400000u
#endif

/* True where a word access of the original at `a` is aligned and inside the 2 MB of RAM (kuseg / kseg0 / kseg1 images) or the 1 KB scratchpad 0x1F800000 .. 0x1F8003FF (kuseg / kseg0 images only: the
 * game's stack lives there during the circuit draw). The guest bus (psx_mod_read_word / write_word) decodes both. */
static int b28c_ram(uint32_t a)
{
    uint32_t top = a >> 29, phys = a & 0x1FFFFFFFu;
    if ((a & 3u) != 0u)
        return 0;
    if (top == 0u || top == 4u || top == 5u)
        if (phys < 0x00200000u)
            return 1;
    return (top == 0u || top == 4u) && phys >= 0x1F800000u && phys < 0x1F800400u;
}

/* True where a load or store at `a` is such an access and does not touch the dead register saves at [sp, sp + 52). */
static int b28c_ok(uint32_t a, uint32_t sp)
{
    return b28c_ram(a) && a - sp >= 52u;
}

/* The R3000 `div` quotient (LO): a zero divisor gives -1 or 1 by the sign of the dividend (the code never reads it then), INT_MIN / -1 gives INT_MIN. */
static uint32_t b28c_div(uint32_t a, uint32_t b)
{
    int32_t n = (int32_t)a, d = (int32_t)b;
    if (d == 0)
        return n < 0 ? 1u : 0xFFFFFFFFu;
    if (n == INT32_MIN && d == -1)
        return 0x80000000u;
    return (uint32_t)(n / d);
}

#define B28C_LW(dst, ea) do { uint32_t a_ = (ea); if (!b28c_ok(a_, sp)) goto fail; (dst) = lg->read_word(a_); } while (0)
#define B28C_SW(ea, v) do { uint32_t a_ = (ea); if (!b28c_ok(a_, sp) || g_b13_log_n >= MMR_B13_LOG_MAX) goto fail; lg->write_word(a_, (v)); } while (0)
#define B28C_STEP() do { if (++steps > MMR_B28C_STEPS) goto fail; } while (0)

int mmr_cell_polys_collect(const MmrGuest* g, uint32_t sp0, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t t9)
{
    const MmrGuest* lg;
    uint32_t sp, lo = 0u, steps = 0u;
    uint32_t at = 0u, v0 = 0u, v1 = 0u, t0 = 0u, t1 = 0u, t2 = 0u, t3 = 0u, t4 = 0u, t5 = 0u, t6 = 0u, t7 = 0u, t8 = 0u;
    uint32_t s0 = 0u, s1 = 0u, s2 = 0u, s3 = 0u, s4 = 0u, s5 = 0u, s6 = 0u, s7 = 0u;
    if ((sp0 & 3u) != 0u || add_overflows(sp0, (uint32_t)-268))
        return 0;
    sp = sp0 - 268u;                                   /* the frame of the original */
    if (!b28c_ram(sp) || !b28c_ram(sp + 48u))
        return 0;
    lg = b15_logging_guest(g);
    s6 = 0x80070000u;   /* 8001C368 */
    B28C_LW(s6, s6 + 20592u);   /* 8001C36C */
    t0 = a3;   /* 8001C370 */
    at = 0x8000u;   /* 8001C374 */
    t1 = at;   /* 8001C378 */
    t1 = t1 << 16;   /* 8001C37C */
    t6 = 32767u;   /* 8001C380 */
    t6 = t6 << 16;   /* 8001C384 */
    t2 = 0u;   /* 8001C388 */
    if (add_overflows(sp, 64u)) goto fail;
    t5 = sp + 64u;   /* 8001C38C */
L_8001C390:
    B28C_STEP();
    at = 0x80070000u;   /* 8001C390 */
    at = at + t2;   /* 8001C394 */
    B28C_LW(t3, at + 20596u);   /* 8001C398 */
    at = 0x80070000u;   /* 8001C39C */
    at = at + t2;   /* 8001C3A0 */
    B28C_LW(t4, at + 20600u);   /* 8001C3A4 */
    B28C_SW(t5 + 0u, t3);   /* 8001C3A8 */
    B28C_SW(t5 + 4u, t4);   /* 8001C3AC */
    if (add_overflows(t5, 8u)) goto fail;
    t5 = t5 + 8u;   /* 8001C3B0 */
    at = (int32_t)t4 < (int32_t)t1 ? 1u : 0u;   /* 8001C3B4 */
    /* 8001C3B8 */ if (at != 0u) {
        if (add_overflows(t0, (uint32_t)-1)) goto fail;
        t0 = t0 - 1u;
        goto L_8001C3E0;
    }
    if (add_overflows(t0, (uint32_t)-1)) goto fail;
    t0 = t0 - 1u;   /* 8001C3BC */
    /* 8001C3C0 */ if (t4 != t1) {
        /* nop */
        goto L_8001C3D4;
    }
    /* nop */   /* 8001C3C4 */
    at = (int32_t)t6 < (int32_t)t3 ? 1u : 0u;   /* 8001C3C8 */
    /* 8001C3CC */ if (at != 0u) {
        /* nop */
        goto L_8001C3E0;
    }
    /* nop */   /* 8001C3D0 */
L_8001C3D4:
    t9 = t2;   /* 8001C3D4 */
    t6 = t3;   /* 8001C3D8 */
    t1 = t4;   /* 8001C3DC */
L_8001C3E0:
    /* 8001C3E0 */ if ((int32_t)t0 > 0) {
        if (add_overflows(t2, 8u)) goto fail;
        t2 = t2 + 8u;
        goto L_8001C390;
    }
    if (add_overflows(t2, 8u)) goto fail;
    t2 = t2 + 8u;   /* 8001C3E4 */
    a3 = a3 << 3;   /* 8001C3E8 */
    if (add_overflows(sp, 164u)) goto fail;
    s0 = sp + 164u;   /* 8001C3EC */
    s4 = t9;   /* 8001C3F0 */
    B28C_SW(s0 + 0u, t9);   /* 8001C3F4 */
    if (add_overflows(s0, 8u)) goto fail;
    s0 = s0 + 8u;   /* 8001C3F8 */
    t0 = 0u;   /* 8001C3FC */
L_8001C400:
    B28C_STEP();
    if (add_overflows(t9, 8u)) goto fail;
    t8 = t9 + 8u;   /* 8001C400 */
    at = (int32_t)t8 < (int32_t)a3 ? 1u : 0u;   /* 8001C404 */
    /* 8001C408 */ if (at != 0u) {
        /* nop */
        goto L_8001C414;
    }
    /* nop */   /* 8001C40C */
    t8 = 0u;   /* 8001C410 */
L_8001C414:
    if (add_overflows(t8, 8u)) goto fail;
    t7 = t8 + 8u;   /* 8001C414 */
    at = (int32_t)t7 < (int32_t)a3 ? 1u : 0u;   /* 8001C418 */
    /* 8001C41C */ if (at != 0u) {
        /* nop */
        goto L_8001C428;
    }
    /* nop */   /* 8001C420 */
    t7 = 0u;   /* 8001C424 */
L_8001C428:
    B28C_STEP();
    /* 8001C428 */ if (t7 == t9) {
        if (add_overflows(sp, t9)) goto fail;
        s1 = sp + t9;
        goto L_8001C4AC;
    }
    if (add_overflows(sp, t9)) goto fail;
    s1 = sp + t9;   /* 8001C42C */
    if (add_overflows(sp, t8)) goto fail;
    s2 = sp + t8;   /* 8001C430 */
    if (add_overflows(sp, t7)) goto fail;
    s3 = sp + t7;   /* 8001C434 */
    B28C_LW(t1, s1 + 64u);   /* 8001C438 */
    B28C_LW(t2, s2 + 64u);   /* 8001C43C */
    B28C_LW(t5, s3 + 64u);   /* 8001C440 */
    if (sub_overflows(t2, t1)) goto fail;
    t3 = t2 - t1;   /* 8001C444 */
    if (sub_overflows(t5, t1)) goto fail;
    t5 = t5 - t1;   /* 8001C448 */
    B28C_LW(t1, s1 + 68u);   /* 8001C44C */
    B28C_LW(t2, s2 + 68u);   /* 8001C450 */
    B28C_LW(t6, s3 + 68u);   /* 8001C454 */
    if (sub_overflows(t2, t1)) goto fail;
    t4 = t2 - t1;   /* 8001C458 */
    if (sub_overflows(t6, t1)) goto fail;
    t6 = t6 - t1;   /* 8001C45C */
    t3 = (uint32_t)((int32_t)t3 >> 14);   /* 8001C460 */
    t6 = (uint32_t)((int32_t)t6 >> 14);   /* 8001C464 */
    lo = (uint32_t)((int64_t)(int32_t)t3 * (int64_t)(int32_t)t6);   /* 8001C468 */
    t3 = lo;   /* 8001C46C */
    t4 = (uint32_t)((int32_t)t4 >> 14);   /* 8001C470 */
    t5 = (uint32_t)((int32_t)t5 >> 14);   /* 8001C474 */
    lo = (uint32_t)((int64_t)(int32_t)t4 * (int64_t)(int32_t)t5);   /* 8001C478 */
    t4 = lo;   /* 8001C47C */
    at = (int32_t)t4 < (int32_t)t3 ? 1u : 0u;   /* 8001C480 */
    /* 8001C484 */ if (at == 0u) {
        /* nop */
        goto L_8001C490;
    }
    /* nop */   /* 8001C488 */
    t8 = t7;   /* 8001C48C */
L_8001C490:
    if (add_overflows(t7, 8u)) goto fail;
    t7 = t7 + 8u;   /* 8001C490 */
    at = (int32_t)t7 < (int32_t)a3 ? 1u : 0u;   /* 8001C494 */
    /* 8001C498 */ if (at != 0u) {
        /* nop */
        goto L_8001C4A4;
    }
    /* nop */   /* 8001C49C */
    t7 = 0u;   /* 8001C4A0 */
L_8001C4A4:
    /* 8001C4A4 */
    /* nop */
    goto L_8001C428;
L_8001C4AC:
    t9 = t8;   /* 8001C4AC */
    B28C_SW(s0 + 0u, t8);   /* 8001C4B0 */
    if (add_overflows(s0, 8u)) goto fail;
    s0 = s0 + 8u;   /* 8001C4B4 */
    if (add_overflows(t0, 8u)) goto fail;
    t0 = t0 + 8u;   /* 8001C4B8 */
    at = (int32_t)a3 < (int32_t)t0 ? 1u : 0u;   /* 8001C4BC */
    /* 8001C4C0 */ if (at != 0u) {
        /* nop */
        goto L_8001C4D0;
    }
    /* nop */   /* 8001C4C4 */
    /* 8001C4C8 */ if (t9 != s4) {
        /* nop */
        goto L_8001C400;
    }
    /* nop */   /* 8001C4CC */
L_8001C4D0:
    t9 = 0x2000u;   /* 8001C4D0 */
    if (add_overflows(s0, (uint32_t)-8)) goto fail;
    s0 = s0 - 8u;   /* 8001C4D4 */
    B28C_LW(t2, s0 + 0u);   /* 8001C4D8 */
    /* nop */   /* 8001C4DC */
    if (add_overflows(sp, t2)) goto fail;
    t1 = sp + t2;   /* 8001C4E0 */
    B28C_LW(t1, t1 + 68u);   /* 8001C4E4 */
    if (add_overflows(s0, (uint32_t)-8)) goto fail;
    s0 = s0 - 8u;   /* 8001C4E8 */
    s1 = sp;   /* 8001C4EC */
    t3 = 0u;   /* 8001C4F0 */
L_8001C4F4:
    B28C_STEP();
    t4 = t1;   /* 8001C4F4 */
    B28C_SW(s1 + 160u, t2);   /* 8001C4F8 */
    if (add_overflows(s1, 8u)) goto fail;
    s1 = s1 + 8u;   /* 8001C4FC */
    B28C_LW(t2, s0 + 0u);   /* 8001C500 */
    if (add_overflows(s0, (uint32_t)-8)) goto fail;
    s0 = s0 - 8u;   /* 8001C504 */
    if (add_overflows(sp, t2)) goto fail;
    t0 = sp + t2;   /* 8001C508 */
    B28C_LW(t0, t0 + 68u);   /* 8001C50C */
    if (add_overflows(t3, 8u)) goto fail;
    t3 = t3 + 8u;   /* 8001C510 */
    at = (int32_t)t0 < (int32_t)t1 ? 1u : 0u;   /* 8001C514 */
    /* 8001C518 */ if (at != 0u) {
        t1 = t0;
        goto L_8001C4F4;
    }
    t1 = t0;   /* 8001C51C */
    at = (int32_t)t3 < 16 ? 1u : 0u;   /* 8001C520 */
    /* 8001C524 */ if (at == 0u) {
        /* nop */
        goto L_8001C530;
    }
    /* nop */   /* 8001C528 */
    t3 = 0x10u;   /* 8001C52C */
L_8001C530:
    B28C_SW(sp + 56u, t3);   /* 8001C530 */
    t4 = (uint32_t)((int32_t)t4 >> 14);   /* 8001C534 */
    B28C_SW(sp + 256u, t4);   /* 8001C538 */
    v1 = 0u;   /* 8001C53C */
    if (add_overflows(sp, 164u)) goto fail;
    s1 = sp + 164u;   /* 8001C540 */
    B28C_LW(t1, s1 + 0u);   /* 8001C544 */
    t3 = a3;   /* 8001C548 */
    if (add_overflows(t1, sp)) goto fail;
    t1 = t1 + sp;   /* 8001C54C */
    B28C_LW(t1, t1 + 68u);   /* 8001C550 */
L_8001C554:
    B28C_STEP();
    B28C_LW(t0, s1 + 8u);   /* 8001C554 */
    /* nop */   /* 8001C558 */
    if (add_overflows(t0, sp)) goto fail;
    t0 = t0 + sp;   /* 8001C55C */
    B28C_LW(t0, t0 + 68u);   /* 8001C560 */
    if (add_overflows(t3, (uint32_t)-8)) goto fail;
    t3 = t3 - 8u;   /* 8001C564 */
    /* 8001C568 */ if (t0 != t1) {
        t1 = t0;
        goto L_8001C580;
    }
    t1 = t0;   /* 8001C56C */
    if (add_overflows(v1, 8u)) goto fail;
    v1 = v1 + 8u;   /* 8001C570 */
    /* 8001C574 */ if ((int32_t)t3 > 0) {
        if (add_overflows(s1, 8u)) goto fail;
        s1 = s1 + 8u;
        goto L_8001C554;
    }
    if (add_overflows(s1, 8u)) goto fail;
    s1 = s1 + 8u;   /* 8001C578 */
    /* 8001C57C */
    t2 = v1;
    goto L_8001CB6C;
L_8001C580:
    t2 = v1;   /* 8001C580 */
    B28C_LW(t1, s1 + 0u);   /* 8001C584 */
    /* nop */   /* 8001C588 */
    if (add_overflows(t1, sp)) goto fail;
    t1 = t1 + sp;   /* 8001C58C */
    B28C_LW(t1, t1 + 68u);   /* 8001C590 */
L_8001C594:
    B28C_STEP();
    if (add_overflows(s1, 8u)) goto fail;
    s1 = s1 + 8u;   /* 8001C594 */
    B28C_LW(t0, s1 + 0u);   /* 8001C598 */
    /* nop */   /* 8001C59C */
    if (add_overflows(t0, sp)) goto fail;
    t0 = t0 + sp;   /* 8001C5A0 */
    B28C_LW(t0, t0 + 68u);   /* 8001C5A4 */
    if (add_overflows(t2, 8u)) goto fail;
    t2 = t2 + 8u;   /* 8001C5A8 */
    at = (int32_t)t0 < (int32_t)t1 ? 1u : 0u;   /* 8001C5AC */
    /* 8001C5B0 */ if (at != 0u) {
        t1 = t0;
        goto L_8001C594;
    }
    t1 = t0;   /* 8001C5B4 */
    B28C_SW(sp + 60u, t2);   /* 8001C5B8 */
    /* 8001C5BC */ if ((int32_t)t3 <= 0) {
        /* nop */
        goto L_8001CB6C;
    }
    /* nop */   /* 8001C5C0 */
    B28C_LW(t0, sp + 160u);   /* 8001C5C4 */
    v0 = 0x8u;   /* 8001C5C8 */
    if (add_overflows(sp, t0)) goto fail;
    t0 = sp + t0;   /* 8001C5CC */
    B28C_LW(s2, t0 + 64u);   /* 8001C5D0 */
    if (add_overflows(v1, sp)) goto fail;
    t0 = v1 + sp;   /* 8001C5D4 */
    B28C_LW(t0, t0 + 164u);   /* 8001C5D8 */
    /* nop */   /* 8001C5DC */
    if (add_overflows(sp, t0)) goto fail;
    t0 = sp + t0;   /* 8001C5E0 */
    B28C_LW(s3, t0 + 64u);   /* 8001C5E4 */
    B28C_LW(s0, t0 + 68u);   /* 8001C5E8 */
    /* nop */   /* 8001C5EC */
    s0 = (uint32_t)((int32_t)s0 >> 14);   /* 8001C5F0 */
    B28C_LW(t0, sp + 168u);   /* 8001C5F4 */
    /* nop */   /* 8001C5F8 */
    if (add_overflows(sp, t0)) goto fail;
    t0 = sp + t0;   /* 8001C5FC */
    B28C_LW(s4, t0 + 68u);   /* 8001C600 */
    /* nop */   /* 8001C604 */
    s4 = (uint32_t)((int32_t)s4 >> 14);   /* 8001C608 */
    B28C_LW(t1, sp + 160u);   /* 8001C60C */
    /* nop */   /* 8001C610 */
    if (add_overflows(sp, t1)) goto fail;
    t2 = sp + t1;   /* 8001C614 */
    B28C_LW(t1, t2 + 68u);   /* 8001C618 */
    /* nop */   /* 8001C61C */
    t1 = (uint32_t)((int32_t)t1 >> 14);   /* 8001C620 */
    if (sub_overflows(t1, s4)) goto fail;
    t1 = t1 - s4;   /* 8001C624 */
    B28C_LW(s4, t0 + 64u);   /* 8001C628 */
    B28C_LW(t2, t2 + 64u);   /* 8001C62C */
    /* nop */   /* 8001C630 */
    if (sub_overflows(s4, t2)) goto fail;
    s4 = s4 - t2;   /* 8001C634 */
    lo = b28c_div(s4, t1);   /* 8001C638 */
    /* 8001C63C */ if (t1 == 0u) {
        /* nop */
        goto L_8001C648;
    }
    /* nop */   /* 8001C640 */
    s4 = lo;   /* 8001C644 */
L_8001C648:
    if (add_overflows(v1, sp)) goto fail;
    t0 = v1 + sp;   /* 8001C648 */
    B28C_LW(t0, t0 + 172u);   /* 8001C64C */
    /* nop */   /* 8001C650 */
    if (add_overflows(sp, t0)) goto fail;
    t0 = sp + t0;   /* 8001C654 */
    B28C_LW(s5, t0 + 68u);   /* 8001C658 */
    /* nop */   /* 8001C65C */
    s5 = (uint32_t)((int32_t)s5 >> 14);   /* 8001C660 */
    if (add_overflows(v1, sp)) goto fail;
    t1 = v1 + sp;   /* 8001C664 */
    B28C_LW(t1, t1 + 164u);   /* 8001C668 */
    /* nop */   /* 8001C66C */
    if (add_overflows(sp, t1)) goto fail;
    t2 = sp + t1;   /* 8001C670 */
    B28C_LW(t1, t2 + 68u);   /* 8001C674 */
    /* nop */   /* 8001C678 */
    t1 = (uint32_t)((int32_t)t1 >> 14);   /* 8001C67C */
    if (sub_overflows(t1, s5)) goto fail;
    t1 = t1 - s5;   /* 8001C680 */
    B28C_LW(s5, t0 + 64u);   /* 8001C684 */
    B28C_LW(t2, t2 + 64u);   /* 8001C688 */
    /* nop */   /* 8001C68C */
    if (sub_overflows(s5, t2)) goto fail;
    s5 = s5 - t2;   /* 8001C690 */
    lo = b28c_div(s5, t1);   /* 8001C694 */
    /* 8001C698 */ if (t1 == 0u) {
        /* nop */
        goto L_8001C6A4;
    }
    /* nop */   /* 8001C69C */
    s5 = lo;   /* 8001C6A0 */
L_8001C6A4:
    B28C_LW(t0, a0 + 20u);   /* 8001C6A4 */
    B28C_LW(t8, a0 + 8u);   /* 8001C6A8 */
    lo = (uint32_t)((int64_t)(int32_t)t0 * (int64_t)(int32_t)a1);   /* 8001C6AC */
    B28C_LW(t7, a0 + 24u);   /* 8001C6B0 */
    if (add_overflows(v1, 8u)) goto fail;
    v1 = v1 + 8u;   /* 8001C6B4 */
    s7 = lo;   /* 8001C6B8 */
L_8001C6BC:
    B28C_STEP();
    B28C_LW(t0, sp + 256u);   /* 8001C6BC */
    if (add_overflows(sp, v1)) goto fail;
    t1 = sp + v1;   /* 8001C6C0 */
    at = (int32_t)t0 < (int32_t)s0 ? 1u : 0u;   /* 8001C6C4 */
    /* 8001C6C8 */ if (at == 0u) {
        if (add_overflows(sp, v0)) goto fail;
        t0 = sp + v0;
        goto L_8001CA28;
    }
    if (add_overflows(sp, v0)) goto fail;
    t0 = sp + v0;   /* 8001C6CC */
    B28C_LW(t0, t0 + 160u);   /* 8001C6D0 */
    B28C_LW(t1, t1 + 164u);   /* 8001C6D4 */
    if (add_overflows(sp, t0)) goto fail;
    t0 = sp + t0;   /* 8001C6D8 */
    B28C_LW(t0, t0 + 68u);   /* 8001C6DC */
    if (add_overflows(sp, t1)) goto fail;
    t1 = sp + t1;   /* 8001C6E0 */
    B28C_LW(t1, t1 + 68u);   /* 8001C6E4 */
    /* nop */   /* 8001C6E8 */
    at = (int32_t)t1 < (int32_t)t0 ? 1u : 0u;   /* 8001C6EC */
    /* 8001C6F0 */ if (at == 0u) {
        /* nop */
        goto L_8001C704;
    }
    /* nop */   /* 8001C6F4 */
    s1 = (uint32_t)((int32_t)t0 >> 14);   /* 8001C6F8 */
    /* 8001C6FC */
    t5 = 0x1u;
    goto L_8001C71C;
L_8001C704:
    at = (int32_t)t0 < (int32_t)t1 ? 1u : 0u;   /* 8001C704 */
    /* 8001C708 */ if (at == 0u) {
        s1 = (uint32_t)((int32_t)t1 >> 14);
        goto L_8001C718;
    }
    s1 = (uint32_t)((int32_t)t1 >> 14);   /* 8001C70C */
    /* 8001C710 */
    t5 = 0x2u;
    goto L_8001C71C;
L_8001C718:
    t5 = 0x3u;   /* 8001C718 */
L_8001C71C:
    /* 8001C71C */ if ((int32_t)s1 >= 0) {
        B28C_LW(t2, a0 + 12u);
        goto L_8001C728;
    }
    B28C_LW(t2, a0 + 12u);   /* 8001C720 */
    s1 = 0u;   /* 8001C724 */
L_8001C728:
    /* nop */   /* 8001C728 */
    at = (int32_t)s0 < (int32_t)t2 ? 1u : 0u;   /* 8001C72C */
    /* 8001C730 */ if (at != 0u) {
        /* nop */
        goto L_8001C778;
    }
    /* nop */   /* 8001C734 */
    at = (int32_t)s1 < (int32_t)t2 ? 1u : 0u;   /* 8001C738 */
    /* 8001C73C */ if (at != 0u) {
        /* nop */
        goto L_8001C750;
    }
    /* nop */   /* 8001C740 */
    if (sub_overflows(s0, s1)) goto fail;
    t1 = s0 - s1;   /* 8001C744 */
    /* 8001C748 */
    s0 = s1 | s1;
    goto L_8001C75C;
L_8001C750:
    if (add_overflows(t2, (uint32_t)-1)) goto fail;
    t2 = t2 - 1u;   /* 8001C750 */
    if (sub_overflows(s0, t2)) goto fail;
    t1 = s0 - t2;   /* 8001C754 */
    s0 = t2 | t2;   /* 8001C758 */
L_8001C75C:
    lo = (uint32_t)((int64_t)(int32_t)t1 * (int64_t)(int32_t)s4);   /* 8001C75C */
    t2 = lo;   /* 8001C760 */
    if (add_overflows(s2, t2)) goto fail;
    s2 = s2 + t2;   /* 8001C764 */
    /* nop */   /* 8001C768 */
    lo = (uint32_t)((int64_t)(int32_t)t1 * (int64_t)(int32_t)s5);   /* 8001C76C */
    t2 = lo;   /* 8001C770 */
    if (add_overflows(s3, t2)) goto fail;
    s3 = s3 + t2;   /* 8001C774 */
L_8001C778:
    t0 = t5;   /* 8001C778 */
    at = (int32_t)s1 < (int32_t)s0 ? 1u : 0u;   /* 8001C77C */
    /* 8001C780 */ if (at == 0u) {
        t1 = t0 & 0x1u;
        goto L_8001C900;
    }
    t1 = t0 & 0x1u;   /* 8001C784 */
    /* 8001C788 */ if (t1 == 0u) {
        /* nop */
        goto L_8001C7A0;
    }
    /* nop */   /* 8001C78C */
    if (sub_overflows(s2, t9)) goto fail;
    t2 = s2 - t9;   /* 8001C790 */
    t2 = (uint32_t)((int32_t)t2 >> 14);   /* 8001C794 */
    /* 8001C798 */
    t0 = t0 & 0xFFFEu;
    goto L_8001C7BC;
L_8001C7A0:
    /* 8001C7A0 */ if ((int32_t)s4 >= 0) {
        /* nop */
        goto L_8001C7B0;
    }
    /* nop */   /* 8001C7A4 */
    /* 8001C7A8 */
    if (add_overflows(s2, s4)) goto fail;
    t2 = s2 + s4;
    goto L_8001C7B4;
L_8001C7B0:
    if (sub_overflows(s2, s4)) goto fail;
    t2 = s2 - s4;   /* 8001C7B0 */
L_8001C7B4:
    if (sub_overflows(t2, t9)) goto fail;
    t2 = t2 - t9;   /* 8001C7B4 */
    t2 = (uint32_t)((int32_t)t2 >> 14);   /* 8001C7B8 */
L_8001C7BC:
    /* 8001C7BC */ if ((int32_t)t2 >= 0) {
        /* nop */
        goto L_8001C7C8;
    }
    /* nop */   /* 8001C7C0 */
    t2 = 0u;   /* 8001C7C4 */
L_8001C7C8:
    t1 = t0 & 0x2u;   /* 8001C7C8 */
    /* 8001C7CC */ if (t1 == 0u) {
        /* nop */
        goto L_8001C7E4;
    }
    /* nop */   /* 8001C7D0 */
    if (add_overflows(s3, t9)) goto fail;
    t3 = s3 + t9;   /* 8001C7D4 */
    t3 = (uint32_t)((int32_t)t3 >> 14);   /* 8001C7D8 */
    /* 8001C7DC */
    t0 = t0 & 0xFFFDu;
    goto L_8001C800;
L_8001C7E4:
    /* 8001C7E4 */ if ((int32_t)s5 <= 0) {
        /* nop */
        goto L_8001C7F4;
    }
    /* nop */   /* 8001C7E8 */
    /* 8001C7EC */
    if (add_overflows(s3, s5)) goto fail;
    t3 = s3 + s5;
    goto L_8001C7F8;
L_8001C7F4:
    if (sub_overflows(s3, s5)) goto fail;
    t3 = s3 - s5;   /* 8001C7F4 */
L_8001C7F8:
    if (add_overflows(t3, t9)) goto fail;
    t3 = t3 + t9;   /* 8001C7F8 */
    t3 = (uint32_t)((int32_t)t3 >> 14);   /* 8001C7FC */
L_8001C800:
    at = (int32_t)t3 < (int32_t)t8 ? 1u : 0u;   /* 8001C800 */
    /* 8001C804 */ if (at != 0u) {
        /* nop */
        goto L_8001C810;
    }
    /* nop */   /* 8001C808 */
    if (add_overflows(t8, (uint32_t)-1)) goto fail;
    t3 = t8 - 1u;   /* 8001C80C */
L_8001C810:
    /* 8001C810 */
    /* nop */
    goto L_8001C860;
L_8001C818:
    B28C_STEP();
    /* 8001C818 */ if ((int32_t)s4 >= 0) {
        if (sub_overflows(s4, t9)) goto fail;
        t2 = s4 - t9;
        goto L_8001C828;
    }
    if (sub_overflows(s4, t9)) goto fail;
    t2 = s4 - t9;   /* 8001C81C */
    /* 8001C820 */
    if (add_overflows(s2, t2)) goto fail;
    t2 = s2 + t2;
    goto L_8001C82C;
L_8001C828:
    if (sub_overflows(s2, t2)) goto fail;
    t2 = s2 - t2;   /* 8001C828 */
L_8001C82C:
    /* 8001C82C */ if ((int32_t)t2 >= 0) {
        t2 = (uint32_t)((int32_t)t2 >> 14);
        goto L_8001C838;
    }
    t2 = (uint32_t)((int32_t)t2 >> 14);   /* 8001C830 */
    t2 = 0u;   /* 8001C834 */
L_8001C838:
    /* 8001C838 */ if ((int32_t)s5 <= 0) {
        if (add_overflows(s5, t9)) goto fail;
        t3 = s5 + t9;
        goto L_8001C848;
    }
    if (add_overflows(s5, t9)) goto fail;
    t3 = s5 + t9;   /* 8001C83C */
    /* 8001C840 */
    if (add_overflows(s3, t3)) goto fail;
    t3 = s3 + t3;
    goto L_8001C84C;
L_8001C848:
    if (sub_overflows(s3, t3)) goto fail;
    t3 = s3 - t3;   /* 8001C848 */
L_8001C84C:
    t3 = (uint32_t)((int32_t)t3 >> 14);   /* 8001C84C */
    at = (int32_t)t3 < (int32_t)t8 ? 1u : 0u;   /* 8001C850 */
    /* 8001C854 */ if (at != 0u) {
        /* nop */
        goto L_8001C860;
    }
    /* nop */   /* 8001C858 */
    if (add_overflows(t8, (uint32_t)-1)) goto fail;
    t3 = t8 - 1u;   /* 8001C85C */
L_8001C860:
    lo = (uint32_t)((int64_t)(int32_t)t8 * (int64_t)(int32_t)s0);   /* 8001C860 */
    if (sub_overflows(t3, t2)) goto fail;
    t3 = t3 - t2;   /* 8001C864 */
    if (add_overflows(t3, 1u)) goto fail;
    t3 = t3 + 1u;   /* 8001C868 */
    if (add_overflows(t3, s6)) goto fail;
    t1 = t3 + s6;   /* 8001C86C */
    if (add_overflows(t1, (uint32_t)-1024)) goto fail;
    t1 = t1 - 1024u;   /* 8001C870 */
    /* 8001C874 */ if ((int32_t)t1 < 0) {
        /* nop */
        goto L_8001C880;
    }
    /* nop */   /* 8001C878 */
    if (add_overflows(t1, (uint32_t)-1025)) goto fail;
    t3 = t1 - 1025u;   /* 8001C87C */
L_8001C880:
    if (add_overflows(s7, t2)) goto fail;
    t2 = s7 + t2;   /* 8001C880 */
    t1 = lo;   /* 8001C884 */
    if (add_overflows(t1, t2)) goto fail;
    t2 = t1 + t2;   /* 8001C888 */
    t2 = t2 << 2;   /* 8001C88C */
    if (add_overflows(t2, t7)) goto fail;
    t1 = t2 + t7;   /* 8001C890 */
    /* 8001C894 */ if ((int32_t)t3 <= 0) {
        /* nop */
        goto L_8001C8E0;
    }
    /* nop */   /* 8001C898 */
L_8001C89C:
    B28C_STEP();
    B28C_LW(t2, t1 + 0u);   /* 8001C89C */
    if (add_overflows(t1, 4u)) goto fail;
    t1 = t1 + 4u;   /* 8001C8A0 */
    /* 8001C8A4 */ if ((int32_t)t2 < 0) {
        /* nop */
        goto L_8001C8CC;
    }
    /* nop */   /* 8001C8A8 */
    if (add_overflows(t1, t2)) goto fail;
    t1 = t1 + t2;   /* 8001C8AC */
    t2 = (uint32_t)((int32_t)t2 >> 2);   /* 8001C8B0 */
    if (sub_overflows(t3, t2)) goto fail;
    t3 = t3 - t2;   /* 8001C8B4 */
    if (add_overflows(t3, (uint32_t)-1)) goto fail;
    t3 = t3 - 1u;   /* 8001C8B8 */
    /* 8001C8BC */ if ((int32_t)t3 > 0) {
        /* nop */
        goto L_8001C89C;
    }
    /* nop */   /* 8001C8C0 */
    /* 8001C8C4 */
    if (add_overflows(s2, s4)) goto fail;
    s2 = s2 + s4;
    goto L_8001C8E4;
L_8001C8CC:
    B28C_SW(a2 + 0u, t2);   /* 8001C8CC */
    if (add_overflows(a2, 4u)) goto fail;
    a2 = a2 + 4u;   /* 8001C8D0 */
    if (add_overflows(t3, (uint32_t)-1)) goto fail;
    t3 = t3 - 1u;   /* 8001C8D4 */
    /* 8001C8D8 */ if ((int32_t)t3 > 0) {
        if (add_overflows(s6, 1u)) goto fail;
        s6 = s6 + 1u;
        goto L_8001C89C;
    }
    if (add_overflows(s6, 1u)) goto fail;
    s6 = s6 + 1u;   /* 8001C8DC */
L_8001C8E0:
    if (add_overflows(s2, s4)) goto fail;
    s2 = s2 + s4;   /* 8001C8E0 */
L_8001C8E4:
    if (add_overflows(s3, s5)) goto fail;
    s3 = s3 + s5;   /* 8001C8E4 */
    if (add_overflows(s0, (uint32_t)-1)) goto fail;
    s0 = s0 - 1u;   /* 8001C8E8 */
    at = (int32_t)s0 < (int32_t)s1 ? 1u : 0u;   /* 8001C8EC */
    /* 8001C8F0 */ if (at == 0u) {
        /* nop */
        goto L_8001C818;
    }
    /* nop */   /* 8001C8F4 */
    /* 8001C8F8 */ if (s0 == 0u) {
        /* nop */
        goto L_8001C818;
    }
    /* nop */   /* 8001C8FC */
L_8001C900:
    t0 = t5 & 0x1u;   /* 8001C900 */
    /* 8001C904 */ if (t0 == 0u) {
        /* nop */
        goto L_8001C97C;
    }
    /* nop */   /* 8001C908 */
    B28C_LW(t0, sp + 56u);   /* 8001C90C */
    /* nop */   /* 8001C910 */
    if (add_overflows(t0, (uint32_t)-8)) goto fail;
    t0 = t0 - 8u;   /* 8001C914 */
    at = (int32_t)v0 < (int32_t)t0 ? 1u : 0u;   /* 8001C918 */
    /* 8001C91C */ if (at == 0u) {
        if (add_overflows(a3, (uint32_t)-16)) goto fail;
        t2 = a3 - 16u;
        goto L_8001C978;
    }
    if (add_overflows(a3, (uint32_t)-16)) goto fail;
    t2 = a3 - 16u;   /* 8001C920 */
    if (sub_overflows(v0, t2)) goto fail;
    t1 = v0 - t2;   /* 8001C924 */
    /* 8001C928 */ if ((int32_t)t1 > 0) {
        if (add_overflows(sp, v0)) goto fail;
        t0 = sp + v0;
        goto L_8001C978;
    }
    if (add_overflows(sp, v0)) goto fail;
    t0 = sp + v0;   /* 8001C92C */
    B28C_LW(t1, t0 + 168u);   /* 8001C930 */
    B28C_LW(t0, t0 + 160u);   /* 8001C934 */
    /* nop */   /* 8001C938 */
    if (add_overflows(sp, t0)) goto fail;
    t2 = sp + t0;   /* 8001C93C */
    B28C_LW(t0, t2 + 68u);   /* 8001C940 */
    if (add_overflows(sp, t1)) goto fail;
    t3 = sp + t1;   /* 8001C944 */
    t0 = (uint32_t)((int32_t)t0 >> 14);   /* 8001C948 */
    B28C_LW(t1, t3 + 68u);   /* 8001C94C */
    B28C_LW(s4, t2 + 64u);   /* 8001C950 */
    t1 = (uint32_t)((int32_t)t1 >> 14);   /* 8001C954 */
    if (sub_overflows(t0, t1)) goto fail;
    t0 = t0 - t1;   /* 8001C958 */
    B28C_LW(t1, t3 + 64u);   /* 8001C95C */
    /* nop */   /* 8001C960 */
    if (sub_overflows(t1, s4)) goto fail;
    s4 = t1 - s4;   /* 8001C964 */
    lo = b28c_div(s4, t0);   /* 8001C968 */
    /* 8001C96C */ if (t0 == 0u) {
        /* nop */
        goto L_8001C978;
    }
    /* nop */   /* 8001C970 */
    s4 = lo;   /* 8001C974 */
L_8001C978:
    if (add_overflows(v0, 8u)) goto fail;
    v0 = v0 + 8u;   /* 8001C978 */
L_8001C97C:
    t0 = t5 & 0x2u;   /* 8001C97C */
    /* 8001C980 */ if (t0 == 0u) {
        /* nop */
        goto L_8001CA00;
    }
    /* nop */   /* 8001C984 */
    B28C_LW(t0, sp + 60u);   /* 8001C988 */
    /* nop */   /* 8001C98C */
    if (add_overflows(t0, (uint32_t)-8)) goto fail;
    t0 = t0 - 8u;   /* 8001C990 */
    at = (int32_t)v1 < (int32_t)t0 ? 1u : 0u;   /* 8001C994 */
    /* 8001C998 */ if (at == 0u) {
        /* nop */
        goto L_8001C9FC;
    }
    /* nop */   /* 8001C99C */
    if (add_overflows(a3, (uint32_t)-16)) goto fail;
    t2 = a3 - 16u;   /* 8001C9A0 */
    if (sub_overflows(v1, t2)) goto fail;
    t1 = v1 - t2;   /* 8001C9A4 */
    /* 8001C9A8 */ if ((int32_t)t1 > 0) {
        /* nop */
        goto L_8001C9FC;
    }
    /* nop */   /* 8001C9AC */
    if (add_overflows(sp, v1)) goto fail;
    t0 = sp + v1;   /* 8001C9B0 */
    B28C_LW(t1, t0 + 172u);   /* 8001C9B4 */
    B28C_LW(t0, t0 + 164u);   /* 8001C9B8 */
    /* nop */   /* 8001C9BC */
    if (add_overflows(sp, t0)) goto fail;
    t2 = sp + t0;   /* 8001C9C0 */
    B28C_LW(t0, t2 + 68u);   /* 8001C9C4 */
    if (add_overflows(sp, t1)) goto fail;
    t3 = sp + t1;   /* 8001C9C8 */
    t0 = (uint32_t)((int32_t)t0 >> 14);   /* 8001C9CC */
    B28C_LW(t1, t3 + 68u);   /* 8001C9D0 */
    B28C_LW(s5, t2 + 64u);   /* 8001C9D4 */
    t1 = (uint32_t)((int32_t)t1 >> 14);   /* 8001C9D8 */
    if (sub_overflows(t0, t1)) goto fail;
    t0 = t0 - t1;   /* 8001C9DC */
    B28C_LW(t1, t3 + 64u);   /* 8001C9E0 */
    /* nop */   /* 8001C9E4 */
    if (sub_overflows(t1, s5)) goto fail;
    s5 = t1 - s5;   /* 8001C9E8 */
    lo = b28c_div(s5, t0);   /* 8001C9EC */
    /* 8001C9F0 */ if (t0 == 0u) {
        /* nop */
        goto L_8001C9FC;
    }
    /* nop */   /* 8001C9F4 */
    s5 = lo;   /* 8001C9F8 */
L_8001C9FC:
    if (add_overflows(v1, 8u)) goto fail;
    v1 = v1 + 8u;   /* 8001C9FC */
L_8001CA00:
    B28C_LW(t1, sp + 56u);   /* 8001CA00 */
    B28C_LW(t2, sp + 60u);   /* 8001CA04 */
    at = (int32_t)v0 < (int32_t)t1 ? 1u : 0u;   /* 8001CA08 */
    /* 8001CA0C */ if (at == 0u) {
        /* nop */
        goto L_8001CA28;
    }
    /* nop */   /* 8001CA10 */
    at = (int32_t)v1 < (int32_t)t2 ? 1u : 0u;   /* 8001CA14 */
    /* 8001CA18 */ if (at == 0u) {
        /* nop */
        goto L_8001CA28;
    }
    /* nop */   /* 8001CA1C */
    /* 8001CA20 */
    /* nop */
    goto L_8001C6BC;
L_8001CA28:
    s4 = (uint32_t)((int32_t)s4 >> 1);   /* 8001CA28 */
    s5 = (uint32_t)((int32_t)s5 >> 1);   /* 8001CA2C */
    if (sub_overflows(s2, s4)) goto fail;
    s2 = s2 - s4;   /* 8001CA30 */
    if (sub_overflows(s3, s5)) goto fail;
    s3 = s3 - s5;   /* 8001CA34 */
    B28C_LW(t0, sp + 256u);   /* 8001CA38 */
    B28C_LW(t2, a0 + 12u);   /* 8001CA3C */
    at = (int32_t)s0 < (int32_t)t0 ? 1u : 0u;   /* 8001CA40 */
    /* 8001CA44 */ if (at != 0u) {
        /* nop */
        goto L_8001CB6C;
    }
    /* nop */   /* 8001CA48 */
    /* 8001CA4C */ if ((int32_t)s0 < 0) {
        /* nop */
        goto L_8001CB6C;
    }
    /* nop */   /* 8001CA50 */
    at = (int32_t)s0 < (int32_t)t2 ? 1u : 0u;   /* 8001CA54 */
    /* 8001CA58 */ if (at == 0u) {
        t1 = t0 & 0x1u;
        goto L_8001CB6C;
    }
    t1 = t0 & 0x1u;   /* 8001CA5C */
    /* 8001CA60 */ if (t1 == 0u) {
        /* nop */
        goto L_8001CA78;
    }
    /* nop */   /* 8001CA64 */
    if (sub_overflows(s2, t9)) goto fail;
    t2 = s2 - t9;   /* 8001CA68 */
    t2 = (uint32_t)((int32_t)t2 >> 14);   /* 8001CA6C */
    /* 8001CA70 */
    t0 = t0 & 0xFFFEu;
    goto L_8001CA94;
L_8001CA78:
    /* 8001CA78 */ if ((int32_t)s4 >= 0) {
        /* nop */
        goto L_8001CA88;
    }
    /* nop */   /* 8001CA7C */
    /* 8001CA80 */
    if (add_overflows(s2, s4)) goto fail;
    t2 = s2 + s4;
    goto L_8001CA8C;
L_8001CA88:
    if (sub_overflows(s2, s4)) goto fail;
    t2 = s2 - s4;   /* 8001CA88 */
L_8001CA8C:
    if (sub_overflows(t2, t9)) goto fail;
    t2 = t2 - t9;   /* 8001CA8C */
    t2 = (uint32_t)((int32_t)t2 >> 14);   /* 8001CA90 */
L_8001CA94:
    /* 8001CA94 */ if ((int32_t)t2 >= 0) {
        /* nop */
        goto L_8001CAA0;
    }
    /* nop */   /* 8001CA98 */
    t2 = 0u;   /* 8001CA9C */
L_8001CAA0:
    t1 = t0 & 0x2u;   /* 8001CAA0 */
    /* 8001CAA4 */ if (t1 == 0u) {
        /* nop */
        goto L_8001CABC;
    }
    /* nop */   /* 8001CAA8 */
    if (add_overflows(s3, t9)) goto fail;
    t3 = s3 + t9;   /* 8001CAAC */
    t3 = (uint32_t)((int32_t)t3 >> 14);   /* 8001CAB0 */
    /* 8001CAB4 */
    t0 = t0 & 0xFFFDu;
    goto L_8001CAD8;
L_8001CABC:
    /* 8001CABC */ if ((int32_t)s5 <= 0) {
        /* nop */
        goto L_8001CACC;
    }
    /* nop */   /* 8001CAC0 */
    /* 8001CAC4 */
    if (add_overflows(s3, s5)) goto fail;
    t3 = s3 + s5;
    goto L_8001CAD0;
L_8001CACC:
    if (sub_overflows(s3, s5)) goto fail;
    t3 = s3 - s5;   /* 8001CACC */
L_8001CAD0:
    if (add_overflows(t3, t9)) goto fail;
    t3 = t3 + t9;   /* 8001CAD0 */
    t3 = (uint32_t)((int32_t)t3 >> 14);   /* 8001CAD4 */
L_8001CAD8:
    at = (int32_t)t3 < (int32_t)t8 ? 1u : 0u;   /* 8001CAD8 */
    /* 8001CADC */ if (at != 0u) {
        /* nop */
        goto L_8001CAE8;
    }
    /* nop */   /* 8001CAE0 */
    if (add_overflows(t8, (uint32_t)-1)) goto fail;
    t3 = t8 - 1u;   /* 8001CAE4 */
L_8001CAE8:
    lo = (uint32_t)((int64_t)(int32_t)t8 * (int64_t)(int32_t)s0);   /* 8001CAE8 */
    if (sub_overflows(t3, t2)) goto fail;
    t3 = t3 - t2;   /* 8001CAEC */
    if (add_overflows(t3, 1u)) goto fail;
    t3 = t3 + 1u;   /* 8001CAF0 */
    if (add_overflows(t3, s6)) goto fail;
    t1 = t3 + s6;   /* 8001CAF4 */
    if (add_overflows(t1, (uint32_t)-1024)) goto fail;
    t1 = t1 - 1024u;   /* 8001CAF8 */
    /* 8001CAFC */ if ((int32_t)t1 < 0) {
        /* nop */
        goto L_8001CB08;
    }
    /* nop */   /* 8001CB00 */
    if (add_overflows(t1, (uint32_t)-1025)) goto fail;
    t3 = t1 - 1025u;   /* 8001CB04 */
L_8001CB08:
    t1 = lo;   /* 8001CB08 */
    if (add_overflows(t1, t2)) goto fail;
    t2 = t1 + t2;   /* 8001CB0C */
    if (add_overflows(s7, t2)) goto fail;
    t2 = s7 + t2;   /* 8001CB10 */
    B28C_LW(t1, a0 + 24u);   /* 8001CB14 */
    t2 = t2 << 2;   /* 8001CB18 */
    if (add_overflows(t2, t1)) goto fail;
    t1 = t2 + t1;   /* 8001CB1C */
    /* 8001CB20 */ if ((int32_t)t3 <= 0) {
        /* nop */
        goto L_8001CB6C;
    }
    /* nop */   /* 8001CB24 */
L_8001CB28:
    B28C_STEP();
    B28C_LW(t2, t1 + 0u);   /* 8001CB28 */
    if (add_overflows(t1, 4u)) goto fail;
    t1 = t1 + 4u;   /* 8001CB2C */
    /* 8001CB30 */ if ((int32_t)t2 < 0) {
        /* nop */
        goto L_8001CB58;
    }
    /* nop */   /* 8001CB34 */
    if (add_overflows(t1, t2)) goto fail;
    t1 = t1 + t2;   /* 8001CB38 */
    t2 = (uint32_t)((int32_t)t2 >> 2);   /* 8001CB3C */
    if (sub_overflows(t3, t2)) goto fail;
    t3 = t3 - t2;   /* 8001CB40 */
    if (add_overflows(t3, (uint32_t)-1)) goto fail;
    t3 = t3 - 1u;   /* 8001CB44 */
    /* 8001CB48 */ if ((int32_t)t3 > 0) {
        /* nop */
        goto L_8001CB28;
    }
    /* nop */   /* 8001CB4C */
    /* 8001CB50 */
    if (add_overflows(s2, s4)) goto fail;
    s2 = s2 + s4;
    goto L_8001CB6C;
L_8001CB58:
    B28C_SW(a2 + 0u, t2);   /* 8001CB58 */
    if (add_overflows(a2, 4u)) goto fail;
    a2 = a2 + 4u;   /* 8001CB5C */
    if (add_overflows(t3, (uint32_t)-1)) goto fail;
    t3 = t3 - 1u;   /* 8001CB60 */
    /* 8001CB64 */ if ((int32_t)t3 > 0) {
        if (add_overflows(s6, 1u)) goto fail;
        s6 = s6 + 1u;
        goto L_8001CB28;
    }
    if (add_overflows(s6, 1u)) goto fail;
    s6 = s6 + 1u;   /* 8001CB68 */
L_8001CB6C:
    at = 0x80070000u;   /* 8001CB6C */
    B28C_SW(at + 20592u, s6);   /* 8001CB70 */
    goto done;

done:
    return 1;
fail:
    b13_undo(g);
    return 0;
}

#undef B28C_LW
#undef B28C_SW
#undef B28C_STEP

/* ---- Batch 29 29a: GAME.BIN RacerProbeSegments 0x8009250C (475 instructions, collision). Where it is entered: by jal from RacerUpdate (0x80098384, the one call site; reached only when the racer's +0x31C & 0x140 is 0x40),
 * a0 = the racer record, in the delay slot of the jal; the caller reads nothing of the call (the next jal sets a0 in its delay slot, RacerSidePoints / RacerAiControl / RacerHumanControl take their arguments from a0 / a1 =
 * s1 which the original gives back; HI / LO are not read), so only v0 / v1 as the original leaves them are given back. The original rebuilds the four collision probe segments of the racer (three points of three words each at +0x00,
 * +0x2C, +0x58, +0x7C; twelve points in all, listed in k_b29a_points): the wanted-velocity words are zeroed, the points at +0x2C, +0x38, +0x44 get the vector (0, 0, speed) with the forward component
 * sin(u16 +0x54) * [+0x50] >> 12 (words +0x3C = [+0x50], +0x48 = [+0x50], +0x38 / +0x44 = -/+ that), the points at +0x00, +0x0C, +0x18 the same with sin(u16 +0x28) * [+0x24] >> 12 (words +0x10 = [+0x24], +0x1C = [+0x24]), the
 * points at +0x58 .. +0x94 the lateral one with sin(u16 +0xC8) * [+0xC4] >> 12 (the words +0x68, +0x74, +0x8C, +0x98 = [+0xC4]); each of the twelve points is then turned in place by the heading (s16 +0x13E) through MatrixApply, in four
 * groups of three, with a rotation matrix built each time in the frame at sp - 88 + 16 (nine halves (p, q): sin(h + p), sin(h + q), 0, -sin(h + q), sin(h + p), 0, 0, 0, 4096 with (p, q) = (1024, 0), (-1024, -2048),
 * (2048, 1024), (0, -1024)); at last the three words +0x19C / +0x1A0 / +0x1A4 (stored in the frame at +48 .. +56) are added to every point as (x, y, z). v0 = the last sum (word +0x9C), v1 = [+0x1A4].
 * MatrixApply is called as C (mmr_matrix_apply, as in batch 5) from the matrix in the frame, which is real memory here; the dead register saves of s0 .. s3 / ra (frame + 64 .. +80) are not written. Every load and store goes
 * through the guest in the order of the original, so a record that aliases the sine table behaves as the original. DECLINES (nothing written, the GTE words as they were): PGXP on (MatrixApply issues GTE commands), an
 * unaligned sp or record (the sw / lw of the original raise an address error), a record (its first 0x1A8 bytes) or the sine table touching the frame (the original reads its saved registers back). No widescreen
 * decline: nothing reads a screen coordinate. ---- */
static const uint8_t k_b29a_points[12] = {44, 56, 68, 0, 12, 24, 88, 100, 112, 124, 136, 148};
static const int16_t k_b29a_pq[4][2] = {{1024, 0}, {-1024, -2048}, {2048, 1024}, {0, -1024}};

/* The table entry of the angle (lhu), a s16 (lh) or the matrix half: angle taken mod 4096 as the original does (andi 0xFFF, sll 1). */
static uint32_t b29a_table(const MmrGuest* g, uint32_t angle)
{
    return g->read_half(MMR_SIN_TABLE + 2u * (angle & 0xFFFu));
}

int mmr_racer_probe_segments(const MmrGuest* g, uint32_t racer, uint32_t sp, uint32_t* v0, uint32_t* v1)
{
    const uint32_t r = racer, f = sp - 88u;
    uint32_t a, b, c, lo, i, k, x, y, z, w, ang, junk = 0u;
    if (((r | sp) & 3u) != 0u || b27_overlap(r, 0x1A8u, f, 88u) || b27_overlap(MMR_SIN_TABLE, 0x2000u, f, 88u))
        return 0;
    if (!gte_usable(g))
        return 0;
    /* the velocity-like words (sin of the three angles times a factor) and the zeroed ones, in the order of the original */
    b = sext16(b29a_table(g, g->read_half(r + 0x54u)));
    a = g->read_word(r + 0x50u);
    lo = b * a;
    g->write_word(r + 0x3Cu, a);
    c = g->read_half(r + 0x28u);
    g->write_word(r + 0x2Cu, 0u);
    g->write_word(r + 0x30u, 0u);
    g->write_word(r + 0x4Cu, 0u);
    g->write_word(r + 0x40u, 0u);
    g->write_word(r + 0x34u, 0u);
    g->write_word(r + 0x48u, a);
    x = (uint32_t)((int32_t)lo >> 12);
    g->write_word(r + 0x38u, 0u - x);
    g->write_word(r + 0x44u, x);
    b = sext16(b29a_table(g, c));
    a = g->read_word(r + 0x24u);
    lo = b * a;
    g->write_word(r + 0x10u, a);
    c = g->read_half(r + 0xC8u);
    g->write_word(r + 0x00u, 0u);
    g->write_word(r + 0x04u, 0u);
    g->write_word(r + 0x20u, 0u);
    g->write_word(r + 0x14u, 0u);
    g->write_word(r + 0x08u, 0u);
    g->write_word(r + 0x1Cu, a);
    x = (uint32_t)((int32_t)lo >> 12);
    g->write_word(r + 0x0Cu, 0u - x);
    g->write_word(r + 0x18u, x);
    b = sext16(b29a_table(g, c));
    a = g->read_word(r + 0xC4u);
    g->write_word(r + 0x58u, 0u);
    g->write_word(r + 0x5Cu, 0u);
    g->write_word(r + 0x78u, 0u);
    g->write_word(r + 0x6Cu, 0u);
    g->write_word(r + 0x60u, 0u);
    g->write_word(r + 0x7Cu, 0u);
    g->write_word(r + 0x80u, 0u);
    lo = b * a;
    g->write_word(r + 0x9Cu, 0u);
    g->write_word(r + 0x90u, 0u);
    g->write_word(r + 0x84u, 0u);
    g->write_word(r + 0x68u, a);
    g->write_word(r + 0x74u, a);
    g->write_word(r + 0x8Cu, a);
    g->write_word(r + 0x98u, a);
    x = (uint32_t)((int32_t)lo >> 12);
    g->write_word(r + 0x64u, 0u - x);
    g->write_word(r + 0x70u, x);
    g->write_word(r + 0x88u, 0u - x);
    g->write_word(r + 0x94u, x);
    /* four rotation matrices, each applied in place to three points */
    for (k = 0u; k < 4u; ++k) {
        const uint32_t p = (uint32_t)(int32_t)k_b29a_pq[k][0], q = (uint32_t)(int32_t)k_b29a_pq[k][1];
        ang = sext16(g->read_half(r + 0x13Eu));
        g->write_half(f + 16u, (uint16_t)b29a_table(g, ang + p));
        ang = g->read_half(r + 0x13Eu);
        w = b29a_table(g, ang + q);
        g->write_half(f + 20u, 0u);
        g->write_half(f + 18u, (uint16_t)w);
        ang = g->read_half(r + 0x13Eu);
        w = b29a_table(g, ang + q);
        g->write_half(f + 22u, (uint16_t)(0u - w));
        ang = sext16(g->read_half(r + 0x13Eu));
        w = b29a_table(g, ang + p);
        g->write_half(f + 26u, 0u);
        g->write_half(f + 24u, (uint16_t)w);
        g->write_half(f + 28u, 0u);
        g->write_half(f + 30u, 0u);
        g->write_half(f + 32u, 4096u);
        for (i = 3u * k; i < 3u * k + 3u; ++i)
            (void)mmr_matrix_apply(g, r + k_b29a_points[i], r + k_b29a_points[i], f + 16u, &junk);
    }
    /* the offset (x, y, z) added to the twelve points */
    x = g->read_word(r + 412u);
    g->write_word(f + 48u, x);
    y = g->read_word(r + 416u);
    g->write_word(f + 52u, y);
    z = g->read_word(r + 420u);
    g->write_word(f + 56u, z);
    w = 0u;
    for (i = 0u; i < 12u; ++i) {
        const uint32_t p = r + k_b29a_points[i];
        g->write_word(p, g->read_word(p) + x);
        g->write_word(p + 4u, g->read_word(p + 4u) + y);
        w = g->read_word(p + 8u) + z;
        g->write_word(p + 8u, w);
    }
    *v0 = w;
    *v1 = z;
    return 1;
}

/* ---- Batch 29 29b: GAME.BIN HudTargetMarkers 0x800B6668 (591 instructions, HUD). Where it is entered: by jal from RaceDraw (0x800A41DC, the one call site, a plain `jal` with a nop in its delay slot; reached only when
 * the race mode word 0x80065A0C + 4 does not give 3 in bits 6..8, i.e. not in a time trial); no register is an argument. Nothing of the call is read afterwards (the next jal, RaceViewDraw 0x80099A00, loads what it needs
 * itself; RaceDraw reloads the rest from its own frame; HI / LO are not read): the original gives back s0 .. s7, fp and ra as it reloads them from its frame, and v0 = 0, and the adapter sets those. What it does: the
 * free clock ClockNow(1) gives a sawtooth (the remainder of the clock by 400, then by 200) that sizes the pulsing brackets (18 - 4k / 12 - 3k ...), then for each of the racers in the table at 0x800682C8 (as many as
 * bits 9..12 of the race word 0x80065A10 say, the loop counter is the frame word +56) whose racer record has the mark (bits 28..29 of +0x2A0) 1 (area target) or 2 (locked target) and bit 2 of +0x31C set, it builds
 * four corner brackets around the racer's screen position (the halves +0x328 / +0x32A, read again before every point) as two SpriteQuadBuild quads each (the sprite descriptors at [0x800BDE60] + 56 / 84 / 112 / 140,
 * colours in the frame bytes +40 .. +51).
 * The original is the lift of its 591 instructions (gen29b.py: named registers, one statement per instruction, the branch delay slots run before the jump, every load and store through the guest in the original's
 * order). The original's 144 byte frame is REAL memory here (the register saves at +104 .. +140, the sixteen locals, the quad points at +24 .. +39, the colours, the loop counter at +56, the descriptors' offsets at
 * +72 .. +100): a racer, a descriptor or a primitive that overlaps the frame behaves as the original. The ten register saves are written and reloaded for real, so a frame clobbered by a primitive gives the original's
 * s0 .. s7 / fp / gp back (`regs` in / out; a saved ra that came back different declines: the original jumps there). The 15 SpriteQuadBuild calls are mmr_sprite_quad_build (the Batch 5 method), ClockNow is mmr_clock_now, both on the logging guest: a decline of a callee (an add that would
 * trap) undoes every store. SpriteQuadBuild is a leaf that keeps s0, s1, fp and gp at sp - 4 .. sp - 16 (below the frame, sp unchanged) and reloads them at its end: the C does the same four stores before each call and
 * the four loads after it, so memory the callee's own work overwrites (a primitive written over them) gives the original's registers. The C declines (the original runs) where the original would fault: an unaligned or non-RAM / non-scratchpad (0x1F800000 .. 0x1F8003FF) load / store of its own (a word, or a half for +0x328 / +0x32A
 * and the points: an unaligned sp or racer, a racer table entry or the current word at +56 pointing outside RAM), an unaligned or non-RAM descriptor (words +20 / +24 read by SpriteQuadBuild), primitive pointer,
 * ordering table slot or its head word; a loop above MMR_B29B_TURNS turns (16: the race word holds at most 15; more only if the frame is clobbered); and more stores than the undo log holds. No GTE instruction is issued and
 * no widescreen cull site lies in the function (game.toml / game8.toml sxy_read_sites checked), so neither PGXP nor ws_cull declines it. ---- */
#ifndef MMR_B29B_TURNS
#define MMR_B29B_TURNS 16u
#endif

/* True where an access of the original at `a` (aligned to mask + 1) is inside the 2 MB of RAM (kuseg / kseg0 / kseg1 images) or the 1 KB scratchpad 0x1F800000 .. 0x1F8003FF (kuseg / kseg0 images only). */
static int b29b_ok(uint32_t a, uint32_t mask)
{
    uint32_t top = a >> 29, phys = a & 0x1FFFFFFFu;
    if ((a & mask) != 0u)
        return 0;
    if ((top == 0u || top == 4u || top == 5u) && phys < 0x00200000u)
        return 1;
    return (top == 0u || top == 4u) && phys >= 0x1F800000u && phys < 0x1F800400u;
}

/* What SpriteQuadBuild (mmr_sprite_quad_build, the four points at `pts`, the colour word at `col`, stack word `ot`) reads and writes must be addresses the original could use: the points and colour (the frame pointers the original
 * loads from its own frame, which a primitive may have overwritten), the descriptor words +20 / +24, the primitive area from the write pointer (40 bytes, 80 when the colour mode is below 128), the ordering table slot
 * head ([0x80079250] + 4 * ot + 164). A colour mode 0 builds nothing. */
static int b29b_quad_ok(const MmrGuest* g, uint32_t desc, uint32_t pts, uint32_t col, uint32_t ot)
{
    uint32_t mode, ptr;
    if (!b29b_ok(col, 3u))
        return 0;
    mode = g->read_word(col) >> 24;
    if (mode == 0u)
        return 1;
    if (!b29b_ok(pts, 3u) || !b29b_ok(pts + 12u, 3u))
        return 0;
    ptr = g->read_word(MMR_PRIM_PTR);
    return b29b_ok(desc + 20u, 3u) && b29b_ok(desc + 24u, 3u) && b29b_ok(g->read_word(MMR_OT_BASE_PTR) + (ot << 2) + 164u, 3u) && b29b_ok(ptr, 3u) &&
           b29b_ok(ptr + (mode < 128u ? 76u : 36u), 3u);
}

#define B29B_LW(dst, ea) do { uint32_t a_ = (ea); if (!b29b_ok(a_, 3u)) goto fail; (dst) = lg->read_word(a_); } while (0)
#define B29B_LH(dst, ea) do { uint32_t a_ = (ea); if (!b29b_ok(a_, 1u)) goto fail; (dst) = lg->read_half(a_); } while (0)
#define B29B_SW(ea, v) do { uint32_t a_ = (ea); if (!b29b_ok(a_, 3u) || g_b13_log_n >= MMR_B13_LOG_MAX) goto fail; lg->write_word(a_, (v)); } while (0)
#define B29B_SH(ea, v) do { uint32_t a_ = (ea); if (!b29b_ok(a_, 1u) || g_b13_log_n >= MMR_B13_LOG_MAX) goto fail; lg->write_half(a_, (uint16_t)(v)); } while (0)
#define B29B_SB(ea, v) do { uint32_t a_ = (ea); if (!b29b_ok(a_, 0u) || g_b13_log_n >= MMR_B13_LOG_MAX) goto fail; lg->write_byte(a_, (uint8_t)(v)); } while (0)
#define B29B_STEP() do { if (++turns > MMR_B29B_TURNS) goto fail; } while (0)
#define B29B_CLOCK(dst, id) do { uint32_t r_; if (g_b13_log_n + 8u > MMR_B13_LOG_MAX || !mmr_clock_now(lg, (id), &r_)) goto fail; (dst) = r_; } while (0)
#define B29B_QUAD(dst, d, sub, pts, col) do { uint32_t ot_, r_; B29B_LW(ot_, sp + 16u); \
    B29B_SW(sp - 4u, s0); B29B_SW(sp - 8u, s1); B29B_SW(sp - 12u, fp); B29B_SW(sp - 16u, gp); \
    if (g_b13_log_n + 32u > MMR_B13_LOG_MAX || !b29b_quad_ok(lg, (d), (pts), (col), ot_) || !mmr_sprite_quad_build(lg, (d), (sub), (pts), (col), ot_, &r_)) goto fail; \
    B29B_LW(s0, sp - 4u); B29B_LW(s1, sp - 8u); B29B_LW(fp, sp - 12u); B29B_LW(gp, sp - 16u); (dst) = r_; } while (0)

int mmr_hud_target_markers(const MmrGuest* g, uint32_t sp0, uint32_t regs[11])
{
    const MmrGuest* lg = b15_logging_guest(g);
    uint32_t sp = sp0, hi = 0u, lo = 0u, turns = 0u;
    uint32_t v0 = 0u, v1 = 0u, a0 = 0u, a1 = 0u, a2 = 0u, a3 = 0u, t0 = 0u;
    uint32_t s0 = regs[0], s1 = regs[1], s2 = regs[2], s3 = regs[3], s4 = regs[4], s5 = regs[5], s6 = regs[6], s7 = regs[7], fp = regs[8], ra = regs[9], gp = regs[10];
    (void)v1; (void)hi; (void)lo;
    sp = sp - 144u;   /* 800B6668 */
    a0 = 1u;   /* 800B666C */
    B29B_SW(sp + 140u, ra);   /* 800B6670 */
    B29B_SW(sp + 136u, fp);   /* 800B6674 */
    B29B_SW(sp + 132u, s7);   /* 800B6678 */
    B29B_SW(sp + 128u, s6);   /* 800B667C */
    B29B_SW(sp + 124u, s5);   /* 800B6680 */
    B29B_SW(sp + 120u, s4);   /* 800B6684 */
    B29B_SW(sp + 116u, s3);   /* 800B6688 */
    B29B_SW(sp + 112u, s2);   /* 800B668C */
    B29B_SW(sp + 108u, s1);   /* 800B6690 */
    /* 800B6694 */
    B29B_SW(sp + 104u, s0);
    B29B_CLOCK(v0, a0);
    a1 = 0x51EB0000u;   /* 800B669C */
    a1 = a1 | 0x851Fu;   /* 800B66A0 */
    { int64_t p_ = (int64_t)(int32_t)v0 * (int64_t)(int32_t)a1; lo = (uint32_t)p_; hi = (uint32_t)((uint64_t)p_ >> 32); }   /* 800B66A4 */
    v1 = 64u;   /* 800B66A8 */
    B29B_SB(sp + 40u, v1);   /* 800B66AC */
    B29B_SB(sp + 41u, v1);   /* 800B66B0 */
    B29B_SB(sp + 42u, v1);   /* 800B66B4 */
    v1 = 131u;   /* 800B66B8 */
    B29B_SB(sp + 43u, v1);   /* 800B66BC */
    v1 = (uint32_t)((int32_t)v0 >> 31);   /* 800B66C0 */
    B29B_SW(sp + 56u, 0u);   /* 800B66C4 */
    B29B_SB(sp + 44u, 0u);   /* 800B66C8 */
    t0 = hi;   /* 800B66CC */
    a0 = (uint32_t)((int32_t)t0 >> 7);   /* 800B66D0 */
    a0 = a0 - v1;   /* 800B66D4 */
    v1 = a0 << 1;   /* 800B66D8 */
    v1 = v1 + a0;   /* 800B66DC */
    v1 = v1 << 3;   /* 800B66E0 */
    v1 = v1 + a0;   /* 800B66E4 */
    v1 = v1 << 4;   /* 800B66E8 */
    v0 = v0 - v1;   /* 800B66EC */
    { int64_t p_ = (int64_t)(int32_t)v0 * (int64_t)(int32_t)a1; lo = (uint32_t)p_; hi = (uint32_t)((uint64_t)p_ >> 32); }   /* 800B66F0 */
    B29B_SB(sp + 46u, 0u);   /* 800B66F4 */
    B29B_SB(sp + 49u, 0u);   /* 800B66F8 */
    B29B_SB(sp + 50u, 0u);   /* 800B66FC */
    v1 = 80u;   /* 800B6700 */
    a0 = 130u;   /* 800B6704 */
    B29B_SB(sp + 45u, v1);   /* 800B6708 */
    v1 = 72u;   /* 800B670C */
    v0 = (uint32_t)((int32_t)v0 >> 31);   /* 800B6710 */
    B29B_SB(sp + 47u, a0);   /* 800B6714 */
    B29B_SB(sp + 48u, v1);   /* 800B6718 */
    B29B_SB(sp + 51u, a0);   /* 800B671C */
    t0 = hi;   /* 800B6720 */
    v1 = (uint32_t)((int32_t)t0 >> 6);   /* 800B6724 */
    v1 = v1 - v0;   /* 800B6728 */
    a1 = v1 << 2;   /* 800B672C */
    v0 = 18u;   /* 800B6730 */
    v0 = v0 - a1;   /* 800B6734 */
    a0 = v1 << 1;   /* 800B6738 */
    a0 = a0 + v1;   /* 800B673C */
    B29B_SW(sp + 60u, v0);   /* 800B6740 */
    v0 = 12u;   /* 800B6744 */
    v0 = v0 - a0;   /* 800B6748 */
    B29B_SW(sp + 64u, v0);   /* 800B674C */
    v0 = 13u;   /* 800B6750 */
    a1 = v0 - a1;   /* 800B6754 */
    v1 = 10u;   /* 800B6758 */
    v0 = 0x80060000u;   /* 800B675C */
    B29B_LW(v0, v0 + 23056u);   /* 800B6760 */
    v1 = v1 - a0;   /* 800B6764 */
    v0 = v0 >> 9;   /* 800B6768 */
    v0 = v0 & 0xFu;   /* 800B676C */
    /* 800B6770 */ if (v0 == 0u) {
        B29B_SW(sp + 68u, v1);
        goto L_800B6F74;
    }
    B29B_SW(sp + 68u, v1);   /* 800B6774 */
    t0 = a1 + 8u;   /* 800B6778 */
    B29B_SW(sp + 72u, t0);   /* 800B677C */
    t0 = v1 + 8u;   /* 800B6780 */
    B29B_SW(sp + 76u, t0);   /* 800B6784 */
    t0 = a1 - 7u;   /* 800B6788 */
    B29B_SW(sp + 80u, t0);   /* 800B678C */
    t0 = v1 - 7u;   /* 800B6790 */
    fp = 0x800C0000u;   /* 800B6794 */
    B29B_SW(sp + 84u, t0);   /* 800B6798 */
    t0 = sp + 40u;   /* 800B679C */
    B29B_SW(sp + 88u, t0);   /* 800B67A0 */
    t0 = sp + 44u;   /* 800B67A4 */
    B29B_SW(sp + 92u, t0);   /* 800B67A8 */
    t0 = a1 + 7u;   /* 800B67AC */
    a1 = a1 - 8u;   /* 800B67B0 */
    B29B_SW(sp + 96u, t0);   /* 800B67B4 */
    B29B_SW(sp + 100u, a1);   /* 800B67B8 */
L_800B67BC:
    B29B_STEP();
    v0 = 0x80070000u;   /* 800B67BC */
    B29B_LW(t0, sp + 56u);   /* 800B67C0 */
    v0 = v0 - 32056u;   /* 800B67C4 */
    v1 = t0 << 2;   /* 800B67C8 */
    s7 = v1 + v0;   /* 800B67CC */
    B29B_LW(a0, s7 + 0u);   /* 800B67D0 */
    /* nop */   /* 800B67D4 */
    /* 800B67D8 */ if (a0 == 0u) {
        v0 = 0x80060000u;
        goto L_800B6F58;
    }
    v0 = 0x80060000u;   /* 800B67DC */
    B29B_LW(v0, a0 + 672u);   /* 800B67E0 */
    /* nop */   /* 800B67E4 */
    v0 = v0 >> 28;   /* 800B67E8 */
    v1 = v0 & 0x3u;   /* 800B67EC */
    v0 = 1u;   /* 800B67F0 */
    /* 800B67F4 */ if (v1 != v0) {
        v0 = 2u;
        goto L_800B6BA0;
    }
    v0 = 2u;   /* 800B67F8 */
    B29B_LW(v0, a0 + 796u);   /* 800B67FC */
    /* nop */   /* 800B6800 */
    v0 = v0 >> 2;   /* 800B6804 */
    v0 = v0 & 0x1u;   /* 800B6808 */
    /* 800B680C */ if (v0 == 0u) {
        v0 = 0x80060000u;
        goto L_800B6F58;
    }
    v0 = 0x80060000u;   /* 800B6810 */
    B29B_LH(v0, a0 + 808u);   /* 800B6814 */
    B29B_LW(t0, sp + 72u);   /* 800B6818 */
    /* nop */   /* 800B681C */
    v0 = v0 - t0;   /* 800B6820 */
    B29B_SH(sp + 24u, v0);   /* 800B6824 */
    B29B_LW(v0, s7 + 0u);   /* 800B6828 */
    B29B_LW(t0, sp + 76u);   /* 800B682C */
    B29B_LH(v0, v0 + 810u);   /* 800B6830 */
    /* nop */   /* 800B6834 */
    v0 = v0 - t0;   /* 800B6838 */
    B29B_SH(sp + 26u, v0);   /* 800B683C */
    B29B_LW(v0, s7 + 0u);   /* 800B6840 */
    B29B_LW(t0, sp + 80u);   /* 800B6844 */
    B29B_LH(v0, v0 + 808u);   /* 800B6848 */
    /* nop */   /* 800B684C */
    v0 = v0 - t0;   /* 800B6850 */
    B29B_SH(sp + 28u, v0);   /* 800B6854 */
    B29B_LW(v0, s7 + 0u);   /* 800B6858 */
    B29B_LW(t0, sp + 76u);   /* 800B685C */
    B29B_LH(v0, v0 + 810u);   /* 800B6860 */
    a1 = 0u;   /* 800B6864 */
    v0 = v0 - t0;   /* 800B6868 */
    B29B_SH(sp + 30u, v0);   /* 800B686C */
    B29B_LW(v0, s7 + 0u);   /* 800B6870 */
    B29B_LW(t0, sp + 72u);   /* 800B6874 */
    B29B_LH(v0, v0 + 808u);   /* 800B6878 */
    a2 = sp + 24u;   /* 800B687C */
    v0 = v0 - t0;   /* 800B6880 */
    B29B_SH(sp + 32u, v0);   /* 800B6884 */
    B29B_LW(v0, s7 + 0u);   /* 800B6888 */
    B29B_LW(t0, sp + 84u);   /* 800B688C */
    B29B_LH(v0, v0 + 810u);   /* 800B6890 */
    B29B_LW(a3, sp + 92u);   /* 800B6894 */
    v0 = v0 - t0;   /* 800B6898 */
    B29B_SH(sp + 34u, v0);   /* 800B689C */
    B29B_LW(v0, s7 + 0u);   /* 800B68A0 */
    B29B_LW(t0, sp + 80u);   /* 800B68A4 */
    B29B_LH(v0, v0 + 808u);   /* 800B68A8 */
    B29B_LW(a0, fp - 8608u);   /* 800B68AC */
    v0 = v0 - t0;   /* 800B68B0 */
    B29B_SH(sp + 36u, v0);   /* 800B68B4 */
    B29B_LW(v0, s7 + 0u);   /* 800B68B8 */
    B29B_LW(t0, sp + 84u);   /* 800B68BC */
    B29B_LH(v0, v0 + 810u);   /* 800B68C0 */
    a0 = a0 + 140u;   /* 800B68C4 */
    v0 = v0 - t0;   /* 800B68C8 */
    B29B_SH(sp + 38u, v0);   /* 800B68CC */
    /* 800B68D0 */
    B29B_SW(sp + 16u, 0u);
    B29B_QUAD(v0, a0, a1, a2, a3);
    a1 = 0u;   /* 800B68D8 */
    B29B_LW(a0, fp - 8608u);   /* 800B68DC */
    B29B_LW(a3, sp + 88u);   /* 800B68E0 */
    a2 = sp + 24u;   /* 800B68E4 */
    B29B_SW(sp + 16u, 0u);   /* 800B68E8 */
    /* 800B68EC */
    a0 = a0 + 112u;
    B29B_QUAD(v0, a0, a1, a2, a3);
    B29B_LW(v0, s7 + 0u);   /* 800B68F4 */
    B29B_LW(t0, sp + 96u);   /* 800B68F8 */
    B29B_LH(v0, v0 + 808u);   /* 800B68FC */
    /* nop */   /* 800B6900 */
    v0 = v0 + t0;   /* 800B6904 */
    B29B_SH(sp + 24u, v0);   /* 800B6908 */
    B29B_LW(v0, s7 + 0u);   /* 800B690C */
    B29B_LW(t0, sp + 76u);   /* 800B6910 */
    B29B_LH(v0, v0 + 810u);   /* 800B6914 */
    /* nop */   /* 800B6918 */
    v0 = v0 - t0;   /* 800B691C */
    B29B_SH(sp + 26u, v0);   /* 800B6920 */
    B29B_LW(v0, s7 + 0u);   /* 800B6924 */
    B29B_LW(t0, sp + 100u);   /* 800B6928 */
    B29B_LH(v0, v0 + 808u);   /* 800B692C */
    /* nop */   /* 800B6930 */
    v0 = v0 + t0;   /* 800B6934 */
    B29B_SH(sp + 28u, v0);   /* 800B6938 */
    B29B_LW(v0, s7 + 0u);   /* 800B693C */
    B29B_LW(t0, sp + 76u);   /* 800B6940 */
    B29B_LH(v0, v0 + 810u);   /* 800B6944 */
    a1 = 0u;   /* 800B6948 */
    v0 = v0 - t0;   /* 800B694C */
    B29B_SH(sp + 30u, v0);   /* 800B6950 */
    B29B_LW(v0, s7 + 0u);   /* 800B6954 */
    B29B_LW(t0, sp + 96u);   /* 800B6958 */
    B29B_LH(v0, v0 + 808u);   /* 800B695C */
    a2 = sp + 24u;   /* 800B6960 */
    v0 = v0 + t0;   /* 800B6964 */
    B29B_SH(sp + 32u, v0);   /* 800B6968 */
    B29B_LW(v0, s7 + 0u);   /* 800B696C */
    B29B_LW(t0, sp + 84u);   /* 800B6970 */
    B29B_LH(v0, v0 + 810u);   /* 800B6974 */
    B29B_LW(a3, sp + 92u);   /* 800B6978 */
    v0 = v0 - t0;   /* 800B697C */
    B29B_SH(sp + 34u, v0);   /* 800B6980 */
    B29B_LW(v0, s7 + 0u);   /* 800B6984 */
    B29B_LW(t0, sp + 100u);   /* 800B6988 */
    B29B_LH(v0, v0 + 808u);   /* 800B698C */
    B29B_LW(a0, fp - 8608u);   /* 800B6990 */
    v0 = v0 + t0;   /* 800B6994 */
    B29B_SH(sp + 36u, v0);   /* 800B6998 */
    B29B_LW(v0, s7 + 0u);   /* 800B699C */
    B29B_LW(t0, sp + 84u);   /* 800B69A0 */
    B29B_LH(v0, v0 + 810u);   /* 800B69A4 */
    a0 = a0 + 140u;   /* 800B69A8 */
    v0 = v0 - t0;   /* 800B69AC */
    B29B_SH(sp + 38u, v0);   /* 800B69B0 */
    /* 800B69B4 */
    B29B_SW(sp + 16u, 0u);
    B29B_QUAD(v0, a0, a1, a2, a3);
    a1 = 0u;   /* 800B69BC */
    B29B_LW(a0, fp - 8608u);   /* 800B69C0 */
    B29B_LW(a3, sp + 88u);   /* 800B69C4 */
    a2 = sp + 24u;   /* 800B69C8 */
    B29B_SW(sp + 16u, 0u);   /* 800B69CC */
    /* 800B69D0 */
    a0 = a0 + 112u;
    B29B_QUAD(v0, a0, a1, a2, a3);
    B29B_LW(v0, s7 + 0u);   /* 800B69D8 */
    B29B_LW(t0, sp + 72u);   /* 800B69DC */
    B29B_LH(v0, v0 + 808u);   /* 800B69E0 */
    /* nop */   /* 800B69E4 */
    v0 = v0 - t0;   /* 800B69E8 */
    B29B_SH(sp + 24u, v0);   /* 800B69EC */
    B29B_LW(v0, s7 + 0u);   /* 800B69F0 */
    B29B_LW(t0, sp + 68u);   /* 800B69F4 */
    B29B_LH(v0, v0 + 810u);   /* 800B69F8 */
    s0 = t0 + 7u;   /* 800B69FC */
    v0 = v0 + s0;   /* 800B6A00 */
    B29B_SH(sp + 26u, v0);   /* 800B6A04 */
    B29B_LW(v0, s7 + 0u);   /* 800B6A08 */
    B29B_LW(t0, sp + 80u);   /* 800B6A0C */
    B29B_LH(v0, v0 + 808u);   /* 800B6A10 */
    /* nop */   /* 800B6A14 */
    v0 = v0 - t0;   /* 800B6A18 */
    B29B_SH(sp + 28u, v0);   /* 800B6A1C */
    B29B_LW(v0, s7 + 0u);   /* 800B6A20 */
    /* nop */   /* 800B6A24 */
    B29B_LH(v0, v0 + 810u);   /* 800B6A28 */
    a1 = 0u;   /* 800B6A2C */
    v0 = v0 + s0;   /* 800B6A30 */
    B29B_SH(sp + 30u, v0);   /* 800B6A34 */
    B29B_LW(v0, s7 + 0u);   /* 800B6A38 */
    B29B_LW(t0, sp + 72u);   /* 800B6A3C */
    B29B_LH(v0, v0 + 808u);   /* 800B6A40 */
    a2 = sp + 24u;   /* 800B6A44 */
    v0 = v0 - t0;   /* 800B6A48 */
    B29B_SH(sp + 32u, v0);   /* 800B6A4C */
    B29B_LW(v0, s7 + 0u);   /* 800B6A50 */
    B29B_LW(t0, sp + 68u);   /* 800B6A54 */
    B29B_LH(v0, v0 + 810u);   /* 800B6A58 */
    s1 = t0 - 8u;   /* 800B6A5C */
    v0 = v0 + s1;   /* 800B6A60 */
    B29B_SH(sp + 34u, v0);   /* 800B6A64 */
    B29B_LW(v0, s7 + 0u);   /* 800B6A68 */
    B29B_LW(t0, sp + 80u);   /* 800B6A6C */
    B29B_LH(v0, v0 + 808u);   /* 800B6A70 */
    B29B_LW(a3, sp + 92u);   /* 800B6A74 */
    v0 = v0 - t0;   /* 800B6A78 */
    B29B_SH(sp + 36u, v0);   /* 800B6A7C */
    B29B_LW(v0, s7 + 0u);   /* 800B6A80 */
    B29B_LW(a0, fp - 8608u);   /* 800B6A84 */
    B29B_LH(v0, v0 + 810u);   /* 800B6A88 */
    a0 = a0 + 140u;   /* 800B6A8C */
    v0 = v0 + s1;   /* 800B6A90 */
    B29B_SH(sp + 38u, v0);   /* 800B6A94 */
    /* 800B6A98 */
    B29B_SW(sp + 16u, 0u);
    B29B_QUAD(v0, a0, a1, a2, a3);
    a1 = 0u;   /* 800B6AA0 */
    B29B_LW(a0, fp - 8608u);   /* 800B6AA4 */
    B29B_LW(a3, sp + 88u);   /* 800B6AA8 */
    a2 = sp + 24u;   /* 800B6AAC */
    B29B_SW(sp + 16u, 0u);   /* 800B6AB0 */
    /* 800B6AB4 */
    a0 = a0 + 112u;
    B29B_QUAD(v0, a0, a1, a2, a3);
    B29B_LW(v0, s7 + 0u);   /* 800B6ABC */
    B29B_LW(t0, sp + 96u);   /* 800B6AC0 */
    B29B_LH(v0, v0 + 808u);   /* 800B6AC4 */
    /* nop */   /* 800B6AC8 */
    v0 = v0 + t0;   /* 800B6ACC */
    B29B_SH(sp + 24u, v0);   /* 800B6AD0 */
    B29B_LW(v0, s7 + 0u);   /* 800B6AD4 */
    /* nop */   /* 800B6AD8 */
    B29B_LH(v0, v0 + 810u);   /* 800B6ADC */
    /* nop */   /* 800B6AE0 */
    v0 = v0 + s0;   /* 800B6AE4 */
    B29B_SH(sp + 26u, v0);   /* 800B6AE8 */
    B29B_LW(v0, s7 + 0u);   /* 800B6AEC */
    B29B_LW(t0, sp + 100u);   /* 800B6AF0 */
    B29B_LH(v0, v0 + 808u);   /* 800B6AF4 */
    /* nop */   /* 800B6AF8 */
    v0 = v0 + t0;   /* 800B6AFC */
    B29B_SH(sp + 28u, v0);   /* 800B6B00 */
    B29B_LW(v0, s7 + 0u);   /* 800B6B04 */
    /* nop */   /* 800B6B08 */
    B29B_LH(v0, v0 + 810u);   /* 800B6B0C */
    /* nop */   /* 800B6B10 */
    v0 = v0 + s0;   /* 800B6B14 */
    B29B_SH(sp + 30u, v0);   /* 800B6B18 */
    B29B_LW(v0, s7 + 0u);   /* 800B6B1C */
    B29B_LW(t0, sp + 96u);   /* 800B6B20 */
    B29B_LH(v0, v0 + 808u);   /* 800B6B24 */
    /* nop */   /* 800B6B28 */
    v0 = v0 + t0;   /* 800B6B2C */
    B29B_SH(sp + 32u, v0);   /* 800B6B30 */
    B29B_LW(v0, s7 + 0u);   /* 800B6B34 */
    a1 = 0u;   /* 800B6B38 */
    B29B_LH(v0, v0 + 810u);   /* 800B6B3C */
    a2 = sp + 24u;   /* 800B6B40 */
    v0 = v0 + s1;   /* 800B6B44 */
    B29B_SH(sp + 34u, v0);   /* 800B6B48 */
    B29B_LW(v0, s7 + 0u);   /* 800B6B4C */
    B29B_LW(t0, sp + 100u);   /* 800B6B50 */
    B29B_LH(v0, v0 + 808u);   /* 800B6B54 */
    B29B_LW(a3, sp + 92u);   /* 800B6B58 */
    v0 = v0 + t0;   /* 800B6B5C */
    B29B_SH(sp + 36u, v0);   /* 800B6B60 */
    B29B_LW(v0, s7 + 0u);   /* 800B6B64 */
    B29B_LW(a0, fp - 8608u);   /* 800B6B68 */
    B29B_LH(v0, v0 + 810u);   /* 800B6B6C */
    a0 = a0 + 140u;   /* 800B6B70 */
    v0 = v0 + s1;   /* 800B6B74 */
    B29B_SH(sp + 38u, v0);   /* 800B6B78 */
    /* 800B6B7C */
    B29B_SW(sp + 16u, 0u);
    B29B_QUAD(v0, a0, a1, a2, a3);
    a1 = 0u;   /* 800B6B84 */
    B29B_LW(a0, fp - 8608u);   /* 800B6B88 */
    B29B_LW(a3, sp + 88u);   /* 800B6B8C */
    a2 = sp + 24u;   /* 800B6B90 */
    B29B_SW(sp + 16u, 0u);   /* 800B6B94 */
    /* 800B6B98 */
    a0 = a0 + 112u;
    goto L_800B6F48;
L_800B6BA0:
    /* 800B6BA0 */ if (v1 != v0) {
        v0 = 0x80060000u;
        goto L_800B6F54;
    }
    v0 = 0x80060000u;   /* 800B6BA4 */
    B29B_LW(v0, a0 + 796u);   /* 800B6BA8 */
    /* nop */   /* 800B6BAC */
    v0 = v0 >> 2;   /* 800B6BB0 */
    v0 = v0 & 0x1u;   /* 800B6BB4 */
    /* 800B6BB8 */ if (v0 == 0u) {
        v0 = 0x80060000u;
        goto L_800B6F54;
    }
    v0 = 0x80060000u;   /* 800B6BBC */
    B29B_LW(t0, sp + 60u);   /* 800B6BC0 */
    B29B_LH(v0, a0 + 808u);   /* 800B6BC4 */
    s4 = t0 + 8u;   /* 800B6BC8 */
    v0 = v0 - s4;   /* 800B6BCC */
    B29B_SH(sp + 24u, v0);   /* 800B6BD0 */
    B29B_LW(v0, s7 + 0u);   /* 800B6BD4 */
    B29B_LW(t0, sp + 64u);   /* 800B6BD8 */
    B29B_LH(v0, v0 + 810u);   /* 800B6BDC */
    s0 = t0 + 8u;   /* 800B6BE0 */
    v0 = v0 - s0;   /* 800B6BE4 */
    B29B_SH(sp + 26u, v0);   /* 800B6BE8 */
    B29B_LW(v0, s7 + 0u);   /* 800B6BEC */
    B29B_LW(t0, sp + 60u);   /* 800B6BF0 */
    B29B_LH(v0, v0 + 808u);   /* 800B6BF4 */
    s5 = t0 - 7u;   /* 800B6BF8 */
    v0 = v0 - s5;   /* 800B6BFC */
    B29B_SH(sp + 28u, v0);   /* 800B6C00 */
    B29B_LW(v0, s7 + 0u);   /* 800B6C04 */
    /* nop */   /* 800B6C08 */
    B29B_LH(v0, v0 + 810u);   /* 800B6C0C */
    /* nop */   /* 800B6C10 */
    v0 = v0 - s0;   /* 800B6C14 */
    B29B_SH(sp + 30u, v0);   /* 800B6C18 */
    B29B_LW(v0, s7 + 0u);   /* 800B6C1C */
    a1 = 0u;   /* 800B6C20 */
    B29B_LH(v0, v0 + 808u);   /* 800B6C24 */
    a2 = sp + 24u;   /* 800B6C28 */
    v0 = v0 - s4;   /* 800B6C2C */
    B29B_SH(sp + 32u, v0);   /* 800B6C30 */
    B29B_LW(v0, s7 + 0u);   /* 800B6C34 */
    B29B_LW(t0, sp + 64u);   /* 800B6C38 */
    B29B_LH(v0, v0 + 810u);   /* 800B6C3C */
    s1 = t0 - 7u;   /* 800B6C40 */
    v0 = v0 - s1;   /* 800B6C44 */
    B29B_SH(sp + 34u, v0);   /* 800B6C48 */
    B29B_LW(v0, s7 + 0u);   /* 800B6C4C */
    s6 = sp + 48u;   /* 800B6C50 */
    B29B_LH(v0, v0 + 808u);   /* 800B6C54 */
    a3 = s6;   /* 800B6C58 */
    v0 = v0 - s5;   /* 800B6C5C */
    B29B_SH(sp + 36u, v0);   /* 800B6C60 */
    B29B_LW(v0, s7 + 0u);   /* 800B6C64 */
    B29B_LW(a0, fp - 8608u);   /* 800B6C68 */
    B29B_LH(v0, v0 + 810u);   /* 800B6C6C */
    a0 = a0 + 84u;   /* 800B6C70 */
    v0 = v0 - s1;   /* 800B6C74 */
    B29B_SH(sp + 38u, v0);   /* 800B6C78 */
    /* 800B6C7C */
    B29B_SW(sp + 16u, 0u);
    B29B_QUAD(v0, a0, a1, a2, a3);
    a1 = 0u;   /* 800B6C84 */
    B29B_LW(a0, fp - 8608u);   /* 800B6C88 */
    B29B_LW(a3, sp + 88u);   /* 800B6C8C */
    a2 = sp + 24u;   /* 800B6C90 */
    B29B_SW(sp + 16u, 0u);   /* 800B6C94 */
    /* 800B6C98 */
    a0 = a0 + 56u;
    B29B_QUAD(v0, a0, a1, a2, a3);
    B29B_LW(v0, s7 + 0u);   /* 800B6CA0 */
    B29B_LW(t0, sp + 60u);   /* 800B6CA4 */
    B29B_LH(v0, v0 + 808u);   /* 800B6CA8 */
    s2 = t0 + 7u;   /* 800B6CAC */
    v0 = v0 + s2;   /* 800B6CB0 */
    B29B_SH(sp + 24u, v0);   /* 800B6CB4 */
    B29B_LW(v0, s7 + 0u);   /* 800B6CB8 */
    /* nop */   /* 800B6CBC */
    B29B_LH(v0, v0 + 810u);   /* 800B6CC0 */
    /* nop */   /* 800B6CC4 */
    v0 = v0 - s0;   /* 800B6CC8 */
    B29B_SH(sp + 26u, v0);   /* 800B6CCC */
    B29B_LW(v0, s7 + 0u);   /* 800B6CD0 */
    /* nop */   /* 800B6CD4 */
    B29B_LH(v0, v0 + 808u);   /* 800B6CD8 */
    s3 = t0 - 8u;   /* 800B6CDC */
    v0 = v0 + s3;   /* 800B6CE0 */
    B29B_SH(sp + 28u, v0);   /* 800B6CE4 */
    B29B_LW(v0, s7 + 0u);   /* 800B6CE8 */
    /* nop */   /* 800B6CEC */
    B29B_LH(v0, v0 + 810u);   /* 800B6CF0 */
    /* nop */   /* 800B6CF4 */
    v0 = v0 - s0;   /* 800B6CF8 */
    B29B_SH(sp + 30u, v0);   /* 800B6CFC */
    B29B_LW(v0, s7 + 0u);   /* 800B6D00 */
    /* nop */   /* 800B6D04 */
    B29B_LH(v0, v0 + 808u);   /* 800B6D08 */
    /* nop */   /* 800B6D0C */
    v0 = v0 + s2;   /* 800B6D10 */
    B29B_SH(sp + 32u, v0);   /* 800B6D14 */
    B29B_LW(v0, s7 + 0u);   /* 800B6D18 */
    /* nop */   /* 800B6D1C */
    B29B_LH(v0, v0 + 810u);   /* 800B6D20 */
    a1 = 0u;   /* 800B6D24 */
    v0 = v0 - s1;   /* 800B6D28 */
    B29B_SH(sp + 34u, v0);   /* 800B6D2C */
    B29B_LW(v0, s7 + 0u);   /* 800B6D30 */
    a2 = sp + 24u;   /* 800B6D34 */
    B29B_LH(v0, v0 + 808u);   /* 800B6D38 */
    a3 = s6;   /* 800B6D3C */
    v0 = v0 + s3;   /* 800B6D40 */
    B29B_SH(sp + 36u, v0);   /* 800B6D44 */
    B29B_LW(v0, s7 + 0u);   /* 800B6D48 */
    B29B_LW(a0, fp - 8608u);   /* 800B6D4C */
    B29B_LH(v0, v0 + 810u);   /* 800B6D50 */
    a0 = a0 + 84u;   /* 800B6D54 */
    v0 = v0 - s1;   /* 800B6D58 */
    B29B_SH(sp + 38u, v0);   /* 800B6D5C */
    /* 800B6D60 */
    B29B_SW(sp + 16u, 0u);
    B29B_QUAD(v0, a0, a1, a2, a3);
    a1 = 0u;   /* 800B6D68 */
    B29B_LW(a0, fp - 8608u);   /* 800B6D6C */
    B29B_LW(a3, sp + 88u);   /* 800B6D70 */
    a2 = sp + 24u;   /* 800B6D74 */
    B29B_SW(sp + 16u, 0u);   /* 800B6D78 */
    /* 800B6D7C */
    a0 = a0 + 56u;
    B29B_QUAD(v0, a0, a1, a2, a3);
    B29B_LW(v0, s7 + 0u);   /* 800B6D84 */
    /* nop */   /* 800B6D88 */
    B29B_LH(v0, v0 + 808u);   /* 800B6D8C */
    /* nop */   /* 800B6D90 */
    v0 = v0 - s4;   /* 800B6D94 */
    B29B_SH(sp + 24u, v0);   /* 800B6D98 */
    B29B_LW(v0, s7 + 0u);   /* 800B6D9C */
    B29B_LW(t0, sp + 64u);   /* 800B6DA0 */
    B29B_LH(v0, v0 + 810u);   /* 800B6DA4 */
    s0 = t0 + 7u;   /* 800B6DA8 */
    v0 = v0 + s0;   /* 800B6DAC */
    B29B_SH(sp + 26u, v0);   /* 800B6DB0 */
    B29B_LW(v0, s7 + 0u);   /* 800B6DB4 */
    /* nop */   /* 800B6DB8 */
    B29B_LH(v0, v0 + 808u);   /* 800B6DBC */
    /* nop */   /* 800B6DC0 */
    v0 = v0 - s5;   /* 800B6DC4 */
    B29B_SH(sp + 28u, v0);   /* 800B6DC8 */
    B29B_LW(v0, s7 + 0u);   /* 800B6DCC */
    /* nop */   /* 800B6DD0 */
    B29B_LH(v0, v0 + 810u);   /* 800B6DD4 */
    /* nop */   /* 800B6DD8 */
    v0 = v0 + s0;   /* 800B6DDC */
    B29B_SH(sp + 30u, v0);   /* 800B6DE0 */
    B29B_LW(v0, s7 + 0u);   /* 800B6DE4 */
    /* nop */   /* 800B6DE8 */
    B29B_LH(v0, v0 + 808u);   /* 800B6DEC */
    /* nop */   /* 800B6DF0 */
    v0 = v0 - s4;   /* 800B6DF4 */
    B29B_SH(sp + 32u, v0);   /* 800B6DF8 */
    B29B_LW(v0, s7 + 0u);   /* 800B6DFC */
    a1 = 0u;   /* 800B6E00 */
    B29B_LH(v0, v0 + 810u);   /* 800B6E04 */
    s1 = t0 - 8u;   /* 800B6E08 */
    v0 = v0 + s1;   /* 800B6E0C */
    B29B_SH(sp + 34u, v0);   /* 800B6E10 */
    B29B_LW(v0, s7 + 0u);   /* 800B6E14 */
    a2 = sp + 24u;   /* 800B6E18 */
    B29B_LH(v0, v0 + 808u);   /* 800B6E1C */
    a3 = s6;   /* 800B6E20 */
    v0 = v0 - s5;   /* 800B6E24 */
    B29B_SH(sp + 36u, v0);   /* 800B6E28 */
    B29B_LW(v0, s7 + 0u);   /* 800B6E2C */
    B29B_LW(a0, fp - 8608u);   /* 800B6E30 */
    B29B_LH(v0, v0 + 810u);   /* 800B6E34 */
    a0 = a0 + 84u;   /* 800B6E38 */
    v0 = v0 + s1;   /* 800B6E3C */
    B29B_SH(sp + 38u, v0);   /* 800B6E40 */
    /* 800B6E44 */
    B29B_SW(sp + 16u, 0u);
    B29B_QUAD(v0, a0, a1, a2, a3);
    a1 = 0u;   /* 800B6E4C */
    B29B_LW(a0, fp - 8608u);   /* 800B6E50 */
    B29B_LW(a3, sp + 88u);   /* 800B6E54 */
    a2 = sp + 24u;   /* 800B6E58 */
    B29B_SW(sp + 16u, 0u);   /* 800B6E5C */
    /* 800B6E60 */
    a0 = a0 + 56u;
    B29B_QUAD(v0, a0, a1, a2, a3);
    B29B_LW(v0, s7 + 0u);   /* 800B6E68 */
    /* nop */   /* 800B6E6C */
    B29B_LH(v0, v0 + 808u);   /* 800B6E70 */
    /* nop */   /* 800B6E74 */
    v0 = v0 + s2;   /* 800B6E78 */
    B29B_SH(sp + 24u, v0);   /* 800B6E7C */
    B29B_LW(v0, s7 + 0u);   /* 800B6E80 */
    /* nop */   /* 800B6E84 */
    B29B_LH(v0, v0 + 810u);   /* 800B6E88 */
    /* nop */   /* 800B6E8C */
    v0 = v0 + s0;   /* 800B6E90 */
    B29B_SH(sp + 26u, v0);   /* 800B6E94 */
    B29B_LW(v0, s7 + 0u);   /* 800B6E98 */
    /* nop */   /* 800B6E9C */
    B29B_LH(v0, v0 + 808u);   /* 800B6EA0 */
    /* nop */   /* 800B6EA4 */
    v0 = v0 + s3;   /* 800B6EA8 */
    B29B_SH(sp + 28u, v0);   /* 800B6EAC */
    B29B_LW(v0, s7 + 0u);   /* 800B6EB0 */
    /* nop */   /* 800B6EB4 */
    B29B_LH(v0, v0 + 810u);   /* 800B6EB8 */
    /* nop */   /* 800B6EBC */
    v0 = v0 + s0;   /* 800B6EC0 */
    B29B_SH(sp + 30u, v0);   /* 800B6EC4 */
    B29B_LW(v0, s7 + 0u);   /* 800B6EC8 */
    /* nop */   /* 800B6ECC */
    B29B_LH(v0, v0 + 808u);   /* 800B6ED0 */
    /* nop */   /* 800B6ED4 */
    v0 = v0 + s2;   /* 800B6ED8 */
    B29B_SH(sp + 32u, v0);   /* 800B6EDC */
    B29B_LW(v0, s7 + 0u);   /* 800B6EE0 */
    /* nop */   /* 800B6EE4 */
    B29B_LH(v0, v0 + 810u);   /* 800B6EE8 */
    a1 = 0u;   /* 800B6EEC */
    v0 = v0 + s1;   /* 800B6EF0 */
    B29B_SH(sp + 34u, v0);   /* 800B6EF4 */
    B29B_LW(v0, s7 + 0u);   /* 800B6EF8 */
    a2 = sp + 24u;   /* 800B6EFC */
    B29B_LH(v0, v0 + 808u);   /* 800B6F00 */
    a3 = s6;   /* 800B6F04 */
    v0 = v0 + s3;   /* 800B6F08 */
    B29B_SH(sp + 36u, v0);   /* 800B6F0C */
    B29B_LW(v0, s7 + 0u);   /* 800B6F10 */
    B29B_LW(a0, fp - 8608u);   /* 800B6F14 */
    B29B_LH(v0, v0 + 810u);   /* 800B6F18 */
    a0 = a0 + 84u;   /* 800B6F1C */
    v0 = v0 + s1;   /* 800B6F20 */
    B29B_SH(sp + 38u, v0);   /* 800B6F24 */
    /* 800B6F28 */
    B29B_SW(sp + 16u, 0u);
    B29B_QUAD(v0, a0, a1, a2, a3);
    a1 = 0u;   /* 800B6F30 */
    B29B_LW(a0, fp - 8608u);   /* 800B6F34 */
    B29B_LW(a3, sp + 88u);   /* 800B6F38 */
    a2 = sp + 24u;   /* 800B6F3C */
    B29B_SW(sp + 16u, 0u);   /* 800B6F40 */
    a0 = a0 + 56u;   /* 800B6F44 */
L_800B6F48:
    /* 800B6F48 */
    B29B_QUAD(v0, a0, a1, a2, a3);
    v0 = 0x80060000u;   /* 800B6F50 */
L_800B6F54:
    B29B_LW(t0, sp + 56u);   /* 800B6F54 */
L_800B6F58:
    B29B_LW(v0, v0 + 23056u);   /* 800B6F58 */
    t0 = t0 + 1u;   /* 800B6F5C */
    v0 = v0 >> 9;   /* 800B6F60 */
    v0 = v0 & 0xFu;   /* 800B6F64 */
    v0 = (int32_t)t0 < (int32_t)v0 ? 1u : 0u;   /* 800B6F68 */
    /* 800B6F6C */ if (v0 != 0u) {
        B29B_SW(sp + 56u, t0);
        goto L_800B67BC;
    }
    B29B_SW(sp + 56u, t0);   /* 800B6F70 */
L_800B6F74:
    B29B_LW(ra, sp + 140u);   /* 800B6F74 */
    B29B_LW(fp, sp + 136u);   /* 800B6F78 */
    B29B_LW(s7, sp + 132u);   /* 800B6F7C */
    B29B_LW(s6, sp + 128u);   /* 800B6F80 */
    B29B_LW(s5, sp + 124u);   /* 800B6F84 */
    B29B_LW(s4, sp + 120u);   /* 800B6F88 */
    B29B_LW(s3, sp + 116u);   /* 800B6F8C */
    B29B_LW(s2, sp + 112u);   /* 800B6F90 */
    B29B_LW(s1, sp + 108u);   /* 800B6F94 */
    B29B_LW(s0, sp + 104u);   /* 800B6F98 */
    /* 800B6F9C */
    sp = sp + 144u;
    goto done;

done:
    if (ra != regs[9])                                 /* the saved ra was overwritten: the original returns to that address, the C leaves it to the original */
        goto fail;
    regs[0] = s0; regs[1] = s1; regs[2] = s2; regs[3] = s3; regs[4] = s4; regs[5] = s5; regs[6] = s6; regs[7] = s7; regs[8] = fp; regs[9] = ra; regs[10] = gp;
    return 1;
fail:
    b13_undo(g);
    return 0;
}

#undef B29B_LW
#undef B29B_LH
#undef B29B_SW
#undef B29B_SH
#undef B29B_SB
#undef B29B_STEP
#undef B29B_CLOCK
#undef B29B_QUAD

/* ---- Batch 29 29c: EXE SheetDrawSimple 0x8001E0E0 (665 instructions, drawing). Where it is entered: by jal from SheetsDraw (0x800245B0, the one call site; `jal 0x8001E0E0` with `addu a0,s0,zero` in its delay slot, reached for a
 * sheet of the list at 0x80074FE4 whose +0x68 and +0x78 are both 1 or whose +0x1A is 1; the other sheets go to SheetDrawView), argument a0 = the sheet record, the stack is the game's own (sp = 0x1F8001xx during the circuit
 * draw: the scratchpad). Nothing is read after the call except v0 (SheetsDraw returns it and the next jal overwrites it; HI / LO and the caller-saved registers are read by no one: livecheck29c.py, hilo29c.py; v1 and a1 .. a3
 * are not read either, v1 is untouched by the original): the original gives back s0 .. s7, gp, fp and ra as it found them, and the adapter sets v0 only. What it does: a sheet of H x W cells ([a0 + 104] rows, [a0 + 120]
 * columns; 12 byte cell records from a0 + 128, one more at the end of a row), its corner at the vector a0 + 44 (x, y, z) and its steps along the two axes at a0 + 92 and a0 + 108. Per cell with a positive word 0 the cell's
 * corner is sent through the GTE (RTPT of the corner and the two steps, NCLIP to cull the back face, RTPS for the fourth point, the AND of the four SXY words against 0xF3008600 to cull a cell wholly off one side of the
 * screen, AVSZ4 for the depth), the visible ones get a GPU packet of 52 bytes at the output pointer [0x80068AFC] (word 0x80068B00 counts the packets; a sheet stops when it plus the rows of the next column would pass
 * 6000), linked into the ordering table slot [0x8007924C] + ((OTZ >> 3) - ((word +0x38 & 0x1E) * 8 - 128) + 1024) & 0x1FFC; the cell's texture word (+8, top five bits = the vertex order, 0 .. 28 by 4, a jump table of
 * eight entries, three copies of the loop for the flag bits 0x1 / 0x20 of the sheet's word +0x38) picks how the four UV pairs are written into the packet. The original is the lift of its 665 instructions
 * (gen29c.py: named registers, one statement per instruction, the branch delay slots run before the jump, `add` / `addi` / `sub` overflow is a decline, `mult` / `mflo` through a LO word, the GTE instructions through the guest
 * hooks in the original's order, `jr t9` a switch on the eight table entries read from memory: any other value declines). The original's 300 byte frame is real memory: the locals at sp + 244 .. 299 (the cell position, the
 * two steps, the table pointers) are loaded and stored as the original does, so a packet or a sheet that overlaps them behaves as the original. The eight register saves at sp .. sp + 31 are dead and are not written: a
 * load or store that touches them DECLINES, as does everything the original would fault on or trap on: an unaligned sp, an unaligned or non-RAM / non-scratchpad (0x1F800000 .. 0x1F8003FF) load or store address (an
 * address error, a texture word whose top five bits are not a multiple of 4 reads an unaligned table entry), an `add` / `addi` / `sub` that overflows, a table entry that is none of the eight, a turn count above
 * MMR_B29C_STEPS (400000 loop heads: the original runs for ever on a huge row / column count) and more stores than the undo log holds. The cell loop issues GTE instructions, so the C declines (before the first one, with the
 * stores of the frame undone) while the PGXP engine is on and while the widescreen cull is engaged: the twelve `sxy_read_sites` of game.toml / game8.toml (0x8001E2B4 / E2BC / E2C0 / E2D4, E5B4 / E5BC / E5C0 / E5D4,
 * E8B4 / E8BC / E8C0 / E8D4: the mfc2 of SXY0 .. SXY2 and SXY2 of the three copies of the loop) read the X of a screen word through the runtime's helper, which this C does not do. A sheet whose loop does not reach a GTE
 * instruction (no cell, or the packet budget already spent) is never declined for them. A declined call has undone every store and put the GTE words back (gte_mark / gte_undo). ---- */
#ifndef MMR_B29C_STEPS
#define MMR_B29C_STEPS 400000u
#endif

/* True where a load or store at `a` is an aligned word of RAM / scratchpad (b28c_ram) and does not touch the dead register saves at [sp, sp + 32). */
static int b29c_ok(uint32_t a, uint32_t sp)
{
    return b28c_ram(a) && a - sp >= 32u;
}

#define B29C_LW(dst, ea) do { uint32_t a_ = (ea); if (!b29c_ok(a_, sp)) goto fail; (dst) = lg->read_word(a_); } while (0)
#define B29C_SW(ea, v) do { uint32_t a_ = (ea); if (!b29c_ok(a_, sp) || g_b13_log_n >= MMR_B13_LOG_MAX) goto fail; lg->write_word(a_, (v)); } while (0)
#define B29C_STEP() do { if (++steps > MMR_B29C_STEPS) goto fail; } while (0)
#define B29C_GTE_START() do { if (!started) { if ((g->ws_cull && g->ws_cull()) || !gte_usable(g)) goto fail; started = 1; gte_mark(g); } } while (0)

int mmr_sheet_draw_simple(const MmrGuest* g, uint32_t sp0, uint32_t a0, uint32_t* v0p)
{
    const MmrGuest* lg;
    uint32_t sp, lo = 0u, steps = 0u, tgt = 0u;
    uint32_t at = 0u, v0 = 0u, a1 = 0u, t0 = 0u, t1 = 0u, t2 = 0u, t3 = 0u, t4 = 0u, t5 = 0u, t6 = 0u, t8 = 0u, t9 = 0u;
    uint32_t s0 = 0u, s1 = 0u, s6 = 0u;
    int started = 0;
    if ((sp0 & 3u) != 0u || add_overflows(sp0, (uint32_t)-300))
        return 0;
    sp = sp0 - 300u;                                   /* the frame of the original */
    if (!b28c_ram(sp) || !b28c_ram(sp + 28u))          /* the eight register saves would fault */
        return 0;
    lg = b15_logging_guest(g);
    B29C_LW(t0, a0 + 104u);   /* 8001E104 */
    t1 = 0xCu;   /* 8001E108 */
    lo = (uint32_t)((int64_t)(int32_t)t0 * (int64_t)(int32_t)t1);   /* 8001E10C */
    B29C_LW(t0, a0 + 92u);   /* 8001E110 */
    B29C_LW(t1, a0 + 96u);   /* 8001E114 */
    B29C_LW(t2, a0 + 100u);   /* 8001E118 */
    B29C_SW(sp + 256u, t0);   /* 8001E11C */
    B29C_SW(sp + 260u, t1);   /* 8001E120 */
    B29C_SW(sp + 264u, t2);   /* 8001E124 */
    B29C_LW(t0, a0 + 108u);   /* 8001E128 */
    B29C_LW(t1, a0 + 112u);   /* 8001E12C */
    B29C_LW(t2, a0 + 116u);   /* 8001E130 */
    B29C_SW(sp + 268u, t0);   /* 8001E134 */
    B29C_SW(sp + 272u, t1);   /* 8001E138 */
    B29C_SW(sp + 276u, t2);   /* 8001E13C */
    t2 = 0x80080000u;   /* 8001E140 */
    B29C_LW(t2, t2 - 28084u);   /* 8001E144 */
    B29C_LW(t1, a0 + 56u);   /* 8001E148 */
    a1 = lo;   /* 8001E14C */
    B29C_SW(sp + 288u, t2);   /* 8001E150 */
    t1 = t1 & 0x1Eu;   /* 8001E154 */
    t1 = t1 << 3;   /* 8001E158 */
    if (add_overflows(t1, (uint32_t)-128)) goto fail;
    t1 = t1 - 128u;   /* 8001E15C */
    t1 = t1 & 0x1FFCu;   /* 8001E160 */
    t0 = 8060u;   /* 8001E164 */
    if (sub_overflows(t0, t1)) goto fail;
    t0 = t0 - t1;   /* 8001E168 */
    t0 = t0 & 0x1FFCu;   /* 8001E16C */
    if (add_overflows(t0, t2)) goto fail;
    t0 = t0 + t2;   /* 8001E170 */
    B29C_SW(sp + 296u, t1);   /* 8001E174 */
    B29C_SW(sp + 292u, t0);   /* 8001E178 */
    B29C_LW(t5, a0 + 44u);   /* 8001E17C */
    B29C_LW(t6, a0 + 48u);   /* 8001E180 */
    B29C_LW(t8, a0 + 52u);   /* 8001E184 */
    B29C_SW(sp + 244u, t5);   /* 8001E188 */
    B29C_SW(sp + 248u, t6);   /* 8001E18C */
    B29C_SW(sp + 252u, t8);   /* 8001E190 */
    if (add_overflows(a0, 128u)) goto fail;
    t1 = a0 + 128u;   /* 8001E194 */
    t2 = 0x80070000u;   /* 8001E198 */
    B29C_LW(t2, t2 - 29956u);   /* 8001E19C */
    v0 = 0x80070000u;   /* 8001E1A0 */
    B29C_LW(v0, v0 - 29952u);   /* 8001E1A4 */
    s0 = 0u;   /* 8001E1A8 */
    B29C_LW(s1, a0 + 120u);   /* 8001E1AC */
    /* nop */   /* 8001E1B0 */
    if (add_overflows(s1, (uint32_t)-1)) goto fail;
    s1 = s1 - 1u;   /* 8001E1B4 */
L_8001E1B8:
    B29C_STEP();
    B29C_LW(t3, a0 + 104u);   /* 8001E1B8 */
    /* nop */   /* 8001E1BC */
    if (add_overflows(t3, (uint32_t)-1)) goto fail;
    t3 = t3 - 1u;   /* 8001E1C0 */
    if (add_overflows(v0, t3)) goto fail;
    t0 = v0 + t3;   /* 8001E1C4 */
    if (add_overflows(t0, (uint32_t)-6000)) goto fail;
    t0 = t0 - 6000u;   /* 8001E1C8 */
    /* 8001E1CC */ if ((int32_t)t0 >= 0) {
        B29C_LW(t0, a0 + 56u);
        goto L_8001EB0C;
    }
    B29C_LW(t0, a0 + 56u);   /* 8001E1D0 */
    /* nop */   /* 8001E1D4 */
    t4 = t0 & 0x1u;   /* 8001E1D8 */
    /* 8001E1DC */ if (t4 != 0u) {
        t4 = t0 & 0x20u;
        goto L_8001E7F8;
    }
    t4 = t0 & 0x20u;   /* 8001E1E0 */
    /* 8001E1E4 */ if (t4 != 0u) {
        B29C_LW(t0, t1 + 0u);
        goto L_8001E4F8;
    }
L_8001E1E8:
    B29C_STEP();
    B29C_LW(t0, t1 + 0u);   /* 8001E1E8 */
    /* nop */   /* 8001E1EC */
    /* 8001E1F0 */ if ((int32_t)t0 <= 0) {
        B29C_SW(t2 + 4u, t0);
        goto L_8001E4E4;
    }
    B29C_SW(t2 + 4u, t0);   /* 8001E1F4 */
    t0 = t6 << 16;   /* 8001E1F8 */
    t4 = t5 & 0xFFFFu;   /* 8001E1FC */
    t0 = t0 | t4;   /* 8001E200 */
    B29C_GTE_START();
    lg->gte_mtc2(0, t0);   /* 8001E204 */
    lg->gte_mtc2(1, t8);   /* 8001E208 */
    B29C_LW(t0, sp + 268u);   /* 8001E20C */
    B29C_LW(t4, sp + 272u);   /* 8001E210 */
    if (add_overflows(t5, t0)) goto fail;
    t5 = t5 + t0;   /* 8001E214 */
    t0 = t5 & 0xFFFFu;   /* 8001E218 */
    if (add_overflows(t6, t4)) goto fail;
    t6 = t6 + t4;   /* 8001E21C */
    t4 = t6 << 16;   /* 8001E220 */
    t0 = t0 | t4;   /* 8001E224 */
    B29C_LW(t4, sp + 276u);   /* 8001E228 */
    lg->gte_mtc2(2, t0);   /* 8001E22C */
    if (add_overflows(t8, t4)) goto fail;
    t8 = t8 + t4;   /* 8001E230 */
    lg->gte_mtc2(3, t8);   /* 8001E234 */
    B29C_LW(t0, sp + 256u);   /* 8001E238 */
    B29C_LW(t4, sp + 260u);   /* 8001E23C */
    if (add_overflows(t5, t0)) goto fail;
    t5 = t5 + t0;   /* 8001E240 */
    t0 = t5 & 0xFFFFu;   /* 8001E244 */
    if (add_overflows(t6, t4)) goto fail;
    t6 = t6 + t4;   /* 8001E248 */
    t4 = t6 << 16;   /* 8001E24C */
    t0 = t0 | t4;   /* 8001E250 */
    B29C_LW(t4, sp + 264u);   /* 8001E254 */
    lg->gte_mtc2(4, t0);   /* 8001E258 */
    if (add_overflows(t8, t4)) goto fail;
    t8 = t8 + t4;   /* 8001E25C */
    lg->gte_mtc2(5, t8);   /* 8001E260 */
    B29C_LW(t0, sp + 268u);   /* 8001E264 */
    B29C_LW(t4, sp + 272u);   /* 8001E268 */
    lg->gte_cop2(0x0280030u);   /* 8001E26C */
    if (sub_overflows(t5, t0)) goto fail;
    t5 = t5 - t0;   /* 8001E270 */
    t0 = t5 & 0xFFFFu;   /* 8001E274 */
    if (sub_overflows(t6, t4)) goto fail;
    t6 = t6 - t4;   /* 8001E278 */
    t4 = t6 << 16;   /* 8001E27C */
    t0 = t0 | t4;   /* 8001E280 */
    B29C_LW(t4, sp + 276u);   /* 8001E284 */
    B29C_LW(s6, t1 + 12u);   /* 8001E288 */
    lg->gte_cop2(0x1400006u);   /* 8001E28C */
    lg->gte_mtc2(0, t0);   /* 8001E290 */
    if (sub_overflows(t8, t4)) goto fail;
    t8 = t8 - t4;   /* 8001E294 */
    lg->gte_mtc2(1, t8);   /* 8001E298 */
    t0 = lg->gte_mfc2(24);   /* 8001E29C */
    /* nop */   /* 8001E2A0 */
    /* 8001E2A4 */ if ((int32_t)t0 > 0) {
        B29C_SW(t2 + 8u, lg->gte_mfc2(12));
        goto L_8001E4E4;
    }
    B29C_SW(t2 + 8u, lg->gte_mfc2(12));   /* 8001E2A8 */
    B29C_SW(t2 + 32u, lg->gte_mfc2(13));   /* 8001E2AC */
    B29C_SW(t2 + 44u, lg->gte_mfc2(14));   /* 8001E2B0 */
    t9 = lg->gte_mfc2(12);   /* 8001E2B4 */
    B29C_SW(t2 + 16u, s6);   /* 8001E2B8 */
    s6 = lg->gte_mfc2(13);   /* 8001E2BC */
    t4 = lg->gte_mfc2(14);   /* 8001E2C0 */
    t9 = t9 & s6;   /* 8001E2C4 */
    t9 = t9 & t4;   /* 8001E2C8 */
    lg->gte_cop2(0x0180001u);   /* 8001E2CC */
    t0 = 0xF3000000u;   /* 8001E2D0 */
    s6 = lg->gte_mfc2(14);   /* 8001E2D4 */
    t0 = t0 | 0x8600u;   /* 8001E2D8 */
    t9 = t9 & s6;   /* 8001E2DC */
    t9 = t9 & t0;   /* 8001E2E0 */
    /* 8001E2E4 */ if (t9 != 0u) {
        if (add_overflows(t1, a1)) goto fail;
        t9 = t1 + a1;
        goto L_8001E4E4;
    }
    if (add_overflows(t1, a1)) goto fail;
    t9 = t1 + a1;   /* 8001E2E8 */
    B29C_LW(t0, t9 + 0u);   /* 8001E2EC */
    B29C_LW(t4, t9 + 12u);   /* 8001E2F0 */
    B29C_SW(t2 + 28u, t0);   /* 8001E2F4 */
    lg->gte_cop2(0x168002Eu);   /* 8001E2F8 */
    B29C_SW(t2 + 40u, t4);   /* 8001E2FC */
    t4 = lg->gte_mfc2(7);   /* 8001E300 */
    /* nop */   /* 8001E304 */
    t0 = (int32_t)t4 < 32 ? 1u : 0u;   /* 8001E308 */
    /* 8001E30C */ if (t0 != 0u) {
        t4 = (uint32_t)((int32_t)t4 >> 3);
        goto L_8001E4E4;
    }
    t4 = (uint32_t)((int32_t)t4 >> 3);   /* 8001E310 */
    B29C_LW(t0, sp + 296u);   /* 8001E314 */
    if (add_overflows(t4, 1024u)) goto fail;
    t4 = t4 + 1024u;   /* 8001E318 */
    if (sub_overflows(t4, t0)) goto fail;
    t4 = t4 - t0;   /* 8001E31C */
    B29C_LW(t0, sp + 288u);   /* 8001E320 */
    t4 = t4 & 0x1FFCu;   /* 8001E324 */
    if (add_overflows(t0, t4)) goto fail;
    t9 = t0 + t4;   /* 8001E328 */
    t4 = 0x00FF0000u;   /* 8001E32C */
    B29C_LW(t0, t9 + 0u);   /* 8001E330 */
    at = 0xFFFFu;   /* 8001E334 */
    t4 = t4 + at;   /* 8001E338 */
    s6 = t0 & t4;   /* 8001E33C */
    t0 = 0x0C000000u;   /* 8001E340 */
    t0 = s6 | t0;   /* 8001E344 */
    s6 = t2 & t4;   /* 8001E348 */
    B29C_LW(t4, t1 + 4u);   /* 8001E34C */
    B29C_SW(t2 + 20u, lg->gte_mfc2(14));   /* 8001E350 */
    B29C_SW(t9 + 0u, s6);   /* 8001E354 */
    B29C_SW(t2 + 0u, t0);   /* 8001E358 */
    B29C_LW(t0, t1 + 8u);   /* 8001E35C */
    t9 = 0x80010000u;   /* 8001E360 */
    t9 = t9 | 0xE380u;   /* 8001E364 */
    s6 = t0 >> 27;   /* 8001E368 */
    if (add_overflows(t9, s6)) goto fail;
    t9 = t9 + s6;   /* 8001E36C */
    B29C_LW(t9, t9 + 0u);   /* 8001E370 */
    s6 = t0 & 0xFF00u;   /* 8001E374 */
    /* 8001E378 */ tgt = t9;
    t9 = t0 & 0xFFu;
    switch (tgt) {
    case 0x8001E3A0u: goto L_8001E3A0;
    case 0x8001E3C4u: goto L_8001E3C4;
    case 0x8001E3E4u: goto L_8001E3E4;
    case 0x8001E404u: goto L_8001E404;
    case 0x8001E424u: goto L_8001E424;
    case 0x8001E484u: goto L_8001E484;
    case 0x8001E464u: goto L_8001E464;
    case 0x8001E444u: goto L_8001E444;
    default: goto fail;
    }

L_8001E3A0:
    B29C_SW(t2 + 12u, t4);   /* 8001E3A0 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E3A4 */
    B29C_SW(t2 + 24u, t4);   /* 8001E3A8 */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E3AC */
    B29C_SW(t2 + 48u, t4);   /* 8001E3B0 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E3B4 */
    B29C_SW(t2 + 36u, t4);   /* 8001E3B8 */
    /* 8001E3BC */
    t4 = 0xFFFFu;
    goto L_8001E4C0;
L_8001E3C4:
    B29C_SW(t2 + 48u, t4);   /* 8001E3C4 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E3C8 */
    B29C_SW(t2 + 24u, t4);   /* 8001E3CC */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E3D0 */
    B29C_SW(t2 + 12u, t4);   /* 8001E3D4 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E3D8 */
    /* 8001E3DC */
    B29C_SW(t2 + 36u, t4);
    goto L_8001E4A0;
L_8001E3E4:
    B29C_SW(t2 + 36u, t4);   /* 8001E3E4 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E3E8 */
    B29C_SW(t2 + 48u, t4);   /* 8001E3EC */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E3F0 */
    B29C_SW(t2 + 24u, t4);   /* 8001E3F4 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E3F8 */
    /* 8001E3FC */
    B29C_SW(t2 + 12u, t4);
    goto L_8001E4A0;
L_8001E404:
    B29C_SW(t2 + 12u, t4);   /* 8001E404 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E408 */
    B29C_SW(t2 + 36u, t4);   /* 8001E40C */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E410 */
    B29C_SW(t2 + 48u, t4);   /* 8001E414 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E418 */
    /* 8001E41C */
    B29C_SW(t2 + 24u, t4);
    goto L_8001E4A0;
L_8001E424:
    B29C_SW(t2 + 24u, t4);   /* 8001E424 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E428 */
    B29C_SW(t2 + 12u, t4);   /* 8001E42C */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E430 */
    B29C_SW(t2 + 36u, t4);   /* 8001E434 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E438 */
    /* 8001E43C */
    B29C_SW(t2 + 48u, t4);
    goto L_8001E4A0;
L_8001E444:
    B29C_SW(t2 + 36u, t4);   /* 8001E444 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E448 */
    B29C_SW(t2 + 12u, t4);   /* 8001E44C */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E450 */
    B29C_SW(t2 + 24u, t4);   /* 8001E454 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E458 */
    /* 8001E45C */
    B29C_SW(t2 + 48u, t4);
    goto L_8001E4A0;
L_8001E464:
    B29C_SW(t2 + 48u, t4);   /* 8001E464 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E468 */
    B29C_SW(t2 + 36u, t4);   /* 8001E46C */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E470 */
    B29C_SW(t2 + 12u, t4);   /* 8001E474 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E478 */
    /* 8001E47C */
    B29C_SW(t2 + 24u, t4);
    goto L_8001E4A0;
L_8001E484:
    B29C_SW(t2 + 24u, t4);   /* 8001E484 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E488 */
    B29C_SW(t2 + 48u, t4);   /* 8001E48C */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E490 */
    B29C_SW(t2 + 36u, t4);   /* 8001E494 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E498 */
    B29C_SW(t2 + 12u, t4);   /* 8001E49C */
L_8001E4A0:
    B29C_LW(t0, t1 + 4u);   /* 8001E4A0 */
    t9 = 0xFFFF0000u;   /* 8001E4A4 */
    t0 = t0 & t9;   /* 8001E4A8 */
    B29C_LW(s6, t2 + 12u);   /* 8001E4AC */
    t4 = 0xFFFFu;   /* 8001E4B0 */
    s6 = s6 & t4;   /* 8001E4B4 */
    s6 = s6 | t0;   /* 8001E4B8 */
    B29C_SW(t2 + 12u, s6);   /* 8001E4BC */
L_8001E4C0:
    B29C_LW(t0, t1 + 8u);   /* 8001E4C0 */
    t9 = 0x1FFF0000u;   /* 8001E4C4 */
    B29C_LW(s6, t2 + 24u);   /* 8001E4C8 */
    t0 = t0 & t9;   /* 8001E4CC */
    s6 = s6 & t4;   /* 8001E4D0 */
    s6 = s6 | t0;   /* 8001E4D4 */
    B29C_SW(t2 + 24u, s6);   /* 8001E4D8 */
    if (add_overflows(v0, 1u)) goto fail;
    v0 = v0 + 1u;   /* 8001E4DC */
    if (add_overflows(t2, 52u)) goto fail;
    t2 = t2 + 52u;   /* 8001E4E0 */
L_8001E4E4:
    if (add_overflows(t3, (uint32_t)-1)) goto fail;
    t3 = t3 - 1u;   /* 8001E4E4 */
    /* 8001E4E8 */ if ((int32_t)t3 > 0) {
        if (add_overflows(t1, 12u)) goto fail;
        t1 = t1 + 12u;
        goto L_8001E1E8;
    }
    if (add_overflows(t1, 12u)) goto fail;
    t1 = t1 + 12u;   /* 8001E4EC */
    /* 8001E4F0 */
    /* nop */
    goto L_8001EAC4;
L_8001E4F8:
    B29C_STEP();
    B29C_LW(t0, t1 + 0u);   /* 8001E4F8 */
    /* nop */   /* 8001E4FC */
    /* 8001E500 */ if ((int32_t)t0 <= 0) {
        B29C_SW(t2 + 4u, t0);
        goto L_8001E7E4;
    }
    B29C_SW(t2 + 4u, t0);   /* 8001E504 */
    t0 = t6 << 16;   /* 8001E508 */
    t4 = t5 & 0xFFFFu;   /* 8001E50C */
    t0 = t0 | t4;   /* 8001E510 */
    B29C_GTE_START();
    lg->gte_mtc2(0, t0);   /* 8001E514 */
    lg->gte_mtc2(1, t8);   /* 8001E518 */
    B29C_LW(t0, sp + 268u);   /* 8001E51C */
    B29C_LW(t4, sp + 272u);   /* 8001E520 */
    if (add_overflows(t5, t0)) goto fail;
    t5 = t5 + t0;   /* 8001E524 */
    t0 = t5 & 0xFFFFu;   /* 8001E528 */
    if (add_overflows(t6, t4)) goto fail;
    t6 = t6 + t4;   /* 8001E52C */
    t4 = t6 << 16;   /* 8001E530 */
    t0 = t0 | t4;   /* 8001E534 */
    B29C_LW(t4, sp + 276u);   /* 8001E538 */
    lg->gte_mtc2(2, t0);   /* 8001E53C */
    if (add_overflows(t8, t4)) goto fail;
    t8 = t8 + t4;   /* 8001E540 */
    lg->gte_mtc2(3, t8);   /* 8001E544 */
    B29C_LW(t0, sp + 256u);   /* 8001E548 */
    B29C_LW(t4, sp + 260u);   /* 8001E54C */
    if (add_overflows(t5, t0)) goto fail;
    t5 = t5 + t0;   /* 8001E550 */
    t0 = t5 & 0xFFFFu;   /* 8001E554 */
    if (add_overflows(t6, t4)) goto fail;
    t6 = t6 + t4;   /* 8001E558 */
    t4 = t6 << 16;   /* 8001E55C */
    t0 = t0 | t4;   /* 8001E560 */
    B29C_LW(t4, sp + 264u);   /* 8001E564 */
    lg->gte_mtc2(4, t0);   /* 8001E568 */
    if (add_overflows(t8, t4)) goto fail;
    t8 = t8 + t4;   /* 8001E56C */
    lg->gte_mtc2(5, t8);   /* 8001E570 */
    B29C_LW(t0, sp + 268u);   /* 8001E574 */
    B29C_LW(t4, sp + 272u);   /* 8001E578 */
    lg->gte_cop2(0x0280030u);   /* 8001E57C */
    if (sub_overflows(t5, t0)) goto fail;
    t5 = t5 - t0;   /* 8001E580 */
    t0 = t5 & 0xFFFFu;   /* 8001E584 */
    if (sub_overflows(t6, t4)) goto fail;
    t6 = t6 - t4;   /* 8001E588 */
    t4 = t6 << 16;   /* 8001E58C */
    t0 = t0 | t4;   /* 8001E590 */
    B29C_LW(t4, sp + 276u);   /* 8001E594 */
    B29C_LW(s6, t1 + 12u);   /* 8001E598 */
    lg->gte_mtc2(0, t0);   /* 8001E59C */
    if (sub_overflows(t8, t4)) goto fail;
    t8 = t8 - t4;   /* 8001E5A0 */
    lg->gte_mtc2(1, t8);   /* 8001E5A4 */
    B29C_SW(t2 + 8u, lg->gte_mfc2(12));   /* 8001E5A8 */
    B29C_SW(t2 + 32u, lg->gte_mfc2(13));   /* 8001E5AC */
    B29C_SW(t2 + 44u, lg->gte_mfc2(14));   /* 8001E5B0 */
    t9 = lg->gte_mfc2(12);   /* 8001E5B4 */
    B29C_SW(t2 + 16u, s6);   /* 8001E5B8 */
    s6 = lg->gte_mfc2(13);   /* 8001E5BC */
    t4 = lg->gte_mfc2(14);   /* 8001E5C0 */
    t9 = t9 & s6;   /* 8001E5C4 */
    t9 = t9 & t4;   /* 8001E5C8 */
    lg->gte_cop2(0x0180001u);   /* 8001E5CC */
    t0 = 0xF3000000u;   /* 8001E5D0 */
    s6 = lg->gte_mfc2(14);   /* 8001E5D4 */
    t0 = t0 | 0x8600u;   /* 8001E5D8 */
    t9 = t9 & s6;   /* 8001E5DC */
    t9 = t9 & t0;   /* 8001E5E0 */
    /* 8001E5E4 */ if (t9 != 0u) {
        if (add_overflows(t1, a1)) goto fail;
        t9 = t1 + a1;
        goto L_8001E7E4;
    }
    if (add_overflows(t1, a1)) goto fail;
    t9 = t1 + a1;   /* 8001E5E8 */
    B29C_LW(t0, t9 + 0u);   /* 8001E5EC */
    B29C_LW(t4, t9 + 12u);   /* 8001E5F0 */
    B29C_SW(t2 + 28u, t0);   /* 8001E5F4 */
    lg->gte_cop2(0x168002Eu);   /* 8001E5F8 */
    B29C_SW(t2 + 40u, t4);   /* 8001E5FC */
    t4 = lg->gte_mfc2(7);   /* 8001E600 */
    /* nop */   /* 8001E604 */
    t0 = (int32_t)t4 < 32 ? 1u : 0u;   /* 8001E608 */
    /* 8001E60C */ if (t0 != 0u) {
        t4 = (uint32_t)((int32_t)t4 >> 3);
        goto L_8001E7E4;
    }
    t4 = (uint32_t)((int32_t)t4 >> 3);   /* 8001E610 */
    B29C_LW(t0, sp + 296u);   /* 8001E614 */
    if (add_overflows(t4, 1024u)) goto fail;
    t4 = t4 + 1024u;   /* 8001E618 */
    if (sub_overflows(t4, t0)) goto fail;
    t4 = t4 - t0;   /* 8001E61C */
    B29C_LW(t0, sp + 288u);   /* 8001E620 */
    t4 = t4 & 0x1FFCu;   /* 8001E624 */
    if (add_overflows(t0, t4)) goto fail;
    t9 = t0 + t4;   /* 8001E628 */
    t4 = 0x00FF0000u;   /* 8001E62C */
    B29C_LW(t0, t9 + 0u);   /* 8001E630 */
    at = 0xFFFFu;   /* 8001E634 */
    t4 = t4 + at;   /* 8001E638 */
    s6 = t0 & t4;   /* 8001E63C */
    t0 = 0x0C000000u;   /* 8001E640 */
    t0 = s6 | t0;   /* 8001E644 */
    s6 = t2 & t4;   /* 8001E648 */
    B29C_LW(t4, t1 + 4u);   /* 8001E64C */
    B29C_SW(t9 + 0u, s6);   /* 8001E650 */
    B29C_SW(t2 + 0u, t0);   /* 8001E654 */
    B29C_SW(t2 + 20u, lg->gte_mfc2(14));   /* 8001E658 */
    B29C_LW(t0, t1 + 8u);   /* 8001E65C */
    t9 = 0x80010000u;   /* 8001E660 */
    t9 = t9 | 0xE680u;   /* 8001E664 */
    s6 = t0 >> 27;   /* 8001E668 */
    if (add_overflows(t9, s6)) goto fail;
    t9 = t9 + s6;   /* 8001E66C */
    B29C_LW(t9, t9 + 0u);   /* 8001E670 */
    s6 = t0 & 0xFF00u;   /* 8001E674 */
    /* 8001E678 */ tgt = t9;
    t9 = t0 & 0xFFu;
    switch (tgt) {
    case 0x8001E6A0u: goto L_8001E6A0;
    case 0x8001E6C4u: goto L_8001E6C4;
    case 0x8001E6E4u: goto L_8001E6E4;
    case 0x8001E704u: goto L_8001E704;
    case 0x8001E724u: goto L_8001E724;
    case 0x8001E784u: goto L_8001E784;
    case 0x8001E764u: goto L_8001E764;
    case 0x8001E744u: goto L_8001E744;
    default: goto fail;
    }

L_8001E6A0:
    B29C_SW(t2 + 12u, t4);   /* 8001E6A0 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E6A4 */
    B29C_SW(t2 + 24u, t4);   /* 8001E6A8 */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E6AC */
    B29C_SW(t2 + 48u, t4);   /* 8001E6B0 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E6B4 */
    B29C_SW(t2 + 36u, t4);   /* 8001E6B8 */
    /* 8001E6BC */
    t4 = 0xFFFFu;
    goto L_8001E7C0;
L_8001E6C4:
    B29C_SW(t2 + 48u, t4);   /* 8001E6C4 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E6C8 */
    B29C_SW(t2 + 24u, t4);   /* 8001E6CC */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E6D0 */
    B29C_SW(t2 + 12u, t4);   /* 8001E6D4 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E6D8 */
    /* 8001E6DC */
    B29C_SW(t2 + 36u, t4);
    goto L_8001E7A0;
L_8001E6E4:
    B29C_SW(t2 + 36u, t4);   /* 8001E6E4 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E6E8 */
    B29C_SW(t2 + 48u, t4);   /* 8001E6EC */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E6F0 */
    B29C_SW(t2 + 24u, t4);   /* 8001E6F4 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E6F8 */
    /* 8001E6FC */
    B29C_SW(t2 + 12u, t4);
    goto L_8001E7A0;
L_8001E704:
    B29C_SW(t2 + 12u, t4);   /* 8001E704 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E708 */
    B29C_SW(t2 + 36u, t4);   /* 8001E70C */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E710 */
    B29C_SW(t2 + 48u, t4);   /* 8001E714 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E718 */
    /* 8001E71C */
    B29C_SW(t2 + 24u, t4);
    goto L_8001E7A0;
L_8001E724:
    B29C_SW(t2 + 24u, t4);   /* 8001E724 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E728 */
    B29C_SW(t2 + 12u, t4);   /* 8001E72C */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E730 */
    B29C_SW(t2 + 36u, t4);   /* 8001E734 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E738 */
    /* 8001E73C */
    B29C_SW(t2 + 48u, t4);
    goto L_8001E7A0;
L_8001E744:
    B29C_SW(t2 + 36u, t4);   /* 8001E744 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E748 */
    B29C_SW(t2 + 12u, t4);   /* 8001E74C */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E750 */
    B29C_SW(t2 + 24u, t4);   /* 8001E754 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E758 */
    /* 8001E75C */
    B29C_SW(t2 + 48u, t4);
    goto L_8001E7A0;
L_8001E764:
    B29C_SW(t2 + 48u, t4);   /* 8001E764 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E768 */
    B29C_SW(t2 + 36u, t4);   /* 8001E76C */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E770 */
    B29C_SW(t2 + 12u, t4);   /* 8001E774 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E778 */
    /* 8001E77C */
    B29C_SW(t2 + 24u, t4);
    goto L_8001E7A0;
L_8001E784:
    B29C_SW(t2 + 24u, t4);   /* 8001E784 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E788 */
    B29C_SW(t2 + 48u, t4);   /* 8001E78C */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E790 */
    B29C_SW(t2 + 36u, t4);   /* 8001E794 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E798 */
    B29C_SW(t2 + 12u, t4);   /* 8001E79C */
L_8001E7A0:
    B29C_LW(t0, t1 + 4u);   /* 8001E7A0 */
    t9 = 0xFFFF0000u;   /* 8001E7A4 */
    t0 = t0 & t9;   /* 8001E7A8 */
    B29C_LW(s6, t2 + 12u);   /* 8001E7AC */
    t4 = 0xFFFFu;   /* 8001E7B0 */
    s6 = s6 & t4;   /* 8001E7B4 */
    s6 = s6 | t0;   /* 8001E7B8 */
    B29C_SW(t2 + 12u, s6);   /* 8001E7BC */
L_8001E7C0:
    B29C_LW(t0, t1 + 8u);   /* 8001E7C0 */
    t9 = 0x1FFF0000u;   /* 8001E7C4 */
    B29C_LW(s6, t2 + 24u);   /* 8001E7C8 */
    t0 = t0 & t9;   /* 8001E7CC */
    s6 = s6 & t4;   /* 8001E7D0 */
    s6 = s6 | t0;   /* 8001E7D4 */
    B29C_SW(t2 + 24u, s6);   /* 8001E7D8 */
    if (add_overflows(v0, 1u)) goto fail;
    v0 = v0 + 1u;   /* 8001E7DC */
    if (add_overflows(t2, 52u)) goto fail;
    t2 = t2 + 52u;   /* 8001E7E0 */
L_8001E7E4:
    if (add_overflows(t3, (uint32_t)-1)) goto fail;
    t3 = t3 - 1u;   /* 8001E7E4 */
    /* 8001E7E8 */ if ((int32_t)t3 > 0) {
        if (add_overflows(t1, 12u)) goto fail;
        t1 = t1 + 12u;
        goto L_8001E4F8;
    }
    if (add_overflows(t1, 12u)) goto fail;
    t1 = t1 + 12u;   /* 8001E7EC */
    /* 8001E7F0 */
    /* nop */
    goto L_8001EAC4;
L_8001E7F8:
    B29C_STEP();
    B29C_LW(t0, t1 + 0u);   /* 8001E7F8 */
    /* nop */   /* 8001E7FC */
    /* 8001E800 */ if ((int32_t)t0 <= 0) {
        B29C_SW(t2 + 4u, t0);
        goto L_8001EAB8;
    }
    B29C_SW(t2 + 4u, t0);   /* 8001E804 */
    t0 = t6 << 16;   /* 8001E808 */
    t4 = t5 & 0xFFFFu;   /* 8001E80C */
    t0 = t0 | t4;   /* 8001E810 */
    B29C_GTE_START();
    lg->gte_mtc2(0, t0);   /* 8001E814 */
    lg->gte_mtc2(1, t8);   /* 8001E818 */
    B29C_LW(t0, sp + 268u);   /* 8001E81C */
    B29C_LW(t4, sp + 272u);   /* 8001E820 */
    if (add_overflows(t5, t0)) goto fail;
    t5 = t5 + t0;   /* 8001E824 */
    t0 = t5 & 0xFFFFu;   /* 8001E828 */
    if (add_overflows(t6, t4)) goto fail;
    t6 = t6 + t4;   /* 8001E82C */
    t4 = t6 << 16;   /* 8001E830 */
    t0 = t0 | t4;   /* 8001E834 */
    B29C_LW(t4, sp + 276u);   /* 8001E838 */
    lg->gte_mtc2(2, t0);   /* 8001E83C */
    if (add_overflows(t8, t4)) goto fail;
    t8 = t8 + t4;   /* 8001E840 */
    lg->gte_mtc2(3, t8);   /* 8001E844 */
    B29C_LW(t0, sp + 256u);   /* 8001E848 */
    B29C_LW(t4, sp + 260u);   /* 8001E84C */
    if (add_overflows(t5, t0)) goto fail;
    t5 = t5 + t0;   /* 8001E850 */
    t0 = t5 & 0xFFFFu;   /* 8001E854 */
    if (add_overflows(t6, t4)) goto fail;
    t6 = t6 + t4;   /* 8001E858 */
    t4 = t6 << 16;   /* 8001E85C */
    t0 = t0 | t4;   /* 8001E860 */
    B29C_LW(t4, sp + 264u);   /* 8001E864 */
    lg->gte_mtc2(4, t0);   /* 8001E868 */
    if (add_overflows(t8, t4)) goto fail;
    t8 = t8 + t4;   /* 8001E86C */
    lg->gte_mtc2(5, t8);   /* 8001E870 */
    B29C_LW(t0, sp + 268u);   /* 8001E874 */
    B29C_LW(t4, sp + 272u);   /* 8001E878 */
    lg->gte_cop2(0x0280030u);   /* 8001E87C */
    if (sub_overflows(t5, t0)) goto fail;
    t5 = t5 - t0;   /* 8001E880 */
    t0 = t5 & 0xFFFFu;   /* 8001E884 */
    if (sub_overflows(t6, t4)) goto fail;
    t6 = t6 - t4;   /* 8001E888 */
    t4 = t6 << 16;   /* 8001E88C */
    t0 = t0 | t4;   /* 8001E890 */
    B29C_LW(t4, sp + 276u);   /* 8001E894 */
    B29C_LW(s6, t1 + 12u);   /* 8001E898 */
    lg->gte_mtc2(0, t0);   /* 8001E89C */
    if (sub_overflows(t8, t4)) goto fail;
    t8 = t8 - t4;   /* 8001E8A0 */
    lg->gte_mtc2(1, t8);   /* 8001E8A4 */
    B29C_SW(t2 + 8u, lg->gte_mfc2(12));   /* 8001E8A8 */
    B29C_SW(t2 + 32u, lg->gte_mfc2(13));   /* 8001E8AC */
    B29C_SW(t2 + 44u, lg->gte_mfc2(14));   /* 8001E8B0 */
    t9 = lg->gte_mfc2(12);   /* 8001E8B4 */
    B29C_SW(t2 + 16u, s6);   /* 8001E8B8 */
    s6 = lg->gte_mfc2(13);   /* 8001E8BC */
    t4 = lg->gte_mfc2(14);   /* 8001E8C0 */
    t9 = t9 & s6;   /* 8001E8C4 */
    t9 = t9 & t4;   /* 8001E8C8 */
    lg->gte_cop2(0x0180001u);   /* 8001E8CC */
    t0 = 0xF3000000u;   /* 8001E8D0 */
    s6 = lg->gte_mfc2(14);   /* 8001E8D4 */
    t0 = t0 | 0x8600u;   /* 8001E8D8 */
    t9 = t9 & s6;   /* 8001E8DC */
    t9 = t9 & t0;   /* 8001E8E0 */
    /* 8001E8E4 */ if (t9 != 0u) {
        if (add_overflows(t1, a1)) goto fail;
        t9 = t1 + a1;
        goto L_8001EAB8;
    }
    if (add_overflows(t1, a1)) goto fail;
    t9 = t1 + a1;   /* 8001E8E8 */
    B29C_LW(t4, t9 + 12u);   /* 8001E8EC */
    B29C_LW(t0, t9 + 0u);   /* 8001E8F0 */
    B29C_SW(t2 + 40u, t4);   /* 8001E8F4 */
    B29C_SW(t2 + 28u, t0);   /* 8001E8F8 */
    B29C_LW(t9, sp + 292u);   /* 8001E8FC */
    t4 = 0x00FF0000u;   /* 8001E900 */
    B29C_LW(t0, t9 + 0u);   /* 8001E904 */
    at = 0xFFFFu;   /* 8001E908 */
    t4 = t4 + at;   /* 8001E90C */
    s6 = t0 & t4;   /* 8001E910 */
    t0 = 0x0C000000u;   /* 8001E914 */
    t0 = s6 | t0;   /* 8001E918 */
    s6 = t2 & t4;   /* 8001E91C */
    B29C_LW(t4, t1 + 4u);   /* 8001E920 */
    B29C_SW(t2 + 20u, lg->gte_mfc2(14));   /* 8001E924 */
    B29C_SW(t9 + 0u, s6);   /* 8001E928 */
    B29C_SW(t2 + 0u, t0);   /* 8001E92C */
    B29C_LW(t0, t1 + 8u);   /* 8001E930 */
    t9 = 0x80010000u;   /* 8001E934 */
    t9 = t9 | 0xE954u;   /* 8001E938 */
    s6 = t0 >> 27;   /* 8001E93C */
    if (add_overflows(t9, s6)) goto fail;
    t9 = t9 + s6;   /* 8001E940 */
    B29C_LW(t9, t9 + 0u);   /* 8001E944 */
    s6 = t0 & 0xFF00u;   /* 8001E948 */
    /* 8001E94C */ tgt = t9;
    t9 = t0 & 0xFFu;
    switch (tgt) {
    case 0x8001E974u: goto L_8001E974;
    case 0x8001E998u: goto L_8001E998;
    case 0x8001E9B8u: goto L_8001E9B8;
    case 0x8001E9D8u: goto L_8001E9D8;
    case 0x8001E9F8u: goto L_8001E9F8;
    case 0x8001EA58u: goto L_8001EA58;
    case 0x8001EA38u: goto L_8001EA38;
    case 0x8001EA18u: goto L_8001EA18;
    default: goto fail;
    }

L_8001E974:
    B29C_SW(t2 + 12u, t4);   /* 8001E974 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E978 */
    B29C_SW(t2 + 24u, t4);   /* 8001E97C */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E980 */
    B29C_SW(t2 + 48u, t4);   /* 8001E984 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E988 */
    B29C_SW(t2 + 36u, t4);   /* 8001E98C */
    /* 8001E990 */
    t4 = 0xFFFFu;
    goto L_8001EA94;
L_8001E998:
    B29C_SW(t2 + 48u, t4);   /* 8001E998 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E99C */
    B29C_SW(t2 + 24u, t4);   /* 8001E9A0 */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E9A4 */
    B29C_SW(t2 + 12u, t4);   /* 8001E9A8 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E9AC */
    /* 8001E9B0 */
    B29C_SW(t2 + 36u, t4);
    goto L_8001EA74;
L_8001E9B8:
    B29C_SW(t2 + 36u, t4);   /* 8001E9B8 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E9BC */
    B29C_SW(t2 + 48u, t4);   /* 8001E9C0 */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E9C4 */
    B29C_SW(t2 + 24u, t4);   /* 8001E9C8 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E9CC */
    /* 8001E9D0 */
    B29C_SW(t2 + 12u, t4);
    goto L_8001EA74;
L_8001E9D8:
    B29C_SW(t2 + 12u, t4);   /* 8001E9D8 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E9DC */
    B29C_SW(t2 + 36u, t4);   /* 8001E9E0 */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001E9E4 */
    B29C_SW(t2 + 48u, t4);   /* 8001E9E8 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001E9EC */
    /* 8001E9F0 */
    B29C_SW(t2 + 24u, t4);
    goto L_8001EA74;
L_8001E9F8:
    B29C_SW(t2 + 24u, t4);   /* 8001E9F8 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001E9FC */
    B29C_SW(t2 + 12u, t4);   /* 8001EA00 */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001EA04 */
    B29C_SW(t2 + 36u, t4);   /* 8001EA08 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001EA0C */
    /* 8001EA10 */
    B29C_SW(t2 + 48u, t4);
    goto L_8001EA74;
L_8001EA18:
    B29C_SW(t2 + 36u, t4);   /* 8001EA18 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001EA1C */
    B29C_SW(t2 + 12u, t4);   /* 8001EA20 */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001EA24 */
    B29C_SW(t2 + 24u, t4);   /* 8001EA28 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001EA2C */
    /* 8001EA30 */
    B29C_SW(t2 + 48u, t4);
    goto L_8001EA74;
L_8001EA38:
    B29C_SW(t2 + 48u, t4);   /* 8001EA38 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001EA3C */
    B29C_SW(t2 + 36u, t4);   /* 8001EA40 */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001EA44 */
    B29C_SW(t2 + 12u, t4);   /* 8001EA48 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001EA4C */
    /* 8001EA50 */
    B29C_SW(t2 + 24u, t4);
    goto L_8001EA74;
L_8001EA58:
    B29C_SW(t2 + 24u, t4);   /* 8001EA58 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001EA5C */
    B29C_SW(t2 + 48u, t4);   /* 8001EA60 */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001EA64 */
    B29C_SW(t2 + 36u, t4);   /* 8001EA68 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001EA6C */
    B29C_SW(t2 + 12u, t4);   /* 8001EA70 */
L_8001EA74:
    B29C_LW(t0, t1 + 4u);   /* 8001EA74 */
    t9 = 0xFFFF0000u;   /* 8001EA78 */
    t0 = t0 & t9;   /* 8001EA7C */
    B29C_LW(s6, t2 + 12u);   /* 8001EA80 */
    t4 = 0xFFFFu;   /* 8001EA84 */
    s6 = s6 & t4;   /* 8001EA88 */
    s6 = s6 | t0;   /* 8001EA8C */
    B29C_SW(t2 + 12u, s6);   /* 8001EA90 */
L_8001EA94:
    B29C_LW(t0, t1 + 8u);   /* 8001EA94 */
    t9 = 0x1FFF0000u;   /* 8001EA98 */
    B29C_LW(s6, t2 + 24u);   /* 8001EA9C */
    t0 = t0 & t9;   /* 8001EAA0 */
    s6 = s6 & t4;   /* 8001EAA4 */
    s6 = s6 | t0;   /* 8001EAA8 */
    B29C_SW(t2 + 24u, s6);   /* 8001EAAC */
    if (add_overflows(v0, 1u)) goto fail;
    v0 = v0 + 1u;   /* 8001EAB0 */
    if (add_overflows(t2, 52u)) goto fail;
    t2 = t2 + 52u;   /* 8001EAB4 */
L_8001EAB8:
    if (add_overflows(t3, (uint32_t)-1)) goto fail;
    t3 = t3 - 1u;   /* 8001EAB8 */
    /* 8001EABC */ if ((int32_t)t3 > 0) {
        if (add_overflows(t1, 12u)) goto fail;
        t1 = t1 + 12u;
        goto L_8001E7F8;
    }
    if (add_overflows(t1, 12u)) goto fail;
    t1 = t1 + 12u;   /* 8001EAC0 */
L_8001EAC4:
    if (add_overflows(t1, 12u)) goto fail;
    t1 = t1 + 12u;   /* 8001EAC4 */
    B29C_LW(t0, sp + 244u);   /* 8001EAC8 */
    B29C_LW(t4, sp + 268u);   /* 8001EACC */
    B29C_LW(t6, sp + 248u);   /* 8001EAD0 */
    if (add_overflows(t0, t4)) goto fail;
    t5 = t0 + t4;   /* 8001EAD4 */
    B29C_SW(sp + 244u, t5);   /* 8001EAD8 */
    B29C_LW(t4, sp + 272u);   /* 8001EADC */
    B29C_LW(t0, sp + 252u);   /* 8001EAE0 */
    if (add_overflows(t6, t4)) goto fail;
    t6 = t6 + t4;   /* 8001EAE4 */
    B29C_SW(sp + 248u, t6);   /* 8001EAE8 */
    B29C_LW(t4, sp + 276u);   /* 8001EAEC */
    /* nop */   /* 8001EAF0 */
    if (add_overflows(t0, t4)) goto fail;
    t8 = t0 + t4;   /* 8001EAF4 */
    B29C_SW(sp + 252u, t8);   /* 8001EAF8 */
    if (add_overflows(s0, 1u)) goto fail;
    s0 = s0 + 1u;   /* 8001EAFC */
    at = (int32_t)s0 < (int32_t)s1 ? 1u : 0u;   /* 8001EB00 */
    /* 8001EB04 */ if (at != 0u) {
        /* nop */
        goto L_8001E1B8;
    }
    /* nop */   /* 8001EB08 */
L_8001EB0C:
    at = 0x80070000u;   /* 8001EB0C */
    B29C_SW(at - 29952u, v0);   /* 8001EB10 */
    at = 0x80070000u;   /* 8001EB14 */
    B29C_SW(at - 29956u, t2);   /* 8001EB18 */
    goto done;

done:
    *v0p = v0;
    (void)a1; (void)at; (void)lo; (void)t9; (void)s0; (void)s6;
    return 1;
fail:
    if (started)
        gte_undo(g);
    b13_undo(g);
    return 0;
}

#undef B29C_LW
#undef B29C_SW
#undef B29C_STEP
#undef B29C_GTE_START

/* ---- Batch 30 30a: TOURNSEL.BIN TournselConfirmIconsDraw 0x80085728 (104 instructions, menu drawing). Where it is entered: by jal from the tournament select screen's draw (0x80085AF8, the one call site, in the
 * TOURNSEL overlay: a0 = x, a1 = y (both sign-extended halves in the registers), a2 = the colour pointer, set in the delay slot `addu a2,s4,zero`). Nothing of the call is read afterwards: v0 is 0 on every path (the last
 * SpriteDraw2D returns 0, and without a draw the original leaves `andi v0,s2,0xFF` = 0); the next instruction is a jal whose own delay slot sets a0, and s0 .. s4 / ra come back from the original's frame as they were.
 * What it does: it counts the players of the state record 0x80065A0C (word +4 bits 13-16, at most 15) and reads the word +0x3C of each 48 byte record 0x80065A0C + 48 i: 0 = the "ready" flag, 1 = the "second" flag,
 * 2 = the "third" flag (any other value sets none). Then, moving left from x: with the first flag the sprite [0x800884DC] + 0x1FD4 is drawn at (x, y) and x -= 34, without it x -= 16; with the third flag the
 * sprite + 0x2028 is drawn and x -= 34; with the second flag the sprite + 0x200C is drawn. Each draw is SpriteDraw2D(desc, s16 x, s16 y, colour) with the ordering table slot 1 in the frame word sp - 48 + 16 (the C writes
 * it, as the original does). The original's 48 byte frame is real memory: the register saves at sp - 24 .. sp - 1 are dead and not written, and the callees' frames below it (SpriteDraw2D 40 bytes, SpritePacketBuild saves
 * down to sp - 104) are not either; every other word the original touches must stay clear of that whole span (sp - 104 .. sp - 1) or the C DECLINES, as it does for everything the original would fault on: an unaligned sp, a frame, record, sprite
 * table word, colour word, descriptor, ordering table slot or primitive area (28 bytes, 56 when the colour mode is under 128) that is unaligned or not in RAM / the scratchpad, plus what SpriteDraw2D itself declines (an add
 * that overflows). A declined call has undone every store. No GTE, so PGXP and the widescreen cull do not matter. ---- */
#define B30A_STATE   0x80065A0Cu     /* the state record: word +4 bits 13-16 = the count, then 48 byte records, word +0x3C = the flag */
#define B30A_SHEETS  0x800884DCu     /* word: the base of the menu sprite descriptors */

/* True where the `n` bytes at `a` are aligned words of RAM / scratchpad and clear of the original's frame and callee frames [lo, lo + 104). */
static int b30a_clear(uint32_t a, uint32_t n, uint32_t lo)
{
    uint32_t k;
    for (k = 0u; k < n; k += 4u)
        if (!b28c_ram(a + k))
            return 0;
    return (a - lo) >= 104u && (lo - a) >= n;
}

/* One SpriteDraw2D call of the original with `hsp` = the frame base (sp - 48): the accesses of the callee (SpritePacketBuild) checked first, then the ordering table word 1 stored at hsp + 16. */
static int b30a_draw(const MmrGuest* lg, uint32_t hsp, uint32_t desc, uint32_t x, uint32_t y, uint32_t colour)
{
    uint32_t lo = hsp - 56u, c, v;
    if (!b30a_clear(colour, 4u, lo))
        return 0;
    c = lg->read_word(colour);
    if ((c >> 24) != 0u) {                                       /* mode 0: SpritePacketBuild returns after reading the colour word */
        uint32_t base, ptr;
        if (!b30a_clear(MMR_OT_BASE_PTR, 4u, lo) || !b30a_clear(MMR_PRIM_PTR, 4u, lo) || !b30a_clear(MMR_PRIM_COUNT, 4u, lo))
            return 0;
        base = lg->read_word(MMR_OT_BASE_PTR);
        ptr = lg->read_word(MMR_PRIM_PTR);
        if (!b30a_clear(desc + 20u, 8u, lo) || !b30a_clear(base + 4u + 164u, 4u, lo) || !b30a_clear(ptr, (c >> 24) < 128u ? 56u : 28u, lo))
            return 0;
    }
    lg->write_word(hsp + 16u, 1u);
    return mmr_sprite_draw_2d(lg, hsp, desc, x, y, colour, &v);
}

int mmr_tournsel_confirm_icons_draw(const MmrGuest* g, uint32_t sp, uint32_t x, uint32_t y, uint32_t colour, uint32_t* v0)
{
    const MmrGuest* lg;
    uint32_t hsp, lo, n, i, w, sheets, s0 = x;
    int first = 0, second = 0, third = 0;
    if ((sp & 3u) != 0u)
        return 0;
    hsp = sp - 48u;
    lo = hsp - 56u;
    for (i = 0u; i < 26u; ++i)                                   /* the frame and the callee frames: sp - 104 .. sp - 1 */
        if (!b28c_ram(lo + 4u * i))
            return 0;
    if (!b30a_clear(B30A_STATE + 4u, 4u, lo) || !b30a_clear(B30A_SHEETS, 4u, lo))
        return 0;
    n = (g->read_word(B30A_STATE + 4u) >> 13) & 0xFu;
    for (i = 0u; i < n; ++i) {
        if (!b30a_clear(B30A_STATE + 48u * i + 0x3Cu, 4u, lo))
            return 0;
        w = g->read_word(B30A_STATE + 48u * i + 0x3Cu);
        if (w == 0u)
            first = 1;
        else if (w == 1u)
            second = 1;
        else if (w == 2u)
            third = 1;
    }
    sheets = g->read_word(B30A_SHEETS);
    lg = b15_logging_guest(g);
    if (first) {
        if (!b30a_draw(lg, hsp, sheets + 0x1FD4u, sext16(s0), sext16(y), colour))
            goto fail;
        s0 -= 34u;
    } else {
        s0 -= 16u;
    }
    if (third) {
        if (!b30a_draw(lg, hsp, sheets + 0x2028u, sext16(s0), sext16(y), colour))
            goto fail;
        s0 -= 34u;
    }
    if (second && !b30a_draw(lg, hsp, sheets + 0x200Cu, sext16(s0), sext16(y), colour))
        goto fail;
    *v0 = 0u;
    return 1;
fail:
    b13_undo(g);
    return 0;
}

/* ---- Batch 30 30b: EXE SheetDrawCells 0x8001CFB4 (1099 instructions, circuit drawing). Where it is entered: by jal from SheetDrawView (0x8001CF74, the one call site: a0 = the sheet record, a1 = a2 = 0, a3 = the number of corners of the
 * polygon, 3 .. 12, left by the intersection of the view with the sheet plane in the word pairs at 0x80075074; the stack is the game's own, sp = 0x1F8001xx during the circuit draw: the scratchpad). Nothing is read after the call except v0 and v1 (SheetDrawView
 * returns them; HI / LO and the other caller-saved registers are read by no one: livecheck30b.py, hilo30b.py; the original gives back s0 .. s7, gp, fp and ra as it found them), and v0 is only written on the paths that reach the cell
 * loop (an early exit returns the v0 of the caller), so the adapter passes v0 in and out, and t9, which the first loop reads before it writes it when every corner has the lowest second word and a first word >= 0x7FFF0000, in. What it does: it copies the a3
 * word pairs (first word at +40, second at +44 of the 8 byte entries from sp + 40, 16.14 fixed point coordinates on the sheet), finds the entry with the lowest second word (then the lowest first one), walks the polygon round from it (a list of
 * entry offsets at sp + 140, the next corner of the cross product test, up to a3 entries), then scans it row by row: per row the two edges give the first and the last column (the divisions give the slope of each edge, a zero divisor
 * keeps the numerator as the original does: its mflo is skipped), and the cells of that span are drawn exactly as SheetDrawSimple draws a cell (the same 52 byte GPU packet at the output pointer [0x80068AFC], the count word 0x80068B00,
 * RTPT / NCLIP / RTPS / AVSZ4, the reject mask 0xF3008600, the ordering table slot [0x8007924C] + ((OTZ >> 3) - ((word +0x38 & 0x1E) * 8 - 128) + 1024) & 0x1FFC, the eight entry jump table on the texture word, three copies of the cell loop for the flag
 * bits 0x1 / 0x20 of the sheet's word +0x38). The original is the lift of its 1099 instructions (gen30b.py: named registers, one statement per instruction, the branch delay slots run before the jump, `add` / `addi` / `sub`
 * overflow is a decline, `mult` / `mflo` through a LO word, `div` with the R3000 zero divisor (LO = -1 / 1: dead, every `mflo` follows its own `mult`), the GTE instructions through the guest hooks in the original's order, `jr t9` a switch on the
 * eight table entries read from memory: any other value declines). The original's 300 byte frame is real memory: its arrays (sp + 40 .. sp + 8 a3 + 47, sp + 140 ..) and locals are loaded and stored as the original does, so an a3 that runs them into
 * the caller's frame, or a packet that overlaps them, behaves as the original. The eight register saves at sp .. sp + 31 are dead and are not written: a load or store that touches them DECLINES, as does everything the original would fault
 * on or trap on: an unaligned sp, an unaligned or non-RAM / non-scratchpad (0x1F800000 .. 0x1F8003FF) load or store address (an address error; a texture word whose top five bits are not a multiple of 4 reads an unaligned table entry),
 * an `add` / `addi` / `sub` that overflows, a table entry that is none of the eight, a turn count above MMR_B30B_STEPS (400000 loop heads: the original runs for ever on a huge a3 or row / column count) and more stores than the undo log holds.
 * The cell loop issues GTE instructions, so the C declines (before the first one, with the stores of the frame undone) while the PGXP engine is on and while the widescreen cull is engaged: the twelve `sxy_read_sites` of game.toml / game8.toml
 * (the mfc2 of SXY0 .. SXY2 and SXY2 of the three copies of the loop) read the X of a screen word through the runtime's helper, which this C does not do. A call whose loop does not reach a GTE instruction (a polygon without any row, the
 * packet budget already spent) is never declined for them. A declined call has undone every store and put the GTE words back (gte_mark / gte_undo). ---- */
#ifndef MMR_B30B_STEPS
#define MMR_B30B_STEPS 400000u
#endif

/* True where a load or store at `a` is an aligned word of RAM / scratchpad (b28c_ram) and does not touch the dead register saves at [sp, sp + 32). */
static int b30b_ok(uint32_t a, uint32_t sp)
{
    return b28c_ram(a) && a - sp >= 32u;
}

#define B30B_LW(dst, ea) do { uint32_t a_ = (ea); if (!b30b_ok(a_, sp)) goto fail; (dst) = lg->read_word(a_); } while (0)
#define B30B_SW(ea, v) do { uint32_t a_ = (ea); if (!b30b_ok(a_, sp) || g_b13_log_n >= MMR_B13_LOG_MAX) goto fail; lg->write_word(a_, (v)); } while (0)
#define B30B_STEP() do { if (++steps > MMR_B30B_STEPS) goto fail; } while (0)
#define B30B_GTE_START() do { if (!started) { if ((g->ws_cull && g->ws_cull()) || !gte_usable(g)) goto fail; started = 1; gte_mark(g); } } while (0)
/* div: LO = quotient (INT_MIN / -1 = INT_MIN), the zero divisor as the R3000 does it; HI is read by no one */
#define B30B_DIV(rs, rt) do { int32_t n_ = (int32_t)(rs), d_ = (int32_t)(rt); \
        lo = d_ == 0 ? (n_ < 0 ? 1u : 0xFFFFFFFFu) : (d_ == -1 ? (uint32_t)0 - (uint32_t)n_ : (uint32_t)(n_ / d_)); } while (0)

int mmr_sheet_draw_cells(const MmrGuest* g, uint32_t sp0, uint32_t a0, uint32_t a3_in, uint32_t t9_in, uint32_t* v0p, uint32_t* v1p)
{
    const MmrGuest* lg;
    uint32_t sp, lo = 0u, steps = 0u, tgt = 0u;
    uint32_t at = 0u, v0 = *v0p, v1 = 0u, a1 = 0u, a3 = a3_in;
    uint32_t t0 = 0u, t1 = 0u, t2 = 0u, t3 = 0u, t4 = 0u, t5 = 0u, t6 = 0u, t7 = 0u, t8 = 0u, t9 = t9_in;
    uint32_t s0 = 0u, s1 = 0u, s2 = 0u, s3 = 0u, s4 = 0u, s5 = 0u, s6 = 0u;
    int started = 0;
    if ((sp0 & 3u) != 0u || add_overflows(sp0, (uint32_t)-300))
        return 0;
    sp = sp0 - 300u;                                   /* the frame of the original */
    if (!b28c_ram(sp) || !b28c_ram(sp + 28u))          /* the eight register saves would fault */
        return 0;
    lg = b15_logging_guest(g);
    t0 = a3;   /* 8001CFD8 */
    at = 0x8000u;   /* 8001CFDC */
    t1 = at;   /* 8001CFE0 */
    t1 = t1 << 16;   /* 8001CFE4 */
    t6 = 32767u;   /* 8001CFE8 */
    t6 = t6 << 16;   /* 8001CFEC */
    t2 = 0u;   /* 8001CFF0 */
    if (add_overflows(sp, 40u)) goto fail;
    t5 = sp + 40u;   /* 8001CFF4 */
L_8001CFF8:
    B30B_STEP();
    at = 0x80070000u;   /* 8001CFF8 */
    at = at + t2;   /* 8001CFFC */
    B30B_LW(t3, at + 20596u);   /* 8001D000 */
    at = 0x80070000u;   /* 8001D004 */
    at = at + t2;   /* 8001D008 */
    B30B_LW(t4, at + 20600u);   /* 8001D00C */
    B30B_SW(t5 + 0u, t3);   /* 8001D010 */
    B30B_SW(t5 + 4u, t4);   /* 8001D014 */
    if (add_overflows(t5, 8u)) goto fail;
    t5 = t5 + 8u;   /* 8001D018 */
    at = (int32_t)t4 < (int32_t)t1 ? 1u : 0u;   /* 8001D01C */
    /* 8001D020 */ if (at != 0u) {
        /* nop */
        goto L_8001D048;
    }
    /* nop */   /* 8001D024 */
    /* 8001D028 */ if (t4 != t1) {
        /* nop */
        goto L_8001D03C;
    }
    /* nop */   /* 8001D02C */
    at = (int32_t)t6 < (int32_t)t3 ? 1u : 0u;   /* 8001D030 */
    /* 8001D034 */ if (at != 0u) {
        /* nop */
        goto L_8001D048;
    }
    /* nop */   /* 8001D038 */
L_8001D03C:
    t9 = t2;   /* 8001D03C */
    t6 = t3;   /* 8001D040 */
    t1 = t4;   /* 8001D044 */
L_8001D048:
    if (add_overflows(t0, (uint32_t)-1)) goto fail;
    t0 = t0 - 1u;   /* 8001D048 */
    /* 8001D04C */ if ((int32_t)t0 > 0) {
        if (add_overflows(t2, 8u)) goto fail;
        t2 = t2 + 8u;
        goto L_8001CFF8;
    }
    if (add_overflows(t2, 8u)) goto fail;
    t2 = t2 + 8u;   /* 8001D050 */
    a3 = a3 << 3;   /* 8001D054 */
    if (add_overflows(sp, 140u)) goto fail;
    s0 = sp + 140u;   /* 8001D058 */
    s4 = t9;   /* 8001D05C */
    B30B_SW(s0 + 0u, t9);   /* 8001D060 */
    if (add_overflows(s0, 8u)) goto fail;
    s0 = s0 + 8u;   /* 8001D064 */
    t0 = 0u;   /* 8001D068 */
L_8001D06C:
    B30B_STEP();
    if (add_overflows(t9, 8u)) goto fail;
    t8 = t9 + 8u;   /* 8001D06C */
    at = (int32_t)t8 < (int32_t)a3 ? 1u : 0u;   /* 8001D070 */
    /* 8001D074 */ if (at != 0u) {
        /* nop */
        goto L_8001D080;
    }
    /* nop */   /* 8001D078 */
    t8 = 0u;   /* 8001D07C */
L_8001D080:
    if (add_overflows(t8, 8u)) goto fail;
    t7 = t8 + 8u;   /* 8001D080 */
    at = (int32_t)t7 < (int32_t)a3 ? 1u : 0u;   /* 8001D084 */
    /* 8001D088 */ if (at != 0u) {
        /* nop */
        goto L_8001D094;
    }
    /* nop */   /* 8001D08C */
    t7 = 0u;   /* 8001D090 */
L_8001D094:
    B30B_STEP();
    /* 8001D094 */ if (t7 == t9) {
        if (add_overflows(sp, t9)) goto fail;
        s1 = sp + t9;
        goto L_8001D128;
    }
    if (add_overflows(sp, t9)) goto fail;
    s1 = sp + t9;   /* 8001D098 */
    if (add_overflows(sp, t8)) goto fail;
    s2 = sp + t8;   /* 8001D09C */
    if (add_overflows(sp, t7)) goto fail;
    s3 = sp + t7;   /* 8001D0A0 */
    B30B_LW(t1, s1 + 40u);   /* 8001D0A4 */
    B30B_LW(t2, s2 + 40u);   /* 8001D0A8 */
    /* nop */   /* 8001D0AC */
    if (sub_overflows(t2, t1)) goto fail;
    t3 = t2 - t1;   /* 8001D0B0 */
    B30B_LW(t5, s3 + 40u);   /* 8001D0B4 */
    /* nop */   /* 8001D0B8 */
    if (sub_overflows(t5, t1)) goto fail;
    t5 = t5 - t1;   /* 8001D0BC */
    B30B_LW(t1, s1 + 44u);   /* 8001D0C0 */
    B30B_LW(t2, s2 + 44u);   /* 8001D0C4 */
    /* nop */   /* 8001D0C8 */
    if (sub_overflows(t2, t1)) goto fail;
    t4 = t2 - t1;   /* 8001D0CC */
    B30B_LW(t6, s3 + 44u);   /* 8001D0D0 */
    /* nop */   /* 8001D0D4 */
    if (sub_overflows(t6, t1)) goto fail;
    t6 = t6 - t1;   /* 8001D0D8 */
    t3 = (uint32_t)((int32_t)t3 >> 14);   /* 8001D0DC */
    t6 = (uint32_t)((int32_t)t6 >> 14);   /* 8001D0E0 */
    lo = (uint32_t)((int64_t)(int32_t)t3 * (int64_t)(int32_t)t6);   /* 8001D0E4 */
    t3 = lo;   /* 8001D0E8 */
    t4 = (uint32_t)((int32_t)t4 >> 14);   /* 8001D0EC */
    t5 = (uint32_t)((int32_t)t5 >> 14);   /* 8001D0F0 */
    lo = (uint32_t)((int64_t)(int32_t)t4 * (int64_t)(int32_t)t5);   /* 8001D0F4 */
    t4 = lo;   /* 8001D0F8 */
    at = (int32_t)t3 < (int32_t)t4 ? 1u : 0u;   /* 8001D0FC */
    /* 8001D100 */ if (at != 0u) {
        /* nop */
        goto L_8001D10C;
    }
    /* nop */   /* 8001D104 */
    t8 = t7;   /* 8001D108 */
L_8001D10C:
    if (add_overflows(t7, 8u)) goto fail;
    t7 = t7 + 8u;   /* 8001D10C */
    at = (int32_t)t7 < (int32_t)a3 ? 1u : 0u;   /* 8001D110 */
    /* 8001D114 */ if (at != 0u) {
        /* nop */
        goto L_8001D120;
    }
    /* nop */   /* 8001D118 */
    t7 = 0u;   /* 8001D11C */
L_8001D120:
    /* 8001D120 */
    /* nop */
    goto L_8001D094;
L_8001D128:
    t9 = t8;   /* 8001D128 */
    B30B_SW(s0 + 0u, t8);   /* 8001D12C */
    if (add_overflows(s0, 8u)) goto fail;
    s0 = s0 + 8u;   /* 8001D130 */
    if (add_overflows(t0, 8u)) goto fail;
    t0 = t0 + 8u;   /* 8001D134 */
    at = (int32_t)a3 < (int32_t)t0 ? 1u : 0u;   /* 8001D138 */
    /* 8001D13C */ if (at != 0u) {
        /* nop */
        goto L_8001D14C;
    }
    /* nop */   /* 8001D140 */
    /* 8001D144 */ if (t9 != s4) {
        /* nop */
        goto L_8001D06C;
    }
    /* nop */   /* 8001D148 */
L_8001D14C:
    t9 = 0x2000u;   /* 8001D14C */
    if (add_overflows(s0, (uint32_t)-8)) goto fail;
    s0 = s0 - 8u;   /* 8001D150 */
    B30B_LW(t2, s0 + 0u);   /* 8001D154 */
    /* nop */   /* 8001D158 */
    if (add_overflows(sp, t2)) goto fail;
    t1 = sp + t2;   /* 8001D15C */
    B30B_LW(t1, t1 + 44u);   /* 8001D160 */
    if (add_overflows(s0, (uint32_t)-8)) goto fail;
    s0 = s0 - 8u;   /* 8001D164 */
    s1 = sp;   /* 8001D168 */
    t3 = 0u;   /* 8001D16C */
L_8001D170:
    B30B_STEP();
    t4 = t1;   /* 8001D170 */
    B30B_SW(s1 + 136u, t2);   /* 8001D174 */
    if (add_overflows(s1, 8u)) goto fail;
    s1 = s1 + 8u;   /* 8001D178 */
    B30B_LW(t2, s0 + 0u);   /* 8001D17C */
    if (add_overflows(s0, (uint32_t)-8)) goto fail;
    s0 = s0 - 8u;   /* 8001D180 */
    if (add_overflows(sp, t2)) goto fail;
    t0 = sp + t2;   /* 8001D184 */
    B30B_LW(t0, t0 + 44u);   /* 8001D188 */
    if (add_overflows(t3, 8u)) goto fail;
    t3 = t3 + 8u;   /* 8001D18C */
    at = (int32_t)t0 < (int32_t)t1 ? 1u : 0u;   /* 8001D190 */
    /* 8001D194 */ if (at != 0u) {
        t1 = t0;
        goto L_8001D170;
    }
    t1 = t0;   /* 8001D198 */
    at = (int32_t)t3 < 16 ? 1u : 0u;   /* 8001D19C */
    /* 8001D1A0 */ if (at == 0u) {
        /* nop */
        goto L_8001D1AC;
    }
    /* nop */   /* 8001D1A4 */
    t3 = 0x10u;   /* 8001D1A8 */
L_8001D1AC:
    B30B_SW(sp + 32u, t3);   /* 8001D1AC */
    t4 = (uint32_t)((int32_t)t4 >> 14);   /* 8001D1B0 */
    B30B_SW(sp + 232u, t4);   /* 8001D1B4 */
    v1 = 0u;   /* 8001D1B8 */
    if (add_overflows(sp, 140u)) goto fail;
    s1 = sp + 140u;   /* 8001D1BC */
    B30B_LW(t1, s1 + 0u);   /* 8001D1C0 */
    t3 = a3;   /* 8001D1C4 */
    if (add_overflows(t1, sp)) goto fail;
    t1 = t1 + sp;   /* 8001D1C8 */
    B30B_LW(t1, t1 + 44u);   /* 8001D1CC */
L_8001D1D0:
    B30B_STEP();
    B30B_LW(t0, s1 + 8u);   /* 8001D1D0 */
    /* nop */   /* 8001D1D4 */
    if (add_overflows(t0, sp)) goto fail;
    t0 = t0 + sp;   /* 8001D1D8 */
    B30B_LW(t0, t0 + 44u);   /* 8001D1DC */
    if (add_overflows(t3, (uint32_t)-8)) goto fail;
    t3 = t3 - 8u;   /* 8001D1E0 */
    /* 8001D1E4 */ if (t0 != t1) {
        t1 = t0;
        goto L_8001D1FC;
    }
    t1 = t0;   /* 8001D1E8 */
    if (add_overflows(v1, 8u)) goto fail;
    v1 = v1 + 8u;   /* 8001D1EC */
    /* 8001D1F0 */ if ((int32_t)t3 > 0) {
        if (add_overflows(s1, 8u)) goto fail;
        s1 = s1 + 8u;
        goto L_8001D1D0;
    }
    if (add_overflows(s1, 8u)) goto fail;
    s1 = s1 + 8u;   /* 8001D1F4 */
    /* 8001D1F8 */
    t2 = v1;
    goto L_8001E0B8;
L_8001D1FC:
    t2 = v1;   /* 8001D1FC */
    B30B_LW(t1, s1 + 0u);   /* 8001D200 */
    /* nop */   /* 8001D204 */
    if (add_overflows(t1, sp)) goto fail;
    t1 = t1 + sp;   /* 8001D208 */
    B30B_LW(t1, t1 + 44u);   /* 8001D20C */
L_8001D210:
    B30B_STEP();
    if (add_overflows(s1, 8u)) goto fail;
    s1 = s1 + 8u;   /* 8001D210 */
    B30B_LW(t0, s1 + 0u);   /* 8001D214 */
    /* nop */   /* 8001D218 */
    if (add_overflows(t0, sp)) goto fail;
    t0 = t0 + sp;   /* 8001D21C */
    B30B_LW(t0, t0 + 44u);   /* 8001D220 */
    if (add_overflows(t2, 8u)) goto fail;
    t2 = t2 + 8u;   /* 8001D224 */
    at = (int32_t)t0 < (int32_t)t1 ? 1u : 0u;   /* 8001D228 */
    /* 8001D22C */ if (at != 0u) {
        t1 = t0;
        goto L_8001D210;
    }
    t1 = t0;   /* 8001D230 */
    B30B_SW(sp + 36u, t2);   /* 8001D234 */
    /* 8001D238 */ if ((int32_t)t3 <= 0) {
        /* nop */
        goto L_8001E0B8;
    }
    /* nop */   /* 8001D23C */
    B30B_LW(t0, a0 + 104u);   /* 8001D240 */
    t1 = 0xCu;   /* 8001D244 */
    lo = (uint32_t)((int64_t)(int32_t)t0 * (int64_t)(int32_t)t1);   /* 8001D248 */
    B30B_LW(t0, a0 + 44u);   /* 8001D24C */
    B30B_LW(t1, a0 + 48u);   /* 8001D250 */
    B30B_LW(t2, a0 + 52u);   /* 8001D254 */
    B30B_LW(t0, a0 + 92u);   /* 8001D258 */
    B30B_LW(t1, a0 + 96u);   /* 8001D25C */
    B30B_LW(t2, a0 + 100u);   /* 8001D260 */
    B30B_SW(sp + 256u, t0);   /* 8001D264 */
    B30B_SW(sp + 260u, t1);   /* 8001D268 */
    B30B_SW(sp + 264u, t2);   /* 8001D26C */
    B30B_LW(t0, a0 + 108u);   /* 8001D270 */
    B30B_LW(t1, a0 + 112u);   /* 8001D274 */
    B30B_LW(t2, a0 + 116u);   /* 8001D278 */
    B30B_SW(sp + 268u, t0);   /* 8001D27C */
    B30B_SW(sp + 272u, t1);   /* 8001D280 */
    B30B_SW(sp + 276u, t2);   /* 8001D284 */
    t2 = 0x80080000u;   /* 8001D288 */
    B30B_LW(t2, t2 - 28084u);   /* 8001D28C */
    B30B_LW(t1, a0 + 56u);   /* 8001D290 */
    a1 = lo;   /* 8001D294 */
    B30B_SW(sp + 288u, t2);   /* 8001D298 */
    t1 = t1 & 0x1Eu;   /* 8001D29C */
    t1 = t1 << 3;   /* 8001D2A0 */
    if (add_overflows(t1, (uint32_t)-128)) goto fail;
    t1 = t1 - 128u;   /* 8001D2A4 */
    t1 = t1 & 0x1FFCu;   /* 8001D2A8 */
    t0 = 8060u;   /* 8001D2AC */
    if (sub_overflows(t0, t1)) goto fail;
    t0 = t0 - t1;   /* 8001D2B0 */
    t0 = t0 & 0x1FFCu;   /* 8001D2B4 */
    if (add_overflows(t0, t2)) goto fail;
    t0 = t0 + t2;   /* 8001D2B8 */
    B30B_SW(sp + 296u, t1);   /* 8001D2BC */
    B30B_SW(sp + 292u, t0);   /* 8001D2C0 */
    B30B_LW(t0, sp + 136u);   /* 8001D2C4 */
    v0 = 0x8u;   /* 8001D2C8 */
    if (add_overflows(sp, t0)) goto fail;
    t0 = sp + t0;   /* 8001D2CC */
    B30B_LW(s2, t0 + 40u);   /* 8001D2D0 */
    if (add_overflows(v1, sp)) goto fail;
    t0 = v1 + sp;   /* 8001D2D4 */
    B30B_LW(t0, t0 + 140u);   /* 8001D2D8 */
    /* nop */   /* 8001D2DC */
    if (add_overflows(sp, t0)) goto fail;
    t0 = sp + t0;   /* 8001D2E0 */
    B30B_LW(s3, t0 + 40u);   /* 8001D2E4 */
    B30B_LW(s0, t0 + 44u);   /* 8001D2E8 */
    /* nop */   /* 8001D2EC */
    s0 = (uint32_t)((int32_t)s0 >> 14);   /* 8001D2F0 */
    B30B_LW(t0, sp + 144u);   /* 8001D2F4 */
    /* nop */   /* 8001D2F8 */
    if (add_overflows(sp, t0)) goto fail;
    t0 = sp + t0;   /* 8001D2FC */
    B30B_LW(s4, t0 + 44u);   /* 8001D300 */
    /* nop */   /* 8001D304 */
    s4 = (uint32_t)((int32_t)s4 >> 14);   /* 8001D308 */
    B30B_LW(t1, sp + 136u);   /* 8001D30C */
    /* nop */   /* 8001D310 */
    if (add_overflows(sp, t1)) goto fail;
    t2 = sp + t1;   /* 8001D314 */
    B30B_LW(t1, t2 + 44u);   /* 8001D318 */
    /* nop */   /* 8001D31C */
    t1 = (uint32_t)((int32_t)t1 >> 14);   /* 8001D320 */
    if (sub_overflows(t1, s4)) goto fail;
    t1 = t1 - s4;   /* 8001D324 */
    B30B_LW(s4, t0 + 40u);   /* 8001D328 */
    B30B_LW(t2, t2 + 40u);   /* 8001D32C */
    /* nop */   /* 8001D330 */
    if (sub_overflows(s4, t2)) goto fail;
    s4 = s4 - t2;   /* 8001D334 */
    B30B_DIV(s4, t1);   /* 8001D338 */
    /* 8001D33C */ if (t1 == 0u) {
        /* nop */
        goto L_8001D348;
    }
    /* nop */   /* 8001D340 */
    s4 = lo;   /* 8001D344 */
L_8001D348:
    if (add_overflows(v1, sp)) goto fail;
    t0 = v1 + sp;   /* 8001D348 */
    B30B_LW(t0, t0 + 148u);   /* 8001D34C */
    /* nop */   /* 8001D350 */
    if (add_overflows(sp, t0)) goto fail;
    t0 = sp + t0;   /* 8001D354 */
    B30B_LW(s5, t0 + 44u);   /* 8001D358 */
    /* nop */   /* 8001D35C */
    s5 = (uint32_t)((int32_t)s5 >> 14);   /* 8001D360 */
    if (add_overflows(v1, sp)) goto fail;
    t1 = v1 + sp;   /* 8001D364 */
    B30B_LW(t1, t1 + 140u);   /* 8001D368 */
    /* nop */   /* 8001D36C */
    if (add_overflows(sp, t1)) goto fail;
    t2 = sp + t1;   /* 8001D370 */
    B30B_LW(t1, t2 + 44u);   /* 8001D374 */
    /* nop */   /* 8001D378 */
    t1 = (uint32_t)((int32_t)t1 >> 14);   /* 8001D37C */
    if (sub_overflows(t1, s5)) goto fail;
    t1 = t1 - s5;   /* 8001D380 */
    B30B_LW(s5, t0 + 40u);   /* 8001D384 */
    B30B_LW(t2, t2 + 40u);   /* 8001D388 */
    /* nop */   /* 8001D38C */
    if (sub_overflows(s5, t2)) goto fail;
    s5 = s5 - t2;   /* 8001D390 */
    B30B_DIV(s5, t1);   /* 8001D394 */
    /* 8001D398 */ if (t1 == 0u) {
        /* nop */
        goto L_8001D3A4;
    }
    /* nop */   /* 8001D39C */
    s5 = lo;   /* 8001D3A0 */
L_8001D3A4:
    if (add_overflows(v1, 8u)) goto fail;
    v1 = v1 + 8u;   /* 8001D3A4 */
L_8001D3A8:
    B30B_STEP();
    B30B_LW(t0, sp + 232u);   /* 8001D3A8 */
    if (add_overflows(sp, v1)) goto fail;
    t1 = sp + v1;   /* 8001D3AC */
    at = (int32_t)t0 < (int32_t)s0 ? 1u : 0u;   /* 8001D3B0 */
    /* 8001D3B4 */ if (at == 0u) {
        if (add_overflows(sp, v0)) goto fail;
        t0 = sp + v0;
        goto L_8001E0B8;
    }
    if (add_overflows(sp, v0)) goto fail;
    t0 = sp + v0;   /* 8001D3B8 */
    B30B_LW(t0, t0 + 136u);   /* 8001D3BC */
    B30B_LW(t1, t1 + 140u);   /* 8001D3C0 */
    if (add_overflows(sp, t0)) goto fail;
    t0 = sp + t0;   /* 8001D3C4 */
    B30B_LW(t0, t0 + 44u);   /* 8001D3C8 */
    if (add_overflows(sp, t1)) goto fail;
    t1 = sp + t1;   /* 8001D3CC */
    B30B_LW(t1, t1 + 44u);   /* 8001D3D0 */
    /* nop */   /* 8001D3D4 */
    at = (int32_t)t1 < (int32_t)t0 ? 1u : 0u;   /* 8001D3D8 */
    /* 8001D3DC */ if (at == 0u) {
        /* nop */
        goto L_8001D3F0;
    }
    /* nop */   /* 8001D3E0 */
    s1 = (uint32_t)((int32_t)t0 >> 14);   /* 8001D3E4 */
    /* 8001D3E8 */
    t5 = 0x1u;
    goto L_8001D408;
L_8001D3F0:
    at = (int32_t)t0 < (int32_t)t1 ? 1u : 0u;   /* 8001D3F0 */
    /* 8001D3F4 */ if (at == 0u) {
        s1 = (uint32_t)((int32_t)t1 >> 14);
        goto L_8001D404;
    }
    s1 = (uint32_t)((int32_t)t1 >> 14);   /* 8001D3F8 */
    /* 8001D3FC */
    t5 = 0x2u;
    goto L_8001D408;
L_8001D404:
    t5 = 0x3u;   /* 8001D404 */
L_8001D408:
    B30B_LW(t2, a0 + 120u);   /* 8001D408 */
    /* 8001D40C */ if ((int32_t)s1 >= 0) {
        if (add_overflows(t2, (uint32_t)-1)) goto fail;
        t2 = t2 - 1u;
        goto L_8001D418;
    }
    if (add_overflows(t2, (uint32_t)-1)) goto fail;
    t2 = t2 - 1u;   /* 8001D410 */
    s1 = 0u;   /* 8001D414 */
L_8001D418:
    /* nop */   /* 8001D418 */
    at = (int32_t)s0 < (int32_t)t2 ? 1u : 0u;   /* 8001D41C */
    /* 8001D420 */ if (at != 0u) {
        /* nop */
        goto L_8001D468;
    }
    /* nop */   /* 8001D424 */
    at = (int32_t)s1 < (int32_t)t2 ? 1u : 0u;   /* 8001D428 */
    /* 8001D42C */ if (at != 0u) {
        /* nop */
        goto L_8001D440;
    }
    /* nop */   /* 8001D430 */
    if (sub_overflows(s0, s1)) goto fail;
    t1 = s0 - s1;   /* 8001D434 */
    /* 8001D438 */
    s0 = s1 | s1;
    goto L_8001D44C;
L_8001D440:
    if (add_overflows(t2, (uint32_t)-1)) goto fail;
    t2 = t2 - 1u;   /* 8001D440 */
    if (sub_overflows(s0, t2)) goto fail;
    t1 = s0 - t2;   /* 8001D444 */
    s0 = t2 | t2;   /* 8001D448 */
L_8001D44C:
    lo = (uint32_t)((int64_t)(int32_t)t1 * (int64_t)(int32_t)s4);   /* 8001D44C */
    t2 = lo;   /* 8001D450 */
    if (add_overflows(s2, t2)) goto fail;
    s2 = s2 + t2;   /* 8001D454 */
    /* nop */   /* 8001D458 */
    lo = (uint32_t)((int64_t)(int32_t)t1 * (int64_t)(int32_t)s5);   /* 8001D45C */
    t2 = lo;   /* 8001D460 */
    if (add_overflows(s3, t2)) goto fail;
    s3 = s3 + t2;   /* 8001D464 */
L_8001D468:
    t0 = t5;   /* 8001D468 */
    B30B_SW(sp + 284u, t5);   /* 8001D46C */
    B30B_SW(sp + 280u, v0);   /* 8001D470 */
    v0 = 0x80070000u;   /* 8001D474 */
    B30B_LW(v0, v0 - 29952u);   /* 8001D478 */
    at = (int32_t)s1 < (int32_t)s0 ? 1u : 0u;   /* 8001D47C */
    /* 8001D480 */ if (at == 0u) {
        B30B_LW(t2, sp + 268u);
        goto L_8001DF80;
    }
    B30B_LW(t2, sp + 268u);   /* 8001D484 */
    B30B_LW(t1, a0 + 44u);   /* 8001D488 */
    lo = (uint32_t)((int64_t)(int32_t)s0 * (int64_t)(int32_t)t2);   /* 8001D48C */
    t2 = lo;   /* 8001D490 */
    if (add_overflows(t1, t2)) goto fail;
    t2 = t1 + t2;   /* 8001D494 */
    B30B_SW(sp + 244u, t2);   /* 8001D498 */
    B30B_LW(t2, sp + 272u);   /* 8001D49C */
    B30B_LW(t1, a0 + 48u);   /* 8001D4A0 */
    lo = (uint32_t)((int64_t)(int32_t)s0 * (int64_t)(int32_t)t2);   /* 8001D4A4 */
    t2 = lo;   /* 8001D4A8 */
    if (add_overflows(t1, t2)) goto fail;
    t2 = t1 + t2;   /* 8001D4AC */
    B30B_SW(sp + 248u, t2);   /* 8001D4B0 */
    B30B_LW(t2, sp + 276u);   /* 8001D4B4 */
    B30B_LW(t1, a0 + 52u);   /* 8001D4B8 */
    lo = (uint32_t)((int64_t)(int32_t)s0 * (int64_t)(int32_t)t2);   /* 8001D4BC */
    t2 = lo;   /* 8001D4C0 */
    if (add_overflows(t1, t2)) goto fail;
    t2 = t1 + t2;   /* 8001D4C4 */
    B30B_SW(sp + 252u, t2);   /* 8001D4C8 */
    t1 = t0 & 0x1u;   /* 8001D4CC */
    /* 8001D4D0 */ if (t1 == 0u) {
        /* nop */
        goto L_8001D4E8;
    }
    /* nop */   /* 8001D4D4 */
    if (sub_overflows(s2, t9)) goto fail;
    t2 = s2 - t9;   /* 8001D4D8 */
    t2 = (uint32_t)((int32_t)t2 >> 14);   /* 8001D4DC */
    /* 8001D4E0 */
    t0 = t0 & 0xFFFEu;
    goto L_8001D504;
L_8001D4E8:
    /* 8001D4E8 */ if ((int32_t)s4 >= 0) {
        /* nop */
        goto L_8001D4F8;
    }
    /* nop */   /* 8001D4EC */
    /* 8001D4F0 */
    if (add_overflows(s2, s4)) goto fail;
    t2 = s2 + s4;
    goto L_8001D4FC;
L_8001D4F8:
    if (sub_overflows(s2, s4)) goto fail;
    t2 = s2 - s4;   /* 8001D4F8 */
L_8001D4FC:
    if (sub_overflows(t2, t9)) goto fail;
    t2 = t2 - t9;   /* 8001D4FC */
    t2 = (uint32_t)((int32_t)t2 >> 14);   /* 8001D500 */
L_8001D504:
    /* 8001D504 */ if ((int32_t)t2 >= 0) {
        /* nop */
        goto L_8001D510;
    }
    /* nop */   /* 8001D508 */
    t2 = 0u;   /* 8001D50C */
L_8001D510:
    t1 = t0 & 0x2u;   /* 8001D510 */
    /* 8001D514 */ if (t1 == 0u) {
        /* nop */
        goto L_8001D52C;
    }
    /* nop */   /* 8001D518 */
    if (add_overflows(s3, t9)) goto fail;
    t3 = s3 + t9;   /* 8001D51C */
    t3 = (uint32_t)((int32_t)t3 >> 14);   /* 8001D520 */
    /* 8001D524 */
    t0 = t0 & 0xFFFDu;
    goto L_8001D548;
L_8001D52C:
    /* 8001D52C */ if ((int32_t)s5 <= 0) {
        /* nop */
        goto L_8001D53C;
    }
    /* nop */   /* 8001D530 */
    /* 8001D534 */
    if (add_overflows(s3, s5)) goto fail;
    t3 = s3 + s5;
    goto L_8001D540;
L_8001D53C:
    if (sub_overflows(s3, s5)) goto fail;
    t3 = s3 - s5;   /* 8001D53C */
L_8001D540:
    if (add_overflows(t3, t9)) goto fail;
    t3 = t3 + t9;   /* 8001D540 */
    t3 = (uint32_t)((int32_t)t3 >> 14);   /* 8001D544 */
L_8001D548:
    B30B_LW(t8, a0 + 104u);   /* 8001D548 */
    /* nop */   /* 8001D54C */
    if (add_overflows(t8, (uint32_t)-1)) goto fail;
    t8 = t8 - 1u;   /* 8001D550 */
    at = (int32_t)t3 < (int32_t)t8 ? 1u : 0u;   /* 8001D554 */
    /* 8001D558 */ if (at != 0u) {
        /* nop */
        goto L_8001D564;
    }
    /* nop */   /* 8001D55C */
    if (add_overflows(t8, (uint32_t)-1)) goto fail;
    t3 = t8 - 1u;   /* 8001D560 */
L_8001D564:
    /* 8001D564 */
    /* nop */
    goto L_8001D5C0;
L_8001D56C:
    B30B_STEP();
    /* 8001D56C */ if ((int32_t)s4 >= 0) {
        if (sub_overflows(s4, t9)) goto fail;
        t2 = s4 - t9;
        goto L_8001D57C;
    }
    if (sub_overflows(s4, t9)) goto fail;
    t2 = s4 - t9;   /* 8001D570 */
    /* 8001D574 */
    if (add_overflows(s2, t2)) goto fail;
    t2 = s2 + t2;
    goto L_8001D580;
L_8001D57C:
    if (sub_overflows(s2, t2)) goto fail;
    t2 = s2 - t2;   /* 8001D57C */
L_8001D580:
    /* 8001D580 */ if ((int32_t)t2 >= 0) {
        t2 = (uint32_t)((int32_t)t2 >> 14);
        goto L_8001D58C;
    }
    t2 = (uint32_t)((int32_t)t2 >> 14);   /* 8001D584 */
    t2 = 0u;   /* 8001D588 */
L_8001D58C:
    /* 8001D58C */ if ((int32_t)s5 <= 0) {
        if (add_overflows(s5, t9)) goto fail;
        t3 = s5 + t9;
        goto L_8001D59C;
    }
    if (add_overflows(s5, t9)) goto fail;
    t3 = s5 + t9;   /* 8001D590 */
    /* 8001D594 */
    if (add_overflows(s3, t3)) goto fail;
    t3 = s3 + t3;
    goto L_8001D5A0;
L_8001D59C:
    if (sub_overflows(s3, t3)) goto fail;
    t3 = s3 - t3;   /* 8001D59C */
L_8001D5A0:
    t3 = (uint32_t)((int32_t)t3 >> 14);   /* 8001D5A0 */
    B30B_LW(t8, a0 + 104u);   /* 8001D5A4 */
    /* nop */   /* 8001D5A8 */
    if (add_overflows(t8, (uint32_t)-1)) goto fail;
    t8 = t8 - 1u;   /* 8001D5AC */
    at = (int32_t)t3 < (int32_t)t8 ? 1u : 0u;   /* 8001D5B0 */
    /* 8001D5B4 */ if (at != 0u) {
        /* nop */
        goto L_8001D5C0;
    }
    /* nop */   /* 8001D5B8 */
    if (add_overflows(t8, (uint32_t)-1)) goto fail;
    t3 = t8 - 1u;   /* 8001D5BC */
L_8001D5C0:
    if (sub_overflows(t3, t2)) goto fail;
    t3 = t3 - t2;   /* 8001D5C0 */
    if (add_overflows(t3, 1u)) goto fail;
    t3 = t3 + 1u;   /* 8001D5C4 */
    B30B_LW(t0, sp + 256u);   /* 8001D5C8 */
    B30B_LW(t4, sp + 244u);   /* 8001D5CC */
    lo = (uint32_t)((int64_t)(int32_t)t2 * (int64_t)(int32_t)t0);   /* 8001D5D0 */
    t0 = lo;   /* 8001D5D4 */
    if (add_overflows(t4, t0)) goto fail;
    t5 = t4 + t0;   /* 8001D5D8 */
    B30B_LW(t0, sp + 260u);   /* 8001D5DC */
    B30B_LW(t4, sp + 248u);   /* 8001D5E0 */
    lo = (uint32_t)((int64_t)(int32_t)t2 * (int64_t)(int32_t)t0);   /* 8001D5E4 */
    t0 = lo;   /* 8001D5E8 */
    if (add_overflows(t4, t0)) goto fail;
    t6 = t4 + t0;   /* 8001D5EC */
    B30B_LW(t0, sp + 264u);   /* 8001D5F0 */
    B30B_LW(t4, sp + 252u);   /* 8001D5F4 */
    lo = (uint32_t)((int64_t)(int32_t)t2 * (int64_t)(int32_t)t0);   /* 8001D5F8 */
    t0 = lo;   /* 8001D5FC */
    if (add_overflows(t4, t0)) goto fail;
    t8 = t4 + t0;   /* 8001D600 */
    t2 = t2 << 2;   /* 8001D604 */
    lo = (uint32_t)((int64_t)(int32_t)a1 * (int64_t)(int32_t)s0);   /* 8001D608 */
    t0 = t2 << 1;   /* 8001D60C */
    if (add_overflows(t0, t2)) goto fail;
    t0 = t0 + t2;   /* 8001D610 */
    if (add_overflows(t0, a0)) goto fail;
    t0 = t0 + a0;   /* 8001D614 */
    if (add_overflows(t0, 128u)) goto fail;
    t0 = t0 + 128u;   /* 8001D618 */
    t2 = 0x80070000u;   /* 8001D61C */
    B30B_LW(t2, t2 - 29956u);   /* 8001D620 */
    t1 = lo;   /* 8001D624 */
    if (add_overflows(t1, t0)) goto fail;
    t1 = t1 + t0;   /* 8001D628 */
    /* 8001D62C */ if ((int32_t)t3 <= 0) {
        B30B_LW(t0, a0 + 56u);
        goto L_8001DF24;
    }
    B30B_LW(t0, a0 + 56u);   /* 8001D630 */
    /* nop */   /* 8001D634 */
    t4 = t0 & 0x1u;   /* 8001D638 */
    /* 8001D63C */ if (t4 != 0u) {
        t4 = t0 & 0x20u;
        goto L_8001DC58;
    }
    t4 = t0 & 0x20u;   /* 8001D640 */
    /* 8001D644 */ if (t4 != 0u) {
        t0 = t6 << 16;
        goto L_8001D958;
    }
L_8001D648:
    B30B_STEP();
    t0 = t6 << 16;   /* 8001D648 */
    t4 = t5 & 0xFFFFu;   /* 8001D64C */
    t0 = t0 | t4;   /* 8001D650 */
    B30B_GTE_START();
    lg->gte_mtc2(0, t0);   /* 8001D654 */
    lg->gte_mtc2(1, t8);   /* 8001D658 */
    B30B_LW(t0, sp + 268u);   /* 8001D65C */
    B30B_LW(t4, sp + 272u);   /* 8001D660 */
    if (add_overflows(t5, t0)) goto fail;
    t5 = t5 + t0;   /* 8001D664 */
    t0 = t5 & 0xFFFFu;   /* 8001D668 */
    if (add_overflows(t6, t4)) goto fail;
    t6 = t6 + t4;   /* 8001D66C */
    t4 = t6 << 16;   /* 8001D670 */
    t0 = t0 | t4;   /* 8001D674 */
    B30B_LW(t4, sp + 276u);   /* 8001D678 */
    lg->gte_mtc2(2, t0);   /* 8001D67C */
    if (add_overflows(t8, t4)) goto fail;
    t8 = t8 + t4;   /* 8001D680 */
    lg->gte_mtc2(3, t8);   /* 8001D684 */
    B30B_LW(t0, sp + 256u);   /* 8001D688 */
    B30B_LW(t4, sp + 260u);   /* 8001D68C */
    if (add_overflows(t5, t0)) goto fail;
    t5 = t5 + t0;   /* 8001D690 */
    t0 = t5 & 0xFFFFu;   /* 8001D694 */
    if (add_overflows(t6, t4)) goto fail;
    t6 = t6 + t4;   /* 8001D698 */
    t4 = t6 << 16;   /* 8001D69C */
    t0 = t0 | t4;   /* 8001D6A0 */
    B30B_LW(t4, sp + 264u);   /* 8001D6A4 */
    lg->gte_mtc2(4, t0);   /* 8001D6A8 */
    if (add_overflows(t8, t4)) goto fail;
    t8 = t8 + t4;   /* 8001D6AC */
    lg->gte_mtc2(5, t8);   /* 8001D6B0 */
    B30B_LW(t0, sp + 268u);   /* 8001D6B4 */
    B30B_LW(t4, sp + 272u);   /* 8001D6B8 */
    lg->gte_cop2(0x0280030u);   /* 8001D6BC */
    if (sub_overflows(t5, t0)) goto fail;
    t5 = t5 - t0;   /* 8001D6C0 */
    t0 = t5 & 0xFFFFu;   /* 8001D6C4 */
    if (sub_overflows(t6, t4)) goto fail;
    t6 = t6 - t4;   /* 8001D6C8 */
    t4 = t6 << 16;   /* 8001D6CC */
    t0 = t0 | t4;   /* 8001D6D0 */
    B30B_LW(t4, sp + 276u);   /* 8001D6D4 */
    B30B_LW(s6, t1 + 12u);   /* 8001D6D8 */
    lg->gte_cop2(0x1400006u);   /* 8001D6DC */
    lg->gte_mtc2(0, t0);   /* 8001D6E0 */
    if (sub_overflows(t8, t4)) goto fail;
    t8 = t8 - t4;   /* 8001D6E4 */
    lg->gte_mtc2(1, t8);   /* 8001D6E8 */
    t0 = lg->gte_mfc2(24);   /* 8001D6EC */
    /* nop */   /* 8001D6F0 */
    /* 8001D6F4 */ if ((int32_t)t0 > 0) {
        B30B_SW(t2 + 8u, lg->gte_mfc2(12));
        goto L_8001D944;
    }
    B30B_SW(t2 + 8u, lg->gte_mfc2(12));   /* 8001D6F8 */
    B30B_SW(t2 + 32u, lg->gte_mfc2(13));   /* 8001D6FC */
    B30B_SW(t2 + 44u, lg->gte_mfc2(14));   /* 8001D700 */
    t9 = lg->gte_mfc2(12);   /* 8001D704 */
    B30B_SW(t2 + 16u, s6);   /* 8001D708 */
    s6 = lg->gte_mfc2(13);   /* 8001D70C */
    t4 = lg->gte_mfc2(14);   /* 8001D710 */
    t9 = t9 & s6;   /* 8001D714 */
    t9 = t9 & t4;   /* 8001D718 */
    lg->gte_cop2(0x0180001u);   /* 8001D71C */
    B30B_LW(t0, t1 + 0u);   /* 8001D720 */
    /* nop */   /* 8001D724 */
    /* 8001D728 */ if ((int32_t)t0 <= 0) {
        B30B_SW(t2 + 4u, t0);
        goto L_8001D944;
    }
    B30B_SW(t2 + 4u, t0);   /* 8001D72C */
    t0 = 0xF3000000u;   /* 8001D730 */
    s6 = lg->gte_mfc2(14);   /* 8001D734 */
    t0 = t0 | 0x8600u;   /* 8001D738 */
    t9 = t9 & s6;   /* 8001D73C */
    t9 = t9 & t0;   /* 8001D740 */
    /* 8001D744 */ if (t9 != 0u) {
        if (add_overflows(t1, a1)) goto fail;
        t9 = t1 + a1;
        goto L_8001D944;
    }
    if (add_overflows(t1, a1)) goto fail;
    t9 = t1 + a1;   /* 8001D748 */
    B30B_LW(t0, t9 + 0u);   /* 8001D74C */
    B30B_LW(t4, t9 + 12u);   /* 8001D750 */
    B30B_SW(t2 + 28u, t0);   /* 8001D754 */
    lg->gte_cop2(0x168002Eu);   /* 8001D758 */
    B30B_SW(t2 + 40u, t4);   /* 8001D75C */
    t4 = lg->gte_mfc2(7);   /* 8001D760 */
    /* nop */   /* 8001D764 */
    t0 = (int32_t)t4 < 32 ? 1u : 0u;   /* 8001D768 */
    /* 8001D76C */ if (t0 != 0u) {
        t4 = (uint32_t)((int32_t)t4 >> 3);
        goto L_8001D944;
    }
    t4 = (uint32_t)((int32_t)t4 >> 3);   /* 8001D770 */
    B30B_LW(t0, sp + 296u);   /* 8001D774 */
    if (add_overflows(t4, 1024u)) goto fail;
    t4 = t4 + 1024u;   /* 8001D778 */
    if (sub_overflows(t4, t0)) goto fail;
    t4 = t4 - t0;   /* 8001D77C */
    B30B_LW(t0, sp + 288u);   /* 8001D780 */
    t4 = t4 & 0x1FFCu;   /* 8001D784 */
    if (add_overflows(t0, t4)) goto fail;
    t9 = t0 + t4;   /* 8001D788 */
    t4 = 0x00FF0000u;   /* 8001D78C */
    B30B_LW(t0, t9 + 0u);   /* 8001D790 */
    at = 0xFFFFu;   /* 8001D794 */
    t4 = t4 + at;   /* 8001D798 */
    s6 = t0 & t4;   /* 8001D79C */
    t0 = 0x0C000000u;   /* 8001D7A0 */
    t0 = s6 | t0;   /* 8001D7A4 */
    s6 = t2 & t4;   /* 8001D7A8 */
    B30B_LW(t4, t1 + 4u);   /* 8001D7AC */
    B30B_SW(t2 + 20u, lg->gte_mfc2(14));   /* 8001D7B0 */
    B30B_SW(t9 + 0u, s6);   /* 8001D7B4 */
    B30B_SW(t2 + 0u, t0);   /* 8001D7B8 */
    B30B_LW(t0, t1 + 8u);   /* 8001D7BC */
    t9 = 0x80010000u;   /* 8001D7C0 */
    t9 = t9 | 0xD7E0u;   /* 8001D7C4 */
    s6 = t0 >> 27;   /* 8001D7C8 */
    if (add_overflows(t9, s6)) goto fail;
    t9 = t9 + s6;   /* 8001D7CC */
    B30B_LW(t9, t9 + 0u);   /* 8001D7D0 */
    s6 = t0 & 0xFF00u;   /* 8001D7D4 */
    /* 8001D7D8 */ tgt = t9;
    t9 = t0 & 0xFFu;
    switch (tgt) {
    case 0x8001D800u: goto L_8001D800;
    case 0x8001D824u: goto L_8001D824;
    case 0x8001D844u: goto L_8001D844;
    case 0x8001D864u: goto L_8001D864;
    case 0x8001D884u: goto L_8001D884;
    case 0x8001D8E4u: goto L_8001D8E4;
    case 0x8001D8C4u: goto L_8001D8C4;
    case 0x8001D8A4u: goto L_8001D8A4;
    default: goto fail;
    }

L_8001D800:
    B30B_SW(t2 + 12u, t4);   /* 8001D800 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001D804 */
    B30B_SW(t2 + 24u, t4);   /* 8001D808 */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001D80C */
    B30B_SW(t2 + 48u, t4);   /* 8001D810 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001D814 */
    B30B_SW(t2 + 36u, t4);   /* 8001D818 */
    /* 8001D81C */
    t4 = 0xFFFFu;
    goto L_8001D920;
L_8001D824:
    B30B_SW(t2 + 48u, t4);   /* 8001D824 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001D828 */
    B30B_SW(t2 + 24u, t4);   /* 8001D82C */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001D830 */
    B30B_SW(t2 + 12u, t4);   /* 8001D834 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001D838 */
    /* 8001D83C */
    B30B_SW(t2 + 36u, t4);
    goto L_8001D900;
L_8001D844:
    B30B_SW(t2 + 36u, t4);   /* 8001D844 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001D848 */
    B30B_SW(t2 + 48u, t4);   /* 8001D84C */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001D850 */
    B30B_SW(t2 + 24u, t4);   /* 8001D854 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001D858 */
    /* 8001D85C */
    B30B_SW(t2 + 12u, t4);
    goto L_8001D900;
L_8001D864:
    B30B_SW(t2 + 12u, t4);   /* 8001D864 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001D868 */
    B30B_SW(t2 + 36u, t4);   /* 8001D86C */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001D870 */
    B30B_SW(t2 + 48u, t4);   /* 8001D874 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001D878 */
    /* 8001D87C */
    B30B_SW(t2 + 24u, t4);
    goto L_8001D900;
L_8001D884:
    B30B_SW(t2 + 24u, t4);   /* 8001D884 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001D888 */
    B30B_SW(t2 + 12u, t4);   /* 8001D88C */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001D890 */
    B30B_SW(t2 + 36u, t4);   /* 8001D894 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001D898 */
    /* 8001D89C */
    B30B_SW(t2 + 48u, t4);
    goto L_8001D900;
L_8001D8A4:
    B30B_SW(t2 + 36u, t4);   /* 8001D8A4 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001D8A8 */
    B30B_SW(t2 + 12u, t4);   /* 8001D8AC */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001D8B0 */
    B30B_SW(t2 + 24u, t4);   /* 8001D8B4 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001D8B8 */
    /* 8001D8BC */
    B30B_SW(t2 + 48u, t4);
    goto L_8001D900;
L_8001D8C4:
    B30B_SW(t2 + 48u, t4);   /* 8001D8C4 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001D8C8 */
    B30B_SW(t2 + 36u, t4);   /* 8001D8CC */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001D8D0 */
    B30B_SW(t2 + 12u, t4);   /* 8001D8D4 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001D8D8 */
    /* 8001D8DC */
    B30B_SW(t2 + 24u, t4);
    goto L_8001D900;
L_8001D8E4:
    B30B_SW(t2 + 24u, t4);   /* 8001D8E4 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001D8E8 */
    B30B_SW(t2 + 48u, t4);   /* 8001D8EC */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001D8F0 */
    B30B_SW(t2 + 36u, t4);   /* 8001D8F4 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001D8F8 */
    B30B_SW(t2 + 12u, t4);   /* 8001D8FC */
L_8001D900:
    B30B_LW(t0, t1 + 4u);   /* 8001D900 */
    t9 = 0xFFFF0000u;   /* 8001D904 */
    t0 = t0 & t9;   /* 8001D908 */
    B30B_LW(s6, t2 + 12u);   /* 8001D90C */
    t4 = 0xFFFFu;   /* 8001D910 */
    s6 = s6 & t4;   /* 8001D914 */
    s6 = s6 | t0;   /* 8001D918 */
    B30B_SW(t2 + 12u, s6);   /* 8001D91C */
L_8001D920:
    B30B_LW(t0, t1 + 8u);   /* 8001D920 */
    t9 = 0x1FFF0000u;   /* 8001D924 */
    B30B_LW(s6, t2 + 24u);   /* 8001D928 */
    t0 = t0 & t9;   /* 8001D92C */
    s6 = s6 & t4;   /* 8001D930 */
    s6 = s6 | t0;   /* 8001D934 */
    B30B_SW(t2 + 24u, s6);   /* 8001D938 */
    if (add_overflows(v0, 1u)) goto fail;
    v0 = v0 + 1u;   /* 8001D93C */
    if (add_overflows(t2, 52u)) goto fail;
    t2 = t2 + 52u;   /* 8001D940 */
L_8001D944:
    if (add_overflows(t3, (uint32_t)-1)) goto fail;
    t3 = t3 - 1u;   /* 8001D944 */
    /* 8001D948 */ if ((int32_t)t3 > 0) {
        if (add_overflows(t1, 12u)) goto fail;
        t1 = t1 + 12u;
        goto L_8001D648;
    }
    if (add_overflows(t1, 12u)) goto fail;
    t1 = t1 + 12u;   /* 8001D94C */
    /* 8001D950 */
    /* nop */
    goto L_8001DF24;
L_8001D958:
    B30B_STEP();
    t0 = t6 << 16;   /* 8001D958 */
    t4 = t5 & 0xFFFFu;   /* 8001D95C */
    t0 = t0 | t4;   /* 8001D960 */
    B30B_GTE_START();
    lg->gte_mtc2(0, t0);   /* 8001D964 */
    lg->gte_mtc2(1, t8);   /* 8001D968 */
    B30B_LW(t0, sp + 268u);   /* 8001D96C */
    B30B_LW(t4, sp + 272u);   /* 8001D970 */
    if (add_overflows(t5, t0)) goto fail;
    t5 = t5 + t0;   /* 8001D974 */
    t0 = t5 & 0xFFFFu;   /* 8001D978 */
    if (add_overflows(t6, t4)) goto fail;
    t6 = t6 + t4;   /* 8001D97C */
    t4 = t6 << 16;   /* 8001D980 */
    t0 = t0 | t4;   /* 8001D984 */
    B30B_LW(t4, sp + 276u);   /* 8001D988 */
    lg->gte_mtc2(2, t0);   /* 8001D98C */
    if (add_overflows(t8, t4)) goto fail;
    t8 = t8 + t4;   /* 8001D990 */
    lg->gte_mtc2(3, t8);   /* 8001D994 */
    B30B_LW(t0, sp + 256u);   /* 8001D998 */
    B30B_LW(t4, sp + 260u);   /* 8001D99C */
    if (add_overflows(t5, t0)) goto fail;
    t5 = t5 + t0;   /* 8001D9A0 */
    t0 = t5 & 0xFFFFu;   /* 8001D9A4 */
    if (add_overflows(t6, t4)) goto fail;
    t6 = t6 + t4;   /* 8001D9A8 */
    t4 = t6 << 16;   /* 8001D9AC */
    t0 = t0 | t4;   /* 8001D9B0 */
    B30B_LW(t4, sp + 264u);   /* 8001D9B4 */
    lg->gte_mtc2(4, t0);   /* 8001D9B8 */
    if (add_overflows(t8, t4)) goto fail;
    t8 = t8 + t4;   /* 8001D9BC */
    lg->gte_mtc2(5, t8);   /* 8001D9C0 */
    B30B_LW(t0, sp + 268u);   /* 8001D9C4 */
    B30B_LW(t4, sp + 272u);   /* 8001D9C8 */
    lg->gte_cop2(0x0280030u);   /* 8001D9CC */
    if (sub_overflows(t5, t0)) goto fail;
    t5 = t5 - t0;   /* 8001D9D0 */
    t0 = t5 & 0xFFFFu;   /* 8001D9D4 */
    if (sub_overflows(t6, t4)) goto fail;
    t6 = t6 - t4;   /* 8001D9D8 */
    t4 = t6 << 16;   /* 8001D9DC */
    t0 = t0 | t4;   /* 8001D9E0 */
    B30B_LW(t4, sp + 276u);   /* 8001D9E4 */
    B30B_LW(s6, t1 + 12u);   /* 8001D9E8 */
    lg->gte_mtc2(0, t0);   /* 8001D9EC */
    if (sub_overflows(t8, t4)) goto fail;
    t8 = t8 - t4;   /* 8001D9F0 */
    lg->gte_mtc2(1, t8);   /* 8001D9F4 */
    B30B_SW(t2 + 8u, lg->gte_mfc2(12));   /* 8001D9F8 */
    B30B_SW(t2 + 32u, lg->gte_mfc2(13));   /* 8001D9FC */
    B30B_SW(t2 + 44u, lg->gte_mfc2(14));   /* 8001DA00 */
    t9 = lg->gte_mfc2(12);   /* 8001DA04 */
    B30B_SW(t2 + 16u, s6);   /* 8001DA08 */
    s6 = lg->gte_mfc2(13);   /* 8001DA0C */
    t4 = lg->gte_mfc2(14);   /* 8001DA10 */
    t9 = t9 & s6;   /* 8001DA14 */
    t9 = t9 & t4;   /* 8001DA18 */
    lg->gte_cop2(0x0180001u);   /* 8001DA1C */
    B30B_LW(t0, t1 + 0u);   /* 8001DA20 */
    /* nop */   /* 8001DA24 */
    /* 8001DA28 */ if ((int32_t)t0 <= 0) {
        B30B_SW(t2 + 4u, t0);
        goto L_8001DC44;
    }
    B30B_SW(t2 + 4u, t0);   /* 8001DA2C */
    t0 = 0xF3000000u;   /* 8001DA30 */
    s6 = lg->gte_mfc2(14);   /* 8001DA34 */
    t0 = t0 | 0x8600u;   /* 8001DA38 */
    t9 = t9 & s6;   /* 8001DA3C */
    t9 = t9 & t0;   /* 8001DA40 */
    /* 8001DA44 */ if (t9 != 0u) {
        if (add_overflows(t1, a1)) goto fail;
        t9 = t1 + a1;
        goto L_8001DC44;
    }
    if (add_overflows(t1, a1)) goto fail;
    t9 = t1 + a1;   /* 8001DA48 */
    B30B_LW(t0, t9 + 0u);   /* 8001DA4C */
    B30B_LW(t4, t9 + 12u);   /* 8001DA50 */
    B30B_SW(t2 + 28u, t0);   /* 8001DA54 */
    lg->gte_cop2(0x168002Eu);   /* 8001DA58 */
    B30B_SW(t2 + 40u, t4);   /* 8001DA5C */
    t4 = lg->gte_mfc2(7);   /* 8001DA60 */
    /* nop */   /* 8001DA64 */
    t0 = (int32_t)t4 < 32 ? 1u : 0u;   /* 8001DA68 */
    /* 8001DA6C */ if (t0 != 0u) {
        t4 = (uint32_t)((int32_t)t4 >> 3);
        goto L_8001DC44;
    }
    t4 = (uint32_t)((int32_t)t4 >> 3);   /* 8001DA70 */
    B30B_LW(t0, sp + 296u);   /* 8001DA74 */
    if (add_overflows(t4, 1024u)) goto fail;
    t4 = t4 + 1024u;   /* 8001DA78 */
    if (sub_overflows(t4, t0)) goto fail;
    t4 = t4 - t0;   /* 8001DA7C */
    B30B_LW(t0, sp + 288u);   /* 8001DA80 */
    t4 = t4 & 0x1FFCu;   /* 8001DA84 */
    if (add_overflows(t0, t4)) goto fail;
    t9 = t0 + t4;   /* 8001DA88 */
    t4 = 0x00FF0000u;   /* 8001DA8C */
    B30B_LW(t0, t9 + 0u);   /* 8001DA90 */
    at = 0xFFFFu;   /* 8001DA94 */
    t4 = t4 + at;   /* 8001DA98 */
    s6 = t0 & t4;   /* 8001DA9C */
    t0 = 0x0C000000u;   /* 8001DAA0 */
    t0 = s6 | t0;   /* 8001DAA4 */
    s6 = t2 & t4;   /* 8001DAA8 */
    B30B_LW(t4, t1 + 4u);   /* 8001DAAC */
    B30B_SW(t9 + 0u, s6);   /* 8001DAB0 */
    B30B_SW(t2 + 0u, t0);   /* 8001DAB4 */
    B30B_SW(t2 + 20u, lg->gte_mfc2(14));   /* 8001DAB8 */
    B30B_LW(t0, t1 + 8u);   /* 8001DABC */
    t9 = 0x80010000u;   /* 8001DAC0 */
    t9 = t9 | 0xDAE0u;   /* 8001DAC4 */
    s6 = t0 >> 27;   /* 8001DAC8 */
    if (add_overflows(t9, s6)) goto fail;
    t9 = t9 + s6;   /* 8001DACC */
    B30B_LW(t9, t9 + 0u);   /* 8001DAD0 */
    s6 = t0 & 0xFF00u;   /* 8001DAD4 */
    /* 8001DAD8 */ tgt = t9;
    t9 = t0 & 0xFFu;
    switch (tgt) {
    case 0x8001DB00u: goto L_8001DB00;
    case 0x8001DB24u: goto L_8001DB24;
    case 0x8001DB44u: goto L_8001DB44;
    case 0x8001DB64u: goto L_8001DB64;
    case 0x8001DB84u: goto L_8001DB84;
    case 0x8001DBE4u: goto L_8001DBE4;
    case 0x8001DBC4u: goto L_8001DBC4;
    case 0x8001DBA4u: goto L_8001DBA4;
    default: goto fail;
    }

L_8001DB00:
    B30B_SW(t2 + 12u, t4);   /* 8001DB00 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001DB04 */
    B30B_SW(t2 + 24u, t4);   /* 8001DB08 */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001DB0C */
    B30B_SW(t2 + 48u, t4);   /* 8001DB10 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001DB14 */
    B30B_SW(t2 + 36u, t4);   /* 8001DB18 */
    /* 8001DB1C */
    t4 = 0xFFFFu;
    goto L_8001DC20;
L_8001DB24:
    B30B_SW(t2 + 48u, t4);   /* 8001DB24 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001DB28 */
    B30B_SW(t2 + 24u, t4);   /* 8001DB2C */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001DB30 */
    B30B_SW(t2 + 12u, t4);   /* 8001DB34 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001DB38 */
    /* 8001DB3C */
    B30B_SW(t2 + 36u, t4);
    goto L_8001DC00;
L_8001DB44:
    B30B_SW(t2 + 36u, t4);   /* 8001DB44 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001DB48 */
    B30B_SW(t2 + 48u, t4);   /* 8001DB4C */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001DB50 */
    B30B_SW(t2 + 24u, t4);   /* 8001DB54 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001DB58 */
    /* 8001DB5C */
    B30B_SW(t2 + 12u, t4);
    goto L_8001DC00;
L_8001DB64:
    B30B_SW(t2 + 12u, t4);   /* 8001DB64 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001DB68 */
    B30B_SW(t2 + 36u, t4);   /* 8001DB6C */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001DB70 */
    B30B_SW(t2 + 48u, t4);   /* 8001DB74 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001DB78 */
    /* 8001DB7C */
    B30B_SW(t2 + 24u, t4);
    goto L_8001DC00;
L_8001DB84:
    B30B_SW(t2 + 24u, t4);   /* 8001DB84 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001DB88 */
    B30B_SW(t2 + 12u, t4);   /* 8001DB8C */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001DB90 */
    B30B_SW(t2 + 36u, t4);   /* 8001DB94 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001DB98 */
    /* 8001DB9C */
    B30B_SW(t2 + 48u, t4);
    goto L_8001DC00;
L_8001DBA4:
    B30B_SW(t2 + 36u, t4);   /* 8001DBA4 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001DBA8 */
    B30B_SW(t2 + 12u, t4);   /* 8001DBAC */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001DBB0 */
    B30B_SW(t2 + 24u, t4);   /* 8001DBB4 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001DBB8 */
    /* 8001DBBC */
    B30B_SW(t2 + 48u, t4);
    goto L_8001DC00;
L_8001DBC4:
    B30B_SW(t2 + 48u, t4);   /* 8001DBC4 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001DBC8 */
    B30B_SW(t2 + 36u, t4);   /* 8001DBCC */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001DBD0 */
    B30B_SW(t2 + 12u, t4);   /* 8001DBD4 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001DBD8 */
    /* 8001DBDC */
    B30B_SW(t2 + 24u, t4);
    goto L_8001DC00;
L_8001DBE4:
    B30B_SW(t2 + 24u, t4);   /* 8001DBE4 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001DBE8 */
    B30B_SW(t2 + 48u, t4);   /* 8001DBEC */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001DBF0 */
    B30B_SW(t2 + 36u, t4);   /* 8001DBF4 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001DBF8 */
    B30B_SW(t2 + 12u, t4);   /* 8001DBFC */
L_8001DC00:
    B30B_LW(t0, t1 + 4u);   /* 8001DC00 */
    t9 = 0xFFFF0000u;   /* 8001DC04 */
    t0 = t0 & t9;   /* 8001DC08 */
    B30B_LW(s6, t2 + 12u);   /* 8001DC0C */
    t4 = 0xFFFFu;   /* 8001DC10 */
    s6 = s6 & t4;   /* 8001DC14 */
    s6 = s6 | t0;   /* 8001DC18 */
    B30B_SW(t2 + 12u, s6);   /* 8001DC1C */
L_8001DC20:
    B30B_LW(t0, t1 + 8u);   /* 8001DC20 */
    t9 = 0x1FFF0000u;   /* 8001DC24 */
    B30B_LW(s6, t2 + 24u);   /* 8001DC28 */
    t0 = t0 & t9;   /* 8001DC2C */
    s6 = s6 & t4;   /* 8001DC30 */
    s6 = s6 | t0;   /* 8001DC34 */
    B30B_SW(t2 + 24u, s6);   /* 8001DC38 */
    if (add_overflows(v0, 1u)) goto fail;
    v0 = v0 + 1u;   /* 8001DC3C */
    if (add_overflows(t2, 52u)) goto fail;
    t2 = t2 + 52u;   /* 8001DC40 */
L_8001DC44:
    if (add_overflows(t3, (uint32_t)-1)) goto fail;
    t3 = t3 - 1u;   /* 8001DC44 */
    /* 8001DC48 */ if ((int32_t)t3 > 0) {
        if (add_overflows(t1, 12u)) goto fail;
        t1 = t1 + 12u;
        goto L_8001D958;
    }
    if (add_overflows(t1, 12u)) goto fail;
    t1 = t1 + 12u;   /* 8001DC4C */
    /* 8001DC50 */
    /* nop */
    goto L_8001DF24;
L_8001DC58:
    B30B_STEP();
    t0 = t6 << 16;   /* 8001DC58 */
    t4 = t5 & 0xFFFFu;   /* 8001DC5C */
    t0 = t0 | t4;   /* 8001DC60 */
    B30B_GTE_START();
    lg->gte_mtc2(0, t0);   /* 8001DC64 */
    lg->gte_mtc2(1, t8);   /* 8001DC68 */
    B30B_LW(t0, sp + 268u);   /* 8001DC6C */
    B30B_LW(t4, sp + 272u);   /* 8001DC70 */
    if (add_overflows(t5, t0)) goto fail;
    t5 = t5 + t0;   /* 8001DC74 */
    t0 = t5 & 0xFFFFu;   /* 8001DC78 */
    if (add_overflows(t6, t4)) goto fail;
    t6 = t6 + t4;   /* 8001DC7C */
    t4 = t6 << 16;   /* 8001DC80 */
    t0 = t0 | t4;   /* 8001DC84 */
    B30B_LW(t4, sp + 276u);   /* 8001DC88 */
    lg->gte_mtc2(2, t0);   /* 8001DC8C */
    if (add_overflows(t8, t4)) goto fail;
    t8 = t8 + t4;   /* 8001DC90 */
    lg->gte_mtc2(3, t8);   /* 8001DC94 */
    B30B_LW(t0, sp + 256u);   /* 8001DC98 */
    B30B_LW(t4, sp + 260u);   /* 8001DC9C */
    if (add_overflows(t5, t0)) goto fail;
    t5 = t5 + t0;   /* 8001DCA0 */
    t0 = t5 & 0xFFFFu;   /* 8001DCA4 */
    if (add_overflows(t6, t4)) goto fail;
    t6 = t6 + t4;   /* 8001DCA8 */
    t4 = t6 << 16;   /* 8001DCAC */
    t0 = t0 | t4;   /* 8001DCB0 */
    B30B_LW(t4, sp + 264u);   /* 8001DCB4 */
    lg->gte_mtc2(4, t0);   /* 8001DCB8 */
    if (add_overflows(t8, t4)) goto fail;
    t8 = t8 + t4;   /* 8001DCBC */
    lg->gte_mtc2(5, t8);   /* 8001DCC0 */
    B30B_LW(t0, sp + 268u);   /* 8001DCC4 */
    B30B_LW(t4, sp + 272u);   /* 8001DCC8 */
    lg->gte_cop2(0x0280030u);   /* 8001DCCC */
    if (sub_overflows(t5, t0)) goto fail;
    t5 = t5 - t0;   /* 8001DCD0 */
    t0 = t5 & 0xFFFFu;   /* 8001DCD4 */
    if (sub_overflows(t6, t4)) goto fail;
    t6 = t6 - t4;   /* 8001DCD8 */
    t4 = t6 << 16;   /* 8001DCDC */
    t0 = t0 | t4;   /* 8001DCE0 */
    B30B_LW(t4, sp + 276u);   /* 8001DCE4 */
    B30B_LW(s6, t1 + 12u);   /* 8001DCE8 */
    lg->gte_mtc2(0, t0);   /* 8001DCEC */
    if (sub_overflows(t8, t4)) goto fail;
    t8 = t8 - t4;   /* 8001DCF0 */
    lg->gte_mtc2(1, t8);   /* 8001DCF4 */
    B30B_SW(t2 + 8u, lg->gte_mfc2(12));   /* 8001DCF8 */
    B30B_SW(t2 + 32u, lg->gte_mfc2(13));   /* 8001DCFC */
    B30B_SW(t2 + 44u, lg->gte_mfc2(14));   /* 8001DD00 */
    t9 = lg->gte_mfc2(12);   /* 8001DD04 */
    B30B_SW(t2 + 16u, s6);   /* 8001DD08 */
    s6 = lg->gte_mfc2(13);   /* 8001DD0C */
    t4 = lg->gte_mfc2(14);   /* 8001DD10 */
    t9 = t9 & s6;   /* 8001DD14 */
    t9 = t9 & t4;   /* 8001DD18 */
    lg->gte_cop2(0x0180001u);   /* 8001DD1C */
    B30B_LW(t0, t1 + 0u);   /* 8001DD20 */
    /* nop */   /* 8001DD24 */
    /* 8001DD28 */ if ((int32_t)t0 <= 0) {
        B30B_SW(t2 + 4u, t0);
        goto L_8001DF18;
    }
    B30B_SW(t2 + 4u, t0);   /* 8001DD2C */
    t0 = 0xF3000000u;   /* 8001DD30 */
    s6 = lg->gte_mfc2(14);   /* 8001DD34 */
    t0 = t0 | 0x8600u;   /* 8001DD38 */
    t9 = t9 & s6;   /* 8001DD3C */
    t9 = t9 & t0;   /* 8001DD40 */
    /* 8001DD44 */ if (t9 != 0u) {
        if (add_overflows(t1, a1)) goto fail;
        t9 = t1 + a1;
        goto L_8001DF18;
    }
    if (add_overflows(t1, a1)) goto fail;
    t9 = t1 + a1;   /* 8001DD48 */
    B30B_LW(t4, t9 + 12u);   /* 8001DD4C */
    B30B_LW(t0, t9 + 0u);   /* 8001DD50 */
    B30B_SW(t2 + 40u, t4);   /* 8001DD54 */
    B30B_SW(t2 + 28u, t0);   /* 8001DD58 */
    B30B_LW(t9, sp + 292u);   /* 8001DD5C */
    t4 = 0x00FF0000u;   /* 8001DD60 */
    B30B_LW(t0, t9 + 0u);   /* 8001DD64 */
    at = 0xFFFFu;   /* 8001DD68 */
    t4 = t4 + at;   /* 8001DD6C */
    s6 = t0 & t4;   /* 8001DD70 */
    t0 = 0x0C000000u;   /* 8001DD74 */
    t0 = s6 | t0;   /* 8001DD78 */
    s6 = t2 & t4;   /* 8001DD7C */
    B30B_LW(t4, t1 + 4u);   /* 8001DD80 */
    B30B_SW(t2 + 20u, lg->gte_mfc2(14));   /* 8001DD84 */
    B30B_SW(t9 + 0u, s6);   /* 8001DD88 */
    B30B_SW(t2 + 0u, t0);   /* 8001DD8C */
    B30B_LW(t0, t1 + 8u);   /* 8001DD90 */
    t9 = 0x80010000u;   /* 8001DD94 */
    t9 = t9 | 0xDDB4u;   /* 8001DD98 */
    s6 = t0 >> 27;   /* 8001DD9C */
    if (add_overflows(t9, s6)) goto fail;
    t9 = t9 + s6;   /* 8001DDA0 */
    B30B_LW(t9, t9 + 0u);   /* 8001DDA4 */
    s6 = t0 & 0xFF00u;   /* 8001DDA8 */
    /* 8001DDAC */ tgt = t9;
    t9 = t0 & 0xFFu;
    switch (tgt) {
    case 0x8001DDD4u: goto L_8001DDD4;
    case 0x8001DDF8u: goto L_8001DDF8;
    case 0x8001DE18u: goto L_8001DE18;
    case 0x8001DE38u: goto L_8001DE38;
    case 0x8001DE58u: goto L_8001DE58;
    case 0x8001DEB8u: goto L_8001DEB8;
    case 0x8001DE98u: goto L_8001DE98;
    case 0x8001DE78u: goto L_8001DE78;
    default: goto fail;
    }

L_8001DDD4:
    B30B_SW(t2 + 12u, t4);   /* 8001DDD4 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001DDD8 */
    B30B_SW(t2 + 24u, t4);   /* 8001DDDC */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001DDE0 */
    B30B_SW(t2 + 48u, t4);   /* 8001DDE4 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001DDE8 */
    B30B_SW(t2 + 36u, t4);   /* 8001DDEC */
    /* 8001DDF0 */
    t4 = 0xFFFFu;
    goto L_8001DEF4;
L_8001DDF8:
    B30B_SW(t2 + 48u, t4);   /* 8001DDF8 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001DDFC */
    B30B_SW(t2 + 24u, t4);   /* 8001DE00 */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001DE04 */
    B30B_SW(t2 + 12u, t4);   /* 8001DE08 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001DE0C */
    /* 8001DE10 */
    B30B_SW(t2 + 36u, t4);
    goto L_8001DED4;
L_8001DE18:
    B30B_SW(t2 + 36u, t4);   /* 8001DE18 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001DE1C */
    B30B_SW(t2 + 48u, t4);   /* 8001DE20 */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001DE24 */
    B30B_SW(t2 + 24u, t4);   /* 8001DE28 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001DE2C */
    /* 8001DE30 */
    B30B_SW(t2 + 12u, t4);
    goto L_8001DED4;
L_8001DE38:
    B30B_SW(t2 + 12u, t4);   /* 8001DE38 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001DE3C */
    B30B_SW(t2 + 36u, t4);   /* 8001DE40 */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001DE44 */
    B30B_SW(t2 + 48u, t4);   /* 8001DE48 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001DE4C */
    /* 8001DE50 */
    B30B_SW(t2 + 24u, t4);
    goto L_8001DED4;
L_8001DE58:
    B30B_SW(t2 + 24u, t4);   /* 8001DE58 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001DE5C */
    B30B_SW(t2 + 12u, t4);   /* 8001DE60 */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001DE64 */
    B30B_SW(t2 + 36u, t4);   /* 8001DE68 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001DE6C */
    /* 8001DE70 */
    B30B_SW(t2 + 48u, t4);
    goto L_8001DED4;
L_8001DE78:
    B30B_SW(t2 + 36u, t4);   /* 8001DE78 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001DE7C */
    B30B_SW(t2 + 12u, t4);   /* 8001DE80 */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001DE84 */
    B30B_SW(t2 + 24u, t4);   /* 8001DE88 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001DE8C */
    /* 8001DE90 */
    B30B_SW(t2 + 48u, t4);
    goto L_8001DED4;
L_8001DE98:
    B30B_SW(t2 + 48u, t4);   /* 8001DE98 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001DE9C */
    B30B_SW(t2 + 36u, t4);   /* 8001DEA0 */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001DEA4 */
    B30B_SW(t2 + 12u, t4);   /* 8001DEA8 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001DEAC */
    /* 8001DEB0 */
    B30B_SW(t2 + 24u, t4);
    goto L_8001DED4;
L_8001DEB8:
    B30B_SW(t2 + 24u, t4);   /* 8001DEB8 */
    if (add_overflows(t4, t9)) goto fail;
    t4 = t4 + t9;   /* 8001DEBC */
    B30B_SW(t2 + 48u, t4);   /* 8001DEC0 */
    if (add_overflows(t4, s6)) goto fail;
    t4 = t4 + s6;   /* 8001DEC4 */
    B30B_SW(t2 + 36u, t4);   /* 8001DEC8 */
    if (sub_overflows(t4, t9)) goto fail;
    t4 = t4 - t9;   /* 8001DECC */
    B30B_SW(t2 + 12u, t4);   /* 8001DED0 */
L_8001DED4:
    B30B_LW(t0, t1 + 4u);   /* 8001DED4 */
    t9 = 0xFFFF0000u;   /* 8001DED8 */
    t0 = t0 & t9;   /* 8001DEDC */
    B30B_LW(s6, t2 + 12u);   /* 8001DEE0 */
    t4 = 0xFFFFu;   /* 8001DEE4 */
    s6 = s6 & t4;   /* 8001DEE8 */
    s6 = s6 | t0;   /* 8001DEEC */
    B30B_SW(t2 + 12u, s6);   /* 8001DEF0 */
L_8001DEF4:
    B30B_LW(t0, t1 + 8u);   /* 8001DEF4 */
    t9 = 0x1FFF0000u;   /* 8001DEF8 */
    B30B_LW(s6, t2 + 24u);   /* 8001DEFC */
    t0 = t0 & t9;   /* 8001DF00 */
    s6 = s6 & t4;   /* 8001DF04 */
    s6 = s6 | t0;   /* 8001DF08 */
    B30B_SW(t2 + 24u, s6);   /* 8001DF0C */
    if (add_overflows(v0, 1u)) goto fail;
    v0 = v0 + 1u;   /* 8001DF10 */
    if (add_overflows(t2, 52u)) goto fail;
    t2 = t2 + 52u;   /* 8001DF14 */
L_8001DF18:
    if (add_overflows(t3, (uint32_t)-1)) goto fail;
    t3 = t3 - 1u;   /* 8001DF18 */
    /* 8001DF1C */ if ((int32_t)t3 > 0) {
        if (add_overflows(t1, 12u)) goto fail;
        t1 = t1 + 12u;
        goto L_8001DC58;
    }
    if (add_overflows(t1, 12u)) goto fail;
    t1 = t1 + 12u;   /* 8001DF20 */
L_8001DF24:
    if (add_overflows(s2, s4)) goto fail;
    s2 = s2 + s4;   /* 8001DF24 */
    if (add_overflows(s3, s5)) goto fail;
    s3 = s3 + s5;   /* 8001DF28 */
    B30B_LW(t0, sp + 244u);   /* 8001DF2C */
    B30B_LW(t4, sp + 268u);   /* 8001DF30 */
    B30B_LW(s6, sp + 248u);   /* 8001DF34 */
    if (sub_overflows(t0, t4)) goto fail;
    t0 = t0 - t4;   /* 8001DF38 */
    B30B_SW(sp + 244u, t0);   /* 8001DF3C */
    B30B_LW(t4, sp + 272u);   /* 8001DF40 */
    B30B_LW(t0, sp + 252u);   /* 8001DF44 */
    if (sub_overflows(s6, t4)) goto fail;
    s6 = s6 - t4;   /* 8001DF48 */
    B30B_SW(sp + 248u, s6);   /* 8001DF4C */
    at = 0x80070000u;   /* 8001DF50 */
    B30B_SW(at - 29956u, t2);   /* 8001DF54 */
    B30B_LW(t4, sp + 276u);   /* 8001DF58 */
    /* nop */   /* 8001DF5C */
    if (sub_overflows(t0, t4)) goto fail;
    t0 = t0 - t4;   /* 8001DF60 */
    B30B_SW(sp + 252u, t0);   /* 8001DF64 */
    if (add_overflows(s0, (uint32_t)-1)) goto fail;
    s0 = s0 - 1u;   /* 8001DF68 */
    at = (int32_t)s1 < (int32_t)s0 ? 1u : 0u;   /* 8001DF6C */
    /* 8001DF70 */ if (at != 0u) {
        t9 = 0x2000u;
        goto L_8001D56C;
    }
    t9 = 0x2000u;   /* 8001DF74 */
    /* 8001DF78 */ if (s0 == 0u) {
        /* nop */
        goto L_8001D56C;
    }
    /* nop */   /* 8001DF7C */
L_8001DF80:
    at = 0x80070000u;   /* 8001DF80 */
    B30B_SW(at - 29952u, v0);   /* 8001DF84 */
    B30B_LW(t5, sp + 284u);   /* 8001DF88 */
    B30B_LW(v0, sp + 280u);   /* 8001DF8C */
    t0 = t5 & 0x1u;   /* 8001DF90 */
    /* 8001DF94 */ if (t0 == 0u) {
        /* nop */
        goto L_8001E00C;
    }
    /* nop */   /* 8001DF98 */
    B30B_LW(t0, sp + 32u);   /* 8001DF9C */
    /* nop */   /* 8001DFA0 */
    if (add_overflows(t0, (uint32_t)-8)) goto fail;
    t0 = t0 - 8u;   /* 8001DFA4 */
    at = (int32_t)v0 < (int32_t)t0 ? 1u : 0u;   /* 8001DFA8 */
    /* 8001DFAC */ if (at == 0u) {
        if (add_overflows(a3, (uint32_t)-16)) goto fail;
        t2 = a3 - 16u;
        goto L_8001E008;
    }
    if (add_overflows(a3, (uint32_t)-16)) goto fail;
    t2 = a3 - 16u;   /* 8001DFB0 */
    if (sub_overflows(v0, t2)) goto fail;
    t1 = v0 - t2;   /* 8001DFB4 */
    /* 8001DFB8 */ if ((int32_t)t1 > 0) {
        if (add_overflows(sp, v0)) goto fail;
        t0 = sp + v0;
        goto L_8001E008;
    }
    if (add_overflows(sp, v0)) goto fail;
    t0 = sp + v0;   /* 8001DFBC */
    B30B_LW(t1, t0 + 144u);   /* 8001DFC0 */
    B30B_LW(t0, t0 + 136u);   /* 8001DFC4 */
    /* nop */   /* 8001DFC8 */
    if (add_overflows(sp, t0)) goto fail;
    t2 = sp + t0;   /* 8001DFCC */
    B30B_LW(t0, t2 + 44u);   /* 8001DFD0 */
    if (add_overflows(sp, t1)) goto fail;
    t3 = sp + t1;   /* 8001DFD4 */
    t0 = (uint32_t)((int32_t)t0 >> 14);   /* 8001DFD8 */
    B30B_LW(t1, t3 + 44u);   /* 8001DFDC */
    B30B_LW(s4, t2 + 40u);   /* 8001DFE0 */
    t1 = (uint32_t)((int32_t)t1 >> 14);   /* 8001DFE4 */
    if (sub_overflows(t0, t1)) goto fail;
    t0 = t0 - t1;   /* 8001DFE8 */
    B30B_LW(t1, t3 + 40u);   /* 8001DFEC */
    /* nop */   /* 8001DFF0 */
    if (sub_overflows(t1, s4)) goto fail;
    s4 = t1 - s4;   /* 8001DFF4 */
    B30B_DIV(s4, t0);   /* 8001DFF8 */
    /* 8001DFFC */ if (t0 == 0u) {
        /* nop */
        goto L_8001E008;
    }
    /* nop */   /* 8001E000 */
    s4 = lo;   /* 8001E004 */
L_8001E008:
    if (add_overflows(v0, 8u)) goto fail;
    v0 = v0 + 8u;   /* 8001E008 */
L_8001E00C:
    t0 = t5 & 0x2u;   /* 8001E00C */
    /* 8001E010 */ if (t0 == 0u) {
        /* nop */
        goto L_8001E090;
    }
    /* nop */   /* 8001E014 */
    B30B_LW(t0, sp + 36u);   /* 8001E018 */
    /* nop */   /* 8001E01C */
    if (add_overflows(t0, (uint32_t)-8)) goto fail;
    t0 = t0 - 8u;   /* 8001E020 */
    at = (int32_t)v1 < (int32_t)t0 ? 1u : 0u;   /* 8001E024 */
    /* 8001E028 */ if (at == 0u) {
        /* nop */
        goto L_8001E08C;
    }
    /* nop */   /* 8001E02C */
    if (add_overflows(a3, (uint32_t)-16)) goto fail;
    t2 = a3 - 16u;   /* 8001E030 */
    if (sub_overflows(v1, t2)) goto fail;
    t1 = v1 - t2;   /* 8001E034 */
    /* 8001E038 */ if ((int32_t)t1 > 0) {
        /* nop */
        goto L_8001E08C;
    }
    /* nop */   /* 8001E03C */
    if (add_overflows(sp, v1)) goto fail;
    t0 = sp + v1;   /* 8001E040 */
    B30B_LW(t1, t0 + 148u);   /* 8001E044 */
    B30B_LW(t0, t0 + 140u);   /* 8001E048 */
    /* nop */   /* 8001E04C */
    if (add_overflows(sp, t0)) goto fail;
    t2 = sp + t0;   /* 8001E050 */
    B30B_LW(t0, t2 + 44u);   /* 8001E054 */
    if (add_overflows(sp, t1)) goto fail;
    t3 = sp + t1;   /* 8001E058 */
    t0 = (uint32_t)((int32_t)t0 >> 14);   /* 8001E05C */
    B30B_LW(t1, t3 + 44u);   /* 8001E060 */
    B30B_LW(s5, t2 + 40u);   /* 8001E064 */
    t1 = (uint32_t)((int32_t)t1 >> 14);   /* 8001E068 */
    if (sub_overflows(t0, t1)) goto fail;
    t0 = t0 - t1;   /* 8001E06C */
    B30B_LW(t1, t3 + 40u);   /* 8001E070 */
    /* nop */   /* 8001E074 */
    if (sub_overflows(t1, s5)) goto fail;
    s5 = t1 - s5;   /* 8001E078 */
    B30B_DIV(s5, t0);   /* 8001E07C */
    /* 8001E080 */ if (t0 == 0u) {
        /* nop */
        goto L_8001E08C;
    }
    /* nop */   /* 8001E084 */
    s5 = lo;   /* 8001E088 */
L_8001E08C:
    if (add_overflows(v1, 8u)) goto fail;
    v1 = v1 + 8u;   /* 8001E08C */
L_8001E090:
    B30B_LW(t1, sp + 32u);   /* 8001E090 */
    B30B_LW(t2, sp + 36u);   /* 8001E094 */
    at = (int32_t)v0 < (int32_t)t1 ? 1u : 0u;   /* 8001E098 */
    /* 8001E09C */ if (at == 0u) {
        /* nop */
        goto L_8001E0B8;
    }
    /* nop */   /* 8001E0A0 */
    at = (int32_t)v1 < (int32_t)t2 ? 1u : 0u;   /* 8001E0A4 */
    /* 8001E0A8 */ if (at == 0u) {
        /* nop */
        goto L_8001E0B8;
    }
    /* nop */   /* 8001E0AC */
    /* 8001E0B0 */
    /* nop */
    goto L_8001D3A8;
L_8001E0B8:
    goto done;

done:
    *v0p = v0;
    *v1p = v1;
    (void)a1; (void)at; (void)lo; (void)t7; (void)s6; (void)a3; (void)tgt;
    return 1;
fail:
    if (started)
        gte_undo(g);
    b13_undo(g);
    return 0;
}

#undef B30B_LW
#undef B30B_SW
#undef B30B_STEP
#undef B30B_GTE_START
#undef B30B_DIV

/* ---- Batch 30 30c: EXE MeshDraw 0x8001EBC4 (1263 instructions, model drawing). Where it is entered: by jal from NodeDraw's mesh node (0x80026BBC, the one call site: a0 = the first record of the model's list, [the model + 0], a1 = the
 * flag word & 0x3F, a2 = the signed depth bias byte, a3 = the signed shade byte; sp = the caller's frame, in RAM or in the scratchpad). The original saves v0, v1, s0 .. s7, gp, fp and ra in its 112 byte frame and gives them back, and the caller
 * reads nothing else of the call (livecheck30c.py: only v1, which comes back as it was; HI / LO are not used), so the adapter sets no register; the only live-in registers besides a0 .. a3 are t9 (kind 7, the 0x8001FDC4 loop, reads t9
 * before it writes it: the caller's t9 on the first record of that kind) and sp. What it does: it walks the records {u16 kind, u16 count} of the list (a count of 0xFFFF in the kind ends it; a jump entry is s0 + 4, the words that follow are
 * count polygons of the kind: 0 .. 7 and 16 .. 23 are the sixteen drawn kinds, 8 .. 15 and 24 .. 31 land on the `break` at 0x8001FF18), for each polygon runs the GTE (RTPT / RTPS, NCLIP, AVSZ3 / AVSZ4, the lighting and colour commands of
 * the kind), tests the reject mask 0xF3008600 and builds the GPU packet at the output pointer [0x80068AFC] (the packet count word [0x80068B00] limited to 3000 per call) and links it into the ordering table slot ([0x8007924C]-based, the depth
 * biased by a2 * 8 and the table size mask), then it stores the two globals back. The original is the lift of its 1204 reachable instructions (gen30c.py = gen30b.py with the 32 entry table, lwc2 and addiu; the 59 instructions at 0x8001F120,
 * 0x8001F4C4, 0x8001F65C, 0x8001FA6C, 0x8001FD9C and 0x8001FEF0 are never entered: nothing branches or falls into them): named registers, one statement per instruction, the branch delay slots run before the jump, `add` / `addi` /
 * `sub` overflow is a decline, the GTE instructions go through the guest hooks in the original's order (lwc2 = a load and mtc2), `jr s1` is a switch on the table entries read from memory (0x8001EB44, 32 entries: any other value declines, and
 * so does a `break`). The original's 112 byte frame is real memory: its locals at sp + 88 .. sp + 108 are loaded and stored as the original does, the thirteen register saves at sp .. sp + 51 are dead and are not written, so a load or store
 * that touches them DECLINES, as does everything the original would fault on or trap on: an unaligned sp, an unaligned or non-RAM / non-scratchpad (0x1F800000 .. 0x1F8003FF) load or store address (an address error), an add / addi / sub that
 * overflows, a `break`, a turn count above MMR_B30C_STEPS (400000 loop heads: the original may run for ever on a list that loops) and more stores than the undo log holds. The C issues GTE instructions, so it declines (before the first one,
 * with the stores of the frame undone) while the PGXP engine is on and while the widescreen cull is engaged: the three `sxy_read_sites` of game.toml / game8.toml in it (0x8001EE30 .. 0x8001EE38, the mfc2 of SXY0 .. SXY2 in kind 17) read the
 * X of a screen word through the runtime's helper, which this C does not do. A call whose list ends before a polygon is processed is never declined for them. A declined call has undone every store and put the GTE words back (gte_mark / gte_undo). ---- */
#ifndef MMR_B30C_STEPS
#define MMR_B30C_STEPS 400000u
#endif

/* True where a load or store at `a` is an aligned word of RAM / scratchpad (b28c_ram) and does not touch the dead register saves at [sp, sp + 52). */
static int b30c_ok(uint32_t a, uint32_t sp)
{
    return b28c_ram(a) && a - sp >= 52u;
}

#define B30C_LW(dst, ea) do { uint32_t a_ = (ea); if (!b30c_ok(a_, sp)) goto fail; (dst) = lg->read_word(a_); } while (0)
#define B30C_SW(ea, v) do { uint32_t a_ = (ea); if (!b30c_ok(a_, sp) || g_b13_log_n >= MMR_B13_LOG_MAX) goto fail; lg->write_word(a_, (v)); } while (0)
#define B30C_STEP() do { if (++steps > MMR_B30C_STEPS) goto fail; } while (0)
#define B30C_GTE_START() do { if (!started) { if ((g->ws_cull && g->ws_cull()) || !gte_usable(g)) goto fail; started = 1; gte_mark(g); } } while (0)

int mmr_mesh_draw(const MmrGuest* g, uint32_t sp0, uint32_t a0_in, uint32_t a1_in, uint32_t a2_in, uint32_t a3_in, uint32_t t9_in)
{
    const MmrGuest* lg;
    uint32_t sp, steps = 0u, tgt = 0u, w_ = 0u;
    uint32_t at = 0u, v0 = 0u, v1 = 0u, a0 = a0_in, a1 = a1_in, a2 = a2_in, a3 = a3_in;
    uint32_t t0 = 0u, t1 = 0u, t2 = 0u, t3 = 0u, t4 = 0u, t5 = 0u, t7 = 0u, t8 = 0u, t9 = t9_in;
    uint32_t s0 = 0u, s1 = 0u, s2 = 0u, s3 = 0u, s4 = 0u, s5 = 0u, s6 = 0u, s7 = 0u, fp = 0u, gp = 0u;
    int started = 0;
    if ((sp0 & 3u) != 0u || add_overflows(sp0, (uint32_t)-112))
        return 0;
    sp = sp0 - 112u;                                   /* the frame of the original */
    if (!b28c_ram(sp) || !b28c_ram(sp + 48u))          /* the thirteen register saves would fault */
        return 0;
    lg = b15_logging_guest(g);

    a1 = a1 & 0xFu;   /* 8001EBFC */
    a1 = a1 << 22;   /* 8001EC00 */
    B30C_SW(sp + 92u, a1);   /* 8001EC04 */
    if (sub_overflows(0u, a2)) goto fail;
    t0 = 0u - a2;   /* 8001EC08 */
    t0 = t0 << 3;   /* 8001EC0C */
    B30C_SW(sp + 88u, t0);   /* 8001EC10 */
    /* 8001EC14 */ if ((int32_t)a3 < 0) {
        t0 = 0x02000000u;
        goto L_8001EC30;
    }
    t0 = 0x02000000u;   /* 8001EC18 */
    B30C_SW(sp + 108u, t0);   /* 8001EC1C */
    a3 = a3 << 16;   /* 8001EC20 */
    B30C_SW(sp + 104u, a3);   /* 8001EC24 */
    /* 8001EC28 */
    /* nop */
    goto L_8001EC38;
L_8001EC30:
    B30C_SW(sp + 108u, 0u);   /* 8001EC30 */
    B30C_SW(sp + 104u, 0u);   /* 8001EC34 */
L_8001EC38:
    t2 = 0x80060000u;   /* 8001EC38 */
    B30C_LW(t2, t2 + 19528u);   /* 8001EC3C */
    t0 = 0x80060000u;   /* 8001EC40 */
    B30C_LW(t0, t0 + 19532u);   /* 8001EC44 */
    t1 = 0x80060000u;   /* 8001EC48 */
    B30C_LW(t1, t1 + 19536u);   /* 8001EC4C */
    B30C_SW(sp + 96u, t0);   /* 8001EC50 */
    B30C_SW(sp + 100u, t1);   /* 8001EC54 */
    t4 = 0x00FF0000u;   /* 8001EC58 */
    at = 0xFFFFu;   /* 8001EC5C */
    t4 = t4 + at;   /* 8001EC60 */
    t0 = 0x80070000u;   /* 8001EC64 */
    B30C_LW(t0, t0 - 29952u);   /* 8001EC68 */
    t1 = 0x80070000u;   /* 8001EC6C */
    B30C_LW(t1, t1 - 29956u);   /* 8001EC70 */
    s7 = 0x00000000u;   /* 8001EC74 */
    at = 0xFFFFu;   /* 8001EC78 */
    s7 = s7 + at;   /* 8001EC7C */
    s0 = a0;   /* 8001EC80 */
    s6 = 0x00000000u;   /* 8001EC84 */
    s6 = s6 + 3000u;   /* 8001EC88 */
    B30C_LW(s1, s0 + 0u);   /* 8001EC8C */
L_8001EC90:
    B30C_STEP();
    s3 = 0x00000000u;   /* 8001EC90 */
    s2 = s1 >> 16;   /* 8001EC94 */
    s1 = s1 & s7;   /* 8001EC98 */
    /* 8001EC9C */ if (s1 == s7) {
        if (add_overflows(t0, s2)) goto fail;
        s3 = t0 + s2;
        goto L_8001FF1C;
    }
    if (add_overflows(t0, s2)) goto fail;
    s3 = t0 + s2;   /* 8001ECA0 */
    at = (int32_t)s3 < (int32_t)s6 ? 1u : 0u;   /* 8001ECA4 */
    /* 8001ECA8 */ if (at == 0u) {
        s3 = 0x80010000u;
        goto L_8001FF28;
    }
    s3 = 0x80010000u;   /* 8001ECAC */
    s3 = s3 | 0xEB44u;   /* 8001ECB0 */
    s1 = s1 << 2;   /* 8001ECB4 */
    if (add_overflows(s1, s3)) goto fail;
    s1 = s1 + s3;   /* 8001ECB8 */
    B30C_LW(s1, s1 + 0u);   /* 8001ECBC */
    t5 = 0u;   /* 8001ECC0 */
    /* 8001ECC4 */ tgt = s1;
    if (add_overflows(s0, 4u)) goto fail;
    s0 = s0 + 4u;
    switch (tgt) {
    case 0x8001ECCCu: goto L_8001ECCC;
    case 0x8001EDBCu: goto L_8001EDBC;
    case 0x8001EEFCu: goto L_8001EEFC;
    case 0x8001EFF8u: goto L_8001EFF8;
    case 0x8001F144u: goto L_8001F144;
    case 0x8001F254u: goto L_8001F254;
    case 0x8001F394u: goto L_8001F394;
    case 0x8001F4ECu: goto L_8001F4EC;
    case 0x8001F684u: goto L_8001F684;
    case 0x8001F764u: goto L_8001F764;
    case 0x8001F864u: goto L_8001F864;
    case 0x8001F954u: goto L_8001F954;
    case 0x8001FA90u: goto L_8001FA90;
    case 0x8001FB7Cu: goto L_8001FB7C;
    case 0x8001FC84u: goto L_8001FC84;
    case 0x8001FDC4u: goto L_8001FDC4;
    /* kinds 8 .. 15 and 24 .. 31: `break` at 0x8001FF18, the program stops */
    case 0x8001FF18u: goto fail;
    default: goto fail;
    }
L_8001ECCC:
    t5 = 0x04000000u;   /* 8001ECCC */
    B30C_LW(a0, s0 + 0u);   /* 8001ECD0 */
    B30C_LW(a1, s0 + 4u);   /* 8001ECD4 */
    B30C_LW(a2, s0 + 8u);   /* 8001ECD8 */
    B30C_LW(a3, s0 + 12u);   /* 8001ECDC */
    B30C_LW(v1, s0 + 16u);   /* 8001ECE0 */
L_8001ECE4:
    B30C_STEP();
    B30C_GTE_START();
    lg->gte_mtc2(0, a0);   /* 8001ECE4 */
    B30C_GTE_START();
    lg->gte_mtc2(1, a1);   /* 8001ECE8 */
    B30C_GTE_START();
    lg->gte_mtc2(2, a2);   /* 8001ECEC */
    B30C_GTE_START();
    lg->gte_mtc2(3, a3);   /* 8001ECF0 */
    B30C_GTE_START();
    lg->gte_mtc2(4, v1);   /* 8001ECF4 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 20u);
    lg->gte_mtc2(5, w_);   /* 8001ECF8 */
    s5 = a1 >> 16;   /* 8001ECFC */
    s4 = a3 >> 16;   /* 8001ED00 */
    B30C_LW(a0, s0 + 32u);   /* 8001ED04 */
    B30C_GTE_START();
    lg->gte_cop2(0x0280030u);   /* 8001ED08 */
    B30C_LW(a1, s0 + 36u);   /* 8001ED0C */
    B30C_LW(a2, s0 + 40u);   /* 8001ED10 */
    B30C_LW(a3, s0 + 44u);   /* 8001ED14 */
    B30C_GTE_START();
    lg->gte_cop2(0x1400006u);   /* 8001ED18 */
    s4 = s4 << 16;   /* 8001ED1C */
    s5 = s5 | s4;   /* 8001ED20 */
    B30C_LW(v1, s0 + 48u);   /* 8001ED24 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(24);   /* 8001ED28 */
    /* nop */   /* 8001ED2C */
    /* 8001ED30 */ if ((int32_t)s3 <= 0) {
        if (add_overflows(s2, (uint32_t)-1)) goto fail;
        s2 = s2 - 1u;
        goto L_8001EDAC;
    }
    if (add_overflows(s2, (uint32_t)-1)) goto fail;
    s2 = s2 - 1u;   /* 8001ED34 */
    B30C_GTE_START();
    lg->gte_cop2(0x158002Du);   /* 8001ED38 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(7);   /* 8001ED3C */
    B30C_LW(s4, sp + 88u);   /* 8001ED40 */
    t8 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001ED44 */
    /* 8001ED48 */ if (t8 != 0u) {
        s3 = (uint32_t)((int32_t)s3 >> 3);
        goto L_8001EDAC;
    }
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001ED4C */
    B30C_LW(t8, sp + 96u);   /* 8001ED50 */
    if (sub_overflows(s3, s4)) goto fail;
    s3 = s3 - s4;   /* 8001ED54 */
    if (add_overflows(s3, t8)) goto fail;
    s3 = s3 + t8;   /* 8001ED58 */
    B30C_LW(t8, sp + 100u);   /* 8001ED5C */
    /* nop */   /* 8001ED60 */
    s3 = s3 & t8;   /* 8001ED64 */
    if (add_overflows(t2, s3)) goto fail;
    t8 = t2 + s3;   /* 8001ED68 */
    B30C_LW(s4, t8 + 0u);   /* 8001ED6C */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 24u);
    lg->gte_mtc2(0, w_);   /* 8001ED70 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 28u);
    lg->gte_mtc2(1, w_);   /* 8001ED74 */
    B30C_GTE_START();
    lg->gte_mtc2(6, s5);   /* 8001ED78 */
    s5 = s4 & t4;   /* 8001ED7C */
    s5 = s5 | t5;   /* 8001ED80 */
    B30C_GTE_START();
    lg->gte_cop2(0x108041Bu);   /* 8001ED84 */
    B30C_SW(t1 + 0u, s5);   /* 8001ED88 */
    s3 = t1 & t4;   /* 8001ED8C */
    B30C_SW(t8 + 0u, s3);   /* 8001ED90 */
    B30C_GTE_START();
    B30C_SW(t1 + 8u, lg->gte_mfc2(12));   /* 8001ED94 */
    B30C_GTE_START();
    B30C_SW(t1 + 12u, lg->gte_mfc2(13));   /* 8001ED98 */
    B30C_GTE_START();
    B30C_SW(t1 + 16u, lg->gte_mfc2(14));   /* 8001ED9C */
    B30C_GTE_START();
    B30C_SW(t1 + 4u, lg->gte_mfc2(22));   /* 8001EDA0 */
    if (add_overflows(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001EDA4 */
    if (add_overflows(t1, 20u)) goto fail;
    t1 = t1 + 20u;   /* 8001EDA8 */
L_8001EDAC:
    /* 8001EDAC */ if ((int32_t)s2 > 0) {
        if (add_overflows(s0, 32u)) goto fail;
        s0 = s0 + 32u;
        goto L_8001ECE4;
    }
    if (add_overflows(s0, 32u)) goto fail;
    s0 = s0 + 32u;   /* 8001EDB0 */
    /* 8001EDB4 */
    s1 = a0;
    goto L_8001EC90;
L_8001EDBC:
    t5 = 0x07000000u;   /* 8001EDBC */
    B30C_LW(a0, s0 + 0u);   /* 8001EDC0 */
    B30C_LW(a1, s0 + 4u);   /* 8001EDC4 */
    B30C_LW(a2, s0 + 8u);   /* 8001EDC8 */
    B30C_LW(a3, s0 + 12u);   /* 8001EDCC */
L_8001EDD0:
    B30C_STEP();
    B30C_GTE_START();
    lg->gte_mtc2(0, a0);   /* 8001EDD0 */
    B30C_LW(s3, s0 + 16u);   /* 8001EDD4 */
    B30C_GTE_START();
    lg->gte_mtc2(1, a1);   /* 8001EDD8 */
    B30C_GTE_START();
    lg->gte_mtc2(2, a2);   /* 8001EDDC */
    B30C_GTE_START();
    lg->gte_mtc2(3, a3);   /* 8001EDE0 */
    B30C_GTE_START();
    lg->gte_mtc2(4, s3);   /* 8001EDE4 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 20u);
    lg->gte_mtc2(5, w_);   /* 8001EDE8 */
    /* nop */   /* 8001EDEC */
    t9 = a1 >> 16;   /* 8001EDF0 */
    B30C_GTE_START();
    lg->gte_cop2(0x0280030u);   /* 8001EDF4 */
    B30C_LW(a0, s0 + 44u);   /* 8001EDF8 */
    B30C_LW(a1, s0 + 48u);   /* 8001EDFC */
    B30C_LW(a2, s0 + 52u);   /* 8001EE00 */
    B30C_LW(a3, s0 + 56u);   /* 8001EE04 */
    B30C_GTE_START();
    lg->gte_cop2(0x1400006u);   /* 8001EE08 */
    B30C_LW(t8, s0 + 40u);   /* 8001EE0C */
    B30C_LW(s4, sp + 104u);   /* 8001EE10 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(24);   /* 8001EE14 */
    t8 = t8 | s4;   /* 8001EE18 */
    /* 8001EE1C */ if ((int32_t)s3 <= 0) {
        if (add_overflows(s2, (uint32_t)-1)) goto fail;
        s2 = s2 - 1u;
        goto L_8001EEEC;
    }
    if (add_overflows(s2, (uint32_t)-1)) goto fail;
    s2 = s2 - 1u;   /* 8001EE20 */
    B30C_GTE_START();
    B30C_SW(t1 + 8u, lg->gte_mfc2(12));   /* 8001EE24 */
    B30C_GTE_START();
    B30C_SW(t1 + 16u, lg->gte_mfc2(13));   /* 8001EE28 */
    B30C_GTE_START();
    B30C_SW(t1 + 24u, lg->gte_mfc2(14));   /* 8001EE2C */
    B30C_GTE_START();
    v0 = lg->gte_mfc2(12);   /* 8001EE30 */
    B30C_GTE_START();
    s4 = lg->gte_mfc2(13);   /* 8001EE34 */
    B30C_GTE_START();
    s5 = lg->gte_mfc2(14);   /* 8001EE38 */
    v0 = v0 & s4;   /* 8001EE3C */
    v0 = v0 & s5;   /* 8001EE40 */
    s4 = 0xF3000000u;   /* 8001EE44 */
    s4 = s4 | 0x8600u;   /* 8001EE48 */
    v0 = v0 & s4;   /* 8001EE4C */
    /* 8001EE50 */ if (v0 != 0u) {
        B30C_GTE_START();
        lg->gte_cop2(0x158002Du);
        goto L_8001EEEC;
    }
    B30C_GTE_START();
    lg->gte_cop2(0x158002Du);   /* 8001EE54 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(7);   /* 8001EE58 */
    B30C_LW(v0, sp + 88u);   /* 8001EE5C */
    s5 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001EE60 */
    /* 8001EE64 */ if (s5 != 0u) {
        B30C_GTE_START();
        B30C_LW(w_, s0 + 24u);
        lg->gte_mtc2(0, w_);
        goto L_8001EEEC;
    }
    B30C_GTE_START();
    B30C_LW(w_, s0 + 24u);
    lg->gte_mtc2(0, w_);   /* 8001EE68 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 28u);
    lg->gte_mtc2(1, w_);   /* 8001EE6C */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 32u);
    lg->gte_mtc2(6, w_);   /* 8001EE70 */
    /* nop */   /* 8001EE74 */
    /* nop */   /* 8001EE78 */
    B30C_GTE_START();
    lg->gte_cop2(0x108041Bu);   /* 8001EE7C */
    B30C_LW(s5, s0 + 36u);   /* 8001EE80 */
    B30C_LW(s4, sp + 92u);   /* 8001EE84 */
    B30C_SW(t1 + 20u, t8);   /* 8001EE88 */
    if (add_overflows(s5, s4)) goto fail;
    s5 = s5 + s4;   /* 8001EE8C */
    B30C_SW(t1 + 12u, s5);   /* 8001EE90 */
    B30C_SW(t1 + 28u, t9);   /* 8001EE94 */
    B30C_GTE_START();
    t9 = lg->gte_mfc2(22);   /* 8001EE98 */
    B30C_LW(t8, sp + 108u);   /* 8001EE9C */
    /* nop */   /* 8001EEA0 */
    t9 = t9 | t8;   /* 8001EEA4 */
    B30C_SW(t1 + 4u, t9);   /* 8001EEA8 */
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001EEAC */
    B30C_LW(t8, sp + 96u);   /* 8001EEB0 */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001EEB4 */
    if (add_overflows(s3, t8)) goto fail;
    s3 = s3 + t8;   /* 8001EEB8 */
    B30C_LW(t8, sp + 100u);   /* 8001EEBC */
    /* nop */   /* 8001EEC0 */
    s3 = s3 & t8;   /* 8001EEC4 */
    if (add_overflows(t2, s3)) goto fail;
    t8 = t2 + s3;   /* 8001EEC8 */
    B30C_LW(s4, t8 + 0u);   /* 8001EECC */
    if (add_overflows(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001EED0 */
    s5 = s4 & t4;   /* 8001EED4 */
    s5 = s5 | t5;   /* 8001EED8 */
    B30C_SW(t1 + 0u, s5);   /* 8001EEDC */
    s5 = t1 & t4;   /* 8001EEE0 */
    B30C_SW(t8 + 0u, s5);   /* 8001EEE4 */
    if (add_overflows(t1, 32u)) goto fail;
    t1 = t1 + 32u;   /* 8001EEE8 */
L_8001EEEC:
    /* 8001EEEC */ if ((int32_t)s2 > 0) {
        if (add_overflows(s0, 44u)) goto fail;
        s0 = s0 + 44u;
        goto L_8001EDD0;
    }
    if (add_overflows(s0, 44u)) goto fail;
    s0 = s0 + 44u;   /* 8001EEF0 */
    /* 8001EEF4 */
    s1 = a0;
    goto L_8001EC90;
L_8001EEFC:
    t5 = 0x05000000u;   /* 8001EEFC */
    B30C_LW(a0, s0 + 0u);   /* 8001EF00 */
    B30C_LW(a1, s0 + 4u);   /* 8001EF04 */
    B30C_LW(a2, s0 + 8u);   /* 8001EF08 */
    B30C_LW(a3, s0 + 12u);   /* 8001EF0C */
    B30C_GTE_START();
    lg->gte_mtc2(0, a0);   /* 8001EF10 */
    B30C_LW(s3, s0 + 16u);   /* 8001EF14 */
    B30C_GTE_START();
    lg->gte_mtc2(1, a1);   /* 8001EF18 */
    B30C_GTE_START();
    lg->gte_mtc2(2, a2);   /* 8001EF1C */
    B30C_GTE_START();
    lg->gte_mtc2(3, a3);   /* 8001EF20 */
    B30C_GTE_START();
    lg->gte_mtc2(4, s3);   /* 8001EF24 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 20u);
    lg->gte_mtc2(5, w_);   /* 8001EF28 */
    s4 = a1 >> 16;   /* 8001EF2C */
    t8 = a3 >> 16;   /* 8001EF30 */
    B30C_GTE_START();
    lg->gte_cop2(0x0280030u);   /* 8001EF34 */
    B30C_LW(a0, s0 + 40u);   /* 8001EF38 */
    B30C_LW(a1, s0 + 44u);   /* 8001EF3C */
    B30C_LW(a2, s0 + 48u);   /* 8001EF40 */
    B30C_LW(a3, s0 + 52u);   /* 8001EF44 */
    B30C_GTE_START();
    lg->gte_cop2(0x1400006u);   /* 8001EF48 */
    /* nop */   /* 8001EF4C */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(24);   /* 8001EF50 */
    /* nop */   /* 8001EF54 */
    /* 8001EF58 */ if ((int32_t)s3 <= 0) {
        if (add_overflows(s2, (uint32_t)-1)) goto fail;
        s2 = s2 - 1u;
        goto L_8001EFE8;
    }
    if (add_overflows(s2, (uint32_t)-1)) goto fail;
    s2 = s2 - 1u;   /* 8001EF5C */
    B30C_GTE_START();
    B30C_SW(t1 + 8u, lg->gte_mfc2(12));   /* 8001EF60 */
    B30C_GTE_START();
    B30C_SW(t1 + 12u, lg->gte_mfc2(13));   /* 8001EF64 */
    B30C_GTE_START();
    B30C_SW(t1 + 16u, lg->gte_mfc2(14));   /* 8001EF68 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 24u);
    lg->gte_mtc2(0, w_);   /* 8001EF6C */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 28u);
    lg->gte_mtc2(1, w_);   /* 8001EF70 */
    t8 = t8 << 16;   /* 8001EF74 */
    s4 = s4 | t8;   /* 8001EF78 */
    B30C_GTE_START();
    lg->gte_cop2(0x0180001u);   /* 8001EF7C */
    B30C_GTE_START();
    lg->gte_cop2(0x168002Eu);   /* 8001EF80 */
    B30C_GTE_START();
    lg->gte_mtc2(6, s4);   /* 8001EF84 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(7);   /* 8001EF88 */
    B30C_LW(v0, sp + 88u);   /* 8001EF8C */
    s5 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001EF90 */
    /* 8001EF94 */ if (s5 != 0u) {
        B30C_GTE_START();
        B30C_LW(w_, s0 + 24u);
        lg->gte_mtc2(0, w_);
        goto L_8001EFE8;
    }
    B30C_GTE_START();
    B30C_LW(w_, s0 + 24u);
    lg->gte_mtc2(0, w_);   /* 8001EF98 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 28u);
    lg->gte_mtc2(1, w_);   /* 8001EF9C */
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001EFA0 */
    B30C_LW(t8, sp + 96u);   /* 8001EFA4 */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001EFA8 */
    if (add_overflows(s3, t8)) goto fail;
    s3 = s3 + t8;   /* 8001EFAC */
    B30C_LW(t8, sp + 100u);   /* 8001EFB0 */
    B30C_GTE_START();
    lg->gte_cop2(0x108041Bu);   /* 8001EFB4 */
    s3 = s3 & t8;   /* 8001EFB8 */
    if (add_overflows(t2, s3)) goto fail;
    t8 = t2 + s3;   /* 8001EFBC */
    B30C_LW(s4, t8 + 0u);   /* 8001EFC0 */
    if (add_overflows(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001EFC4 */
    s5 = s4 & t4;   /* 8001EFC8 */
    s5 = s5 | t5;   /* 8001EFCC */
    B30C_SW(t1 + 0u, s5);   /* 8001EFD0 */
    s5 = t1 & t4;   /* 8001EFD4 */
    B30C_SW(t8 + 0u, s5);   /* 8001EFD8 */
    B30C_GTE_START();
    B30C_SW(t1 + 20u, lg->gte_mfc2(14));   /* 8001EFDC */
    B30C_GTE_START();
    B30C_SW(t1 + 4u, lg->gte_mfc2(22));   /* 8001EFE0 */
    if (add_overflows(t1, 24u)) goto fail;
    t1 = t1 + 24u;   /* 8001EFE4 */
L_8001EFE8:
    /* 8001EFE8 */ if ((int32_t)s2 > 0) {
        if (add_overflows(s0, 40u)) goto fail;
        s0 = s0 + 40u;
        goto L_8001F878;
    }
    if (add_overflows(s0, 40u)) goto fail;
    s0 = s0 + 40u;   /* 8001EFEC */
    /* 8001EFF0 */
    s1 = a0;
    goto L_8001EC90;
L_8001EFF8:
    t5 = 0x09000000u;   /* 8001EFF8 */
    B30C_LW(a0, s0 + 0u);   /* 8001EFFC */
    B30C_LW(a1, s0 + 4u);   /* 8001F000 */
    B30C_LW(a2, s0 + 8u);   /* 8001F004 */
    B30C_LW(a3, s0 + 12u);   /* 8001F008 */
L_8001F00C:
    B30C_STEP();
    B30C_GTE_START();
    lg->gte_mtc2(0, a0);   /* 8001F00C */
    B30C_GTE_START();
    lg->gte_mtc2(1, a1);   /* 8001F010 */
    B30C_GTE_START();
    lg->gte_mtc2(2, a2);   /* 8001F014 */
    B30C_GTE_START();
    lg->gte_mtc2(3, a3);   /* 8001F018 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 16u);
    lg->gte_mtc2(4, w_);   /* 8001F01C */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 20u);
    lg->gte_mtc2(5, w_);   /* 8001F020 */
    t9 = a1 >> 16;   /* 8001F024 */
    v1 = a3 >> 16;   /* 8001F028 */
    B30C_GTE_START();
    lg->gte_cop2(0x0280030u);   /* 8001F02C */
    B30C_LW(a0, s0 + 52u);   /* 8001F030 */
    B30C_LW(a1, s0 + 56u);   /* 8001F034 */
    B30C_LW(a2, s0 + 60u);   /* 8001F038 */
    B30C_LW(a3, s0 + 64u);   /* 8001F03C */
    if (add_overflows(s2, (uint32_t)-1)) goto fail;
    s2 = s2 - 1u;   /* 8001F040 */
    B30C_GTE_START();
    lg->gte_cop2(0x1400006u);   /* 8001F044 */
    /* nop */   /* 8001F048 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(24);   /* 8001F04C */
    /* nop */   /* 8001F050 */
    /* 8001F054 */ if ((int32_t)s3 <= 0) {
        B30C_GTE_START();
        B30C_SW(t1 + 8u, lg->gte_mfc2(12));
        goto L_8001F110;
    }
    B30C_GTE_START();
    B30C_SW(t1 + 8u, lg->gte_mfc2(12));   /* 8001F058 */
    B30C_GTE_START();
    B30C_SW(t1 + 16u, lg->gte_mfc2(13));   /* 8001F05C */
    B30C_GTE_START();
    B30C_SW(t1 + 24u, lg->gte_mfc2(14));   /* 8001F060 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 24u);
    lg->gte_mtc2(0, w_);   /* 8001F064 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 28u);
    lg->gte_mtc2(1, w_);   /* 8001F068 */
    B30C_LW(s4, s0 + 40u);   /* 8001F06C */
    B30C_LW(s5, sp + 108u);   /* 8001F070 */
    B30C_GTE_START();
    lg->gte_cop2(0x0180001u);   /* 8001F074 */
    s4 = s4 | s5;   /* 8001F078 */
    B30C_SW(t1 + 36u, v1);   /* 8001F07C */
    B30C_LW(s5, s0 + 44u);   /* 8001F080 */
    B30C_LW(t8, s0 + 48u);   /* 8001F084 */
    B30C_LW(t9, sp + 104u);   /* 8001F088 */
    B30C_GTE_START();
    lg->gte_cop2(0x168002Eu);   /* 8001F08C */
    t8 = t8 | t9;   /* 8001F090 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(7);   /* 8001F094 */
    B30C_LW(v0, sp + 88u);   /* 8001F098 */
    v1 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001F09C */
    /* 8001F0A0 */ if (v1 != 0u) {
        s3 = (uint32_t)((int32_t)s3 >> 3);
        goto L_8001F110;
    }
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001F0A4 */
    B30C_LW(v1, sp + 96u);   /* 8001F0A8 */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001F0AC */
    if (add_overflows(s3, v1)) goto fail;
    s3 = s3 + v1;   /* 8001F0B0 */
    B30C_LW(v1, sp + 100u);   /* 8001F0B4 */
    /* nop */   /* 8001F0B8 */
    s3 = s3 & v1;   /* 8001F0BC */
    if (add_overflows(t2, s3)) goto fail;
    v1 = t2 + s3;   /* 8001F0C0 */
    B30C_LW(v0, sp + 92u);   /* 8001F0C4 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 32u);
    lg->gte_mtc2(0, w_);   /* 8001F0C8 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 36u);
    lg->gte_mtc2(1, w_);   /* 8001F0CC */
    B30C_GTE_START();
    lg->gte_mtc2(6, s4);   /* 8001F0D0 */
    if (add_overflows(s5, v0)) goto fail;
    s5 = s5 + v0;   /* 8001F0D4 */
    B30C_LW(v0, v1 + 0u);   /* 8001F0D8 */
    B30C_GTE_START();
    B30C_SW(t1 + 32u, lg->gte_mfc2(14));   /* 8001F0DC */
    B30C_SW(t1 + 12u, s5);   /* 8001F0E0 */
    B30C_GTE_START();
    lg->gte_cop2(0x108041Bu);   /* 8001F0E4 */
    B30C_SW(t1 + 20u, t8);   /* 8001F0E8 */
    B30C_SW(t1 + 28u, t9);   /* 8001F0EC */
    s5 = v0 & t4;   /* 8001F0F0 */
    s5 = s5 | t5;   /* 8001F0F4 */
    B30C_SW(t1 + 0u, s5);   /* 8001F0F8 */
    s5 = t1 & t4;   /* 8001F0FC */
    B30C_SW(v1 + 0u, s5);   /* 8001F100 */
    B30C_GTE_START();
    B30C_SW(t1 + 4u, lg->gte_mfc2(22));   /* 8001F104 */
    if (add_overflows(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001F108 */
    if (add_overflows(t1, 40u)) goto fail;
    t1 = t1 + 40u;   /* 8001F10C */
L_8001F110:
    /* 8001F110 */ if ((int32_t)s2 > 0) {
        if (add_overflows(s0, 52u)) goto fail;
        s0 = s0 + 52u;
        goto L_8001F00C;
    }
    if (add_overflows(s0, 52u)) goto fail;
    s0 = s0 + 52u;   /* 8001F114 */
    /* 8001F118 */
    s1 = a0;
    goto L_8001EC90;

L_8001F144:
    t5 = 0x06000000u;   /* 8001F144 */
    B30C_LW(a0, s0 + 0u);   /* 8001F148 */
    B30C_LW(a1, s0 + 4u);   /* 8001F14C */
    B30C_LW(a2, s0 + 8u);   /* 8001F150 */
    B30C_LW(a3, s0 + 12u);   /* 8001F154 */
    B30C_LW(v1, s0 + 16u);   /* 8001F158 */
L_8001F15C:
    B30C_STEP();
    B30C_GTE_START();
    lg->gte_mtc2(0, a0);   /* 8001F15C */
    B30C_GTE_START();
    lg->gte_mtc2(1, a1);   /* 8001F160 */
    B30C_GTE_START();
    lg->gte_mtc2(2, a2);   /* 8001F164 */
    B30C_GTE_START();
    lg->gte_mtc2(3, a3);   /* 8001F168 */
    B30C_GTE_START();
    lg->gte_mtc2(4, v1);   /* 8001F16C */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 20u);
    lg->gte_mtc2(5, w_);   /* 8001F170 */
    B30C_LW(a0, s0 + 56u);   /* 8001F174 */
    t9 = a1 >> 16;   /* 8001F178 */
    s4 = a3 >> 16;   /* 8001F17C */
    B30C_GTE_START();
    lg->gte_cop2(0x0280030u);   /* 8001F180 */
    s4 = s4 << 16;   /* 8001F184 */
    B30C_LW(a1, s0 + 60u);   /* 8001F188 */
    B30C_LW(a2, s0 + 64u);   /* 8001F18C */
    B30C_LW(a3, s0 + 68u);   /* 8001F190 */
    B30C_GTE_START();
    lg->gte_cop2(0x1400006u);   /* 8001F194 */
    B30C_LW(s5, s0 + 48u);   /* 8001F198 */
    B30C_LW(v1, s0 + 72u);   /* 8001F19C */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(24);   /* 8001F1A0 */
    t9 = t9 | s4;   /* 8001F1A4 */
    /* 8001F1A8 */ if ((int32_t)s3 <= 0) {
        if (add_overflows(s2, (uint32_t)-1)) goto fail;
        s2 = s2 - 1u;
        goto L_8001F244;
    }
    if (add_overflows(s2, (uint32_t)-1)) goto fail;
    s2 = s2 - 1u;   /* 8001F1AC */
    B30C_GTE_START();
    lg->gte_cop2(0x158002Du);   /* 8001F1B0 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(7);   /* 8001F1B4 */
    B30C_LW(s4, sp + 88u);   /* 8001F1B8 */
    t8 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001F1BC */
    /* 8001F1C0 */ if (t8 != 0u) {
        B30C_GTE_START();
        B30C_LW(w_, s0 + 24u);
        lg->gte_mtc2(0, w_);
        goto L_8001F244;
    }
    B30C_GTE_START();
    B30C_LW(w_, s0 + 24u);
    lg->gte_mtc2(0, w_);   /* 8001F1C4 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 28u);
    lg->gte_mtc2(1, w_);   /* 8001F1C8 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 32u);
    lg->gte_mtc2(2, w_);   /* 8001F1CC */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 36u);
    lg->gte_mtc2(3, w_);   /* 8001F1D0 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 40u);
    lg->gte_mtc2(4, w_);   /* 8001F1D4 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 44u);
    lg->gte_mtc2(5, w_);   /* 8001F1D8 */
    B30C_GTE_START();
    lg->gte_mtc2(6, s5);   /* 8001F1DC */
    /* nop */   /* 8001F1E0 */
    /* nop */   /* 8001F1E4 */
    B30C_GTE_START();
    lg->gte_cop2(0x118043Fu);   /* 8001F1E8 */
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001F1EC */
    B30C_LW(t8, sp + 96u);   /* 8001F1F0 */
    if (sub_overflows(s3, s4)) goto fail;
    s3 = s3 - s4;   /* 8001F1F4 */
    if (add_overflows(s3, t8)) goto fail;
    s3 = s3 + t8;   /* 8001F1F8 */
    B30C_LW(t8, sp + 100u);   /* 8001F1FC */
    /* nop */   /* 8001F200 */
    s3 = s3 & t8;   /* 8001F204 */
    if (add_overflows(t2, s3)) goto fail;
    t8 = t2 + s3;   /* 8001F208 */
    B30C_LW(s4, t8 + 0u);   /* 8001F20C */
    B30C_GTE_START();
    B30C_SW(t1 + 8u, lg->gte_mfc2(12));   /* 8001F210 */
    B30C_GTE_START();
    B30C_SW(t1 + 16u, lg->gte_mfc2(13));   /* 8001F214 */
    B30C_GTE_START();
    B30C_SW(t1 + 24u, lg->gte_mfc2(14));   /* 8001F218 */
    s5 = s4 & t4;   /* 8001F21C */
    s5 = s5 | t5;   /* 8001F220 */
    B30C_SW(t1 + 0u, s5);   /* 8001F224 */
    s3 = t1 & t4;   /* 8001F228 */
    B30C_SW(t8 + 0u, s3);   /* 8001F22C */
    B30C_GTE_START();
    B30C_SW(t1 + 4u, lg->gte_mfc2(20));   /* 8001F230 */
    B30C_GTE_START();
    B30C_SW(t1 + 12u, lg->gte_mfc2(21));   /* 8001F234 */
    B30C_GTE_START();
    B30C_SW(t1 + 20u, lg->gte_mfc2(22));   /* 8001F238 */
    if (add_overflows(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001F23C */
    if (add_overflows(t1, 28u)) goto fail;
    t1 = t1 + 28u;   /* 8001F240 */
L_8001F244:
    /* 8001F244 */ if ((int32_t)s2 > 0) {
        if (add_overflows(s0, 56u)) goto fail;
        s0 = s0 + 56u;
        goto L_8001F15C;
    }
    if (add_overflows(s0, 56u)) goto fail;
    s0 = s0 + 56u;   /* 8001F248 */
    /* 8001F24C */
    s1 = a0;
    goto L_8001EC90;
L_8001F254:
    t5 = 0x08000000u;   /* 8001F254 */
    B30C_LW(a0, s0 + 0u);   /* 8001F258 */
    B30C_LW(a1, s0 + 4u);   /* 8001F25C */
    B30C_LW(a2, s0 + 8u);   /* 8001F260 */
    B30C_LW(a3, s0 + 12u);   /* 8001F264 */
L_8001F268:
    B30C_STEP();
    B30C_GTE_START();
    lg->gte_mtc2(0, a0);   /* 8001F268 */
    B30C_LW(s3, s0 + 16u);   /* 8001F26C */
    B30C_GTE_START();
    lg->gte_mtc2(1, a1);   /* 8001F270 */
    B30C_GTE_START();
    lg->gte_mtc2(2, a2);   /* 8001F274 */
    B30C_GTE_START();
    lg->gte_mtc2(3, a3);   /* 8001F278 */
    B30C_GTE_START();
    lg->gte_mtc2(4, s3);   /* 8001F27C */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 20u);
    lg->gte_mtc2(5, w_);   /* 8001F280 */
    t9 = a1 >> 16;   /* 8001F284 */
    s4 = a3 >> 16;   /* 8001F288 */
    B30C_GTE_START();
    lg->gte_cop2(0x0280030u);   /* 8001F28C */
    B30C_LW(a0, s0 + 76u);   /* 8001F290 */
    B30C_LW(a1, s0 + 80u);   /* 8001F294 */
    B30C_LW(a2, s0 + 84u);   /* 8001F298 */
    B30C_LW(a3, s0 + 88u);   /* 8001F29C */
    B30C_GTE_START();
    lg->gte_cop2(0x1400006u);   /* 8001F2A0 */
    s4 = s4 << 16;   /* 8001F2A4 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(24);   /* 8001F2A8 */
    t9 = t9 | s4;   /* 8001F2AC */
    /* 8001F2B0 */ if ((int32_t)s3 <= 0) {
        if (add_overflows(s2, (uint32_t)-1)) goto fail;
        s2 = s2 - 1u;
        goto L_8001F384;
    }
    if (add_overflows(s2, (uint32_t)-1)) goto fail;
    s2 = s2 - 1u;   /* 8001F2B4 */
    B30C_GTE_START();
    B30C_SW(t1 + 8u, lg->gte_mfc2(12));   /* 8001F2B8 */
    B30C_GTE_START();
    B30C_SW(t1 + 16u, lg->gte_mfc2(13));   /* 8001F2BC */
    B30C_GTE_START();
    B30C_SW(t1 + 24u, lg->gte_mfc2(14));   /* 8001F2C0 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 24u);
    lg->gte_mtc2(0, w_);   /* 8001F2C4 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 28u);
    lg->gte_mtc2(1, w_);   /* 8001F2C8 */
    /* nop */   /* 8001F2CC */
    /* nop */   /* 8001F2D0 */
    B30C_GTE_START();
    lg->gte_cop2(0x0180001u);   /* 8001F2D4 */
    B30C_GTE_START();
    lg->gte_cop2(0x168002Eu);   /* 8001F2D8 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(7);   /* 8001F2DC */
    B30C_LW(v0, sp + 88u);   /* 8001F2E0 */
    s5 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001F2E4 */
    /* 8001F2E8 */ if (s5 != 0u) {
        B30C_GTE_START();
        B30C_SW(t1 + 32u, lg->gte_mfc2(14));
        goto L_8001F384;
    }
    B30C_GTE_START();
    B30C_SW(t1 + 32u, lg->gte_mfc2(14));   /* 8001F2EC */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 32u);
    lg->gte_mtc2(0, w_);   /* 8001F2F0 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 36u);
    lg->gte_mtc2(1, w_);   /* 8001F2F4 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 64u);
    lg->gte_mtc2(6, w_);   /* 8001F2F8 */
    /* nop */   /* 8001F2FC */
    /* nop */   /* 8001F300 */
    B30C_GTE_START();
    lg->gte_cop2(0x108041Bu);   /* 8001F304 */
    B30C_GTE_START();
    B30C_SW(t1 + 4u, lg->gte_mfc2(22));   /* 8001F308 */
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001F30C */
    B30C_LW(t8, sp + 96u);   /* 8001F310 */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001F314 */
    if (add_overflows(s3, t8)) goto fail;
    s3 = s3 + t8;   /* 8001F318 */
    B30C_LW(t8, sp + 100u);   /* 8001F31C */
    /* nop */   /* 8001F320 */
    s3 = s3 & t8;   /* 8001F324 */
    if (add_overflows(t2, s3)) goto fail;
    t8 = t2 + s3;   /* 8001F328 */
    B30C_LW(s4, t8 + 0u);   /* 8001F32C */
    if (add_overflows(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001F330 */
    s5 = s4 & t4;   /* 8001F334 */
    s5 = s5 | t5;   /* 8001F338 */
    B30C_SW(t1 + 0u, s5);   /* 8001F33C */
    s5 = t1 & t4;   /* 8001F340 */
    B30C_SW(t8 + 0u, s5);   /* 8001F344 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 48u);
    lg->gte_mtc2(0, w_);   /* 8001F348 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 52u);
    lg->gte_mtc2(1, w_);   /* 8001F34C */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 72u);
    lg->gte_mtc2(6, w_);   /* 8001F350 */
    /* nop */   /* 8001F354 */
    /* nop */   /* 8001F358 */
    B30C_GTE_START();
    lg->gte_cop2(0x108041Bu);   /* 8001F35C */
    B30C_GTE_START();
    B30C_SW(t1 + 20u, lg->gte_mfc2(22));   /* 8001F360 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 56u);
    lg->gte_mtc2(0, w_);   /* 8001F364 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 60u);
    lg->gte_mtc2(1, w_);   /* 8001F368 */
    B30C_GTE_START();
    lg->gte_mtc2(6, t9);   /* 8001F36C */
    /* nop */   /* 8001F370 */
    /* nop */   /* 8001F374 */
    B30C_GTE_START();
    lg->gte_cop2(0x108041Bu);   /* 8001F378 */
    B30C_GTE_START();
    B30C_SW(t1 + 28u, lg->gte_mfc2(22));   /* 8001F37C */
    if (add_overflows(t1, 36u)) goto fail;
    t1 = t1 + 36u;   /* 8001F380 */
L_8001F384:
    /* 8001F384 */ if ((int32_t)s2 > 0) {
        if (add_overflows(s0, 52u)) goto fail;
        s0 = s0 + 52u;
        goto L_8001F268;
    }
    if (add_overflows(s0, 52u)) goto fail;
    s0 = s0 + 52u;   /* 8001F388 */
    /* 8001F38C */
    s1 = a0;
    goto L_8001EC90;
L_8001F394:
    t5 = 0x09000000u;   /* 8001F394 */
    B30C_LW(a0, s0 + 0u);   /* 8001F398 */
    B30C_LW(a1, s0 + 4u);   /* 8001F39C */
    B30C_LW(a2, s0 + 8u);   /* 8001F3A0 */
    B30C_LW(a3, s0 + 12u);   /* 8001F3A4 */
    B30C_LW(fp, s0 + 16u);   /* 8001F3A8 */
    B30C_LW(gp, s0 + 20u);   /* 8001F3AC */
L_8001F3B0:
    B30C_STEP();
    B30C_GTE_START();
    lg->gte_mtc2(0, a0);   /* 8001F3B0 */
    B30C_GTE_START();
    lg->gte_mtc2(1, a1);   /* 8001F3B4 */
    B30C_GTE_START();
    lg->gte_mtc2(2, a2);   /* 8001F3B8 */
    B30C_GTE_START();
    lg->gte_mtc2(3, a3);   /* 8001F3BC */
    B30C_GTE_START();
    lg->gte_mtc2(4, fp);   /* 8001F3C0 */
    B30C_GTE_START();
    lg->gte_mtc2(5, gp);   /* 8001F3C4 */
    t9 = a1 >> 16;   /* 8001F3C8 */
    if (add_overflows(s2, (uint32_t)-1)) goto fail;
    s2 = s2 - 1u;   /* 8001F3CC */
    B30C_GTE_START();
    lg->gte_cop2(0x0280030u);   /* 8001F3D0 */
    B30C_LW(a0, s0 + 68u);   /* 8001F3D4 */
    B30C_LW(a1, s0 + 72u);   /* 8001F3D8 */
    B30C_LW(a2, s0 + 76u);   /* 8001F3DC */
    B30C_LW(a3, s0 + 80u);   /* 8001F3E0 */
    B30C_LW(fp, s0 + 84u);   /* 8001F3E4 */
    B30C_GTE_START();
    lg->gte_cop2(0x1400006u);   /* 8001F3E8 */
    B30C_LW(gp, s0 + 88u);   /* 8001F3EC */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(24);   /* 8001F3F0 */
    B30C_GTE_START();
    lg->gte_cop2(0x158002Du);   /* 8001F3F4 */
    /* 8001F3F8 */ if ((int32_t)s3 <= 0) {
        /* nop */
        goto L_8001F4B4;
    }
    /* nop */   /* 8001F3FC */
    B30C_LW(v0, sp + 88u);   /* 8001F400 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(7);   /* 8001F404 */
    B30C_GTE_START();
    B30C_SW(t1 + 8u, lg->gte_mfc2(12));   /* 8001F408 */
    B30C_GTE_START();
    B30C_SW(t1 + 20u, lg->gte_mfc2(13));   /* 8001F40C */
    B30C_GTE_START();
    B30C_SW(t1 + 32u, lg->gte_mfc2(14));   /* 8001F410 */
    s5 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001F414 */
    /* 8001F418 */ if (s5 != 0u) {
        B30C_GTE_START();
        B30C_LW(w_, s0 + 24u);
        lg->gte_mtc2(0, w_);
        goto L_8001F4B4;
    }
    B30C_GTE_START();
    B30C_LW(w_, s0 + 24u);
    lg->gte_mtc2(0, w_);   /* 8001F41C */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 28u);
    lg->gte_mtc2(1, w_);   /* 8001F420 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 32u);
    lg->gte_mtc2(2, w_);   /* 8001F424 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 36u);
    lg->gte_mtc2(3, w_);   /* 8001F428 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 40u);
    lg->gte_mtc2(4, w_);   /* 8001F42C */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 44u);
    lg->gte_mtc2(5, w_);   /* 8001F430 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 48u);
    lg->gte_mtc2(6, w_);   /* 8001F434 */
    B30C_LW(s5, s0 + 60u);   /* 8001F438 */
    B30C_LW(t8, s0 + 64u);   /* 8001F43C */
    B30C_GTE_START();
    lg->gte_cop2(0x118043Fu);   /* 8001F440 */
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001F444 */
    B30C_LW(v1, sp + 96u);   /* 8001F448 */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001F44C */
    if (add_overflows(s3, v1)) goto fail;
    s3 = s3 + v1;   /* 8001F450 */
    B30C_LW(v1, sp + 100u);   /* 8001F454 */
    B30C_LW(v0, sp + 92u);   /* 8001F458 */
    s3 = s3 & v1;   /* 8001F45C */
    if (add_overflows(t2, s3)) goto fail;
    v1 = t2 + s3;   /* 8001F460 */
    if (add_overflows(s5, v0)) goto fail;
    s5 = s5 + v0;   /* 8001F464 */
    B30C_LW(s3, sp + 104u);   /* 8001F468 */
    B30C_LW(v0, v1 + 0u);   /* 8001F46C */
    t8 = t8 | s3;   /* 8001F470 */
    B30C_SW(t1 + 12u, s5);   /* 8001F474 */
    B30C_SW(t1 + 24u, t8);   /* 8001F478 */
    B30C_SW(t1 + 36u, t9);   /* 8001F47C */
    s5 = v0 & t4;   /* 8001F480 */
    s5 = s5 | t5;   /* 8001F484 */
    B30C_SW(t1 + 0u, s5);   /* 8001F488 */
    s5 = t1 & t4;   /* 8001F48C */
    B30C_SW(v1 + 0u, s5);   /* 8001F490 */
    B30C_GTE_START();
    t8 = lg->gte_mfc2(20);   /* 8001F494 */
    B30C_LW(t9, sp + 108u);   /* 8001F498 */
    B30C_GTE_START();
    B30C_SW(t1 + 16u, lg->gte_mfc2(21));   /* 8001F49C */
    B30C_GTE_START();
    B30C_SW(t1 + 28u, lg->gte_mfc2(22));   /* 8001F4A0 */
    t9 = t9 | t8;   /* 8001F4A4 */
    B30C_SW(t1 + 4u, t9);   /* 8001F4A8 */
    if (add_overflows(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001F4AC */
    if (add_overflows(t1, 40u)) goto fail;
    t1 = t1 + 40u;   /* 8001F4B0 */
L_8001F4B4:
    /* 8001F4B4 */ if ((int32_t)s2 > 0) {
        if (add_overflows(s0, 68u)) goto fail;
        s0 = s0 + 68u;
        goto L_8001F3B0;
    }
    if (add_overflows(s0, 68u)) goto fail;
    s0 = s0 + 68u;   /* 8001F4B8 */
    /* 8001F4BC */
    s1 = a0;
    goto L_8001EC90;

L_8001F4EC:
    t5 = 0x0C000000u;   /* 8001F4EC */
    B30C_LW(a0, s0 + 0u);   /* 8001F4F0 */
    B30C_LW(a1, s0 + 4u);   /* 8001F4F4 */
    B30C_LW(a2, s0 + 8u);   /* 8001F4F8 */
    B30C_LW(a3, s0 + 12u);   /* 8001F4FC */
L_8001F500:
    B30C_STEP();
    B30C_GTE_START();
    lg->gte_mtc2(0, a0);   /* 8001F500 */
    B30C_GTE_START();
    lg->gte_mtc2(1, a1);   /* 8001F504 */
    B30C_GTE_START();
    lg->gte_mtc2(2, a2);   /* 8001F508 */
    B30C_GTE_START();
    lg->gte_mtc2(3, a3);   /* 8001F50C */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 16u);
    lg->gte_mtc2(4, w_);   /* 8001F510 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 20u);
    lg->gte_mtc2(5, w_);   /* 8001F514 */
    t9 = a1 >> 16;   /* 8001F518 */
    s3 = a3 >> 16;   /* 8001F51C */
    B30C_GTE_START();
    lg->gte_cop2(0x0280030u);   /* 8001F520 */
    B30C_LW(a0, s0 + 88u);   /* 8001F524 */
    B30C_LW(a1, s0 + 92u);   /* 8001F528 */
    B30C_LW(a2, s0 + 96u);   /* 8001F52C */
    B30C_LW(a3, s0 + 100u);   /* 8001F530 */
    if (add_overflows(s2, (uint32_t)-1)) goto fail;
    s2 = s2 - 1u;   /* 8001F534 */
    B30C_GTE_START();
    lg->gte_cop2(0x1400006u);   /* 8001F538 */
    B30C_SW(t1 + 48u, s3);   /* 8001F53C */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(24);   /* 8001F540 */
    /* nop */   /* 8001F544 */
    /* 8001F548 */ if ((int32_t)s3 <= 0) {
        B30C_GTE_START();
        B30C_SW(t1 + 8u, lg->gte_mfc2(12));
        goto L_8001F64C;
    }
    B30C_GTE_START();
    B30C_SW(t1 + 8u, lg->gte_mfc2(12));   /* 8001F54C */
    B30C_GTE_START();
    B30C_SW(t1 + 20u, lg->gte_mfc2(13));   /* 8001F550 */
    B30C_GTE_START();
    B30C_SW(t1 + 32u, lg->gte_mfc2(14));   /* 8001F554 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 24u);
    lg->gte_mtc2(0, w_);   /* 8001F558 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 28u);
    lg->gte_mtc2(1, w_);   /* 8001F55C */
    B30C_LW(s4, s0 + 64u);   /* 8001F560 */
    B30C_LW(v1, sp + 104u);   /* 8001F564 */
    B30C_GTE_START();
    lg->gte_cop2(0x0180001u);   /* 8001F568 */
    B30C_LW(s5, s0 + 80u);   /* 8001F56C */
    B30C_LW(t8, s0 + 84u);   /* 8001F570 */
    B30C_GTE_START();
    lg->gte_cop2(0x168002Eu);   /* 8001F574 */
    t8 = t8 | v1;   /* 8001F578 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(7);   /* 8001F57C */
    B30C_LW(v0, sp + 88u);   /* 8001F580 */
    v1 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001F584 */
    /* 8001F588 */ if (v1 != 0u) {
        s3 = (uint32_t)((int32_t)s3 >> 3);
        goto L_8001F64C;
    }
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001F58C */
    B30C_LW(v1, sp + 96u);   /* 8001F590 */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001F594 */
    if (add_overflows(s3, v1)) goto fail;
    s3 = s3 + v1;   /* 8001F598 */
    B30C_LW(v1, sp + 100u);   /* 8001F59C */
    /* nop */   /* 8001F5A0 */
    s3 = s3 & v1;   /* 8001F5A4 */
    if (add_overflows(t2, s3)) goto fail;
    v1 = t2 + s3;   /* 8001F5A8 */
    B30C_LW(v0, sp + 92u);   /* 8001F5AC */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 32u);
    lg->gte_mtc2(0, w_);   /* 8001F5B0 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 36u);
    lg->gte_mtc2(1, w_);   /* 8001F5B4 */
    B30C_GTE_START();
    lg->gte_mtc2(6, s4);   /* 8001F5B8 */
    /* nop */   /* 8001F5BC */
    if (add_overflows(s5, v0)) goto fail;
    s5 = s5 + v0;   /* 8001F5C0 */
    B30C_GTE_START();
    lg->gte_cop2(0x108041Bu);   /* 8001F5C4 */
    B30C_LW(v0, v1 + 0u);   /* 8001F5C8 */
    B30C_GTE_START();
    B30C_SW(t1 + 44u, lg->gte_mfc2(14));   /* 8001F5CC */
    B30C_SW(t1 + 12u, s5);   /* 8001F5D0 */
    B30C_SW(t1 + 24u, t8);   /* 8001F5D4 */
    B30C_SW(t1 + 36u, t9);   /* 8001F5D8 */
    s5 = v0 & t4;   /* 8001F5DC */
    s5 = s5 | t5;   /* 8001F5E0 */
    B30C_SW(t1 + 0u, s5);   /* 8001F5E4 */
    s5 = t1 & t4;   /* 8001F5E8 */
    B30C_SW(v1 + 0u, s5);   /* 8001F5EC */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 40u);
    lg->gte_mtc2(0, w_);   /* 8001F5F0 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 44u);
    lg->gte_mtc2(1, w_);   /* 8001F5F4 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 68u);
    lg->gte_mtc2(6, w_);   /* 8001F5F8 */
    B30C_GTE_START();
    t8 = lg->gte_mfc2(22);   /* 8001F5FC */
    B30C_LW(t9, sp + 108u);   /* 8001F600 */
    B30C_GTE_START();
    lg->gte_cop2(0x108041Bu);   /* 8001F604 */
    B30C_GTE_START();
    B30C_SW(t1 + 16u, lg->gte_mfc2(22));   /* 8001F608 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 48u);
    lg->gte_mtc2(0, w_);   /* 8001F60C */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 52u);
    lg->gte_mtc2(1, w_);   /* 8001F610 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 72u);
    lg->gte_mtc2(6, w_);   /* 8001F614 */
    t8 = t8 | t9;   /* 8001F618 */
    B30C_SW(t1 + 4u, t8);   /* 8001F61C */
    B30C_GTE_START();
    lg->gte_cop2(0x108041Bu);   /* 8001F620 */
    B30C_GTE_START();
    B30C_SW(t1 + 28u, lg->gte_mfc2(22));   /* 8001F624 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 56u);
    lg->gte_mtc2(0, w_);   /* 8001F628 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 60u);
    lg->gte_mtc2(1, w_);   /* 8001F62C */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 76u);
    lg->gte_mtc2(6, w_);   /* 8001F630 */
    /* nop */   /* 8001F634 */
    /* nop */   /* 8001F638 */
    B30C_GTE_START();
    lg->gte_cop2(0x108041Bu);   /* 8001F63C */
    B30C_GTE_START();
    B30C_SW(t1 + 40u, lg->gte_mfc2(22));   /* 8001F640 */
    if (add_overflows(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001F644 */
    if (add_overflows(t1, 52u)) goto fail;
    t1 = t1 + 52u;   /* 8001F648 */
L_8001F64C:
    /* 8001F64C */ if ((int32_t)s2 > 0) {
        if (add_overflows(s0, 88u)) goto fail;
        s0 = s0 + 88u;
        goto L_8001F500;
    }
    if (add_overflows(s0, 88u)) goto fail;
    s0 = s0 + 88u;   /* 8001F650 */
    /* 8001F654 */
    s1 = a0;
    goto L_8001EC90;

L_8001F684:
    t5 = 0x04000000u;   /* 8001F684 */
    B30C_LW(a0, s0 + 0u);   /* 8001F688 */
    B30C_LW(a1, s0 + 4u);   /* 8001F68C */
    B30C_LW(a2, s0 + 8u);   /* 8001F690 */
    B30C_LW(a3, s0 + 12u);   /* 8001F694 */
    B30C_LW(v1, s0 + 16u);   /* 8001F698 */
L_8001F69C:
    B30C_STEP();
    B30C_GTE_START();
    lg->gte_mtc2(0, a0);   /* 8001F69C */
    B30C_GTE_START();
    lg->gte_mtc2(1, a1);   /* 8001F6A0 */
    B30C_GTE_START();
    lg->gte_mtc2(2, a2);   /* 8001F6A4 */
    B30C_GTE_START();
    lg->gte_mtc2(3, a3);   /* 8001F6A8 */
    B30C_GTE_START();
    lg->gte_mtc2(4, v1);   /* 8001F6AC */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 20u);
    lg->gte_mtc2(5, w_);   /* 8001F6B0 */
    s5 = a1 >> 16;   /* 8001F6B4 */
    s4 = a3 >> 16;   /* 8001F6B8 */
    B30C_LW(a0, s0 + 32u);   /* 8001F6BC */
    B30C_GTE_START();
    lg->gte_cop2(0x0280030u);   /* 8001F6C0 */
    B30C_LW(a1, s0 + 36u);   /* 8001F6C4 */
    B30C_LW(a2, s0 + 40u);   /* 8001F6C8 */
    B30C_LW(a3, s0 + 44u);   /* 8001F6CC */
    B30C_GTE_START();
    lg->gte_cop2(0x1400006u);   /* 8001F6D0 */
    s4 = s4 << 16;   /* 8001F6D4 */
    s5 = s5 | s4;   /* 8001F6D8 */
    B30C_LW(v1, s0 + 48u);   /* 8001F6DC */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(24);   /* 8001F6E0 */
    /* nop */   /* 8001F6E4 */
    /* 8001F6E8 */ if ((int32_t)s3 <= 0) {
        if (add_overflows(s2, (uint32_t)-1)) goto fail;
        s2 = s2 - 1u;
        goto L_8001F754;
    }
    if (add_overflows(s2, (uint32_t)-1)) goto fail;
    s2 = s2 - 1u;   /* 8001F6EC */
    B30C_GTE_START();
    lg->gte_cop2(0x158002Du);   /* 8001F6F0 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(7);   /* 8001F6F4 */
    B30C_LW(s4, sp + 88u);   /* 8001F6F8 */
    t8 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001F6FC */
    /* 8001F700 */ if (t8 != 0u) {
        s3 = (uint32_t)((int32_t)s3 >> 3);
        goto L_8001F754;
    }
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001F704 */
    B30C_LW(t8, sp + 96u);   /* 8001F708 */
    if (sub_overflows(s3, s4)) goto fail;
    s3 = s3 - s4;   /* 8001F70C */
    if (add_overflows(s3, t8)) goto fail;
    s3 = s3 + t8;   /* 8001F710 */
    B30C_LW(t8, sp + 100u);   /* 8001F714 */
    /* nop */   /* 8001F718 */
    s3 = s3 & t8;   /* 8001F71C */
    if (add_overflows(t2, s3)) goto fail;
    t8 = t2 + s3;   /* 8001F720 */
    B30C_LW(s4, t8 + 0u);   /* 8001F724 */
    B30C_SW(t1 + 4u, s5);   /* 8001F728 */
    s5 = s4 & t4;   /* 8001F72C */
    s5 = s5 | t5;   /* 8001F730 */
    B30C_SW(t1 + 0u, s5);   /* 8001F734 */
    s3 = t1 & t4;   /* 8001F738 */
    B30C_SW(t8 + 0u, s3);   /* 8001F73C */
    B30C_GTE_START();
    B30C_SW(t1 + 8u, lg->gte_mfc2(12));   /* 8001F740 */
    B30C_GTE_START();
    B30C_SW(t1 + 12u, lg->gte_mfc2(13));   /* 8001F744 */
    B30C_GTE_START();
    B30C_SW(t1 + 16u, lg->gte_mfc2(14));   /* 8001F748 */
    if (add_overflows(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001F74C */
    if (add_overflows(t1, 20u)) goto fail;
    t1 = t1 + 20u;   /* 8001F750 */
L_8001F754:
    /* 8001F754 */ if ((int32_t)s2 > 0) {
        if (add_overflows(s0, 32u)) goto fail;
        s0 = s0 + 32u;
        goto L_8001F69C;
    }
    if (add_overflows(s0, 32u)) goto fail;
    s0 = s0 + 32u;   /* 8001F758 */
    /* 8001F75C */
    s1 = a0;
    goto L_8001EC90;
L_8001F764:
    t5 = 0x07000000u;   /* 8001F764 */
    B30C_LW(a0, s0 + 0u);   /* 8001F768 */
    B30C_LW(a1, s0 + 4u);   /* 8001F76C */
    B30C_LW(a2, s0 + 8u);   /* 8001F770 */
    B30C_LW(a3, s0 + 12u);   /* 8001F774 */
L_8001F778:
    B30C_STEP();
    B30C_GTE_START();
    lg->gte_mtc2(0, a0);   /* 8001F778 */
    B30C_LW(s3, s0 + 16u);   /* 8001F77C */
    B30C_GTE_START();
    lg->gte_mtc2(1, a1);   /* 8001F780 */
    B30C_GTE_START();
    lg->gte_mtc2(2, a2);   /* 8001F784 */
    B30C_GTE_START();
    lg->gte_mtc2(3, a3);   /* 8001F788 */
    B30C_GTE_START();
    lg->gte_mtc2(4, s3);   /* 8001F78C */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 20u);
    lg->gte_mtc2(5, w_);   /* 8001F790 */
    /* nop */   /* 8001F794 */
    t9 = a1 >> 16;   /* 8001F798 */
    B30C_GTE_START();
    lg->gte_cop2(0x0280030u);   /* 8001F79C */
    B30C_LW(a0, s0 + 44u);   /* 8001F7A0 */
    B30C_LW(a1, s0 + 48u);   /* 8001F7A4 */
    B30C_LW(a2, s0 + 52u);   /* 8001F7A8 */
    B30C_LW(a3, s0 + 56u);   /* 8001F7AC */
    B30C_GTE_START();
    lg->gte_cop2(0x1400006u);   /* 8001F7B0 */
    B30C_LW(t8, s0 + 40u);   /* 8001F7B4 */
    B30C_LW(s4, sp + 104u);   /* 8001F7B8 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(24);   /* 8001F7BC */
    t8 = t8 | s4;   /* 8001F7C0 */
    /* 8001F7C4 */ if ((int32_t)s3 <= 0) {
        if (add_overflows(s2, (uint32_t)-1)) goto fail;
        s2 = s2 - 1u;
        goto L_8001F854;
    }
    if (add_overflows(s2, (uint32_t)-1)) goto fail;
    s2 = s2 - 1u;   /* 8001F7C8 */
    B30C_GTE_START();
    B30C_SW(t1 + 8u, lg->gte_mfc2(12));   /* 8001F7CC */
    B30C_GTE_START();
    B30C_SW(t1 + 16u, lg->gte_mfc2(13));   /* 8001F7D0 */
    B30C_GTE_START();
    B30C_SW(t1 + 24u, lg->gte_mfc2(14));   /* 8001F7D4 */
    B30C_GTE_START();
    lg->gte_cop2(0x158002Du);   /* 8001F7D8 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(7);   /* 8001F7DC */
    B30C_LW(v0, sp + 88u);   /* 8001F7E0 */
    s5 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001F7E4 */
    /* 8001F7E8 */ if (s5 != 0u) {
        B30C_LW(s4, s0 + 32u);
        goto L_8001F854;
    }
    B30C_LW(s4, s0 + 32u);   /* 8001F7EC */
    B30C_LW(v1, sp + 108u);   /* 8001F7F0 */
    B30C_LW(s5, s0 + 36u);   /* 8001F7F4 */
    s4 = s4 | v1;   /* 8001F7F8 */
    B30C_LW(v1, sp + 92u);   /* 8001F7FC */
    B30C_SW(t1 + 4u, s4);   /* 8001F800 */
    if (add_overflows(s5, v1)) goto fail;
    s5 = s5 + v1;   /* 8001F804 */
    B30C_SW(t1 + 12u, s5);   /* 8001F808 */
    B30C_SW(t1 + 20u, t8);   /* 8001F80C */
    B30C_SW(t1 + 28u, t9);   /* 8001F810 */
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001F814 */
    B30C_LW(t8, sp + 96u);   /* 8001F818 */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001F81C */
    if (add_overflows(s3, t8)) goto fail;
    s3 = s3 + t8;   /* 8001F820 */
    B30C_LW(t8, sp + 100u);   /* 8001F824 */
    /* nop */   /* 8001F828 */
    s3 = s3 & t8;   /* 8001F82C */
    if (add_overflows(t2, s3)) goto fail;
    t8 = t2 + s3;   /* 8001F830 */
    B30C_LW(s4, t8 + 0u);   /* 8001F834 */
    if (add_overflows(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001F838 */
    s5 = s4 & t4;   /* 8001F83C */
    s5 = s5 | t5;   /* 8001F840 */
    B30C_SW(t1 + 0u, s5);   /* 8001F844 */
    s5 = t1 & t4;   /* 8001F848 */
    B30C_SW(t8 + 0u, s5);   /* 8001F84C */
    if (add_overflows(t1, 32u)) goto fail;
    t1 = t1 + 32u;   /* 8001F850 */
L_8001F854:
    /* 8001F854 */ if ((int32_t)s2 > 0) {
        if (add_overflows(s0, 44u)) goto fail;
        s0 = s0 + 44u;
        goto L_8001F778;
    }
    if (add_overflows(s0, 44u)) goto fail;
    s0 = s0 + 44u;   /* 8001F858 */
    /* 8001F85C */
    s1 = a0;
    goto L_8001EC90;
L_8001F864:
    t5 = 0x05000000u;   /* 8001F864 */
    B30C_LW(a0, s0 + 0u);   /* 8001F868 */
    B30C_LW(a1, s0 + 4u);   /* 8001F86C */
    B30C_LW(a2, s0 + 8u);   /* 8001F870 */
    B30C_LW(a3, s0 + 12u);   /* 8001F874 */
L_8001F878:
    B30C_STEP();
    B30C_GTE_START();
    lg->gte_mtc2(0, a0);   /* 8001F878 */
    B30C_LW(s3, s0 + 16u);   /* 8001F87C */
    B30C_GTE_START();
    lg->gte_mtc2(1, a1);   /* 8001F880 */
    B30C_GTE_START();
    lg->gte_mtc2(2, a2);   /* 8001F884 */
    B30C_GTE_START();
    lg->gte_mtc2(3, a3);   /* 8001F888 */
    B30C_GTE_START();
    lg->gte_mtc2(4, s3);   /* 8001F88C */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 20u);
    lg->gte_mtc2(5, w_);   /* 8001F890 */
    s4 = a1 >> 16;   /* 8001F894 */
    t8 = a3 >> 16;   /* 8001F898 */
    B30C_GTE_START();
    lg->gte_cop2(0x0280030u);   /* 8001F89C */
    B30C_LW(a0, s0 + 40u);   /* 8001F8A0 */
    B30C_LW(a1, s0 + 44u);   /* 8001F8A4 */
    B30C_LW(a2, s0 + 48u);   /* 8001F8A8 */
    B30C_LW(a3, s0 + 52u);   /* 8001F8AC */
    B30C_GTE_START();
    lg->gte_cop2(0x1400006u);   /* 8001F8B0 */
    /* nop */   /* 8001F8B4 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(24);   /* 8001F8B8 */
    /* nop */   /* 8001F8BC */
    /* 8001F8C0 */ if ((int32_t)s3 <= 0) {
        if (add_overflows(s2, (uint32_t)-1)) goto fail;
        s2 = s2 - 1u;
        goto L_8001F944;
    }
    if (add_overflows(s2, (uint32_t)-1)) goto fail;
    s2 = s2 - 1u;   /* 8001F8C4 */
    B30C_GTE_START();
    B30C_SW(t1 + 8u, lg->gte_mfc2(12));   /* 8001F8C8 */
    B30C_GTE_START();
    B30C_SW(t1 + 12u, lg->gte_mfc2(13));   /* 8001F8CC */
    B30C_GTE_START();
    B30C_SW(t1 + 16u, lg->gte_mfc2(14));   /* 8001F8D0 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 24u);
    lg->gte_mtc2(0, w_);   /* 8001F8D4 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 28u);
    lg->gte_mtc2(1, w_);   /* 8001F8D8 */
    t8 = t8 << 16;   /* 8001F8DC */
    s4 = s4 | t8;   /* 8001F8E0 */
    B30C_GTE_START();
    lg->gte_cop2(0x0180001u);   /* 8001F8E4 */
    B30C_GTE_START();
    lg->gte_cop2(0x168002Eu);   /* 8001F8E8 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(7);   /* 8001F8EC */
    B30C_LW(v0, sp + 88u);   /* 8001F8F0 */
    s5 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001F8F4 */
    /* 8001F8F8 */ if (s5 != 0u) {
        s3 = (uint32_t)((int32_t)s3 >> 3);
        goto L_8001F944;
    }
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001F8FC */
    B30C_LW(t8, sp + 96u);   /* 8001F900 */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001F904 */
    if (add_overflows(s3, t8)) goto fail;
    s3 = s3 + t8;   /* 8001F908 */
    B30C_LW(t8, sp + 100u);   /* 8001F90C */
    /* nop */   /* 8001F910 */
    s3 = s3 & t8;   /* 8001F914 */
    if (add_overflows(t2, s3)) goto fail;
    t8 = t2 + s3;   /* 8001F918 */
    B30C_SW(t1 + 4u, s4);   /* 8001F91C */
    B30C_LW(s4, t8 + 0u);   /* 8001F920 */
    if (add_overflows(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001F924 */
    s5 = s4 & t4;   /* 8001F928 */
    s5 = s5 | t5;   /* 8001F92C */
    B30C_SW(t1 + 0u, s5);   /* 8001F930 */
    s5 = t1 & t4;   /* 8001F934 */
    B30C_SW(t8 + 0u, s5);   /* 8001F938 */
    B30C_GTE_START();
    B30C_SW(t1 + 20u, lg->gte_mfc2(14));   /* 8001F93C */
    if (add_overflows(t1, 24u)) goto fail;
    t1 = t1 + 24u;   /* 8001F940 */
L_8001F944:
    /* 8001F944 */ if ((int32_t)s2 > 0) {
        if (add_overflows(s0, 40u)) goto fail;
        s0 = s0 + 40u;
        goto L_8001F878;
    }
    if (add_overflows(s0, 40u)) goto fail;
    s0 = s0 + 40u;   /* 8001F948 */
    /* 8001F94C */
    s1 = a0;
    goto L_8001EC90;
L_8001F954:
    t5 = 0x09000000u;   /* 8001F954 */
    B30C_LW(a0, s0 + 0u);   /* 8001F958 */
    B30C_LW(a1, s0 + 4u);   /* 8001F95C */
    B30C_LW(a2, s0 + 8u);   /* 8001F960 */
    B30C_LW(a3, s0 + 12u);   /* 8001F964 */
L_8001F968:
    B30C_STEP();
    B30C_GTE_START();
    lg->gte_mtc2(0, a0);   /* 8001F968 */
    B30C_GTE_START();
    lg->gte_mtc2(1, a1);   /* 8001F96C */
    B30C_GTE_START();
    lg->gte_mtc2(2, a2);   /* 8001F970 */
    B30C_GTE_START();
    lg->gte_mtc2(3, a3);   /* 8001F974 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 16u);
    lg->gte_mtc2(4, w_);   /* 8001F978 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 20u);
    lg->gte_mtc2(5, w_);   /* 8001F97C */
    t9 = a1 >> 16;   /* 8001F980 */
    v1 = a3 >> 16;   /* 8001F984 */
    B30C_GTE_START();
    lg->gte_cop2(0x0280030u);   /* 8001F988 */
    B30C_LW(a0, s0 + 52u);   /* 8001F98C */
    B30C_LW(a1, s0 + 56u);   /* 8001F990 */
    B30C_LW(a2, s0 + 60u);   /* 8001F994 */
    B30C_LW(a3, s0 + 64u);   /* 8001F998 */
    if (add_overflows(s2, (uint32_t)-1)) goto fail;
    s2 = s2 - 1u;   /* 8001F99C */
    B30C_GTE_START();
    lg->gte_cop2(0x1400006u);   /* 8001F9A0 */
    /* nop */   /* 8001F9A4 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(24);   /* 8001F9A8 */
    /* nop */   /* 8001F9AC */
    /* 8001F9B0 */ if ((int32_t)s3 <= 0) {
        B30C_GTE_START();
        B30C_SW(t1 + 8u, lg->gte_mfc2(12));
        goto L_8001FA5C;
    }
    B30C_GTE_START();
    B30C_SW(t1 + 8u, lg->gte_mfc2(12));   /* 8001F9B4 */
    B30C_GTE_START();
    B30C_SW(t1 + 16u, lg->gte_mfc2(13));   /* 8001F9B8 */
    B30C_GTE_START();
    B30C_SW(t1 + 24u, lg->gte_mfc2(14));   /* 8001F9BC */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 24u);
    lg->gte_mtc2(0, w_);   /* 8001F9C0 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 28u);
    lg->gte_mtc2(1, w_);   /* 8001F9C4 */
    B30C_LW(s4, s0 + 40u);   /* 8001F9C8 */
    B30C_LW(s5, sp + 108u);   /* 8001F9CC */
    B30C_GTE_START();
    lg->gte_cop2(0x0180001u);   /* 8001F9D0 */
    B30C_SW(t1 + 36u, v1);   /* 8001F9D4 */
    s4 = s4 | s5;   /* 8001F9D8 */
    B30C_LW(s5, s0 + 44u);   /* 8001F9DC */
    B30C_LW(t8, s0 + 48u);   /* 8001F9E0 */
    B30C_LW(t9, sp + 104u);   /* 8001F9E4 */
    B30C_GTE_START();
    lg->gte_cop2(0x168002Eu);   /* 8001F9E8 */
    t8 = t8 | t9;   /* 8001F9EC */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(7);   /* 8001F9F0 */
    B30C_LW(v0, sp + 88u);   /* 8001F9F4 */
    v1 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001F9F8 */
    /* 8001F9FC */ if (v1 != 0u) {
        s3 = (uint32_t)((int32_t)s3 >> 3);
        goto L_8001FA5C;
    }
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001FA00 */
    B30C_LW(v1, sp + 96u);   /* 8001FA04 */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001FA08 */
    if (add_overflows(s3, v1)) goto fail;
    s3 = s3 + v1;   /* 8001FA0C */
    B30C_LW(v1, sp + 100u);   /* 8001FA10 */
    /* nop */   /* 8001FA14 */
    s3 = s3 & v1;   /* 8001FA18 */
    if (add_overflows(t2, s3)) goto fail;
    v1 = t2 + s3;   /* 8001FA1C */
    B30C_LW(v0, sp + 92u);   /* 8001FA20 */
    B30C_GTE_START();
    B30C_SW(t1 + 32u, lg->gte_mfc2(14));   /* 8001FA24 */
    if (add_overflows(s5, v0)) goto fail;
    s5 = s5 + v0;   /* 8001FA28 */
    B30C_LW(v0, v1 + 0u);   /* 8001FA2C */
    B30C_SW(t1 + 4u, s4);   /* 8001FA30 */
    B30C_SW(t1 + 12u, s5);   /* 8001FA34 */
    B30C_SW(t1 + 20u, t8);   /* 8001FA38 */
    B30C_SW(t1 + 28u, t9);   /* 8001FA3C */
    s5 = v0 & t4;   /* 8001FA40 */
    s5 = s5 | t5;   /* 8001FA44 */
    B30C_SW(t1 + 0u, s5);   /* 8001FA48 */
    s5 = t1 & t4;   /* 8001FA4C */
    B30C_SW(v1 + 0u, s5);   /* 8001FA50 */
    if (add_overflows(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001FA54 */
    if (add_overflows(t1, 40u)) goto fail;
    t1 = t1 + 40u;   /* 8001FA58 */
L_8001FA5C:
    /* 8001FA5C */ if ((int32_t)s2 > 0) {
        if (add_overflows(s0, 52u)) goto fail;
        s0 = s0 + 52u;
        goto L_8001F968;
    }
    if (add_overflows(s0, 52u)) goto fail;
    s0 = s0 + 52u;   /* 8001FA60 */
    /* 8001FA64 */
    s1 = a0;
    goto L_8001EC90;

L_8001FA90:
    t5 = 0x06000000u;   /* 8001FA90 */
    B30C_LW(a0, s0 + 0u);   /* 8001FA94 */
    B30C_LW(a1, s0 + 4u);   /* 8001FA98 */
    B30C_LW(a2, s0 + 8u);   /* 8001FA9C */
    B30C_LW(a3, s0 + 12u);   /* 8001FAA0 */
    B30C_LW(v1, s0 + 16u);   /* 8001FAA4 */
L_8001FAA8:
    B30C_STEP();
    B30C_GTE_START();
    lg->gte_mtc2(0, a0);   /* 8001FAA8 */
    B30C_GTE_START();
    lg->gte_mtc2(1, a1);   /* 8001FAAC */
    B30C_GTE_START();
    lg->gte_mtc2(2, a2);   /* 8001FAB0 */
    B30C_GTE_START();
    lg->gte_mtc2(3, a3);   /* 8001FAB4 */
    B30C_GTE_START();
    lg->gte_mtc2(4, v1);   /* 8001FAB8 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 20u);
    lg->gte_mtc2(5, w_);   /* 8001FABC */
    B30C_LW(a0, s0 + 40u);   /* 8001FAC0 */
    t9 = a1 >> 16;   /* 8001FAC4 */
    s4 = a3 >> 16;   /* 8001FAC8 */
    B30C_GTE_START();
    lg->gte_cop2(0x0280030u);   /* 8001FACC */
    s4 = s4 << 16;   /* 8001FAD0 */
    B30C_LW(a1, s0 + 44u);   /* 8001FAD4 */
    B30C_LW(a2, s0 + 48u);   /* 8001FAD8 */
    B30C_LW(a3, s0 + 52u);   /* 8001FADC */
    B30C_GTE_START();
    lg->gte_cop2(0x1400006u);   /* 8001FAE0 */
    B30C_LW(s5, s0 + 32u);   /* 8001FAE4 */
    B30C_LW(v1, s0 + 56u);   /* 8001FAE8 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(24);   /* 8001FAEC */
    t9 = t9 | s4;   /* 8001FAF0 */
    /* 8001FAF4 */ if ((int32_t)s3 <= 0) {
        if (add_overflows(s2, (uint32_t)-1)) goto fail;
        s2 = s2 - 1u;
        goto L_8001FB6C;
    }
    if (add_overflows(s2, (uint32_t)-1)) goto fail;
    s2 = s2 - 1u;   /* 8001FAF8 */
    B30C_GTE_START();
    lg->gte_cop2(0x158002Du);   /* 8001FAFC */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(7);   /* 8001FB00 */
    B30C_LW(s4, sp + 88u);   /* 8001FB04 */
    t8 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001FB08 */
    /* 8001FB0C */ if (t8 != 0u) {
        s3 = (uint32_t)((int32_t)s3 >> 3);
        goto L_8001FB6C;
    }
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001FB10 */
    B30C_LW(t8, sp + 96u);   /* 8001FB14 */
    if (sub_overflows(s3, s4)) goto fail;
    s3 = s3 - s4;   /* 8001FB18 */
    if (add_overflows(s3, t8)) goto fail;
    s3 = s3 + t8;   /* 8001FB1C */
    B30C_LW(t8, sp + 100u);   /* 8001FB20 */
    /* nop */   /* 8001FB24 */
    s3 = s3 & t8;   /* 8001FB28 */
    if (add_overflows(t2, s3)) goto fail;
    t8 = t2 + s3;   /* 8001FB2C */
    B30C_LW(s4, t8 + 0u);   /* 8001FB30 */
    B30C_SW(t1 + 4u, s5);   /* 8001FB34 */
    B30C_GTE_START();
    B30C_SW(t1 + 8u, lg->gte_mfc2(12));   /* 8001FB38 */
    B30C_GTE_START();
    B30C_SW(t1 + 16u, lg->gte_mfc2(13));   /* 8001FB3C */
    B30C_GTE_START();
    B30C_SW(t1 + 24u, lg->gte_mfc2(14));   /* 8001FB40 */
    s5 = s4 & t4;   /* 8001FB44 */
    s5 = s5 | t5;   /* 8001FB48 */
    B30C_SW(t1 + 0u, s5);   /* 8001FB4C */
    s3 = t1 & t4;   /* 8001FB50 */
    B30C_SW(t8 + 0u, s3);   /* 8001FB54 */
    B30C_LW(s4, s0 + 36u);   /* 8001FB58 */
    B30C_SW(t1 + 20u, t9);   /* 8001FB5C */
    B30C_SW(t1 + 12u, s4);   /* 8001FB60 */
    if (add_overflows(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001FB64 */
    if (add_overflows(t1, 28u)) goto fail;
    t1 = t1 + 28u;   /* 8001FB68 */
L_8001FB6C:
    /* 8001FB6C */ if ((int32_t)s2 > 0) {
        if (add_overflows(s0, 40u)) goto fail;
        s0 = s0 + 40u;
        goto L_8001FAA8;
    }
    if (add_overflows(s0, 40u)) goto fail;
    s0 = s0 + 40u;   /* 8001FB70 */
    /* 8001FB74 */
    s1 = a0;
    goto L_8001EC90;
L_8001FB7C:
    t5 = 0x08000000u;   /* 8001FB7C */
    B30C_LW(a0, s0 + 0u);   /* 8001FB80 */
    B30C_LW(a1, s0 + 4u);   /* 8001FB84 */
    B30C_LW(a2, s0 + 8u);   /* 8001FB88 */
    B30C_LW(a3, s0 + 12u);   /* 8001FB8C */
L_8001FB90:
    B30C_STEP();
    B30C_GTE_START();
    lg->gte_mtc2(0, a0);   /* 8001FB90 */
    B30C_LW(s3, s0 + 16u);   /* 8001FB94 */
    B30C_GTE_START();
    lg->gte_mtc2(1, a1);   /* 8001FB98 */
    B30C_GTE_START();
    lg->gte_mtc2(2, a2);   /* 8001FB9C */
    B30C_GTE_START();
    lg->gte_mtc2(3, a3);   /* 8001FBA0 */
    B30C_GTE_START();
    lg->gte_mtc2(4, s3);   /* 8001FBA4 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 20u);
    lg->gte_mtc2(5, w_);   /* 8001FBA8 */
    t9 = a1 >> 16;   /* 8001FBAC */
    s4 = a3 >> 16;   /* 8001FBB0 */
    B30C_GTE_START();
    lg->gte_cop2(0x0280030u);   /* 8001FBB4 */
    B30C_LW(a0, s0 + 52u);   /* 8001FBB8 */
    B30C_LW(a1, s0 + 56u);   /* 8001FBBC */
    B30C_LW(a2, s0 + 60u);   /* 8001FBC0 */
    B30C_LW(a3, s0 + 64u);   /* 8001FBC4 */
    B30C_GTE_START();
    lg->gte_cop2(0x1400006u);   /* 8001FBC8 */
    s4 = s4 << 16;   /* 8001FBCC */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(24);   /* 8001FBD0 */
    t9 = t9 | s4;   /* 8001FBD4 */
    /* 8001FBD8 */ if ((int32_t)s3 <= 0) {
        if (add_overflows(s2, (uint32_t)-1)) goto fail;
        s2 = s2 - 1u;
        goto L_8001FC74;
    }
    if (add_overflows(s2, (uint32_t)-1)) goto fail;
    s2 = s2 - 1u;   /* 8001FBDC */
    B30C_GTE_START();
    B30C_SW(t1 + 8u, lg->gte_mfc2(12));   /* 8001FBE0 */
    B30C_GTE_START();
    B30C_SW(t1 + 16u, lg->gte_mfc2(13));   /* 8001FBE4 */
    B30C_GTE_START();
    B30C_SW(t1 + 24u, lg->gte_mfc2(14));   /* 8001FBE8 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 24u);
    lg->gte_mtc2(0, w_);   /* 8001FBEC */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 28u);
    lg->gte_mtc2(1, w_);   /* 8001FBF0 */
    /* nop */   /* 8001FBF4 */
    /* nop */   /* 8001FBF8 */
    B30C_GTE_START();
    lg->gte_cop2(0x0180001u);   /* 8001FBFC */
    B30C_GTE_START();
    lg->gte_cop2(0x168002Eu);   /* 8001FC00 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(7);   /* 8001FC04 */
    B30C_LW(v0, s0 + 88u);   /* 8001FC08 */
    s5 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001FC0C */
    /* 8001FC10 */ if (s5 != 0u) {
        B30C_LW(s4, s0 + 40u);
        goto L_8001FC74;
    }
    B30C_LW(s4, s0 + 40u);   /* 8001FC14 */
    B30C_GTE_START();
    B30C_SW(t1 + 32u, lg->gte_mfc2(14));   /* 8001FC18 */
    B30C_SW(t1 + 4u, s4);   /* 8001FC1C */
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001FC20 */
    B30C_LW(t8, sp + 96u);   /* 8001FC24 */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001FC28 */
    if (add_overflows(s3, t8)) goto fail;
    s3 = s3 + t8;   /* 8001FC2C */
    B30C_LW(t8, sp + 100u);   /* 8001FC30 */
    /* nop */   /* 8001FC34 */
    s3 = s3 & t8;   /* 8001FC38 */
    if (add_overflows(t2, s3)) goto fail;
    t8 = t2 + s3;   /* 8001FC3C */
    B30C_LW(s4, t8 + 0u);   /* 8001FC40 */
    if (add_overflows(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001FC44 */
    s5 = s4 & t4;   /* 8001FC48 */
    s5 = s5 | t5;   /* 8001FC4C */
    B30C_SW(t1 + 0u, s5);   /* 8001FC50 */
    s5 = t1 & t4;   /* 8001FC54 */
    B30C_SW(t8 + 0u, s5);   /* 8001FC58 */
    B30C_LW(s4, s0 + 44u);   /* 8001FC5C */
    B30C_LW(s5, s0 + 48u);   /* 8001FC60 */
    B30C_SW(t1 + 12u, s4);   /* 8001FC64 */
    B30C_SW(t1 + 20u, s5);   /* 8001FC68 */
    B30C_SW(t1 + 28u, t9);   /* 8001FC6C */
    if (add_overflows(t1, 36u)) goto fail;
    t1 = t1 + 36u;   /* 8001FC70 */
L_8001FC74:
    /* 8001FC74 */ if ((int32_t)s2 > 0) {
        if (add_overflows(s0, 52u)) goto fail;
        s0 = s0 + 52u;
        goto L_8001FB90;
    }
    if (add_overflows(s0, 52u)) goto fail;
    s0 = s0 + 52u;   /* 8001FC78 */
    /* 8001FC7C */
    s1 = a0;
    goto L_8001EC90;
L_8001FC84:
    t5 = 0x09000000u;   /* 8001FC84 */
    B30C_LW(a0, s0 + 0u);   /* 8001FC88 */
    B30C_LW(a1, s0 + 4u);   /* 8001FC8C */
    B30C_LW(a2, s0 + 8u);   /* 8001FC90 */
    B30C_LW(a3, s0 + 12u);   /* 8001FC94 */
L_8001FC98:
    B30C_STEP();
    B30C_GTE_START();
    lg->gte_mtc2(0, a0);   /* 8001FC98 */
    B30C_GTE_START();
    lg->gte_mtc2(1, a1);   /* 8001FC9C */
    B30C_GTE_START();
    lg->gte_mtc2(2, a2);   /* 8001FCA0 */
    B30C_GTE_START();
    lg->gte_mtc2(3, a3);   /* 8001FCA4 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 16u);
    lg->gte_mtc2(4, w_);   /* 8001FCA8 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 20u);
    lg->gte_mtc2(5, w_);   /* 8001FCAC */
    t9 = a1 >> 16;   /* 8001FCB0 */
    /* nop */   /* 8001FCB4 */
    B30C_GTE_START();
    lg->gte_cop2(0x0280030u);   /* 8001FCB8 */
    B30C_LW(a0, s0 + 52u);   /* 8001FCBC */
    B30C_LW(a1, s0 + 56u);   /* 8001FCC0 */
    B30C_LW(a2, s0 + 60u);   /* 8001FCC4 */
    B30C_LW(a3, s0 + 64u);   /* 8001FCC8 */
    if (add_overflows(s2, (uint32_t)-1)) goto fail;
    s2 = s2 - 1u;   /* 8001FCCC */
    B30C_GTE_START();
    lg->gte_cop2(0x1400006u);   /* 8001FCD0 */
    /* nop */   /* 8001FCD4 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(24);   /* 8001FCD8 */
    /* nop */   /* 8001FCDC */
    /* 8001FCE0 */ if ((int32_t)s3 <= 0) {
        B30C_GTE_START();
        B30C_SW(t1 + 8u, lg->gte_mfc2(12));
        goto L_8001FD8C;
    }
    B30C_GTE_START();
    B30C_SW(t1 + 8u, lg->gte_mfc2(12));   /* 8001FCE4 */
    B30C_GTE_START();
    B30C_SW(t1 + 20u, lg->gte_mfc2(13));   /* 8001FCE8 */
    B30C_GTE_START();
    B30C_SW(t1 + 32u, lg->gte_mfc2(14));   /* 8001FCEC */
    B30C_GTE_START();
    lg->gte_cop2(0x158002Du);   /* 8001FCF0 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(7);   /* 8001FCF4 */
    B30C_LW(v0, sp + 88u);   /* 8001FCF8 */
    s5 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001FCFC */
    /* 8001FD00 */ if (s5 != 0u) {
        B30C_LW(s4, sp + 92u);
        goto L_8001FD8C;
    }
    B30C_LW(s4, sp + 92u);   /* 8001FD04 */
    B30C_LW(s5, s0 + 44u);   /* 8001FD08 */
    B30C_LW(t8, s0 + 48u);   /* 8001FD0C */
    B30C_LW(v1, sp + 104u);   /* 8001FD10 */
    if (add_overflows(s5, s4)) goto fail;
    s5 = s5 + s4;   /* 8001FD14 */
    B30C_LW(s4, s0 + 32u);   /* 8001FD18 */
    t8 = t8 | v1;   /* 8001FD1C */
    B30C_LW(v1, sp + 108u);   /* 8001FD20 */
    /* nop */   /* 8001FD24 */
    s4 = s4 | v1;   /* 8001FD28 */
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001FD2C */
    B30C_LW(v1, sp + 96u);   /* 8001FD30 */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001FD34 */
    if (add_overflows(s3, v1)) goto fail;
    s3 = s3 + v1;   /* 8001FD38 */
    B30C_LW(v1, sp + 100u);   /* 8001FD3C */
    /* nop */   /* 8001FD40 */
    s3 = s3 & v1;   /* 8001FD44 */
    if (add_overflows(t2, s3)) goto fail;
    v1 = t2 + s3;   /* 8001FD48 */
    B30C_LW(v0, v1 + 0u);   /* 8001FD4C */
    B30C_SW(t1 + 4u, s4);   /* 8001FD50 */
    B30C_SW(t1 + 12u, s5);   /* 8001FD54 */
    B30C_SW(t1 + 24u, t8);   /* 8001FD58 */
    B30C_SW(t1 + 36u, t9);   /* 8001FD5C */
    s5 = v0 & t4;   /* 8001FD60 */
    s5 = s5 | t5;   /* 8001FD64 */
    B30C_SW(t1 + 0u, s5);   /* 8001FD68 */
    s5 = t1 & t4;   /* 8001FD6C */
    B30C_SW(v1 + 0u, s5);   /* 8001FD70 */
    B30C_LW(s4, s0 + 36u);   /* 8001FD74 */
    B30C_LW(s5, s0 + 40u);   /* 8001FD78 */
    B30C_SW(t1 + 16u, s4);   /* 8001FD7C */
    B30C_SW(t1 + 28u, s5);   /* 8001FD80 */
    if (add_overflows(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001FD84 */
    if (add_overflows(t1, 40u)) goto fail;
    t1 = t1 + 40u;   /* 8001FD88 */
L_8001FD8C:
    /* 8001FD8C */ if ((int32_t)s2 > 0) {
        if (add_overflows(s0, 52u)) goto fail;
        s0 = s0 + 52u;
        goto L_8001FC98;
    }
    if (add_overflows(s0, 52u)) goto fail;
    s0 = s0 + 52u;   /* 8001FD90 */
    /* 8001FD94 */
    s1 = a0;
    goto L_8001EC90;

L_8001FDC4:
    t5 = 0x0C000000u;   /* 8001FDC4 */
    B30C_LW(a0, s0 + 0u);   /* 8001FDC8 */
    B30C_LW(a1, s0 + 4u);   /* 8001FDCC */
    B30C_LW(a2, s0 + 8u);   /* 8001FDD0 */
    B30C_LW(a3, s0 + 12u);   /* 8001FDD4 */
L_8001FDD8:
    B30C_STEP();
    B30C_GTE_START();
    lg->gte_mtc2(0, a0);   /* 8001FDD8 */
    B30C_GTE_START();
    lg->gte_mtc2(1, a1);   /* 8001FDDC */
    B30C_GTE_START();
    lg->gte_mtc2(2, a2);   /* 8001FDE0 */
    B30C_GTE_START();
    lg->gte_mtc2(3, a3);   /* 8001FDE4 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 16u);
    lg->gte_mtc2(4, w_);   /* 8001FDE8 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 20u);
    lg->gte_mtc2(5, w_);   /* 8001FDEC */
    a1 = t9 >> 16;   /* 8001FDF0 */
    a3 = s3 >> 16;   /* 8001FDF4 */
    B30C_GTE_START();
    lg->gte_cop2(0x0280030u);   /* 8001FDF8 */
    B30C_LW(a0, s0 + 64u);   /* 8001FDFC */
    B30C_LW(a1, s0 + 68u);   /* 8001FE00 */
    B30C_LW(a2, s0 + 72u);   /* 8001FE04 */
    B30C_LW(a3, s0 + 76u);   /* 8001FE08 */
    if (add_overflows(s2, (uint32_t)-1)) goto fail;
    s2 = s2 - 1u;   /* 8001FE0C */
    B30C_GTE_START();
    lg->gte_cop2(0x1400006u);   /* 8001FE10 */
    B30C_SW(t1 + 48u, s3);   /* 8001FE14 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(24);   /* 8001FE18 */
    /* nop */   /* 8001FE1C */
    /* 8001FE20 */ if ((int32_t)s3 <= 0) {
        B30C_GTE_START();
        B30C_SW(t1 + 8u, lg->gte_mfc2(12));
        goto L_8001FEE0;
    }
    B30C_GTE_START();
    B30C_SW(t1 + 8u, lg->gte_mfc2(12));   /* 8001FE24 */
    B30C_GTE_START();
    B30C_SW(t1 + 20u, lg->gte_mfc2(13));   /* 8001FE28 */
    B30C_GTE_START();
    B30C_SW(t1 + 32u, lg->gte_mfc2(14));   /* 8001FE2C */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 24u);
    lg->gte_mtc2(0, w_);   /* 8001FE30 */
    B30C_GTE_START();
    B30C_LW(w_, s0 + 28u);
    lg->gte_mtc2(1, w_);   /* 8001FE34 */
    B30C_LW(s4, s0 + 40u);   /* 8001FE38 */
    B30C_LW(t8, sp + 108u);   /* 8001FE3C */
    B30C_GTE_START();
    lg->gte_cop2(0x0180001u);   /* 8001FE40 */
    B30C_LW(v1, sp + 104u);   /* 8001FE44 */
    s4 = s4 | t8;   /* 8001FE48 */
    B30C_LW(s5, s0 + 56u);   /* 8001FE4C */
    B30C_LW(v0, sp + 92u);   /* 8001FE50 */
    B30C_LW(t8, s0 + 60u);   /* 8001FE54 */
    B30C_GTE_START();
    lg->gte_cop2(0x168002Eu);   /* 8001FE58 */
    if (add_overflows(s5, v0)) goto fail;
    s5 = s5 + v0;   /* 8001FE5C */
    t8 = t8 | v1;   /* 8001FE60 */
    B30C_GTE_START();
    s3 = lg->gte_mfc2(7);   /* 8001FE64 */
    B30C_LW(v0, sp + 88u);   /* 8001FE68 */
    v1 = (int32_t)s3 < 32 ? 1u : 0u;   /* 8001FE6C */
    /* 8001FE70 */ if (v1 != 0u) {
        s3 = (uint32_t)((int32_t)s3 >> 3);
        goto L_8001FEE0;
    }
    s3 = (uint32_t)((int32_t)s3 >> 3);   /* 8001FE74 */
    B30C_LW(v1, sp + 96u);   /* 8001FE78 */
    if (sub_overflows(s3, v0)) goto fail;
    s3 = s3 - v0;   /* 8001FE7C */
    if (add_overflows(s3, v1)) goto fail;
    s3 = s3 + v1;   /* 8001FE80 */
    B30C_LW(v1, sp + 100u);   /* 8001FE84 */
    /* nop */   /* 8001FE88 */
    s3 = s3 & v1;   /* 8001FE8C */
    if (add_overflows(t2, s3)) goto fail;
    v1 = t2 + s3;   /* 8001FE90 */
    B30C_LW(v0, v1 + 0u);   /* 8001FE94 */
    B30C_GTE_START();
    B30C_SW(t1 + 44u, lg->gte_mfc2(14));   /* 8001FE98 */
    B30C_SW(t1 + 4u, s4);   /* 8001FE9C */
    B30C_SW(t1 + 12u, s5);   /* 8001FEA0 */
    B30C_SW(t1 + 24u, t8);   /* 8001FEA4 */
    B30C_SW(t1 + 36u, t9);   /* 8001FEA8 */
    s5 = v0 & t4;   /* 8001FEAC */
    s5 = s5 | t5;   /* 8001FEB0 */
    B30C_SW(t1 + 0u, s5);   /* 8001FEB4 */
    s5 = t1 & t4;   /* 8001FEB8 */
    B30C_SW(v1 + 0u, s5);   /* 8001FEBC */
    B30C_LW(s4, s0 + 44u);   /* 8001FEC0 */
    B30C_LW(s5, s0 + 48u);   /* 8001FEC4 */
    B30C_LW(t9, s0 + 52u);   /* 8001FEC8 */
    B30C_SW(t1 + 16u, s4);   /* 8001FECC */
    B30C_SW(t1 + 28u, s5);   /* 8001FED0 */
    B30C_SW(t1 + 40u, t9);   /* 8001FED4 */
    if (add_overflows(t0, 1u)) goto fail;
    t0 = t0 + 1u;   /* 8001FED8 */
    if (add_overflows(t1, 52u)) goto fail;
    t1 = t1 + 52u;   /* 8001FEDC */
L_8001FEE0:
    /* 8001FEE0 */ if ((int32_t)s2 > 0) {
        if (add_overflows(s0, 64u)) goto fail;
        s0 = s0 + 64u;
        goto L_8001FDD8;
    }
    if (add_overflows(s0, 64u)) goto fail;
    s0 = s0 + 64u;   /* 8001FEE4 */
    /* 8001FEE8 */
    s1 = a0;
    goto L_8001EC90;

L_8001FF1C:
    /* nop */   /* 8001FF1C */
    /* 8001FF20 */
    /* nop */
    goto L_8001FF34;
L_8001FF28:
    /* nop */   /* 8001FF28 */
    /* 8001FF2C */
    /* nop */
    goto L_8001FF34;
L_8001FF34:
    at = 0x80070000u;   /* 8001FF34 */
    B30C_SW(at - 29952u, t0);   /* 8001FF38 */
    at = 0x80070000u;   /* 8001FF3C */
    B30C_SW(at - 29956u, t1);   /* 8001FF40 */
    goto done;

done:
    (void)at; (void)v0; (void)v1; (void)t3; (void)t5; (void)t7; (void)t8; (void)tgt; (void)w_; (void)a3; (void)a2; (void)a1; (void)s6;
    return 1;
fail:
    if (started)
        gte_undo(g);
    b13_undo(g);
    return 0;
}

#undef B30C_LW
#undef B30C_SW
#undef B30C_STEP
#undef B30C_GTE_START
