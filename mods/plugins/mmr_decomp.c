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

static void decomp_activate(void)
{
    g_calls_trigger = g_calls_material = 0;
    g_calls_fix_div = g_calls_vec_scale = g_calls_vec_div = g_calls_vec_dot = 0;
    g_calls_vec_cross = g_calls_feature_on = g_calls_pad_action = g_calls_node_get = 0;
    g_calls_material_get = g_calls_move_mode = g_calls_poly_trigger = g_calls_poly_material = 0;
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
}

static int decomp_stats(const char* args, char* reply, int cap)
{
    (void)args;
    snprintf(reply, (size_t)cap,
             "trigger=%llu material=%llu fix_div=%llu vec_scale=%llu vec_div=%llu vec_dot=%llu "
             "vec_cross=%llu feature_on=%llu pad_action=%llu node_get=%llu material_get=%llu "
             "move_mode=%llu poly_trigger=%llu poly_material=%llu",
             (unsigned long long)g_calls_trigger, (unsigned long long)g_calls_material,
             (unsigned long long)g_calls_fix_div, (unsigned long long)g_calls_vec_scale,
             (unsigned long long)g_calls_vec_div, (unsigned long long)g_calls_vec_dot,
             (unsigned long long)g_calls_vec_cross, (unsigned long long)g_calls_feature_on,
             (unsigned long long)g_calls_pad_action, (unsigned long long)g_calls_node_get,
             (unsigned long long)g_calls_material_get, (unsigned long long)g_calls_move_mode,
             (unsigned long long)g_calls_poly_trigger, (unsigned long long)g_calls_poly_material);
    return 0;
}

PSX_MOD_CONSTRUCTOR(mmr_decomp_register)
{
    psx_mod_register_activation_plugin("mmr.decomp.floor", decomp_activate);
    psx_mod_register_command("mmr_decomp_stats", decomp_stats);
}
