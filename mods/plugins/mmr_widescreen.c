/* Micro Maniacs (PAL, SLES-01921) widescreen as a trusted static plugin.
 *
 * Package: mods/preloaded/packages/mmr.widescreen. Activation selects the host
 * display aspect; the framework's native-wide path renders the wider view.
 * The game's own object test already covers more than a 16:9 picture
 * (ProjectionSetup 0x80028790 multiplies the half width by the x scale where
 * the view divides by it).
 *
 * Polygons: the circuit renderers drop each polygon that lies wholly beside the
 * 4:3 picture. The plugin corrects the x they test, see keep_wide_polygons.
 *
 * Circuit blocks: ProjectionSetup also builds 8 corner rays (4 near, 4 far)
 * that decide which blocks of the circuit are drawn, for the width of a 4:3
 * picture. The plugin rebuilds their x with the wider half width, so the
 * scenery reaches the edges. Only the drawing reads these rays.
 * Before that, SheetsDraw (0x800243BC) and CircuitDrawVisible (0x80027A5C)
 * drop every sheet and block whose corners are all on one side of the 4:3
 * picture. At the end of each of these two passes the plugin makes the same
 * test with the edges of the wide picture and links what was dropped too early
 * into the game's own visible list.
 *
 * Race display: lap, times, rank list and player panels are flat rectangles
 * placed for a 4:3 picture, so they would stay 85 pixels inside the edges of a
 * 16:9 one. Just before a race frame is drawn (the DrawOTag call of FrameFlip,
 * 0x80048240) the plugin reads the front-most ordering table slot, where the
 * game puts every flat element, groups the rectangles that touch, and marks
 * each group for the edge it belongs to. The framework moves the marked
 * packets on the host side only. A group that reaches the middle (message
 * banner, countdown, pause menu) stays centred.
 *
 * The corner rays and the two visible lists, which only the drawing reads, are
 * the only guest memory written, so the race computes the same as at 4:3. The plugin carries no netplay class on purpose: in Vs the visible area is part
 * of the match (NOTES.md, netplay principle), so the host's plan, aspect
 * included, applies to every peer. */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "cpu_state.h"
#include "mod_plugins.h"
#include "psx_memory.h"

enum {
    SITE_DRAW = 0x80048240u,      /* FrameFlip: jal DrawOTag */
    WORD_DRAW = 0x0C013841u,
    FRAME_BUFFER = 0x80079250u,   /* active draw buffer; its ordering table is at +164 */
    OT_OFFSET = 164u,
    TOP_STATE = 0x800791C0u,      /* bits 7-13: top-level state + 1 */
    STATE_RACE = 3u,
    VIEW_SIZE = 0x80079258u,      /* u16 width, height of the picture */
    VIEW_H = 0x80076140u,         /* s16 distance of the projection plane */
    VIEW_FAR = 0x80065098u,       /* s32 far distance */
    VIEW_SCALE_X = 0x80064C5Cu,   /* s32 x scale, 4096 = 1 */
    RAY_SIGNS = 0x800650A0u,      /* s8 pairs: which side each ray is on */
    RAYS = 0x80076164u,           /* s16 x, y, z, pad: 4 near, then 4 far */
    SITE_SHEETS = 0x80024560u,    /* SheetsDraw: the visible list is complete */
    WORD_SHEETS = 0x3C028007u,
    SITE_BLOCKS = 0x80027CA4u,    /* CircuitDrawVisible: the visible list is complete */
    WORD_BLOCKS = 0x3C048007u,
    VIEW_MATRIX = 0x80070260u,    /* s16 3x3, then s32 x, y, z at +20 */
    SCREEN_OFFSET = 0x8001ABCCu,  /* s16 x, y of the screen centre */
    ALL_SHEETS = 0x80064FA8u, VISIBLE_SHEETS = 0x80074FE4u, SHEET_COUNT = 0x80074FE8u,
    ALL_BLOCKS = 0x80065050u, VISIBLE_BLOCKS = 0x800760D4u, BLOCK_COUNT = 0x8006505Cu,
    MAX_LIST = 1024,
    PICTURE_WIDTH = 512,          /* of the polygon tests: the race picture */
    EDGE_SLACK = 8,               /* pixels: a part that just touches the edge is kept */
    BLOCK_MARGIN = 2337,          /* the game's own margin around the view */
    MAX_RECTS = 512,
    MAX_PACKETS = 4096,
    GAP_X = 12, GAP_Y = 3,        /* rectangles this close belong together (letters, rows) */
    LEFT_LIMIT = 200,             /* a group ending before this belongs to the left edge */
    RIGHT_LIMIT = 312,            /* a group starting after this belongs to the right edge */
    COVER_WIDTH = 480             /* full-screen covers join no group */
};

