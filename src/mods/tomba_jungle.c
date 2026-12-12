/* Masakari Jungle mods.
 *
 * (A hook that replayed the bridge scene when swimming was learned first was
 * tried and removed: the river's rescue then started with Tomba swimming and
 * never ended, a softlock. Drown a Second Time is sent on reaching the river
 * instead, by the client.)
 */
#include "mod_plugins.h"
#include "cpu_state.h"
#include <stdint.h>

#define PLUGIN "tomba.archipelago"
#define REG_V1 3

/* The Coconut Tree's Bomb (an Archipelago check, picked up in Masakari Jungle).
 *
 * The pickup set-up (main code) keeps a Bomb (item 0x3C) only while I Need a
 * Bomb (event 0x69, 8009C175) is started:
 *     lbu   v1, -0x3E8B(v1)       9063C175
 *     beq   v1, zero, gone        10600015   not started
 *     addiu v0, zero, 0xFF
 *     beq   v1, v0, gone                     cleared
 * With a Bomb from Archipelago the Lumberjack's man takes it and clears the
 * event at once, and the client clears it when the rusty door is opened: the
 * tree's Bomb was then gone before it was ever picked up. While the client
 * says the check is still missing, cleared reads as started here, so the
 * Bomb is always there to be picked up. */
#define SITE_BOMB 0x80041254u
#define BEQ_V1_ZERO_GONE 0x10600015u
#define LBU_BOMB_EVENT 0x9063C175u

static volatile int s_coconut_missing;

void tomba_coconut_apply(int missing) { s_coconut_missing = missing; }

static void on_bomb_event(struct CPUState* cpu, uint32_t pc) {
    if (!s_coconut_missing) return;
    if (psx_mod_read_word(pc - 8) != LBU_BOMB_EVENT) return;
    if ((cpu->gpr[REG_V1] & 0xFFu) == 0xFFu) cpu->gpr[REG_V1] = 1;
}

PSX_MOD_CONSTRUCTOR(tomba_register_coconut) {
    (void)psx_mod_register_instruction_plugin(PLUGIN, SITE_BOMB, BEQ_V1_ZERO_GONE, on_bomb_event);
}
