/* The Green pig's door with the Lava Caves fire already out (open world gate
 * "Lava Caves Fire": the client sets bit 0x04 of the purification flags
 * 8009C62B at the start, and leaves Lava Caves, event 0x22, as it was).
 *
 * The Laughing Room (Haunted Mansion overlay) puts up his door only while
 * Tomba holds the Green Evil Pig Bag (item 0x28) and the fire is still in:
 *     lbu   v0, -0x3BCC(v0)        Green Evil Pig Bag amount (8009C434)
 *     beq   v0, zero, no_door
 *     ...
 *     lbu   v0, -0x39D5(v0)        9042C62B   purification flags
 *     nop
 *     andi  v0, v0, 0x4            30420004
 *     beq   v0, zero, door
 * In the game both happen together (catching him puts the fire out and
 * clears the event), so with the bit set early his door never came and
 * the boss was skipped. While Lava Caves is not cleared the fire reads as
 * still in here: the door is there until he is caught. Vanilla never has
 * the bit without the event, so it is not changed. */
#include "mod_plugins.h"
#include "tomba_ap_hooks.h"
#include "cpu_state.h"
#include <stdint.h>

#define PLUGIN "tomba.archipelago"
#define REG_V0 2

#define SITE_GREEN_PIG_DOOR 0x8011C290u
#define ANDI_V0_FIRE_OUT 0x30420004u
#define LBU_PURIFICATION 0x9042C62Bu
#define EVENT_LAVA_CAVES 0x8009C12Eu   /* 8009C10C + 0x22 */

static void on_green_pig_door(struct CPUState* cpu, uint32_t pc) {
    if (psx_mod_read_word(pc - 8) != LBU_PURIFICATION) return;   /* another area's code */
    if (psx_mod_read_byte(EVENT_LAVA_CAVES) != 0xFFu) cpu->gpr[REG_V0] &= ~0x04u;
}

PSX_MOD_CONSTRUCTOR(tomba_register_green_pig) {
    (void)tomba_ap_register_instruction(SITE_GREEN_PIG_DOOR, ANDI_V0_FIRE_OUT, on_green_pig_door);
}
