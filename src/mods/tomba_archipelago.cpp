/* Archipelago for Tomba! (USA), built into the game the way Quest64-Recomp
 * does it: the connection is APCpp's (tomba_archipelago_client.cpp), and this
 * file owns the settings, the launcher's Archipelago panel and the per-frame
 * game side.
 *
 * Connecting: the launcher's "Archipelago" button (server, slot, password,
 * Connect). The connection carries on into the game, which runs in the same
 * process. AP Hub and scripts can instead set TOMBA_AP_SERVER, TOMBA_AP_SLOT
 * and TOMBA_AP_PASSWORD, which connect at start-up without saving anything.
 *
 * The mod package tomba.archipelago (on by default) selects the per-frame
 * plugin; with it switched off nothing here touches the game. */
#include "tomba_archipelago_client.h"
#include "tomba_archipelago_game.h"

extern "C" {
#include "mod_plugins.h"
#include "recomp_launcher.h"
}
#include "imgui.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <atomic>
#include <deque>
#include <fstream>
#include <mutex>
#include <string>

extern "C" void tomba_flower_tower_vblank(void);   // tomba_flower_tower.c

extern "C" void tomba_ap_sprites_session_start(void);

namespace {
    constexpr const char* options_file = "archipelago.ini";

    struct Options {
        std::string server = "archipelago.gg:38281";
        std::string slot;
        std::string password;
    };

    Options g_options;
    bool g_loaded = false;
    // From the environment (AP Hub): used instead of the saved settings and
    // never written back.
    bool g_from_env = false;

    // Panel edit buffers.
    char g_server_buf[256];
    char g_slot_buf[64];
    char g_password_buf[128];

    std::mutex g_log_mutex;
    std::deque<std::string> g_log;      // the last few lines, for the panel

    void log_line(const std::string& line) {
        std::fprintf(stdout, "archipelago: %s\n", line.c_str());
        std::fflush(stdout);
        std::lock_guard<std::mutex> lock{ g_log_mutex };
        g_log.push_back(line);
        while (g_log.size() > 8) g_log.pop_front();
    }

    std::string trim(const std::string& s) {
        size_t b = s.find_first_not_of(" \t\r\n");
        size_t e = s.find_last_not_of(" \t\r\n");
        return b == std::string::npos ? std::string() : s.substr(b, e - b + 1);
    }

    void load_options() {
        if (g_loaded) return;
        g_loaded = true;
        std::ifstream in(options_file);
        std::string line;
        while (std::getline(in, line)) {
            size_t eq = line.find('=');
            if (eq == std::string::npos || line[0] == '#') continue;
            std::string key = trim(line.substr(0, eq)), value = trim(line.substr(eq + 1));
            if (key == "server") g_options.server = value;
            else if (key == "slot") g_options.slot = value;
            else if (key == "password") g_options.password = value;
        }
        const char* server = std::getenv("TOMBA_AP_SERVER");
        const char* slot = std::getenv("TOMBA_AP_SLOT");
        if (server && *server && slot && *slot) {
            const char* password = std::getenv("TOMBA_AP_PASSWORD");
            g_options.server = server;
            g_options.slot = slot;
            g_options.password = password ? password : "";
            g_from_env = true;
        }
        std::snprintf(g_server_buf, sizeof(g_server_buf), "%s", g_options.server.c_str());
        std::snprintf(g_slot_buf, sizeof(g_slot_buf), "%s", g_options.slot.c_str());
        std::snprintf(g_password_buf, sizeof(g_password_buf), "%s", g_options.password.c_str());
    }

    void save_options() {
        if (g_from_env) return;
        std::ofstream out(options_file, std::ios::trunc);
        out << "# Archipelago connection, written by the launcher's Archipelago panel.\n";
        out << "server=" << g_options.server << "\n";
        out << "slot=" << g_options.slot << "\n";
        out << "password=" << g_options.password << "\n";
    }

    void connect_now() {
        tombaap::ConnectInfo info;
        info.address = g_options.server;
        info.slot = g_options.slot;
        info.password = g_options.password;
        info.slot_data_keys = tomba_ap_game::slot_data_keys();
        tomba_ap_game::reset_session();
        log_line("Connecting to " + info.address + " as " + info.slot + "...");
        if (!tombaap::connect(info)) {
            log_line("Could not start the connection.");
        }
    }

    const char* status_text(tombaap::Status s) {
        switch (s) {
            case tombaap::Status::Idle:          return "not connected";
            case tombaap::Status::Disconnected:  return "connecting...";
            case tombaap::Status::Connected:     return "joining...";
            case tombaap::Status::Authenticated: return "connected";
            case tombaap::Status::Refused:       return "refused";
        }
        return "";
    }

    // AP Hub's details connect once, on the launcher's first frame or, with
    // the launcher skipped, when the game starts.
    bool g_env_started = false;
    void connect_from_env_once() {
        load_options();
        if (g_from_env && !g_env_started) {
            g_env_started = true;
            connect_now();
        }
    }

