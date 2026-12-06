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
 * Both run every frame for every racer. The C code only reads guest memory and returns
 * the same value in v0, so the game computes exactly what it computed before.
 * TCP: {"cmd":"mod_cmd","name":"mmr_decomp_stats"} reports how often each ran. */

#include <stdint.h>
#include <stdio.h>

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
    psx_mod_set_function_replacement(0x80029330u, trigger_code);
    psx_mod_set_function_replacement(0x800293ACu, material);
    psx_mod_set_function_replacement(0x80019CDCu, fix_div);
    psx_mod_set_function_replacement(0x8001A60Cu, vec_scale);
    psx_mod_set_function_replacement(0x8001A684u, vec_div);
    psx_mod_set_function_replacement(0x8001A6A0u, vec_dot);
    psx_mod_set_function_replacement(0x8001A520u, vec_cross);
    psx_mod_set_function_replacement(0x8002FB10u, feature_on);
    psx_mod_set_function_replacement(0x8002E500u, pad_action);
    psx_mod_set_function_replacement(0x800294C4u, node_get);
    psx_mod_set_function_replacement(0x8002A678u, material_get);
    psx_mod_set_function_replacement(0x80039204u, move_mode);
    psx_mod_set_function_replacement(0x80093DD0u, poly_trigger);  /* GAME.BIN */
    psx_mod_set_function_replacement(0x80093DDCu, poly_material); /* GAME.BIN */
    psx_mod_set_function_replacement(0x80039260u, racer_part_node);
    psx_mod_set_function_replacement(0x80038EE0u, racer_at_rank);
    psx_mod_set_function_replacement(0x80039040u, racer_root_matrix);
    psx_mod_set_function_replacement(0x8003976Cu, racer_heading_to_node);
    psx_mod_set_function_replacement(0x8002E6A8u, pad_is_connected);
    psx_mod_set_function_replacement(0x8002E720u, pad_port_type);
    psx_mod_set_function_replacement(0x8002E73Cu, player_port);
    psx_mod_set_function_replacement(0x8002E8F4u, pad_config);
    psx_mod_set_function_replacement(0x80053360u, state_get);
    psx_mod_set_function_replacement(0x80053388u, state_pending);
    psx_mod_set_function_replacement(0x800533C4u, state_info_flags);
    psx_mod_set_function_replacement(0x800533DCu, state_flags_of_slot);
    psx_mod_set_function_replacement(0x80053540u, state_just_entered);
    psx_mod_set_function_replacement(0x8001A960u, matrix_identity);
    psx_mod_set_function_replacement(0x80026840u, instance_set_position);
    psx_mod_set_function_replacement(0x8003356Cu, racer_add_external_push);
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
    return 0;
}

PSX_MOD_CONSTRUCTOR(mmr_decomp_register)
{
    psx_mod_register_activation_plugin("mmr.decomp.floor", decomp_activate);
    psx_mod_register_command("mmr_decomp_stats", decomp_stats);
}
