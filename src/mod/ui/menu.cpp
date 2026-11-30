#include <cstdio>
#include <cstring>

#include "core/core.hpp"
#include "core/settings.hpp"
#include "features/features.hpp"
#include "helpers/InputHelper.h"
#include "imgui.h"
#include "imgui_backend/imgui_impl_nvn.hpp"
#include "ui/ui.hpp"

namespace {
    constexpr uint32_t kStickBits = 0x00FF0000u;

    int g_pendingAfterRelease = -1;
    bool g_ready = false;
    core::Snapshot g_snap;

    void handle_input() {
        InputHelper::updatePadState();
        uint32_t held = InputHelper::heldMask() & ~kStickBits;
        uint32_t pressed = InputHelper::pressedMask() & ~kStickBits;
        const auto& s = settings::get();

        if (g_pendingAfterRelease >= 0) {
            if (held == 0) {
                core::enqueue(g_pendingAfterRelease);
                g_pendingAfterRelease = -1;
            }
            return;
        }

        if (s.menuCombo && (held & s.menuCombo) == s.menuCombo && (pressed & s.menuCombo)) {
            if (s.comboOpensTCMenu) {
                int idx = features::find_action("DEV_TOGGLECHEATMENU");
                if (idx >= 0 && features::actions()[idx].available()) g_pendingAfterRelease = idx;
            }
            return;
        }

        if (s.bindsLocked || !pressed) return;
        for (int i = 0; i < s.bindCount; i++) {
            uint32_t m = s.binds[i].mask;
            if (m && held == m && (pressed & m)) {
                int idx = features::find_action(s.binds[i].action);
                if (idx >= 0) core::enqueue(idx);
            }
        }
    }

    ImVec2 to_view(float x, float y) {
        const ImVec2 ds = ImGui::GetIO().DisplaySize;
        float sw = g_snap.screenW > 0 ? g_snap.screenW : ds.x;
        float sh = g_snap.screenH > 0 ? g_snap.screenH : ds.y;
        return ImVec2(x * ds.x / sw, y * ds.y / sh);
    }

    void draw_hitboxes() {
        if (!g_snap.boxCount) return;
        static const ImU32 colors[] = {
            IM_COL32(80, 255, 80, 255),
            IM_COL32(255, 220, 40, 255),
            IM_COL32(255, 60, 60, 255),
            IM_COL32(120, 160, 255, 200),
            IM_COL32(200, 200, 200, 160),
            IM_COL32(200, 120, 255, 160),
        };
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        for (int i = 0; i < g_snap.boxCount; i++) {
            const core::Box& b = g_snap.boxes[i];
            dl->AddRect(to_view(b.x0, b.y0), to_view(b.x1, b.y1), colors[b.kind % 6], 0.0f, 0, 1.5f);
        }
    }

    void draw_enemy_bars() {
        if (!settings::get().showEnemyBars) return;
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        char buf[32];
        for (int i = 0; i < g_snap.enemyCount; i++) {
            const auto& e = g_snap.enemies[i];
            if (e.sx < 0) continue;
            ImVec2 p = to_view(e.sx, e.sy);
            std::snprintf(buf, sizeof(buf), "%d", e.hp);
            ImVec2 sz = ImGui::CalcTextSize(buf);
            ImVec2 tl(p.x - sz.x / 2 - 4, p.y - 60);
            dl->AddRectFilled(tl, ImVec2(tl.x + sz.x + 8, tl.y + sz.y + 4), IM_COL32(120, 0, 0, 200), 3.0f);
            dl->AddText(ImVec2(tl.x + 4, tl.y + 2), IM_COL32_WHITE, buf);
        }
    }

