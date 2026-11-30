#pragma once

#include <cstdint>

namespace settings {
    constexpr int kMaxBinds = 96;

    struct Bind {
        char action[40];
        uint32_t mask;
    };

    struct Settings {
        uint32_t menuCombo;
        float noclipSpeed;
        float uiScale;
        bool showInfo;
        bool showConsole;
        bool showEnemyBars;
        int hitboxMode;
        int moonJumpButton;
        bool bindsLocked;
        bool menuEnabled;
        bool comboOpensTCMenu;
        bool mapMaskIcons;
        bool mapSpoolIcons;
        int bindCount;
        Bind binds[kMaxBinds];
    };

    Settings& get();
    void load();
    void save();
    void mark_dirty();
    void save_if_dirty();

    uint32_t bind_for(const char* action);
    void set_bind(const char* action, uint32_t mask);

    void describe(uint32_t mask, char* out, int cap);
}
