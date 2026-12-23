/* Instruction hooks of the Archipelago client's game changes (Chicks, Bunk
 * Flowers, the Green pig, item sprites...). The Solo Randomizer plays its
 * seeds through the same client, often with the Archipelago mod switched
 * off, and a mod's hooks only run while that mod is on. So each hook is
 * registered for both mods: as the Archipelago mod's, and as the Solo
 * Randomizer's through a forwarder that stands down while the Archipelago
 * mod is on (a hook never runs twice). Constructor time only. */
#ifndef TOMBA_AP_HOOKS_H
#define TOMBA_AP_HOOKS_H

#include "mod_plugins.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int tomba_ap_register_instruction(uint32_t address, uint32_t expected, PSXModFunctionEntryCallback callback);

/* tomba_archipelago.cpp: nonzero once the Archipelago mod has activated */
int tomba_ap_feature_active(void);

#ifdef __cplusplus
}
#endif

#endif
