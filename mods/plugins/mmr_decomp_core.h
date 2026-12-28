/* Hand-decompiled Micro Maniacs (PAL, SLES-01921) functions: pure C, no runtime
 * dependency, so the same code runs in the game (mmr_decomp.c) and in offline tests
 * (tools/tests/test_decomp.py builds it as a shared library).
 * Formats: docs/agent/formats/floor-grid.md. */
#ifndef MMR_DECOMP_CORE_H
#define MMR_DECOMP_CORE_H

#include <stdint.h>

typedef struct {
    uint32_t (*read_word)(uint32_t address);
    uint16_t (*read_half)(uint32_t address);
    uint8_t (*read_byte)(uint32_t address);
    void (*write_word)(uint32_t address, uint32_t value);
    void (*write_half)(uint32_t address, uint16_t value);
    void (*write_byte)(uint32_t address, uint8_t value);
    /* Batch 10: GTE data registers 30 / 31 (LZCS / LZCR), written by the original `Sqrt` (mtc2 a0,$30 ... mfc2 v0,$31).
     * Called once per C function that handled a call (never on a decline) with the last value passed to Sqrt and its
     * leading-sign-bit count. May be NULL (functions that do not touch the GTE never call it). */
    void (*gte_set)(uint32_t lzcs, uint32_t lzcr);
    /* Batch 11 / 12: the GTE instructions of MatrixApply (0x8001A7C0), MatrixMul and the ctc2 setters, in the order and form the
     * original issues them, so that every register the runtime keeps (backing words, FLAG, the derived registers) ends up as the
     * original leaves it. The plugin maps each one to the call the recompiled code makes: ctc2 -> a plain store, or gte_write_ctrl
     * for an aliased register (4, 12, 20, 26, 27, 29, 30, 31); mtc2 -> gte_write_data for an aliased one (1, 3, 5, 7..19, 23,
     * 28..31), else a plain store (0, 2, 4, 6); mfc2 -> the backing word (the helper read for an aliased one); cop2 -> gte_execute
     * with the 25-bit command. Required (not NULL) for the functions of batches 11 and 12 that issue GTE instructions. */
    void (*gte_ctc2)(uint32_t reg, uint32_t value);
    void (*gte_mtc2)(uint32_t reg, uint32_t value);
    uint32_t (*gte_mfc2)(uint32_t reg);
    void (*gte_cop2)(uint32_t command);
    /* Returns 0 while the PGXP engine is on: the original then also updates host-only precision shadows per instruction (and
     * inside gte_execute) that C cannot reach, so every path that issues GTE commands declines (nothing written, no GTE
     * instruction issued). NULL = always usable. */
    int (*gte_ok)(void);
    /* A function that may decline AFTER it issued GTE instructions calls gte_mark first and gte_undo on the decline: the plugin
     * snapshots / restores the GTE backing words (data, control, completion time). NULL allowed. */
    void (*gte_mark)(void);
    void (*gte_undo)(void);
    /* Batch 17: nonzero while the framework's widescreen cull is engaged (psx_ws_x_margin() > 0). The generated code then reads the
     * screen X of the GTE SXY words through psx_ws_sxy_read_x at the `[widescreen.cull] sxy_read_sites` of game.toml (a revealed band
     * reads as the screen edge), which C that issues the same GTE work does not reproduce: `PolysTransform` declines (the original
     * runs) while this says yes. NULL = never engaged. */
    int (*ws_cull)(void);
} MmrGuest;

/* Batch 39: calls to functions that have no C version. `call` runs the guest function `target` to its end, as the jal at `site_ra` - 8 of the
 * original does: a0..a3 = the arguments, `sp` = the original's own frame at that call (the C writes the stack arguments at sp + 16 .. itself,
 * before the call), and returns v0. In the game it is func_override_guest_call: the callee charges its own cycles, so the row's credit counts
 * the replaced instructions only. In the tests it is a scripted callee (run_mips `calls`).
 * RULE: a call cannot be undone, so a function makes every check that can decline BEFORE its first call. Memory read before a call must be
 * read again after it where the original does. Never use it in a function that waits for a frame or holds a main loop: savestates wait while
 * an override is running. */
typedef struct {
    uint32_t (*call)(uint32_t target, uint32_t site_ra, uint32_t sp, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3);
} MmrCalls;

/* Registered 64-byte pattern tables of the floor grid: {pointer, u16 count}. */
#define MMR_TRIGGER_TABLE  0x80065338u  /* chunk 20, read by 0x80029330 */
#define MMR_MATERIAL_TABLE 0x80065340u  /* chunk 21, read by 0x800293AC */

/* 0x80029330 / 0x800293AC: byte `sub` (an 8x8 sub-cell) of pattern `pattern` of the
 * table registered at `table`. Returns 0 (decline: let the original run, which hits a
 * `break`) when no table is registered; otherwise 1 with *out = the byte, or 0 when the
 * pattern index is out of range. */
int mmr_pattern_byte(const MmrGuest* g, uint32_t table, uint32_t pattern, uint32_t sub,
                     uint32_t* out);

/* ---- Batch 2: math helpers, feature test, pad actions, small table lookups ----
 * All take the 32-bit argument registers as they are (a0..a3) and return what the MIPS
 * leaves in v0. Functions returning int with an out pointer return 0 to DECLINE (the
 * original must run, nothing was written) in the one case where the original relies on
 * hardware behaviour not reproduced here (division by zero, unknown jump-table entry). */

/* 0x80019CDC FixDiv(a, b): a * (0x01000000 / b) >> 12 (signed, low 32 bits). Declines b == 0. */
int mmr_fix_div(uint32_t a, uint32_t b, uint32_t* out);

/* 0x8001A60C VecScale(out, in, s): out[i] = (in[i] * s) >> 12 for the three s32 of the
 * vector; returns s. Writes out[0..2] (12 bytes). */
uint32_t mmr_vec_scale(const MmrGuest* g, uint32_t out, uint32_t in, uint32_t s);

/* 0x8001A684 VecDiv(out, in, d): q = 0x01000000 / d (signed), then VecScale(out, in, q);
 * returns q in *quotient. Declines d == 0. */
int mmr_vec_div(const MmrGuest* g, uint32_t out, uint32_t in, uint32_t d, uint32_t* quotient);

/* 0x8001A6A0 VecDot(a, b): sum of (a[i] * b[i]) >> 12, each term cut to 32 bits, sum wraps. */
uint32_t mmr_vec_dot(const MmrGuest* g, uint32_t a, uint32_t b);

/* 0x8001A520 VecCross(out, a, b): fixed-point cross product, each product >> 12.
 * Writes out[0..2]; returns nothing (v0 is not set by the original). */
void mmr_vec_cross(const MmrGuest* g, uint32_t out, uint32_t a, uint32_t b);

#define MMR_STATE_BASE 0x80065A0Cu     /* game state block (feature words at +0x394 / +0x398) */
#define MMR_FEATURE_JUMP_TABLE 0x80063C24u
#define MMR_FEATURE_CAP_TABLE  0x80067FB8u

/* 0x8002FB10 FeatureOn(n): bit n (mod 32) of (state+0x394 & state+0x398), with the extra
 * rules of feature 5. Returns 1 with *out = result, or 0 (decline) when the jump table
 * holds a target other than the two the original has. */
int mmr_feature_on(const MmrGuest* g, uint32_t n, uint32_t* out);

#define MMR_PAD_NOW  0x800763C8u       /* action table, 21 bytes per player */
#define MMR_PAD_PREV 0x80076308u

/* 0x8002E500 PadAction(player, action, edge): the action byte as a signed 8-bit value;
 * with edge != 0 (low byte) only when it differs from the previous frame, else 0. */
uint32_t mmr_pad_action(const MmrGuest* g, uint32_t player, uint32_t action, uint32_t edge);

#define MMR_LINE_NODES    0x80065350u  /* {pointer, count}, 20-byte nodes (chunk 9) */
#define MMR_MATERIALS_PTR 0x800655A0u  /* chunk 14 records, 16 bytes each */

/* 0x800294C4 NodeGet(i): racing-line node pointer, 0 when unset or i >= count (unsigned). */
uint32_t mmr_node_get(const MmrGuest* g, uint32_t i);

/* 0x8002A678 MaterialGet(i): chunk 14 record pointer base + i * 16, 0 when unset (no range check). */
uint32_t mmr_material_get(const MmrGuest* g, uint32_t i);

/* 0x80039204 RacerSetMoveMode(racer, mode): racer+0x369 = old +0x368; +0x368 = mode (low
 * byte); mode 1 also sets +0x134 = 4096. Returns 4096 (what the original leaves in v0). */
uint32_t mmr_racer_set_move_mode(const MmrGuest* g, uint32_t racer, uint32_t mode);

/* GAME.BIN 0x80093DD0 PolyTrigger(poly): u16 at +0x1E & 0x3F. */
uint32_t mmr_poly_trigger(const MmrGuest* g, uint32_t poly);
/* GAME.BIN 0x80093DDC PolyMaterial(poly): (u16 at +0x1E >> 6) & 0x3F. */
uint32_t mmr_poly_material(const MmrGuest* g, uint32_t poly);

/* ---- Batch 3: racer helpers, pad / player port tables, state-machine tables, small writers ----
 * Same convention as batch 2: arguments as the 32-bit a0..a3 registers, result = v0. None of
 * these declines: every path of the original is reproduced (memory reads outside RAM are
 * whatever the reader returns, exactly as for the original loads). */

#define MMR_RACER_TABLE 0x800682C8u    /* pointers to the racer records, 4 bytes each */
#define MMR_RACE_FLAGS  0x80065A10u    /* bits 9..12: number of racers */
#define MMR_PAD_CONNECTED_MASK 0x80076540u
#define MMR_PAD_PORT_RECORDS   0x800764E8u  /* 4 bytes per port: {u16, u16 type} */
#define MMR_PLAYER_PORT_TABLE  0x80076488u  /* one byte per player */

/* 0x80039260 RacerPartNode(racer, part id): node of the racer's model whose part byte (+6 of
 * the 8-byte list entries) equals the id; 0 when none. */
uint32_t mmr_racer_part_node(const MmrGuest* g, uint32_t racer, uint32_t id);
/* 0x80038EE0 RacerAtRank(rank): racer whose byte +0x258 equals rank (first match among the
 * racers), else the first racer record pointer. */
uint32_t mmr_racer_at_rank(const MmrGuest* g, uint32_t rank);
/* 0x80039040 RacerRootMatrix(racer): [[racer+0x2E4]+4] + 16. */
uint32_t mmr_racer_root_matrix(const MmrGuest* g, uint32_t racer);
/* 0x8003976C RacerHeadingToNode(racer): u16 [[racer+0x30C]+0x58] = u16 [racer+0x13E]; returns it. */
uint32_t mmr_racer_heading_to_node(const MmrGuest* g, uint32_t racer);
/* 0x8002E6A8 PadIsConnected(slot): (mask >> (slot & 31)) & 1. */
uint32_t mmr_pad_is_connected(const MmrGuest* g, uint32_t slot);
/* 0x8002E720 PadPortType(port): u16 at 0x800764E8 + 4 * port + 2. */
uint32_t mmr_pad_port_type(const MmrGuest* g, uint32_t port);
/* 0x8002E73C PlayerPort(player): byte at 0x80076488 + (s16) player. */
uint32_t mmr_player_port(const MmrGuest* g, uint32_t player);
/* 0x8002E8F4 PadConfig(player): u16 at 0x800764E8 + 4 * byte[0x80076488 + player] + 2. */
uint32_t mmr_pad_config(const MmrGuest* g, uint32_t player);
/* 0x80053360 StateGet(ctx, slot): bits 7..13 of word [[ctx+4] + 12 * slot]. */
uint32_t mmr_state_get(const MmrGuest* g, uint32_t ctx, uint32_t slot);
/* 0x80053388 StatePending(ctx, slot): bits 14..20 of that word when bits 21..23 are non-zero, else 255. */
uint32_t mmr_state_pending(const MmrGuest* g, uint32_t ctx, uint32_t slot);
/* 0x800533C4 StateInfoFlags(ctx, state): byte 3 of the 16-byte record [ctx+0xC] + 16 * state. */
uint32_t mmr_state_info_flags(const MmrGuest* g, uint32_t ctx, uint32_t state);
/* 0x800533DC StateFlagsOfSlot(ctx, slot): byte 3 of the record of the slot's current state. */
uint32_t mmr_state_flags_of_slot(const MmrGuest* g, uint32_t ctx, uint32_t slot);
/* 0x80053540 StateJustEntered(ctx): bit 31 of the entry of the slot at bits 12..23 of [ctx]. */
uint32_t mmr_state_just_entered(const MmrGuest* g, uint32_t ctx);
/* 0x8001A960 MatrixIdentity(m): identity rotation 4096 as 9 s16, translation 3 words 0 at +20; returns m. */
uint32_t mmr_matrix_identity(const MmrGuest* g, uint32_t m);
/* 0x80026840 InstanceSetPosition(inst, x, y, z): s16 +0x18/0x1A/0x1C, then bit 0 of the u16 at
 * [inst+4]+0x52 cleared; returns inst. */
uint32_t mmr_instance_set_position(const MmrGuest* g, uint32_t inst, uint32_t x, uint32_t y, uint32_t z);
/* 0x8003356C RacerAddExternalPush(racer, vec): racer +0x3C8/+0x3CC/+0x3D0 += vec[0..2]; returns the
 * last sum (the value stored at +0x3D0). */
uint32_t mmr_racer_add_external_push(const MmrGuest* g, uint32_t racer, uint32_t vec);

/* ---- Batch 4: race code from GAME.BIN (loaded at 0x80084B40; every address below was checked
 * against the function starts of all the other overlays: none shares it) ----
 * Same convention as batch 3: arguments as a0..a3, result = v0, nothing declines. The v0 of
 * functions that are "void" in the game is still what the MIPS leaves (a value it loaded or
 * computed on every path), so callers that happen to look at it see the same thing. */

#define MMR_GHOST_PTR_A    0x800BF9B0u /* ghost buffer pointers, flag word at +4 */
#define MMR_GHOST_PTR_B    0x800BF9B4u
#define MMR_GHOST_BEST     0x800BF9B8u /* lap time of the stored ghost */
#define MMR_OLDEST_KEY     0x80076604u /* effect search record: best, ?, id, tag, ?, best age */

/* GAME.BIN 0x80093FD4 RacerCellSpeedHint(racer): byte 5 of the floor cell [racer+0x2E0] when
 * the racer is on a floor grid ([racer+0x31C] bit 3), else 0; stored as u16 at racer+0x382; returned. */
uint32_t mmr_racer_cell_speed_hint(const MmrGuest* g, uint32_t racer);
/* GAME.BIN 0x8009449C ObjectPositionGet(_, obj, out): out[0..2] = s16 +0x18..+0x1C of [obj+0x24]
 * (sign extended words); returns the last one. */
uint32_t mmr_object_position_get(const MmrGuest* g, uint32_t obj, uint32_t out);
/* GAME.BIN 0x80094594 TriggerFallReason(code): 51-52 -> 5, 53-54 -> 6, 11 and 63 -> 1, 15 -> 12, else 0. */
uint32_t mmr_trigger_fall_reason(uint32_t code);
/* GAME.BIN 0x800A2EE8 BestLapCompare(a, b): best lap (+0x240) of racer table[*a] minus that of table[*b]. */
uint32_t mmr_best_lap_compare(const MmrGuest* g, uint32_t a, uint32_t b);
/* GAME.BIN 0x800AB85C AngleMidpoint(a, b): b wrapped to within +-2048 of a (4096 per turn), then (a + b) / 2.
 * Returns 1 with *out = v0, or 0 (decline, original runs) for the inputs on which the original loops forever. */
int mmr_angle_midpoint(uint32_t a, uint32_t b, uint32_t* out);
/* GAME.BIN 0x800ABD58 RacerEffectUnlink(racer, effect): [racer+0x2AC] = 0 when it equals effect;
 * returns the old value. */
uint32_t mmr_racer_effect_unlink(const MmrGuest* g, uint32_t racer, uint32_t effect);
/* GAME.BIN 0x800AD160 DustEffectUpdate(_, fx): [fx+4] = 0 when [fx+0x60] is 0; returns [fx+0x60]. */
uint32_t mmr_dust_effect_update(const MmrGuest* g, uint32_t fx);
/* GAME.BIN 0x800B7804 GhostIsNewBest(racer): 1 when the lap just finished replaces the ghost. */
uint32_t mmr_ghost_is_new_best(const MmrGuest* g, uint32_t racer);
/* GAME.BIN 0x800B7F6C GhostDisarm(): clears bit 16 of the flag word (+4) of both ghost buffers;
 * returns the new flag word of the first-loaded pointer 0x800BF9B0. */
uint32_t mmr_ghost_disarm(const MmrGuest* g);
/* GAME.BIN 0x800B7210 TargetMarksAge(): for every racer, item word +0x2A0 bits 28-29 move to
 * bits 30-31 and bits 28-31 are cleared first; returns 0. */
uint32_t mmr_target_marks_age(const MmrGuest* g);
/* GAME.BIN 0x800B3868 / 38E8 / 3968 / 39EC / 3A6C / 3AEC EffectOldestFind*(effect): walker
 * callbacks that keep the effect with the smallest age word in the record at 0x80076604. */
uint32_t mmr_effect_oldest_find_roach1(const MmrGuest* g, uint32_t effect);
uint32_t mmr_effect_oldest_find_waldo(const MmrGuest* g, uint32_t effect);
uint32_t mmr_effect_oldest_find_beatbox(const MmrGuest* g, uint32_t effect);
uint32_t mmr_effect_oldest_find_toxin(const MmrGuest* g, uint32_t effect);
uint32_t mmr_effect_oldest_find_roach2(const MmrGuest* g, uint32_t effect);
uint32_t mmr_effect_oldest_find_vortex(const MmrGuest* g, uint32_t effect);

/* ---- Batch 5: functions that call other functions (their callees are C above; the callee C is called
 * directly with the arguments the original passes). Same convention: a0..a3 in, v0 out. The racer
 * stack frames are not reproduced. mmr_racer_material_update / mmr_racer_trigger_code return 0 (DECLINE,
 * nothing written, the original runs) when the floor-grid pattern table they read is not registered. ---- */

/* GAME.BIN 0x8009412C RacerSetBraking(racer): RacerSetMoveMode(racer, 2). */
uint32_t mmr_racer_set_braking(const MmrGuest* g, uint32_t racer);
/* EXE 0x800449DC VibrationIsOn(player): 1 when the motor halfword of the player's port record is non-zero. */
uint32_t mmr_vibration_is_on(const MmrGuest* g, uint32_t player);
/* EXE 0x800390B0 RacerPartPositionGet(racer, out, id): out[0..2] = translation of the part node, returns 1; 0 when no node. */
uint32_t mmr_racer_part_position_get(const MmrGuest* g, uint32_t racer, uint32_t out, uint32_t id);
/* EXE 0x80039650 PadDigitalSteerGet(player): PadAction 7 | PadAction 8 unless the player record word +0x3C is set. */
uint32_t mmr_pad_digital_steer_get(const MmrGuest* g, uint32_t player);
/* GAME.BIN 0x800ACD10 FallEffect14Update(racer, effect): ends the effect unless the control state is 17; returns the state. */
uint32_t mmr_fall_effect14_update(const MmrGuest* g, uint32_t racer, uint32_t effect);
/* GAME.BIN 0x800ABA98 State34FxUpdate(racer, effect): ends the effect unless the current or pending state is 34. */
uint32_t mmr_state34_fx_update(const MmrGuest* g, uint32_t racer, uint32_t effect);
/* GAME.BIN 0x800B34C0 / 0x800B350C State54Exit / State55Exit(_, idx): move mode restored when racer +0x31C bit 0. */
uint32_t mmr_state54_exit(const MmrGuest* g, uint32_t idx);
uint32_t mmr_state55_exit(const MmrGuest* g, uint32_t idx);
/* GAME.BIN 0x800B24C4 State13_53Exit(_, idx), 0x800B2B2C State33Exit, 0x800B3320 State48Exit, 0x800B32AC State45Exit:
 * clear control-state flags of racer table[idx], restore the move mode when +0x31C bit 0. */
uint32_t mmr_state13_53_exit(const MmrGuest* g, uint32_t idx);
uint32_t mmr_state33_exit(const MmrGuest* g, uint32_t idx);
uint32_t mmr_state48_exit(const MmrGuest* g, uint32_t idx);
uint32_t mmr_state45_exit(const MmrGuest* g, uint32_t idx);
/* GAME.BIN 0x800B1D94 State37Enter(ctx, idx): sets flag bits 19, 23, 24 of racer table[idx] when StateJustEntered(ctx). */
uint32_t mmr_state37_enter(const MmrGuest* g, uint32_t ctx, uint32_t idx);
/* GAME.BIN 0x8009DDDC RacerPauseOwnerClaim(slot). */
uint32_t mmr_racer_pause_owner_claim(const MmrGuest* g, uint32_t slot);
/* GAME.BIN 0x800A2F20 RacerInAttackOrRespawnState(racer): current or pending state is 12, 13, 22 or 55. */
uint32_t mmr_racer_in_attack_or_respawn_state(const MmrGuest* g, uint32_t racer);
/* GAME.BIN 0x800A2D88 RacerIsRacing(racer). */
uint32_t mmr_racer_is_racing(const MmrGuest* g, uint32_t racer);
/* GAME.BIN 0x800A2214 RacersStillRacing(exclude): number of the other racers that pass the RacerIsRacing test. */
uint32_t mmr_racers_still_racing(const MmrGuest* g, uint32_t exclude);
/* GAME.BIN 0x800B7100 AttackButtonsRead(racer, out_a, out_b). */
uint32_t mmr_attack_buttons_read(const MmrGuest* g, uint32_t racer, uint32_t out_a, uint32_t out_b);
/* GAME.BIN 0x80093DF0 RacerMaterialUpdate(racer): 1 with *out = v0, or 0 (decline). */
int mmr_racer_material_update(const MmrGuest* g, uint32_t racer, uint32_t* out);
/* GAME.BIN 0x80093C88 RacerTriggerCode(racer): 1 with *out = v0, or 0 (decline). */
int mmr_racer_trigger_code(const MmrGuest* g, uint32_t racer, uint32_t* out);

/* ---- Batch 6: racer physics, locomotion states, laps and progress (20 functions). Same convention. FixMul is
 * computed inline; the functions that call it with data as the first argument DECLINE (return 0, nothing written)
 * when that argument is 6021, the constant the gravity mod rescales. The void ones touch no result register: the
 * override leaves v0 alone. ---- */

/* EXE 0x800334B8 RacerExternalPush(racer): +0x108/+0x10C/+0x110 = ((x / 32) + push +0x3C8/+0x3CC/+0x3D0) * 32; returns the last. */
uint32_t mmr_racer_external_push(const MmrGuest* g, uint32_t racer);
/* EXE 0x80038AD0 RacerStopMotion(racer): zeroes the velocity words, clears +0x31C bit 4; returns the new +0x31C. */
uint32_t mmr_racer_stop_motion(const MmrGuest* g, uint32_t racer);
/* EXE 0x8002963C CellRacingNode(cell, out): racing-line node of a floor cell (0 when null or flag bit 0), also stored at out. */
uint32_t mmr_cell_racing_node(const MmrGuest* g, uint32_t cell, uint32_t out);
/* EXE 0x8002968C RacingNodeIndex(node): index of a racing-line node, -1 when unset. */
uint32_t mmr_racing_node_index(const MmrGuest* g, uint32_t node);
/* EXE 0x800296DC CellProgressState(cell): floor byte 0 bit 0 -> 2, bit 1 -> 1, else 0. */
uint32_t mmr_cell_progress_state(const MmrGuest* g, uint32_t cell);
/* EXE 0x80031F64 ObjectExpire(object): [object+4] = 0 (no result). */
void mmr_object_expire(const MmrGuest* g, uint32_t object);
/* EXE 0x80037680 ForkChoiceProbability(costA, costB): 1 with *out = chance 4.12; 0 (decline) when the FixMul argument is 6021 or the divisor 0. */
int mmr_fork_choice_probability(const MmrGuest* g, uint32_t a, uint32_t b, uint32_t* out);
/* GAME.BIN 0x800BBCAC RacerMotionClear(racer): zeroes the velocity and wanted velocity words (no result). */
void mmr_racer_motion_clear(const MmrGuest* g, uint32_t racer);
/* GAME.BIN 0x80093C34 RacerSplashRelease(racer): ends the emitter object +0x3A4 unless locomotion 4; returns 4. */
uint32_t mmr_racer_splash_release(const MmrGuest* g, uint32_t racer);
/* GAME.BIN 0x80086274 State11Exit(_, idx), 0x800B264C State22Exit, 0x800B2998 State24Exit, 0x800B306C State40Exit,
 * 0x800B310C State42Exit: clear control-state flag bits of racer table[idx]. */
