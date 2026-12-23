/* See tomba_ap_hooks.h. */
#include "tomba_ap_hooks.h"
#include <stddef.h>
#include <stdio.h>

#define AP_PLUGIN "tomba.archipelago"
#define SOLO_PLUGIN "tomba.solo-randomizer"
#define MAX_HOOKS 64

typedef struct {
    uint32_t key, expected;
    PSXModFunctionEntryCallback callback;
} Hook;

static Hook s_hooks[MAX_HOOKS];
static unsigned s_count;
static volatile unsigned s_forwarded, s_stood_down;   /* for tests: "ap_hooks" */

static uint32_t key_of(uint32_t address) { return address & 0x1FFFFFFFu; }

/* The Solo Randomizer's copy: the hook's own callback, unless the
 * Archipelago mod is on (its copy runs then) */
static void solo_forward(struct CPUState* cpu, uint32_t address) {
    if (tomba_ap_feature_active()) { ++s_stood_down; return; }
    ++s_forwarded;
    const uint32_t key = key_of(address), word = psx_mod_read_word(address);
    for (unsigned i = 0; i < s_count; ++i)
        if (s_hooks[i].key == key && s_hooks[i].expected == word) s_hooks[i].callback(cpu, address);
}

int tomba_ap_register_instruction(uint32_t address, uint32_t expected, PSXModFunctionEntryCallback callback) {
    int ok = psx_mod_register_instruction_plugin(AP_PLUGIN, address, expected, callback);
    if (s_count < MAX_HOOKS) {
        int first = 1;   /* one forwarder per address and word */
        for (unsigned i = 0; i < s_count; ++i)
            if (s_hooks[i].key == key_of(address) && s_hooks[i].expected == expected) first = 0;
        s_hooks[s_count].key = key_of(address);
        s_hooks[s_count].expected = expected;
        s_hooks[s_count].callback = callback;
        ++s_count;
        if (first) (void)psx_mod_register_instruction_plugin(SOLO_PLUGIN, address, expected, solo_forward);
    }
    return ok;
}

/* Debug: "ap_hooks" reports the hooks and how often the Solo Randomizer's
 * copies ran them (forwarded) or left them to the Archipelago mod */
static int cmd_ap_hooks(const char* args, char* out, int cap) {
    (void)args;
    snprintf(out, (size_t)cap, "hooks %u forwarded %u stood_down %u ap_on %d", s_count, s_forwarded, s_stood_down,
             tomba_ap_feature_active());
    return 0;
}

PSX_MOD_CONSTRUCTOR(tomba_register_ap_hooks_command) {
    (void)psx_mod_register_command("ap_hooks", cmd_ap_hooks);
}
