#include "tomba_archipelago_game.h"
#include "tomba_archipelago_client.h"

extern "C" {
#include "mod_plugins.h"
}

#include <cstdio>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace tomba_ap_game {
namespace {
    std::mutex g_mutex;                         // the launcher thread reads summary()
    std::map<std::string, std::string> g_slot_data;
    std::vector<int64_t> g_items;               // the server's item list, in order
    size_t g_checked = 0;                       // locations the server says are checked
}

std::vector<std::string> slot_data_keys() {
    return {
        "bell_warp", "keep_blackjack", "emulator", "optional_randomized",
        "bonus_chests_randomized", "cleared_event_rewards", "chick_amount",
        "deathlink", "god_mode", "entrance_randomization", "fast_motocross_retry",
        "world_version", "entrance_pairings",
    };
}

void reset_session() {
    std::lock_guard<std::mutex> lock{ g_mutex };
    g_slot_data.clear();
    g_items.clear();
    g_checked = 0;
}

// Takes the connection's events. The launcher calls summary() between frames
// of its own, so this also runs from there until the game starts (see
// summary()); after that, once per VBlank.
static void drain_events() {
    tombaap::Event e;
    while (tombaap::poll_event(e)) {
        std::lock_guard<std::mutex> lock{ g_mutex };
        switch (e.type) {
            case tombaap::EventType::ResetItems:
                g_items.clear();
                break;
            case tombaap::EventType::ItemReceived:
                if (e.index == g_items.size()) g_items.push_back(e.id);
                break;
            case tombaap::EventType::LocationChecked:
                g_checked++;
                break;
            case tombaap::EventType::SlotData:
                g_slot_data[e.key] = e.value;
                break;
            case tombaap::EventType::DeathReceived:
                break;
        }
    }
    tombaap::Message m;
    while (tombaap::poll_message(m)) {
        // Popups come in a later step; for now the lines go to the log.
        std::fprintf(stdout, "archipelago: %s\n", m.text.c_str());
    }
    std::fflush(stdout);
}

void on_vblank() {
    drain_events();
    if (!psx_mod_game_started()) return;
    // Items, checks, DeathLink and popups: step 3.
}

std::string summary() {
    if (!psx_mod_game_started()) drain_events();
    std::lock_guard<std::mutex> lock{ g_mutex };
    char buf[96];
    std::snprintf(buf, sizeof(buf), "%zu items received, %zu locations checked",
                  g_items.size(), g_checked);
    return buf;
}
}
