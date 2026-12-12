/* Masakari Jungle's bridge scene with swimming already learned (open world).
 *
 * In the game the rope bridge breaks, Tomba falls in the river, Charles fishes
 * him out and teaches him to swim: the jungle stage (8009C3E0) goes 0 (bridge
 * intact), 1 (Drown a Second Time), 2-3 (the lesson), 4 (done) and I Can't
 * Swim (event 0x08, 8009C114) is cleared at the end.
 *
 * The scene's actor starts (jungle overlay, state 0 at 801278CC) with
 *     lui   v1, 0x800A            3C03800A
 *     lbu   v1, -0x3EEC(v1)       9063C114   I Can't Swim
 *     beq   v1, v0, finished      10620006   v0 = 0xFF: cleared
 *     addiu v0, zero, 4
 *     lui   v1, 0x800A            3C03800A
 *     lbu   v1, -0x3C20(v1)       9063C3E0   the stage
 *     bne   v1, v0, set_up ...                4: finished too
 * so with swimming cleared before the bridge (open world gives it at the
 * start) the actor is "finished" at once: the bridge breaks with no scene,
 * the stage stays 0, Drown a Second Time is never had and what follows the
 * lesson (the monkey) never comes. An instruction hook on the beq makes
 * swimming read as only started while the stage is under 4, so the scene
 * plays as in the game. Tomba himself still swims (his own code reads the
 * flag elsewhere).
 */
#include "mod_plugins.h"
#include "cpu_state.h"
#include <stdint.h>

#define PLUGIN "tomba.archipelago"
#define REG_V1 3

#define SITE 0x801278D8u
#define BEQ_V1_V0 0x10620006u
#define LUI_V1_800A 0x3C03800Au
#define LBU_SWIM 0x9063C114u
#define LBU_STAGE 0x9063C3E0u
#define JUNGLE_STAGE 0x8009C3E0u

static void on_swim_compare(struct CPUState* cpu, uint32_t pc) {
    if (psx_mod_read_word(pc - 4) != LBU_SWIM || psx_mod_read_word(pc - 8) != LUI_V1_800A ||
        psx_mod_read_word(pc + 12) != LBU_STAGE)
        return; /* not the jungle overlay */
    if ((cpu->gpr[REG_V1] & 0xFFu) == 0xFFu && psx_mod_read_byte(JUNGLE_STAGE) < 4) cpu->gpr[REG_V1] = 1;
}

PSX_MOD_CONSTRUCTOR(tomba_register_jungle) {
    (void)psx_mod_register_instruction_plugin(PLUGIN, SITE, BEQ_V1_V0, on_swim_compare);
}