uint32_t mmr_state11_exit(const MmrGuest* g, uint32_t idx);
uint32_t mmr_state22_exit(const MmrGuest* g, uint32_t idx);
uint32_t mmr_state24_exit(const MmrGuest* g, uint32_t idx);
uint32_t mmr_state40_exit(const MmrGuest* g, uint32_t idx);
uint32_t mmr_state42_exit(const MmrGuest* g, uint32_t idx);
/* GAME.BIN 0x800AC810 FallEffect8End(racer, _): 1 with *out = new +0x31C; 0 (decline) for a null racer (v0 undefined there). */
int mmr_fall_effect8_end(const MmrGuest* g, uint32_t racer, uint32_t* out);
/* GAME.BIN 0x800AC6FC FallEffect8Update(racer, effect): 1 with *out = [effect+0xDC]; 0 (decline) when the sine value is 6021. */
int mmr_fall_effect8_update(const MmrGuest* g, uint32_t racer, uint32_t effect, uint32_t* out);
/* GAME.BIN 0x80086828 RacerShadowTintUpdate(racer): eases the shadow tint bytes +0x308..+0x30A; v0 = 1 when the value was below 97. */
uint32_t mmr_racer_shadow_tint_update(const MmrGuest* g, uint32_t racer);
/* GAME.BIN 0x800A26CC RaceAverageProgress(): [0x80065D9C] = mean progress of the racers still racing; v0 = 0x80060000. */
uint32_t mmr_race_average_progress(const MmrGuest* g);
/* GAME.BIN 0x800A2850 RacerRankCompare(pa, pb) and 0x800A2AD0 RacerRankCompareCircuit12: sort comparators on two slot bytes. */
uint32_t mmr_racer_rank_compare(const MmrGuest* g, uint32_t pa, uint32_t pb);
uint32_t mmr_racer_rank_compare_circuit12(const MmrGuest* g, uint32_t pa, uint32_t pb);

/* ---- Batch 7: functions of an ordinary race (clock, state machine, pad words, pickups, vector / camera helpers).
 * Same convention; `int` results return 0 to DECLINE (nothing written, the original runs). ---- */

/* EXE 0x8004A5A0 ClockNow(id): stopwatch id (0-3); 0 (decline) for id >= 4 (the original breaks). */
int mmr_clock_now(const MmrGuest* g, uint32_t id, uint32_t* out);
/* EXE 0x8001A4AC VecScaleXY(out, v, s): out.xy = v.xy * s >> 12 ; returns s. */
uint32_t mmr_vec_scale_xy(const MmrGuest* g, uint32_t out, uint32_t v, uint32_t s);
/* EXE 0x8001A71C VecLengthSq(v): sum of the three squares, each >> 12. */
uint32_t mmr_vec_length_sq(const MmrGuest* g, uint32_t v);
/* EXE 0x80023384 CameraRelative(out, pos): out = pos - camera position; returns the last difference. */
uint32_t mmr_camera_relative(const MmrGuest* g, uint32_t out, uint32_t pos);
/* EXE 0x8002CE0C PadStickDirections(pad, edge): stick bytes of the pad (9 = all) as d-pad bits. */
uint32_t mmr_pad_stick_directions(const MmrGuest* g, uint32_t pad, uint32_t edge);
/* EXE 0x8002CF94 PadButtonsGet(port, mask): buttons held (mask bits: only new presses); port 9 = all. */
uint32_t mmr_pad_buttons_get(const MmrGuest* g, uint32_t port, uint32_t mask);
/* EXE 0x8002E568 PlayerButtonsGet(player, mask): PadButtonsGet of the player's port. */
uint32_t mmr_player_buttons_get(const MmrGuest* g, uint32_t player, uint32_t mask);
/* EXE 0x8002FCA0 CircuitCurrent(): race circuit number of the state block (remapped, clamped). */
uint32_t mmr_circuit_current(const MmrGuest* g);
/* EXE 0x80053410 StateCount(ctx, state): number of slots in that state. */
uint32_t mmr_state_count(const MmrGuest* g, uint32_t ctx, uint32_t state);
/* EXE 0x80053468 StateElapsed(ctx): 1 with *out = time in the state; 0 (decline) for a clock id of 4 or more. */
int mmr_state_elapsed(const MmrGuest* g, uint32_t ctx, uint32_t* out);
/* EXE 0x800534B8 StateTimeLeft(ctx): 1 with *out; 0 (decline) for a clock id of 4 or more on the path that reads the clock. */
int mmr_state_time_left(const MmrGuest* g, uint32_t ctx, uint32_t* out);
/* EXE 0x80053570 StateFirstOfState(ctx): no lower slot in the same state. */
uint32_t mmr_state_first_of_state(const MmrGuest* g, uint32_t ctx);
/* EXE 0x80053608 StateSlotsInSync(ctx): no higher slot in the same state (the symbol note has it the other way round). */
uint32_t mmr_state_slots_in_sync(const MmrGuest* g, uint32_t ctx);
/* EXE 0x80052B7C StateSlotEvent(ctx, slot, event, priority): queue the next state of a slot; 1 accepted, 0 refused. */
uint32_t mmr_state_slot_event(const MmrGuest* g, uint32_t ctx, uint32_t slot, uint32_t event, uint32_t prio);
/* EXE 0x800532A0 StateMachineRequest(ctx, slot or -1, event, priority). */
uint32_t mmr_state_machine_request(const MmrGuest* g, uint32_t ctx, uint32_t slot, uint32_t event, uint32_t prio);
/* EXE 0x8003419C TransitionActive(): transition phase byte not 0. */
uint32_t mmr_transition_active(const MmrGuest* g);
/* GAME.BIN 0x8009DE60 PauseFlagGet(): the pause latch byte. */
uint32_t mmr_pause_flag_get(const MmrGuest* g);
/* GAME.BIN 0x800A44E8 RacerControlState(racer, event, priority) and 0x800A448C RacerControlStateLow(racer, event). */
uint32_t mmr_racer_control_state(const MmrGuest* g, uint32_t racer, uint32_t event, uint32_t prio);
uint32_t mmr_racer_control_state_low(const MmrGuest* g, uint32_t racer, uint32_t event);
/* EXE 0x80029D48 RacerPickupCheck(racer): 1 with *out = kind of the pickup taken (0 for none); 0 (decline) when a FixMul argument is 6021. */
int mmr_racer_pickup_check(const MmrGuest* g, uint32_t racer, uint32_t* out);

/* ---- Batch 8: instances / nodes (show, hide, rotation), racer visibility, tweens, vibration, a pad word and a sound word.
 * Same convention. The `int` ones with a `uint32_t* v0` return 1 with *v0 = what the original leaves in v0, or 0 when the
 * original leaves v0 as the caller had it (the override must not write it): they never decline. ---- */

/* EXE 0x800268A8 InstanceSetRotation(inst, a, b, c): s16 +0x10 / +0x12 / +0x14 (only c at +0x10 when +0x38 bit 0 is set), node bit 0 of +0x52 cleared; returns inst. */
uint32_t mmr_instance_set_rotation(const MmrGuest* g, uint32_t inst, uint32_t a, uint32_t b, uint32_t c);
/* EXE 0x800268F0 InstanceSetUpVector(inst, x, y, z): s16 +0x12 / +0x14 / +0x16, +0x38 bit 0 set; returns inst. */
uint32_t mmr_instance_set_up_vector(const MmrGuest* g, uint32_t inst, uint32_t x, uint32_t y, uint32_t z);
/* EXE 0x80026984 InstanceHide(inst): +0x38 bit 4 cleared, node +0x50 bit 1 set; returns the node flags. */
uint32_t mmr_instance_hide(const MmrGuest* g, uint32_t inst);
/* EXE 0x800269A8 InstanceShow(inst): +0x38 bit 4 set, node +0x50 bit 1 cleared; returns the node flags. */
uint32_t mmr_instance_show(const MmrGuest* g, uint32_t inst);
/* EXE 0x80026EB8 NodeHide(node) / 0x80026ED8 NodeShow(node): u16 +0x50 bit 1 set / cleared; a null node leaves v0 alone. */
int mmr_node_hide(const MmrGuest* g, uint32_t node, uint32_t* v0);
int mmr_node_show(const MmrGuest* g, uint32_t node, uint32_t* v0);
/* EXE 0x80038830 RacerSetRotation(racer, rx, ry, yaw): InstanceSetRotation of the model, u16 +0x13E = yaw; returns the racer, 0 without a model. */
uint32_t mmr_racer_set_rotation(const MmrGuest* g, uint32_t racer, uint32_t rx, uint32_t ry, uint32_t yaw);
/* EXE 0x80038DB4 RacerShowAll(racer) / 0x80038E5C RacerHideAll(racer): visibility bits and the model, node and second instance; null racer leaves v0 alone. */
int mmr_racer_show_all(const MmrGuest* g, uint32_t racer, uint32_t* v0);
int mmr_racer_hide_all(const MmrGuest* g, uint32_t racer, uint32_t* v0);
/* EXE 0x8003A784 TweenSet16(tween, value): s16 tween held at value, duration and start 0; returns the word +0xC. */
uint32_t mmr_tween_set16(const MmrGuest* g, uint32_t tween, uint32_t value);
/* EXE 0x8003AA38 ColorTweenSet(tween, rgb): colour tween held at the three signed bytes of rgb; returns the sign extended first byte. */
uint32_t mmr_color_tween_set(const MmrGuest* g, uint32_t tween, uint32_t rgb);
/* EXE 0x800341AC TransitionResult(): the word 0x800681B0. */
uint32_t mmr_transition_result(const MmrGuest* g);
/* EXE 0x80033C5C PointInTriangle2D(point, tri): 1 when the x / y point is inside the triangle of the three 12-byte vertices. */
uint32_t mmr_point_in_triangle_2d(const MmrGuest* g, uint32_t point, uint32_t tri);
/* EXE 0x8002D0DC PadButtonsAllPorts(pad, edge): held buttons of pad 9 (all) or of one pad; with edge only the new presses. */
uint32_t mmr_pad_buttons_all_ports(const MmrGuest* g, uint32_t pad, uint32_t edge);
/* EXE 0x8004667C SoundVoiceSetParam(owner, voice, value): voice volume := value, returns voice; -1 when refused. */
uint32_t mmr_sound_voice_set_param(const MmrGuest* g, uint32_t owner, uint32_t voice, uint32_t value);
/* EXE 0x80044840 VibrationSet(motors, port): the two motor bytes of the port record; returns motors >> 8. */
uint32_t mmr_vibration_set(const MmrGuest* g, uint32_t motors, uint32_t port);
/* EXE 0x80044864 VibrationStart(motors, player, ms): starts a rumble pulse (see the .c); v0 = last clock value or 0. */
uint32_t mmr_vibration_start(const MmrGuest* g, uint32_t motors, uint32_t player, uint32_t ms);
/* EXE 0x8003917C RacerRumbleRaw(racer, motors, ms): gates, then VibrationStart. */
uint32_t mmr_racer_rumble_raw(const MmrGuest* g, uint32_t racer, uint32_t motors, uint32_t ms);
/* GAME.BIN 0x800B3B70 RacerRumble(racer, line): gates, then VibrationStart with the word of the rumble table; null racer leaves v0 alone. */
int mmr_racer_rumble(const MmrGuest* g, uint32_t racer, uint32_t line, uint32_t* v0);
/* GAME.BIN 0x8009A9EC MotionBlurSet(on): the blur word 0x800BDD58 cleared (argument low byte 0) or set to 1 when it was 0. */
uint32_t mmr_motion_blur_set(const MmrGuest* g, uint32_t on);

/* ---- Batch 9: animation, state machine init, split pad buttons, fixed-point math, camera presets, vibration power budget, text
 * lookup, menu item setup, empty racer hooks, motion blur packets, ghost arming. Same convention: the `int` ones return 0 to
 * DECLINE (nothing written, the original runs) except mmr_racer_empty_hook / mmr_ghost_arm, whose `uint32_t* v0` form returns 1 with
 * *v0 = what the original leaves in v0, or 0 when it leaves v0 as the caller had it (the override must not write it). ---- */

/* EXE 0x80024B78 AnimPlay(anim, index, force, fps): 1 when the animation (re)starts, else 0. */
uint32_t mmr_anim_play(const MmrGuest* g, uint32_t anim, uint32_t index, uint32_t force, uint32_t fps);
/* EXE 0x8005313C StateMachineInit(ctx, slots, state, group): 1 with *v0; 0 (decline) for a clock id of 4 or more or entries overlapping the id byte. */
int mmr_state_machine_init(const MmrGuest* g, uint32_t ctx, uint32_t slots, uint32_t state, uint32_t group, uint32_t* v0);
/* EXE 0x8002E0A4 PlayerButtonsMapped(slot, edge): button word of a player's pad (split pads remapped per half). */
uint32_t mmr_player_buttons_mapped(const MmrGuest* g, uint32_t slot, uint32_t edge);
/* EXE 0x80019E18 FixTan(angle) / 0x80019D94 ArcSin(s) / 0x80019D0C FixReciprocal(x): 1 with *out; 0 (decline) on the addi / sub overflow (FixTan, ArcSin) and on x = 0. */
int mmr_fix_tan(const MmrGuest* g, uint32_t angle, uint32_t* out);
int mmr_arc_sin(const MmrGuest* g, uint32_t s, uint32_t* out);
int mmr_fix_reciprocal(uint32_t x, uint32_t* out);
/* EXE 0x8002315C CameraPresetSetTargetPos(preset, blend, pos) / 0x8002333C CameraPresetGet / 0x8002345C CameraPresetTargetGet(out) / 0x80023498 CameraPresetScreenOffsetGet(out). */
uint32_t mmr_camera_preset_set_target_pos(const MmrGuest* g, uint32_t preset, uint32_t blend, uint32_t pos);
uint32_t mmr_camera_preset_get(const MmrGuest* g);
uint32_t mmr_camera_preset_target_get(const MmrGuest* g, uint32_t out);
uint32_t mmr_camera_preset_screen_offset_get(const MmrGuest* g, uint32_t out);
/* EXE 0x80043DCC VibrationPowerBudget(port): 0, or -1 when a requested motor does not fit the budget of 60. */
uint32_t mmr_vibration_power_budget(const MmrGuest* g, uint32_t port);
/* EXE 0x80052974 TextGet(id): pointer to text `id` of the current language. */
uint32_t mmr_text_get(const MmrGuest* g, uint32_t id);
/* EXE 0x80062390 MenuItemSetup(screen, drawCb, confirmCb, id): sets the last item's id and callbacks. */
uint32_t mmr_menu_item_setup(const MmrGuest* g, uint32_t screen, uint32_t draw, uint32_t confirm, uint32_t id);
/* GAME.BIN 0x80093C2C RacerEmptyHookA / 0x80093C80 RacerEmptyHookB: `jr ra`, always "v0 untouched" (returns 0). */
int mmr_racer_empty_hook(const MmrGuest* g, uint32_t* v0);
/* GAME.BIN 0x80099614 MotionBlurDraw(): builds the blur quad (state 1) or the sprite grid (state 2) into the packet pool. */
uint32_t mmr_motion_blur_draw(const MmrGuest* g);
/* GAME.BIN 0x800B7660 GhostArm(racer, ghost): arms the ghost buffers at a lap start; 0 (v0 untouched) when both are null. */
int mmr_ghost_arm(const MmrGuest* g, uint32_t racer, uint32_t ghost, uint32_t* v0);


/* ---- Batch 10: square root, vector lengths, atan2, racer distances, shape pushes, heading / grip / AI steering.
 * Same convention as batch 9 (`int` return 0 = DECLINE: nothing written, the original runs). The functions that call the
 * original Sqrt (0x80019D20) also set the GTE registers it sets (mmr_gte_lzcr, MmrGuest.gte_set). ---- */

/* The GTE rule for LZCR (gte.cpp): the count of leading bits equal to bit 31 of LZCS (1 to 32; 32 for 0 and for -1). */
uint32_t mmr_gte_lzcr(uint32_t lzcs);
/* EXE 0x80019D20 Sqrt(a): table square root (0x80068BB0), the GTE leading-zero counter as the normaliser; 0 for 0. */
uint32_t mmr_sqrt(const MmrGuest* g, uint32_t a);
/* EXE 0x8001A78C VecLength(v) = Sqrt(VecLengthSq(v)); 0x8001A44C VecLengthXY(v) = Sqrt(x*x>>12 + y*y>>12). */
uint32_t mmr_vec_length(const MmrGuest* g, uint32_t v);
uint32_t mmr_vec_length_xy(const MmrGuest* g, uint32_t v);
/* EXE 0x80049EC8 Atan2(x, y): table angle (0x80068D44), 4096 per turn; 0 (decline) where the original breaks (divide by zero). */
int mmr_atan2(const MmrGuest* g, uint32_t x, uint32_t y, uint32_t* out);
/* EXE 0x8002958C NodeTrackDistance(node, pos): node distance (+12) minus |node - pos|, wrapped to the lap length. */
uint32_t mmr_node_track_distance(const MmrGuest* g, uint32_t node, uint32_t pos);
/* EXE 0x80038B38 RacerDistancesUpdate(racer) / 0x800363EC RacerDistancesAll(): distances to the other racers into +0x338 + 4 j. */
uint32_t mmr_racer_distances_update(const MmrGuest* g, uint32_t racer);
uint32_t mmr_racer_distances_all(const MmrGuest* g);
/* EXE 0x800233CC ModelCameraDistance(vec): VecLength(vec - camera). */
uint32_t mmr_model_camera_distance(const MmrGuest* g, uint32_t vec);
/* EXE 0x80029258 FloorDirection(cell, sub, dir): direction angle of a floor cell; 0 (decline) where the original breaks. */
int mmr_floor_direction(const MmrGuest* g, uint32_t cell, uint32_t sub, uint32_t dir, uint32_t* out);
/* EXE 0x80032A10 ShapePushOut(shape, pos, div, out): 1 with *v0 = 0 / 1 (out written when 1); 0 (decline) for a FixMul first
 * argument of 6021, a zero divisor, a kind or jump-table target the original has no case for, a break, or (batch 11, the
 * kind-2 matrix transform runs MatrixApply) PGXP on. 0x800332AC ShapePushAdd(shape, pos, acc, radius), 0x80033390 ZonePushApply(zone, racer). */
int mmr_shape_push_out(const MmrGuest* g, uint32_t shape, uint32_t pos, uint32_t div, uint32_t out, uint32_t* v0);
int mmr_shape_push_add(const MmrGuest* g, uint32_t shape, uint32_t pos, uint32_t acc, uint32_t radius, uint32_t* v0);
int mmr_zone_push_apply(const MmrGuest* g, uint32_t zone, uint32_t racer, uint32_t* v0);
/* GAME.BIN 0x800B89D0 RacerObjectPushes(racer): every type 22 object of the list pushes the racer sphere (ShapePushAdd). */
int mmr_racer_object_pushes(const MmrGuest* g, uint32_t racer, uint32_t* v0);
/* GAME.BIN 0x8008DEF0 RacerHeadingVector(racer): wanted velocity +0x1E0 = heading direction in the floor plane x speed; declines a zero length. */
int mmr_racer_heading_vector(const MmrGuest* g, uint32_t racer, uint32_t* v0);
/* GAME.BIN 0x800932D4 RacerSurfaceGrip(racer): grip limits and speed scale from the material record of +0x375. */
int mmr_racer_surface_grip(const MmrGuest* g, uint32_t racer, uint32_t* v0);
/* GAME.BIN 0x8008E050 AiSteerToTarget(racer): wanted heading +0xEC and distance +0xF8 to the AI target; declines like Atan2 / FixMul 6021 / an unknown wobble target. */
int mmr_ai_steer_to_target(const MmrGuest* g, uint32_t racer, uint32_t* v0);

/* ---- Batch 11: MatrixApply (GTE through the MmrGuest hooks) and what is built on it, rotation matrices, sound pan, camera blend,
 * attack areas, tweens, sprite quad. Every int function returns 0 (declined: nothing written, the GTE words and the GTE
 * completion time as they were) or 1 with *v0 = the original's v0; the others cannot decline. Stack arguments are explicit. */
/* EXE 0x8001A7C0 MatrixApply(out, v, m): out[3] = M * v >> 12 through two MVMVA commands; declines while PGXP is on. */
int mmr_matrix_apply(const MmrGuest* g, uint32_t out, uint32_t v, uint32_t m, uint32_t* v0);
/* GAME.BIN 0x8009234C RacerSidePoints(racer): the two side points +0x3D8 / +0x3E4 turned by the heading, plus the position / 32. */
int mmr_racer_side_points(const MmrGuest* g, uint32_t racer, uint32_t* v0);
/* EXE 0x800366BC RacerStickHeadingBuild(racer): the pad stick turned into a world heading (+0x3B0) and strength (+0x3B2). */
int mmr_racer_stick_heading_build(const MmrGuest* g, uint32_t racer, uint32_t* v0);
/* EXE 0x800491B8 MatrixInverse(out, m): inverse of a 3x3 s16 rotation and of its translation (words +20..+28). */
int mmr_matrix_inverse(const MmrGuest* g, uint32_t out, uint32_t m, uint32_t* v0);
/* EXE 0x80048FAC RotMatrixYXZ(out, rx, ry, rz), 0x80026D94 NodeSetPose(key, mat), 0x80026D24 NodeSetPoseBytes(key, mat). */
int mmr_rot_matrix_yxz(const MmrGuest* g, uint32_t out, uint32_t rx, uint32_t ry, uint32_t rz, uint32_t* v0);
int mmr_node_set_pose(const MmrGuest* g, uint32_t key, uint32_t mat, uint32_t* v0);
int mmr_node_set_pose_bytes(const MmrGuest* g, uint32_t key, uint32_t mat, uint32_t* v0);
/* EXE 0x8004521C SoundDistancePan(volume, vec, left, right): the two channel gains (s16 at left / right) of a sound at vec. */
int mmr_sound_distance_pan(const MmrGuest* g, uint32_t volume, uint32_t vec, uint32_t left, uint32_t right, uint32_t* v0);
/* EXE 0x80021C30 CameraBlendSlotStep(slot, now): one 28-byte camera blend slot. */
int mmr_camera_blend_slot_step(const MmrGuest* g, uint32_t slot, uint32_t now, uint32_t* v0);
/* GAME.BIN 0x800B4C54 AttackAreaHasTargets(racer, radius, height, half angle, mode), 0x800B4B1C AttackVariantHasTargets(racer, level, variant). */
int mmr_attack_area_has_targets(const MmrGuest* g, uint32_t racer, uint32_t radius, uint32_t height, uint32_t half,
                                uint32_t mode, uint32_t* v0);
int mmr_attack_variant_has_targets(const MmrGuest* g, uint32_t racer, uint32_t level, uint32_t variant, uint32_t* v0);
/* EXE 0x8003A7C0 TweenStart16(tween, from, to, duration, curve, a, b), 0x8003AA98 ColorTweenStart(tween, from, to, duration,
 * curve, a, b): the last three are the stack arguments (bytes). They return v0 = ClockNow(1) and cannot decline. */
uint32_t mmr_tween_start16(const MmrGuest* g, uint32_t t, uint32_t from, uint32_t to, uint32_t duration, uint32_t curve,
                           uint32_t a, uint32_t b);
uint32_t mmr_color_tween_start(const MmrGuest* g, uint32_t t, uint32_t from, uint32_t to, uint32_t duration, uint32_t curve,
                               uint32_t a, uint32_t b);
/* EXE 0x80048D48 SpriteQuadBuild(desc, sub, points, colour, ot): textured quad into the ordering table; declines where the
 * original's add / addi would trap. */
int mmr_sprite_quad_build(const MmrGuest* g, uint32_t desc, uint32_t sub, uint32_t points, uint32_t colour, uint32_t ot,
                          uint32_t* v0);

/* ---- Batch 12: the GTE matrix product and setters, tweens, animation tracks, model show / hide, a path walker, effect anchors,
 * a floor cell lookup, the HUD fade. The int functions return 0 = declined (nothing written, GTE words and completion time as they
 * were); 1 = done (*v0 = the original's v0 where there is a v0 argument); 2 (EffectFollowOwner) = done, v0 left as it was. The
 * `uint32_t` ones cannot decline. Stack arguments are explicit. */
