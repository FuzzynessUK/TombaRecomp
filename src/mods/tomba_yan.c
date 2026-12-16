/* Yan keeps waiting in the Haunted Mansion's Trap Room (area 4, section 12)
 * until he has had his lunch.
 *
 * Take Out (event 0x97) is only handed in there: talking to Yan while Take
 * Out is started and Tomba holds Yan's Lunch Box (8009C4A6) clears it. But
 * the mansion overlay (X04.BIN) spawns him only while Hide and Go Seek
 * (0x07, 8009C113) is not 0 and 8009C333 is 0, lets him talk only while
 * 0x07 is exactly 1, and his first talk sets 8009C333 = 1 whatever is said:
 * he goes home to the Hidden Village, where talking to him clears 0x07.
 * In the game the Lunch Box always comes first; with Archipelago (or open
 * world) Tomba can meet Yan without it, and Take Out could never be done.
 *
 * While Take Out is started and the Lunch Box is held, the spawn and talk
 * tests read Yan as still hiding, so he is there and takes his lunch as in
 * the game. Once Take Out is cleared every test is the game's own again
 * (8009C333 is 1 by then, so he leaves). In any state the game can reach
 * in the usual order nothing changes. */
#include "mod_plugins.h"
#include "cpu_state.h"
#include <stdint.h>

#define PLUGIN "tomba.archipelago"
#define REG_V0 2
#define REG_V1 3
#define REG_S0 16

#define EVENT_TAKE_OUT 0x8009C1A3u      /* 8009C10C + 0x97 */
#define YANS_LUNCH_BOX 0x8009C4A6u      /* 8009C40C + 0x9A */

#define LBU_V0_HIDE_AND_SEEK 0x9042C113u   /* lbu v0, C113(v0) */
#define LBU_V1_HIDE_AND_SEEK 0x9063C113u   /* lbu v1, C113(v1) */
#define LBU_V0_YAN_GONE 0x9042C333u        /* lbu v0, C333(v0) */

static int yan_waits_for_lunch(void) {
    return psx_mod_read_byte(EVENT_TAKE_OUT) == 0x01u && psx_mod_read_byte(YANS_LUNCH_BOX) != 0;
}

/* Every site is in the mansion overlay: other areas load other code at these
 * addresses, so each callback checks the load it follows first. */
static int is_mansion(uint32_t at, uint32_t word) { return psx_mod_read_word(at) == word; }

/* Spawn (8012CFA4): 0x07 == 0 -> not spawned */
static void on_spawn_hide_and_seek(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (is_mansion(0x8012CFA8u, LBU_V0_HIDE_AND_SEEK) && yan_waits_for_lunch()) cpu->gpr[REG_V0] = 1;
}
/* Spawn: 8009C333 != 0 -> not spawned */
static void on_spawn_gone(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (is_mansion(0x8012CFD4u, LBU_V0_YAN_GONE) && yan_waits_for_lunch()) cpu->gpr[REG_V0] = 0;
}
/* Talk test (8012F3EC): 0x07 must be 1 (v0 holds the 1 compared with) */
static void on_talk_hide_and_seek(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (is_mansion(0x8012F418u, LBU_V1_HIDE_AND_SEEK) && yan_waits_for_lunch()) cpu->gpr[REG_V1] = cpu->gpr[REG_V0];
}
static void on_talk_gone(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (is_mansion(0x8012F42Cu, LBU_V0_YAN_GONE) && yan_waits_for_lunch()) cpu->gpr[REG_V0] = 0;
}
/* The same talk test in the second Yan routine (8012F5D4), compared with s0 */
static void on_talk2_hide_and_seek(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (is_mansion(0x8012F668u, LBU_V0_HIDE_AND_SEEK) && yan_waits_for_lunch()) cpu->gpr[REG_V0] = cpu->gpr[REG_S0];
}
static void on_talk2_gone(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (is_mansion(0x8012F67Cu, LBU_V0_YAN_GONE) && yan_waits_for_lunch()) cpu->gpr[REG_V0] = 0;
}

PSX_MOD_CONSTRUCTOR(tomba_register_yan) {
    (void)psx_mod_register_instruction_plugin(PLUGIN, 0x8012CFC8u, 0x10400006u, on_spawn_hide_and_seek); /* beq v0,zero */
    (void)psx_mod_register_instruction_plugin(PLUGIN, 0x8012CFDCu, 0x10400004u, on_spawn_gone);          /* beq v0,zero */
    (void)psx_mod_register_instruction_plugin(PLUGIN, 0x8012F420u, 0x1462000Bu, on_talk_hide_and_seek);  /* bne v1,v0 */
    (void)psx_mod_register_instruction_plugin(PLUGIN, 0x8012F434u, 0x14400006u, on_talk_gone);           /* bne v0,zero */
    (void)psx_mod_register_instruction_plugin(PLUGIN, 0x8012F670u, 0x14500012u, on_talk2_hide_and_seek); /* bne v0,s0 */
    (void)psx_mod_register_instruction_plugin(PLUGIN, 0x8012F684u, 0x1440000Du, on_talk2_gone);          /* bne v0,zero */
}
