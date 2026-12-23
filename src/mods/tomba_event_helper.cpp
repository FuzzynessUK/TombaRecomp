// tomba_event_helper.cpp -- Check Tracker (was the Event Helper): every event
// and every item location (chests; pickups, 1Ups and rewards as "items") in a
// window over the game, grouped by area, each kind shown or hidden by a tick
// box at the top, coloured by progress:
//   dark grey  event not found yet / location not reachable yet
//   white      found or reachable, but what it needs is not there yet
//   yellow     it can be completed / collected now
//   green      completed / collected
// Clicking one shows where it is and what it needs, each requirement marked
// met or not. The area Tomba is in is highlighted.
//
// A location is collected when the connected slot's server has it checked,
// or (no slot connected) when the game's own collected flag for it is set.
// With a slot, bonus chests are listed only when they are locations.
//
// The logic is the apworld's (tools/archipelago/gen_event_helper.py writes it
// into tomba_event_helper_data.inc) evaluated against the game's own memory:
// event flags, inventory and AP money, and the regions reachable through the
// doors. So it works the same in the normal game and in an Archipelago game
// (the client puts received items in the inventory).
//
// Access to a region: reachable through the doors from the start or from
// anywhere Tomba has provably been (the section he is in, every section seen
// this session, every region with an event found), so a door whose key the
// game took back (Big Key, Fuel Bar, ...) does not lock away what is behind
// it (an event the client set when the game started, an open-world gate, says
// nothing about where Tomba has been). With the entrance randomizer, the doors
// lead where the connected seed says. An area with no reachable region is marked "no access".
//
// F2 shows or hides it; F4 opens its settings, which apply live and are kept
// in event_helper.ini next to the executable. It is shown either in game, on
// the HUD layer with its own Dear ImGui context, taking the mouse (drag by the
// title, resize from the corner, scroll with the wheel), or popped out into a
// window of its own (another monitor, a stream capture): a second SDL window
// with its own GL and ImGui contexts, drawn on the main thread at vblank.
#include "mod_plugins.h"
#include "host_overlay.h"
#include "imgui.h"
#include "imgui_impl_opengl3.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>

#include <algorithm>
#include <atomic>
#include <cfloat>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

#include "tomba_event_helper_data.inc"

#ifndef PSX_NO_DEBUG_TOOLS
#include "../../psxrecomp/runtime/src/png_write.h"   // the popout's test readback (TOMBA_EVENT_HELPER_POPOUT_SHOT)
#endif

