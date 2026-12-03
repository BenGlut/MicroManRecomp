/* Micro Maniacs (PAL, SLES-01921): gameplay tuning as a trusted static plugin
 * (package mods/preloaded/packages/mmr.tuning).
 *
 * Gravity. Every gravity step in the game is FixMul(6021, frame time): 6021 units per
 * second added to a vertical velocity (docs/agent/decomp/locomotion.md, racer-physics.md):
 *   GAME 0x80091268 / 0x80091284  RacerHumanControl (human racers)
 *   GAME 0x80093F7C / 0x80093F98  RacerGravity (computer racers)
 *   SA_BIN module 9 (ROACH) 0x800CAEB8, link address (an attack object)
 * The constant is an immediate, so it cannot be changed in data. The plugin replaces
 * FixMul (EXE 0x80019CC0, listed in game.toml mod_function_entry_funcs): when the first
 * argument is 6021 it multiplies with the scaled gravity instead; any other call returns 0
 * so the original runs unchanged.
 *
 * FixMul(a, b) = bits 12..43 of the signed 64-bit product a * b (mult; mfhi << 20 | mflo >> 12).
 * TCP: {"cmd":"mod_cmd","name":"mmr_tuning_stats"} reports how many gravity steps ran. */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "cpu_state.h"
#include "mod_plugins.h"

#define MMR_FIXMUL          0x80019CC0u
#define MMR_GRAVITY         6021
#define MMR_GRAVITY_DEFAULT 50                   /* percent */

static int32_t g_gravity = MMR_GRAVITY;
static uint64_t g_gravity_calls;

static uint32_t fixmul(int32_t a, int32_t b)
{
    int64_t p = (int64_t)a * (int64_t)b;
    return (uint32_t)((uint64_t)p >> 12);        /* the low 32 bits of p >> 12 */
}

static int fixmul_gravity(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    if ((int32_t)cpu->gpr[4] != MMR_GRAVITY)
        return 0;                                /* not a gravity step: original runs */
    cpu->gpr[2] = fixmul(g_gravity, (int32_t)cpu->gpr[5]);
    ++g_gravity_calls;
    return 1;
}

static void gravity_activate(void)
{
    char value[16];
    long percent = MMR_GRAVITY_DEFAULT;
    if (psx_mod_current_option_value("percent", value, sizeof value)) {
        long n = strtol(value, NULL, 10);
        if (n >= 10 && n <= 300) percent = n;
    }
    g_gravity = (int32_t)(MMR_GRAVITY * percent / 100);
    g_gravity_calls = 0;
    psx_mod_set_function_replacement(MMR_FIXMUL, fixmul_gravity);
}

static int tuning_stats(const char* args, char* reply, int cap)
{
    (void)args;
    snprintf(reply, (size_t)cap, "gravity=%d gravity_steps=%llu", (int)g_gravity,
             (unsigned long long)g_gravity_calls);
    return 0;
}

PSX_MOD_CONSTRUCTOR(mmr_tuning_register)
{
    psx_mod_register_activation_plugin("mmr.tuning.gravity", gravity_activate);
    psx_mod_register_command("mmr_tuning_stats", tuning_stats);
}
