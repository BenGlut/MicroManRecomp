/* Micro Maniacs (PAL, SLES-01921): race tuning as a trusted static plugin
 * (package mods/preloaded/packages/mmr.race).
 *
 * Every circuit carries a race settings record (chunk 18, 44 words), converted at load by
 * EXE 0x80029910; the live pointer is EXE 0x80065440 (docs/agent/decomp/racer-physics.md
 * section 3, reforged-hooks.md section 4.1). The record is read
 *   - by RacerReset (EXE 0x800357DC, at race start and on a respawn) for every racer:
 *     [1] -> top speed scale +0x114 / +0x11C, [0] -> acceleration +0x130,
 *     [4] (halfword) -> turn rate +0x13C;
 *   - every frame by RacerApplyTuning(racer, factor) (EXE 0x80038F3C) for the computer
 *     racers: [1] -> +0x11C, [4] -> acceleration and turn rate, times factor and the
 *     per-slot player factor EXE 0x80065D78[slot].
 *
 * Top speed scales word [1]; acceleration scales words [0] and [4]. A VBlank plugin rescales
 * the record whenever it holds values the plugin did not write (a new circuit, a reload),
 * which happens during loading, long before the racers are reset at the start line.
 * Computer speed scales the player factor of every computer slot (slots humans..racers-1,
 * set at race start by RacerSetSpeedFactors EXE 0x800395A4; proven live: x2 doubles the
 * racer's stats).
 * Rubber band off: RacerApplyTuning is replaced (listed in game.toml
 * mod_function_entry_funcs); when the caller is the catch-up step (GAME 0x8008E864, return
 * address 0x8008E9D4) its factor `clamp(4096 - d / 4, 3686, 4915) - offset` becomes
 * `4096 - offset` (offset = per-AI table 0x80078760[slot - humans], code 0x8008E990..
 * 0x8008E9C0), then the original runs with that argument.
 * TCP: {"cmd":"mod_cmd","name":"mmr_race_stats"}. */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cpu_state.h"
#include "mod_plugins.h"

#define MMR_APPLY_TUNING   0x80038F3Cu
#define MMR_CATCHUP_RA     0x8008E9D4u   /* return address of the jal at GAME 0x8008E9CC */
#define MMR_SETTINGS_PTR   0x80065440u
#define MMR_SETTINGS_STOCK 0x80065364u   /* EXE default record, used while no circuit is loaded */
#define MMR_STATE_WORD     0x80065A10u   /* bits 13-16 humans, 17-20 computer racers */
#define MMR_PLAYER_FACTOR  0x80065D78u   /* s32 per slot, 4096 = 1.0 */
#define MMR_AI_OFFSETS     0x80078760u   /* s32 per computer racer */
#define MMR_RACER_SLOT     0x336u        /* u16 slot index in a racer */
#define MMR_SLOTS          8

static int g_speed = 100, g_accel = 100, g_ai = 100, g_catch_up = 1;

/* Words of the record this plugin scales, with what it last wrote. */
static const int k_words[] = {0, 1, 4};
#define MMR_WORDS (int)(sizeof k_words / sizeof k_words[0])
static uint32_t g_record;
static int32_t g_base[MMR_WORDS], g_written[MMR_WORDS];
static int g_have[MMR_WORDS];
static int32_t g_ai_base[MMR_SLOTS], g_ai_written[MMR_SLOTS];
static int g_ai_have[MMR_SLOTS];
static uint64_t g_record_scales, g_ai_scales, g_catch_up_off;

static long option_long(const char* id, long def, long lo, long hi)
{
    char value[16];
    if (psx_mod_current_option_value(id, value, sizeof value)) {
        long n = strtol(value, NULL, 10);
        if (n >= lo && n <= hi) return n;
    }
    return def;
}

static int option_bool(const char* id, int def)
{
    char value[16];
    if (!psx_mod_current_option_value(id, value, sizeof value)) return def;
    return strcmp(value, "true") == 0 || strcmp(value, "1") == 0;
}

static int32_t scale(int32_t v, int percent)
{
    return (int32_t)((int64_t)v * percent / 100);
}

/* Writes base * percent once per new value: a word that still holds what the plugin wrote
 * is left alone, any other value is a fresh base. */
static void rescale_word(uint32_t addr, int32_t* base, int32_t* written, int* have, int percent,
                         uint64_t* counter)
{
    int32_t now = (int32_t)psx_mod_read_word(addr);
    if (*have && now == *written) return;
    *base = now;
    *written = scale(now, percent);
    *have = 1;
    if (*written != now) {
        psx_mod_write_word(addr, (uint32_t)*written);
        ++*counter;
    }
}