typedef struct { int16_t x0, y0, x1, y1; uint16_t parent; uint32_t prim; } HudRect;
static HudRect s_rect[MAX_RECTS];
static uint32_t s_frames, s_left, s_right, s_centre, s_full, s_rays, s_sheets, s_blocks;

static uint16_t find(uint16_t i)
{
    while (s_rect[i].parent != i) i = s_rect[i].parent = s_rect[s_rect[i].parent].parent;
    return i;
}

/* Reads the rectangle of one packet; returns 0 when it draws none. */
static int packet_rect(uint32_t packet, uint32_t words, HudRect* r)
{
    for (uint32_t k = 1; k <= words; ++k) {
        const uint32_t op = psx_mod_read_word(packet + 4u * k) >> 24;
        if (op < 0x60u || op > 0x67u) {
            if (op >= 0x20u && op < 0x80u) return 0;   /* a polygon or a line */
            continue;                                  /* draw mode word or empty word */
        }
        const uint32_t size_at = k + (op >= 0x64u ? 3u : 2u);
        if (size_at > words) return 0;
        const uint32_t xy = psx_mod_read_word(packet + 4u * (k + 1u));
        const uint32_t wh = psx_mod_read_word(packet + 4u * size_at);
        r->x0 = (int16_t)(xy & 0xFFFFu);
        r->y0 = (int16_t)(xy >> 16);
        r->x1 = (int16_t)(r->x0 + (int)(wh & 0x3FFu));
        r->y1 = (int16_t)(r->y0 + (int)((wh >> 16) & 0x1FFu));
        r->prim = packet + 4u * (k - 1u);
        return 1;
    }
    return 0;
}

/* The x of the 8 corner rays, as ProjectionSetup computes it, for the half
 * width of the wide picture. Computed from scratch, so doing it again (or
 * after loading a state) changes nothing. */
static void widen_circuit_view(int margin)
{
    const int half = (psx_mod_read_half(VIEW_SIZE) >> 1) + margin;
    const int h = (int16_t)psx_mod_read_half(VIEW_H);
    const int32_t far_z = (int32_t)psx_mod_read_word(VIEW_FAR);
    const int32_t scale = (int32_t)psx_mod_read_word(VIEW_SCALE_X);
    if (h <= 0 || far_z <= 0 || far_z > 0x7FFF || !scale) return;
    for (uint32_t i = 0; i < 8u; ++i) {
        const uint32_t ray = RAYS + 8u * i;
        const int sign = (int8_t)psx_mod_read_byte(RAY_SIGNS + 2u * (i & 3u));
        const int64_t reach = (i < 4u ? half : (int64_t)far_z * half / h) + BLOCK_MARGIN;
        const int64_t x = reach * sign * 4096 / scale;
        if (x < INT16_MIN || x > INT16_MAX) continue;
        if ((int16_t)psx_mod_read_half(ray) != (int16_t)x) {
            psx_mod_write_half(ray, (uint16_t)x);
            ++s_rays;
        }
    }
}

/* A record of a circuit list: aligned and in RAM. */
static int record_ok(uint32_t p) { return !(p & 3u) && p >= 0x80010000u && p < 0x80800000u; }

static int in_list(uint32_t head, uint32_t record)
{
    uint32_t p = psx_mod_read_word(head);
    for (int guard = 0; record_ok(p) && guard < MAX_LIST; ++guard) {
        if (p == record) return 1;
        p = psx_mod_read_word(p + 4u);
    }
    return 0;
}

/* The game's own test (all corners on one side, or all behind) with the wide
 * edges. Returns 1 when the part shows; *nearest gets its smallest depth. */
