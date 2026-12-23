/* Chicks the 100 Year Old Man needs (Archipelago option chicks_required;
 * open world sends 0).
 *
 * Inside the Kokka Eggs: the hut's area code (village overlay, at 80134214
 * and 80134280) reads the Chick count (item 0x00, 8009C40C) and
 *     lbu   v1, -0x3BF4(v1)       9063C40C
 *     lui   at, 0x800A            3C01800A
 *     sb    v0, -0x4359(at)       A022BCA7
 *     slti  v0, v1, 4             28620004   +0x0C: under 4, still waiting
 *     ...
 *     addiu v0, zero, 4           24020004   +0x30
 *     beq   v1, v0, done          1062xxxx   +0x34: exactly 4, success
 * The old man runs this when he spawns, so it has to be right on that very
 * frame: an instruction hook on the slti makes a count of `required` or more
 * read as 4 there (and so at the beq). Patching the code from the vblank was
 * too late whenever the hut was the first room after an area load (the
 * overlay comes back from the disc unpatched): he threw Tomba out.
 */
#include "mod_plugins.h"
#include "tomba_ap_hooks.h"
#include "cpu_state.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define PLUGIN "tomba.archipelago"
#define REG_V1 3

#define LBU_CHICKS 0x9063C40Cu
#define SLTI_V0_V1_4 0x28620004u
#define ADDIU_V0_4 0x24020004u

static const uint32_t k_sites[] = { 0x80134214u, 0x80134280u }; /* the lbu */

static volatile unsigned s_required = 4;

void tomba_chicks_apply(unsigned required) { s_required = required > 4 ? 4 : required; }

static void on_compare(struct CPUState* cpu, uint32_t pc) {
    const unsigned required = s_required;
    if (required >= 4) return;
    if (psx_mod_read_word(pc - 0x0C) != LBU_CHICKS || psx_mod_read_word(pc + 0x24) != ADDIU_V0_4 ||
        (psx_mod_read_word(pc + 0x28) & 0xFFFF0000u) != 0x10620000u)
        return; /* not the hut's code */
    if ((cpu->gpr[REG_V1] & 0xFFu) >= required) cpu->gpr[REG_V1] = 4;
}

/* Debug: "chicks_apply N" sets the count (for tests without a slot) */
static int cmd_chicks_apply(const char* args, char* out, int cap) {
    unsigned n = args && *args ? (unsigned)strtoul(args, NULL, 0) : 4;
    tomba_chicks_apply(n);
    snprintf(out, (size_t)cap, "chicks_apply %u", s_required);
    return 0;
}

PSX_MOD_CONSTRUCTOR(tomba_register_chicks) {
    for (unsigned i = 0; i < sizeof(k_sites) / sizeof(k_sites[0]); ++i)
        (void)tomba_ap_register_instruction(k_sites[i] + 0x0C, SLTI_V0_V1_4, on_compare);
    (void)psx_mod_register_command("chicks_apply", cmd_chicks_apply);
}
