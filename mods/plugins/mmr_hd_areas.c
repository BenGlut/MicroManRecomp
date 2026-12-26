/* Micro Maniacs (PAL, SLES-01921): whole texture areas for the HD texture pack
 * (package mods/preloaded/packages/mmr.hd-textures).
 *
 * The game sends its textures as separate 32 x 32 halfword tiles (VramTileUpload 0x8003C794),
 * and a texture often lies across several of them. The framework's texture packs match one
 * upload for one drawn polygon, so 45 % of the polygons would never find a picture. Once the
 * tiles of a loading are in place, this plugin sends each texture area again as one rectangle,
 * with the words that are already there: the picture on screen cannot change, but the pack then
 * knows the area as one upload.
 *
 * The areas come from "areas.txt" in the pack folder, written by tools/assets/mmr_hdpack.py
 * from the player's disc. An area is only sent when the CRC-32 of its words in video memory is
 * the one in the file, so nothing is guessed. Without that file the plugin does nothing.
 *
 *   scene <name> <moves>     one block of textures the game loads together; moves = 1 for the
 *                            racers, whose block is placed 64 halfwords further for each racer
 *   <x> <y> <w> <h> <crc>    halfwords, rows, CRC-32 in hexadecimal
 *   picture <x> <y> <w> <h> <crc>
 *                            an area that comes and goes without a scene: the circuit pictures of
 *                            the track screen, which the game decompresses into strips of 16
 *                            pixels, and a shadow of the menus that stays for the races
 *
 * TCP: {"cmd":"mod_cmd","name":"mmr_hd_areas"} reports what was sent. */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cpu_state.h"
#include "gpu_hd_textures.h"
#include "gpu_render.h"
#include "mdec.h"
#include "mod_plugins.h"

#define TILE_UPLOAD 0x8003C794u
#define PLUGIN "mmr.hd-areas"

enum {
    VRAM_W = 1024, VRAM_H = 512,
    QUIET = 3,              /* vertical blanks without a new tile before the areas are sent */
    AGAIN = 25,             /* and a second look, for tiles that were still on their way */
    MAX_FOUND = 64
};

typedef struct { uint16_t x, y, w, h; uint32_t crc; } Area;
typedef struct { char name[24]; uint32_t first, count; int moves; } Scene;
typedef struct { const Scene* scene; int dx; uint32_t hit; } Found;

static Area* s_area;
static Scene* s_scene;
static Area* s_picture;
static uint32_t s_areas, s_scenes, s_pictures;
static uint16_t* s_vram;
static uint32_t s_table[256];
static char s_folder[1024];          /* the pack made from the disc; empty: the pack in use */
static int s_loaded;                 /* 1 ready, -1 no usable file */
static int s_wait, s_second, s_still; /* s_still: vertical blanks until a decompressed picture is complete */
static uint32_t s_decodes, s_stills;
static uint32_t s_sent, s_looks, s_tiles;
static char s_last[512];

static uint32_t crc_rect(int x, int y, int w, int h)
{
    uint32_t c = 0xFFFFFFFFu;
    for (int r = 0; r < h; ++r) {
        const uint16_t* p = s_vram + (y + r) * VRAM_W + x;
        for (int i = 0; i < w; ++i) {
            c = s_table[(c ^ p[i]) & 0xFFu] ^ (c >> 8);
            c = s_table[(c ^ (p[i] >> 8)) & 0xFFu] ^ (c >> 8);
        }
    }
    return ~c;
}