static int shows_in_wide_view(uint32_t corners, int count, uint32_t matrix, int h, int margin, uint32_t* nearest)
{
    int32_t m[9], t[3];
    for (uint32_t i = 0; i < 9u; ++i) m[i] = (int16_t)psx_mod_read_half(matrix + 2u * i);
    for (uint32_t i = 0; i < 3u; ++i) t[i] = (int32_t)psx_mod_read_word(matrix + 20u + 4u * i);
    const int width = (int16_t)psx_mod_read_half(VIEW_SIZE), height = (int16_t)psx_mod_read_half(VIEW_SIZE + 2u);
    const int ox = (int16_t)psx_mod_read_half(SCREEN_OFFSET), oy = (int16_t)psx_mod_read_half(SCREEN_OFFSET + 2u);
    int behind = 0, left = 0, right = 0, above = 0, below = 0;
    *nearest = 0xFFFFu;
    for (int i = 0; i < count; ++i) {
        int64_t v[3], out[3];
        for (uint32_t k = 0; k < 3u; ++k) v[k] = (int16_t)psx_mod_read_half(corners + 8u * (uint32_t)i + 2u * k);
        for (uint32_t k = 0; k < 3u; ++k) out[k] = ((m[3u * k] * v[0] + m[3u * k + 1u] * v[1] + m[3u * k + 2u] * v[2]) >> 12) + t[k];
        if (out[2] <= 0) { ++behind; continue; }
        if (out[2] < (int64_t)*nearest) *nearest = (uint32_t)out[2];
        const int64_t x = ox + out[0] * h / out[2], y = oy + out[1] * h / out[2];
        if (x < -margin - EDGE_SLACK) ++left; else if (x > width + margin + EDGE_SLACK) ++right;
        if (y < 0) ++above; else if (y > height) ++below;
    }
    return behind < count && left < count && right < count && above < count && below < count;
}

static void link_visible(uint32_t record, uint32_t head, uint32_t count)
{
    psx_mod_write_word(record + 4u, psx_mod_read_word(head));
    psx_mod_write_word(head, record);
    psx_mod_write_word(count, psx_mod_read_word(count) + 1u);
}

static void add_wide_sheets(struct CPUState* cpu, uint32_t address)
{
    (void)cpu; (void)address;
    const int margin = psx_mod_widescreen_view_x_margin();
    if (margin <= 0) return;
    widen_circuit_view(margin);   /* both passes read the corner rays after this point */
    const int h = (int16_t)psx_mod_read_half(VIEW_H);
    uint32_t p = psx_mod_read_word(ALL_SHEETS), nearest;
    for (int guard = 0; record_ok(p) && guard < MAX_LIST; ++guard, p = psx_mod_read_word(p)) {
        if (!shows_in_wide_view(p + 12u, 4, VIEW_MATRIX, h, margin, &nearest) || in_list(VISIBLE_SHEETS, p)) continue;
        psx_mod_write_half(p + 26u, 0u);              /* not wholly inside: drawn with its edges cut */
        psx_mod_write_half(p + 18u, (uint16_t)nearest);
        link_visible(p, VISIBLE_SHEETS, SHEET_COUNT);
        ++s_sheets;
    }
}

static void add_wide_blocks(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    const int margin = psx_mod_widescreen_view_x_margin();
    if (margin <= 0) return;
    const uint32_t matrix = cpu->gpr[29] + 16u;       /* the scaled view matrix of this function */
    uint32_t p = psx_mod_read_word(ALL_BLOCKS), nearest;
    for (int guard = 0; record_ok(p) && guard < MAX_LIST; ++guard, p = psx_mod_read_word(p)) {
        if ((int16_t)psx_mod_read_half(p + 156u) <= 0) continue;
        if (!shows_in_wide_view(p + 92u, 8, matrix, 512, margin, &nearest) || in_list(VISIBLE_BLOCKS, p)) continue;
        psx_mod_write_half(p + 98u, 0u);
        link_visible(p, VISIBLE_BLOCKS, BLOCK_COUNT);
        ++s_blocks;
    }
}

/* The polygon tests of the circuit and sheet renderers. Each one ANDs the packed
 * screen words (y high, x low) of the corners with 0xF3008600, so a polygon
 * goes when all its x are below 0, or all are 512 or more. `reg` are the
 * registers that hold corner words when `at` is reached; only the test reads
 * them, the drawing has its own copy. */