namespace {
using namespace teh;

// ---- game memory ----
constexpr uint32_t EVENT_FLAGS = 0x8009C10Cu;   // + id: 0 none, FF cleared, else found
constexpr uint32_t INVENTORY = 0x8009C40Cu;     // + item id: amount held
constexpr uint32_t AP_MONEY = 0x8009BCD4u;
constexpr uint32_t AREA = 0x8009BCC8u;
constexpr uint32_t SECTION = 0x8009BCCAu;

extern "C" int tomba_ap_door_pairings(uint8_t* out, int cap);   // tomba_archipelago_game.cpp
extern "C" int tomba_ap_forced_events(uint8_t* out, int cap);   // tomba_archipelago_game.cpp
extern "C" int tomba_ap_bunk_flowers_required(void);
extern "C" int tomba_ap_chicks_required(void);              // tomba_archipelago_game.cpp
extern "C" int tomba_ap_checked_locations(uint8_t* bits, int nbits);
extern "C" int tomba_ap_bonus_chests_randomized(void);
extern "C" int tomba_ap_butterflies_randomized(void);
extern "C" int tomba_ap_butterflies_required(void);

constexpr size_t kEventCount = sizeof kEvents / sizeof *kEvents;
constexpr size_t kRegionCount = sizeof kRegionNames / sizeof *kRegionNames;
constexpr size_t kAreaCount = sizeof kAreas / sizeof *kAreas;
constexpr size_t kLocationCount = sizeof kLocations / sizeof *kLocations;
constexpr int kMaxLocationId = 1024;

enum Status : uint8_t { ST_UNOBTAINED, ST_OBTAINED, ST_COMPLETABLE, ST_COMPLETED };

// What the rules are evaluated against: read on the game thread, used on the
// render thread.
struct GameView {
    bool started = false;
    uint8_t events[256] = {};
    uint8_t inventory[256] = {};
    uint32_t ap = 0;
    uint32_t abilities = 0;   // 8009BCEC (0x40 Animal Dash)
    uint8_t purified = 0;     // 8009C62B (0x04 Lava Caves fire out)
    uint8_t area = 0xFF;
    uint8_t section = 0xFF;
    uint8_t reach[kRegionCount] = {};
    uint8_t area_access[kListedAreas] = {};   // listed area -> a region of it is reachable
    uint8_t status[kEventCount] = {};
    uint8_t loc_status[kLocationCount] = {};
    uint8_t loc_listed[kLocationCount] = {};   // a location of this game (bonus chests: per slot)
    uint8_t loc_got[kLocationCount] = {};      // collected (server check or the game's flag)
};

std::mutex g_view_lock;
GameView g_view;

// Bunk Flowers the Phoenix needs: 5, or the connected slot's
// bunk_flowers_required (the client changes the game's check to match).
constexpr uint8_t BUNK_FLOWER = 0x42;
int g_bunk_required = 5;
// Chicks the 100 Year Old Man needs: 4, or the slot's chicks_required.
constexpr uint8_t CHICK = 0x00;
int g_chicks_required = 4;
// Leaf Butterflies the Charity Square hand-in needs: 29, or the slot's.
constexpr uint8_t LEAF_BUTTERFLY = 0x10;
int g_butterflies_required = 29;
bool g_butterflies_randomized = true;   // the 29 caught in the wild are checks

// How many of an item a rule asks for.
unsigned needed(const RuleNode& r) {
    unsigned n = r.b ? r.b : 1;
    if (r.a == BUNK_FLOWER && (unsigned)g_bunk_required < n) n = (unsigned)g_bunk_required;
    if (r.a == CHICK && (unsigned)g_chicks_required < n) n = (unsigned)g_chicks_required;
    if (r.a == LEAF_BUTTERFLY && (unsigned)g_butterflies_required < n) n = (unsigned)g_butterflies_required;
    return n;
}

bool eval(const GameView& v, uint16_t n) {
    const RuleNode& r = kRules[n];
    switch (r.op) {
    case OP_TRUE: return true;
    case OP_HAS: return v.inventory[r.a] >= needed(r);
    case OP_STARTED: return v.events[r.a] != 0;
    case OP_CLEARED: return v.events[r.a] == 0xFF;
    case OP_REGION: return r.a < kRegionCount && v.reach[r.a];
    case OP_AND:
        for (uint16_t i = 0; i < r.b; ++i)
            if (!eval(v, kRuleChildren[r.a + i])) return false;
        return true;
    case OP_OR:
        for (uint16_t i = 0; i < r.b; ++i)
            if (eval(v, kRuleChildren[r.a + i])) return true;
        return false;
    case OP_AP_K: return v.ap >= (uint32_t)r.a * 1000u;
    case OP_ABILITY: return (v.abilities & r.a) == r.a;
    case OP_PURIFIED: return (v.purified & r.a) == r.a;
    }
    return false;
}

// Game thread state behind the reachability.
uint8_t g_visited[0x20][0x20];                 // sections seen this session
std::vector<uint8_t> g_pairings;               // 5 bytes a randomized door
int g_pairings_age = 1 << 30;
uint8_t g_forced[256] = {};                     // events the client set at the start
int g_bonus_chests = -1;                        // slot's bonus_chests_randomized, -1 no slot

int section_region(uint8_t area, uint8_t section) {
    for (const SectionRegion& r : kSectionRegions)
        if (r.area == area && r.section == section) return r.region;
    return -1;
}

// Where a door leads: the seed's pairing if the doors are randomized.
uint16_t edge_target(const Edge& e) {
    if (e.door_area == 0xFF) return e.to;
    for (size_t i = 0; i + 5 <= g_pairings.size(); i += 5) {
        const uint8_t* p = &g_pairings[i];
        if (p[0] == e.door_area && p[1] == e.door_section && p[2] == e.door_entrance) {
            int r = section_region(p[3], p[4]);
            return r >= 0 ? (uint16_t)r : e.to;
        }
    }
    return e.to;
}

void compute(GameView& v) {
    std::fill(std::begin(v.reach), std::end(v.reach), 0);
    v.reach[kMenuRegion] = 1;
    // Where Tomba has been is reachable, whatever the doors' rules say now.
    int here = v.area < 0x20 && v.section < 0x20 ? section_region(v.area, v.section) : -1;
    if (here >= 0) v.reach[here] = 1;
    for (uint8_t a = 0; a < 0x20; ++a)
        for (uint8_t sct = 0; sct < 0x20; ++sct)
            if (g_visited[a][sct]) {
                int r = section_region(a, sct);
                if (r >= 0) v.reach[r] = 1;
            }
    // (not the events the client set when the game started: open world's
    // gates, the entrance randomizer's forced events). Only regions that are
    // a whole section: a region inside a section behind a rule (Underground
    // Maze Inner, past The Thief's Door) can have its events found from the
    // open part, so a found event there says nothing (user, 2026-12-13: The
    // Blue Fortune Teller found, inner maze shown open without Thief's Wire).
    // Cleared events only: many are found away from their region (Take Out,
    // Hidden Village, found without the Grapple; user, 2026-12-13).
    for (const EventRow& e : kEvents) {
        if (v.events[e.id] != 0xFF || g_forced[e.id]) continue;
        bool whole_section = false;
        for (const SectionRegion& r : kSectionRegions)
            if (r.region == e.region) { whole_section = true; break; }
        if (whole_section) v.reach[e.region] = 1;
    }
    uint16_t targets[sizeof kEdges / sizeof *kEdges];
    for (size_t i = 0; i < sizeof kEdges / sizeof *kEdges; ++i) targets[i] = edge_target(kEdges[i]);
    for (bool changed = true; changed;) {
        changed = false;
        for (size_t i = 0; i < sizeof kEdges / sizeof *kEdges; ++i) {
            const Edge& e = kEdges[i];
            if (v.reach[e.from] && !v.reach[targets[i]] && eval(v, e.rule)) {
                v.reach[targets[i]] = 1;
                changed = true;
            }
        }
    }
    std::fill(std::begin(v.area_access), std::end(v.area_access), 0);
    for (size_t r = 0; r < kRegionCount; ++r)
        if (v.reach[r] && kRegionArea[r] < kListedAreas) v.area_access[kRegionArea[r]] = 1;
    for (size_t i = 0; i < kEventCount; ++i) {
        uint8_t f = v.events[kEvents[i].id];
        v.status[i] = f == 0xFF ? ST_COMPLETED
                    : f == 0    ? ST_UNOBTAINED
                    : eval(v, kEvents[i].clear_rule) ? ST_COMPLETABLE : ST_OBTAINED;
    }
    for (size_t i = 0; i < kLocationCount; ++i) {
        const LocationRow& l = kLocations[i];
        v.loc_status[i] = v.loc_got[i]       ? ST_COMPLETED
                        : !v.reach[l.region] ? ST_UNOBTAINED
                        : eval(v, l.rule)    ? ST_COMPLETABLE : ST_OBTAINED;
    }
}

// ---- settings ----
struct Settings {
    bool visible = false;
    float x = 20, y = 60, w = 340, h = 520;
    float font_size = 18;
    float opacity = 0.80f;
    bool border = true;
    bool title = true;
    bool locked = false;
    bool show_events = true;
    bool show_chests = true;
    bool show_items = true;
    bool show_total = true;       // "Total done/total" at the top
    bool show_unobtained = true;
    bool show_completed = true;
    bool only_current_area = false;
    bool follow_area = true;      // scroll to the area Tomba enters
    bool counts = true;           // "done/total" next to each area
    bool mark_access = true;      // "no access" on areas that cannot be reached yet
    bool popout = false;          // in a window of its own instead of over the game
    bool pop_on_top = false;
    float pop_x = -1, pop_y = -1, pop_w = 380, pop_h = 680;
    ImVec4 col[4] = {
        {0.42f, 0.42f, 0.45f, 1.0f},   // unobtained
        {1.00f, 1.00f, 1.00f, 1.0f},   // obtained
        {1.00f, 0.86f, 0.25f, 1.0f},   // completable
        {0.35f, 0.90f, 0.40f, 1.0f},   // completed
    };
    ImVec4 area_col = {0.65f, 0.75f, 1.00f, 1.0f};
    ImVec4 current_area_col = {1.00f, 0.55f, 0.85f, 1.0f};
};

std::mutex g_settings_lock;   // settings are changed on the render thread (UI)
Settings g_s;                 // and the main thread (keys); both take the lock
std::atomic<bool> g_settings_open{false};
std::atomic<bool> g_dirty{false};        // g_s changed: save it (main thread, debounced)
std::atomic<bool> g_ui_changed{false};   // the UI's copy changed: merge it into g_s (render thread)
std::string g_ini_path;
std::string g_font_path;

const char* kColNames[4] = {"unobtained", "obtained", "completable", "completed"};

// The game folder: the exe's, or (Linux AppImage) the writable data folder
// AppRun runs the game from (the exe is inside the read-only image)
std::string exe_dir() {
    if (std::getenv("TOMBA_RECOMP_APPIMAGE_PATH")) {
        std::error_code ec;
        std::filesystem::path cwd = std::filesystem::current_path(ec);
        if (!ec) return cwd.string() + "/";
    }
    const char* base = SDL_GetBasePath();
    return base ? std::string(base) : std::string();
}

void parse_color(const char* text, ImVec4& c) {
    float r, g, b, a = 1.0f;
    if (std::sscanf(text, "%f,%f,%f,%f", &r, &g, &b, &a) >= 3) c = ImVec4(r, g, b, a);
}

void load_settings() {
    std::FILE* f = std::fopen(g_ini_path.c_str(), "r");
    if (!f) return;
    char line[256];
    Settings& s = g_s;
    while (std::fgets(line, sizeof line, f)) {
        char* eq = std::strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        const char* k = line;
        const char* val = eq + 1;
        auto b = [&] { return std::atoi(val) != 0; };
        auto fl = [&] { return (float)std::atof(val); };
        if (!std::strcmp(k, "visible")) s.visible = b();
        else if (!std::strcmp(k, "x")) s.x = fl();
        else if (!std::strcmp(k, "y")) s.y = fl();
        else if (!std::strcmp(k, "w")) s.w = fl();
        else if (!std::strcmp(k, "h")) s.h = fl();
        else if (!std::strcmp(k, "font_size")) s.font_size = std::clamp(fl(), 10.0f, 48.0f);
        else if (!std::strcmp(k, "opacity")) s.opacity = std::clamp(fl(), 0.0f, 1.0f);
        else if (!std::strcmp(k, "border")) s.border = b();
        else if (!std::strcmp(k, "title")) s.title = b();
        else if (!std::strcmp(k, "locked")) s.locked = b();
        else if (!std::strcmp(k, "show_events")) s.show_events = b();
        else if (!std::strcmp(k, "show_chests")) s.show_chests = b();
        else if (!std::strcmp(k, "show_items")) s.show_items = b();
        else if (!std::strcmp(k, "show_total")) s.show_total = b();
        else if (!std::strcmp(k, "show_unobtained")) s.show_unobtained = b();
        else if (!std::strcmp(k, "show_completed")) s.show_completed = b();
        else if (!std::strcmp(k, "only_current_area")) s.only_current_area = b();
        else if (!std::strcmp(k, "follow_area")) s.follow_area = b();
        else if (!std::strcmp(k, "counts")) s.counts = b();
        else if (!std::strcmp(k, "mark_access")) s.mark_access = b();
        else if (!std::strcmp(k, "popout")) s.popout = b();
        else if (!std::strcmp(k, "popout_on_top")) s.pop_on_top = b();
        else if (!std::strcmp(k, "popout_x")) s.pop_x = fl();
        else if (!std::strcmp(k, "popout_y")) s.pop_y = fl();
        else if (!std::strcmp(k, "popout_w")) s.pop_w = std::max(fl(), 160.0f);
        else if (!std::strcmp(k, "popout_h")) s.pop_h = std::max(fl(), 160.0f);
        else if (!std::strcmp(k, "area_color")) parse_color(val, s.area_col);
        else if (!std::strcmp(k, "current_area_color")) parse_color(val, s.current_area_col);
        else
            for (int i = 0; i < 4; ++i)
                if (!std::strncmp(k, "color_", 6) && !std::strcmp(k + 6, kColNames[i])) parse_color(val, s.col[i]);
    }
    std::fclose(f);
}

void save_settings(const Settings& s) {
    std::FILE* f = std::fopen(g_ini_path.c_str(), "w");
    if (!f) return;
    std::fprintf(f, "# Tomba Check Tracker (F2 show/hide, F4 settings)\n");
    std::fprintf(f, "show_events=%d\nshow_chests=%d\nshow_items=%d\nshow_total=%d\n", s.show_events,
                 s.show_chests, s.show_items, s.show_total);
    std::fprintf(f, "visible=%d\nx=%.0f\ny=%.0f\nw=%.0f\nh=%.0f\n", s.visible, s.x, s.y, s.w, s.h);
    std::fprintf(f, "font_size=%.0f\nopacity=%.2f\nborder=%d\ntitle=%d\nlocked=%d\n", s.font_size, s.opacity,
                 s.border, s.title, s.locked);
    std::fprintf(f, "show_unobtained=%d\nshow_completed=%d\nonly_current_area=%d\nfollow_area=%d\ncounts=%d\n",
                 s.show_unobtained, s.show_completed, s.only_current_area, s.follow_area, s.counts);
    std::fprintf(f, "mark_access=%d\n", s.mark_access);
    std::fprintf(f, "popout=%d\npopout_on_top=%d\npopout_x=%.0f\npopout_y=%.0f\npopout_w=%.0f\npopout_h=%.0f\n",
                 s.popout, s.pop_on_top, s.pop_x, s.pop_y, s.pop_w, s.pop_h);
    auto c = [&](const char* k, const ImVec4& v) {
        std::fprintf(f, "%s=%.3f,%.3f,%.3f,%.3f\n", k, v.x, v.y, v.z, v.w);
    };
    for (int i = 0; i < 4; ++i) c((std::string("color_") + kColNames[i]).c_str(), s.col[i]);
    c("area_color", s.area_col);
    c("current_area_color", s.current_area_col);
    std::fclose(f);
}

// ---- input (main thread) -> ImGui (render thread) ----
struct InputEvent {
    enum Kind { MOVE, BUTTON, WHEEL, KEY, TEXT } kind;
    float x = 0, y = 0;
    int button = 0;
    bool down = false;
    ImGuiKey key = ImGuiKey_None;
    char text[32] = {};
};
std::mutex g_input_lock;
std::vector<InputEvent> g_input;       // the in-game surface (render thread)
std::vector<InputEvent> g_pop_input;   // the popout window (main thread)
std::atomic<bool> g_want_mouse{false};
std::atomic<bool> g_want_keyboard{false};
std::atomic<bool> g_active{false};   // anything drawn: helper shown or settings open
std::atomic<SDL_WindowID> g_pop_id{0};

ImGuiKey imgui_key(SDL_Keycode k) {
    switch (k) {
    case SDLK_TAB: return ImGuiKey_Tab;
    case SDLK_LEFT: return ImGuiKey_LeftArrow;
    case SDLK_RIGHT: return ImGuiKey_RightArrow;
    case SDLK_UP: return ImGuiKey_UpArrow;
    case SDLK_DOWN: return ImGuiKey_DownArrow;
    case SDLK_HOME: return ImGuiKey_Home;
    case SDLK_END: return ImGuiKey_End;
    case SDLK_DELETE: return ImGuiKey_Delete;
    case SDLK_BACKSPACE: return ImGuiKey_Backspace;
    case SDLK_RETURN: case SDLK_KP_ENTER: return ImGuiKey_Enter;
    case SDLK_ESCAPE: return ImGuiKey_Escape;
    default: return ImGuiKey_None;
    }
}

// Window points -> drawable pixels (high-DPI windows differ).
void to_pixels(SDL_WindowID id, float& x, float& y) {
    SDL_Window* w = SDL_GetWindowFromID(id);
    if (!w) return;
    int ww = 0, wh = 0, pw = 0, ph = 0;
    SDL_GetWindowSize(w, &ww, &wh);
    SDL_GetWindowSizeInPixels(w, &pw, &ph);
    if (ww > 0 && wh > 0) {
        x *= (float)pw / (float)ww;
        y *= (float)ph / (float)wh;
    }
}

void push_input(const InputEvent& e, bool popout = false) {
    std::lock_guard<std::mutex> lk(g_input_lock);
    std::vector<InputEvent>& q = popout ? g_pop_input : g_input;
    if (q.size() < 512) q.push_back(e);
}

SDL_WindowID event_window(const SDL_Event& e) {
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP: return e.key.windowID;
    case SDL_EVENT_TEXT_INPUT: return e.text.windowID;
    case SDL_EVENT_MOUSE_MOTION: return e.motion.windowID;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: return e.button.windowID;
    case SDL_EVENT_MOUSE_WHEEL: return e.wheel.windowID;
    default:
        if (e.type >= SDL_EVENT_WINDOW_FIRST && e.type <= SDL_EVENT_WINDOW_LAST) return e.window.windowID;
        return 0;
    }
}

