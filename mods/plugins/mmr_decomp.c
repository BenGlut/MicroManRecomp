/* Micro Maniacs (PAL, SLES-01921): game functions replaced by hand-decompiled C, as a
 * trusted static plugin (package mods/preloaded/packages/mmr.decomp).
 *
 * The first step of a progressive decompilation: each original stays listed in
 * game.toml [recompiler] mod_function_entry_funcs so the runtime can divert it, and the
 * C version lives in mmr_decomp_core.c (tested offline against the data formats).
 *   0x80029330  trigger code of a floor sub-cell (chunk 20 patterns)
 *   0x800293AC  material of a floor sub-cell (chunk 21 patterns)
 * Batch 2 (math helpers, feature test, pad actions, table lookups, racer move mode):
 *   0x80019CDC FixDiv, 0x8001A60C VecScale, 0x8001A684 VecDiv, 0x8001A6A0 VecDot,
 *   0x8001A520 VecCross, 0x8002FB10 FeatureOn, 0x8002E500 PadAction, 0x800294C4 NodeGet,
 *   0x8002A678 MaterialGet, 0x80039204 RacerSetMoveMode, GAME.BIN 0x80093DD0 PolyTrigger,
 *   GAME.BIN 0x80093DDC PolyMaterial.
 * Batch 3 (racer helpers, pad / player port tables, state-machine tables, small writers):
 *   0x80039260 RacerPartNode, 0x80038EE0 RacerAtRank, 0x80039040 RacerRootMatrix,
 *   0x8003976C RacerHeadingToNode, 0x8002E6A8 PadIsConnected, 0x8002E720 PadPortType,
 *   0x8002E73C PlayerPort, 0x8002E8F4 PadConfig, 0x80053360 StateGet, 0x80053388 StatePending,
 *   0x800533C4 StateInfoFlags, 0x800533DC StateFlagsOfSlot, 0x80053540 StateJustEntered,
 *   0x8001A960 MatrixIdentity, 0x80026840 InstanceSetPosition, 0x8003356C RacerAddExternalPush.
 * Batch 4 (race code in GAME.BIN, 0x80084B40 slot; no other overlay has a function at these addresses):
 *   0x80093FD4 RacerCellSpeedHint, 0x8009449C ObjectPositionGet, 0x80094594 TriggerFallReason,
 *   0x800A2EE8 BestLapCompare, 0x800AB85C AngleMidpoint, 0x800ABD58 RacerEffectUnlink,
 *   0x800AD160 DustEffectUpdate, 0x800B7804 GhostIsNewBest, 0x800B7F6C GhostDisarm,
 *   0x800B7210 TargetMarksAge, 0x800B3868 / 0x800B38E8 / 0x800B3968 / 0x800B39EC / 0x800B3A6C /
 *   0x800B3AEC EffectOldestFind (Roach1, Waldo, Beatbox, Toxin, Roach2, Vortex).
 * Both run every frame for every racer. The C code only reads guest memory and returns
 * the same value in v0, so the game computes exactly what it computed before.
 * TCP: {"cmd":"mod_cmd","name":"mmr_decomp_stats"} reports how often each ran. */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "cpu_state.h"
#include "mod_plugins.h"
#include "mmr_decomp_core.h"

static const MmrGuest k_guest = {psx_mod_read_word,  psx_mod_read_half,  psx_mod_read_byte,
                                 psx_mod_write_word, psx_mod_write_half, psx_mod_write_byte};
static uint64_t g_calls_trigger, g_calls_material;
static uint64_t g_calls_fix_div, g_calls_vec_scale, g_calls_vec_div, g_calls_vec_dot,
    g_calls_vec_cross, g_calls_feature_on, g_calls_pad_action, g_calls_node_get,
    g_calls_material_get, g_calls_move_mode, g_calls_poly_trigger, g_calls_poly_material;