    void draw_info_panel() {
        const auto& s = g_snap;
        const auto& T = features::T;
        if (s.flags[features::F_devMenuOpen]) {
            ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x - 10, 10), ImGuiCond_Always, ImVec2(1, 0));
        } else {
            ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_Always);
        }
        ImGui::SetNextWindowBgAlpha(0.55f);
        ImGuiWindowFlags f = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs |
                             ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings;
        if (!ImGui::Begin("##info", nullptr, f)) { ImGui::End(); return; }
        if (!s.inGame) {
            ImGui::TextUnformatted("SilkDebug - not in gameplay");
        } else {
            ImGui::Text("%s  (%.2f, %.2f)", s.scene, (double)s.heroPos.x, (double)s.heroPos.y);
            ImGui::Text("HP %d/%d  Silk %d/%d  Hearts %d", s.health, s.maxHealth, s.silk, s.silkMax, s.silkRegenMax);
            ImGui::Text("Rosaries %d  Shards %d  Needle %d", s.geo, s.shards, s.nailDamage);
            int t = (int)s.playTime;
            ImGui::Text("Time %02d:%02d:%02d  %.1f%%  Slot %d", t / 3600, (t / 60) % 60, t % 60, (double)s.completion, s.profileID);
            ImGui::Text("Timescale %.2f%s  Frames %d", (double)s.timeScale, T.frozen ? " (frozen)" : "", T.frameCounter);
            ImGui::Text("Hazard (%.1f, %.1f)  Bench %s", (double)s.hazardRespawn.x, (double)s.hazardRespawn.y, s.respawnScene);
            char flags[160];
            std::snprintf(flags, sizeof(flags), "%s%s%s%s%s%s%s%s",
                          T.noclip ? "NOCLIP " : "", T.invincible ? "INVULN " : "", T.infiniteHP ? "INF-HP " : "",
                          T.infiniteSilk ? "INF-SILK " : "", T.infiniteTools ? "INF-TOOLS " : "",
                          T.oneHitKill ? "1HK " : "", T.moonJump ? "MOON " : "", s.heroDead ? "DEAD " : "");
            if (flags[0]) ImGui::TextColored(ImVec4(1, 0.8f, 0.3f, 1), "%s", flags);
        }
        ImGui::End();
    }

    void draw_console_overlay() {
        int n = core::console::count();
        ImGuiIO& io = ImGui::GetIO();
        ImGui::SetNextWindowPos(ImVec2(10, io.DisplaySize.y - 10), ImGuiCond_Always, ImVec2(0, 1));
        ImGui::SetNextWindowBgAlpha(0.45f);
        ImGuiWindowFlags f = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs |
                             ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings;
        if (ImGui::Begin("##console_overlay", nullptr, f)) {
            char line[160];
            for (int i = n > 6 ? n - 6 : 0; i < n; i++) {
                if (core::console::line(i, line, sizeof(line))) ImGui::TextUnformatted(line);
            }
        }
        ImGui::End();
    }
}

namespace ui {
    void on_imgui_ready() {
        ImGuiStyle& st = ImGui::GetStyle();
        st.WindowRounding = 6.0f;
        ImGui::GetIO().IniFilename = nullptr;
        g_ready = true;
        core::console::log("Overlay ready - the menu is in the pause menu (Enable Menu) and the inventory");
    }

    void render_frame() {
        if (!g_ready) return;
        handle_input();

        const auto& s = settings::get();
        core::snapshot_read(g_snap);
        bool overlays = (s.showInfo && g_snap.inGame) || s.showConsole || g_snap.boxCount > 0 ||
                        (s.showEnemyBars && g_snap.enemyCount > 0);
        if (!overlays) return;

        ImGuiIO& io = ImGui::GetIO();
        io.FontGlobalScale = s.uiScale;
        io.MouseDrawCursor = false;
        io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;

        ImguiNvnBackend::newFrame();
        ImGui::NewFrame();

        draw_hitboxes();
        draw_enemy_bars();
        if (s.showInfo && g_snap.inGame) draw_info_panel();
        if (s.showConsole) draw_console_overlay();

        ImGui::Render();
        ImguiNvnBackend::renderDrawData(ImGui::GetDrawData());
    }
}
