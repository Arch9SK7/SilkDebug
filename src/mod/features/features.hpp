#pragma once

#include "core/core.hpp"

namespace features {
    struct Toggles {
        bool infiniteHP;
        bool infiniteSilk;
        bool infiniteTools;
        bool invincible;
        bool noclip;
        bool heroColliderDisabled;
        bool cameraFollow;
        bool freeEquip;
        bool hudHidden;
        bool heroHidden;
        bool heroLightHidden;
        bool cameraShakeOff;
        bool vignetteOff;
        int extraNailDamage;
        float timeScale;
        bool frozen;
        int frameCounter;
        bool oneHitKill;
        bool moonJump;
        float speedMult;
    };
    extern Toggles T;

    enum Flag {
        F_infiniteAirJump, F_isInvincible, F_blackThreadWorld,
        F_hasDash, F_hasBrolly, F_hasWalljump, F_hasNeedolin, F_hasHarpoonDash, F_hasDoubleJump,
        F_hasSuperJump, F_beastlingCall, F_elegy, F_hasChargeSlash,
        F_allMaps, F_allStations, F_cursed, F_cloakless,
        F_devCheats, F_devMenuOpen, F_debugColliders, F_tcDebugMenu,
        F_Count
    };

    struct Action {
        const char* id;
        const char* label;
        const char* category;
        void (*run)(int arg);
        int (*state)(const core::Snapshot& s);
        bool (*available)();
        bool closesMenu = false;
    };

    const Action* actions();
    int action_count();
    int find_action(const char* id);
    const char* const* categories(int* count);

    struct SubList {
        const char* actionId;
        const char* title;
        int (*count)();
        const char* (*label)(int i);
        int (*state)(int i);
        const char* toggleId;
        const char* onWord;
        const char* offWord;
        const char* help;
    };
    const SubList* sublist_for(const char* actionId);

    void tick();

    void enemy_kill(int handle);
    void enemy_set_hp(int handle, int hp);

    extern std::atomic<bool> g_wantEnemies;
}