static int read_file(const char* root)
{
    char path[1200], line[160];
    snprintf(path, sizeof path, "%s/areas.txt", root);
    FILE* f = fopen(path, "r");
    if (!f) return 0;
    uint32_t areas = 0, scenes = 0, pictures = 0;
    while (fgets(line, sizeof line, f)) {
        if (!strncmp(line, "scene ", 6)) ++scenes;
        else if (!strncmp(line, "picture ", 8)) ++pictures;
        else ++areas;
    }
    free(s_area); free(s_scene); free(s_picture); free(s_vram);
    s_areas = s_scenes = s_pictures = 0;
    rewind(f);
    s_area = (Area*)calloc(areas + 1u, sizeof *s_area);
    s_scene = (Scene*)calloc(scenes + 1u, sizeof *s_scene);
    s_vram = (uint16_t*)malloc((size_t)VRAM_W * VRAM_H * 2u);
    s_picture = (Area*)calloc(pictures + 1u, sizeof *s_picture);
    int ok = s_area && s_scene && s_vram && s_picture;
    while (ok && fgets(line, sizeof line, f)) {
        unsigned x, y, w, h, crc;
        if (!strncmp(line, "scene ", 6)) {
            Scene* s = &s_scene[s_scenes];
            if (sscanf(line + 6, "%23s %d", s->name, &s->moves) != 2) { ok = 0; break; }
            s->first = s_areas; ++s_scenes;
        } else if (sscanf(line, "picture %u %u %u %u %x", &x, &y, &w, &h, &crc) == 5) {
            if (!w || !h || x + w > VRAM_W || y + h > VRAM_H) { ok = 0; break; }
            const Area a = { (uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h, crc };
            s_picture[s_pictures++] = a;
        } else if (sscanf(line, "%u %u %u %u %x", &x, &y, &w, &h, &crc) == 5) {
            if (!s_scenes || !w || !h || x + w > VRAM_W || y + h > VRAM_H) { ok = 0; break; }
            const Area a = { (uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h, crc };
            s_area[s_areas++] = a; ++s_scene[s_scenes - 1u].count;
        }
    }
    fclose(f);
    if (!ok || !s_areas) { s_areas = s_scenes = s_pictures = 0; return 0; }
    for (uint32_t i = 0; i < 256u; ++i) {
        uint32_t c = i;
        for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
        s_table[i] = c;
    }
    return 1;
}

/* How many areas of the scene are in video memory; gives up early when half are missing. */
static uint32_t look(const Scene* s, int dx)
{
    uint32_t hit = 0, miss = 0;
    for (uint32_t i = 0; i < s->count; ++i) {
        const Area* a = &s_area[s->first + i];
        const int x = a->x + dx;
        if (x < 0 || x + a->w > VRAM_W) return 0;
        if (crc_rect(x, a->y, a->w, a->h) == a->crc) ++hit;
        else if (++miss * 2u > s->count || (miss > 6u && !hit)) return 0;
    }
    return hit;
}

static void send_areas(void)
{
    static uint16_t words[VRAM_W * VRAM_H];
    Found found[MAX_FOUND];
    int n = 0;
    gr_vram_transfer_out(0, 0, VRAM_W, VRAM_H, s_vram);
    for (uint32_t i = 0; i < s_scenes && n < MAX_FOUND; ++i) {
        const Scene* s = &s_scene[i];
        for (int k = s->moves ? -8 : 0; k <= (s->moves ? 7 : 0) && n < MAX_FOUND; ++k) {
            const uint32_t hit = look(s, k * 64);
            if (hit) { const Found f = { s, k * 64, hit }; found[n++] = f; }
        }
    }
    /* The most complete scene last: it wins where an older one is still partly there. */
    for (int i = 1; i < n; ++i) {
        const Found f = found[i];
        int j = i;
        while (j > 0 && (uint64_t)found[j - 1].hit * f.scene->count > (uint64_t)f.hit * found[j - 1].scene->count) {
            found[j] = found[j - 1]; --j;
        }
        found[j] = f;
    }
    size_t at = 0;
    s_sent = 0; s_last[0] = 0; ++s_looks;
    for (int i = 0; i < n; ++i) {
        const Scene* s = found[i].scene;
        for (uint32_t k = 0; k < s->count; ++k) {
            const Area* a = &s_area[s->first + k];
            const int x = a->x + found[i].dx;
            if (crc_rect(x, a->y, a->w, a->h) != a->crc) continue;
            for (int r = 0; r < a->h; ++r)
                memcpy(words + r * a->w, s_vram + (a->y + r) * VRAM_W + x, a->w * 2u);
            gr_vram_transfer_in(x, a->y, a->w, a->h, words);
            ++s_sent;
        }
        if (at < sizeof s_last - 40u)
            at += (size_t)snprintf(s_last + at, sizeof s_last - at, " %s+%d:%u/%u", s->name,
                                   found[i].dx, found[i].hit, s->count);
    }
}

/* The pictures that are complete in video memory. The list holds each place many times: read and count it once. */
static void send_pictures(void)
{
    static uint16_t words[VRAM_W * VRAM_H];
    const Area* at = NULL;
    uint32_t crc = 0;
    for (uint32_t i = 0; i < s_pictures; ++i) {
        const Area* a = &s_picture[i];
        if (!at || a->x != at->x || a->y != at->y || a->w != at->w || a->h != at->h) {
            at = a;
            gr_vram_transfer_out(a->x, a->y, a->w, a->h, words);
            for (int r = 0; r < a->h; ++r)
                memcpy(s_vram + (a->y + r) * VRAM_W + a->x, words + r * a->w, a->w * 2u);
            crc = crc_rect(a->x, a->y, a->w, a->h);
        }
        if (a->crc == crc) { gr_vram_transfer_in(a->x, a->y, a->w, a->h, words); ++s_stills; }
    }
}

static void tiles_changed(void)
{
    ++s_tiles; s_wait = QUIET; s_second = AGAIN;
}

static void tile_upload(struct CPUState* cpu, uint32_t address)
{
    (void)cpu; (void)address;
    tiles_changed();
}

static void areas_vblank(void)
{
    int tiles = 0, still = 0;
    const uint32_t decodes = mdec_get_decode_count();
    if (decodes != s_decodes) { s_decodes = decodes; s_still = QUIET; }
    if (s_loaded < 0) return;
    if (s_wait) tiles = !--s_wait;
    else if (s_second) tiles = !--s_second;
    if (s_still) still = !--s_still;
    if (!tiles && !still) return;
    if (!gpu_hd_textures_active()) return;
    if (!s_loaded) {
        GpuHdTextureDiag diag;
        memset(&diag, 0, sizeof diag);
        gpu_hd_textures_get_diag(&diag);
        const char* root = s_folder[0] ? s_folder : diag.root;
        s_loaded = root && root[0] && read_file(root) ? 1 : -1;
        if (s_loaded < 0) return;
    }
    if (tiles) send_areas();
    send_pictures();
}

static int areas_stats(const char* args, char* reply, int cap)
{
    (void)args;
    snprintf(reply, (size_t)cap, "state=%d scenes=%u areas=%u tiles=%u looks=%u sent=%u pictures=%u pictures_sent=%u%s",
             s_loaded, s_scenes, s_areas, s_tiles, s_looks, s_sent, s_pictures, s_stills, s_last);
    return 0;
}

/* Called by mmr_hd_textures.cpp: with a pack of the player in front, ours is not the pack in use. */
void mmr_hd_areas_set_folder(const char* folder)
{
    snprintf(s_folder, sizeof s_folder, "%s", folder ? folder : "");
    s_loaded = 0; tiles_changed();
}

static void areas_activate(void)
{
    s_loaded = 0; tiles_changed();
}

PSX_MOD_CONSTRUCTOR(mmr_hd_areas_register)
{
    psx_mod_register_activation_plugin(PLUGIN, areas_activate);
    psx_mod_register_function_entry_plugin(PLUGIN, TILE_UPLOAD, tile_upload);
    psx_mod_register_vblank_plugin(PLUGIN, areas_vblank);
    psx_mod_register_savestate_plugin(PLUGIN, tiles_changed);
    psx_mod_register_command("mmr_hd_areas", areas_stats);
}
