/* The Flower Tower (event 0xA4, Dwarf Forest) before the Forest of 100
 * Flowers is purified (8009C62B bit 0, set when its Evil Pig is caught).
 *
 * Using Flower Tears at the broken fountain runs a chain kept in
 * 8009C3E9: 1 tears used, 2 fountain fixed, 3/4 tower grown and found. The
 * dwarves (type 0x23) then wait for 5, which one more dwarf (type 0x2D,
 * handler 8011F30C) sets once the count reaches 4, before he speaks. That
 * dwarf deletes himself as the room loads unless the forest is purified:
 *        8011F360 lbu v0,8009C62B / andi v0,v0,1 / 8011F36C bne v0,zero,keep
 * In vanilla the Flower Tears come after the purification, so he is always
 * there. In the randomizer they can come first: he is gone, the count stays
 * at 4 and Tomba is held in front of the dwarves for good.
 * Hook: while the Flower Tower is not cleared he stays, purified or not.
 * Once it is cleared the purification decides, as in vanilla.
 * Rescue (saves made after he was already deleted): when the dwarves have
 * waited a second at the count of 4 with no 0x2D dwarf in the room, the
 * count is set to 5 for them, as he would have done. */
#include "mod_plugins.h"
#include "tomba_ap_hooks.h"
#include "cpu_state.h"
#include <stdint.h>
#include <stdio.h>

#define PLUGIN "tomba.archipelago"
#define REG_V0 2

#define AREA 0x8009BCC8u
#define EVENT_FLOWER_TOWER 0x8009C1B0u /* event 0xA4 */
#define CLEARED 0xFFu
#define DWARF_AREA 1u

#define KEEP_TEST 0x8011F36Cu
#define KEEP_TEST_WORD 0x14400004u /* bne v0,zero,keep */
#define KEEP_LOAD 0x8011F360u
#define KEEP_LOAD_WORD 0x9042C62Bu /* lbu v0,purification flags */
#define KEEP_MASK 0x8011F368u
#define KEEP_MASK_WORD 0x30420001u /* andi v0,v0,1 */

#define CHAIN 0x8009C3E9u
#define PURIFICATION 0x8009C62Bu
#define CHAIN_FOUND 4u
#define CHAIN_SPOKEN 5u
#define WAIT_LOAD 0x801389A4u
#define WAIT_LOAD_WORD 0x9042C3E9u /* lbu v0,chain */
#define WAIT_LESS 0x801389ACu
#define WAIT_LESS_WORD 0x2C420005u /* sltiu v0,v0,5 */
#define POOL 0x800A5970u
#define POOL_SLOTS 200u
#define SLOT_SIZE 0xD4u
#define DWARVES_TYPE 0x23u
#define DWARVES_WAIT_STEP 5u
#define SPEAKER_TYPE 0x2Du
#define RESCUE_FRAMES 60u

static int s_off; /* debug: "flower_tower off" */
static unsigned s_waited;

/* Called from the Archipelago client's vblank: the runtime keeps one vblank
 * plugin per package id and silently refuses a second, so registering this
 * under tomba.archipelago stopped the whole client (2026-12-09). */
void tomba_flower_tower_vblank(void) {
    if (s_off || !psx_mod_game_started() || psx_mod_read_byte(AREA) != DWARF_AREA ||
        psx_mod_read_byte(CHAIN) != CHAIN_FOUND || (psx_mod_read_byte(PURIFICATION) & 1) ||
        psx_mod_read_byte(EVENT_FLOWER_TOWER) == CLEARED ||
        psx_mod_read_word(WAIT_LOAD) != WAIT_LOAD_WORD || psx_mod_read_word(WAIT_LESS) != WAIT_LESS_WORD) {
        s_waited = 0;
        return;
    }
    int waiting = 0;
    for (uint32_t i = 0; i < POOL_SLOTS; ++i) {
        const uint32_t o = POOL + i * SLOT_SIZE;
        const uint8_t live = psx_mod_read_byte(o);
        if (live < 1 || live > 7 || psx_mod_read_byte(o + 1) != 1)
            continue;
        const uint8_t type = psx_mod_read_byte(o + 2);
        if (type == SPEAKER_TYPE) {
            s_waited = 0;
            return; /* he is here: he sets it himself */
        }
        if (type == DWARVES_TYPE && psx_mod_read_byte(o + 5) == DWARVES_WAIT_STEP)
            waiting = 1;
    }
    if (!waiting) {
        s_waited = 0;
        return;
    }
    if (++s_waited >= RESCUE_FRAMES) {
        psx_mod_write_byte(CHAIN, CHAIN_SPOKEN);
        s_waited = 0;
    }
}

static void keep_test(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (!s_off && psx_mod_read_byte(AREA) == DWARF_AREA &&
        psx_mod_read_byte(EVENT_FLOWER_TOWER) != CLEARED &&
        psx_mod_read_word(KEEP_LOAD) == KEEP_LOAD_WORD &&
        psx_mod_read_word(KEEP_MASK) == KEEP_MASK_WORD && cpu->gpr[REG_V0] == 0)
        cpu->gpr[REG_V0] = 1;
}

static int cmd_flower_tower(const char* args, char* out, int cap) {
    s_off = args && args[0] == 'o' && args[1] == 'f';
    snprintf(out, (size_t)cap, "flower tower hook %s", s_off ? "off" : "on");
    return 0;
}

PSX_MOD_CONSTRUCTOR(tomba_register_flower_tower) {
    (void)psx_mod_register_command("flower_tower", cmd_flower_tower);
    (void)tomba_ap_register_instruction(KEEP_TEST, KEEP_TEST_WORD, keep_test);
}
