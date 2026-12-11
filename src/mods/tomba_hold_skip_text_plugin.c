/* Hold X to Skip Text, with optional instant text (SCUS-94236).
 *
 * Tomba's text-box interpreter (the routine around 8002FAC8..800303FC) reads
 * the "newly pressed" pad word 1F8001FC, which the pad routine at 800223E0
 * computes once per frame as held & ~previous (held at 8009C9D8, active high,
 * Cross = 0x4000). A press during typing sets the box's wait (+0x20) to 1, so
 * the interpreter runs every remaining character in the same frame; a Cross
 * press at the end of a page turns the page.
 *
 * Hold X: while Cross is held, only those interpreter tests see a fresh Cross
 * press on every frame. The game's per-box button mask (1F8003C6) and its
 * page-turn lock (1F8001BA) still decide. Nothing else sees the press:
 * Tomba, menus and choices read the untouched word.
 *
 * Instant text (option, default on): the two typing tests always pass, so
 * each page is drawn in full on the frame it opens, whatever the box's mask.
 * Turning the page is still the player's (or Hold X's) job.
 */
#include "mod_plugins.h"
#include "cpu_state.h"
#include <string.h>

#define PKG "tomba.enhancement.hold-skip-text"
#define FEATURE "hold-skip-text"
#define PLUGIN "tomba.hold-skip-text"
#define PAD_HELD 0x8009C9D8u
#define PAD_CROSS 0x4000u

enum { REG_V0 = 2, REG_V1 = 3 };

typedef struct TextSite {
    uint32_t pc, instruction;
    int reg;    /* register that holds the newly-pressed buttons */
    int typing; /* a typing test: instant text forces it */
} TextSite;

static const TextSite sites[] = {
    { 0x8002FB6Cu, 0x00431024u, REG_V1, 1 }, /* and v0,v0,v1: typing, frame start */
    { 0x8003027Cu, 0x00431024u, REG_V1, 1 }, /* and v0,v0,v1: typing, after a glyph */
    { 0x80030324u, 0x00431024u, REG_V1, 0 }, /* and v0,v0,v1: press-to-close pages */
    { 0x80030368u, 0x00431024u, REG_V1, 0 }, /* and v0,v0,v1: timed pages */
    { 0x8003039Cu, 0x30424000u, REG_V0, 0 }, /* andi v0,v0,0x4000: page turn on X */
};

static int s_instant_text = 1;

static void text_site(struct CPUState* cpu, uint32_t pc) {
    for (unsigned i = 0; i < sizeof sites / sizeof *sites; ++i) {
        const TextSite* s = &sites[i];
        if (s->pc != pc)
            continue;
        if (s->typing && s_instant_text) {
            /* and v0,v0,v1 with both operands non-zero: the box's own
             * "button pressed" path sets wait = 1 and runs on. Both registers
             * are rewritten by the following instructions. */
            cpu->gpr[REG_V0] |= PAD_CROSS;
            cpu->gpr[REG_V1] |= PAD_CROSS;
        } else if (psx_mod_read_half(PAD_HELD) & PAD_CROSS) {
            cpu->gpr[s->reg] |= PAD_CROSS;
        }
        return;
    }
}

static void activate(void) {
    char value[8];
    s_instant_text = !(psx_mod_option_value(PKG, FEATURE, "instant-text",
                                            value, sizeof value) &&
                       strcmp(value, "false") == 0);
}

PSX_MOD_CONSTRUCTOR(tomba_register_hold_skip_text_plugin) {
    (void)psx_mod_register_activation_plugin(PLUGIN, activate);
    for (unsigned i = 0; i < sizeof sites / sizeof *sites; ++i)
        (void)psx_mod_register_instruction_plugin(
            PLUGIN, sites[i].pc, sites[i].instruction, text_site);
}