/* EXE 0x8001A8E0 GteSetMatrix(m) / 0x8001AC00 GteSetProjection(x, y, h): ctc2 only, v0 untouched; decline while PGXP is on. */
int mmr_gte_set_matrix(const MmrGuest* g, uint32_t m);
int mmr_gte_set_projection(const MmrGuest* g, uint32_t x, uint32_t y, uint32_t h);
/* EXE 0x8001AA6C MatrixMul(out, a, b) / 0x8001A9A0 MatrixScaleByVec(out, m, vec): 3x3 product + translation through the GTE; v0 = out + 20. */
int mmr_matrix_mul(const MmrGuest* g, uint32_t out, uint32_t a, uint32_t b, uint32_t* v0);
int mmr_matrix_scale_by_vec(const MmrGuest* g, uint32_t out, uint32_t m, uint32_t vec, uint32_t* v0);
/* EXE 0x8003AB60 Tween32Set(t, value) / 0x8003AB98 Tween32Start(t, from, to, duration; curve, a, b stack bytes) /
 * 0x8003A92C Vec16TweenStart(t, from*, to*, duration; mode, curve, b stack bytes). */
uint32_t mmr_tween32_set(const MmrGuest* g, uint32_t t, uint32_t value);
uint32_t mmr_tween32_start(const MmrGuest* g, uint32_t t, uint32_t from, uint32_t to, uint32_t duration, uint32_t curve,
                           uint32_t a, uint32_t b);
uint32_t mmr_vec16_tween_start(const MmrGuest* g, uint32_t t, uint32_t from, uint32_t to, uint32_t duration, uint32_t mode,
                               uint32_t curve, uint32_t b);
/* EXE 0x80026910 InstanceSetScale(inst, x, y, z), 0x80025288 AnimSetFps(inst, fps), 0x800250EC AnimSetTrack(inst, track, force),
 * 0x80024D38 AnimTrackNext(inst), 0x800230F4 CameraPresetSetScreenOffset(preset, blend, xy*). */
uint32_t mmr_instance_set_scale(const MmrGuest* g, uint32_t inst, uint32_t x, uint32_t y, uint32_t z);
uint32_t mmr_anim_set_fps(const MmrGuest* g, uint32_t inst, uint32_t fps);
uint32_t mmr_anim_set_track(const MmrGuest* g, uint32_t inst, uint32_t track, uint32_t force);
uint32_t mmr_anim_track_next(const MmrGuest* g, uint32_t inst);
uint32_t mmr_camera_preset_set_screen_offset(const MmrGuest* g, uint32_t preset, uint32_t blend, uint32_t xy);
/* EXE 0x80039568 RacerSetShading(racer, shade) (v0 = 0; declines on a list of 1024 nodes without an end), 0x80038D50
 * RacerShowModel / 0x80038D80 RacerHideModel(racer) (0 = null racer, v0 untouched; 1 = *v0 set). */
int mmr_racer_set_shading(const MmrGuest* g, uint32_t racer, uint32_t shade);
int mmr_racer_show_model(const MmrGuest* g, uint32_t racer, uint32_t* v0);
int mmr_racer_hide_model(const MmrGuest* g, uint32_t racer, uint32_t* v0);
/* EXE 0x800280CC PathAdvance(state, delta, end mode, stride mode). */
uint32_t mmr_path_advance(const MmrGuest* g, uint32_t state, uint32_t delta, uint32_t endmode, uint32_t stride);
/* EXE 0x8002FF54 EffectFollowOwner(body, owner): 0 = declined (a part without a node), 1 = *v0 set, 2 = v0 untouched. */
int mmr_effect_follow_owner(const MmrGuest* g, uint32_t body, uint32_t owner, uint32_t* v0);
/* EXE 0x800276AC FloorCellInBlock(block, point, sub): the cell pointer or 0; declines on PGXP and on the original's break. */
int mmr_floor_cell_in_block(const MmrGuest* g, uint32_t block, uint32_t point, uint32_t sub, uint32_t* v0);
/* GAME.BIN 0x8009ADA4 HudFadeSet(mode) (declines a mode above 3) and 0x8009AF30 RacerTargetableUpdate(racer). */
int mmr_hud_fade_set(const MmrGuest* g, uint32_t mode, uint32_t* v0);
uint32_t mmr_racer_targetable_update(const MmrGuest* g, uint32_t racer);

/* ---- Batch 13: the 3D sprite macros, a sprite packet, the camera matrix, the floor search, the sway, clocks, small setters.
 * `sp` is the caller's stack pointer where the original keeps state in the dead words below it. The int functions return 0 =
 * declined (nothing written, GTE words and completion time as they were); 1 = done (*v0 = the original's v0 where there is a v0
 * argument); 2 (mmr_sprite3d_end) = done, v0 left as it was. A clock function that returns 0 for "v0 not written" says so. */
uint32_t mmr_race_view_racer_set(const MmrGuest* g, uint32_t racer);
uint32_t mmr_camera_zone_set_current(const MmrGuest* g, uint32_t zone);
int mmr_camera_zone_get(const MmrGuest* g, uint32_t i, uint32_t* v0);
int mmr_clock_is_running(const MmrGuest* g, uint32_t clock, uint32_t* v0);
int mmr_clock_stop(const MmrGuest* g, uint32_t clock, uint32_t* v0);          /* 1 = v0 written, 0 = v0 untouched; never declines */
void mmr_tween_stop(const MmrGuest* g, uint32_t t);
uint32_t mmr_node_set_position(const MmrGuest* g, uint32_t node, uint32_t x, uint32_t y, uint32_t z);
uint32_t mmr_instance_size_get(const MmrGuest* g, uint32_t inst);
uint32_t mmr_path_state_init(const MmrGuest* g, uint32_t a, uint32_t state, uint32_t b);
uint32_t mmr_screen_cover_set(const MmrGuest* g, uint32_t colour);                 /* GAME.BIN 0x8009A9A4 */
uint32_t mmr_osd_sprite_entry(const MmrGuest* g, uint32_t a, uint32_t b);      /* GAME.BIN 0x8009AFE4 */
uint32_t mmr_sprite_rect_copy(const MmrGuest* g, uint32_t dst, uint32_t src);  /* GAME.BIN 0x800B932C */
int mmr_camera_matrix_set(const MmrGuest* g, uint32_t sp, uint32_t m, uint32_t* v0);
int mmr_floor_find(const MmrGuest* g, uint32_t sp, uint32_t point, uint32_t out, uint32_t block_out, uint32_t sub, uint32_t* v0);
int mmr_sway_apply(const MmrGuest* g, uint32_t state, uint32_t out, uint32_t* v0);
int mmr_sprite_packet_build(const MmrGuest* g, uint32_t desc, uint32_t sub, uint32_t points, uint32_t colour, uint32_t ot,
                            uint32_t* v0);
int mmr_sprite3d_begin(const MmrGuest* g, uint32_t sp, uint32_t vec, uint32_t base, uint32_t tex, uint32_t idx);
int mmr_sprite3d_point(const MmrGuest* g, uint32_t sp, uint32_t vec, uint32_t val, uint32_t* v0);
int mmr_sprite3d_triangle(const MmrGuest* g, uint32_t sp, uint32_t a, uint32_t b, uint32_t c);
int mmr_sprite3d_triangle_add(const MmrGuest* g, uint32_t sp, uint32_t a, uint32_t b, uint32_t c, uint32_t* v0);
int mmr_sprite3d_end(const MmrGuest* g, uint32_t caller_sp, uint32_t type, uint32_t t9, uint32_t* v0);

/* ---- Batch 14: small getters / setters, object and message lists, the sphere visibility test, node setters, a key blend, a path
 * curve, ghost / charge-level helpers. Same conventions as batch 13 (0 = declined, nothing written; 1 = done, *v0 set); `sp` is the
 * caller's stack pointer where the original keeps data in its own frame. The uint32_t ones cannot decline. ---- */
uint32_t mmr_camera_z_axis_get(const MmrGuest* g, uint32_t out);
int mmr_gte_set_back_color(const MmrGuest* g, uint32_t rgb);                       /* v0 untouched */
uint32_t mmr_clock_start(const MmrGuest* g, uint32_t clock);
uint32_t mmr_vec16_tween_set(const MmrGuest* g, uint32_t t, uint32_t p);
int mmr_object_find_by_kind(const MmrGuest* g, uint32_t kind, uint32_t id, uint32_t* v0);
uint32_t mmr_object_block_size_get(const MmrGuest* g, uint32_t inst, uint32_t base);
uint32_t mmr_model_parts_size(const MmrGuest* g, uint32_t p, uint32_t n);
int mmr_message_post(const MmrGuest* g, uint32_t msg, uint32_t* v0);
uint32_t mmr_message_listen(const MmrGuest* g, uint32_t channel, uint32_t id, uint32_t node);
uint32_t mmr_instance_move(const MmrGuest* g, uint32_t inst, uint32_t dx, uint32_t dy, uint32_t dz);
uint32_t mmr_model_slot_desc_build(const MmrGuest* g, uint32_t desc, uint32_t slot);
int mmr_node_part_bind(const MmrGuest* g, uint32_t node, uint32_t racer, uint32_t part, uint32_t k, uint32_t* v0);
/* EXE 0x80020FAC SphereVisible / 0x80020FC4 SphereVisibleWorld(x, y, z, radius): `sp` is the caller's sp (the originals' `addi sp, sp, -20`). */
int mmr_sphere_visible(const MmrGuest* g, uint32_t sp, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t* v0);
int mmr_sphere_visible_world(const MmrGuest* g, uint32_t sp, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t* v0);
int mmr_node_set_rotation(const MmrGuest* g, uint32_t node, uint32_t rx, uint32_t ry, uint32_t rz, uint32_t* v0);
int mmr_node_set_scale(const MmrGuest* g, uint32_t sp, uint32_t node, uint32_t x, uint32_t y, uint32_t z, uint32_t* v0);
int mmr_racer_screen_position_update(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t zptr, uint32_t* v0);
int mmr_sprite_draw_2d(const MmrGuest* g, uint32_t sp, uint32_t desc, uint32_t x, uint32_t y, uint32_t colour, uint32_t* v0);
int mmr_model_key_blend(const MmrGuest* g, uint32_t p, uint32_t t, uint32_t* v0);
int mmr_path_eval(const MmrGuest* g, uint32_t p, uint32_t out, uint32_t out2, uint32_t* v0);
/* GAME.BIN 0x800B7EB0 GhostInit(a, b, n) and 0x800B3C60 RacerChargeLevelCap(racer, alt). */
uint32_t mmr_ghost_init(const MmrGuest* g, uint32_t a, uint32_t b, uint32_t n);
int mmr_racer_charge_level_cap(const MmrGuest* g, uint32_t racer, uint32_t alt, uint32_t* v0);
/* EXE 0x8001AE7C BspSegmentCross(out, p1, a, b): the crossing point of two segments in the plane, interpolated through GPL; v0 = the fraction. */
int mmr_bsp_segment_cross(const MmrGuest* g, uint32_t out, uint32_t p1, uint32_t a, uint32_t b, uint32_t* v0);

/* ---- Batch 15: object flags, small setters / getters, the pad maps, the progress flags, the HUD panels on SpriteDraw2D, a path yaw.
 * Same conventions as batches 13 and 14 (0 = declined, nothing written; 1 = done, *v0 set; the uint32_t ones cannot decline); `sp` is
 * the caller's stack pointer where the original works in its own frame or calls a C function that does. ---- */
uint32_t mmr_object_end(const MmrGuest* g, uint32_t obj);
int mmr_object_start(const MmrGuest* g, uint32_t obj, uint32_t* v0);                /* 0 = v0 untouched (null object) */
int mmr_clut_rect_get(const MmrGuest* g, uint32_t rect, uint32_t clut, uint32_t pos, uint32_t* v0);
uint32_t mmr_colour_scale7(const MmrGuest* g, uint32_t p, uint32_t q, uint32_t s);
int mmr_prim_template_copy(const MmrGuest* g, uint32_t src, uint32_t dst, uint32_t bytes, uint32_t mode, uint32_t* v0);
int mmr_ui_colour_get(const MmrGuest* g, uint32_t i, uint32_t* v0);
uint32_t mmr_pad_maps_reset(const MmrGuest* g, uint32_t value);
uint32_t mmr_pad_map_add(const MmrGuest* g, uint32_t value, uint32_t port);
uint32_t mmr_pad_multitap_present(const MmrGuest* g, uint32_t second);
uint32_t mmr_pad_multitap_flag_set(const MmrGuest* g, uint32_t port, uint32_t on);
uint32_t mmr_pad_port_slot_byte(const MmrGuest* g, uint32_t i);
uint32_t mmr_background_set(const MmrGuest* g, uint32_t on, uint32_t r, uint32_t gr, uint32_t b);
uint32_t mmr_progress_get(const MmrGuest* g, uint32_t circuit, uint32_t profile, uint32_t player, uint32_t mode);
uint32_t mmr_progress_any_character(const MmrGuest* g, uint32_t circuit, uint32_t profile, uint32_t mode);
uint32_t mmr_marker_for_distance(const MmrGuest* g, uint32_t d);
int mmr_object_type_of_module(const MmrGuest* g, uint32_t kind, uint32_t from, uint32_t* v0);
uint32_t mmr_char_entry28_ptr(const MmrGuest* g, uint32_t out, uint32_t i);
uint32_t mmr_char_entry_table_at(const MmrGuest* g, uint32_t racer, uint32_t i);
int mmr_message_channels_init(const MmrGuest* g, uint32_t* v0);
uint32_t mmr_hit_area_end(const MmrGuest* g, uint32_t area);
uint32_t mmr_ai_hop_jump_speed(void);
int mmr_model_key_blend_at(const MmrGuest* g, uint32_t model, uint32_t t, uint32_t* v0);
int mmr_path_yaw_get(const MmrGuest* g, uint32_t sp, uint32_t state, uint32_t out, uint32_t ang, uint32_t* v0);
/* GAME.BIN 0x800A2D7C EliminationCounterReset(), 0x8009AAA8 HudSpriteShadow(x, y, desc), 0x80098E64 HudRacerPanel(racer, x, y, flag),
 * 0x80098878 HudScoreIcons(pos, sprite, iconA, iconB; rect, from, to on the stack). */
uint32_t mmr_elimination_counter_reset(const MmrGuest* g);
int mmr_hud_sprite_shadow(const MmrGuest* g, uint32_t sp, uint32_t x, uint32_t y, uint32_t desc, uint32_t* v0);
int mmr_hud_racer_panel(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t x, uint32_t y, uint32_t flag, uint32_t* v0);
int mmr_hud_score_icons(const MmrGuest* g, uint32_t csp, uint32_t pos, uint32_t sprite, uint32_t icon_a, uint32_t icon_b, uint32_t rect,
                        uint32_t from, uint32_t to, uint32_t* v0);
/* EXE 0x8001B2B4 SpriteDraw3D(desc, colour, layer, matrix): a billboard or a four-point quad (RTPS / RTPT) into the ordering table. `sp` is the
 * caller's sp. 0 = declined; 1 = *v0 set; 2 = done, v0 left as it was (no room in the primitive area). */
int mmr_sprite_draw3d(const MmrGuest* g, uint32_t sp, uint32_t desc, uint32_t colour, uint32_t layer, uint32_t matrix, uint32_t* v0);
/* EXE 0x80028790 ProjectionSetup(size, h): GteSetProjection and the cull frustum record 0x80076140; declines like its callees (stores and GTE undone). */
int mmr_projection_setup(const MmrGuest* g, uint32_t size, uint32_t h, uint32_t* v0);

/* ---- Batch 16: functions that call other functions of the earlier batches (the callee is C, the caller calls it directly). Same conventions as batches
 * 13 to 15 (0 = declined, nothing written, GTE words and completion time as they were; 1 = done, *v0 set; the uint32_t ones cannot decline); `sp` is the
 * caller's stack pointer where the original works in its own frame. ---- */
uint32_t mmr_instance_clear_spin(const MmrGuest* g, uint32_t inst);
uint32_t mmr_racer_spin_clear(const MmrGuest* g, uint32_t racer);
uint32_t mmr_instance_set_spin(const MmrGuest* g, uint32_t inst, uint32_t rx, uint32_t ry, uint32_t rz);
uint32_t mmr_racer_spin_set(const MmrGuest* g, uint32_t racer, uint32_t x, uint32_t y, uint32_t z);
uint32_t mmr_anim_track_is_hold(const MmrGuest* g, uint32_t inst);
uint32_t mmr_anim_release_hold(const MmrGuest* g, uint32_t inst);
uint32_t mmr_camera_shake(const MmrGuest* g, uint32_t duration, uint32_t ax, uint32_t ay);
uint32_t mmr_race_camera_shake(const MmrGuest* g, uint32_t n);                      /* GAME.BIN 0x800B3C20 */
int mmr_path_eval_dual(const MmrGuest* g, uint32_t p, uint32_t out, uint32_t out2, uint32_t a3, uint32_t* v0);
int mmr_path_eval_pair(const MmrGuest* g, uint32_t sp, uint32_t state, uint32_t out_a, uint32_t out_b, uint32_t* v0);
int mmr_path_seek_tag(const MmrGuest* g, uint32_t state, uint32_t tag, uint32_t* v0);
int mmr_path_seek_tag_from_start(const MmrGuest* g, uint32_t state, uint32_t tag, uint32_t* v0);
/* EXE 0x8001A3D0 / 0x8001A3FC / 0x8001A3A8 / 0x8001A428: ctc2 only, v0 untouched; 0x800298E0 BackColorSetIndexed(i) gives v0 = 3 i. */
int mmr_gte_set_light_matrix(const MmrGuest* g, uint32_t m);
int mmr_gte_set_color_matrix(const MmrGuest* g, uint32_t m);
int mmr_gte_lights_default(const MmrGuest* g);
int mmr_gte_restore_back_color(const MmrGuest* g);
int mmr_back_color_set_indexed(const MmrGuest* g, uint32_t i, uint32_t* v0);
/* EXE 0x80020798 LightMatrixMul(out, a, b), 0x80020888 LightMatrixMulKeep(a, b), 0x8002054C LightRowsSet(out, m): MVMVA with the light matrix, SQR. */
int mmr_light_matrix_mul(const MmrGuest* g, uint32_t out, uint32_t a, uint32_t b, uint32_t* v0);
int mmr_light_matrix_mul_keep(const MmrGuest* g, uint32_t a, uint32_t b, uint32_t* v0);
int mmr_light_rows_set(const MmrGuest* g, uint32_t sp, uint32_t out, uint32_t m, uint32_t* v0);
/* EXE 0x800240A0 InstanceAttachMatrix(inst, parent), 0x80026340 InstanceMatrixBuild(inst). */
int mmr_instance_attach_matrix(const MmrGuest* g, uint32_t inst, uint32_t parent, uint32_t* v0);
int mmr_instance_matrix_build(const MmrGuest* g, uint32_t sp, uint32_t inst, uint32_t* v0);
/* EXE 0x8005146C RectFill(rect, colour, ot) (0 = v0 untouched, 1 = *v0 set; never declines), 0x8002CCDC RectFrameDraw(rect, ot). */
int mmr_rect_fill(const MmrGuest* g, uint32_t rect, uint32_t colour, uint32_t ot, uint32_t* v0);
uint32_t mmr_rect_frame_draw(const MmrGuest* g, uint32_t sp, uint32_t rect, uint32_t ot);
/* GAME.BIN 0x80098A90 HudScorePanel(y, from, to), 0x80098BC4 HudScoreRow(x, y, mirror, slot; t5, t1, t4 on the stack), 0x8009AB24 HudPanelBackground(racer, x, y,
 * mirror; t0, t2 on the stack). `sp` / `csp` is the caller's. */
int mmr_hud_score_panel(const MmrGuest* g, uint32_t sp, uint32_t y0, uint32_t from, uint32_t to, uint32_t* v0);
int mmr_hud_score_row(const MmrGuest* g, uint32_t csp, uint32_t x, uint32_t y, uint32_t mirror, uint32_t slot, uint32_t t5, uint32_t t1, uint32_t t4, uint32_t* v0);
int mmr_hud_panel_background(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t x, uint32_t y, uint32_t mirror, uint32_t t0, uint32_t t2, uint32_t* v0);
/* EXE 0x8001B1B0 BspPlaneHeightAtPoint (private ABI: the registers it takes are arguments), 0x8001AFA4 BspHitsPlaneOffsets(hits, count). */
int mmr_bsp_plane_height_at_point(const MmrGuest* g, uint32_t pt, uint32_t t1, uint32_t t2, uint32_t t3, uint32_t s0, uint32_t s1, uint32_t s2, uint32_t s3,
                                  uint32_t s4, uint32_t t8, uint32_t* v0, uint32_t* v1, uint32_t* t4, uint32_t* t5);
int mmr_bsp_hits_plane_offsets(const MmrGuest* g, uint32_t sp, uint32_t hits, uint32_t count, uint32_t* v0);
/* EXE 0x800253D8 ModelPrimsPrepare(list, pageAdd, clutAdd, mode). */
int mmr_model_prims_prepare(const MmrGuest* g, uint32_t list, uint32_t page_add, uint32_t clut_add, uint32_t mode, uint32_t* v0);

/* EXE 0x80025B4C ModelLoadParts(chunk, dst, column, mode; extra on the stack): `csp` is the caller's sp (the mode word is kept at csp + 12, the extra flag read at csp + 16). */
int mmr_model_load_parts(const MmrGuest* g, uint32_t csp, uint32_t chunk, uint32_t dst, uint32_t column, uint32_t mode, uint32_t* v0);

/* ---- Batch 17 ---- */
/* GAME.BIN 0x8009AE54 HudPanelRect(racer), 0x8009AEBC HudPanelColour(racer); EXE 0x80033AD8 AiHintKill(hint). */
uint32_t mmr_hud_panel_rect(const MmrGuest* g, uint32_t racer);
uint32_t mmr_hud_panel_colour(const MmrGuest* g, uint32_t racer);
uint32_t mmr_ai_hint_kill(const MmrGuest* g, uint32_t hint);
/* GAME.BIN 0x800AB944 EffectObjectRelease(effect) (1 = v0 set, 0 = v0 left alone), 0x800A0568 PointWinBannerStart(player) (0 = declined). */
int mmr_effect_object_release(const MmrGuest* g, uint32_t effect, uint32_t* v0);
int mmr_point_win_banner_start(const MmrGuest* g, uint32_t player, uint32_t* v0);
/* EXE 0x80024E8C ModelDataParse(data, out), 0x800341D0 CharacterModelBuild(index, column, dst; `csp` is the caller's sp). */
uint32_t mmr_model_data_parse(const MmrGuest* g, uint32_t data, uint32_t out);
int mmr_character_model_build(const MmrGuest* g, uint32_t csp, uint32_t index, uint32_t column, uint32_t dst, uint32_t* v0);
/* EXE 0x8003AF54 BackdropSpriteSeek(index), 0x8003B0E8 BackdropKindTurnA(index), 0x8003B2AC BackdropKindTurnB(index). */
uint32_t mmr_backdrop_sprite_seek(const MmrGuest* g, uint32_t index);
int mmr_backdrop_kind_turn_a(const MmrGuest* g, uint32_t index, uint32_t* v0);
int mmr_backdrop_kind_turn_b(const MmrGuest* g, uint32_t index, uint32_t* v0);
/* EXE 0x80027FB4 BlockGroupsPark(), 0x8002740C TrackLoadBlocks(first, count). */
int mmr_block_groups_park(const MmrGuest* g, uint32_t* v0);
int mmr_track_load_blocks(const MmrGuest* g, uint32_t first, uint32_t count, uint32_t* v0);
/* EXE 0x8001B6A0 PolysTransform() (*v0 in: the caller's v0, out: the original's), 0x80028C48 CircuitFlush(; `sp` is the caller's). */
int mmr_polys_transform(const MmrGuest* g, uint32_t* v0);
int mmr_circuit_flush(const MmrGuest* g, uint32_t sp, uint32_t* v0);

/* ---- Batch 18 18a ---- */
/* EXE 0x8001A11C MatrixMul2(a, b), 0x8001A248 MatrixMul3(out, a, b), 0x8001A9E8 MatrixScaleUniform(out, m, s): 0 = declined (PGXP on). */
int mmr_matrix_mul2(const MmrGuest* g, uint32_t a, uint32_t b, uint32_t* v0);
int mmr_matrix_mul3(const MmrGuest* g, uint32_t out, uint32_t a, uint32_t b, uint32_t* v0);
int mmr_matrix_scale_uniform(const MmrGuest* g, uint32_t out, uint32_t m, uint32_t s, uint32_t* v0);
/* EXE 0x8001A0A8 FixSqrt(x), 0x80019E00 ArcCos(c) (0 = declined), 0x8001A508 VecDivXY(out, v, d) (0 = declined: d = 0). */
uint32_t mmr_fix_sqrt(const MmrGuest* g, uint32_t x);
int mmr_arc_cos(const MmrGuest* g, uint32_t c, uint32_t* out);
int mmr_vec_div_xy(const MmrGuest* g, uint32_t out, uint32_t v, uint32_t d, uint32_t* v0);
/* EXE 0x8001A924 GteSetRotation(?, ?, m), 0x8001A950 GteSetTranslation(x, y, z): v0 untouched, 0 = declined (PGXP on). */
int mmr_gte_set_rotation(const MmrGuest* g, uint32_t m);
int mmr_gte_set_translation(const MmrGuest* g, uint32_t x, uint32_t y, uint32_t z);