    // ---- launcher panel ----

    void panel_button(void*, char* out, size_t cap) {
        connect_from_env_once();
        tombaap::Status s = tombaap::status();
        if (s == tombaap::Status::Idle) std::snprintf(out, cap, "Archipelago");
        else std::snprintf(out, cap, "Archipelago: %s", status_text(s));
    }

    int panel_draw(void*) {
        load_options();
        tombaap::Status s = tombaap::status();
        const bool busy = s != tombaap::Status::Idle;

        ImGui::TextWrapped("Connect to your Archipelago room here, then press Launch. "
                           "The connection carries on into the game.");
        ImGui::Spacing();
        if (g_from_env) {
            ImGui::TextDisabled("Started by AP Hub: these details came from it and aren't saved.");
        }
        ImGui::BeginDisabled(busy);
        ImGui::SetNextItemWidth(320.0f);
        ImGui::InputText("Server", g_server_buf, sizeof(g_server_buf));
        ImGui::SetNextItemWidth(320.0f);
        ImGui::InputText("Slot name", g_slot_buf, sizeof(g_slot_buf));
        ImGui::SetNextItemWidth(320.0f);
        ImGui::InputText("Password", g_password_buf, sizeof(g_password_buf), ImGuiInputTextFlags_Password);
        ImGui::EndDisabled();

        ImGui::Spacing();
        ImGui::Text("Status: %s", status_text(s));
        if (s == tombaap::Status::Authenticated) {
            ImGui::SameLine();
            ImGui::TextDisabled("(%s)", tomba_ap_game::summary().c_str());
        }
        ImGui::Spacing();

        if (!busy) {
            const bool ready = trim(g_server_buf).size() > 0 && trim(g_slot_buf).size() > 0;
            ImGui::BeginDisabled(!ready);
            if (ImGui::Button("Connect", ImVec2(120, 0))) {
                g_options.server = trim(g_server_buf);
                g_options.slot = trim(g_slot_buf);
                g_options.password = g_password_buf;
                save_options();
                connect_now();
            }
            ImGui::EndDisabled();
        } else if (ImGui::Button("Disconnect", ImVec2(120, 0))) {
            tombaap::disconnect();
            log_line("Disconnected.");
        }
        ImGui::SameLine();
        int close = ImGui::Button("Close", ImVec2(120, 0)) ? 1 : 0;

        std::lock_guard<std::mutex> lock{ g_log_mutex };
        if (!g_log.empty()) {
            ImGui::Separator();
            for (const std::string& line : g_log) {
                ImGui::TextWrapped("%s", line.c_str());
            }
        }
        return close;
    }

    // ---- per-frame game side ----

    void archipelago_vblank(void) {
        tomba_flower_tower_vblank();
        tomba_ap_game::on_vblank();
    }

    // The client's start, shared with the Solo Randomizer (which plays its
    // seeds through this client even with the Archipelago mod off). Guest
    // memory is reserved here, at activation and only once: a reservation
    // changes the savestate layout.
    std::atomic<bool> g_client_started{ false };
    std::atomic<bool> g_feature_active{ false };   // the Archipelago mod is on
    void client_start() {
        if (!g_client_started.exchange(true)) tomba_ap_sprites_session_start();
    }

    void archipelago_activate(void) {
        g_feature_active = true;
        client_start();
        connect_from_env_once();
    }
}

/* For the Solo Randomizer (tomba_offline_rando.cpp): start the client at its
 * own activation, and run the client's per-frame side when the Archipelago
 * mod is off (when it is on, its own plugin does). */
extern "C" void tomba_ap_client_start(void) {
    client_start();
}
extern "C" void tomba_ap_client_vblank_if_off(void) {
    if (!g_feature_active) archipelago_vblank();
}
/* tomba_ap_hooks.c: the Solo Randomizer's copies of the client's hooks
 * stand down while the Archipelago mod's own run */
extern "C" int tomba_ap_feature_active(void) {
    return g_feature_active ? 1 : 0;
}

/* For other Tomba mods (C): nonzero while an Archipelago session is set up,
 * so they leave item rewards to the client's location checks. */
extern "C" int tomba_ap_active(void) {
    tombaap::Status s = tombaap::status();
    return s != tombaap::Status::Idle && s != tombaap::Status::Refused;
}

PSX_MOD_CONSTRUCTOR(tomba_register_archipelago_plugin) {
    tombaap::set_log(log_line);
    recomp_launcher_set_host_panel("Archipelago", panel_draw, panel_button, nullptr);
    (void)psx_mod_register_activation_plugin("tomba.archipelago", archipelago_activate);
    // One vblank plugin per package id: a second registration is refused
    // without a word, which once silently stopped this client. Say so loudly.
    if (!psx_mod_register_vblank_plugin("tomba.archipelago", archipelago_vblank))
        std::fprintf(stderr, "archipelago: ERROR: vblank plugin refused (another mod took the tomba.archipelago id)\n");
}