/* batch 3 counters */
static uint64_t g_calls_racer_part_node, g_calls_racer_at_rank, g_calls_racer_root_matrix, g_calls_racer_heading_to_node, g_calls_pad_is_connected, g_calls_pad_port_type, g_calls_player_port, g_calls_pad_config, g_calls_state_get, g_calls_state_pending, g_calls_state_info_flags, g_calls_state_flags_of_slot, g_calls_state_just_entered, g_calls_matrix_identity, g_calls_instance_set_position, g_calls_racer_add_external_push;

static int replace_pattern(struct CPUState* cpu, uint32_t table, uint64_t* calls)
{
    uint32_t out;
    if (!mmr_pattern_byte(&k_guest, table, cpu->gpr[4], cpu->gpr[5], &out))
        return 0;                                     /* untouched: original runs */
    cpu->gpr[2] = out;                                /* v0 */
    ++*calls;
    return 1;
}

static int trigger_code(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    return replace_pattern(cpu, MMR_TRIGGER_TABLE, &g_calls_trigger);
}

static int material(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    return replace_pattern(cpu, MMR_MATERIAL_TABLE, &g_calls_material);
}

/* ---- batch 2: arguments in a0..a3 (gpr[4..7]), result in v0 (gpr[2]) ---- */

static int fix_div(struct CPUState* cpu, uint32_t address)
{
    uint32_t out;
    (void)address;
    if (!mmr_fix_div(cpu->gpr[4], cpu->gpr[5], &out))
        return 0;                                     /* divide by zero: original runs */
    cpu->gpr[2] = out;
    ++g_calls_fix_div;
    return 1;
}

static int vec_scale(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_vec_scale(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]);
    ++g_calls_vec_scale;
    return 1;
}

static int vec_div(struct CPUState* cpu, uint32_t address)
{
    uint32_t q;
    (void)address;
    if (!mmr_vec_div(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &q))
        return 0;
    cpu->gpr[2] = q;
    ++g_calls_vec_div;
    return 1;
}

static int vec_dot(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_vec_dot(&k_guest, cpu->gpr[4], cpu->gpr[5]);
    ++g_calls_vec_dot;
    return 1;
}

static int vec_cross(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    mmr_vec_cross(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]);
    ++g_calls_vec_cross;
    return 1;
}

static int feature_on(struct CPUState* cpu, uint32_t address)
{
    uint32_t out;
    (void)address;
    if (!mmr_feature_on(&k_guest, cpu->gpr[4], &out))
        return 0;
    cpu->gpr[2] = out;
    ++g_calls_feature_on;
    return 1;
}

static int pad_action(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_pad_action(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]);
    ++g_calls_pad_action;
    return 1;
}

static int node_get(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_node_get(&k_guest, cpu->gpr[4]);
    ++g_calls_node_get;
    return 1;
}

static int material_get(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_material_get(&k_guest, cpu->gpr[4]);
    ++g_calls_material_get;
    return 1;
}

static int move_mode(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_racer_set_move_mode(&k_guest, cpu->gpr[4], cpu->gpr[5]);
    ++g_calls_move_mode;
    return 1;
}

static int poly_trigger(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_poly_trigger(&k_guest, cpu->gpr[4]);
    ++g_calls_poly_trigger;
    return 1;
}

static int poly_material(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_poly_material(&k_guest, cpu->gpr[4]);
    ++g_calls_poly_material;
    return 1;
}

/* ---- batch 3: racer helpers, pad ports, state tables, small writers (never decline) ---- */

static int racer_part_node(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_racer_part_node(&k_guest, cpu->gpr[4], cpu->gpr[5]);
    ++g_calls_racer_part_node;
    return 1;
}

static int racer_at_rank(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_racer_at_rank(&k_guest, cpu->gpr[4]);
    ++g_calls_racer_at_rank;
    return 1;
}

static int racer_root_matrix(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_racer_root_matrix(&k_guest, cpu->gpr[4]);
    ++g_calls_racer_root_matrix;
    return 1;
}

