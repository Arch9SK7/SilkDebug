#include "core/settings.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/core.hpp"
#include "nn/fs.h"
#include "nn/util.h"

namespace settings {
    namespace {
        constexpr const char* kDir1 = "sd:/config";
        constexpr const char* kDir2 = "sd:/config/silksong-debugmod";
        constexpr const char* kPath = "sd:/config/silksong-debugmod/settings.ini";

        Settings g_settings;
        bool g_dirty = false;

        constexpr uint32_t bit(int b) { return 1u << b; }

        void defaults(Settings& s) {
            std::memset(&s, 0, sizeof(s));
            s.menuCombo = bit(8) | bit(5);
            s.noclipSpeed = 1.0f;
            s.uiScale = 1.0f;
            s.showInfo = true;
            s.showConsole = false;
            s.showEnemyBars = false;
            s.hitboxMode = 0;
            s.moonJumpButton = 1;
            s.bindsLocked = false;
            s.menuEnabled = false;
            s.comboOpensTCMenu = false;
            s.mapMaskIcons = false;
            s.mapSpoolIcons = false;
        }

        const char* const kButtonNames[32] = {
            "A", "B", "X", "Y", "L3", "R3", "L", "R", "ZL", "ZR", "+", "-", "Left", "Up", "Right", "Down",
            "LS-L", "LS-U", "LS-R", "LS-D", "RS-L", "RS-U", "RS-R", "RS-D", "SL(L)", "SR(L)", "SL(R)", "SR(R)",
            "?28", "?29", "?30", "?31",
        };
    }

    Settings& get() { return g_settings; }
    void mark_dirty() { g_dirty = true; }

    void describe(uint32_t mask, char* out, int cap) {
        int o = 0;
        out[0] = '\0';
        if (!mask) {
            std::snprintf(out, cap, "-");
            return;
        }
        static const int order[] = {6, 7, 8, 9, 11, 10, 0, 1, 2, 3, 12, 13, 14, 15, 4, 5,
                                    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31};
        for (int b : order) {
            if (!(mask & bit(b))) continue;
            int n = std::snprintf(out + o, cap - o, "%s%s", o ? "+" : "", kButtonNames[b]);
            if (n < 0 || o + n >= cap) break;
            o += n;
        }
    }

    uint32_t bind_for(const char* action) {
        for (int i = 0; i < g_settings.bindCount; i++) {
            if (std::strcmp(g_settings.binds[i].action, action) == 0) return g_settings.binds[i].mask;
        }
        return 0;
    }

    void set_bind(const char* action, uint32_t mask) {
        for (int i = 0; i < g_settings.bindCount; i++) {
            if (std::strcmp(g_settings.binds[i].action, action) == 0) {
                if (mask) {
                    g_settings.binds[i].mask = mask;
                } else {
                    g_settings.binds[i] = g_settings.binds[--g_settings.bindCount];
                }
                g_dirty = true;
                return;
            }
        }
        if (mask && g_settings.bindCount < kMaxBinds) {
            Bind& b = g_settings.binds[g_settings.bindCount++];
            std::strncpy(b.action, action, sizeof(b.action) - 1);
            b.action[sizeof(b.action) - 1] = '\0';
            b.mask = mask;
            g_dirty = true;
        }
    }

    static void apply_line(char* line) {
        char* eq = std::strchr(line, '=');
        if (!eq) return;
        *eq = '\0';
        const char* key = line;
        const char* val = eq + 1;
        Settings& s = g_settings;
        if (!std::strcmp(key, "menuCombo")) s.menuCombo = (uint32_t)std::strtoul(val, nullptr, 0);
        else if (!std::strcmp(key, "noclipSpeed")) s.noclipSpeed = std::strtof(val, nullptr);
        else if (!std::strcmp(key, "uiScale")) s.uiScale = std::strtof(val, nullptr);
        else if (!std::strcmp(key, "showInfo")) s.showInfo = std::atoi(val) != 0;
        else if (!std::strcmp(key, "showConsole")) s.showConsole = std::atoi(val) != 0;
        else if (!std::strcmp(key, "showEnemyBars")) s.showEnemyBars = std::atoi(val) != 0;
        else if (!std::strcmp(key, "hitboxMode")) s.hitboxMode = std::atoi(val);
        else if (!std::strcmp(key, "moonJumpButton")) s.moonJumpButton = std::atoi(val);
        else if (!std::strcmp(key, "bindsLocked")) s.bindsLocked = std::atoi(val) != 0;
        else if (!std::strcmp(key, "menuEnabled")) s.menuEnabled = std::atoi(val) != 0;
        else if (!std::strcmp(key, "comboOpensTCMenu")) s.comboOpensTCMenu = std::atoi(val) != 0;
        else if (!std::strcmp(key, "mapMaskIcons")) s.mapMaskIcons = std::atoi(val) != 0;
        else if (!std::strcmp(key, "mapSpoolIcons")) s.mapSpoolIcons = std::atoi(val) != 0;
        else if (!std::strncmp(key, "bind.", 5)) set_bind(key + 5, (uint32_t)std::strtoul(val, nullptr, 0));
    }