static const struct { uint32_t at, word; uint8_t reg[3]; } k_polygon_test[] = {
    { 0x8001B7E8u, 0x00531024u, { 2u, 19u, 20u } },
    { 0x8001B8ECu, 0x02749824u, { 19u, 20u, 21u } },
    { 0x8001BA00u, 0x00531024u, { 2u, 19u, 21u } },
    { 0x8001BA28u, 0x00531024u, { 19u } },
    { 0x8001BB14u, 0x00541024u, { 2u, 20u, 21u } },
    { 0x8001BB40u, 0x00531024u, { 19u } },
    { 0x8001BC44u, 0x00531024u, { 2u, 19u, 24u } },
    { 0x8001BD4Cu, 0x0314C024u, { 24u, 20u, 21u } },
    { 0x8001BD98u, 0x0313C024u, { 19u } },
    { 0x8001BE84u, 0x02749824u, { 19u, 20u, 21u } },
    { 0x8001BF9Cu, 0x00541024u, { 2u, 20u, 21u } },
    { 0x8001BFB8u, 0x00531024u, { 19u } },
    { 0x8001C19Cu, 0x00531024u, { 2u, 19u, 21u } },
    { 0x8001C1C4u, 0x00531024u, { 19u } },
    { 0x8001C288u, 0x0313C024u, { 19u } },
    { 0x8001D714u, 0x0336C824u, { 25u, 22u, 12u } },
    { 0x8001D73Cu, 0x0336C824u, { 22u } },
    { 0x8001DA14u, 0x0336C824u, { 25u, 22u, 12u } },
    { 0x8001DA3Cu, 0x0336C824u, { 22u } },
    { 0x8001DD14u, 0x0336C824u, { 25u, 22u, 12u } },
    { 0x8001DD3Cu, 0x0336C824u, { 22u } },
    { 0x8001E2C4u, 0x0336C824u, { 25u, 22u, 12u } },
    { 0x8001E2DCu, 0x0336C824u, { 22u } },
    { 0x8001E5C4u, 0x0336C824u, { 25u, 22u, 12u } },
    { 0x8001E5DCu, 0x0336C824u, { 22u } },
    { 0x8001E8C4u, 0x0336C824u, { 25u, 22u, 12u } },
    { 0x8001E8DCu, 0x0336C824u, { 22u } },
    { 0x8001EE3Cu, 0x00541024u, { 2u, 20u, 21u } },
};
enum { POLYGON_TESTS = sizeof k_polygon_test / sizeof k_polygon_test[0] };

/* An x in the part that only the wide picture shows reads as the 4:3 edge, so
 * the game's own test keeps the polygon. */
static void keep_wide_polygons(struct CPUState* cpu, uint32_t address)
{
    const int margin = psx_mod_widescreen_view_x_margin();
    if (margin <= 0) return;
    int lo = 0, hi = POLYGON_TESTS - 1;
    while (lo < hi) {
        const int mid = (lo + hi) / 2;
        if (k_polygon_test[mid].at < address) lo = mid + 1; else hi = mid;
    }
    if (k_polygon_test[lo].at != address) return;
    for (int i = 0; i < 3 && k_polygon_test[lo].reg[i]; ++i) {
        uint32_t* word = &cpu->gpr[k_polygon_test[lo].reg[i]];
        const int x = (int16_t)(*word & 0xFFFFu);
        if (x < 0 && x >= -margin) *word &= 0xFFFF0000u;
        else if (x >= PICTURE_WIDTH && x < PICTURE_WIDTH + margin) *word = (*word & 0xFFFF0000u) | (PICTURE_WIDTH - 1u);
    }
}

