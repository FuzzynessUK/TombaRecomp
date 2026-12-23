/* Baron: Tomba's walk onto the dog ignores NPCs.
 *
 * When Baron is used, the dog lands beside Tomba and one step of its routine
 * (main EXE, s0 = Baron, s1 = Tomba) walks Tomba right one unit a frame until
 * he reaches the dog's x:
 *     80057E70 lhu v0,2(v1)        v1 = Tomba's position (+0x40)
 *     80057E78 addiu v0,v0,1
 *     80057E7C sh  v0,2(v1)        hook: baron_walk
 *     80057E94 slt v0,tomba_x,baron_x / bne -> keep walking
 * Tomba is locked for it, but NPC collision still runs: with a dwarf beside
 * him (area 2, overlay 80113370) he is pushed back one unit every frame, so
 * he never arrives and the game is stuck (user report 2026-12-10).
 *
 * The hook keeps the ground the walk has gained: if Tomba's x is at or behind
 * where the walk put him last frame (pushed back), he goes on from there.
 */
#include "mod_plugins.h"
#include "tomba_ap_hooks.h"
#include "cpu_state.h"
#include <stdint.h>

#define REG_V0 2
#define REG_V1 3
#define WALK_STORE 0x80057E7Cu
#define WALK_STORE_WORD 0xA4620002u /* sh v0,2(v1) */
#define PUSH_RANGE 16

static uint32_t s_pos;  /* Tomba's position struct the walk last moved */
static int s_last;      /* the x it put him at */
static int s_have;

static void baron_walk(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    const uint32_t pos = cpu->gpr[REG_V1];
    int x = (int16_t)(cpu->gpr[REG_V0] & 0xFFFFu);
    if (s_have && pos == s_pos && x <= s_last && s_last - x < PUSH_RANGE) {
        x = s_last + 1;
        cpu->gpr[REG_V0] = (uint32_t)(uint16_t)x;
    }
    s_pos = pos;
    s_last = x;
    s_have = 1;
}

PSX_MOD_CONSTRUCTOR(tomba_register_baron_walk) {
    (void)tomba_ap_register_instruction(WALK_STORE, WALK_STORE_WORD, baron_walk);
}