/* ---- Batch 18 18b ---- */
/* GAME.BIN racer state exits (ctx, slot): 0x800B7610 State10Exit, 0x800B2444 State12Exit, 0x800B2524 State14Exit, 0x800A0E1C / 0x800A0E88 /
 * 0x800A0EF4 State50Exit / State51Exit / State52Exit. They cannot decline; the result is the original's v0. */
uint32_t mmr_state10_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state12_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state14_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state50_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state51_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state52_exit(const MmrGuest* g, uint32_t slot);

/* ---- Batch 18 18c ---- */
/* EXE 0x800234D4 CameraSetAspect(wide, aussie): 0 = declined (a zero FixDiv divisor, or where ProjectionSetup declines); the others cannot decline. */
int mmr_camera_set_aspect(const MmrGuest* g, uint32_t wide, uint32_t aussie, uint32_t* v0);
/* EXE 0x80023598 CameraScreenCentreSet(x, y), 0x80023220 CameraPresetMoveTarget(preset, blend, delta): the result is the original's v0. */
uint32_t mmr_camera_screen_centre_set(const MmrGuest* g, uint32_t x, uint32_t y);
uint32_t mmr_camera_preset_move_target(const MmrGuest* g, uint32_t preset, uint32_t blend, uint32_t delta);
/* GAME.BIN 0x80096668 RaceFramingBounds(min, max, flag), 0x80096858 RaceFramingScreenBounds(min, max, flag): v0 = the number of racers used. */
uint32_t mmr_race_framing_bounds(const MmrGuest* g, uint32_t pmin, uint32_t pmax, uint32_t flag);
uint32_t mmr_race_framing_screen_bounds(const MmrGuest* g, uint32_t pmin, uint32_t pmax, uint32_t flag);

/* ---- Batch 19 19a ---- */
/* EXE 0x8002DB1C PadsScan(), 0x8002D7F8 PadStickDecode(pad, raw), 0x8002DA00 PadAnalogToActions(slot, map), 0x8003AC74 PadMapsForRace(),
 * 0x8002E75C PadPlayerOfPort(port): none can decline; the result is the original's v0. */
uint32_t mmr_pads_scan(const MmrGuest* g);
uint32_t mmr_pad_stick_decode(const MmrGuest* g, uint32_t pad, uint32_t raw);
uint32_t mmr_pad_analog_to_actions(const MmrGuest* g, uint32_t slot, uint32_t map);
uint32_t mmr_pad_maps_for_race(const MmrGuest* g);
uint32_t mmr_pad_player_of_port(const MmrGuest* g, uint32_t port);

/* ---- Batch 19 19b: effect drawing. `sp` is the caller's sp; 0 = declined (stores undone, GTE words as they were), 1 = *v0 set. ---- */
/* EXE 0x8003D4BC ParticleClusterDraw(p), 0x800382F4 RacerRingSpritesDraw(racer); GAME.BIN 0x800A5BB4 DustEffectDraw(racer, obj). */
int mmr_particle_cluster_draw(const MmrGuest* g, uint32_t sp, uint32_t p, uint32_t* v0);
int mmr_racer_ring_sprites_draw(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t* v0);
int mmr_dust_effect_draw(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t obj, uint32_t* v0);
/* EXE 0x8003313C HitAreaUpdate(obj, run): cannot decline; returns v0. */
uint32_t mmr_hit_area_update(const MmrGuest* g, uint32_t obj, uint32_t run);

/* ---- Batch 19 19c: the emitter kind presets. EXE 0x80031F6C EmitterKind0Preset, 0x80031FC4 1, 0x8003201C 2, 0x800320B0 3, 0x80032068 4,
 * 0x800321F0 7, 0x800322E8 9, 0x8003268C 10, 0x800326D0 11, 0x8003276C 12 (rec = a0). One function for the ten: 1 = done with *v0, *v1 (and *a1, left
 * alone for kinds 10 and 12) as the original leaves them, 0 = no such kind here. None can decline. ---- */
int mmr_emitter_preset(const MmrGuest* g, uint32_t kind, uint32_t rec, uint32_t* v0, uint32_t* v1, uint32_t* a1);

/* ---- Batch 20 20a: the remaining emitter kind presets. EXE 0x80032100 EmitterKind15Preset, 0x80032174 16, 0x8003237C 18, 0x800323CC 19, 0x80032468 20,
 * 0x80032508 22, 0x80032628 24, 0x800327AC 26 (one function, rec = a0): 0 = no such kind here, else 1 | 2 (*a1 written) | 4 (*a2 written) with *v0 and *v1 as the
 * original leaves them. EXE 0x80032244 EmitterKind8Preset: returns the path taken (1 or 2), *v0 *v1 *a1 as the original leaves them. None can decline. ---- */
int mmr_emitter_preset_b(const MmrGuest* g, uint32_t kind, uint32_t rec, uint32_t* v0, uint32_t* v1, uint32_t* a1, uint32_t* a2);
int mmr_emitter_kind8_preset(const MmrGuest* g, uint32_t rec, uint32_t* v0, uint32_t* v1, uint32_t* a1);

/* ---- Batch 20 20b: race and physics. EXE 0x80024F80 AnimInit(inst) (*v0 *v1 *a0 as the original leaves them; a1 = inst), 0x8002E990 AiLevelFromCircuit() (*v0 *v1 *a0 *a1),
 * 0x80029504 RacingNodeAt(out, point) (`sp` is the caller's; 0 = declined where FloorFind is), 0x8001ADE0 BspNodeEdge(a, b, base, node) (0 = declined: an `add`
 * of the original would overflow), GAME.BIN 0x80093688 RacerAiSpeedZone(racer) (0 = declined: a jump table target of the original; else 1 = v0 set, 3 = v0 and v1 set). ---- */
void mmr_anim_init(const MmrGuest* g, uint32_t inst, uint32_t* v0, uint32_t* v1, uint32_t* a0);
void mmr_ai_level_from_circuit(const MmrGuest* g, uint32_t* v0, uint32_t* v1, uint32_t* a0, uint32_t* a1);
int mmr_racing_node_at(const MmrGuest* g, uint32_t sp, uint32_t out, uint32_t point, uint32_t* v0);
int mmr_bsp_node_edge(const MmrGuest* g, uint32_t a, uint32_t b, uint32_t base, uint32_t node);
int mmr_racer_ai_speed_zone(const MmrGuest* g, uint32_t racer, uint32_t* v0, uint32_t* v1);

/* ---- Batch 20 20c: power-up effect handlers (GAME.BIN, called through the effect tables). `sp` is the caller's sp. 0 = declined (nothing written), 1 = *v0 set,
 * 2 = done with v0 left as the caller had it. 0x800B00A8 PowerUp0EffectStart(racer, effect), 0x800B020C PowerUp0EffectEnd(_, effect), 0x800AFB1C
 * ShrinkEffectStart(racer, effect), 0x800ACE2C FlattenEffectUpdate(racer, effect) (declines on PGXP in state 17), 0x800AD294 BlastVictimTintStart(_, effect)
 * (declines where RacerSetShading does), 0x800B01B8 EffectGrow300(effect). ---- */
int mmr_powerup0_effect_start(const MmrGuest* g, uint32_t racer, uint32_t effect, uint32_t* v0);
int mmr_powerup0_effect_end(const MmrGuest* g, uint32_t effect, uint32_t* v0);
int mmr_shrink_effect_start(const MmrGuest* g, uint32_t racer, uint32_t effect, uint32_t* v0);
int mmr_flatten_effect_update(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t effect, uint32_t* v0);
int mmr_blast_victim_tint_start(const MmrGuest* g, uint32_t sp, uint32_t effect, uint32_t* v0);
int mmr_effect_grow300(const MmrGuest* g, uint32_t effect, uint32_t* v0);

/* ---- Batch 21 21a: circuit object handlers (GAME.BIN, called by jalr from ObjectsDraw / ObjectsCallDraw with the object in a0). `sp` is the caller's sp.
 * int: 0 = declined (every store undone, GTE words as they were), 1 = *v0 set; uint32_t: cannot decline, returns v0. 0x800BC58C ObjKind4Tick(obj) (declines
 * where SwayApply does), 0x800BCA04 ObjKind54Tick(obj), 0x800BBD08 ObjKind62Tick(obj) (declines where ObjectFindByKind does), 0x800BD4BC ObjKind65Tick(obj),
 * 0x800BC098 ObjKind61Draw(obj) and 0x800BD528 ObjKind66Draw(obj) (decline where SphereVisible / SpriteDraw3D do). ---- */
int mmr_obj_kind4_tick(const MmrGuest* g, uint32_t obj, uint32_t* v0);
uint32_t mmr_obj_kind54_tick(const MmrGuest* g, uint32_t sp, uint32_t obj);
int mmr_obj_kind62_tick(const MmrGuest* g, uint32_t obj, uint32_t* v0);
uint32_t mmr_obj_kind65_tick(const MmrGuest* g, uint32_t obj);
int mmr_obj_kind61_draw(const MmrGuest* g, uint32_t sp, uint32_t obj, uint32_t* v0);
int mmr_obj_kind66_draw(const MmrGuest* g, uint32_t sp, uint32_t obj, uint32_t* v0);

/* ---- Batch 21 21b: effect handlers of GAME.BIN (called through the effect tables with the owner racer in a0 and the effect record in a1). `sp` is the caller's
 * sp. 0 = declined (every store undone), 1 = *v0 set. 0x800ABB94 AttackIndicatorAStart(_, effect) (declines on a zero byte +279: the original breaks),
 * 0x800ABC98 AttackIndicatorAUpdate(racer, effect), 0x800ABD74 AttackIndicatorBStart(_, effect), 0x800ABE00 AttackIndicatorBUpdate(racer, effect),
 * 0x800ACF04 StunAreaStart(_, effect), 0x800AD47C SplashEffectStart(_, effect). Only the first can decline. ---- */
int mmr_attack_indicator_a_start(const MmrGuest* g, uint32_t sp, uint32_t effect, uint32_t* v0);
int mmr_attack_indicator_a_update(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t effect, uint32_t* v0);
int mmr_attack_indicator_b_start(const MmrGuest* g, uint32_t sp, uint32_t effect, uint32_t* v0);
int mmr_attack_indicator_b_update(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t effect, uint32_t* v0);
int mmr_stun_area_start(const MmrGuest* g, uint32_t sp, uint32_t effect, uint32_t* v0);
int mmr_splash_effect_start(const MmrGuest* g, uint32_t sp, uint32_t effect, uint32_t* v0);

/* ---- Batch 21 21c: effect handlers of GAME.BIN (called through the effect tables with the owner racer in a0 and the effect record in a1). `sp` is the caller's
 * sp. 0 = declined (every store undone, GTE words as they were), 1 = *v0 set. 0x800AC4B4 FallEffect10Update(racer, effect), 0x800AC608 FallEffect10Draw(_, effect)
 * (declines where SpriteDraw3D does), 0x800A8764 FallEffect13Update(racer, effect) (declines where NodeSetScale / NodeSetRotation do), 0x800AC940 FallBurnEffectStart(racer,
 * effect) (declines where RacerSetShading does), 0x800AC2B0 ReentryAuraEffectStart(_, effect), 0x800AC36C ReentryAuraEffectUpdate(racer, effect). ---- */
int mmr_fall_effect10_update(const MmrGuest* g, uint32_t racer, uint32_t effect, uint32_t* v0);
int mmr_fall_effect10_draw(const MmrGuest* g, uint32_t sp, uint32_t effect, uint32_t* v0);
int mmr_fall_effect13_update(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t effect, uint32_t* v0);
int mmr_fall_burn_effect_start(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t effect, uint32_t* v0);
int mmr_reentry_aura_effect_start(const MmrGuest* g, uint32_t sp, uint32_t effect, uint32_t* v0);
int mmr_reentry_aura_effect_update(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t effect, uint32_t* v0);

/* ---- Batch 22 22a: the racer state exit handlers of GAME.BIN (reached through the racer state table, called with (ctx, slot); the racer is table[slot]). None
 * can decline. 0x800B3390 State15Exit, 0x800B2BD8 State16Exit (ctx: StatePending), 0x800B33E8 State17Exit, 0x800B25E4 State21Exit, 0x800B26E4 State25Exit,
 * 0x800B2768 State26Exit, 0x800B2A80 State27Exit (ctx: StatePending), 0x800B29EC State28Exit. ---- */
uint32_t mmr_state15_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state16_exit(const MmrGuest* g, uint32_t ctx, uint32_t slot);
uint32_t mmr_state17_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state21_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state25_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state26_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state27_exit(const MmrGuest* g, uint32_t ctx, uint32_t slot);
uint32_t mmr_state28_exit(const MmrGuest* g, uint32_t slot);

/* ---- Batch 22 22b: the racer state exit handlers of GAME.BIN (reached through the racer state table, called with (ctx, slot); the racer is table[slot]). None
 * can decline. 0x800B2918 State29Exit, 0x800B2800 State30Exit, 0x800B2D10 State31Exit, 0x800B288C State32Exit, 0x800B2CCC State35Exit,
 * 0x800B2D9C State36Exit (ctx: StatePending), 0x800B2EA4 State37Exit, 0x800B2F30 State38Exit. ---- */
uint32_t mmr_state29_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state30_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state31_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state32_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state35_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state36_exit(const MmrGuest* g, uint32_t ctx, uint32_t slot);
uint32_t mmr_state37_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state38_exit(const MmrGuest* g, uint32_t slot);

/* ---- Batch 22 22c: EXE engine functions. 0x8002D1D8 PadButtonsToActions(player, map, buttons): 0 = declined (map not word aligned, nothing written), 1 = *v0 set,
 * 2 = nothing to do (map 0), v0 left. 0x800241E4 FrameDeltaTicks() and 0x80047294 VSyncPadScan() return v0 and cannot decline. 0x8001FF80 SetOtWindow(start, size)
 * leaves v0 alone: 0 = declined (an `add` / `addi` of the original overflows, nothing written), 1 = done. 0x80028044 CircuitCellsAll(block): 0 = declined (block or list pointer not word aligned, nothing written), 1 = *v0 set. ---- */
int mmr_pad_buttons_to_actions(const MmrGuest* g, uint32_t player, uint32_t map, uint32_t buttons, uint32_t* v0);
uint32_t mmr_frame_delta_ticks(const MmrGuest* g);
uint32_t mmr_vsync_pad_scan(const MmrGuest* g);
int mmr_set_ot_window(const MmrGuest* g, uint32_t start, uint32_t size);
int mmr_circuit_cells_all(const MmrGuest* g, uint32_t block, uint32_t* v0);

/* ---- Batch 23 23a: the racer state exit handlers of GAME.BIN, reached through the racer state table (ctx, slot); none can decline. 0x800B0F58 State23Exit,
 * 0x800B2FC0 State39Exit (= State27Exit), 0x800B30C0 State41Exit, 0x800B3184 State43Exit and 0x800B3558 State46Exit, 0x800B3220 State44Exit (= State30Exit),
 * 0x800B35F4 State47Exit and 0x800B347C State49Exit (= State35Exit). v0 is the return value. ---- */
uint32_t mmr_state23_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state39_exit(const MmrGuest* g, uint32_t ctx, uint32_t slot);
uint32_t mmr_state41_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state43_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state44_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state46_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state47_exit(const MmrGuest* g, uint32_t slot);
uint32_t mmr_state49_exit(const MmrGuest* g, uint32_t slot);

/* ---- Batch 23 23b: racer and race state handlers of GAME.BIN (reached through tables). `sp` is the caller's. The int ones return 0 on a decline (nothing written, GTE as it was),
 * else 1 with *v0 set; the uint32_t ones cannot decline. ---- */
uint32_t mmr_state14_enter(const MmrGuest* g, uint32_t ctx, uint32_t slot);          /* 0x800B139C */
uint32_t mmr_state15_enter(const MmrGuest* g, uint32_t ctx, uint32_t slot);          /* 0x800B21E8 */
int mmr_state33_enter(const MmrGuest* g, uint32_t ctx, uint32_t slot, uint32_t* v0); /* 0x800B1A14 */
int mmr_state2_enter(const MmrGuest* g, uint32_t ctx, uint32_t* v0);                 /* 0x8009B3C4 */
uint32_t mmr_state1_update(const MmrGuest* g, uint32_t sp, uint32_t ctx);            /* 0x8009C26C */
int mmr_race_obj_type2_draw(const MmrGuest* g, uint32_t sp, uint32_t obj, uint32_t* v0); /* 0x800BB0A4 */

/* ---- Batch 23 23c: emitter presets and hook, particle type handlers (EXE). EmitterKind17Preset is the kind 17 row of mmr_emitter_preset. `sp` is the caller's.
 * None can decline; the registers the originals leave (they are reached through function pointers) are returned through pointers. ---- */
void mmr_emitter_kind21_preset(const MmrGuest* g, uint32_t rec, uint32_t* v0, uint32_t* v1, uint32_t* a1);                      /* 0x800324BC */
void mmr_emitter_kind25_preset(const MmrGuest* g, uint32_t rec, uint32_t* v0, uint32_t* v1, uint32_t* a1, uint32_t* a2);       /* 0x80032728 */
int mmr_emitter_kind6_hook(const MmrGuest* g, uint32_t rec, uint32_t* v0, uint32_t* v1, uint32_t* a0, uint32_t* a1);            /* 0x800325B8 */
uint32_t mmr_particle_type9_start(const MmrGuest* g, uint32_t sp, uint32_t p);                                                   /* 0x80040C28 */
uint32_t mmr_particle_type21_start(const MmrGuest* g, uint32_t sp, uint32_t p);                                                  /* 0x800410A4 */
uint32_t mmr_particle_type28_update(const MmrGuest* g, uint32_t sp, uint32_t p);                                                 /* 0x80040E18 */

/* ---- Batch 24 24a: the Set / Clear chunk handlers of five circuit tables (EXE; Set by jalr through the chunk table, Clear by jal from the circuit unload). None can
 * decline. Set returns v0 = the end of the table and the other register the original clobbers through the pointer; Clear returns v0. ---- */
uint32_t mmr_floor_dir_patterns_set(const MmrGuest* g, uint32_t records, uint32_t count, uint32_t* v1);       /* 0x80029224 */
uint32_t mmr_floor_dir_patterns_clear(const MmrGuest* g);                                                      /* 0x80029244 */
uint32_t mmr_camera_zones_set(const MmrGuest* g, uint32_t records, uint32_t count, uint32_t* a1);              /* 0x800293F8 */
uint32_t mmr_camera_zones_clear(const MmrGuest* g);                                                            /* 0x80029414 */
uint32_t mmr_floor_trigger_patterns_set(const MmrGuest* g, uint32_t records, uint32_t count, uint32_t* a1);    /* 0x80029300 */
uint32_t mmr_floor_trigger_patterns_clear(const MmrGuest* g);                                                  /* 0x8002931C */
uint32_t mmr_floor_material_patterns_set(const MmrGuest* g, uint32_t records, uint32_t count, uint32_t* a1);   /* 0x8002937C */
uint32_t mmr_floor_material_patterns_clear(const MmrGuest* g);                                                 /* 0x80029398 */
uint32_t mmr_materials_set(const MmrGuest* g, uint32_t records, uint32_t count, uint32_t* a1);                 /* 0x8002A648 */
uint32_t mmr_materials_clear(const MmrGuest* g);                                                               /* 0x8002A664 */

/* ---- Batch 24 24b: the Set / Clear chunk handlers of the markers, the racing line and the pickups, and the race tuning record (EXE; Set by jalr through the chunk table, Clear and
 * RaceTuningDefault by jal from the circuit unload). Only RaceTuningLoad declines (a word count other than 44 reaches a `break`). Set returns v0 = the end of the table and the other registers the original clobbers through the pointer;
 * Clear returns v0. ---- */
uint32_t mmr_markers_set(const MmrGuest* g, uint32_t markers, uint32_t count, uint32_t* v1);                   /* 0x8002A474 */
uint32_t mmr_markers_clear(const MmrGuest* g);                                                                 /* 0x8002A49C */
int mmr_racing_line_set(const MmrGuest* g, uint32_t points, uint32_t count, uint32_t* v0, uint32_t* v1);         /* 0x80029474, declines count > 0 with unaligned points */
uint32_t mmr_racing_line_clear(const MmrGuest* g);                                                             /* 0x800294A8 */
uint32_t mmr_pickups_set(const MmrGuest* g, uint32_t records, uint32_t count, uint32_t* a1, uint32_t* v1);     /* 0x8002A050 */
uint32_t mmr_pickups_clear(const MmrGuest* g);                                                                 /* 0x8002A0E4 */
uint32_t mmr_circuit_pointers_clear(const MmrGuest* g);                                                        /* 0x80027D50 */
uint32_t mmr_race_tuning_default(const MmrGuest* g, uint32_t* v1);                                             /* 0x800299F8 */
int mmr_race_tuning_load(const MmrGuest* g, uint32_t record, uint32_t words, uint32_t* v0);                    /* 0x80029910, declines words != 44 or unaligned record */

/* ---- Batch 24 24c: seven chunk handlers of the circuit and vehicle loaders (EXE; reached by jalr from the one loader 0x8003C570; ChunkBlobTablesClear by jal from CircuitUnload).
 * All but the Clear decline (return 0, nothing written) on the `break` or the address error the original would reach. Set returns v0 = the end of the chunk. ---- */
uint32_t mmr_chunk_blob_tables_clear(const MmrGuest* g, uint32_t* v1);                                                   /* 0x80028380 */
int mmr_chunk_blobs_register(const MmrGuest* g, uint32_t payload, uint32_t count, uint32_t chunk, uint32_t* v0);         /* 0x800282C0, declines count >= 8 or a misaligned size word */
int mmr_chunk_paths_register(const MmrGuest* g, uint32_t payload, uint32_t count, uint32_t chunk, uint32_t* v0);         /* 0x80028320, declines count >= 4 or a misaligned size word */
int mmr_tt_chunk_handler(const MmrGuest* g, uint32_t payload, uint32_t kind, uint32_t chunk, uint32_t* v0);              /* 0x800291E8, declines kind != 1 */
int mmr_chunk_set_ptr_800682a4(const MmrGuest* g, uint32_t payload, uint32_t chunk, uint32_t* v0);                       /* 0x80039A94, declines an unaligned chunk */
int mmr_chunk_set_char_record_ptr(const MmrGuest* g, uint32_t payload, uint32_t chunk, uint32_t* v0);                    /* 0x80039A54, declines an unaligned chunk */
int mmr_object_modules_count(const MmrGuest* g, uint32_t records, uint32_t count, uint32_t chunk, uint32_t* v0);         /* 0x8002A8A8, declines a type outside 1..68, 6+ modules, misaligned */

/* ---- Batch 25 25a: seven small menu builder setters (EXE; called by jal from the menu builders). Each returns every register the original writes; they DECLINE (return 0, nothing
 * written) where the original takes an address error: a screen that is not 4-aligned, a stack pointer that makes sp + 16 unaligned. ---- */
int mmr_menu_set_style(const MmrGuest* g, uint32_t screen, uint32_t style);                                                                  /* 0x8006248C */
int mmr_menu_set_parent(const MmrGuest* g, uint32_t screen, uint32_t parent);                                                                /* 0x800625F0 */
int mmr_menu_set_vertical(const MmrGuest* g, uint32_t screen, uint32_t flag, uint32_t* v0, uint32_t* v1, uint32_t* a1);                      /* 0x800624F4 */
int mmr_menu_set_wrap(const MmrGuest* g, uint32_t screen, uint32_t flag, uint32_t* v0, uint32_t* v1, uint32_t* a1);                          /* 0x800624D0 */
int mmr_menu_set_screen_callbacks(const MmrGuest* g, uint32_t screen, uint32_t c34, uint32_t c38, uint32_t c3c, uint32_t sp, uint32_t* v0, uint32_t* v1);   /* 0x800628C8 */
int mmr_menu_set_input_masks(const MmrGuest* g, uint32_t up, uint32_t down, uint32_t left, uint32_t right, uint32_t sp, uint32_t* v0, uint32_t* v1, uint32_t* t0);   /* 0x80062AE4 */
int mmr_menu_set_item_link(const MmrGuest* g, uint32_t screen, uint32_t id, uint32_t target, uint32_t* v0, uint32_t* v1, uint32_t* a0, uint32_t* a1, uint32_t* a3, uint32_t* t0);   /* 0x800625F8 */