std::atomic<bool> g_pop_close{false};   // the popout's close button: back in game

// Events for the popout window: all of them are its own (the game never sees
// them, so typing or clicking there moves nothing in game).
int popout_event(const SDL_Event& e) {
    switch (e.type) {
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED: g_pop_close = true; return 1;
    case SDL_EVENT_MOUSE_MOTION: {
        InputEvent ie{InputEvent::MOVE};
        ie.x = e.motion.x; ie.y = e.motion.y;
        to_pixels(e.motion.windowID, ie.x, ie.y);
        push_input(ie, true);
        return 1;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: {
        InputEvent ie{InputEvent::BUTTON};
        ie.x = e.button.x; ie.y = e.button.y;
        to_pixels(e.button.windowID, ie.x, ie.y);
        ie.button = e.button.button == SDL_BUTTON_LEFT ? 0 : e.button.button == SDL_BUTTON_RIGHT ? 1 : 2;
        ie.down = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        push_input(ie, true);
        return 1;
    }
    case SDL_EVENT_MOUSE_WHEEL: {
        InputEvent ie{InputEvent::WHEEL};
        ie.x = e.wheel.x; ie.y = e.wheel.y;
        push_input(ie, true);
        return 1;
    }
    default:
        return 1;
    }
}


void toggle_visible() {
    std::lock_guard<std::mutex> lk(g_settings_lock);
    g_s.visible = !g_s.visible;
    g_dirty = true;
}

int input_sink(const void* p, void*) {
    const SDL_Event& e = *static_cast<const SDL_Event*>(p);
    const SDL_WindowID pop = g_pop_id;
    const SDL_WindowID win = event_window(e);
    if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && (e.key.key == SDLK_F2 || e.key.key == SDLK_F4)) {
        // From either window.
    } else if (pop && win == pop) {
        return popout_event(e);
    } else if (pop && e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        // SDL quits only when the last window closes: closing the game's
        // window with the popout open must still end the game.
        SDL_Event quit;
        SDL_zero(quit);
        quit.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&quit);
        return 0;
    }
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN:
        if (!e.key.repeat && e.key.key == SDLK_F2) { toggle_visible(); return 1; }
        if (!e.key.repeat && e.key.key == SDLK_F4) { g_settings_open = !g_settings_open; return 1; }
        [[fallthrough]];
    case SDL_EVENT_KEY_UP: {
        if (!g_want_keyboard) return 0;
        InputEvent ie{InputEvent::KEY};
        ie.key = imgui_key(e.key.key);
        ie.down = e.type == SDL_EVENT_KEY_DOWN;
        if (ie.key != ImGuiKey_None) push_input(ie);
        return 1;
    }
    case SDL_EVENT_TEXT_INPUT: {
        if (!g_want_keyboard) return 0;
        InputEvent ie{InputEvent::TEXT};
        std::snprintf(ie.text, sizeof ie.text, "%s", e.text.text);
        push_input(ie);
        return 1;
    }
    case SDL_EVENT_MOUSE_MOTION: {
        if (!g_active) return 0;
        InputEvent ie{InputEvent::MOVE};
        ie.x = e.motion.x;
        ie.y = e.motion.y;
        to_pixels(e.motion.windowID, ie.x, ie.y);
        push_input(ie);
        return 0;   // the game may still want it (mouse peripheral)
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        if (!g_active) return 0;
        InputEvent ie{InputEvent::BUTTON};
        ie.x = e.button.x;
        ie.y = e.button.y;
        to_pixels(e.button.windowID, ie.x, ie.y);
        ie.button = e.button.button == SDL_BUTTON_LEFT ? 0 : e.button.button == SDL_BUTTON_RIGHT ? 1 : 2;
        ie.down = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        push_input(ie);
        // A release always reaches ImGui; a press is the game's unless over our windows.
        return ie.down ? (g_want_mouse ? 1 : 0) : 0;
    }
    case SDL_EVENT_MOUSE_WHEEL: {
        if (!g_active) return 0;
        // Its position first: ImGui scrolls what is under the pointer, which
        // may have just arrived there.
        InputEvent at{InputEvent::MOVE};
        at.x = e.wheel.mouse_x;
        at.y = e.wheel.mouse_y;
        to_pixels(e.wheel.windowID, at.x, at.y);
        push_input(at);
        InputEvent ie{InputEvent::WHEEL};
        ie.x = e.wheel.x;
        ie.y = e.wheel.y;
        push_input(ie);
        return g_want_mouse ? 1 : 0;
    }
    default:
        return 0;
    }
}

