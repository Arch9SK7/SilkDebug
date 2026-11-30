#pragma once

#include <cstdint>

#include "il2cpp/il2cpp_types.hpp"

namespace ingame {
    void tick();

    bool on_pause_submit(il2::Object* button);

    void on_inventory_open(bool open);
    void tick_recon();

    void tick_tab();
    int our_pane_available(il2::Object* pane);
    void reopen_hint(bool opening);
    il2::Object* our_pane();
    void apply_tab_icon(il2::Object* pane);
    bool object_new_ok();
    il2::Object* object_new(void* klass);
    il2::Object* png_sprite(const uint8_t* png, long size, float pixelsPerUnit);
    void tick_map_icons();
    int scene_bool(const char* scene, const char* id);
    bool scene_bool_set(const char* scene, const char* id, bool value);

    void tick_list();
    bool on_pane_direction(il2::Object* input, int direction);
    bool on_pane_submit(il2::Object* input);
    bool sublist_open(const char* actionId);
    il2::Object* cursor_target(il2::Object* cursor, il2::Object* target);
}
