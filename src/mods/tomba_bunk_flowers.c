/* Bunk Flowers the Phoenix needs (Archipelago option bunk_flowers_required).
 *
 * The game checks the Bunk Flower count (item 0x42, 8009C44E) against 5 with
 *     lui  v0, 0x800A
 *     lbu  v0, -0x3BB2(v0)        9042C44E
 *     (nop | jr ra)
 *     sltiu rX, v0, 5             2C4X0005
 * in code loaded with the areas (seen at 800EC21C, 800EDB8C, and the Phoenix
 * area's 80132F04 / 80133050: The Phoenix's Favorite, The Master of the
 * Skies). tomba_bunk_flowers_apply(n) finds every such check in the area
 * code range and makes it compare with n instead. Emulation thread (vblank).
 *
 * The flight itself (The Master of the Skies, area 3) starts when a Bunk
 * Flower is used from the item menu by the bird, then takes 5 away:
 *     80129CC8 xori v0,item_in_use,0x42 / sltiu v1,v0,1
 *     80129CD0 beq  v1,zero,not_used          hook: bird_flower_used
 *     80129CE8 beq  v1(event 0x23),v0(FF),go  hook: bird_take_flowers
 *     80129CF0 jal  remove_item(0x42, 5)
 * With fewer required the item menu still refuses ("Not enough."), so the
 * bird gets up when Tomba, free and standing beside it, holding the required
 * count, presses Square (talk) - see bird_flower_used; fewer than 5 are not
 * taken away (remove_item subtracts 5 from the byte, which would wrap).
 * 2026-12-10: it used to take off on its own as soon as the count was held,
 * which with 0 required meant on room entry while Tomba was still walking
 * in from the Lava Caves (state 5) - the flight then never finished.
 */
#include "mod_plugins.h"
#include "cpu_state.h"
#include <stdint.h>

#define BUNK_COUNT 0x8009C44Eu
#define EVENT_FLIGHT 0x8009C12Fu /* event 0x23 The Master of the Skies */
#define REG_V1 3
#define REG_S1 17                   /* the bird actor in this routine */
#define TOMBA_STATE 0x800A539Cu     /* 1 = free */
#define TOMBA_X 0x800A53AAu
#define TOMBA_Y 0x800A53AEu
#define CUTSCENE_LOCK 0x8009BCA7u
#define PAD_HELD 0x8009C9D8u
#define PAD_SQUARE 0x8000u
#define ACTOR_X 0x12u
#define ACTOR_Y 0x16u
#define REACH_X 64
#define REACH_Y 96
#define BIRD_USED_TEST 0x80129CD0u
#define BIRD_USED_WORD 0x10600070u  /* beq v1,zero */
#define BIRD_XORI 0x80129CC8u
#define BIRD_XORI_WORD 0x38420042u
#define BIRD_TAKE_TEST 0x80129CE8u
#define BIRD_TAKE_WORD 0x10620057u  /* beq v1,v0 */
#define BIRD_TAKE_ID 0x80129CECu
#define BIRD_TAKE_ID_WORD 0x24040042u
#define BIRD_TAKE_AMOUNT 0x80129CF4u
#define BIRD_TAKE_AMOUNT_WORD 0x24050005u

static unsigned s_required = 5;

static int bird_code_here(void) {
    return psx_mod_read_word(BIRD_XORI) == BIRD_XORI_WORD &&
           psx_mod_read_word(BIRD_TAKE_ID) == BIRD_TAKE_ID_WORD &&
           psx_mod_read_word(BIRD_TAKE_AMOUNT) == BIRD_TAKE_AMOUNT_WORD;
}

static int tomba_beside_bird(const struct CPUState* cpu) {
    const uint32_t bird = cpu->gpr[REG_S1];
    if ((bird >> 24) != 0x80u) return 0;
    const int dx = (int16_t)psx_mod_read_half(bird + ACTOR_X) - (int16_t)psx_mod_read_half(TOMBA_X);
    const int dy = (int16_t)psx_mod_read_half(bird + ACTOR_Y) - (int16_t)psx_mod_read_half(TOMBA_Y);
    return dx >= -REACH_X && dx <= REACH_X && dy >= -REACH_Y && dy <= REACH_Y;
}

static void bird_flower_used(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (s_required >= 5 || !bird_code_here()) return;
    if (cpu->gpr[REG_V1]) return; /* a Bunk Flower used from the menu (5 held): vanilla */
    /* The item menu refuses a Bunk Flower below 5 ("Not enough."), so Square
     * by the bird stands in for it - only before the flight (event 0x23 not
     * cleared), with Tomba free (not walking in, no scene running). */
    cpu->gpr[REG_V1] = psx_mod_read_byte(EVENT_FLIGHT) != 0xFF &&
                       psx_mod_read_byte(BUNK_COUNT) >= s_required &&
                       psx_mod_read_byte(TOMBA_STATE) == 1 &&
                       psx_mod_read_byte(CUTSCENE_LOCK) == 0 &&
                       (psx_mod_read_half(PAD_HELD) & PAD_SQUARE) &&
                       tomba_beside_bird(cpu);
}

static void bird_take_flowers(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (s_required >= 5 || !bird_code_here() || psx_mod_read_byte(BUNK_COUNT) >= 5) return;
    cpu->gpr[REG_V1] = 0xFF; /* straight to the flight, nothing taken */
}

PSX_MOD_CONSTRUCTOR(tomba_register_bunk_flowers) {
    (void)psx_mod_register_instruction_plugin("tomba.archipelago", BIRD_USED_TEST, BIRD_USED_WORD,
                                              bird_flower_used);
    (void)psx_mod_register_instruction_plugin("tomba.archipelago", BIRD_TAKE_TEST, BIRD_TAKE_WORD,
                                              bird_take_flowers);
}

#define LBU_BUNK_FLOWERS 0x9042C44Eu
#define SCAN_START 0x800E0000u
#define SCAN_END 0x80140000u

static int is_count_compare(uint32_t w) {
    /* sltiu rt, v0, imm with imm 0..7 (5 originally, or an earlier patch) */
    return (w & 0xFFE0FFF8u) == 0x2C400000u;
}

void tomba_bunk_flowers_apply(unsigned required) {
    if (required > 5) required = 5;
    s_required = required;
    for (uint32_t a = SCAN_START; a < SCAN_END; a += 4) {
        if (psx_mod_read_word(a) != LBU_BUNK_FLOWERS) continue;
        for (uint32_t k = 4; k <= 8; k += 4) {
            const uint32_t w = psx_mod_read_word(a + k);
            if (!is_count_compare(w)) continue;
            if ((w & 0xFFFFu) != required)
                psx_mod_write_code_word(a + k, (w & 0xFFFF0000u) | required);
            break;
        }
    }
}

/* Debug: "bunk_apply N" sets the required count now (tests without a slot) */
#include <stdio.h>
#include <stdlib.h>
static int cmd_bunk_apply(const char* args, char* out, int cap) {
    const unsigned n = args && *args ? (unsigned)strtoul(args, NULL, 0) : 5;
    tomba_bunk_flowers_apply(n);
    snprintf(out, (size_t)cap, "bunk_apply %u", n);
    return 0;
}

PSX_MOD_CONSTRUCTOR(tomba_register_bunk_cmd) {
    (void)psx_mod_register_command("bunk_apply", cmd_bunk_apply);
}
