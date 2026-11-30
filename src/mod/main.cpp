#include <cstring>

#include "exlaunch.hpp"

#include "core/core.hpp"
#include "core/settings.hpp"
#include "game/offsets.hpp"
#include "hooks/hooks.hpp"
#include "logger/logger.h"
#include "nn/fs.h"
#include "ui/ui.hpp"

#ifndef SILKDEBUG_IMGUI
#define SILKDEBUG_IMGUI 1
#endif
#ifndef SILKDEBUG_GAME_HOOKS
#define SILKDEBUG_GAME_HOOKS 1
#endif

namespace {
    char g_buildProblem[160] = "";

    constexpr const char* kLogPath = "sd:/config/silksong-debugmod/boot.log";
    long g_logPos = -1;
    bool g_sdReady = false;

    void file_write(const char* msg) {
        if (!g_sdReady) return;
        nn::fs::FileHandle h{};
        if (g_logPos < 0) {
            nn::fs::CreateDirectory("sd:/config");
            nn::fs::CreateDirectory("sd:/config/silksong-debugmod");
            nn::fs::DeleteFile(kLogPath);
            nn::fs::CreateFile(kLogPath, 0);
            g_logPos = 0;
        }
        if (nn::fs::OpenFile(&h, kLogPath, nn::fs::OpenMode_Write | nn::fs::OpenMode_Append) != 0) return;
        long n = (long)std::strlen(msg);
        nn::fs::WriteFile(h, g_logPos, msg, n, nn::fs::WriteOption::CreateOption(nn::fs::WriteOptionFlag_Flush));
        nn::fs::CloseFile(h);
        g_logPos += n;
    }
}

HOOK_DEFINE_TRAMPOLINE(MainInitHook) {
    static void Callback() {
        nn::fs::MountSdCardForDebug("sd");
        g_sdReady = true;
        file_write("[boot] nnMain reached, SD mounted\n");

        char line[192];
        for (int i = 0; core::console::line(i, line, sizeof(line) - 1); i++) {
            std::strcat(line, "\n");
            file_write(line);
        }
        Logger::addListener(file_write);

        settings::load();
        if (g_buildProblem[0]) {
            core::console::log("WRONG GAME BUILD: %s. Game hooks NOT installed; regenerate offsets.hpp.", g_buildProblem);
        } else {
            core::console::log("SilkDebug ready (%d required symbols missing)", gen::kMissingRequired);
        }
        Logger::log("[boot] calling game nnMain\n");
        Orig();
    }
};

HOOK_DEFINE_REPLACE(NoAction) {
    static void Callback() {}
};

extern "C" void exl_main(void* x0, void* x1) {
    exl::hook::Initialize();
    core::console::log("[boot] exl_main: SilkDebug %s%s", SILKDEBUG_IMGUI ? "menu " : "", SILKDEBUG_GAME_HOOKS ? "game-hooks" : "");

    NoAction::InstallAtSymbol("_ZN2nn2fs12SetAllocatorEPFPvmEPFvS1_mE");
    MainInitHook::InstallAtSymbol("nnMain");
    core::console::log("[boot] exl_main: nnMain hooked");

#if SILKDEBUG_GAME_HOOKS
    if (hooks::verify_build(g_buildProblem, sizeof(g_buildProblem))) {
        hooks::install_game_hooks();
        core::console::log("[boot] exl_main: game hooks installed");
    } else {
        core::console::log("[boot] exl_main: build mismatch, game hooks skipped");
    }
#endif

#if SILKDEBUG_IMGUI
    ui::install_imgui_hooks();
    core::console::log("[boot] exl_main: NVN/ImGui hooks installed");
#endif
}

extern "C" NORETURN void exl_exception_entry() {
    EXL_ABORT(0x420);
}
