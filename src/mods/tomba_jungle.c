/* Masakari Jungle and monkey mods.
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

/* A Hungry Monkey (event 0xA6, Village of All Beginnings) with the Animal Dash
 * given early (open world sets bit 0x40 of the ability word 8009BCEC).
 *
 * Once the event is cleared, the monkey's "still running?" test (village
 * overlay) keeps him only while Tomba can't dash yet:
 *     lw    v0, -0x4314(v0)       8C42BCEC   ability word
 *     nop
 *     andi  v0, v0, 0x40          30420040
 * The scene clears the event first, then waits and sets the dash bit as it
 * ends (stage 8009C225 0x0A -> 0x0B) and gives the controls back. With the
 * bit already set the monkey stopped right after the event cleared, the
 * scene never ended and Tomba was left with no controls. While the stage is
 * before 0x0B the bit reads as unset here; vanilla never has the bit then. */
#define SITE_MONKEY_DASH 0x80136AB8u
#define ANDI_V0_DASH 0x30420040u
#define LW_ABILITIES 0x8C42BCECu
#define MONKEY_STAGE 0x8009C225u
#define MONKEY_STAGE_TAUGHT 0x0Bu
#define REG_V0 2

static void on_monkey_dash(struct CPUState* cpu, uint32_t pc) {
    if (psx_mod_read_word(pc - 8) != LW_ABILITIES) return;   /* another area's code */
    if (psx_mod_read_byte(MONKEY_STAGE) < MONKEY_STAGE_TAUGHT) cpu->gpr[REG_V0] &= ~0x40u;
}

PSX_MOD_CONSTRUCTOR(tomba_register_monkey_dash) {
    (void)psx_mod_register_instruction_plugin(PLUGIN, SITE_MONKEY_DASH, ANDI_V0_DASH, on_monkey_dash);
}