static int racer_heading_to_node(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_racer_heading_to_node(&k_guest, cpu->gpr[4]);
    ++g_calls_racer_heading_to_node;
    return 1;
}

static int pad_is_connected(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_pad_is_connected(&k_guest, cpu->gpr[4]);
    ++g_calls_pad_is_connected;
    return 1;
}

static int pad_port_type(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_pad_port_type(&k_guest, cpu->gpr[4]);
    ++g_calls_pad_port_type;
    return 1;
}

static int player_port(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_player_port(&k_guest, cpu->gpr[4]);
    ++g_calls_player_port;
    return 1;
}

static int pad_config(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_pad_config(&k_guest, cpu->gpr[4]);
    ++g_calls_pad_config;
    return 1;
}

static int state_get(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_state_get(&k_guest, cpu->gpr[4], cpu->gpr[5]);
    ++g_calls_state_get;
    return 1;
}

static int state_pending(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_state_pending(&k_guest, cpu->gpr[4], cpu->gpr[5]);
    ++g_calls_state_pending;
    return 1;
}

static int state_info_flags(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_state_info_flags(&k_guest, cpu->gpr[4], cpu->gpr[5]);
    ++g_calls_state_info_flags;
    return 1;
}

static int state_flags_of_slot(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_state_flags_of_slot(&k_guest, cpu->gpr[4], cpu->gpr[5]);
    ++g_calls_state_flags_of_slot;
    return 1;
}

static int state_just_entered(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_state_just_entered(&k_guest, cpu->gpr[4]);
    ++g_calls_state_just_entered;
    return 1;
}

static int matrix_identity(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_matrix_identity(&k_guest, cpu->gpr[4]);
    ++g_calls_matrix_identity;
    return 1;
}

static int instance_set_position(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_instance_set_position(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]);
    ++g_calls_instance_set_position;
    return 1;
}

static int racer_add_external_push(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_racer_add_external_push(&k_guest, cpu->gpr[4], cpu->gpr[5]);
    ++g_calls_racer_add_external_push;
    return 1;
}

/* ---- batch 4: race code in GAME.BIN (never decline; v0 as the MIPS leaves it) ---- */

enum {
    B4_CELL_SPEED_HINT, B4_OBJECT_POSITION_GET, B4_TRIGGER_FALL_REASON, B4_BEST_LAP_COMPARE,
    B4_ANGLE_MIDPOINT, B4_RACER_EFFECT_UNLINK, B4_DUST_EFFECT_UPDATE, B4_GHOST_IS_NEW_BEST,
    B4_GHOST_DISARM, B4_TARGET_MARKS_AGE, B4_FIND_ROACH1, B4_FIND_WALDO, B4_FIND_BEATBOX,
    B4_FIND_TOXIN, B4_FIND_ROACH2, B4_FIND_VORTEX, B4_COUNT
};
static uint64_t g_calls_b4[B4_COUNT];
static const char* const k_b4_names[B4_COUNT] = {
    "racer_cell_speed_hint", "object_position_get", "trigger_fall_reason", "best_lap_compare",
    "angle_midpoint", "racer_effect_unlink", "dust_effect_update", "ghost_is_new_best",
    "ghost_disarm", "target_marks_age", "effect_oldest_find_roach1", "effect_oldest_find_waldo",
    "effect_oldest_find_beatbox", "effect_oldest_find_toxin", "effect_oldest_find_roach2",
    "effect_oldest_find_vortex"};

#define B4_CALLBACK(fn, id, call)                                  \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b4[id];                                          \
        return 1;                                                  \
    }
