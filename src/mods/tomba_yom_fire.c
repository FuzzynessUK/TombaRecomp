/* The 1,000 Year Old Man gives nothing through the fire (Archipelago).
 *
 * He stands behind a fire in his room (Haunted Mansion overlay, actor type
 * 0x35) and runs a step program picked at spawn: fewer than 23 Magic Eggs
 * broken (8009C263) -> program 0 the first time, 1 after that (a reminder);
 * all eggs broken -> program 4, which clears "The 1,000 Year Old Man?"
 * (event 0x0B), clears "Break the Magic Egg" (0x39) and gives his key.
 *
 * Program 0 is reachable by talking to him through the fire, and its step
 * 4 is (op 10, 11): clear event 0x0B. The apworld hangs "Save the Old Man"
 * and the event's own check on that clear, so both went out before the
 * eggs (which need the Small Key) were done. Here that step becomes op 1
 * (wait, the same argument as frames) while an Archipelago game is on: the
 * first talk only starts "Break the Magic Egg", and 0x0B is cleared with the
 * eggs by program 4, as logic expects.
 *
 * If "Break the Magic Egg" was cleared without his help (the client does it
 * when The Haunted Mansion is cleared), he runs program 2, which hands over
 * the key without touching 0x0B. Op 22 (give the key) therefore clears 0x0B
 * too when it is still open, so the checks can't be lost. The client sees
 * the flag change and sends them.
 *
 * Hook: the op dispatch, sltiu v0,v1,27 with v1 = op, s0 = step pointer
 * (op, arg halves), s1 = the man. */
#include "mod_plugins.h"
#include "tomba_ap_hooks.h"
#include "cpu_state.h"
#include <stdint.h>

#define PLUGIN "tomba.archipelago"
#define REG_V1 3
#define REG_S0 16
#define REG_S1 17

#define SITE_YOM_OP_DISPATCH 0x8012A85Cu
#define SLTIU_V0_V1_27 0x2C62001Bu
#define LW_S0_PROGRAMS 0x8C300618u     /* 8012A848: lw s0,0x0618(at) (programs 80130618) */
#define LH_V1_S0 0x86030000u           /* 8012A854: lh v1,0(s0) */

#define YOM_TYPE 0x35u
#define OP_WAIT 1
#define OP_CLEAR_AND_WAIT 10
#define OP_GIVE_KEY 22
#define EVENT_FLAGS 0x8009C10Cu
#define EV_THE_1000_YEAR_OLD_MAN 0x0Bu
#define EV_BREAK_THE_MAGIC_EGG 0x39u
#define CLEARED 0xFFu

extern int tomba_ap_active(void);

static void on_yom_op(struct CPUState* cpu, uint32_t pc) {
    if (psx_mod_read_word(pc - 8) != LH_V1_S0 || psx_mod_read_word(pc - 20) != LW_S0_PROGRAMS)
        return;   /* another area's code at this address */
    uint32_t man = cpu->gpr[REG_S1];
    if (psx_mod_read_byte(man + 2) != YOM_TYPE || !tomba_ap_active()) return;

    uint32_t op = cpu->gpr[REG_V1];
    uint16_t arg = psx_mod_read_half(cpu->gpr[REG_S0] + 2);
    uint8_t old_man = psx_mod_read_byte(EVENT_FLAGS + EV_THE_1000_YEAR_OLD_MAN);
    if (op == OP_CLEAR_AND_WAIT && arg == EV_THE_1000_YEAR_OLD_MAN &&
        psx_mod_read_byte(EVENT_FLAGS + EV_BREAK_THE_MAGIC_EGG) != CLEARED &&
        psx_mod_read_half(man + 0xB4) == 0) {
        cpu->gpr[REG_V1] = OP_WAIT;   /* first talk: no clear yet */
    } else if (op == OP_GIVE_KEY && old_man != CLEARED &&
               psx_mod_read_byte(EVENT_FLAGS + EV_BREAK_THE_MAGIC_EGG) == CLEARED) {
        psx_mod_write_byte(EVENT_FLAGS + EV_THE_1000_YEAR_OLD_MAN, CLEARED);
    }
}

PSX_MOD_CONSTRUCTOR(tomba_register_yom_fire) {
    (void)tomba_ap_register_instruction(SITE_YOM_OP_DISPATCH, SLTIU_V0_V1_27, on_yom_op);
}