/* ---- Batch 25 25b: five menu item builders (EXE; called by jal from the menu builders). They return only 1 or 0: no register the originals write is read after any of the 137 call
 * sites. They DECLINE (return 0, nothing written) where the original takes an address error: a screen that is not 4-aligned, sp + 16 unaligned for MenuAddChoice. ---- */
int mmr_menu_add_back(const MmrGuest* g, uint32_t screen, uint32_t ptr, uint32_t text_id);                                                   /* 0x800612C0 */
int mmr_menu_add_link(const MmrGuest* g, uint32_t screen, uint32_t ptr, uint32_t text_id, uint32_t target);                                  /* 0x80061410 */
int mmr_menu_add_button(const MmrGuest* g, uint32_t screen, uint32_t ptr, uint32_t text_id);                                                 /* 0x80060F10 */
int mmr_menu_add_toggle(const MmrGuest* g, uint32_t screen, uint32_t ptr, uint32_t text_id, uint32_t value);                                 /* 0x800610EC */
int mmr_menu_add_choice(const MmrGuest* g, uint32_t screen, uint32_t ptr, uint32_t text_id, uint32_t count, uint32_t sp);                    /* 0x80060B40 */

/* ---- Batch 25 25c: four small mixed EXE helpers (called by jal). Each returns every register the original writes. PadMapsForMenu, NodeLightMaskGet, RacersDestroy and MusicVolumeSet of the group
 * are dropped: they call guest functions. mmr_gte_set_screen_offset declines while PGXP is on (nothing written); mmr_rect8_to_vram DECLINES out = 0 (the original `break`s) and an odd out. ---- */
int mmr_pad_multitap_flag_get(const MmrGuest* g, uint32_t port, uint32_t* v0, uint32_t* v1, uint32_t* a0);                                  /* 0x8002E8D4 */
int mmr_pad_port_in_use(const MmrGuest* g, uint32_t port, uint32_t* v0, uint32_t* a0);                                                       /* 0x8002E948 */
int mmr_gte_set_screen_offset(const MmrGuest* g, uint32_t x, uint32_t y, uint32_t* at, uint32_t* a0, uint32_t* a1);                          /* 0x8001AC04 */
int mmr_rect8_to_vram(const MmrGuest* g, uint32_t out, uint32_t page, uint32_t u, uint32_t v, uint32_t sp,
                      uint32_t* v0, uint32_t* v1, uint32_t* a0, uint32_t* a1, uint32_t* t0, uint32_t* t1, uint32_t* t2);                     /* 0x80048A54 */

/* ---- Batch 26 26a: six GAME.BIN item effect callbacks (reached by jalr through the effect model set tables; no jal, no j). Each returns every register the original writes (v0, v1 for two of
 * them) through its pointers and leaves the others alone (a null racer writes nothing, FloatEffectStart then sets v0 = 8); they DECLINE (return 0, nothing written) where the original takes an
 * address error: a racer that is not 4-aligned, a pointer whose +84 / +56 access is unaligned. ---- */
int mmr_racer_set_confused(const MmrGuest* g, uint32_t racer, uint32_t* v0);                                                                  /* 0x800AFD98, 0x800AFDB8 */
int mmr_size_effect_end(const MmrGuest* g, uint32_t racer, uint32_t effect, uint32_t* v0);                                                    /* 0x800AFD60 */
int mmr_confused_effect_end(const MmrGuest* g, uint32_t racer, uint32_t effect, uint32_t* v0, uint32_t* v1);                                  /* 0x800AFF10 */
int mmr_float_effect_start(const MmrGuest* g, uint32_t racer, uint32_t* v0, uint32_t* v1);                                                    /* 0x800AFFBC */
int mmr_racer_effect_unlink2(const MmrGuest* g, uint32_t racer, uint32_t effect, uint32_t* v0);                                               /* 0x800ABEC0 */

/* ---- Batch 26 26a, second part: five effect callbacks that call other core functions (v0 only; sp = the caller's stack pointer for the stores and the frame bytes of the original). They DECLINE
 * (return 0, nothing written) on an unaligned effect / racer / sp / object, where the original takes an address error. ---- */
int mmr_effect_fade_out250(const MmrGuest* g, uint32_t effect, uint32_t sp, uint32_t* v0);                                                    /* 0x800AFEBC */
int mmr_effect_fade_out500(const MmrGuest* g, uint32_t effect, uint32_t sp, uint32_t* v0);                                                    /* 0x800AFFE4 */
int mmr_effect_grow327(const MmrGuest* g, uint32_t effect, uint32_t sp, uint32_t* v0);                                                        /* 0x800B040C */
int mmr_blast_wave_effect_end(const MmrGuest* g, uint32_t effect, uint32_t sp, uint32_t* v0);                                                 /* 0x800AD270 */
int mmr_state34_fx_end(const MmrGuest* g, uint32_t racer, uint32_t effect, uint32_t sp, uint32_t* v0);                                        /* 0x800ABB0C */

/* ---- Batch 26 26b: GAME.BIN object, HUD and state callbacks (v0 only; `sp` = the caller's stack pointer). 0 = declined (every store undone, GTE words as they were: an unaligned sp / object, a
 * decline of SpriteDraw3D / SpriteDraw2D), 1 = done, *v0 set (mmr_obj_kind65_draw writes nothing). ---- */
int mmr_hud_clock_icon(const MmrGuest* g, uint32_t sp, uint32_t y, uint32_t* v0);                                                             /* 0x8009AD0C */
int mmr_obj_kind17_reset(const MmrGuest* g, uint32_t sp, uint32_t obj, uint32_t* v0);                                                         /* 0x800BA7CC */
int mmr_obj_kind53_draw(const MmrGuest* g, uint32_t sp, uint32_t obj, uint32_t* v0);                                                          /* 0x800BC930 */
int mmr_obj_kind64_draw(const MmrGuest* g, uint32_t sp, uint32_t obj, uint32_t* v0);                                                          /* 0x800BD3F4 */
int mmr_obj_kind65_draw(const MmrGuest* g);                                                                                                   /* 0x800BD51C */
int mmr_state0_update(const MmrGuest* g, uint32_t sp, uint32_t* v0);                                                                          /* 0x800A4550 */

/* ---- Batch 26 26c: EXE loading and race-setup helpers. Each fills the registers the original writes through its pointers (RaceCharacterMaskBuild: r = v0 v1 a0 a1 a2 a3 t0 t1 t2, on entry
 * the caller's values, the C overwrites those the original writes). 0 = declined (nothing written: an unaligned sp, a CircuitFileName row above 40, a CdModeSet table entry the C does not model). ---- */
int mmr_cd_mode_set(const MmrGuest* g, uint32_t n, uint32_t* v0, uint32_t* v1);                                                               /* 0x8002C3BC */
void mmr_file_load_state_init(const MmrGuest* g, uint32_t dest, uint32_t* v0, uint32_t* v1);                                                  /* 0x8002FF0C */
int mmr_circuit_file_name(const MmrGuest* g, uint32_t index, uint32_t variant, uint32_t* v0);                                                 /* 0x8002FDD0 */
void mmr_cd_task_field12_set(const MmrGuest* g, uint32_t v, uint32_t* v0);                                                                    /* 0x8002C13C */
void mmr_descriptor_flag_clear(const MmrGuest* g, uint32_t desc);                                                                             /* 0x8002E970 */
uint32_t mmr_sector_hook_stub(void);                                                                                                          /* 0x8002E978 */
void mmr_race_character_mask_build(const MmrGuest* g, uint32_t r[9]);                                                                         /* 0x8002F0A8 */
int mmr_record_times_from_profiles(const MmrGuest* g, uint32_t sp, uint32_t* v0);                                                             /* 0x8002EBD0 */

/* ---- Batch 27 27a: EXE node callbacks, sheet list helpers, object records chunk, two effect helpers (v0 / v1 only where the callers read them; `sp` = the caller's stack pointer). 0 = declined (nothing
 * written: an unaligned sp / node / record, a null effect object, a SheetsSet count above its limit or an unaligned link, a decline of ClockNow / MessageChannelsInit), 1 = done. ---- */
uint32_t mmr_node_set_shade_callback(const MmrGuest* g, uint32_t node);                                                                       /* 0x80027190 */
uint32_t mmr_node_set_bias_callback(const MmrGuest* g, uint32_t node);                                                                        /* 0x800271A8 */
int mmr_node_set_mesh_flags_callback(const MmrGuest* g, uint32_t node, uint32_t* v0);                                                         /* 0x800271C0 */
uint32_t mmr_sheets_reset(const MmrGuest* g);                                                                                                 /* 0x80024630 */
int mmr_sheets_set(const MmrGuest* g, uint32_t list, uint32_t count, uint32_t* v0);                                                           /* 0x800245F4 */
int mmr_object_records_set(const MmrGuest* g, uint32_t records, uint32_t count, uint32_t chunk, uint32_t sp, uint32_t* v0);                  /* 0x80023FA0 */
int mmr_effect_object_end(const MmrGuest* g, uint32_t obj, uint32_t sp, uint32_t* v0, uint32_t* v1);                                          /* 0x80031290 */
int mmr_effect_walk_match(const MmrGuest* g, uint32_t node, uint32_t sp);                                                                     /* 0x80031330 */

/* ---- Batch 27 27b: EXE particle updates and two emitter presets, two GAME.BIN effect starts (`sp` = the caller's stack pointer; v0 / v1 only, the callers read nothing). 0 = declined (nothing written: an odd
 * particle, an unaligned particle / record / effect / sp, an effect record touching the frame), 1 = done. ---- */
int mmr_particle_type25_update(const MmrGuest* g, uint32_t p, uint32_t* v0);                                                                  /* 0x80040B50 */
int mmr_particle_type9_update(const MmrGuest* g, uint32_t p, uint32_t* v0);                                                                   /* 0x80040CBC */
int mmr_particle_fade_end_update(const MmrGuest* g, uint32_t p, uint32_t* v0);                                                                /* 0x800406E8 */
int mmr_particle_type20_update(const MmrGuest* g, uint32_t p, uint32_t* v0, uint32_t* v1);                                                    /* 0x80040F90 */
int mmr_emitter_kind23_preset(const MmrGuest* g, uint32_t rec, uint32_t* v0, uint32_t* v1);                                                   /* 0x80032430 */
int mmr_emitter_kind6_preset(const MmrGuest* g, uint32_t rec, uint32_t* v0, uint32_t* v1);                                                    /* 0x80032580 */
int mmr_disc_flash_effect6_start(const MmrGuest* g, uint32_t effect, uint32_t sp, uint32_t* v0);                                              /* GAME.BIN 0x800AD17C */
int mmr_effect64_start(const MmrGuest* g, uint32_t effect, uint32_t sp, uint32_t* v0);                                                        /* GAME.BIN 0x800AD518 */

/* ---- Batch 27 27c: four EXE menu backdrop sprite movers, PlayerCircuitOpen, OverlaySwitchAllowed, Record16Clear and one GAME.BIN object hook (`sp` = the caller's stack pointer where the original has a frame). 0 = declined
 * (nothing written: an unaligned sp / record / object, a frame touching a cell the function reads, a callee decline), 1 = done. The backdrop functions return v0 and v1 as the original leaves them. ---- */
int mmr_backdrop_sprite_drift(const MmrGuest* g, uint32_t index, uint32_t* v0, uint32_t* v1);                                                 /* 0x8003B72C */
int mmr_backdrop_sprite_wrap(const MmrGuest* g, uint32_t index, uint32_t* v0, uint32_t* v1);                                                  /* 0x8003AE70 */
int mmr_backdrop_kind_damp(const MmrGuest* g, uint32_t index, uint32_t* v0, uint32_t* v1);                                                    /* 0x8003B1CC */
int mmr_backdrop_kind_bounce(const MmrGuest* g, uint32_t index, uint32_t sp, uint32_t* v0, uint32_t* v1);                                     /* 0x8003B490 */
int mmr_player_circuit_open(const MmrGuest* g, uint32_t player, uint32_t circuit, uint32_t sp, uint32_t* v0);                                 /* 0x80042FBC */
int mmr_overlay_switch_allowed(const MmrGuest* g, uint32_t state, uint32_t sp, uint32_t* v0);                                                 /* 0x80047A18 */
int mmr_record16_clear(const MmrGuest* g, uint32_t rec);                                                                                      /* 0x80044824 */
int mmr_race_obj_type1_slot0(const MmrGuest* g, uint32_t obj, uint32_t sp, uint32_t* v0);                                                     /* GAME.BIN 0x800BAE48 */

/* ---- Batch 28 28a: EXE PlayerLevelSingle, ProfileFeatureEarned and CheatCodeDetector (`sp` = the caller's stack pointer). 0 = declined (nothing written: an unaligned sp, an odd cheat code halfword, a frame
 * touching a cell the function reads or writes), 1 = done. PlayerCharacterOpen 0x80042C24 is not here (replaced by the package mmr.unlocks). ---- */
int mmr_player_level_single(const MmrGuest* g, uint32_t sp, uint32_t* v0, uint32_t* v1);                                                      /* 0x80041E58 */
int mmr_profile_feature_earned(const MmrGuest* g, uint32_t feature, uint32_t profile, uint32_t sp, uint32_t* v0);                             /* 0x800434F0 */
int mmr_cheat_code_detector(const MmrGuest* g, uint32_t port, uint32_t sp);                                                                   /* 0x8002C634 */

/* ---- Batch 28 28b: EXE ModelInstanceCopy, VibrationInit, PadPortLabelByPort, CodeJumpsRelocate and GAME.BIN HudNop (`sp` = the caller's stack pointer). 0 = declined (nothing written: an unaligned sp /
 * instance / node / word, a frame touching a cell the function reads or writes, an address error or `break` of the original, an unknown jump table target), 1 = done. ---- */
int mmr_model_instance_copy(const MmrGuest* g, uint32_t dst, uint32_t src);                                                                   /* 0x800260E8 */
int mmr_vibration_init(const MmrGuest* g, uint32_t sp);                                                                                       /* 0x800447AC */
int mmr_pad_port_label_by_port(const MmrGuest* g, uint32_t port, uint32_t short_flag, uint32_t sp, uint32_t* v0);                             /* 0x8002F860 */
int mmr_code_jumps_relocate(const MmrGuest* g, uint32_t size, uint32_t old_base, uint32_t words, uint32_t delta, uint32_t* v0);               /* 0x8002114C */
int mmr_hud_nop(const MmrGuest* g);                                                                                                           /* GAME.BIN 0x8009B034 */

/* ---- Batch 28 28c: EXE CellPolysCollect (`sp` = the caller's stack pointer: the original's 268 byte frame is real memory here; `t9` = the caller's t9, which the original may leave unset). Nothing is returned (v0, v1 and
 * the saved registers come back as they were, no caller reads another one). 0 = declined (every store undone: an unaligned sp, an unaligned or non-RAM / non-scratchpad (0x1F800000 .. 0x1F8003FF) load / store address, a load or store touching the 52 bytes of the
 * register saves, an add / addi / sub overflow, more than 400000 turns, more stores than the undo log holds), 1 = done. No GTE: neither PGXP nor the widescreen cull declines it. ---- */
int mmr_cell_polys_collect(const MmrGuest* g, uint32_t sp, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t t9);                  /* 0x8001C330 */

/* ---- Batch 29 29a: GAME.BIN RacerProbeSegments (`sp` = the caller's stack pointer; the original's 88 byte frame at sp - 88 holds the rotation matrix, real memory here; the dead saves of s0 .. s3 / ra are not written; the
 * twelve MatrixApply calls run as C). *v0 = the last sum (word +0x9C), *v1 = word +0x1A4. 0 = declined (nothing written, the GTE words as they were: PGXP on, an unaligned sp or racer, a racer record or the sine table
 * touching the frame), 1 = done. ---- */
int mmr_racer_probe_segments(const MmrGuest* g, uint32_t racer, uint32_t sp, uint32_t* v0, uint32_t* v1);                                      /* GAME.BIN 0x8009250C */

/* ---- Batch 29 29b: GAME.BIN HudTargetMarkers (`sp` = the caller's stack pointer; the original's 144 byte frame at sp - 144 is real memory here, the ten register saves included, and the four stores / loads of SpriteQuadBuild at sp - 148 .. sp - 164; `regs` = s0 .. s7, fp, ra, gp on entry and as the original
 * reloads them from its frame on return; v0 is 0, nothing else is read by the caller). The 15 SpriteQuadBuild calls and ClockNow run as C. 0 = declined (every store undone: an unaligned sp, an unaligned or non-RAM / non-scratchpad load or store,
 * an unaligned or non-RAM descriptor, primitive pointer or ordering table slot, more than 16 loop turns, a callee that declines, more stores than the undo log holds), 1 = done. No GTE: neither PGXP nor the widescreen cull declines it. ---- */
int mmr_hud_target_markers(const MmrGuest* g, uint32_t sp, uint32_t regs[11]);                                                                  /* GAME.BIN 0x800B6668 */

/* ---- Batch 29 29c: EXE SheetDrawSimple (`sp` = the caller's stack pointer: the original's 300 byte frame is real memory here, the eight register saves are dead and not written; a0 = the sheet record). *v0 = the packet count word
 * 0x80068B00 as the original leaves it in v0; nothing else is read by the caller. 0 = declined (every store undone and the GTE words put back: PGXP on or the widescreen cull engaged (checked at the first GTE instruction), an unaligned sp,
 * an unaligned or non-RAM / non-scratchpad (0x1F800000 .. 0x1F8003FF) load / store address, a load or store touching the 32 bytes of register saves, an add / addi / sub overflow, a texture word whose table entry is not one of the eight,
 * more than 400000 loop turns, more stores than the undo log holds), 1 = done. ---- */
int mmr_sheet_draw_simple(const MmrGuest* g, uint32_t sp, uint32_t a0, uint32_t* v0);                                                            /* 0x8001E0E0 */

/* ---- Batch 30 30a: TOURNSEL.BIN TournselConfirmIconsDraw (`sp` = the caller's stack pointer: the original's 48 byte frame is real memory, its register saves are dead and not written; x, y = the two s16 halves of a0 / a1, `colour` = the colour pointer a2).
 * *v0 = 0 (the original leaves 0 on every path); nothing else is read by the caller. Up to three SpriteDraw2D calls run as C. 0 = declined (every store undone: an unaligned sp, an access the original would fault on, one touching
 * the frame or the callee frames at sp - 104 .. sp - 1, a callee that declines), 1 = done. No GTE: neither PGXP nor the widescreen cull declines it. ---- */
int mmr_tournsel_confirm_icons_draw(const MmrGuest* g, uint32_t sp, uint32_t x, uint32_t y, uint32_t colour, uint32_t* v0);        /* TOURNSEL.BIN 0x80085728 */

/* ---- Batch 30 30b: EXE SheetDrawCells (`sp` = the caller's stack pointer: the original's 300 byte frame is real memory, the eight register saves are dead and not written; a0 = the sheet record, a3 = the corner count, t9 = the caller's t9, which the
 * original can read before it writes it; *v0p = the caller's v0 on entry (an early exit leaves it) and v0 as the original leaves it on return; *v1p = v1 on return; nothing else is read by the caller). 0 = declined (every store undone and the GTE
 * words put back: PGXP on or the widescreen cull engaged (checked at the first GTE instruction), an unaligned sp, an unaligned or non-RAM / non-scratchpad (0x1F800000 .. 0x1F8003FF) load / store address, a load or store touching the 32 bytes of
 * register saves, an add / addi / sub overflow, a texture word whose table entry is not one of the eight, more than 400000 loop turns, more stores than the undo log holds), 1 = done. ---- */
int mmr_sheet_draw_cells(const MmrGuest* g, uint32_t sp, uint32_t a0, uint32_t a3, uint32_t t9, uint32_t* v0p, uint32_t* v1p);          /* 0x8001CFB4 */

/* ---- Batch 30 30c: EXE MeshDraw (`sp` = the caller's stack pointer: the original's 112 byte frame is real memory, the thirteen register saves are dead and not written; a0 = the first record of the model's list, a1 = the flag word & 0x3F, a2 / a3 = the depth bias and
 * shade bytes, t9 = the caller's t9, which kind 7 can read before it writes it; the caller reads nothing of the call, so there is no output register). 0 = declined (every store undone and the GTE words put back: PGXP on or the widescreen cull engaged (checked at
 * the first GTE instruction), an unaligned sp, an unaligned or non-RAM / non-scratchpad (0x1F800000 .. 0x1F8003FF) load / store address, a load or store touching the 52 bytes of register saves, an add / addi / sub overflow, a record kind that is none of
 * the sixteen drawn kinds or a `break` (kinds 8 .. 15, 24 .. 31), more than 400000 loop turns, more stores than the undo log holds), 1 = done. ---- */
int mmr_mesh_draw(const MmrGuest* g, uint32_t sp, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t t9);          /* 0x8001EBC4 */

/* ---- Batch 31 31a: EXE SheetDrawView and ProfileApplyFeatures. SheetDrawView (`sp` = the caller's stack pointer: the original's 44 byte frame and the 16 byte second frame are dead and not written, its locals below sp are real memory; a0 = the sheet record;
 * ofx / ofy / h = the three GTE control words OFX, OFY and H as the original's `cfc2` reads them (the adapter reads them: ctrl 24 and 25 raw, ctrl 26 through the helper that sign-extends it); *v0 / *v1 = v0 and v1 as the original returns them (SheetsDraw reads
 * them; nothing else of the call is read). 0 = declined (every store undone and the GTE words put back: PGXP on, an unaligned sp, an unaligned or non-RAM / non-scratchpad (0x1F800000 .. 0x1F8003FF) load / store address, a load or store touching the 44 bytes
 * of saves, an add / addi / sub overflow, a decline of SheetDrawCells (the widescreen cull included), more stores than the undo log holds), 1 = done. ProfileApplyFeatures (`sp` = the caller's; slot = a0): sets bits 8 .. 11 of the word 0x80065DA0 for
 * the features ProfileFeatureEarned reports; *v0 / *v1 as the original leaves them; 0 = declined (nothing written: an unaligned or non-RAM stack, a feature test that declines, a cell the tests read or the word +916 inside the stack window). ---- */
int mmr_sheet_draw_view(const MmrGuest* g, uint32_t sp, uint32_t a0, uint32_t ofx, uint32_t ofy, uint32_t h, uint32_t* v0, uint32_t* v1);          /* 0x8001CBB0 */
int mmr_profile_apply_features(const MmrGuest* g, uint32_t slot, uint32_t sp, uint32_t* v0, uint32_t* v1);                                       /* 0x800439A0 */

int mmr_circuit_block_draw(const MmrGuest* g, uint32_t sp, uint32_t a0, uint32_t* v0, uint32_t* v1);                                              /* 0x80020A28 */
int mmr_object_modules_hook(const MmrGuest* g, uint32_t sp);                                                                                      /* 0x80085B38 (GAME.BIN) */

/* ---- Batch 31 31c: EXE NodeDraw (`sp` = the caller's stack pointer: the original's 64 byte frame holds a 32 byte matrix at sp - 48 (real memory) and three dead register saves, not written; a0 = the node; *v0 = 0 or 1, the only register NodeTreeWalk reads). 0 = declined (every store undone
 * and the GTE words put back: PGXP on, an unaligned sp or node, an unaligned or non-RAM / non-scratchpad load / store address, a load or store touching the three saves, more stores than the undo log holds, a callee that declines: the widescreen cull inside MeshDraw included), 1 = done. ---- */
int mmr_node_draw(const MmrGuest* g, uint32_t sp, uint32_t a0, uint32_t* v0);                                                                    /* 0x80026A2C */

/* ---- Batch 32 32a: EXE SheetsDraw (`sp` = the caller's stack pointer; ofx / ofy / h = the GTE control words 24, 25 and 26 as the cfc2 reads them, handed to SheetDrawView; no result: the caller reads no register of the call) and CircuitDrawVisible (`sp` as before). Both walk their
 * lists through the C callees (SheetDrawView, SheetDrawSimple, CameraMatrixSet, MatrixScaleByVec, MatrixApply, CircuitCellsAll, CircuitBlockDraw) and decline, with every store undone and the GTE words put back: PGXP on (SheetsDraw only from its first sheet), an unaligned sp,
 * a record, list pointer or stack word that is unaligned or not RAM / scratchpad, a halfword at an odd address, a load or store that lands in the function's frame, an INT_MIN / -1 divide (CircuitDrawVisible), more than 4096 turns of a list, more stores than the undo log holds
 * and every decline of a callee (the widescreen cull of SheetDrawSimple / SheetDrawCells included). ---- */