static int percent_of_word(int i)
{
    return k_words[i] == 1 ? g_speed : g_accel;
}

static void race_vblank(void)
{
    if (!psx_mod_game_started()) return;
    uint32_t record = psx_mod_read_word(MMR_SETTINGS_PTR);
    if (record < 0x80000000u || record >= 0x80200000u) return;
    if (record == MMR_SETTINGS_STOCK) return;    /* no circuit loaded: leave the EXE default alone */
    if (record != g_record) {
        g_record = record;
        memset(g_have, 0, sizeof g_have);
    }
    for (int i = 0; i < MMR_WORDS; i++)
        if (percent_of_word(i) != 100)
            rescale_word(record + 4u * (uint32_t)k_words[i], &g_base[i], &g_written[i], &g_have[i],
                         percent_of_word(i), &g_record_scales);

    if (g_ai == 100) return;
    uint32_t state = psx_mod_read_word(MMR_STATE_WORD);
    int humans = (int)((state >> 13) & 0xF), ai = (int)((state >> 17) & 0xF);
    for (int slot = humans; slot < humans + ai && slot < MMR_SLOTS; slot++)
        rescale_word(MMR_PLAYER_FACTOR + 4u * (uint32_t)slot, &g_ai_base[slot], &g_ai_written[slot],
                     &g_ai_have[slot], g_ai, &g_ai_scales);
}

static int apply_tuning(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    if (g_catch_up || cpu->gpr[31] != MMR_CATCHUP_RA) return 0;
    uint32_t racer = cpu->gpr[4];
    int humans = (int)((psx_mod_read_word(MMR_STATE_WORD) >> 13) & 0xF);
    int index = (int)psx_mod_read_half(racer + MMR_RACER_SLOT) - humans;
    if (index < 0 || index >= MMR_SLOTS) return 0;
    int32_t offset = (int32_t)psx_mod_read_word(MMR_AI_OFFSETS + 4u * (uint32_t)index);
    cpu->gpr[5] = (uint32_t)(4096 - offset);    /* the original runs with this factor */
    ++g_catch_up_off;
    return 0;
}

static void race_activate(void)
{
    g_speed = (int)option_long("speed", 100, 50, 200);
    g_accel = (int)option_long("accel", 100, 50, 300);
    g_ai = (int)option_long("ai", 100, 50, 200);
    g_catch_up = option_bool("catch_up", 1);
    g_record = 0;
    memset(g_have, 0, sizeof g_have);
    memset(g_ai_have, 0, sizeof g_ai_have);
    g_record_scales = g_ai_scales = g_catch_up_off = 0;
    psx_mod_set_function_replacement(MMR_APPLY_TUNING, apply_tuning);
}

static int race_stats(const char* args, char* reply, int cap)
{
    (void)args;
    uint32_t record = psx_mod_read_word(MMR_SETTINGS_PTR);
    int ok = record >= 0x80000000u && record < 0x80200000u;
    snprintf(reply, (size_t)cap,
             "speed=%d accel=%d ai=%d catch_up=%d record=0x%08X w0=%d w1=%d w4=%d "
             "factors=%d,%d,%d,%d,%d record_scales=%llu ai_scales=%llu catch_up_off=%llu",
             g_speed, g_accel, g_ai, g_catch_up, (unsigned)record,
             ok ? (int)psx_mod_read_word(record) : 0, ok ? (int)psx_mod_read_word(record + 4) : 0,
             ok ? (int)psx_mod_read_word(record + 16) : 0,
             (int)psx_mod_read_word(MMR_PLAYER_FACTOR), (int)psx_mod_read_word(MMR_PLAYER_FACTOR + 4),
             (int)psx_mod_read_word(MMR_PLAYER_FACTOR + 8), (int)psx_mod_read_word(MMR_PLAYER_FACTOR + 12),
             (int)psx_mod_read_word(MMR_PLAYER_FACTOR + 16),
             (unsigned long long)g_record_scales, (unsigned long long)g_ai_scales,
             (unsigned long long)g_catch_up_off);
    return 0;
}

PSX_MOD_CONSTRUCTOR(mmr_race_register)
{
    psx_mod_register_activation_plugin("mmr.race.tuning", race_activate);
    psx_mod_register_vblank_plugin("mmr.race.tuning", race_vblank);
    psx_mod_register_command("mmr_race_stats", race_stats);
}
