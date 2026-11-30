#pragma once

#include <atomic>
#include <cstdint>

#include "il2cpp/il2cpp_types.hpp"

namespace core {
    struct SpinLock {
        std::atomic_flag f = ATOMIC_FLAG_INIT;
        void lock() { while (f.test_and_set(std::memory_order_acquire)) {} }
        void unlock() { f.clear(std::memory_order_release); }
    };

    struct Guard {
        SpinLock& l;
        explicit Guard(SpinLock& lock) : l(lock) { l.lock(); }
        ~Guard() { l.unlock(); }
    };

    struct Request { int16_t action; int32_t arg; };
    void enqueue(int action, int arg = 0);
    int drain(Request* out, int max);

    namespace console {
        void log(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
        bool line(int i, char* out, int cap);
        int count();
        uint32_t generation();
        void clear();
    }

    constexpr int kMaxEnemies = 48;
    constexpr int kMaxBoxes = 384;

    struct EnemyInfo {
        char name[40];
        int hp;
        float sx, sy;
        uint32_t handle;
    };

    struct Box {
        float x0, y0, x1, y1;
        uint8_t kind;
    };

    enum HitboxKind : uint8_t { HB_Hero, HB_Enemy, HB_Danger, HB_Trigger, HB_Terrain, HB_Other };

    struct Snapshot {
        bool runtimeOk;
        bool inGame;
        bool heroExists;
        char scene[64];
        il2::Vector3 heroPos;
        int health, maxHealth, maxHealthBase, silk, silkMax, silkRegenMax;
        int geo, shards, heartPieces, spoolParts;
        int nailUpgrades, nailDamage, kitUpgrades, pouchUpgrades;
        float playTime, completion;
        int profileID;
        char respawnScene[64];
        il2::Vector3 hazardRespawn;
        float timeScale;
        float zoom;
        bool heroDead, heroInvulnerable, transitioning;

        bool flags[64];

        int enemyCount;
        EnemyInfo enemies[kMaxEnemies];

        int boxCount;
        Box boxes[kMaxBoxes];
        float screenW, screenH;

        uint32_t frame;
    };

    Snapshot& snapshot_back();
    void snapshot_publish();
    void snapshot_read(Snapshot& out);
}