int mmr_sheets_draw(const MmrGuest* g, uint32_t sp, uint32_t ofx, uint32_t ofy, uint32_t h);                                                     /* 0x800243BC */
int mmr_circuit_draw_visible(const MmrGuest* g, uint32_t sp);                                                                                     /* 0x80027A5C */

/* ---- Batch 33 33a: EXE RacerSizeSet, EaseCurve, RaceSettingsFeatureScale and GAME.BIN RacerGravity (`sp` = the caller's stack pointer: the register saves and frame locals are dead and not written). 0 = declined (nothing written or every store undone: an unaligned sp, an unaligned or
 * non-RAM / non-scratchpad access, an access that lands in the frame, FeatureOn's decline, a FixMul whose first argument from data is 6021 (gravity mod), a jump table target EaseCurve has not, and RacerGravity's whole gravity path, whose FixMul first argument is the constant 6021), 1 = done. ---- */
int mmr_racer_size_set(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t size, uint32_t* v0);                                              /* 0x80039988: *v0 = the FixMul result stored at +772 */
int mmr_ease_curve(const MmrGuest* g, uint32_t sp, uint32_t t, uint32_t curve, uint32_t* v0);                                                    /* 0x8003A684: also sets LZCS / LZCR through gte_set when it calls Sqrt */
int mmr_racer_gravity(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t* v0);                                                             /* 0x80093ED4 (GAME.BIN): *v0 = 1 or 8 */
int mmr_race_settings_feature_scale(const MmrGuest* g, uint32_t sp);                                                                             /* 0x80035C8C */

/* ---- Batch 33 33b: EXE CameraPresetSetTarget and RacerSetPosition (`sp` = the caller's stack pointer: the register saves and frame locals are dead and not written). 0 = declined (nothing written or every store undone: an unaligned sp, vec, racer or instance,
 * an odd angles pointer, an access that is not RAM / scratchpad or lands in the frame, Atan2's decline, a FixMul whose first argument from data is 6021 (gravity mod), a jump table word the EXE does not hold), 1 = done with *v0 set. ---- */
int mmr_camera_preset_set_target(const MmrGuest* g, uint32_t sp, uint32_t preset, uint32_t blend, uint32_t angles, uint32_t vec, uint32_t* v0);      /* 0x800228F4: also sets LZCS / LZCR through gte_set for presets 7 and 10 */
int mmr_racer_set_position(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t x, uint32_t y, uint32_t z, uint32_t* v0);                       /* 0x80034B88: calls RacerDistancesAll (gte_set too) */
/* ---- Batch 33 33c: EXE CameraPoseBuild and RacerCountdownRev (`sp` = the caller's stack pointer; the register saves and frame locals are dead and not written). 0 = declined (nothing written or every store undone, the GTE put back: an unaligned sp, an unaligned or non-RAM /
 * non-scratchpad access, an access that lands in the frame or saves, FixMul with 6021 as its first argument, an Atan2 / RacerStickHeadingBuild / MatrixMul decline), 1 = done. ---- */
int mmr_camera_pose_build(const MmrGuest* g, uint32_t sp, uint32_t out, uint32_t pose, uint32_t* v0);                                            /* 0x800219D4: *v0 = the last translation word stored */
int mmr_racer_countdown_rev(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t* v1, int* v1_set);                                          /* 0x8003689C: *v1_set = 1 when the original changes v1 (then *v1) */
/* ---- Batch 34 34a: EXE PathYawPitchGet, PathMarkValuesGet and ZoneFormationPoint (`sp` = the caller's stack pointer; the register saves are dead and not written; the frame locals are written as the original does). 0 = declined (every store undone: an unaligned sp or word,
 * an access that is not RAM / scratchpad or lands in the saves, FixMul with 6021 as its first argument, a PathEval / Atan2 / MatrixApply decline), 1 = done. ---- */
int mmr_path_yaw_pitch_get(const MmrGuest* g, uint32_t sp, uint32_t state, uint32_t out, uint32_t ang, uint32_t* v0);                         /* 0x80028508: *v0 = the key tag; sets LZCS / LZCR through gte_set */
int mmr_path_mark_values_get(const MmrGuest* g, uint32_t sp, uint32_t state, uint32_t out, uint32_t flags, uint32_t* v0);                       /* 0x8002864C: *v0 = the new out[0] */
int mmr_zone_formation_point(const MmrGuest* g, uint32_t sp, uint32_t out, uint32_t marker, uint32_t zoff, uint32_t slot, uint32_t* v0);       /* 0x8002A0F8: *v0 = the heading (s16); MatrixApply sets the GTE */
/* ---- Batch 34 34b: EXE LoadProgress and TransitionBarsDraw, GAME.BIN RacerYawSpinStep (`sp` = the caller's stack pointer: the register saves are dead and not written; TransitionBarsDraw's rectangle in its frame is real memory). 0 = declined (nothing written or every store undone: an unaligned sp,
 * an unaligned or non-RAM / non-scratchpad access, an access that lands in the saves, a FixMul whose first argument from data is 6021 (gravity mod), a jump table target RacerYawSpinStep has not), 1 = done with *v0 set. ---- */
int mmr_load_progress(const MmrGuest* g, uint32_t sp, uint32_t* v0);                                                                              /* 0x8002A9A8: *v0 = the progress in 4.12 */
int mmr_transition_bars_draw(const MmrGuest* g, uint32_t sp, uint32_t* v0);                                                                       /* 0x80033D1C: *v0 = RectFill's v0 (or the bar height) */
int mmr_racer_yaw_spin_step(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t scale, uint32_t interval, uint32_t* v0);                     /* 0x800948C4 (GAME.BIN): *v0 = the new yaw */
/* ---- Batch 35 35a: GAME.BIN ArcFlightInit and ObjKind44SlotDraw (`sp` = the caller's stack pointer; the register saves are dead and not written). 0 = declined (nothing written or every store undone: an unaligned sp / pointer, a word outside RAM / scratchpad
 * or inside the saves, FixMul with a first argument of 6021 (gravity mod), a zero FixDiv divisor, a SpriteDraw3D decline), 1 = done with *v0 set. ---- */
int mmr_arc_flight_init(const MmrGuest* g, uint32_t sp, uint32_t flight, uint32_t target, uint32_t base, uint32_t scale, uint32_t* v0);          /* 0x800BB8F8 (GAME.BIN): steps / index at sp + 16 / sp + 20; *v0 = [target + 8] */
int mmr_obj_kind44_slot_draw(const MmrGuest* g, uint32_t sp, uint32_t slot, uint32_t* v0);                                                         /* 0x800BCDA4 (GAME.BIN): *v0 = SpriteDraw3D's v0 */
/* ---- Batch 35 35b: GAME.BIN effect functions. `sp` = the caller's stack pointer; 0 = declined (every store undone, the GTE words put back), 1 = done with *v0 = the original's v0. ---- */
/* GAME.BIN 0x800A5978 DustEffectStart(racer, effect). */
int mmr_dust_effect_start(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t effect, uint32_t* v0);
/* GAME.BIN 0x800A5CDC EffectDiscDraw(owner, effect): a Sprite3D ring batch; declines while PGXP is on and on a FixMul table word of 6021. */
int mmr_effect_disc_draw(const MmrGuest* g, uint32_t sp, uint32_t effect, uint32_t* v0);
/* GAME.BIN 0x800A80F0 SplashEffectDraw(owner, effect): two Sprite3D ring batches. */
int mmr_splash_effect_draw(const MmrGuest* g, uint32_t sp, uint32_t effect, uint32_t* v0);
/* Batch 36 36a (GAME.BIN, `sp` = the caller's stack pointer; 0 = declined, every store undone and the GTE words put back): Sprite3D ring draws. *v0 = what the original leaves in v0. */
/* GAME.BIN 0x800AB610 ReentryAuraEffectDraw(racer, effect): one 20 slice ring batch; declines while PGXP is on and on a FixMul table word of 6021. */
int mmr_reentry_aura_effect_draw(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t effect, uint32_t* v0);
/* GAME.BIN 0x800AAF6C RacerGaugeRingDraw(racer, max, current, colours, flag): `flag` is the byte at the caller's sp + 16; one or two ring batches. */
int mmr_racer_gauge_ring_draw(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t max, uint32_t current, uint32_t colours, uint32_t* v0);
/* GAME.BIN 0x800A8F4C AttackIndicatorADraw(racer, effect): a 25 slice ring, then a closed ring or one arc batch per sector. */
int mmr_attack_indicator_a_draw(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t effect, uint32_t* v0);
/* Batch 36 36b (GAME.BIN, `sp` = the caller's stack pointer; 0 = declined, every store undone): RacersSortByDistanceFrom 0x800B5F4C, ObjKind8Tick 0x800B8AD8, AttackTargets 0x800B56BC. *v0 = what the original leaves in v0. */
int mmr_racers_sort_by_distance_from(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t point, uint32_t* v0);
int mmr_obj_kind8_tick(const MmrGuest* g, uint32_t sp, uint32_t obj, uint32_t* v0);
int mmr_attack_targets(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t* v0);
/* Batch 37 37a (GAME.BIN, `sp` = the caller's stack pointer; 0 = declined, every store undone): AttackIndicatorBDraw 0x800A88DC (racer, effect), Effect64Draw 0x800A5F10 and Effect67Draw 0x800A99E4 (owner unused, effect). *v0 = 0, or the step of Attack B for a sector count <= 0. */
int mmr_attack_indicator_b_draw(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t effect, uint32_t* v0);
int mmr_effect64_draw(const MmrGuest* g, uint32_t sp, uint32_t effect, uint32_t* v0);
int mmr_effect67_draw(const MmrGuest* g, uint32_t sp, uint32_t effect, uint32_t* v0);
/* Batch 37 37b (lifted from the original instructions, see mmr_decomp_core.c): GAME.BIN Effect5Draw 0x800A4A60 (`sp` = the caller's), SegmentVsBox 0x8008D2BC, PickupsDraw 0x80099CDC; 0 = declined, 1 = *v0 set. */
int mmr_effect5_draw(const MmrGuest* g, uint32_t sp, uint32_t effect, uint32_t* v0);
int mmr_segment_vs_box(const MmrGuest* g, uint32_t sp, uint32_t pos, uint32_t move, uint32_t box, uint32_t ext, uint32_t* v0);
int mmr_pickups_draw(const MmrGuest* g, uint32_t sp, uint32_t* v0);
/* Batch 38 38a */
int mmr_racer_move_rel(const MmrGuest* g, uint32_t sp, uint32_t racer, uint32_t dx, uint32_t dy, uint32_t dz, uint32_t* v0);                        /* 0x80038A54 */
uint32_t mmr_pad_maps_for_menu(const MmrGuest* g);                                                                                                  /* 0x8003AD3C */
int mmr_transition_draw(const MmrGuest* g, uint32_t sp, uint32_t* v0);                                                                              /* 0x80033DF4 */
/* ---- Batch 38 38b (GAME.BIN; `sp` = the caller's). 0 = declined, nothing left written. ---- */
int mmr_camera_path_object_place(const MmrGuest* g, uint32_t sp, uint32_t obj, uint32_t* v0);                                                     /* 0x800B8840 */
int mmr_obj_kind44_reset(const MmrGuest* g, uint32_t obj, uint32_t* v0);                                                                          /* 0x800BCC10 */
int mmr_obj_kind44_draw(const MmrGuest* g, uint32_t sp, uint32_t obj, uint32_t* v0);                                                              /* 0x800BCD1C */
/* ---- Batch 39: the first functions that call code with no C version (MmrCalls). 1 = done, 0 = declined (nothing written, nothing called). ---- */
int mmr_rand_signed(const MmrCalls* k, uint32_t sp, uint32_t* v0);                                                                            /* 0x8003D028 */
int mmr_racer_sound_at(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t racer, uint32_t sound, uint32_t volume, uint32_t pos, uint32_t* v0);     /* 0x800398D4 */
int mmr_racer_sound_at_low(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t racer, uint32_t sound, uint32_t volume, uint32_t pos, uint32_t* v0); /* 0x8003992C */
int mmr_racer_loop_sound_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t racer, uint32_t volume, uint32_t* v0);             /* 0x80039808 */

/* Batch 39 39a: the 31 GAME.BIN player state Enter handlers, `state` = 0 .. 30 (the table in mmr_decomp_core.c). 1 = done, 0 = declined. */
#define MMR_B39A_STATES 31
int mmr_b39a_enter(const MmrGuest* g, const MmrCalls* k, uint32_t state, uint32_t sp, uint32_t ctx, uint32_t player, uint32_t* v0);
/* ---- Batch 39 39b: the particle start hooks (all call through MmrCalls). 1 = done, 0 = declined. ---- */
int mmr_particle_type1_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x8003DAF0 */
int mmr_particle_type15_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x8003DC00 */
int mmr_particle_type2_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x8003DD38 */
int mmr_particle_type4_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x8003DE5C */
int mmr_particle_type24_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x8003E28C */
int mmr_particle_type32_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x800405D0 */
int mmr_particle_type8_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x8003E3A4 */
int mmr_particle_type10_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x8003E708 */
int mmr_particle_type26_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x8003E82C */
int mmr_particle_type27_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x8003E9A0 */
int mmr_particle_type28_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x8003EB38 */
int mmr_particle_type16_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x8003ED04 */
int mmr_particle_type29_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x8003F044 */
int mmr_particle_type11_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x8003D824 */
int mmr_particle_type12_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x8003D98C */
int mmr_particle_type30_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x8003FD44 */
int mmr_particle_type20_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x8003FEA8 */
int mmr_particle_type18_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x800400E8 */
int mmr_particle_type17_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x80040470 */
int mmr_particle_type25_start(const MmrGuest* g, const MmrCalls* k, uint32_t sp, uint32_t particle, uint32_t* v0); /* 0x80040A9C */
int mmr_b40a(const MmrGuest* g, const MmrCalls* k, uint32_t function, uint32_t sp, uint32_t a0, uint32_t* v0); /* batch 40 40a */
/* Batch 40 40b: GAME.BIN object kinds (all call through MmrCalls, ObjKind64Reset makes no call). `fn` below. 1 = done, 0 = declined. */
enum {
    MMR_B40B_CREATE22, MMR_B40B_CREATE8, MMR_B40B_RESET8, MMR_B40B_DESTROY8, MMR_B40B_RESET7, MMR_B40B_CREATE14,
    MMR_B40B_RESET14, MMR_B40B_CREATE17, MMR_B40B_CREATE50, MMR_B40B_RESET50, MMR_B40B_DESTROY50, MMR_B40B_CREATE32,
    MMR_B40B_RESET32, MMR_B40B_CREATE62, MMR_B40B_CREATE29, MMR_B40B_RESET29, MMR_B40B_CREATE61, MMR_B40B_CREATE36,
    MMR_B40B_CREATE4, MMR_B40B_CREATE1, MMR_B40B_CREATE53, MMR_B40B_RESTART53, MMR_B40B_CREATE54, MMR_B40B_RESET54,
    MMR_B40B_CREATE44, MMR_B40B_CREATE42, MMR_B40B_RESET42, MMR_B40B_RESET64, MMR_B40B_CREATE64, MMR_B40B_CREATE65,
    MMR_B40B_CREATE66, MMR_B40B_CREATE67, MMR_B40B_DESTROY67,
    MMR_B40B_FNS,
    MMR_B40B_OBJECT_ALLOC = MMR_B40B_FNS,   /* a0 = kind, a1 = size */
    MMR_B40B_TYPE_CALL_C,
    MMR_B40B_COUNT
};
int mmr_b40b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, uint32_t a0, uint32_t a1, uint32_t* v0);
/* ---- Batch 41 41a: the GAME.BIN effect hooks (through MmrCalls), `hook` = 0 .. 35 (the table in mmr_decomp_core.c). 0 = declined, 1 = done with *v0,
 * 2 = done, v0 left as the caller had it. ---- */
#define MMR_B41A_HOOKS 36
int mmr_b41a_run(const MmrGuest* g, const MmrCalls* k, uint32_t hook, uint32_t sp, uint32_t a0, uint32_t a1, uint32_t* v0);
/* Batch 41 41b: GAME.BIN player state handlers (ctx, player) and object ticks (object); all call through MmrCalls. `fn` below. 1 = done,
 * 0 = declined (nothing written, nothing called). */
enum {
    MMR_B41B_STATE11_ENTER, MMR_B41B_STATE11_UPDATE, MMR_B41B_STATE9_ENTER, MMR_B41B_STATE9_UPDATE, MMR_B41B_STATE9_EXIT, MMR_B41B_STATE3_ENTER,
    MMR_B41B_STATE4TO6_UPDATE, MMR_B41B_STATE2_UPDATE, MMR_B41B_STATE3_UPDATE, MMR_B41B_STATE3_EXIT, MMR_B41B_STATE4TO6_EXIT, MMR_B41B_STATE52_UPDATE,
    MMR_B41B_STATE50_UPDATE, MMR_B41B_STATE0_EXIT, MMR_B41B_STATE56_EXIT, MMR_B41B_STATE18_19_ENTER, MMR_B41B_STATE20_EXIT, MMR_B41B_STATE16_ENTER,
    MMR_B41B_STATE23_ENTER, MMR_B41B_STATE17_ENTER, MMR_B41B_STATE34_EXIT, MMR_B41B_STATE10_ENTER, MMR_B41B_STATE10_UPDATE, MMR_B41B_STATE7_8_ENTER,
    MMR_B41B_STATE7_8_UPDATE, MMR_B41B_STATE7_8_EXIT, MMR_B41B_CAMERA_PATH_CREATE, MMR_B41B_CAMERA_PATH_REWIND, MMR_B41B_OBJ_KIND32_TICK, MMR_B41B_OBJ_KIND29_TICK,
    MMR_B41B_OBJ_KIND61_TICK, MMR_B41B_OBJ_KIND1_TICK, MMR_B41B_OBJ_KIND53_TICK, MMR_B41B_OBJ_KIND44_SLOT_TICK, MMR_B41B_OBJ_KIND42_TICK, MMR_B41B_OBJ_KIND64_TICK,
    MMR_B41B_OBJ_KIND67_TICK,
    MMR_B41B_COUNT
};
int mmr_b41b(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, uint32_t a0, uint32_t a1, uint32_t* v0);

/* batch 42 42a: EXE object, model, node, effect and particle layer (mmr_decomp_core.c). `sp` = the caller's stack pointer. 1 = done (*v0 is what
 * the original leaves in v0), 0 = declined (nothing written, nothing called). */
enum {
    MMR_B42A_OBJECTS_DRAW, MMR_B42A_OBJECTS_CLEAR, MMR_B42A_OBJECT_LINK_NEW, MMR_B42A_OBJECT_DESTROY_DEFAULT, MMR_B42A_ANIM_APPLY,
    MMR_B42A_ANIM_UPDATE, MMR_B42A_MODEL_INSTANCE_UPDATE, MMR_B42A_INSTANCE_REMOVE, MMR_B42A_MODEL_LIST_DRAW, MMR_B42A_NODE_CREATE,
    MMR_B42A_NODE_UNLINK, MMR_B42A_NODE_POOL_CREATE, MMR_B42A_NODE_POOL_ALLOC, MMR_B42A_NODE_POOL_RELEASE, MMR_B42A_NODE_POOL_FREE,
    MMR_B42A_MODEL_SET_SHADE, MMR_B42A_MODEL_SET_DEPTH_BIAS, MMR_B42A_MODEL_SET_MESH_FLAGS, MMR_B42A_FRAME_MODELS_UPDATE, MMR_B42A_RACERS_SCREEN_UPDATE,
    MMR_B42A_EFFECT_SPAWN, MMR_B42A_RACER_EFFECT_FIND, MMR_B42A_EFFECTS_END_OF_OWNER, MMR_B42A_EFFECTS_END, MMR_B42A_EFFECT_START,
    MMR_B42A_PARTICLE_SPAWN, MMR_B42A_HIT_AREA_CREATE, MMR_B42A_RACER_ZONE_PUSHES, MMR_B42A_AI_HINT_POOL_CREATE, MMR_B42A_AI_HINT_POOL_FREE,
    MMR_B42A_AI_HINT_SPAWN, MMR_B42A_AI_HINTS_UPDATE, MMR_B42A_PARTICLE_CREATE, MMR_B42A_PARTICLE_CLUSTER_INIT, MMR_B42A_PARTICLE_CLUSTER_MORPH,
    MMR_B42A_PARTICLE_TYPE0_START, MMR_B42A_PARTICLE_TYPE3_START, MMR_B42A_BLAST_WAVE_HIT, MMR_B42A_PARTICLE_TYPE19_START,
    MMR_B42A_COUNT
};
int mmr_b42a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t* v0);

/* Batch 42 42b: sound voices, vibration, palette / racing line helpers (EXE) and race flow (GAME.BIN), all through MmrCalls. `fn` below in the
 * order of the address list; `sp` = the caller's stack pointer, `a` = a0..a3, *v0 goes in with the caller's v0 (kept where the original never
 * writes it). 1 = done, 0 = declined (nothing written, nothing called). */
enum {
    MMR_B42B_PLACE_AT_POINT, MMR_B42B_LINE_RESET, MMR_B42B_FORK_CHOOSE, MMR_B42B_LOOP_SOUND_UPDATE,
    MMR_B42B_FLAGS_CLEAR, MMR_B42B_PALETTES_RESET, MMR_B42B_LINE_ADVANCE, MMR_B42B_LOOP_SOUND_STOP,
    MMR_B42B_VIBRATION_STOP_ALL, MMR_B42B_RANK_SORT, MMR_B42B_VOICE_ALLOC, MMR_B42B_SET_VOLUME_BOTH,
    MMR_B42B_SET_VOLUME, MMR_B42B_VOICE_MOVE, MMR_B42B_VOICE_PITCH, MMR_B42B_OPTIONS_APPLY,
    MMR_B42B_SOUND_STOP, MMR_B42B_SOUND_STOP_ALL, MMR_B42B_PITCH_RAW, MMR_B42B_MUTE_EXCEPT,
    MMR_B42B_FIND_PLAYING, MMR_B42B_FALL_EFFECT_START, MMR_B42B_CHAR_SOUND, MMR_B42B_CAMERA_SWING,
    MMR_B42B_PALETTES_THUNK, MMR_B42B_BANNER, MMR_B42B_TARGET_PANEL, MMR_B42B_END_TIMER,
    MMR_B42B_FALL_OUT, MMR_B42B_GO_START, MMR_B42B_GO_UPDATE, MMR_B42B_MUSIC_PLAY,
    MMR_B42B_MUSIC_STOP, MMR_B42B_BLAST_HIT, MMR_B42B_STUN, MMR_B42B_EFFECT_ATTACH,
    MMR_B42B_ITEM_END,
    MMR_B42B_COUNT
};
int mmr_b42b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);

/* Batch 43 43a: GAME.BIN racer physics, AI, race flow and circuit object helpers; `fn` picks the function (mmr_decomp_core.c). */
enum {
    MMR_B43A_ATTACK_MODULES_FREE, MMR_B43A_CONTACT_NORMAL, MMR_B43A_RACER_VS_VOLUMES_RUN, MMR_B43A_GROUND_CELL_PROBE,
    MMR_B43A_AI_CHASE_PICKUP, MMR_B43A_AI_AIM_RACING_LINE, MMR_B43A_AI_FOLLOW_FLOOR, MMR_B43A_AI_CATCH_UP,
    MMR_B43A_RACER_STUCK_CHECK, MMR_B43A_TRACK_NODE_UPDATE, MMR_B43A_TRAIL_EMITTER, MMR_B43A_RACER_JUMP,
    MMR_B43A_SURFACE_UPDATE, MMR_B43A_START_BOOST, MMR_B43A_BOOST_LEVEL, MMR_B43A_FLOOR_UPDATE,
    MMR_B43A_WAKE_ATTACH_ONCE, MMR_B43A_WAKE_ATTACH_OR_FEED, MMR_B43A_WAKE_SLOTS_CLEAR, MMR_B43A_SPLASH_END,
    MMR_B43A_EFFECT36_CREATE_B, MMR_B43A_ITEM_EVENTS, MMR_B43A_LAST_TEAM, MMR_B43A_RACER_FINISH,
    MMR_B43A_RANK_UPDATE, MMR_B43A_EFFECT_RELOCATE, MMR_B43A_BUMP_EFFECT, MMR_B43A_TARGET_WARNINGS,
    MMR_B43A_PICK_VARIANT, MMR_B43A_GHOST_COMMIT, MMR_B43A_GHOST_LAP_START, MMR_B43A_CAMERA_PATH_END,
    MMR_B43A_COLOUR_BLEND, MMR_B43A_ARC_STEP, MMR_B43A_ARC_END, MMR_B43A_COUNT
};
int mmr_b43a(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t* v0);
/* Batch 43 43b: HUD and result panels (GAME.BIN) and their EXE helpers, through MmrCalls. 1 = done, 0 = declined. */
enum {
    MMR_B43B_Z_AVERAGE, MMR_B43B_LIGHTS_LOAD, MMR_B43B_LIGHTS_CLEAR, MMR_B43B_PANEL_FRAME, MMR_B43B_CHARACTER_MASK,
    MMR_B43B_SPEED_FACTORS, MMR_B43B_JITTER, MMR_B43B_CORNERS, MMR_B43B_FONT_CHUNK, MMR_B43B_PARTICLE_DRAW, MMR_B43B_VOICE_START,
    MMR_B43B_VOICE_REAP, MMR_B43B_PITCH_FLUSH, MMR_B43B_FORMAT_TIME, MMR_B43B_TREE_WALK, MMR_B43B_POOL_CREATE, MMR_B43B_OBJECT_CREATE,
    MMR_B43B_BONUS_ROUND, MMR_B43B_TEXT_ROLL, MMR_B43B_LAP_COUNTER, MMR_B43B_RACE_TIME, MMR_B43B_PANEL_POSITION, MMR_B43B_SHEET_UNLOAD,
    MMR_B43B_TEXT_SHADOW, MMR_B43B_DRAW_TIME, MMR_B43B_PAUSE_LINE, MMR_B43B_PAUSE_OWNER, MMR_B43B_RESULT_ROW, MMR_B43B_BANNER_CLIP,
    MMR_B43B_HUD_VS, MMR_B43B_HUD_VS_TEAMS, MMR_B43B_COUNT
};
int mmr_b43b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 44 44a: CD / XA wrappers, MUNG loading, circuit unpack, path cache, sound init / frame, heap and clock helpers (mmr_decomp_core.c).
 * 1 = done, 0 = declined. */