    void load() {
        defaults(g_settings);
        nn::fs::FileHandle h{};
        if ((nn::fs::OpenFile(&h, kPath, nn::fs::OpenMode_Read) != 0)) {
            core::console::log("No settings file yet, using defaults");
            return;
        }
        long size = 0;
        nn::fs::GetFileSize(&size, h);
        static char buf[16 * 1024];
        if (size > (long)sizeof(buf) - 1) size = sizeof(buf) - 1;
        nn::fs::ReadFile(h, 0, buf, size);
        nn::fs::CloseFile(h);
        buf[size] = '\0';

        char* p = buf;
        while (*p) {
            char* end = std::strchr(p, '\n');
            if (end) *end = '\0';
            size_t n = std::strlen(p);
            while (n && (p[n - 1] == '\r' || p[n - 1] == ' ')) p[--n] = '\0';
            if (*p && *p != '#') apply_line(p);
            if (!end) break;
            p = end + 1;
        }
        if (g_settings.menuCombo == 0) g_settings.menuCombo = bit(8) | bit(5);
        if (g_settings.uiScale < 0.5f || g_settings.uiScale > 3.0f) g_settings.uiScale = 1.0f;
        g_dirty = false;
        core::console::log("Loaded settings (%d binds)", g_settings.bindCount);
    }

    void save() {
        static char buf[16 * 1024];
        const Settings& s = g_settings;
        int o = std::snprintf(buf, sizeof(buf),
                              "# SilkDebug settings - button masks are NpadButton bits\n"
                              "menuCombo=0x%X\nnoclipSpeed=%.2f\nuiScale=%.2f\nshowInfo=%d\nshowConsole=%d\n"
                              "showEnemyBars=%d\nhitboxMode=%d\nmoonJumpButton=%d\nbindsLocked=%d\nmenuEnabled=%d\ncomboOpensTCMenu=%d\nmapMaskIcons=%d\nmapSpoolIcons=%d\n",
                              s.menuCombo, (double)s.noclipSpeed, (double)s.uiScale, s.showInfo, s.showConsole,
                              s.showEnemyBars, s.hitboxMode, s.moonJumpButton, s.bindsLocked, s.menuEnabled, s.comboOpensTCMenu, s.mapMaskIcons, s.mapSpoolIcons);
        for (int i = 0; i < s.bindCount && o < (int)sizeof(buf) - 64; i++) {
            o += std::snprintf(buf + o, sizeof(buf) - o, "bind.%s=0x%X\n", s.binds[i].action, s.binds[i].mask);
        }

        nn::fs::CreateDirectory(kDir1);
        nn::fs::CreateDirectory(kDir2);
        nn::fs::DeleteFile(kPath);
        if ((nn::fs::CreateFile(kPath, o) != 0)) {
            core::console::log("Could not create %s", kPath);
            return;
        }
        nn::fs::FileHandle h{};
        if ((nn::fs::OpenFile(&h, kPath, nn::fs::OpenMode_Write) != 0)) return;
        nn::fs::WriteFile(h, 0, buf, o, nn::fs::WriteOption::CreateOption(nn::fs::WriteOptionFlag_Flush));
        nn::fs::CloseFile(h);
        g_dirty = false;
    }

    void save_if_dirty() {
        if (g_dirty) save();
    }
}
