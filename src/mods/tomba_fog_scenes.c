/* Camera scenes before Clear the Fog (event 0x02).
 *
 * The room state machine (800A38B8, mode at +3) runs scene cameras in mode
 * 6 (8002CD7C). When the camera is back, the game decides how to go on:
 *        8002CEB8 lbu v1,event 0x02 / 8002CEC0 bne v1,FF -> mode 1 (leave)
 *                                                / FF   -> mode 0 (play on)
 * Mode 1 takes the room's exit 0. Before the fog is cleared that is the
 * village's way of sending Tomba back at the start; everywhere else the fog
 * is always cleared first in vanilla. In the randomizer it can still be
 * open, and then every such scene throws Tomba out of the room:
 *  - a missed throw in an Evil Pig room (area 14): the camera follows the
 *    pig, then exit 0 = the Village of All Beginnings, instead of the pig
 *    getting up and the fight going on;
 *  - the red pig door appearing among the flowers in Dwarf Forest (1/4),
 *    and any other scene camera.
 * Fix: outside the village (area 0) the test reads the fog as cleared, so
 * the game plays on as it does in vanilla. Event 0x02 itself is untouched. */
#include "mod_plugins.h"
#include "tomba_ap_hooks.h"
#include "cpu_state.h"
#include <stdint.h>
#include <stdio.h>

#define PLUGIN "tomba.archipelago"
#define REG_V1 3

#define AREA 0x8009BCC8u
#define VILLAGE 0u
#define CLEARED 0xFFu

#define FOG_TEST 0x8002CEC0u
#define FOG_TEST_WORD 0x14620002u /* bne v1,v0 (v0 = FF) */
#define FOG_LOAD 0x8002CEB8u
#define FOG_LOAD_WORD 0x9063C10Eu /* lbu v1,event 0x02 */

static int s_off; /* debug: "fog_scenes off" */
static unsigned s_kept;

static void fog_test(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (s_off || psx_mod_read_byte(AREA) == VILLAGE || psx_mod_read_word(FOG_LOAD) != FOG_LOAD_WORD ||
        (cpu->gpr[REG_V1] & 0xFF) == CLEARED)
        return;
    cpu->gpr[REG_V1] = CLEARED;
    ++s_kept;
}

static int cmd_fog_scenes(const char* args, char* out, int cap) {
    if (args && args[0] == 'o') s_off = args[1] == 'f';
    snprintf(out, (size_t)cap, "fog scenes fix %s, kept %u", s_off ? "off" : "on", s_kept);
    return 0;
}

PSX_MOD_CONSTRUCTOR(tomba_register_fog_scenes) {
    (void)psx_mod_register_command("fog_scenes", cmd_fog_scenes);
    (void)tomba_ap_register_instruction(FOG_TEST, FOG_TEST_WORD, fog_test);
}