// ---- drawing (render thread) ----
ImGuiContext* g_ctx = nullptr;
SDL_GLContext g_gl = nullptr;
bool g_gl_ready = false;
float g_font_built = 0;
uint64_t g_last_ticks = 0;
int g_selected = -1;            // event index shown in the details window
int g_selected_loc = -1;        // or location index

// What each surface (in game, popout) remembers between frames.
struct ListState {
    uint8_t last_area = 0xFF;
    bool scroll_to_area = false;
    bool reset_open = false;   // Tomba changed area: open his, close the rest
};

// The area Tomba is listed under: by the region of his section (the places
// listed on their own: Lava Caves, Trick Village, ...), else by game area.
uint8_t listed_area_here(const GameView& v) {
    if (v.area >= 0x20) return 0xFF;
    int r = v.section < 0x20 ? section_region(v.area, v.section) : -1;
    return r >= 0 ? kRegionArea[r] : kAreaAlias[v.area];
}
ListState g_hud_list, g_pop_list;
ImVec2 g_last_pos, g_last_size;

void build_font(float size, bool backend_ready) {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();
    ImFontConfig cfg;
    cfg.OversampleH = 2;
    if (!g_font_path.empty() && SDL_GetPathInfo(g_font_path.c_str(), nullptr))
        io.Fonts->AddFontFromFileTTF(g_font_path.c_str(), size, &cfg);
    else {
        cfg.SizePixels = size;
        io.Fonts->AddFontDefault(&cfg);
    }
    io.Fonts->Build();
    if (backend_ready) {
        ImGui_ImplOpenGL3_DestroyFontsTexture();
        ImGui_ImplOpenGL3_CreateFontsTexture();
    }
}

bool ensure_context(float font_size) {
    SDL_GLContext gl = SDL_GL_GetCurrentContext();
    if (g_ctx && gl != g_gl) {
        // A new GL context (a new session): the old one's objects are gone.
        ImGui::SetCurrentContext(g_ctx);
        ImGui::GetIO().BackendRendererUserData = nullptr;
        ImGui::GetIO().BackendRendererName = nullptr;
        ImGui::GetIO().BackendFlags = 0;
        ImGui::DestroyContext(g_ctx);
        g_ctx = nullptr;
        g_gl_ready = false;
    }
    if (!g_ctx) {
        g_ctx = ImGui::CreateContext();
        ImGui::SetCurrentContext(g_ctx);
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.ConfigWindowsMoveFromTitleBarOnly = true;
        g_gl = gl;
        g_font_built = 0;
    }
    ImGui::SetCurrentContext(g_ctx);
    if (g_font_built != font_size) {
        build_font(font_size, g_gl_ready);
        g_font_built = font_size;
    }
    if (!g_gl_ready) g_gl_ready = ImGui_ImplOpenGL3_Init(nullptr);
    return g_gl_ready;
}

void feed_input(bool popout = false) {
    std::vector<InputEvent> events;
    {
        std::lock_guard<std::mutex> lk(g_input_lock);
        events.swap(popout ? g_pop_input : g_input);
    }
    ImGuiIO& io = ImGui::GetIO();
    for (const InputEvent& e : events) {
        switch (e.kind) {
        case InputEvent::MOVE: io.AddMousePosEvent(e.x, e.y); break;
        case InputEvent::BUTTON:
            io.AddMousePosEvent(e.x, e.y);
            io.AddMouseButtonEvent(e.button, e.down);
            break;
        case InputEvent::WHEEL: io.AddMouseWheelEvent(e.x, e.y); break;
        case InputEvent::KEY: io.AddKeyEvent(e.key, e.down); break;
        case InputEvent::TEXT: io.AddInputCharactersUTF8(e.text); break;
        }
    }
}

ImU32 col32(const ImVec4& c) { return ImGui::ColorConvertFloat4ToU32(c); }

const char* item_name(uint16_t id) {
    for (const ItemName& n : kItemNames)
        if (n.id == id) return n.name;
    return "?";
}

const char* event_name(uint16_t id) {
    for (const EventRow& e : kEvents)
        if (e.id == id) return e.name;
    return "?";
}

const char* area_name(uint8_t id) {
    for (const AreaRow& a : kAreas)
        if (a.id == id) return a.name;
    return "Other";
}

// One requirement line per leaf, marked met (green) or not (red); "one of"
// groups are indented.
void draw_rule(const GameView& v, uint16_t n, int self_event, int depth) {
    const RuleNode& r = kRules[n];
    if (r.op == OP_AND) {
        for (uint16_t i = 0; i < r.b; ++i) draw_rule(v, kRuleChildren[r.a + i], self_event, depth);
        return;
    }
    if (r.op == OP_STARTED && r.a == self_event) return;   // "the event is found": implied
    const bool met = eval(v, n);
    const ImVec4 mark = met ? ImVec4(0.35f, 0.90f, 0.40f, 1) : ImVec4(1.0f, 0.40f, 0.40f, 1);
    ImGui::Indent(12.0f * (float)(depth + 1));
    ImGui::TextColored(mark, met ? "+" : "-");
    ImGui::SameLine();
    char buf[200];
    switch (r.op) {
    case OP_TRUE: std::snprintf(buf, sizeof buf, "Nothing more"); break;
    case OP_HAS:
        if (needed(r) == 0) std::snprintf(buf, sizeof buf, "No %s needed", item_name(r.a));
        else if (needed(r) > 1) std::snprintf(buf, sizeof buf, "Have %s x%u", item_name(r.a), needed(r));
        else std::snprintf(buf, sizeof buf, "Have %s", item_name(r.a));
        break;
    case OP_STARTED: std::snprintf(buf, sizeof buf, "Find \"%s\"", event_name(r.a)); break;
    case OP_CLEARED: std::snprintf(buf, sizeof buf, "Complete \"%s\"", event_name(r.a)); break;
    case OP_REGION: std::snprintf(buf, sizeof buf, "Reach %s", kRegionNames[r.a]); break;
    case OP_AP_K: std::snprintf(buf, sizeof buf, "Have %u,000 AP", r.a); break;
    case OP_ABILITY: std::snprintf(buf, sizeof buf, "%s", r.a == 0x40 ? "Can Animal Dash" : "Have the ability"); break;
    case OP_PURIFIED: std::snprintf(buf, sizeof buf, "%s", r.a == 0x04 ? "The Lava Caves fire is out" : "Purified"); break;
    case OP_OR: std::snprintf(buf, sizeof buf, "One of:"); break;
    default: buf[0] = 0; break;
    }
    ImGui::TextWrapped("%s", buf);
    ImGui::Unindent(12.0f * (float)(depth + 1));
    if (r.op == OP_OR)
        for (uint16_t i = 0; i < r.b; ++i) {
            uint16_t child = kRuleChildren[r.a + i];
            if (kRules[child].op == OP_AND) {
                // An "all of" inside "one of": its lines one level deeper.
                ImGui::Indent(12.0f * (float)(depth + 2));
                ImGui::TextDisabled("all of:");
                ImGui::Unindent(12.0f * (float)(depth + 2));
                for (uint16_t j = 0; j < kRules[child].b; ++j)
                    draw_rule(v, kRuleChildren[kRules[child].a + j], self_event, depth + 2);
            } else {
                draw_rule(v, child, self_event, depth + 1);
            }
        }
}

const char* kStatusText[4] = {"Not found yet", "Found - needs something first", "Found - can be completed now",
                              "Completed"};

// The game's own event descriptions (the Event menu's "View"), read from the
// player's disc: SYSTEM/DSPSUB.BIN holds a WFM3 font of 59 glyphs and, after
// it, one text record per event id (FFFA, five words, glyph codes 0x80nn,
// FFFD a line break, FFFC the end). The glyphs are numbered in order of first
// use, so a glyph's number says which character it is (kDescGlyphs, worked
// out from the text); no game text is kept here.
// glyph number -> character (0x00-0x3A), worked out from the text
constexpr char kDescGlyphs[] = "Find thebraclsoyKmPg.M10YOWBwkfTup?LNCEv,DIAjHSxR'VG?JUQz!-";
char desc_glyph(unsigned g) { return g < sizeof kDescGlyphs - 1 ? kDescGlyphs[g] : '?'; }

