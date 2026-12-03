/* Micro Maniacs (PAL, SLES-01921): a chase camera behind the racer for one-player races,
 * as a trusted static plugin (package mods/preloaded/packages/mmr.camera). Prototype.
 *
 * The game already has a chase camera it never selects: camera preset 4
 * (docs/agent/decomp/camera.md). While preset 4 is current, RaceViewCamera (GAME 0x80096D08)
 * aims it every frame at the racer (CameraPresetSetTargetPos 0x8002315C) with the racer's
 * heading (+0x13E) and takes its distance and height from the vector at GAME 0x800BDD28
 * = {0, 2048, 819} (CameraPresetSetTarget 0x800228F4, 200 ms blend).
 *
 * The plugin replaces CameraPresetSelect(preset, blend) (EXE 0x8002334C, listed in game.toml
 * mod_function_entry_funcs). When the race code (a caller in GAME.BIN, 0x80084B40-0x800C1360)
 * asks for the zone camera (preset 9) or the framing camera (preset 6) and only one human is
 * racing, it selects preset 4 instead; every other call runs the original. The replacement
 * repeats the original's stores exactly (EXE 0x8002334C-0x80023380):
 *   0x8006FFAC = preset; byte 0x8006FFB1 = (blend == 0); the 8 blend slots +28 * k = blend.
 * Each VBlank while preset 4 is current it writes the chosen distance and height into
 * 0x800BDD2C / 0x800BDD30 (data of GAME.BIN, loaded only during a race).
 * TCP: {"cmd":"mod_cmd","name":"mmr_camera_stats"}. */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "cpu_state.h"
#include "mod_plugins.h"

#define MMR_PRESET_SELECT 0x8002334Cu
#define MMR_CAM_STATE     0x8006FFACu   /* current preset; +5 cut flag; +28*k blend slots */
#define MMR_STATE_WORD    0x80065A10u   /* game state word: bits 13-16 = humans */
#define MMR_CHASE_VECTOR  0x800BDD28u   /* {0, distance, height} read by RaceViewCamera */
#define MMR_GAME_LO       0x80084B40u
#define MMR_GAME_HI       0x800C1360u
#define MMR_CHASE         4u

static int32_t g_distance = 1280, g_height = 400;
static uint64_t g_redirects, g_calls;
static uint32_t g_last_preset, g_last_ra;

static long option_long(const char* id, long def, long lo, long hi)
{
    char value[16];
    if (psx_mod_current_option_value(id, value, sizeof value)) {
        long n = strtol(value, NULL, 10);
        if (n >= lo && n <= hi) return n;
    }
    return def;
}

static int preset_select(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    uint32_t preset = cpu->gpr[4], blend = cpu->gpr[5], ra = cpu->gpr[31];
    ++g_calls; g_last_preset = preset; g_last_ra = ra;
    if (preset != 9 && preset != 6) return 0;
    if (ra < MMR_GAME_LO || ra >= MMR_GAME_HI) return 0;           /* not the race code */
    if (((psx_mod_read_word(MMR_STATE_WORD) >> 13) & 0xF) != 1) return 0;   /* one human */
    psx_mod_write_word(MMR_CAM_STATE, MMR_CHASE);
    psx_mod_write_byte(MMR_CAM_STATE + 5, blend == 0 ? 1 : 0);
    for (int k = 1; k <= 8; k++)
        psx_mod_write_word(MMR_CAM_STATE + 28u * (uint32_t)k, blend);
    ++g_redirects;
    return 1;
}

static void chase_vblank(void)
{
    if (!psx_mod_game_started()) return;
    if (psx_mod_read_word(MMR_CAM_STATE) != MMR_CHASE) return;
    psx_mod_write_word(MMR_CHASE_VECTOR + 4, (uint32_t)g_distance);
    psx_mod_write_word(MMR_CHASE_VECTOR + 8, (uint32_t)g_height);
}

static void chase_activate(void)
{
    g_distance = (int32_t)option_long("distance", 1280, 512, 8192);
    g_height = (int32_t)option_long("height", 400, 0, 4096);
    g_redirects = g_calls = 0;
    psx_mod_set_function_replacement(MMR_PRESET_SELECT, preset_select);
}

static int camera_stats(const char* args, char* reply, int cap)
{
    (void)args;
    snprintf(reply, (size_t)cap, "calls=%llu redirects=%llu last=%u ra=0x%08X distance=%d height=%d preset=%u",
             (unsigned long long)g_calls, (unsigned long long)g_redirects, (unsigned)g_last_preset,
             (unsigned)g_last_ra, (int)g_distance, (int)g_height,
             (unsigned)psx_mod_read_word(MMR_CAM_STATE));
    return 0;
}

PSX_MOD_CONSTRUCTOR(mmr_camera_register)
{
    psx_mod_register_activation_plugin("mmr.camera.chase", chase_activate);
    psx_mod_register_vblank_plugin("mmr.camera.chase", chase_vblank);
    psx_mod_register_command("mmr_camera_stats", camera_stats);
}
