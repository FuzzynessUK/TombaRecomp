/* Debug: "hook_sites" lists every instruction-hook address the Tomba mods
 * register, whatever is switched on. A hook in area (overlay) code only fires
 * in compiled code when its address is in game.toml's [recompiler]
 * mod_instruction_sites; devtools/offline/hook_sites_check.py compares the
 * two so a new hook can't be left out. */
#include "mod_plugins.h"
#include "mod_packages.h"
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>

namespace {
const char* const kPluginIds[] = {
    "psx.hd-textures", "psx.low-latency-audio", "tomba.all-items", "tomba.all-warps", "tomba.archipelago",
    "tomba.diagnostics", "tomba.diagnostics.osd", "tomba.event-helper", "tomba.fast-tomba",
    "tomba.hold-skip-text", "tomba.hybrid-controller", "tomba.seamless", "tomba.skip-fmv",
    "tomba.solo-randomizer", "tomba.warp-anywhere", "tomba.warp-debug", "tomba.widescreen",
    "tombi.low-input-latency",
};

// args: the first index to list (replies hold up to 90 addresses; the
// reply starts with how many there are in all)
int cmd_hook_sites(const char* args, char* out, int cap) {
    const unsigned first = args && *args ? (unsigned)std::strtoul(args, nullptr, 0) : 0;
    std::set<uint32_t> sites;
    for (const char* id : kPluginIds)
        for (const auto& h : PSXRecompV4::mod_instruction_hooks(id)) sites.insert(h.address | 0x80000000u);
    std::string s = std::to_string(sites.size()) + ":";
    unsigned i = 0, n = 0;
    for (uint32_t a : sites) {
        if (i++ < first || n >= 90) continue;
        char b[16];
        std::snprintf(b, sizeof b, " %08X", a);
        s += b;
        ++n;
    }
    std::snprintf(out, (size_t)cap, "%s", s.c_str());
    return 0;
}
}  // namespace

PSX_MOD_CONSTRUCTOR(tomba_register_hook_sites_command) {
    (void)psx_mod_register_command("hook_sites", cmd_hook_sites);
}
