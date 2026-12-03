/* Micro Maniacs (PAL, SLES-01921): unlock every character and circuit by replacing the
 * game's own "is it open?" tests, as a trusted static plugin
 * (package mods/preloaded/packages/mmr.unlocks).
 *
 * The tests (docs/agent/decomp/charsel.md, tracksel.md):
 *   0x80042D5C  CharacterOpen(c)        1 if FeatureOn(0) or c < 8, else the four circuits of
 *                                       the character's group won by any profile
 *   0x80042C24  PlayerCharacterOpen     the same test, used for the AI opponent pool
 *   0x800430E0  CircuitOpen(n)          FeatureOn(1), or the four circuits of the bonus
 *                                       circuit's group won (cells 33-36)
 * Each replacement returns 1 in v0, which is what the original returns for an open
 * character or circuit, and changes nothing else. All three entries are listed in
 * game.toml [recompiler] mod_function_entry_funcs.
 * TCP: {"cmd":"mod_cmd","name":"mmr_unlocks_stats"} reports how often each ran. */

#include <stdint.h>
#include <stdio.h>

#include "cpu_state.h"
#include "mod_plugins.h"

#define MMR_CHARACTER_OPEN        0x80042D5Cu
#define MMR_PLAYER_CHARACTER_OPEN 0x80042C24u
#define MMR_CIRCUIT_OPEN          0x800430E0u

static uint64_t g_calls_character, g_calls_circuit;

static int character_open(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = 1;                                  /* v0: open */
    ++g_calls_character;
    return 1;
}

static int circuit_open(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = 1;
    ++g_calls_circuit;
    return 1;
}

static void characters_activate(void)
{
    g_calls_character = 0;
    psx_mod_set_function_replacement(MMR_CHARACTER_OPEN, character_open);
    psx_mod_set_function_replacement(MMR_PLAYER_CHARACTER_OPEN, character_open);
}

static void circuits_activate(void)
{
    g_calls_circuit = 0;
    psx_mod_set_function_replacement(MMR_CIRCUIT_OPEN, circuit_open);
}

static int unlocks_stats(const char* args, char* reply, int cap)
{
    (void)args;
    snprintf(reply, (size_t)cap, "character_open=%llu circuit_open=%llu",
             (unsigned long long)g_calls_character, (unsigned long long)g_calls_circuit);
    return 0;
}

PSX_MOD_CONSTRUCTOR(mmr_unlocks_register)
{
    psx_mod_register_activation_plugin("mmr.unlocks.characters", characters_activate);
    psx_mod_register_activation_plugin("mmr.unlocks.circuits", circuits_activate);
    psx_mod_register_command("mmr_unlocks_stats", unlocks_stats);
}