enum {
    MMR_B44A_MODEL_BANK, MMR_B44A_CIRCUIT_UNPACK, MMR_B44A_CIRCUIT_UNLOAD, MMR_B44A_UNPACK_WITH, MMR_B44A_CHUNK_STRING,
    MMR_B44A_STALL_RETRY, MMR_B44A_PAUSE_BOOT, MMR_B44A_LOAD_ASYNC, MMR_B44A_XA_PLAY, MMR_B44A_XA_IS_PLAYING,
    MMR_B44A_XA_SET_CHANNEL, MMR_B44A_MNG_UNLOAD, MMR_B44A_SOUND_INIT, MMR_B44A_SOUND_FRAME, MMR_B44A_PATH_ADD,
    MMR_B44A_PATH_FIND, MMR_B44A_CLOCK_RESET, MMR_B44A_SPU_FREE, MMR_B44A_CARD_START, MMR_B44A_SHEET_LOAD,
    MMR_B44A_CIRCUIT_MUSIC,
    MMR_B44A_COUNT
};
int mmr_b44a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* ---- Batch 44 44b: menu screens, video setup, draw areas, VRAM ticks, race progress (all call through MmrCalls). One entry,
 * `fn` = MMR_B44B_*; `sp` = the caller's stack pointer, `a` = a0..a3. 1 = done, 0 = declined (nothing written, nothing called). ---- */
enum {
    MMR_B44B_SCREEN_CREATE, MMR_B44B_MENU_FINISH, MMR_B44B_MENU_DESTROY, MMR_B44B_PADS_INIT, MMR_B44B_PRIM_BUFFER_INIT,
    MMR_B44B_RACER_FILES_UNLOAD, MMR_B44B_VRAM_TILE_UPLOAD, MMR_B44B_FRAME_AREA_PRIMS, MMR_B44B_OT_AREA_SET, MMR_B44B_SET_DRAW_AREA,
    MMR_B44B_DRAW_AREA_SET, MMR_B44B_DISPLAY_MODE_SET, MMR_B44B_PUT_DRAW_ENV, MMR_B44B_OBJ_KIND14_TICK, MMR_B44B_OBJ_KIND17_TICK,
    MMR_B44B_OBJ_KIND36_TICK, MMR_B44B_PALETTES_RESTORE, MMR_B44B_GHOST_LAP_DONE, MMR_B44B_TRANSITION_START,
    MMR_B44B_RACER_PROGRESS, MMR_B44B_MENU_ROW_HIGHLIGHT, MMR_B44B_COUNT
};
int mmr_b44b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* ---- Batch 45 45a: pads, menus, memory card, progress, pause screens, sound voices and loading (all call through MmrCalls). One entry,
 * `fn` = MMR_B45A_*; `sp` = the caller's stack pointer, `a` = a0..a3. 1 = done, 0 = declined (nothing written, nothing called). ---- */
enum {
    MMR_B45A_MAPS_FRONTEND, MMR_B45A_MAPS_SELECT, MMR_B45A_MAPS_INTRO, MMR_B45A_PORT_PLAYER_COUNT, MMR_B45A_BUTTONS_ANY,
    MMR_B45A_MENU_GOTO, MMR_B45A_SET_CURSOR, MMR_B45A_SHEET_COPY, MMR_B45A_FIND_ITEM, MMR_B45A_INPUT_FLAGS,
    MMR_B45A_ITEM_ENABLED, MMR_B45A_CHARACTER_FREE, MMR_B45A_REFRESH_TEXTS, MMR_B45A_MENU_DRAW, MMR_B45A_CARD_CALLBACK,
    MMR_B45A_CARD_CLOSE, MMR_B45A_CARD_DEVICE_PATH, MMR_B45A_CARD_EXIST, MMR_B45A_CARD_ACCEPT, MMR_B45A_CARD_FORMAT,
    MMR_B45A_CARD_READ, MMR_B45A_CARD_WRITE, MMR_B45A_CARD_CREATE, MMR_B45A_ONE_PLAYER, MMR_B45A_FAILED_OBJECTIVE,
    MMR_B45A_SESSION_RECORDS, MMR_B45A_PAUSE_FLAG, MMR_B45A_LINE_PTR, MMR_B45A_GRAPHICS_ENTER, MMR_B45A_VIBRATION_ENTER,
    MMR_B45A_TOGGLE_ROW, MMR_B45A_TOGGLE_ROW_B, MMR_B45A_SOUND_ENTER, MMR_B45A_VIBRATION_LEAVE, MMR_B45A_VALUE_ROW,
    MMR_B45A_VALUE_ROW_B, MMR_B45A_GRAPHICS_LEAVE, MMR_B45A_SOUND_LEAVE, MMR_B45A_PAUSE_TITLE, MMR_B45A_VOICE_STATE,
    MMR_B45A_SPU_MALLOC_INIT, MMR_B45A_MUSIC_VOLUME, MMR_B45A_VOICE_IS_ON, MMR_B45A_VOICE_MUTE, MMR_B45A_VOICE_VOLUME,
    MMR_B45A_MUSIC2_CH1, MMR_B45A_MUSIC2_CH0, MMR_B45A_VOICE_REFRESH, MMR_B45A_CHARACTER_NAME, MMR_B45A_FILE_RECORD,
    MMR_B45A_CIRCUIT_REMAP, MMR_B45A_LOAD_WEIGHTS, MMR_B45A_CHARACTER_SET, MMR_B45A_DISPLAY_NAME, MMR_B45A_QUEUE_RAW_FILE,
    MMR_B45A_VEHICLE_SELECTOR, MMR_B45A_EVENT_FORCE,
    MMR_B45A_COUNT
};
int mmr_b45a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* ---- Batch 45 45b: small race, object, effect, camera, model, physics and drawing functions (through MmrCalls). 1 = done, 0 = declined. */
enum {
    MMR_B45B_AI_HINT_MOVE, MMR_B45B_ANIM_OFF, MMR_B45B_ANIM_CURRENT, MMR_B45B_ANIM_QUEUE, MMR_B45B_ATTACK_GATE,
    MMR_B45B_PRESET_CYCLE, MMR_B45B_PRESET_COPY, MMR_B45B_PALETTE_CYCLE, MMR_B45B_SWAP_A, MMR_B45B_SWAP_B,
    MMR_B45B_WORLD_DRAW, MMR_B45B_DISPLAY_POSITION, MMR_B45B_DRAW_SYNC, MMR_B45B_DRAW_OTAG, MMR_B45B_EFFECTS_DRAW,
    MMR_B45B_CLEAR_OTAG, MMR_B45B_EMITTER_START, MMR_B45B_PARTICLE_START, MMR_B45B_EFFECT36, MMR_B45B_MATRIX_YAW,
    MMR_B45B_MATRIX_AXES, MMR_B45B_GROUP_OFF, MMR_B45B_GROUP_ON, MMR_B45B_BLOCK_FIND, MMR_B45B_ANGLE_STEP,
    MMR_B45B_BANNER_INIT, MMR_B45B_HUD_CHALLENGE, MMR_B45B_ATTACK_RECORD, MMR_B45B_VEC_ZERO, MMR_B45B_BACK_COLOUR_LOAD,
    MMR_B45B_BACK_COLOUR_GET, MMR_B45B_NODES_FREE, MMR_B45B_LIGHT_MASK, MMR_B45B_KEY_BLEND, MMR_B45B_Z_AXIS,
    MMR_B45B_SLOT_SIZE, MMR_B45B_PART_BIND, MMR_B45B_SCROLL_ON, MMR_B45B_YAW_GET, MMR_B45B_TYPE_A,
    MMR_B45B_TYPE_B, MMR_B45B_OBJECTS_DRAW, MMR_B45B_OBJECTS_RESET, MMR_B45B_EFFECT16, MMR_B45B_EFFECT4,
    MMR_B45B_EFFECT12, MMR_B45B_POINT_PLUS, MMR_B45B_POINT_MINUS14, MMR_B45B_POINT_MINUS30, MMR_B45B_KIND44_TICK,
    MMR_B45B_OBJECTS_CREATE, MMR_B45B_KIND44_SPAWN, MMR_B45B_YAW_AHEAD, MMR_B45B_SPHERE_PROBE, MMR_B45B_MARKER_GET,
    MMR_B45B_OBJECT_MODULES_LOAD, MMR_B45B_RACE_FRAME, MMR_B45B_RACERS_DESTROY, MMR_B45B_ATTACK_MODULES_LOAD, MMR_B45B_BANNER_BAND,
    MMR_B45B_OBJECT_MODULES_FREE, MMR_B45B_HEADING_JUMP, MMR_B45B_POSITION_OFFSET, MMR_B45B_PATH_TAG, MMR_B45B_START_JITTER,
    MMR_B45B_TUNING,
    MMR_B45B_COUNT
};
int mmr_b45b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* ---- Batch 46 46a: pads, menus, pause screen, progress, HUD, sound and loading (all call through MmrCalls). One entry, `fn` =
 * MMR_B46A_*; `sp` = the caller's stack pointer, `a` = a0..a3. 1 = done, 0 = declined (nothing written, nothing called). ---- */
enum {
    MMR_B46A_PAD_MODE_IF_READY, MMR_B46A_ENDING_UNLOCKED, MMR_B46A_TEAMS_VALID,
    MMR_B46A_VOICE_FADE_SET, MMR_B46A_LEVELS_SET, MMR_B46A_CIRCUIT_LOAD, MMR_B46A_PAUSE_CLOSE,
    MMR_B46A_PAUSE_ITEM_ACTION, MMR_B46A_PAUSE_TITLE_ALT, MMR_B46A_SLIDE_BANNER, MMR_B46A_MENU_ADD_CHOICE5,
    MMR_B46A_PLAYER_BACK, MMR_B46A_PROGRESS_SET, MMR_B46A_PROGRESS_CLEAR, MMR_B46A_LEVELS_BUILD,
    MMR_B46A_RACE_LEAVE, MMR_B46A_HUD_RANK_ROW, MMR_B46A_PLAYER_PANEL, MMR_B46A_HUD_TIME_TRIAL,
    MMR_B46A_SOUND_PLAY, MMR_B46A_PLAYER_JOIN,
    MMR_B46A_COUNT
};
int mmr_b46a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);

/* ---- Batch 46 46b: race object, effect, item, model and drawing functions (all through MmrCalls but LineSegmentsDraw). 1 = done,
 * 0 = declined (nothing written, nothing called). ---- */