B4_CALLBACK(b4_cell_speed_hint, B4_CELL_SPEED_HINT, mmr_racer_cell_speed_hint(&k_guest, cpu->gpr[4]))
B4_CALLBACK(b4_object_position_get, B4_OBJECT_POSITION_GET, mmr_object_position_get(&k_guest, cpu->gpr[5], cpu->gpr[6]))
B4_CALLBACK(b4_trigger_fall_reason, B4_TRIGGER_FALL_REASON, mmr_trigger_fall_reason(cpu->gpr[4]))
B4_CALLBACK(b4_best_lap_compare, B4_BEST_LAP_COMPARE, mmr_best_lap_compare(&k_guest, cpu->gpr[4], cpu->gpr[5]))
static int b4_angle_midpoint(struct CPUState* cpu, uint32_t address)
{
    uint32_t out;
    (void)address;
    if (!mmr_angle_midpoint(cpu->gpr[4], cpu->gpr[5], &out))
        return 0;                                     /* the original would loop forever: let it */
    cpu->gpr[2] = out;
    ++g_calls_b4[B4_ANGLE_MIDPOINT];
    return 1;
}
B4_CALLBACK(b4_racer_effect_unlink, B4_RACER_EFFECT_UNLINK, mmr_racer_effect_unlink(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B4_CALLBACK(b4_dust_effect_update, B4_DUST_EFFECT_UPDATE, mmr_dust_effect_update(&k_guest, cpu->gpr[5]))
B4_CALLBACK(b4_ghost_is_new_best, B4_GHOST_IS_NEW_BEST, mmr_ghost_is_new_best(&k_guest, cpu->gpr[4]))
B4_CALLBACK(b4_ghost_disarm, B4_GHOST_DISARM, mmr_ghost_disarm(&k_guest))
B4_CALLBACK(b4_target_marks_age, B4_TARGET_MARKS_AGE, mmr_target_marks_age(&k_guest))
B4_CALLBACK(b4_find_roach1, B4_FIND_ROACH1, mmr_effect_oldest_find_roach1(&k_guest, cpu->gpr[4]))
B4_CALLBACK(b4_find_waldo, B4_FIND_WALDO, mmr_effect_oldest_find_waldo(&k_guest, cpu->gpr[4]))
B4_CALLBACK(b4_find_beatbox, B4_FIND_BEATBOX, mmr_effect_oldest_find_beatbox(&k_guest, cpu->gpr[4]))
B4_CALLBACK(b4_find_toxin, B4_FIND_TOXIN, mmr_effect_oldest_find_toxin(&k_guest, cpu->gpr[4]))
B4_CALLBACK(b4_find_roach2, B4_FIND_ROACH2, mmr_effect_oldest_find_roach2(&k_guest, cpu->gpr[4]))
B4_CALLBACK(b4_find_vortex, B4_FIND_VORTEX, mmr_effect_oldest_find_vortex(&k_guest, cpu->gpr[4]))

static void register_batch4(void)
{
    int i;
    for (i = 0; i < B4_COUNT; ++i)
        g_calls_b4[i] = 0;
}

static void decomp_activate(void)
{
    g_calls_trigger = g_calls_material = 0;
    g_calls_fix_div = g_calls_vec_scale = g_calls_vec_div = g_calls_vec_dot = 0;
    g_calls_vec_cross = g_calls_feature_on = g_calls_pad_action = g_calls_node_get = 0;
    g_calls_material_get = g_calls_move_mode = g_calls_poly_trigger = g_calls_poly_material = 0;
    g_calls_racer_part_node = 0;
    g_calls_racer_at_rank = 0;
    g_calls_racer_root_matrix = 0;
    g_calls_racer_heading_to_node = 0;
    g_calls_pad_is_connected = 0;
    g_calls_pad_port_type = 0;
    g_calls_player_port = 0;
    g_calls_pad_config = 0;
    g_calls_state_get = 0;
    g_calls_state_pending = 0;
    g_calls_state_info_flags = 0;
    g_calls_state_flags_of_slot = 0;
    g_calls_state_just_entered = 0;
    g_calls_matrix_identity = 0;
    g_calls_instance_set_position = 0;
    g_calls_racer_add_external_push = 0;
    register_batch4();
}

static int decomp_stats(const char* args, char* reply, int cap)
{
    (void)args;
    snprintf(reply, (size_t)cap,
             "trigger=%llu material=%llu fix_div=%llu vec_scale=%llu vec_div=%llu vec_dot=%llu "
             "vec_cross=%llu feature_on=%llu pad_action=%llu node_get=%llu material_get=%llu "
             "move_mode=%llu poly_trigger=%llu poly_material=%llu "
             "racer_part_node=%llu racer_at_rank=%llu racer_root_matrix=%llu racer_heading_to_node=%llu pad_is_connected=%llu pad_port_type=%llu player_port=%llu pad_config=%llu state_get=%llu state_pending=%llu state_info_flags=%llu state_flags_of_slot=%llu state_just_entered=%llu matrix_identity=%llu instance_set_position=%llu racer_add_external_push=%llu",
             (unsigned long long)g_calls_trigger, (unsigned long long)g_calls_material,
             (unsigned long long)g_calls_fix_div, (unsigned long long)g_calls_vec_scale,
             (unsigned long long)g_calls_vec_div, (unsigned long long)g_calls_vec_dot,
             (unsigned long long)g_calls_vec_cross, (unsigned long long)g_calls_feature_on,
             (unsigned long long)g_calls_pad_action, (unsigned long long)g_calls_node_get,
             (unsigned long long)g_calls_material_get, (unsigned long long)g_calls_move_mode,
             (unsigned long long)g_calls_poly_trigger, (unsigned long long)g_calls_poly_material,
             (unsigned long long)g_calls_racer_part_node, (unsigned long long)g_calls_racer_at_rank, (unsigned long long)g_calls_racer_root_matrix, (unsigned long long)g_calls_racer_heading_to_node, (unsigned long long)g_calls_pad_is_connected, (unsigned long long)g_calls_pad_port_type, (unsigned long long)g_calls_player_port, (unsigned long long)g_calls_pad_config, (unsigned long long)g_calls_state_get, (unsigned long long)g_calls_state_pending, (unsigned long long)g_calls_state_info_flags, (unsigned long long)g_calls_state_flags_of_slot, (unsigned long long)g_calls_state_just_entered, (unsigned long long)g_calls_matrix_identity, (unsigned long long)g_calls_instance_set_position, (unsigned long long)g_calls_racer_add_external_push);
    {                                                 /* batch 4 counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B4_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b4_names[i],
                                     (unsigned long long)g_calls_b4[i]);
    }
    return 0;
}

/* Function overrides (runtime/include/func_override.h, package-gated through
 * psx_mod_register_function_override): armed only while the package plan selects the
 * plugin "mmr.decomp.floor". They need no game.toml entry and no regeneration, and the
 * table holds up to 128 overrides (the old mod_function_entry_funcs path stops at 64).
 * GAME.BIN entries carry the first two instruction words of the original as a residency
 * guard, so nothing fires while another overlay sits at that address.
 * credit = guest cycles charged per handled call: the original's straight-line length up
 * to its jr ra (instructions, a lower bound; loops, loads and mult/div latency are not
 * counted). To be replaced by measured costs for the hot functions. */
static int ov_b4_cell_speed_hint(struct CPUState* cpu) { return b4_cell_speed_hint(cpu, 0u); }
static int ov_b4_object_position_get(struct CPUState* cpu) { return b4_object_position_get(cpu, 0u); }
static int ov_b4_trigger_fall_reason(struct CPUState* cpu) { return b4_trigger_fall_reason(cpu, 0u); }
static int ov_b4_best_lap_compare(struct CPUState* cpu) { return b4_best_lap_compare(cpu, 0u); }
static int ov_b4_angle_midpoint(struct CPUState* cpu) { return b4_angle_midpoint(cpu, 0u); }
static int ov_b4_racer_effect_unlink(struct CPUState* cpu) { return b4_racer_effect_unlink(cpu, 0u); }
static int ov_b4_dust_effect_update(struct CPUState* cpu) { return b4_dust_effect_update(cpu, 0u); }
static int ov_b4_ghost_is_new_best(struct CPUState* cpu) { return b4_ghost_is_new_best(cpu, 0u); }
static int ov_b4_ghost_disarm(struct CPUState* cpu) { return b4_ghost_disarm(cpu, 0u); }
static int ov_b4_target_marks_age(struct CPUState* cpu) { return b4_target_marks_age(cpu, 0u); }
static int ov_b4_find_roach1(struct CPUState* cpu) { return b4_find_roach1(cpu, 0u); }
static int ov_b4_find_waldo(struct CPUState* cpu) { return b4_find_waldo(cpu, 0u); }
static int ov_b4_find_beatbox(struct CPUState* cpu) { return b4_find_beatbox(cpu, 0u); }
static int ov_b4_find_toxin(struct CPUState* cpu) { return b4_find_toxin(cpu, 0u); }
static int ov_b4_find_roach2(struct CPUState* cpu) { return b4_find_roach2(cpu, 0u); }
static int ov_b4_find_vortex(struct CPUState* cpu) { return b4_find_vortex(cpu, 0u); }
static int ov_trigger_code(struct CPUState* cpu) { return trigger_code(cpu, 0u); }
static int ov_material(struct CPUState* cpu) { return material(cpu, 0u); }
static int ov_fix_div(struct CPUState* cpu) { return fix_div(cpu, 0u); }
static int ov_vec_scale(struct CPUState* cpu) { return vec_scale(cpu, 0u); }
static int ov_vec_div(struct CPUState* cpu) { return vec_div(cpu, 0u); }
static int ov_vec_dot(struct CPUState* cpu) { return vec_dot(cpu, 0u); }
static int ov_vec_cross(struct CPUState* cpu) { return vec_cross(cpu, 0u); }
static int ov_feature_on(struct CPUState* cpu) { return feature_on(cpu, 0u); }
static int ov_pad_action(struct CPUState* cpu) { return pad_action(cpu, 0u); }
static int ov_node_get(struct CPUState* cpu) { return node_get(cpu, 0u); }
static int ov_material_get(struct CPUState* cpu) { return material_get(cpu, 0u); }
static int ov_move_mode(struct CPUState* cpu) { return move_mode(cpu, 0u); }
static int ov_poly_trigger(struct CPUState* cpu) { return poly_trigger(cpu, 0u); }
static int ov_poly_material(struct CPUState* cpu) { return poly_material(cpu, 0u); }
static int ov_racer_part_node(struct CPUState* cpu) { return racer_part_node(cpu, 0u); }
static int ov_racer_at_rank(struct CPUState* cpu) { return racer_at_rank(cpu, 0u); }
static int ov_racer_root_matrix(struct CPUState* cpu) { return racer_root_matrix(cpu, 0u); }
static int ov_racer_heading_to_node(struct CPUState* cpu) { return racer_heading_to_node(cpu, 0u); }
static int ov_pad_is_connected(struct CPUState* cpu) { return pad_is_connected(cpu, 0u); }
static int ov_pad_port_type(struct CPUState* cpu) { return pad_port_type(cpu, 0u); }
static int ov_player_port(struct CPUState* cpu) { return player_port(cpu, 0u); }
static int ov_pad_config(struct CPUState* cpu) { return pad_config(cpu, 0u); }
static int ov_state_get(struct CPUState* cpu) { return state_get(cpu, 0u); }
static int ov_state_pending(struct CPUState* cpu) { return state_pending(cpu, 0u); }
static int ov_state_info_flags(struct CPUState* cpu) { return state_info_flags(cpu, 0u); }
static int ov_state_flags_of_slot(struct CPUState* cpu) { return state_flags_of_slot(cpu, 0u); }
static int ov_state_just_entered(struct CPUState* cpu) { return state_just_entered(cpu, 0u); }
static int ov_matrix_identity(struct CPUState* cpu) { return matrix_identity(cpu, 0u); }
static int ov_instance_set_position(struct CPUState* cpu) { return instance_set_position(cpu, 0u); }
static int ov_racer_add_external_push(struct CPUState* cpu) { return racer_add_external_push(cpu, 0u); }

static const uint32_t g_guard_b4_cell_speed_hint[2] = {0x8C8502E0u, 0x00000000u};
static const uint32_t g_guard_b4_object_position_get[2] = {0x8CA20024u, 0x00000000u};
static const uint32_t g_guard_b4_trigger_fall_reason[2] = {0x2482FFCDu, 0x2C420002u};
static const uint32_t g_guard_b4_best_lap_compare[2] = {0x3C068007u, 0x24C682C8u};
static const uint32_t g_guard_b4_angle_midpoint[2] = {0x00A03021u, 0x00803821u};
static const uint32_t g_guard_b4_racer_effect_unlink[2] = {0x8C8202ACu, 0x00000000u};
static const uint32_t g_guard_b4_dust_effect_update[2] = {0x8CA20060u, 0x00000000u};
static const uint32_t g_guard_b4_ghost_is_new_best[2] = {0x3C027FFFu, 0x8C850240u};
static const uint32_t g_guard_b4_ghost_disarm[2] = {0x3C05FFFEu, 0x34A5FFFFu};
static const uint32_t g_guard_b4_target_marks_age[2] = {0x3C028006u, 0x24435A0Cu};
static const uint32_t g_guard_b4_find_roach1[2] = {0x8C83001Cu, 0x24020003u};
static const uint32_t g_guard_b4_find_waldo[2] = {0x8C83001Cu, 0x24020003u};
static const uint32_t g_guard_b4_find_beatbox[2] = {0x8C83001Cu, 0x24020003u};
static const uint32_t g_guard_b4_find_toxin[2] = {0x8C83001Cu, 0x24020003u};
static const uint32_t g_guard_b4_find_roach2[2] = {0x8C83001Cu, 0x24020003u};
static const uint32_t g_guard_b4_find_vortex[2] = {0x8C83001Cu, 0x24020003u};
static const uint32_t g_guard_poly_trigger[2] = {0x9482001Eu, 0x03E00008u};
static const uint32_t g_guard_poly_material[2] = {0x9482001Eu, 0x00000000u};

typedef struct { uint32_t addr; const char* label; PSXModFunctionOverrideFn fn; const uint32_t* guard; int32_t credit; } MmrOverride;

static const MmrOverride k_overrides[] = {
    {0x80093FD4u, "b4_cell_speed_hint", ov_b4_cell_speed_hint, g_guard_b4_cell_speed_hint, 15},
    {0x8009449Cu, "b4_object_position_get", ov_b4_object_position_get, g_guard_b4_object_position_get, 15},
    {0x80094594u, "b4_trigger_fall_reason", ov_b4_trigger_fall_reason, g_guard_b4_trigger_fall_reason, 23},
    {0x800A2EE8u, "b4_best_lap_compare", ov_b4_best_lap_compare, g_guard_b4_best_lap_compare, 14},
    {0x800AB85Cu, "b4_angle_midpoint", ov_b4_angle_midpoint, g_guard_b4_angle_midpoint, 43},
    {0x800ABD58u, "b4_racer_effect_unlink", ov_b4_racer_effect_unlink, g_guard_b4_racer_effect_unlink, 7},
    {0x800AD160u, "b4_dust_effect_update", ov_b4_dust_effect_update, g_guard_b4_dust_effect_update, 7},
    {0x800B7804u, "b4_ghost_is_new_best", ov_b4_ghost_is_new_best, g_guard_b4_ghost_is_new_best, 7},
    {0x800B7F6Cu, "b4_ghost_disarm", ov_b4_ghost_disarm, g_guard_b4_ghost_disarm, 14},
    {0x800B7210u, "b4_target_marks_age", ov_b4_target_marks_age, g_guard_b4_target_marks_age, 41},
    {0x800B3868u, "b4_find_roach1", ov_b4_find_roach1, g_guard_b4_find_roach1, 32},
    {0x800B38E8u, "b4_find_waldo", ov_b4_find_waldo, g_guard_b4_find_waldo, 32},
    {0x800B3968u, "b4_find_beatbox", ov_b4_find_beatbox, g_guard_b4_find_beatbox, 33},
    {0x800B39ECu, "b4_find_toxin", ov_b4_find_toxin, g_guard_b4_find_toxin, 32},
    {0x800B3A6Cu, "b4_find_roach2", ov_b4_find_roach2, g_guard_b4_find_roach2, 32},
    {0x800B3AECu, "b4_find_vortex", ov_b4_find_vortex, g_guard_b4_find_vortex, 32},
    {0x80029330u, "trigger_code", ov_trigger_code, NULL, 16},
    {0x800293ACu, "material", ov_material, NULL, 16},
    {0x80019CDCu, "fix_div", ov_fix_div, NULL, 12},
    {0x8001A60Cu, "vec_scale", ov_vec_scale, NULL, 30},
    {0x8001A684u, "vec_div", ov_vec_div, NULL, 38},
    {0x8001A6A0u, "vec_dot", ov_vec_dot, NULL, 31},
    {0x8001A520u, "vec_cross", ov_vec_cross, NULL, 59},
    {0x8002FB10u, "feature_on", ov_feature_on, NULL, 24},
    {0x8002E500u, "pad_action", ov_pad_action, NULL, 23},
    {0x800294C4u, "node_get", ov_node_get, NULL, 14},
    {0x8002A678u, "material_get", ov_material_get, NULL, 7},
    {0x80039204u, "move_mode", ov_move_mode, NULL, 10},
    {0x80093DD0u, "poly_trigger", ov_poly_trigger, g_guard_poly_trigger, 3},
    {0x80093DDCu, "poly_material", ov_poly_material, g_guard_poly_material, 5},
    {0x80039260u, "racer_part_node", ov_racer_part_node, NULL, 24},
    {0x80038EE0u, "racer_at_rank", ov_racer_at_rank, NULL, 23},
    {0x80039040u, "racer_root_matrix", ov_racer_root_matrix, NULL, 5},
    {0x8003976Cu, "racer_heading_to_node", ov_racer_heading_to_node, NULL, 4},
    {0x8002E6A8u, "pad_is_connected", ov_pad_is_connected, NULL, 6},
    {0x8002E720u, "pad_port_type", ov_pad_port_type, NULL, 7},
    {0x8002E73Cu, "player_port", ov_player_port, NULL, 8},
    {0x8002E8F4u, "pad_config", ov_pad_config, NULL, 11},
    {0x80053360u, "state_get", ov_state_get, NULL, 10},
    {0x80053388u, "state_pending", ov_state_pending, NULL, 13},
    {0x800533C4u, "state_info_flags", ov_state_info_flags, NULL, 6},
    {0x800533DCu, "state_flags_of_slot", ov_state_flags_of_slot, NULL, 13},
    {0x80053540u, "state_just_entered", ov_state_just_entered, NULL, 12},
    {0x8001A960u, "matrix_identity", ov_matrix_identity, NULL, 16},
    {0x80026840u, "instance_set_position", ov_instance_set_position, NULL, 10},
    {0x8003356Cu, "racer_add_external_push", ov_racer_add_external_push, NULL, 16}
};

static void register_overrides(void)
{
    char id[64];
    for (size_t i = 0; i < sizeof k_overrides / sizeof k_overrides[0]; i++) {
        const MmrOverride* o = &k_overrides[i];
        snprintf(id, sizeof id, "mmr.decomp.floor:%s", o->label);
        psx_mod_register_function_override(id, o->addr, o->fn, o->guard, o->guard ? 2 : 0, o->credit);
    }
}

PSX_MOD_CONSTRUCTOR(mmr_decomp_register)
{
    psx_mod_register_activation_plugin("mmr.decomp.floor", decomp_activate);
    register_overrides();
    psx_mod_register_command("mmr_decomp_stats", decomp_stats);
}