std::string g_desc[256];   // by record
std::atomic<bool> g_desc_ready{false};

// Event id -> its description: record id up to 0x41; one record of the
// unused 0x42-0x48 is missing, so from 0x49 on it is record id - 1 (checked
// against every event's name).
const std::string* event_description(uint8_t id) {
    if (!g_desc_ready) return nullptr;
    int r = id <= 0x41 ? id : id >= 0x49 ? id - 1 : -1;
    if (r < 0 || g_desc[r].empty()) return nullptr;
    return &g_desc[r];
}

// Emulation thread, once: decode the descriptions from the disc.
void load_descriptions() {
    static bool tried = false;
    if (tried || !psx_mod_game_started()) return;
    tried = true;
    uint32_t n = 0;
    if (!psx_mod_read_disc_file("SYSTEM/DSPSUB.BIN", nullptr, 0, &n) || n < 0x1000) return;
    std::vector<uint8_t> d(n);
    if (!psx_mod_read_disc_file("SYSTEM/DSPSUB.BIN", d.data(), n, &n)) return;
    auto u16 = [&](size_t at) { return (unsigned)(d[at] | (d[at + 1] << 8)); };
    // the WFM3 block with 59 glyphs
    size_t base = 0;
    for (size_t i = 0; i + 16 < n; ++i)
        if (d[i] == 'W' && d[i + 1] == 'F' && d[i + 2] == 'M' && d[i + 3] == '3' && u16(i + 14) == 59) { base = i; break; }
    if (!base) return;
    std::vector<std::string> recs;
    for (size_t p = base + 144; p + 2 < n && recs.size() < 256;) {
        if (u16(p) != 0xFFFA) { ++p; continue; }
        p += 12;
        std::string t;
        while (p + 2 < n) {
            unsigned c = u16(p); p += 2;
            if (c == 0xFFFC || c == 0xFFFB || c == 0xFFFF) break;
            if (c == 0xFFFD) t += ' ';
            else if (c >= 0x8000) t += desc_glyph(c & 0xFF);
        }
        recs.push_back(t);
    }
    // the first record is event 0x00's: check the table matches this disc
    if (recs.empty() || recs[0].rfind("Find the bracelet", 0) != 0) return;
    for (size_t i = 0; i < recs.size(); ++i) {
        std::string t = recs[i];
        while (!t.empty() && t.back() == ' ') t.pop_back();
        size_t q = t.find("  ");
        while (q != std::string::npos) { t.erase(q, 1); q = t.find("  "); }
        if (t.find_first_not_of("? ") == std::string::npos) t.clear();   // unused ids
        g_desc[i] = t;
    }
    g_desc_ready = true;
    std::printf("event helper: %u event descriptions read from the disc%c", (unsigned)recs.size(), 10);
}

// Hand-written hints for events whose rule alone doesn't say what to do.
const char* event_how(uint8_t id) {
    switch (id) {
    case 0x77:
        return "Go to The Pond (Ol' Pond), stand at the edge and use the Mighty Fish Food, "
               "then dive in and touch the Mighty Fish. Also works in the Haunted Mansion pool "
               "and the Masakari River.";
    default: return nullptr;
    }
}

void draw_details(const GameView& v, const Settings& s, bool popout) {
    if (g_selected < 0) return;
    const EventRow& e = kEvents[g_selected];
    const uint8_t st = v.status[g_selected];
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowSize(ImVec2(popout ? display.x - 16 : s.font_size * 20, 0), ImGuiCond_Appearing);
    if (popout)
        ImGui::SetNextWindowPos(ImVec2(8, display.y * 0.45f), ImGuiCond_Appearing);
    else
        ImGui::SetNextWindowPos(ImVec2(s.x + s.w + 8, s.y), ImGuiCond_Appearing);
    ImGui::SetNextWindowBgAlpha(std::max(s.opacity, 0.85f));
    bool open = true;
    if (ImGui::Begin("Event##teh_details", &open,
                     ImGuiWindowFlags_NoCollapse)) {
        ImGui::PushStyleColor(ImGuiCol_Text, col32(s.col[st]));
        ImGui::TextWrapped("%s", e.name);
        ImGui::PopStyleColor();
        ImGui::TextDisabled("%s", kStatusText[st]);
        if (const std::string* desc = event_description(e.id)) {
            ImGui::Spacing();
            ImGui::TextWrapped("%s", desc->c_str());
        }
        ImGui::Separator();
        ImGui::TextColored(s.area_col, "Where");
        ImGui::Indent(12.0f);
        const bool there = v.reach[e.region] != 0;
        ImGui::TextColored(there ? ImVec4(0.35f, 0.90f, 0.40f, 1) : ImVec4(1.0f, 0.40f, 0.40f, 1), there ? "+" : "-");
        ImGui::SameLine();
        ImGui::TextWrapped("%s (%s)%s", kRegionNames[e.region], area_name(e.area), there ? "" : " - no access yet");
        ImGui::Unindent(12.0f);
        ImGui::Spacing();
        ImGui::TextColored(s.area_col, "To find it");
        draw_rule(v, e.start_rule, e.id, 0);
        ImGui::Spacing();
        ImGui::TextColored(s.area_col, "To complete it");
        draw_rule(v, e.clear_rule, e.id, 0);
        if (const char* how = event_how(e.id)) {
            ImGui::Spacing();
            ImGui::TextColored(s.area_col, "How");
            ImGui::Indent(12.0f);
            ImGui::TextWrapped("%s", how);
            ImGui::Unindent(12.0f);
        }
    }
    ImGui::End();
    if (!open) g_selected = -1;
}

const char* kLocStatusText[4] = {"Can't be reached yet", "Reachable - needs something first",
                                 "Can be collected now", "Collected"};

void draw_location_details(const GameView& v, const Settings& s, bool popout) {
    if (g_selected_loc < 0) return;
    const LocationRow& l = kLocations[g_selected_loc];
    const uint8_t st = v.loc_status[g_selected_loc];
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowSize(ImVec2(popout ? display.x - 16 : s.font_size * 20, 0), ImGuiCond_Appearing);
    if (popout)
        ImGui::SetNextWindowPos(ImVec2(8, display.y * 0.45f), ImGuiCond_Appearing);
    else
        ImGui::SetNextWindowPos(ImVec2(s.x + s.w + 8, s.y), ImGuiCond_Appearing);
    ImGui::SetNextWindowBgAlpha(std::max(s.opacity, 0.85f));
    bool open = true;
    if (ImGui::Begin(l.kind == 1 ? "Chest##teh_loc" : "Item##teh_loc", &open, ImGuiWindowFlags_NoCollapse)) {
        ImGui::PushStyleColor(ImGuiCol_Text, col32(s.col[st]));
        ImGui::TextWrapped("%s", l.name);
        ImGui::PopStyleColor();
        ImGui::TextDisabled("%s", kLocStatusText[st]);
        ImGui::Separator();
        ImGui::TextColored(s.area_col, "Where");
        ImGui::Indent(12.0f);
        const bool there = v.reach[l.region] != 0;
        ImGui::TextColored(there ? ImVec4(0.35f, 0.90f, 0.40f, 1) : ImVec4(1.0f, 0.40f, 0.40f, 1), there ? "+" : "-");
        ImGui::SameLine();
        ImGui::TextWrapped("%s (%s)%s", kRegionNames[l.region], area_name(l.area), there ? "" : " - no access yet");
        ImGui::Unindent(12.0f);
        ImGui::Spacing();
        ImGui::TextColored(s.area_col, "To get it");
        draw_rule(v, l.rule, -1, 0);
    }
    ImGui::End();
    if (!open) g_selected_loc = -1;
}

// Shown by the tick boxes: events, chests, items (pickups and rewards).
bool kind_shown(const Settings& s, const LocationRow& l) {
    return l.kind == 1 ? s.show_chests : s.show_items;
}

bool status_shown(const Settings& s, uint8_t st) {
    return (s.show_unobtained || st != ST_UNOBTAINED) && (s.show_completed || st != ST_COMPLETED);
}

