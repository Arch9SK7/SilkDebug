cmake_minimum_required(VERSION 3.21)
project(subsdk CXX C ASM)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_C_STANDARD 17)

## Error if not using switch toolchain file
if (NOT SWITCH)
    message(FATAL_ERROR "Not targeting switch, make sure to specify -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain.cmake")
endif ()


include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/modules.cmake)

# Apply user config (title ID, logger IP, FTP)
if (NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/config.cmake)
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/config.cmake.template ${CMAKE_CURRENT_SOURCE_DIR}/config.cmake)
endif ()
include(${CMAKE_CURRENT_SOURCE_DIR}/config.cmake)

# The offsets header is produced by tools/gen_offsets.py from your own Il2CppDumper output.
if (NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/src/mod/game/offsets.hpp)
    message(FATAL_ERROR
        "src/mod/game/offsets.hpp is missing.\n"
        "Generate it first:  python3 tools/gen_offsets.py --dump dump.cs --script script.json [--nso main.nso]")
endif ()

option(SILKDEBUG_PROTECT "Obfuscate the module: hidden symbols, encoded game offsets, no hook names in logs" ON)

if (SILKDEBUG_PROTECT)
    string(RANDOM LENGTH 16 ALPHABET 0123456789ABCDEF SILKDEBUG_OBF_SEED)
    file(WRITE ${CMAKE_BINARY_DIR}/generated/obf_seed.h
        "#pragma once\n#define SILKDEBUG_OBF_SEED 0x${SILKDEBUG_OBF_SEED}ull\n")
    add_compile_options(
        $<$<COMPILE_LANGUAGE:CXX>:-fvisibility-inlines-hidden>
        -fvisibility=hidden
        -ffile-prefix-map=${CMAKE_SOURCE_DIR}=.
    )
else ()
    file(WRITE ${CMAKE_BINARY_DIR}/generated/obf_seed.h "#pragma once\n")
endif ()
include_directories(${CMAKE_BINARY_DIR}/generated)

# Logger
add_custom_target(
    logger
    COMMAND python3 ${CMAKE_SOURCE_DIR}/scripts/logger_server.py ${LOGGER_PORT}
    USES_TERMINAL
)

add_module(
        9                               # subsdk index (subsdk9 is unused by Unity titles)
        SilkDebug                       # Module name
        INCLUDE include/nn
                include
        SOURCE src/common/
               src/common/exlaunch/
               src/mod/
        SOURCE_SHALLOW imgui/
        EMBED_BINARIES embedded_files/shaders/imgui.bin
)
if (SILKDEBUG_PROTECT)
    set(SILKDEBUG_LINKER_ARGS LINKER_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/module/module_protect.ld)
else ()
    set(SILKDEBUG_LINKER_ARGS)
endif ()
add_module_variant(
        SilkDebug
        Silksong
        ${SILKSONG_TITLE_ID}
        "Hollow Knight Silksong"
        ${SILKDEBUG_LINKER_ARGS}
)
if (SILKDEBUG_PROTECT)
    add_custom_command(
        TARGET SilkDebug_Silksong POST_BUILD
        COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/tools/seal_rodata.py $<TARGET_FILE:SilkDebug_Silksong> 0x${SILKDEBUG_OBF_SEED}
        VERBATIM
    )
endif ()

# Crash bisecting: turn subsystems off without touching code (see the bisect-* presets)
option(SILKDEBUG_IMGUI "Install the NVN/ImGui menu hooks" ON)
option(SILKDEBUG_GAME_HOOKS "Install the game (il2cpp) hooks" ON)

add_compile_definitions(
    DEBUG_BUILD=$<CONFIG:Debug>
    SILKDEBUG_IMGUI=$<BOOL:${SILKDEBUG_IMGUI}>
    SILKDEBUG_GAME_HOOKS=$<BOOL:${SILKDEBUG_GAME_HOOKS}>
    SILKDEBUG_PROTECT=$<BOOL:${SILKDEBUG_PROTECT}>
)
