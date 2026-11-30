/* Micro Maniacs (PAL, SLES-01921): game functions replaced by hand-decompiled C, as a
 * trusted static plugin (package mods/preloaded/packages/mmr.decomp).
 *
 * The first step of a progressive decompilation: each original stays listed in
 * game.toml [recompiler] mod_function_entry_funcs so the runtime can divert it, and the
 * C version lives in mmr_decomp_core.c (tested offline against the data formats).
 *   0x80029330  trigger code of a floor sub-cell (chunk 20 patterns)
 *   0x800293AC  material of a floor sub-cell (chunk 21 patterns)
 * Both run every frame for every racer. The C code only reads guest memory and returns
 * the same value in v0, so the game computes exactly what it computed before.
 * TCP: {"cmd":"mod_cmd","name":"mmr_decomp_stats"} reports how often each ran. */

#include <stdint.h>
#include <stdio.h>

#include "cpu_state.h"
#include "mod_plugins.h"
#include "mmr_decomp_core.h"

static const MmrGuest k_guest = {psx_mod_read_word, psx_mod_read_half, psx_mod_read_byte};
static uint64_t g_calls_trigger, g_calls_material;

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

static void decomp_activate(void)
{
    g_calls_trigger = g_calls_material = 0;
    psx_mod_set_function_replacement(0x80029330u, trigger_code);
    psx_mod_set_function_replacement(0x800293ACu, material);
}

static int decomp_stats(const char* args, char* reply, int cap)
{
    (void)args;
    snprintf(reply, (size_t)cap, "trigger=%llu material=%llu",
             (unsigned long long)g_calls_trigger, (unsigned long long)g_calls_material);
    return 0;
}

PSX_MOD_CONSTRUCTOR(mmr_decomp_register)
{
    psx_mod_register_activation_plugin("mmr.decomp.floor", decomp_activate);
    psx_mod_register_command("mmr_decomp_stats", decomp_stats);
}
