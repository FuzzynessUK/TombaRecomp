/* Leaf Butterfly spawn chance (Archipelago option leaf_butterfly_spawn_chance).
 *
 * Where a Leaf Butterfly can appear, the area code rolls for it:
 *     jal   80022570            rand
 *     andi  v0, v0, MASK        a butterfly when the bits are all 0
 *     bne   v0, zero, none
 * Forest of 100 Flowers (Dwarf Forest overlay): MASK 0x0F, 1 in 16, the bne
 * at 800EA300. Masakari Jungle: MASK 0x03, 1 in 4, the bne at 8012C668.
 * The hooks (before the bne) keep fewer of the bits: 0x03 one in 4, 0x01 one
 * in 2, 0 always. The other conditions (butterflies left to catch, how many
 * are out) stay. The area code is an overlay: each hook checks the code
 * around it first. Emulation thread.
 */
#include "mod_plugins.h"
#include "cpu_state.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define PLUGIN "tomba.archipelago"
#define REG_V0 2
#define JAL_RAND 0x0C00895Cu

#define FOREST_TEST 0x800EA300u
#define FOREST_TEST_WORD 0x1440000Au /* bne v0,zero */
#define FOREST_ANDI 0x800EA2FCu
#define FOREST_ANDI_WORD 0x3042000Fu /* andi v0,v0,0xF */
#define FOREST_JAL 0x800EA2F4u

#define JUNGLE_TEST 0x8012C668u
#define JUNGLE_TEST_WORD 0x14400015u /* bne v0,zero */
#define JUNGLE_ANDI 0x8012C664u
#define JUNGLE_ANDI_WORD 0x30420003u /* andi v0,v0,0x3 */
#define JUNGLE_JAL 0x8012C65Cu

int tomba_ap_butterfly_spawn_chance(void); /* tomba_archipelago_game.cpp: 0 vanilla, 1 one in 4, 2 one in 2, 3 always */

static int s_forced = -1; /* debug: "butterfly_spawn N" */
static unsigned s_rolls, s_spawns; /* debug: rolls seen, butterflies let through */

static int chance(void) { return s_forced >= 0 ? s_forced : tomba_ap_butterfly_spawn_chance(); }

/* Bits kept of the roll for a chance setting; vanilla_mask when vanilla or
 * when the setting is no better than the area's own. */
static uint32_t mask_for(int c, uint32_t vanilla_mask) {
    uint32_t m = c == 1 ? 0x03u : c == 2 ? 0x01u : c == 3 ? 0x00u : vanilla_mask;
    return m < vanilla_mask ? m : vanilla_mask;
}

static void roll(struct CPUState* cpu, uint32_t andi, uint32_t andi_word, uint32_t jal, uint32_t vanilla_mask) {
    if (psx_mod_read_word(andi) != andi_word || psx_mod_read_word(jal) != JAL_RAND) return;
    ++s_rolls;
    const int c = chance();
    if (c > 0) cpu->gpr[REG_V0] &= mask_for(c, vanilla_mask);
    s_spawns += cpu->gpr[REG_V0] == 0;
}

static void forest_roll(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    roll(cpu, FOREST_ANDI, FOREST_ANDI_WORD, FOREST_JAL, 0x0Fu);
}

static void jungle_roll(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    roll(cpu, JUNGLE_ANDI, JUNGLE_ANDI_WORD, JUNGLE_JAL, 0x03u);
}

static int cmd_butterfly_spawn(const char* args, char* out, int cap) {
    if (args && *args) s_forced = atoi(args);
    snprintf(out, (size_t)cap, "butterfly_spawn %d rolls=%u spawns=%u", s_forced, s_rolls, s_spawns);
    return 0;
}

PSX_MOD_CONSTRUCTOR(tomba_register_butterflies) {
    (void)psx_mod_register_instruction_plugin(PLUGIN, FOREST_TEST, FOREST_TEST_WORD, forest_roll);
    (void)psx_mod_register_instruction_plugin(PLUGIN, JUNGLE_TEST, JUNGLE_TEST_WORD, jungle_roll);
    (void)psx_mod_register_command("butterfly_spawn", cmd_butterfly_spawn);
}