void draw_list(const GameView& v, Settings& s, ListState& ls, bool popout) {
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse;
    if (popout) {
        // The OS window is the frame: the list fills it.
        flags |= ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                 ImGuiWindowFlags_NoBringToFrontOnFocus;
        ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize, ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(1.0f);
    } else {
        if (!s.title) flags |= ImGuiWindowFlags_NoTitleBar;
        if (s.locked) flags |= ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize;
        const ImGuiCond cond = g_last_size.x == 0 || s.locked ? ImGuiCond_Always : ImGuiCond_Once;
        ImGui::SetNextWindowPos(ImVec2(s.x, s.y), cond);
        ImGui::SetNextWindowSize(ImVec2(s.w, s.h), cond);
        ImGui::SetNextWindowBgAlpha(s.opacity);
    }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, s.border && !popout ? 1.0f : 0.0f);
    if (ImGui::Begin("Check Tracker##teh_list", nullptr, flags)) {
        bool c = false;
        c |= ImGui::Checkbox("Events", &s.show_events);
        ImGui::SameLine();
        c |= ImGui::Checkbox("Chests", &s.show_chests);
        ImGui::SameLine();
        c |= ImGui::Checkbox("Items", &s.show_items);
        if (c) g_ui_changed = true;
        if (s.show_total && v.started) {
            // everything the tick boxes show, done / all
            int total = 0, done = 0;
            for (size_t i = 0; i < kEventCount && s.show_events; ++i) {
                ++total;
                done += v.status[i] == ST_COMPLETED;
            }
            for (size_t i = 0; i < kLocationCount; ++i)
                if (v.loc_listed[i] && kind_shown(s, kLocations[i])) {
                    ++total;
                    done += v.loc_status[i] == ST_COMPLETED;
                }
            ImGui::TextColored(s.area_col, "Total  %d/%d", done, total);
        }
        ImGui::Separator();
        ImGui::BeginChild("##teh_scroll", ImVec2(0, 0), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
        if (!v.started) {
            ImGui::TextDisabled("Start or load a game to see its checks.");
        }
        const uint8_t here = listed_area_here(v);
        if (here != ls.last_area) {
            ls.last_area = here;
            ls.scroll_to_area = s.follow_area;
            ls.reset_open = here != 0xFF;
        }
        const bool reset_open = ls.reset_open && v.started;
        if (reset_open) ls.reset_open = false;
        for (size_t a = 0; a < kAreaCount && v.started; ++a) {
            const uint8_t area = kAreas[a].id;
            const bool current = area == here;
            if (s.only_current_area && !current) continue;
            int total = 0, done = 0, shown = 0, ready = 0;
            for (size_t i = 0; i < kEventCount && s.show_events; ++i)
                if (kEvents[i].area == area) {
                    ++total;
                    done += v.status[i] == ST_COMPLETED;
                    ready += v.status[i] == ST_COMPLETABLE;
                    shown += status_shown(s, v.status[i]);
                }
            for (size_t i = 0; i < kLocationCount; ++i)
                if (kLocations[i].area == area && v.loc_listed[i] && kind_shown(s, kLocations[i])) {
                    ++total;
                    done += v.loc_status[i] == ST_COMPLETED;
                    ready += v.loc_status[i] == ST_COMPLETABLE;
                    shown += status_shown(s, v.loc_status[i]);
                }
            if (total == 0) continue;
            if (current && ls.scroll_to_area) {
                ImGui::SetScrollHereY(0.0f);
                ls.scroll_to_area = false;
            }
            const bool locked = s.mark_access && !current && !v.area_access[area];
            // pink: Tomba is here; yellow: something can be done now; grey: no access
            ImGui::PushStyleColor(ImGuiCol_Text,
                                  col32(current  ? s.current_area_col
                                        : locked ? s.col[ST_UNOBTAINED]
                                        : ready  ? s.col[ST_COMPLETABLE]
                                                 : s.area_col));
            char head[128];
            const char* tag = locked ? "  (no access)" : "";
            if (s.counts)
                std::snprintf(head, sizeof head, "%s  %d/%d%s###area%02X", kAreas[a].name, done, total, tag, area);
            else
                std::snprintf(head, sizeof head, "%s%s###area%02X", kAreas[a].name, tag, area);
            if (reset_open) ImGui::SetNextItemOpen(current, ImGuiCond_Always);
            const bool open = ImGui::CollapsingHeader(head);
            ImGui::PopStyleColor();
            if (!open || shown == 0) continue;
            for (size_t i = 0; i < kEventCount && s.show_events; ++i) {
                if (kEvents[i].area != area) continue;
                const uint8_t st = v.status[i];
                if (!status_shown(s, st)) continue;
                ImGui::PushStyleColor(ImGuiCol_Text, col32(s.col[st]));
                ImGui::PushID((int)i);
                if (ImGui::Selectable(kEvents[i].name, g_selected == (int)i))
                    g_selected = g_selected == (int)i ? -1 : (int)i, g_selected_loc = -1;
                ImGui::PopID();
                ImGui::PopStyleColor();
            }
            // Chests, then items
            for (int kind = 1; kind >= 0; --kind)
                for (size_t i = 0; i < kLocationCount; ++i) {
                    const LocationRow& l = kLocations[i];
                    if (l.area != area || l.kind != kind || !v.loc_listed[i] || !kind_shown(s, l)) continue;
                    const uint8_t st = v.loc_status[i];
                    if (!status_shown(s, st)) continue;
                    ImGui::PushStyleColor(ImGuiCol_Text, col32(s.col[st]));
                    ImGui::PushID(0x10000 + (int)i);
                    char label[96];
                    std::snprintf(label, sizeof label, "%s%s", kind == 1 ? "[Chest] " : "", l.name);
                    if (ImGui::Selectable(label, g_selected_loc == (int)i))
                        g_selected_loc = g_selected_loc == (int)i ? -1 : (int)i, g_selected = -1;
                    ImGui::PopID();
                    ImGui::PopStyleColor();
                }
        }
        ImGui::EndChild();
        // Moved or resized by the player: kept.
        ImVec2 pos = ImGui::GetWindowPos(), size = ImGui::GetWindowSize();
        if (!popout && !s.locked && (pos.x != s.x || pos.y != s.y || size.x != s.w || size.y != s.h) && g_last_size.x != 0) {
            s.x = pos.x; s.y = pos.y; s.w = size.x; s.h = size.y;
            g_ui_changed = true;
        }
        if (!popout) {
            g_last_pos = pos;
            g_last_size = size;
        }
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

void draw_settings(Settings& s) {
    bool open = true;
    ImGui::SetNextWindowSize(ImVec2(s.font_size * 22, 0), ImGuiCond_Appearing);
    ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x * 0.5f, ImGui::GetIO().DisplaySize.y * 0.5f),
                            ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowBgAlpha(0.95f);
    if (ImGui::Begin("Check Tracker settings (F4)##teh_settings", &open, ImGuiWindowFlags_NoCollapse)) {
        bool c = false;
        c |= ImGui::Checkbox("Show the Check Tracker (F2)", &s.visible);
        ImGui::SeparatorText("Window");
        int where = s.popout ? 1 : 0;
        ImGui::TextUnformatted("Show it");
        ImGui::SameLine();
        c |= ImGui::RadioButton("over the game", &where, 0);
        ImGui::SameLine();
        c |= ImGui::RadioButton("in its own window", &where, 1);
        s.popout = where == 1;
        if (s.popout) c |= ImGui::Checkbox("Keep its window on top", &s.pop_on_top);
        c |= ImGui::SliderFloat("Text size", &s.font_size, 10, 40, "%.0f");
        if (!s.popout) {
            c |= ImGui::SliderFloat("Background", &s.opacity, 0, 1, "%.2f");
            c |= ImGui::Checkbox("Border", &s.border);
            ImGui::SameLine();
            c |= ImGui::Checkbox("Title bar", &s.title);
            ImGui::SameLine();
            c |= ImGui::Checkbox("Lock position and size", &s.locked);
        }
        ImGui::SeparatorText("List");
        c |= ImGui::Checkbox("Events", &s.show_events);
        ImGui::SameLine();
        c |= ImGui::Checkbox("Chests", &s.show_chests);
        ImGui::SameLine();
        c |= ImGui::Checkbox("Items (pickups, 1Ups, rewards)", &s.show_items);
        c |= ImGui::Checkbox("Show events not found yet / places not reachable yet", &s.show_unobtained);
        c |= ImGui::Checkbox("Show completed / collected", &s.show_completed);
        c |= ImGui::Checkbox("Only the area Tomba is in", &s.only_current_area);
        c |= ImGui::Checkbox("Scroll to the area Tomba enters", &s.follow_area);
        c |= ImGui::Checkbox("Completed / total next to each area", &s.counts);
        c |= ImGui::Checkbox("Total at the top", &s.show_total);
        c |= ImGui::Checkbox("Mark areas you can't reach yet", &s.mark_access);
        ImGui::SeparatorText("Colours");
        const ImGuiColorEditFlags cf = ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar;
        c |= ImGui::ColorEdit4("Not found / not reachable yet", &s.col[0].x, cf);
        c |= ImGui::ColorEdit4("Needs something first", &s.col[1].x, cf);
        c |= ImGui::ColorEdit4("Can be done now", &s.col[2].x, cf);
        c |= ImGui::ColorEdit4("Done", &s.col[3].x, cf);
        c |= ImGui::ColorEdit4("Area names", &s.area_col.x, cf);
        c |= ImGui::ColorEdit4("Area Tomba is in", &s.current_area_col.x, cf);
        ImGui::Spacing();
        if (ImGui::Button("Reset to defaults")) {
            const Settings old = s;
            s = Settings();
            s.visible = old.visible;
            s.popout = old.popout;
            s.pop_x = old.pop_x; s.pop_y = old.pop_y; s.pop_w = old.pop_w; s.pop_h = old.pop_h;
            g_last_size = ImVec2(0, 0);
            c = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Close")) open = false;
        if (c) g_ui_changed = true;
    }
    ImGui::End();
    if (!open) g_settings_open = false;
}

// ---- the popout window ----
// Main thread: creates and destroys the SDL window, keeps its place.
// Render thread (hud_draw): owns its GL and ImGui contexts and draws it, then
// gives the game's context back.
std::atomic<SDL_Window*> g_pop_win{nullptr};
std::atomic<bool> g_pop_release{false};   // main asks the render thread to let go
std::atomic<bool> g_pop_gl_alive{false};
SDL_GLContext g_pop_gl = nullptr;         // render thread
ImGuiContext* g_pop_ctx = nullptr;
bool g_pop_ready = false;
float g_pop_font = 0;
uint64_t g_pop_last_ns = 0;
bool g_pop_on_top = false;                // main thread

void popout_release_gl() {   // render thread
    if (!g_pop_gl_alive) return;
    SDL_Window* prev_w = SDL_GL_GetCurrentWindow();
    SDL_GLContext prev_c = SDL_GL_GetCurrentContext();
    SDL_Window* win = g_pop_win;
    if (win && g_pop_gl) SDL_GL_MakeCurrent(win, g_pop_gl);
    if (g_pop_ctx) {
        ImGuiContext* prev = ImGui::GetCurrentContext();
        ImGui::SetCurrentContext(g_pop_ctx);
        if (g_pop_ready) ImGui_ImplOpenGL3_Shutdown();
        ImGui::DestroyContext(g_pop_ctx);
        ImGui::SetCurrentContext(prev == g_pop_ctx ? nullptr : prev);
    }
    if (g_pop_gl) SDL_GL_DestroyContext(g_pop_gl);
    SDL_GL_MakeCurrent(prev_w, prev_c);
    g_pop_gl = nullptr;
    g_pop_ctx = nullptr;
    g_pop_ready = false;
    g_pop_font = 0;
    g_pop_gl_alive = false;
}

void popout_render(const GameView& v, Settings& s) {   // render thread
    if (g_pop_release) {
        popout_release_gl();
        return;
    }
    SDL_Window* win = g_pop_win;
    if (!win) return;
    const uint64_t now = SDL_GetTicksNS();
    if (g_pop_last_ns && now - g_pop_last_ns < 15000000ull) return;   // ~60 a second at most
    const float dt = g_pop_last_ns ? (float)((now - g_pop_last_ns) / 1e9) : 1.0f / 60.0f;
    g_pop_last_ns = now;

    SDL_Window* prev_w = SDL_GL_GetCurrentWindow();
    SDL_GLContext prev_c = SDL_GL_GetCurrentContext();
    if (!g_pop_gl) {
        g_pop_gl = SDL_GL_CreateContext(win);   // also makes it current
        if (!g_pop_gl) {
            SDL_GL_MakeCurrent(prev_w, prev_c);
            return;
        }
        g_pop_gl_alive = true;
        SDL_GL_SetSwapInterval(0);   // never wait for this window's vsync
    } else if (!SDL_GL_MakeCurrent(win, g_pop_gl)) {
        SDL_GL_MakeCurrent(prev_w, prev_c);
        return;
    }
    ImGuiContext* prev = ImGui::GetCurrentContext();
    if (!g_pop_ctx) {
        g_pop_ctx = ImGui::CreateContext();
        ImGui::SetCurrentContext(g_pop_ctx);
        ImGui::GetIO().IniFilename = nullptr;
    }
    ImGui::SetCurrentContext(g_pop_ctx);
    if (g_pop_font != s.font_size) {
        build_font(s.font_size, g_pop_ready);
        g_pop_font = s.font_size;
    }
    if (!g_pop_ready) g_pop_ready = ImGui_ImplOpenGL3_Init(nullptr);
    if (g_pop_ready) {
        int pw = 0, ph = 0;
        SDL_GetWindowSizeInPixels(win, &pw, &ph);
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2((float)std::max(pw, 1), (float)std::max(ph, 1));
        io.DisplayFramebufferScale = ImVec2(1, 1);
        io.DeltaTime = dt > 0 ? dt : 1.0f / 60.0f;
        feed_input(true);
        ImGui_ImplOpenGL3_NewFrame();
        ImGui::NewFrame();
        draw_list(v, s, g_pop_list, true);
        draw_details(v, s, true);
        draw_location_details(v, s, true);
        ImGui::Render();
        glViewport(0, 0, pw, ph);
        glClearColor(0.06f, 0.06f, 0.08f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
#ifndef PSX_NO_DEBUG_TOOLS
        // Debug builds: TOMBA_EVENT_HELPER_POPOUT_SHOT=<png> writes each popout
        // frame there, so tests can see a window that is off screen.
        if (const char* shot = std::getenv("TOMBA_EVENT_HELPER_POPOUT_SHOT")) {
            std::vector<uint8_t> rgb((size_t)pw * ph * 3), flipped(rgb.size());
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, pw, ph, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
            for (int row = 0; row < ph; ++row)
                std::memcpy(&flipped[(size_t)row * pw * 3], &rgb[(size_t)(ph - 1 - row) * pw * 3], (size_t)pw * 3);
            if (std::FILE* f = std::fopen(shot, "wb")) {
                png_write_rgb(f, flipped.data(), (uint32_t)pw, (uint32_t)ph);
                std::fclose(f);
            }
        }
#endif
        SDL_GL_SwapWindow(win);
    }
    ImGui::SetCurrentContext(prev);
    SDL_GL_MakeCurrent(prev_w, prev_c);
}

void popout_manage() {   // main thread, every frame
    if (!SDL_IsMainThread()) return;
    Settings s;
    {
        std::lock_guard<std::mutex> lk(g_settings_lock);
        if (g_pop_close.exchange(false)) {   // its close button: back over the game
            g_s.popout = false;
            g_dirty = true;
        }
        s = g_s;
    }
    const bool want = s.visible && s.popout;
    SDL_Window* win = g_pop_win;
    if (!want) {
        if (!win) return;
        if (g_pop_gl_alive) {   // the render thread lets go of its GL first
            g_pop_release = true;
            return;
        }
        int x, y, w, h;
        SDL_GetWindowPosition(win, &x, &y);
        SDL_GetWindowSize(win, &w, &h);
        {
            std::lock_guard<std::mutex> lk(g_settings_lock);
            g_s.pop_x = (float)x; g_s.pop_y = (float)y; g_s.pop_w = (float)w; g_s.pop_h = (float)h;
            g_dirty = true;
        }
        g_pop_id = 0;
        g_pop_win = nullptr;
        SDL_DestroyWindow(win);
        std::puts("event helper: popout window closed"); std::fflush(stdout);
        g_pop_release = false;
        return;
    }
    if (!win) {
        if (g_pop_gl_alive) return;   // still letting go of the last one
        // Opened beside the game without taking its focus: the pad and keys stay
        // with the game until the player clicks the popout.
        const char* activate = SDL_GetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN);
        const std::string activate_was = activate ? activate : "";
        SDL_SetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN, "0");
        win = SDL_CreateWindow("Tomba Check Tracker", (int)s.pop_w, (int)s.pop_h,
                               SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
        SDL_SetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN, activate ? activate_was.c_str() : nullptr);
        if (!win) {
            std::printf("event helper: popout window failed: %s%c", SDL_GetError(), 10);
            return;
        }
        std::puts("event helper: popout window open"); std::fflush(stdout);
        if (s.pop_x >= 0 && s.pop_y >= 0) SDL_SetWindowPosition(win, (int)s.pop_x, (int)s.pop_y);
        SDL_SetWindowAlwaysOnTop(win, s.pop_on_top);
        g_pop_on_top = s.pop_on_top;
        g_pop_release = false;
        g_pop_id = SDL_GetWindowID(win);
        g_pop_win = win;
        return;
    }
    if (s.pop_on_top != g_pop_on_top) {
        SDL_SetWindowAlwaysOnTop(win, s.pop_on_top);
        g_pop_on_top = s.pop_on_top;
    }
    // Its place, kept when it changes.
    int x, y, w, h;
    SDL_GetWindowPosition(win, &x, &y);
    SDL_GetWindowSize(win, &w, &h);
    if ((float)x != s.pop_x || (float)y != s.pop_y || (float)w != s.pop_w || (float)h != s.pop_h) {
        std::lock_guard<std::mutex> lk(g_settings_lock);
        g_s.pop_x = (float)x; g_s.pop_y = (float)y; g_s.pop_w = (float)w; g_s.pop_h = (float)h;
        g_dirty = true;
    }
}

// The UI changed its copy of the settings (tick boxes, moving the window):
// make it the settings, keeping what the main thread changed meanwhile (F2's
// visibility, the popout's place and its close button).
void merge_ui_changes(Settings& s, const Settings& before) {
    if (!g_ui_changed.exchange(false)) return;
    std::lock_guard<std::mutex> lk(g_settings_lock);
    if (g_s.visible != before.visible) s.visible = g_s.visible;
    if (g_s.popout != before.popout) s.popout = g_s.popout;
    s.pop_x = g_s.pop_x; s.pop_y = g_s.pop_y; s.pop_w = g_s.pop_w; s.pop_h = g_s.pop_h;
    g_s = s;
    g_dirty = true;
}

void hud_draw(int w, int h, void*) {
    Settings s;
    {
        std::lock_guard<std::mutex> lk(g_settings_lock);
        s = g_s;
    }
    const bool settings = g_settings_open;
    const bool list = s.visible && !s.popout;
    g_active = s.visible || settings;
    if (g_pop_win || g_pop_release) {
        GameView pv;
        {
            std::lock_guard<std::mutex> lk(g_view_lock);
            pv = g_view;
        }
        const Settings before_pop = s;
        popout_render(pv, s);
        merge_ui_changes(s, before_pop);
    }
    if (!list && !settings) {
        g_want_mouse = false;
        g_want_keyboard = false;
        std::lock_guard<std::mutex> lk(g_input_lock);
        g_input.clear();
        return;
    }
    ImGuiContext* prev_ctx = ImGui::GetCurrentContext();
    if (!ensure_context(s.font_size)) {
        ImGui::SetCurrentContext(prev_ctx);
        return;
    }
    GameView v;
    {
        std::lock_guard<std::mutex> lk(g_view_lock);
        v = g_view;
    }
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2((float)w, (float)h);
    io.DisplayFramebufferScale = ImVec2(1, 1);
    const uint64_t now = SDL_GetTicksNS();
    io.DeltaTime = g_last_ticks && now > g_last_ticks ? (float)((now - g_last_ticks) / 1e9) : 1.0f / 60.0f;
    if (io.DeltaTime <= 0) io.DeltaTime = 1.0f / 60.0f;
    g_last_ticks = now;
    feed_input();

    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();
    const Settings before = s;
    if (list) {
        draw_list(v, s, g_hud_list, false);
        draw_details(v, s, false);
        draw_location_details(v, s, false);
    }
    if (settings) draw_settings(s);
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    g_want_mouse = io.WantCaptureMouse;
    g_want_keyboard = io.WantCaptureKeyboard || io.WantTextInput;
    ImGui::SetCurrentContext(prev_ctx);

    merge_ui_changes(s, before);
}

// ---- game side ----
int g_tick = 0;

uint64_t g_dirty_since_ns = 0;

void save_when_settled() {   // main thread
    if (!g_dirty) {
        g_dirty_since_ns = 0;
        return;
    }
    const uint64_t now = SDL_GetTicksNS();
    if (!g_dirty_since_ns) g_dirty_since_ns = now;
    if (now - g_dirty_since_ns < 1000000000ull) return;   // write once things settle
    Settings s;
    {
        std::lock_guard<std::mutex> lk(g_settings_lock);
        s = g_s;
        g_dirty = false;
    }
    g_dirty_since_ns = 0;
    save_settings(s);
}

void helper_vblank(void) {
    popout_manage();
    save_when_settled();
    // Where Tomba goes is kept even while the list is hidden.
    const bool started = psx_mod_game_started() != 0;
    if (!started) {
        std::memset(g_visited, 0, sizeof g_visited);   // title screen: a new session
    } else {
        const uint8_t a = psx_mod_read_byte(AREA), sct = psx_mod_read_byte(SECTION);
        if (a < 0x20 && sct < 0x20) g_visited[a][sct] = 1;
    }
    load_descriptions();   // once, a small file
    if (!g_active) return;
    if (++g_tick < 10) return;   // six times a second is plenty
    g_tick = 0;
    GameView v;
    v.started = started;
    if (++g_pairings_age > 12) {   // every two seconds or so
        g_pairings_age = 0;
        uint8_t buf[5 * 256];
        int n = tomba_ap_door_pairings(buf, 256);
        g_pairings.assign(buf, buf + n * 5);
        uint8_t ids[256];
        int m = tomba_ap_forced_events(ids, 256);
        std::fill(std::begin(g_forced), std::end(g_forced), 0);
        for (int i = 0; i < m; ++i) g_forced[ids[i]] = 1;
        g_bunk_required = tomba_ap_bunk_flowers_required();
        g_bonus_chests = tomba_ap_bonus_chests_randomized();
        g_chicks_required = tomba_ap_chicks_required();
        g_butterflies_required = tomba_ap_butterflies_required();
        g_butterflies_randomized = tomba_ap_butterflies_randomized() != 0;
    }
    if (v.started) {
        for (int i = 0; i < 256; ++i) {
            v.events[i] = psx_mod_read_byte(EVENT_FLAGS + i);
            v.inventory[i] = psx_mod_read_byte(INVENTORY + i);
        }
        v.ap = psx_mod_read_word(AP_MONEY);
        v.abilities = psx_mod_read_word(0x8009BCECu);
        v.purified = psx_mod_read_byte(0x8009C62Bu);
        v.area = psx_mod_read_byte(AREA);
        v.section = psx_mod_read_byte(SECTION);
        uint8_t checked[kMaxLocationId / 8];
        const int server = tomba_ap_checked_locations(checked, kMaxLocationId);
        for (size_t i = 0; i < kLocationCount; ++i) {
            const LocationRow& l = kLocations[i];
            // Bonus chests: listed when the slot has them as locations (with no
            // slot, always: they are chests to find all the same).
            v.loc_listed[i] = !(l.bonus && l.kind == 1 && g_bonus_chests == 0) &&
                              !(!g_butterflies_randomized && l.vanilla == LEAF_BUTTERFLY && !l.at &&
                                std::strncmp(l.name, "Leaf Butterfly ", 15) == 0);
            if (server >= 0)
                v.loc_got[i] = l.ap_id < kMaxLocationId && (checked[l.ap_id >> 3] >> (l.ap_id & 7) & 1);
            else
                v.loc_got[i] = l.at && (psx_mod_read_byte(l.at) & l.at_mask) != 0;
        }
        compute(v);
    }
    std::lock_guard<std::mutex> lk(g_view_lock);
    g_view = v;
}

void helper_activate(void) {
    psx_host_set_hud_draw_cb(hud_draw, nullptr);
    psx_host_set_hud_input_sink(input_sink, nullptr);
}

}  // namespace

PSX_MOD_CONSTRUCTOR(tomba_register_event_helper) {
    const std::string dir = exe_dir();
    g_ini_path = dir + "event_helper.ini";
    g_font_path = dir + "assets/fonts/LatoLatin-Regular.ttf";
    load_settings();
    g_active = g_s.visible;
    (void)psx_mod_register_activation_plugin("tomba.event-helper", helper_activate);
    (void)psx_mod_register_vblank_plugin("tomba.event-helper", helper_vblank);
}