static void anchor_race_display(struct CPUState* cpu, uint32_t address)
{
    (void)cpu; (void)address;
    const int margin = psx_mod_widescreen_view_x_margin();
    if (margin <= 0) return;
    widen_circuit_view(margin);
    if (((psx_mod_read_word(TOP_STATE) >> 7) & 0x7Fu) != STATE_RACE) return;
    const uint32_t buffer = psx_mod_read_word(FRAME_BUFFER);
    if ((buffer & 3u) || buffer < 0x80010000u || buffer >= 0x80800000u) return;

    uint32_t next = psx_mod_read_word(buffer + OT_OFFSET) & 0xFFFFFFu;
    int n = 0;
    for (int guard = 0; next != 0xFFFFFFu && guard < MAX_PACKETS; ++guard) {
        if ((next & 3u) || next < 0x10000u || next >= 0x800000u) break;
        const uint32_t packet = 0x80000000u | next;
        const uint32_t tag = psx_mod_read_word(packet);
        HudRect r;
        if (packet_rect(packet, tag >> 24, &r)) {
            if (n == MAX_RECTS) { ++s_full; return; }   /* never half a display */
            r.parent = (uint16_t)n;
            s_rect[n++] = r;
        }
        next = tag & 0xFFFFFFu;
    }
    if (!n) return;

    for (int i = 0; i < n; ++i) {
        if (s_rect[i].x1 - s_rect[i].x0 >= COVER_WIDTH) continue;
        for (int j = 0; j < i; ++j) {
            const HudRect *a = &s_rect[i], *b = &s_rect[j];
            if (b->x1 - b->x0 >= COVER_WIDTH) continue;
            if (a->x0 > b->x1 + GAP_X || b->x0 > a->x1 + GAP_X ||
                a->y0 > b->y1 + GAP_Y || b->y0 > a->y1 + GAP_Y) continue;
            const uint16_t p = find((uint16_t)i), q = find((uint16_t)j);
            if (p != q) s_rect[p].parent = q;
        }
    }
    static int16_t lo[MAX_RECTS], hi[MAX_RECTS];
    for (int i = 0; i < n; ++i) { lo[i] = INT16_MAX; hi[i] = INT16_MIN; }
    for (int i = 0; i < n; ++i) {
        const uint16_t p = find((uint16_t)i);
        if (s_rect[i].x0 < lo[p]) lo[p] = s_rect[i].x0;
        if (s_rect[i].x1 > hi[p]) hi[p] = s_rect[i].x1;
    }
    ++s_frames;
    for (int i = 0; i < n; ++i) {
        const uint16_t p = find((uint16_t)i);
        const int edge = hi[p] - lo[p] >= COVER_WIDTH ? 0 : hi[p] <= LEFT_LIMIT ? -1 : lo[p] >= RIGHT_LIMIT ? 1 : 0;
        psx_mod_anchor_hud_primitive(s_rect[i].prim, edge);
        if (edge < 0) ++s_left; else if (edge > 0) ++s_right; else ++s_centre;
    }
}

static int widescreen_stats(const char* arguments, char* out, int capacity)
{
    (void)arguments;
    return snprintf(out, (size_t)capacity, "{\"frames\":%u,\"left\":%u,\"right\":%u,\"centre\":%u,\"full\":%u,\"rays\":%u,\"sheets\":%u,\"blocks\":%u}",
                    s_frames, s_left, s_right, s_centre, s_full, s_rays, s_sheets, s_blocks);
}

static void widescreen_activate(void)
{
    char value[16] = "16:9";
    psx_mod_current_option_value("aspect", value, sizeof value);
    s_frames = s_left = s_right = s_centre = s_full = s_rays = s_sheets = s_blocks = 0;
    psx_mod_set_fixed_display_aspect(16, 9);
    if (strcmp(value, "fit") == 0)
        psx_mod_set_adaptive_display_aspect(0, 0);
}

PSX_MOD_CONSTRUCTOR(mmr_widescreen_register)
{
    psx_mod_register_activation_plugin("mmr.widescreen", widescreen_activate);
    psx_mod_register_instruction_plugin("mmr.widescreen", SITE_DRAW, WORD_DRAW, anchor_race_display);
    psx_mod_register_instruction_plugin("mmr.widescreen", SITE_SHEETS, WORD_SHEETS, add_wide_sheets);
    psx_mod_register_instruction_plugin("mmr.widescreen", SITE_BLOCKS, WORD_BLOCKS, add_wide_blocks);
    for (int i = 0; i < POLYGON_TESTS; ++i)
        psx_mod_register_instruction_plugin("mmr.widescreen", k_polygon_test[i].at, k_polygon_test[i].word, keep_wide_polygons);
    psx_mod_register_command("mmr_widescreen_stats", widescreen_stats);
}
