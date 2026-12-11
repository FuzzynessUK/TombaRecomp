/* Masakari Jungle when swimming was learned without Charles' lesson (open
 * world clears "I Can't Swim..." (event 0x08) at the start).
 *
 * The jungle (area 10) keeps its own lesson stage in var 0x1D4 (8009C3E0):
 * 0 = bridge intact, 1 = bridge broken and Charles waiting for a drink,
 * 2..3 = lesson, 4 = done. In vanilla event 0x08 is cleared only by the lesson,
 * so 0x08 = FF always comes with stage 4. Two checks in the area code assume
 * that, and both go wrong when 0x08 is cleared first:
 *
 *  - Charles (the swimming monkey) deletes himself when 0x08 = FF. The bridge
 *    still breaks (it checks the stage only), nobody catches Tomba and the game
 *    stays in the cutscene lock: a softlock at the right end of the jungle.
 *        801278D0 lbu v1,event 0x08 / 801278D8 beq v1,v0(=FF),gone
 *    Hook: Charles reads 0x08 as not cleared until stage 4 (he still leaves
 *    at stage 4, so his rescue, drink and lesson run as in vanilla); see
 *    charles_test for the river.
 *
 *  - The river (sections 1 and 5) is water only at stage 4; before that its
 *    surface is solid and Tomba walks on it.
 *        800FE694 lbu v1,stage / 800FE69C bne v1,v0(=4),solid
 *    Hook: the river is water when 0x08 is cleared.
 *
 *
 *  - The cliff by the broken bridge leads down into the river (exit 1) only
 *    from stage 2 (the drink given); before that it is a wall, and open world
 *    expects swimming alone to get Tomba through.
 *        80115B10 lbu v0,stage / sltiu v0,v0,2 / 80115B1C bne v0,zero,no_exit
 *    Hook: the exit works when 0x08 is cleared.
 *
 *  - While Charles waits for his drink, his routine also holds Tomba at the
 *    cliff edge (x clamped to 3210; the exit needs 3211).
 *        801270FC slti v0,x,3211 / 80127100 bne v0,zero,skip / li v0,3210
 *    Hook: no clamp when 0x08 is cleared.
 *
 * All are vanilla whenever 0x08 = FF implies stage 4. The area code is an
 * overlay: the hooks check the surrounding instructions before acting. */
#include "mod_plugins.h"
#include "cpu_state.h"
#include <stdint.h>
#include <stdio.h>

#define PLUGIN "tomba.archipelago"
#define REG_V1 3

#define EVENT_SWIM 0x8009C114u  /* event 0x08 "I Can't Swim..." */
#define VAR_STAGE 0x8009C3E0u   /* var 0x1D4: jungle lesson stage */
#define AREA 0x8009BCC8u
#define SECTION 0x8009BCCAu
#define CLEARED 0xFFu
#define STAGE_DONE 4u

#define LBU_V1_EV08 0x9063C114u
#define LBU_V1_STAGE 0x9063C3E0u

#define CHARLES_TEST 0x801278D8u
#define CHARLES_TEST_WORD 0x10620006u /* beq v1,v0 */
#define CHARLES_LOAD 0x801278D0u
#define CHARLES_STAGE_LOAD 0x801278E4u

#define RIVER_TEST 0x800FE69Cu
#define RIVER_TEST_WORD 0x14620004u /* bne v1,v0 */
#define RIVER_LOAD 0x800FE694u
#define RIVER_FOUR 0x800FE698u

#define CLIFF_TEST 0x80115B1Cu
#define CLIFF_TEST_WORD 0x144000C0u /* bne v0,zero */
#define CLIFF_LOAD 0x80115B10u
#define CLIFF_LOAD_WORD 0x9042C3E0u /* lbu v0,stage */
#define CLIFF_LESS 0x80115B18u
#define CLIFF_LESS_WORD 0x2C420002u /* sltiu v0,v0,2 */

#define WALL_TEST 0x80127100u
#define WALL_TEST_WORD 0x14400003u /* bne v0,zero */
#define WALL_LESS 0x801270FCu
#define WALL_LESS_WORD 0x28420C8Bu /* slti v0,v0,3211 */
#define WALL_SET 0x80127104u
#define WALL_SET_WORD 0x24020C8Au /* addiu v0,zero,3210 */

static int s_off; /* debug: "masakari_swim off" */

static int in_jungle_swim_first(void) {
    return !s_off && psx_mod_read_byte(AREA) == 10 && psx_mod_read_byte(EVENT_SWIM) == CLEARED &&
           psx_mod_read_byte(VAR_STAGE) != STAGE_DONE;
}

/* Charles stays at the cliff (section 0: the rescue, then waiting for his
 * drink) and for the lesson itself (stages 2-3, after the drink). In the
 * river before the drink (stages 0-1) he leaves as before: his lesson there
 * would end at stage 4, where he is gone for good and the drink is lost. */
static void charles_test(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    const unsigned stage = psx_mod_read_byte(VAR_STAGE);
    if (in_jungle_swim_first() && (psx_mod_read_half(SECTION) == 0 || stage >= 2) && psx_mod_read_word(CHARLES_LOAD) == LBU_V1_EV08 &&
        psx_mod_read_word(CHARLES_STAGE_LOAD) == LBU_V1_STAGE && (cpu->gpr[REG_V1] & 0xFF) == CLEARED)
        cpu->gpr[REG_V1] = 1;
}

static void river_test(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (in_jungle_swim_first() && psx_mod_read_word(RIVER_LOAD) == LBU_V1_STAGE &&
        psx_mod_read_word(RIVER_FOUR) == 0x24020004u)
        cpu->gpr[REG_V1] = STAGE_DONE;
}

static void cliff_test(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (in_jungle_swim_first() && psx_mod_read_word(CLIFF_LOAD) == CLIFF_LOAD_WORD &&
        psx_mod_read_word(CLIFF_LESS) == CLIFF_LESS_WORD)
        cpu->gpr[2] = 0; /* v0: "stage below 2" -> no */
}

static void wall_test(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (in_jungle_swim_first() && psx_mod_read_word(WALL_LESS) == WALL_LESS_WORD &&
        psx_mod_read_word(WALL_SET) == WALL_SET_WORD)
        cpu->gpr[2] = 1; /* v0: "x below 3211" -> skip the clamp */
}

static int cmd_masakari_swim(const char* args, char* out, int cap) {
    s_off = args && args[0] == 'o' && args[1] == 'f';
    snprintf(out, (size_t)cap, "masakari swim hooks %s", s_off ? "off" : "on");
    return 0;
}

PSX_MOD_CONSTRUCTOR(tomba_register_masakari_swim) {
    (void)psx_mod_register_command("masakari_swim", cmd_masakari_swim);
    (void)psx_mod_register_instruction_plugin(PLUGIN, CHARLES_TEST, CHARLES_TEST_WORD, charles_test);
    (void)psx_mod_register_instruction_plugin(PLUGIN, RIVER_TEST, RIVER_TEST_WORD, river_test);
    (void)psx_mod_register_instruction_plugin(PLUGIN, CLIFF_TEST, CLIFF_TEST_WORD, cliff_test);
    (void)psx_mod_register_instruction_plugin(PLUGIN, WALL_TEST, WALL_TEST_WORD, wall_test);
}