enum {
    MMR_B46B_CREATE11, MMR_B46B_TYPE3_DRAW, MMR_B46B_LINES, MMR_B46B_ZONE_PUSH, MMR_B46B_AI_OFFSETS, MMR_B46B_PALETTE14,
    MMR_B46B_EFFECT42, MMR_B46B_SNAP_LINE, MMR_B46B_CREATE7, MMR_B46B_INSTANCE_CREATE,
    MMR_B46B_TWEEN16, MMR_B46B_TWEEN32, MMR_B46B_FALL13, MMR_B46B_FALL11, MMR_B46B_FALL10,
    MMR_B46B_WEDGE, MMR_B46B_FAN,
    MMR_B46B_PICKUPS, MMR_B46B_REENTRY, MMR_B46B_MODELS,
    MMR_B46B_CAMPATH, MMR_B46B_SPARKS,
    MMR_B46B_COUNT
};
int mmr_b46b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* ---- b47a decl begin ---- */
/* Batch 47 47a: state machine, race states, pause and race screens (see mmr_decomp_core.c). */
enum {
    MMR_B47A_MNG, MMR_B47A_APPLY, MMR_B47A_STATE51_UPDATE, MMR_B47A_RACE_VIEW, MMR_B47A_KIND7, MMR_B47A_PAUSE_SCREEN, MMR_B47A_STATE52, MMR_B47A_STATE51, MMR_B47A_STATE50, MMR_B47A_PORT_LABEL, MMR_B47A_PAUSE_UPDATE, MMR_B47A_LAP_DONE, MMR_B47A_VIBRATION, MMR_B47A_ASSIGN, MMR_B47A_NEW_UNLOCKS, MMR_B47A_KNOCK_OUT, MMR_B47A_RESULT_PANEL, MMR_B47A_RELOCATE, MMR_B47A_BACKDROP_INIT,
    MMR_B47A_COUNT
};
int mmr_b47a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* ---- b47a decl end ---- */
/* B47B-decl begin */
/* ---- Batch 47 47b: heap, particle, tween, attack, camera, effect and sound functions (all through MmrCalls). 1 = done, 0 = declined. ---- */
enum {
    MMR_B47B_HEAP_REALLOC, MMR_B47B_PARTICLE_UPDATE, MMR_B47B_ATTACK_START, MMR_B47B_COLOR_TWEEN, MMR_B47B_VEC16_TWEEN, MMR_B47B_NEARBY, MMR_B47B_OT_VIEWPORT, MMR_B47B_SOUND_PLAY_AT, MMR_B47B_FALL1_UPDATE, MMR_B47B_POWER2_END, MMR_B47B_LOCK_CONE, MMR_B47B_BLAST_START, MMR_B47B_WAKE_INIT, MMR_B47B_SPHERE_SEGMENT, MMR_B47B_TINT_OPS, MMR_B47B_INSTANCE_CREATE, MMR_B47B_VIDEO_MODE, MMR_B47B_AIM_BLEND, MMR_B47B_BLAST_DRAW, MMR_B47B_SHRINK_DRAW,
    MMR_B47B_COUNT
};
int mmr_b47b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* B47B-decl end */
/* Batch 48 48a: race, racer and AI functions, all through MmrCalls. 1 = done, 0 = declined. */
enum { MMR_B48A_PLACE_AT_MARKER, MMR_B48A_STATE20_ENTER, MMR_B48A_AI_CONTROL, MMR_B48A_TRIGGER_UPDATE, MMR_B48A_RACERS_CREATE, MMR_B48A_STATE4TO6_ENTER, MMR_B48A_PADS_UPDATE, MMR_B48A_GHOST_STEP, MMR_B48A_RACER_CREATE, MMR_B48A_WINDOW_ELIMINATION, MMR_B48A_HINT_REACT, MMR_B48A_RACER_UPDATE, MMR_B48A_COUNT };
int mmr_b48a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* ---- Batch 48 48b: effect, camera and drawing functions (GTE ones decline while PGXP is on) (all through MmrCalls). 1 = done, 0 = declined. ---- */
enum {
    MMR_B48B_RING_DRAW, MMR_B48B_NODE_LIGHTS, MMR_B48B_NODE_TRANSFORM, MMR_B48B_WAKE_APPEND, MMR_B48B_EFFECT36_UPDATE, MMR_B48B_KIND7_TEST, MMR_B48B_RANGE_TEST,
    MMR_B48B_COUNT
};
int mmr_b48b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* ---- Batch 48 48c: effect, particle, attack and camera functions (all through MmrCalls). 1 = done, 0 = declined. ---- */
enum {
    MMR_B48C_WAKE_UPDATE, MMR_B48C_TYPE13, MMR_B48C_TYPE14, MMR_B48C_PRESET, MMR_B48C_POWERUP0, MMR_B48C_FLOAT_DRAW, MMR_B48C_INDICATOR, MMR_B48C_EFFECT36_START, MMR_B48C_BLEND,
    MMR_B48C_COUNT
};
int mmr_b48c_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 48 48d: camera, race set-up, palette and text functions, all through MmrCalls. 1 = done, 0 = declined. */
enum { MMR_B48D_CAMERA_INIT, MMR_B48D_POINT_WIN_BANNER, MMR_B48D_RACE_SETUP, MMR_B48D_PALETTE_TINT, MMR_B48D_DRAW_TEXT, MMR_B48D_MODEL_ORIENT, MMR_B48D_RACER_TURN, MMR_B48D_COUNT };
int mmr_b48d_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 49 49a: race collisions, model tilt and animation, all through MmrCalls. 1 = done, 0 = declined. */
enum { MMR_B49A_PAIRS, MMR_B49A_BSP_WALK, MMR_B49A_MODEL_TILT, MMR_B49A_COLLIDE, MMR_B49A_ANIM_UPDATE, MMR_B49A_COUNT };
int mmr_b49a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 49 49b: pad vibration, menu backdrop and item functions, all through MmrCalls. 1 = done, 0 = declined. */
enum { MMR_B49B_VIBRATION_FRAME, MMR_B49B_MENU_BACKDROP_DRAW, MMR_B49B_RACER_ITEM_GIVE, MMR_B49B_COUNT };
int mmr_b49b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 50 50a: racer motion and speed, PutDispEnv, all through MmrCalls. 1 = done, 0 = declined. */
enum { MMR_B50A_MOTION, MMR_B50A_SPEED_UPDATE, MMR_B50A_PUT_DISP_ENV, MMR_B50A_COUNT };
int mmr_b50a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 50 50b: emitter update and the updates / draw of effects 20 and 36, all through MmrCalls. 1 = done, 0 = declined. */
enum { MMR_B50B_EMITTER, MMR_B50B_POWERUP2, MMR_B50B_EFFECT36_DRAW, MMR_B50B_COUNT };
int mmr_b50b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 51 51a: RacerVsVolumes (GAME.BIN), (block, ticks), through MmrCalls. 1 = done, 0 = declined. */
int mmr_b51a_run(const MmrGuest* g, const MmrCalls* k, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 51 51b: the effect update and the SPU heap (SpuMalloc through MmrCalls, SpuMemGc). 1 = done, 0 = declined. */
enum { MMR_B51B_EFFECT_UPDATE, MMR_B51B_SPU_MALLOC, MMR_B51B_SPU_GC, MMR_B51B_COUNT };
int mmr_b51b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 52 52a: FRONTEND menu drawing and sounds. 1 = done, 0 = declined. */
enum { MMR_B52A_DRAW_ROW, MMR_B52A_SFX_MOVE, MMR_B52A_SFX_VALUE, MMR_B52A_SFX_SELECT, MMR_B52A_SFX_BACK, MMR_B52A_TITLE_BANNER, MMR_B52A_WINDOW, MMR_B52A_SPARKLE_SPAWN, MMR_B52A_FADE_BAR, MMR_B52A_MAIN_MENU, MMR_B52A_ROW, MMR_B52A_SCREEN_FRAME, MMR_B52A_PROMPT_FRAME, MMR_B52A_TOGGLE_ROW, MMR_B52A_PLAYER_PANEL, MMR_B52A_TITLE, MMR_B52A_POSITION_DRAW, MMR_B52A_POSITION_UPDATE, MMR_B52A_VIBRATION_DRAW, MMR_B52A_VIBRATION_ITEM, MMR_B52A_LANGUAGE_FLAG, MMR_B52A_PROMPT_ROW, MMR_B52A_COUNT };
int mmr_b52a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 52 52b: the option rows and option screens of FRONTEND.BIN (callees through MmrCalls). 1 = done, 0 = declined. */
enum { MMR_B52B_COUNT = 31 };
int mmr_b52b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 53 53a: the menu screen builders and menu callbacks of FRONTEND.BIN (callees through MmrCalls). 1 = done, 0 = declined. */
enum { MMR_B53A_COUNT = 15 };
int mmr_b53a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 53 53b: FRONTEND card, records, progress and stats drawing. 1 = done, 0 = declined. */
enum { MMR_B53B_CARD_RESULT, MMR_B53B_SJIS, MMR_B53B_CARD_MESSAGE, MMR_B53B_CARD_FORMAT, MMR_B53B_SAVE_PROMPT, MMR_B53B_CARD_PANEL, MMR_B53B_BOOT_CARD, MMR_B53B_LOAD_SCREEN, MMR_B53B_LOAD_ROW, MMR_B53B_STATS_ROW, MMR_B53B_BACKDROP_BARS, MMR_B53B_CODE_TEXT, MMR_B53B_RECORD_PANEL, MMR_B53B_RECORDS_DRAW, MMR_B53B_RECORDS_UPDATE, MMR_B53B_PROGRESS_BOARD, MMR_B53B_PROGRESS_ROW, MMR_B53B_PORTRAIT, MMR_B53B_COUNT };
int mmr_b53b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 54 54a: intro / ending state functions and film player helpers. 1 = done, 0 = declined. */
enum {
    MMR_B54A_INTRO_STATE0,
    MMR_B54A_INTRO_STATE1,
    MMR_B54A_INTRO_STOP2,
    MMR_B54A_INTRO_STOP3,
    MMR_B54A_INTRO_SET_DEPTH,
    MMR_B54A_INTRO_SET_CURRENT,
    MMR_B54A_INTRO_VLC_ALL,
    MMR_B54A_INTRO_FRAME_RANGE,
    MMR_B54A_SCRIPT_STATE0,
    MMR_B54A_SCRIPT_STATE1,
    MMR_B54A_SCRIPT_STATE1_EXIT,
    MMR_B54A_SCRIPT_ENDING_TEXT,
    MMR_B54A_SCRIPT_STOP,
    MMR_B54A_SCRIPT_SET_DEPTH,
    MMR_B54A_SCRIPT_SET_CURRENT,
    MMR_B54A_SCRIPT_VLC_ALL,
    MMR_B54A_SCRIPT_FRAME_RANGE,
    MMR_B54A_COUNT
};
int mmr_b54a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 54 54b: MEMOIRS screen. 1 = done, 0 = declined. */
enum { MMR_B54B_WORD_WRAP, MMR_B54B_PAGE_COUNT, MMR_B54B_BUTTON_ICON, MMR_B54B_MNG_INDEX, MMR_B54B_CURSOR_SOUND, MMR_B54B_LETTER_PAGE, MMR_B54B_ENTRY_PANEL, MMR_B54B_PORTRAIT, MMR_B54B_DRAW, MMR_B54B_INPUT, MMR_B54B_SETUP, MMR_B54B_COUNT };
int mmr_b54b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 55 55a: RESULTS screen. 1 = done, 0 = declined. */
enum { MMR_B55A_SOUND_MOVE, MMR_B55A_SOUND_VALUE, MMR_B55A_SOUND_CONFIRM, MMR_B55A_SOUND_BACK, MMR_B55A_BONUS_ROUND, MMR_B55A_RANK_MEDAL, MMR_B55A_TEAM_MEDAL, MMR_B55A_TITLE_BAR, MMR_B55A_PORTRAIT, MMR_B55A_WINS_PLAYER, MMR_B55A_WINS_TEAM, MMR_B55A_PLAYER_ROW, MMR_B55A_TEAM_ROW, MMR_B55A_ITEM_DRAW, MMR_B55A_ZOOM, MMR_B55A_LIVES_PANEL, MMR_B55A_TABLE_DRAW, MMR_B55A_MENU_BUILD, MMR_B55A_STORE_RECORDS, MMR_B55A_DECIDE, MMR_B55A_COUNT };
int mmr_b55a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 55 55b: tournament screen. 1 = done, 0 = declined. */
enum { MMR_B55B_PICTURE_LIST_SET, MMR_B55B_STYLE_SOUND2, MMR_B55B_STYLE_SOUND3, MMR_B55B_START, MMR_B55B_DRAW_ENTRY, MMR_B55B_BUTTON_BAR, MMR_B55B_WINS_SCREEN, MMR_B55B_QUIT_ICONS, MMR_B55B_BUTTON, MMR_B55B_TITLE_BANNER, MMR_B55B_WINS_PIPS, MMR_B55B_PLAYER_ROWS, MMR_B55B_PANEL_FRAME, MMR_B55B_WINS_ROW, MMR_B55B_WINNER, MMR_B55B_COUNT };
int mmr_b55b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 56 56a: pre-race scene. 1 = done, 0 = declined. */
enum { MMR_B56A_STATE_DRAW0, MMR_B56A_STATE_DRAW1, MMR_B56A_STATE_DRAW2, MMR_B56A_STATE_DRAW3, MMR_B56A_STATE_DRAW4, MMR_B56A_STATE_DRAW5, MMR_B56A_STATE_DRAW6, MMR_B56A_STATE3, MMR_B56A_STATE4, MMR_B56A_STATE5, MMR_B56A_MARKERS_CHUNK, MMR_B56A_CAMERA_ZONES_CHUNK, MMR_B56A_SCENE_UPDATE, MMR_B56A_EXIT, MMR_B56A_AI_DEADLINES, MMR_B56A_AI_HURRY, MMR_B56A_LOADING_BAR, MMR_B56A_MSG_LINE, MMR_B56A_MSG_FIRST_LINE, MMR_B56A_MSG_FRAME, MMR_B56A_CONTROLLER_PROMPT, MMR_B56A_TITLE_BAR, MMR_B56A_DRAW_SCENE, MMR_B56A_VOICE1, MMR_B56A_VOICE3, MMR_B56A_FOOTSTEP, MMR_B56A_RACER_PLACE, MMR_B56A_STAGE_RESET, MMR_B56A_LOAD_WEIGHTS, MMR_B56A_COUNT };
int mmr_b56a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 56 56b: pre-race scene geometry. 1 = done, 0 = declined. */
enum { MMR_B56B_QUAD_G4, MMR_B56B_DRIFT_INIT, MMR_B56B_DRIFT_DRAW, MMR_B56B_CELL_PANEL, MMR_B56B_CELL_RING, MMR_B56B_LAYOUT, MMR_B56B_BACKDROP, MMR_B56B_WORLD_PASS, MMR_B56B_SCENE_DRAW, MMR_B56B_COUNT };
int mmr_b56b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 57 57a: pre-race racers. 1 = done, 0 = declined. */
enum { MMR_B57A_TILT, MMR_B57A_POSE, MMR_B57A_INPUT, MMR_B57A_HOLD, MMR_B57A_CONTROL, MMR_B57A_COUNT };
int mmr_b57a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 57 57b: pre-race scene camera flights. 1 = done, 0 = declined. */
enum { MMR_B57B_WALK_IN_END, MMR_B57B_WALK_IN, MMR_B57B_FINAL, MMR_B57B_COUNT };
int mmr_b57b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 58 58a: character screen scenery. 1 = done, 0 = declined. */
enum { MMR_B58A_RECT_STEP, MMR_B58A_SPARKS_DRAW, MMR_B58A_PANEL_WOBBLE, MMR_B58A_PANEL_FRAME, MMR_B58A_DRAW_CELL, MMR_B58A_MODE_TITLE, MMR_B58A_HINT_CONFIRM, MMR_B58A_HINT_QUIT, MMR_B58A_DRAW_HINT, MMR_B58A_HINT_APPLIES, MMR_B58A_HINT_CYCLE, MMR_B58A_TEAM_SCREEN, MMR_B58A_BUILD_AVAILABLE, MMR_B58A_DRAW_GRID, MMR_B58A_DRAW_FRAME, MMR_B58A_COUNT };
int mmr_b58a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 58 58b: character screen. 1 = done, 0 = declined. */
enum { MMR_B58B_SET_PANEL_RECTS, MMR_B58B_TEAM_CONFIRM, MMR_B58B_COUNT_HUMANS, MMR_B58B_LEVEL_BADGE, MMR_B58B_CHAR_BANNER, MMR_B58B_PAD_ICON, MMR_B58B_PLAYER_FRAME, MMR_B58B_PORT_LABEL, MMR_B58B_PROMPT_BOX, MMR_B58B_PROMPT_PANEL, MMR_B58B_TEAM_CURSOR, MMR_B58B_CURSOR, MMR_B58B_PROMPT_COMMON, MMR_B58B_COUNT };
int mmr_b58b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 59 59a: logic of the character screen. 1 = done, 0 = declined. */
enum { MMR_B59A_TEAM_TO_ID, MMR_B59A_SPLIT_ON_SELECT, MMR_B59A_ASSIGN_IDS, MMR_B59A_JOIN_ON_START, MMR_B59A_UPDATE_TEAM, MMR_B59A_UPDATE_CHAR, MMR_B59A_COUNT };
int mmr_b59a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 59 59b: character screen prompts. 1 = done, 0 = declined. */
enum { MMR_B59B_STEP_BACK, MMR_B59B_TIME_TRIAL, MMR_B59B_QUIT_MENU, MMR_B59B_ANOTHER_PLAYER, MMR_B59B_SPLIT, MMR_B59B_COUNT };
int mmr_b59b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 60 60a: bars, icons and small cells of the track screen. 1 = done, 0 = declined. */
enum { MMR_B60A_ROW_TINT, MMR_B60A_GRID_CELL, MMR_B60A_MICE_EASY_CELL, MMR_B60A_TOURNAMENT_DRAW, MMR_B60A_PANELS_DRAW, MMR_B60A_SLIDE_RECT_FRAME, MMR_B60A_SPIN_SPRITE, MMR_B60A_CONFIRM_ICONS, MMR_B60A_QUIT_ICONS, MMR_B60A_HINT_BAR, MMR_B60A_HINT_ANIMATE, MMR_B60A_BOTTOM_BAR, MMR_B60A_TITLE_BANNER, MMR_B60A_INFO_FRAME, MMR_B60A_COUNT };
int mmr_b60a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 60 60b: small logic of the track screen. 1 = done, 0 = declined. */
enum { MMR_B60B_NOOP, MMR_B60B_STYLE_SOUND0, MMR_B60B_STYLE_SOUND1, MMR_B60B_STYLE_SOUND2, MMR_B60B_STYLE_SOUND3, MMR_B60B_OPEN_TOURNAMENT, MMR_B60B_OUTLINE_LIST_SET, MMR_B60B_PICTURE_LIST_SET, MMR_B60B_CIRCUIT_PICTURE_LOAD, MMR_B60B_BOX_RECT_SET, MMR_B60B_PANELS_SETTLED, MMR_B60B_SELECT_PANEL_PLAYER, MMR_B60B_DESTROY_SCREENS, MMR_B60B_CURSOR_TO_CIRCUIT, MMR_B60B_INIT_PANELS, MMR_B60B_CHARACTER_ALLOWED, MMR_B60B_PANEL_SLIDE, MMR_B60B_RECT_TWEEN, MMR_B60B_COUNT };
int mmr_b60b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 61 61a: the grid of the track screen. 1 = done, 0 = declined. */
enum { MMR_B61A_TOURNAMENT_ENTRY, MMR_B61A_TOURNAMENT_LIST, MMR_B61A_SCREEN_LINKS, MMR_B61A_TOURNAMENT_CELL, MMR_B61A_CELL_BADGE_ZOOM, MMR_B61A_PANEL_FRAME, MMR_B61A_COMPLETION_GLOW, MMR_B61A_CIRCUIT_INFO, MMR_B61A_DRAW_CELL, MMR_B61A_COUNT };
int mmr_b61a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 61 61b: panels, digits and pictures of the track screen. 1 = done, 0 = declined. */
enum { MMR_B61B_UNLOCK_PICTURE_LOAD, MMR_B61B_PICTURE_DECODE, MMR_B61B_PRIZE_HEADER_DRAW, MMR_B61B_WINS_DIGITS_DRAW, MMR_B61B_PANEL_SCREEN_DRAW, MMR_B61B_PANEL_BOXES_DRAW, MMR_B61B_RESULT_FRAME_DRAW, MMR_B61B_CHANGE_CHARACTER, MMR_B61B_PANEL_ITEM_DRAW, MMR_B61B_TIME_DIGITS_DRAW, MMR_B61B_COUNT };
int mmr_b61b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 62 62a: the screens after a race. 1 = done, 0 = declined. */
enum { MMR_B62A_RESULT_SCREEN, MMR_B62A_CHALLENGE_RESULT, MMR_B62A_LEVEL_UP_BANNER, MMR_B62A_COUNT };
int mmr_b62a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 62 62b: the large screen functions of TRACKSEL.BIN. 1 = done, 0 = declined. */
enum { MMR_B62B_BUILD_SCREENS, MMR_B62B_UNLOCK_ANNOUNCE_DRAW, MMR_B62B_CIRCUIT_OUTLINE_DRAW, MMR_B62B_COUNT };
int mmr_b62b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 63 63a: the rest of the results screen. 1 = done, 0 = declined. */
enum { MMR_B63A_PANEL_DRAW, MMR_B63A_COMMIT, MMR_B63A_RANK_TEAMS, MMR_B63A_ROW_SLOTS_FILL, MMR_B63A_COUNT };
int mmr_b63a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 63 63b: the last functions of the track screen (TRACKSEL.BIN). 1 = done, 0 = declined. */
enum { MMR_B63B_GRID_SIDE_CIRCUIT_DRAW, MMR_B63B_CHALLENGE_GRID_BUILD, MMR_B63B_COUNT };
int mmr_b63b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 63 63c: the last functions of the tournament screen. 1 = done, 0 = declined. */
enum { MMR_B63C_STYLE_SOUND0, MMR_B63C_STYLE_SOUND1, MMR_B63C_PICTURE_DECODE, MMR_B63C_PROGRESS_DRAW, MMR_B63C_COUNT };
int mmr_b63c_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* batch 64, group 64a: the 38 functions that are empty or store one value (mmr_b64a_run). */
enum {
    MMR_B64A_NOP_RETURN,
    MMR_B64A_PARTICLE_TYPE31_START,
    MMR_B64A_PARTICLE_TYPE31_UPDATE,
    MMR_B64A_HIT_AREA_NOOP,
    MMR_B64A_BOOT_STUB_AFTER_PRIM_INIT,
    MMR_B64A_BOOT_STUB_AFTER_VIBRATION,
    MMR_B64A_RETURN_ZERO_STUB,
    MMR_B64A_BLAST_VICTIM_TINT_DRAW,
    MMR_B64A_STATE34_FX_DRAW,
    MMR_B64A_EFFECT64_END,
    MMR_B64A_EFFECT66_START,
    MMR_B64A_EFFECT66_UPDATE,
    MMR_B64A_EFFECT66_END,
    MMR_B64A_EFFECT66_DRAW,
    MMR_B64A_OBJ_KIND22_TICK,
    MMR_B64A_OBJ_CREATE_KIND51,
    MMR_B64A_RACE_OBJ_TYPE3_SLOT0,
    MMR_B64A_RACE_OBJ_TYPE4_SLOT0,
    MMR_B64A_RACE_OBJ_TYPE5_SLOT0,
    MMR_B64A_RACE_OBJ_TYPE5_SLOT8,
    MMR_B64A_RACE_OBJ_TYPE6_SLOT0,
    MMR_B64A_RACE_OBJ_TYPE6_SLOT8,
    MMR_B64A_EFFECT_DRAW_NOP0,
    MMR_B64A_EFFECT_DRAW_NOP1,
    MMR_B64A_EFFECT_DRAW_NOP12,
    MMR_B64A_EFFECT_END_NOP10,
    MMR_B64A_EFFECT_END_NOP14,
    MMR_B64A_RACE_SCENE_STUB,
    MMR_B64A_OBJ_KIND1_RESET,
    MMR_B64A_OBJ_KIND36_RESET,
    MMR_B64A_OBJ_KIND51_RESET,
    MMR_B64A_OBJ_KIND51_DESTROY,
    MMR_B64A_OBJ_KIND61_RESET,
    MMR_B64A_OBJ_KIND62_RESET,
    MMR_B64A_OBJ_KIND65_RESET,
    MMR_B64A_OBJ_KIND67_RESET,
    MMR_B64A_OBJ_KIND32_SPEED_SET,
    MMR_B64A_OBJ_KIND32_SCROLL_OFF,
    MMR_B64A_COUNT
};
int mmr_b64a_run(const MmrGuest* g, uint32_t fn, uint32_t a0, uint32_t a1, uint32_t* v0);
/* Batch 65 65a: MenuSparkleDraw (FRONTEND.BIN) and CdStreamStop (EXE) call out; 1 = done, 0 = declined. GteScreenOffsetShift (EXE)
 * gets the control words 24 / 25 and gives back a0, a1, t0..t3. */
enum { MMR_B65A_MENU_SPARKLE_DRAW, MMR_B65A_CD_STREAM_STOP, MMR_B65A_GTE_SCREEN_OFFSET_SHIFT, MMR_B65A_COUNT };
int mmr_b65a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
int mmr_gte_screen_offset_shift(const MmrGuest* g, uint32_t x, uint32_t y, uint32_t ofx, uint32_t ofy, uint32_t regs[6]);
/* Batch 65 65b: per-racer reset, view camera and human racer control. 1 = done, 0 = declined. */
enum { MMR_B65B_RACER_RESET, MMR_B65B_RACE_VIEW_CAMERA, MMR_B65B_RACER_HUMAN_CONTROL, MMR_B65B_COUNT };
int mmr_b65b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 66 66a: frame period, disc wait and pad mode (EXE), entry of the front end (FRONTEND.BIN). 1 = done, 0 = declined. */
enum { MMR_B66A_FRAME_PERIOD_SET, MMR_B66A_CD_WAIT_IDLE, MMR_B66A_PAD_MAIN_MODE_SET, MMR_B66A_PLAYER_PAD_MAIN_MODE_SET, MMR_B66A_FRONTEND_ENTER, MMR_B66A_FRONTEND_STATE0_TICK, MMR_B66A_COUNT };
int mmr_b66a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 67 67a: the memory card functions of the main menu (FRONTEND.BIN). 1 = done, 0 = declined. */
enum { MMR_B67A_CARD_SYNC_RESULT, MMR_B67A_CARD_CHECK, MMR_B67A_SAVE_LOAD, MMR_B67A_SAVE_WRITE_NEW, MMR_B67A_SAVE_WRITE, MMR_B67A_CARD_FORMAT_SLOT, MMR_B67A_CARD_SLOT_POLL, MMR_B67A_CARD_BOOT_PROBE, MMR_B67A_COUNT };
int mmr_b67a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 67 67b: the screen between the menus and the race (PRERACE.BIN). 1 = done, 0 = declined. */
enum { MMR_B67B_PRERACE_LOAD_CHARACTER_SET, MMR_B67B_PRERACE_INIT, MMR_B67B_PRERACE_STATE0, MMR_B67B_PRERACE_STATE1, MMR_B67B_PRERACE_STATE2, MMR_B67B_PRERACE_STATE6, MMR_B67B_PRERACE_UPDATE, MMR_B67B_PRERACE_DRAW, MMR_B67B_COUNT };
int mmr_b67b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 68 68a: the rest of the memory card screens of the main menu (FRONTEND.BIN). 1 = done, 0 = declined. */
enum { MMR_B68A_CARD_SAVE_PROMPT_YES, MMR_B68A_CARD_LOAD_ONE_START, MMR_B68A_CARD_LOAD_ALL_START, MMR_B68A_LOAD_GAME_SCREEN_LEAVE, MMR_B68A_OVERWRITE_PROMPT_DRAW, MMR_B68A_CARD_SAVE_WORKER, MMR_B68A_CARD_LOAD_WORKER, MMR_B68A_COUNT };
int mmr_b68a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 68 68b: the frame of the main menu (FRONTEND.BIN). 1 = done, 0 = declined. */
enum { MMR_B68B_FRONTEND_OPEN_MEMOIRS, MMR_B68B_FRONTEND_PLAY_SHOWREEL, MMR_B68B_FRONTEND_STATE0_DRAW, MMR_B68B_FRONTEND_DRAW, MMR_B68B_FRONTEND_OVERLAY_TICK, MMR_B68B_FRONTEND_OVERLAY_APPLY, MMR_B68B_FRONTEND_START_MODE, MMR_B68B_FRONTEND_UPDATE, MMR_B68B_COUNT };
int mmr_b68b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 69 69a: the leave, confirm and frame functions of the circuit screen (TRACKSEL.BIN). 1 = done, 0 = declined. */
enum { MMR_B69A_TRACKSEL_EXIT, MMR_B69A_TRACKSEL_CONFIRM_CIRCUIT, MMR_B69A_TRACKSEL_PANEL_CONFIRM, MMR_B69A_TRACKSEL_UNLOCK_ANNOUNCE, MMR_B69A_TRACKSEL_GRID_INPUT_CB, MMR_B69A_TRACKSEL_INIT, MMR_B69A_TRACKSEL_UPDATE, MMR_B69A_TRACKSEL_DRAW, MMR_B69A_COUNT };
int mmr_b69a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 69 69b: leave, start and frame functions of TOURNSEL.BIN and CHARSEL.BIN. 1 = done, 0 = declined. */
enum { MMR_B69B_TOURNSEL_EXIT, MMR_B69B_TOURNSEL_CONTINUE, MMR_B69B_TOURNSEL_INIT, MMR_B69B_TOURNSEL_UPDATE, MMR_B69B_CHARSEL_LEAVE, MMR_B69B_CHARSEL_DRAW, MMR_B69B_CHARSEL_UPDATE, MMR_B69B_CHARSEL_INIT, MMR_B69B_COUNT };
int mmr_b69b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 70 70a: leave, select and frame of the memoirs screen and of the results menu. 1 = done, 0 = declined. */
enum { MMR_B70A_MEMOIRS_EXIT, MMR_B70A_MEMOIRS_SELECT, MMR_B70A_MEMOIRS_FRAME, MMR_B70A_MEMOIRS_UPDATE, MMR_B70A_RESULTS_LEAVE, MMR_B70A_RESULTS_DRAW, MMR_B70A_RESULTS_UPDATE,
       MMR_B70A_COUNT };
int mmr_b70a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 70 70b: the film player and the film states of INTRO.BIN and SCRIPT.BIN. 1 = done, 0 = declined. */
enum { MMR_B70B_INTRO_STATE4_LEAVE,
       MMR_B70B_INTRO_STATE4_DRAW,
       MMR_B70B_INTRO_DRAW,
       MMR_B70B_INTRO_UPDATE,
       MMR_B70B_INTRO_STATE2_LOGO,
       MMR_B70B_INTRO_STATE3_MOVIE,
       MMR_B70B_STR_PLAY,
       MMR_B70B_STR_OPEN,
       MMR_B70B_SCRIPT_STATE3_RETURN,
       MMR_B70B_SCRIPT_DRAW,
       MMR_B70B_SCRIPT_UPDATE,
       MMR_B70B_SCRIPT_STATE2_TICK,
       MMR_B70B_SCRIPT_STR_OPEN,
       MMR_B70B_COUNT };
int mmr_b70b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 71 71a: the race states of GAME.BIN and the results row of the EXE. 1 = done, 0 = declined. */
enum { MMR_B71A_STATE56_UPDATE, MMR_B71A_STATE56_ENTER, MMR_B71A_STATE1_ENTER, MMR_B71A_PLACE_ON_TRACK, MMR_B71A_SCENE_BUILD, MMR_B71A_PAUSE_MENU, MMR_B71A_RACE_UPDATE, MMR_B71A_RACE_DRAW, MMR_B71A_ROW_UPDATE, MMR_B71A_ROW_DRAW,
       MMR_B71A_COUNT };
int mmr_b71a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 71 71b: the overlay switch, boot, disc-list and frame-flip functions of the EXE. 1 = done, 0 = declined. */
enum { MMR_B71B_OVERLAY_REQUEST,
       MMR_B71B_SCRIPT_REQUEST,
       MMR_B71B_BOOT_STATE_TICK,
       MMR_B71B_OVERLAY_ADVANCE,
       MMR_B71B_FRAME_FLIP,
       MMR_B71B_CD_DIRECTORY_SCAN,
       MMR_B71B_CD_PATH_CACHE_BUILD,
       MMR_B71B_CD_BOOT,
       MMR_B71B_ENGINE_BOOT,
       MMR_B71B_COUNT };
int mmr_b71b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 72 72a: shared addresses, empty handlers and the MDEC spins. 1 = done, 0 = declined. */
enum { MMR_B72A_RESULTS_MENU_NOOP,
       MMR_B72A_PRERACE_DRAW_NONE,
       MMR_B72A_TRACKSEL_MDEC_DECODE_STEP,
       MMR_B72A_TOURNSEL_MDEC_DECODE_STEP,
       MMR_B72A_STR_TICK,
       MMR_B72A_SCRIPT_STR_TICK,
       MMR_B72A_TRACKSEL_GAME_OVER_DRAW,
       MMR_B72A_TRACKSEL_ROUND_INFO_DRAW,
       MMR_B72A_DCT_IN_CALLBACK,
       MMR_B72A_TRACKSEL_PORTRAIT_GREY,
       MMR_B72A_TRACKSEL_PAD_PORT_LABEL_DRAW,
       MMR_B72A_COUNT };
/* one pass of a wait loop of the original: charges its cycles, lets interrupts in with `resume` as the interrupted pc. NULL = the
 * functions that wait decline */
typedef void (*MmrB72aWaitPass)(uint32_t cycles, uint32_t resume, uint32_t sp);
extern MmrB72aWaitPass mmr_b72a_wait_pass;
extern uint32_t mmr_b72a_str_tries;
int mmr_b72a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0);
/* Batch 72 72b: functions that run inside an interrupt (CD tasks, MDEC output callbacks, memory card). 1 = done, 0 = declined.
 * `cycles`: the cost of a copy loop to charge on top of the row's credit. */
enum {
    MMR_B72B_CD_VOLUME_SET,
    MMR_B72B_XA_STOP,
    MMR_B72B_MUNG_TASK_START,
    MMR_B72B_MUNG_STREAM_BEGIN,
    MMR_B72B_MUNG_CD_COMPLETE,
    MMR_B72B_MUNG_BLOCK_SEQUENCER,
    MMR_B72B_MUNG_SECTOR_HANDLER3,
    MMR_B72B_CD_COMMAND_START,
    MMR_B72B_XA_START,
    MMR_B72B_XA_SECTOR_HANDLER,
    MMR_B72B_CD_POSITION_CHECK,
    MMR_B72B_CD_FILE_SECTOR_HANDLER,
    MMR_B72B_CD_TASK4_START,
    MMR_B72B_STR_OUT_DONE,
    MMR_B72B_STR_OUT_FLIP,
    MMR_B72B_SCRIPT_STR_OUT_DONE,
    MMR_B72B_SCRIPT_STR_OUT_FLIP,
    MMR_B72B_TOURNSEL_STRIP_DONE,
    MMR_B72B_TRACKSEL_STRIP_DONE,
    MMR_B72B_CARD_EVENT,
    MMR_B72B_CARD_SET_STATUS,
    MMR_B72B_CARD_SCAN_ADVANCE,
    MMR_B72B_COUNT
};
int mmr_b72b_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0, uint32_t* cycles);
/* Batch 73 73a: the film and picture decoder (libpress) of INTRO, TOURNSEL, SCRIPT and TRACKSEL. 1 = done, 0 = declined.
 * `fn`: the row of the function table. `cycles`: the instructions beyond the row's credit, on the path taken. */
enum { MMR_B73A_COUNT = 57 };
#define MMR_B73A_CREDIT_VLC_FILM 49u          /* the shortest path of each loop: what its row is credited */
#define MMR_B73A_CREDIT_VLC_PICTURE 48u
#define MMR_B73A_CREDIT_TABLE_BUILD 8u        /* only the start: the loops (278515 and more) are charged as they run */
int mmr_b73a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0, uint32_t* cycles);
/* Batch 74 74a: functions an option package also replaces (the adapters ask the option first). mmr_b74a_run: 1 = done,
 * 0 = declined; `cycles`: the instructions beyond the row's credit, on the path taken. */
enum {
    MMR_B74A_APPLY_TUNING,
    MMR_B74A_PLAYER_CHARACTER_OPEN,
    MMR_B74A_CHARACTER_OPEN,
    MMR_B74A_CIRCUIT_OPEN,
    MMR_B74A_CAMERA_PRESET_SELECT,
    MMR_B74A_COUNT
};
uint32_t mmr_b74a_fix_mul(uint32_t a, uint32_t b);
int mmr_b74a_run(const MmrGuest* g, const MmrCalls* k, uint32_t fn, uint32_t sp, const uint32_t a[4], uint32_t* v0, uint32_t* cycles);
#endif
