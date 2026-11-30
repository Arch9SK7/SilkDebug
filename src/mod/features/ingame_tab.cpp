#include <cstring>

#include "core/core.hpp"
#include "core/settings.hpp"
#include "features/ingame_menu.hpp"
#include "game/game.hpp"

using namespace game;
using core::console::log;

namespace ingame {
    namespace {
        constexpr const char* kPaneName = "SilkDebug Pane";
        constexpr const char* kTitle = "SilkDebug";
        constexpr int kJournal = 3;

        Object* g_list = nullptr;
        Object* g_pane = nullptr;
        int g_index = -1;
        bool g_reopenOnOurs = false;

        Object* pane_list() {
            Object** inst = SFIELD(Object*, T_InventoryPaneList, IPL__instance);
            Object* pl = inst ? *inst : nullptr;
            return il2::alive(pl) ? pl : nullptr;
        }

        bool apis_ok() {
            return gen::t::T_InventoryPaneList != 0 && gen::f::IPL__instance >= 0 && IPL_panes::available &&
                   HAS(Array_CreateInstance) && HAS(IPLD_PreInstantiate) && HAS(Object_Instantiate_Parent) &&
                   HAS(Object_set_name) && HAS(Transform_get_parent) && HAS(Type_GetType) &&
                   HAS(Hook_IP_get_IsAvailable) && PD_currentInvPane::available && PD_isInventoryOpen::available;
        }

        il2::Array<Object*>* panes_of(Object* pl) {
            return reinterpret_cast<il2::Array<Object*>*>(IPL_panes::get(pl));
        }

        bool is_named_ours(Object* o) {
            if (!il2::alive(o)) return false;
            char buf[48];
            name_of(o, buf, sizeof(buf));
            return std::strcmp(buf, kPaneName) == 0;
        }

        bool still_in_place(Object* pl) {
            auto* arr = panes_of(pl);
            return arr && g_index >= 0 && g_index < (int)arr->max_length && arr->items[g_index] == g_pane &&
                   il2::alive(g_pane);
        }

        void insert(Object* pl) {
            g_pane = nullptr;
            g_index = -1;
            auto* arr = panes_of(pl);
            if (!arr) return;
            int n = (int)arr->max_length;

            for (int i = 0; i < n; i++) {
                if (is_named_ours(arr->items[i])) {
                    g_pane = arr->items[i];
                    g_index = i;
                    return;
                }
            }
            if (n <= kJournal || !il2::alive(arr->items[kJournal])) {
                log("[menu] inventory layout not recognised; SilkDebug tab not added");
                return;
            }

            Object* src = arr->items[kJournal];
            Object* parent = CALL(Object*, Transform_get_parent, transform(src));
            if (!il2::alive(parent)) return;
            Object* paneType = il2::type_by_name(OBF("InventoryPane, Assembly-CSharp"));
            if (!paneType) return;
            auto* grown = reinterpret_cast<il2::Array<Object*>*>(CALL(Object*, Array_CreateInstance, paneType, n + 1));
            if (!grown || (int)grown->max_length != n + 1) {
                log("[menu] could not grow the inventory pane list");
                return;
            }

            Object* clone = CALL(Object*, Object_Instantiate_Parent, src, parent);
            if (!il2::alive(clone)) {
                log("[menu] could not copy the Journal pane");
                return;
            }
            CALL(void, Object_set_name, game_object(clone), il2::str(kPaneName));
            IP_hasNewPDBool::set(clone, nullptr);
            if (Object* inputType = il2::type_by_name(OBF("InventoryPaneInput, Assembly-CSharp"))) {
                Object* input = CALL(Object*, GameObject_GetComponent, game_object(clone), inputType);
                if (il2::alive(input)) IPI_paneControl::set(input, -1);
            }

            for (int i = 0; i < n; i++) grown->items[i] = arr->items[i];
            grown->items[n] = clone;
            IPL_panes::set(pl, reinterpret_cast<Object*>(grown));

            Object* display = IPL_paneListDisplay::get(pl);
            if (il2::alive(display)) CALL(void, IPLD_PreInstantiate, display, n + 1);

            apply_tab_icon(clone);

            g_pane = clone;
            g_index = n;
            log("[menu] added the SilkDebug tab to the inventory (pane %d)", n);
        }

        void keep_title() {
            Object* pl = g_list;
            if (!HAS(TMPText_set_text) || !IPB_IsPaneActive::get(g_pane)) return;
            Object* text = IPL_currentPaneText::get(pl);
            if (!il2::alive(text)) return;
            if (HAS(TMPText_get_text) && il2::str_eq(CALL(il2::String*, TMPText_get_text, text), kTitle)) return;
            CALL(void, TMPText_set_text, text, il2::str(kTitle));
        }
    }

    void tick_tab() {
        if (!apis_ok()) return;
        Object* pl = pane_list();
        if (!pl) {
            g_list = nullptr;
            g_pane = nullptr;
            g_index = -1;
            return;
        }
        if (pl != g_list || !still_in_place(pl)) {
            g_list = pl;
            insert(pl);
        }
        if (!g_pane) return;

        Object* p = pd();
        if (!p) return;
        bool open = PD_isInventoryOpen::get(p);
        if (!open) {
            if (PD_currentInvPane::get(p) >= g_index) {
                g_reopenOnOurs = PD_currentInvPane::get(p) == g_index;
                PD_currentInvPane::set(p, 0);
            }
        } else {
            keep_title();
        }
    }

    Object* our_pane() { return il2::alive(g_pane) ? g_pane : nullptr; }

    int our_pane_available(Object* pane) {
        if (!pane || pane != g_pane) return -1;
        return settings::get().menuEnabled ? 1 : 0;
    }

    void reopen_hint(bool opening) {
        if (!opening || !g_reopenOnOurs || !g_pane || !settings::get().menuEnabled) return;
        g_reopenOnOurs = false;
        if (Object* p = pd()) PD_currentInvPane::set(p, g_index);
    }
}
