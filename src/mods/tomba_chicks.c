/* Chicks the 100 Year Old Man needs (Archipelago option chicks_required).
 *
 * Inside the Kokka Eggs: the hut's area code (village overlay, seen at
 * 80134214 and 80134280) reads the Chick count (item 0x00, 8009C40C) and
 *     lbu   v1, -0x3BF4(v1)       9063C40C
 *     lui   at, 0x800A            3C01800A
 *     sb    v0, -0x4359(at)       A022BCA7
 *     slti  v0, v1, 4             28620004   +0x0C: under 4, still waiting
 *     ...
 *     beq   v1, v0, done          1062xxxx   +0x34: exactly 4 (v0 = 4), success
 * tomba_chicks_apply(n) makes the first compare use n and the second one
 * always taken, so n or more Chicks clear it (the code is only reached with
 * at least n). Emulation thread (vblank).
 */
#include "mod_plugins.h"
#include <stdint.h>

#define LBU_CHICKS 0x9063C40Cu
#define SCAN_START 0x800E0000u
#define SCAN_END 0x80140000u

void tomba_chicks_apply(unsigned required) {
    if (required > 4) required = 4;
    for (uint32_t a = SCAN_START; a < SCAN_END; a += 4) {
        if (psx_mod_read_word(a) != LBU_CHICKS) continue;
        if (psx_mod_read_word(a + 4) != 0x3C01800Au || psx_mod_read_word(a + 8) != 0xA022BCA7u) continue;
        const uint32_t cmp = psx_mod_read_word(a + 0x0C);
        if ((cmp & 0xFFFFFFF8u) != 0x28620000u) continue;        /* slti v0, v1, 0..7 */
        const uint32_t eq = psx_mod_read_word(a + 0x34);
        const uint32_t set4 = psx_mod_read_word(a + 0x30);
        if (set4 != 0x24020004u) continue;                       /* addiu v0, zero, 4 */
        if ((eq & 0xFFFF0000u) != 0x10620000u && (eq & 0xFFFF0000u) != 0x10000000u) continue;
        if ((cmp & 0xFFFFu) != required) psx_mod_write_code_word(a + 0x0C, 0x28620000u | required);
        const uint32_t always = 0x10000000u | (eq & 0xFFFFu);  /* beq zero, zero */
        if (eq != always) psx_mod_write_code_word(a + 0x34, always);
    }
}

/* Debug: "chicks_apply N" runs the patch now (for tests without a slot) */
#include <stdio.h>
#include <stdlib.h>
static int cmd_chicks_apply(const char* args, char* out, int cap) {
    unsigned n = args && *args ? (unsigned)strtoul(args, NULL, 0) : 4;
    tomba_chicks_apply(n);
    snprintf(out, (size_t)cap, "chicks_apply %u", n);
    return 0;
}

PSX_MOD_CONSTRUCTOR(tomba_register_chicks) {
    (void)psx_mod_register_command("chicks_apply", cmd_chicks_apply);
}
