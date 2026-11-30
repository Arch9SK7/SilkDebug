#include "features/ingame_menu.hpp"

#include <cstring>
#include <initializer_list>

#include "core/core.hpp"
#include "core/settings.hpp"
#include "game/game.hpp"

using namespace game;
using core::console::log;

namespace ingame {
    namespace {
        constexpr const char* kButtonName = "SilkDebug Menu Toggle";
        constexpr const char* kLabelOff = "Enable Menu";
        constexpr const char* kLabelOn = "Disable Menu";

        constexpr int kContinue = 0;
        constexpr int kOptions = 1;
        constexpr int kQuit = 2;

        struct Navigation {
            int32_t mode;
            bool wrapAround;
            Object* selectOnUp;
            Object* selectOnDown;
            Object* selectOnLeft;
            Object* selectOnRight;
        };
        static_assert(sizeof(Navigation) == 0x28, "UnityEngine.UI.Navigation layout");
        constexpr int32_t kNavExplicit = 4;

        Object* pause_button_type() { return il2::type_by_name(OBF("UnityEngine.UI.PauseMenuButton, Assembly-CSharp")); }

        Object* ui_loaded() {
            Object** inst = SFIELD(Object*, T_UIManager, UI__instance);
            Object* u = inst ? *inst : nullptr;
            return il2::alive(u) ? u : nullptr;
        }

        bool apis_ok() {
            return gen::t::T_UIManager != 0 && gen::f::UI__instance >= 0 && UI_pauseMenuScreen::available && PMB_pauseButtonType::available &&
                   HAS(Component_GetComponentsInChildren) && HAS(Object_Instantiate_Parent) &&
                   HAS(Object_DestroyImmediate) && HAS(Object_set_name) && HAS(Transform_get_parent) &&
                   HAS(Transform_GetSiblingIndex) && HAS(Transform_SetSiblingIndex) && HAS(GameObject_get_activeSelf) &&
                   HAS(Selectable_get_navigation) && HAS(Selectable_set_navigation) && HAS(Transform_get_position) &&
                   HAS(Transform_set_position) && HAS(Type_GetType);
        }

        Object* pause_screen() {
            Object* u = ui_loaded();
            if (!u) return nullptr;
            Object* s = UI_pauseMenuScreen::get(u);
            return il2::alive(s) ? s : nullptr;
        }

        bool is_ours(Object* component) {
            if (!il2::alive(component)) return false;
            char buf[48];
            name_of(component, buf, sizeof(buf));
            return std::strcmp(buf, kButtonName) == 0;
        }

        il2::Array<Object*>* children_of_type(Object* component, Object* type) {
            if (!il2::alive(component) || !type) return nullptr;
            return CALL(il2::Array<Object*>*, Component_GetComponentsInChildren, component, type, true);
        }

        struct PauseButtons {
            Object* cont = nullptr;
            Object* options = nullptr;
            Object* quit = nullptr;
            Object* ours = nullptr;
        };

        void collect(Object* screen, PauseButtons& b) {
            b = PauseButtons{};
            for (Object* c : il2::elements<Object*>(children_of_type(screen, pause_button_type()))) {
                if (!il2::alive(c)) continue;
                if (is_ours(c)) {
                    if (!b.ours) b.ours = c;
                    continue;
                }
                Object* go = game_object(c);
                if (!go || !CALL(bool, GameObject_get_activeSelf, go)) continue;
                switch (PMB_pauseButtonType::get(c, -1)) {
                    case kContinue: if (!b.cont) b.cont = c; break;
                    case kOptions:  if (!b.options) b.options = c; break;
                    case kQuit:     if (!b.quit) b.quit = c; break;
                    default: break;
                }
            }
        }

        void strip_localisation(Object* button) {
            Object* types[2] = {
                il2::type_by_name(OBF("PlatformSpecificLocalisation, Assembly-CSharp")),
                il2::type_by_name(OBF("AutoLocalizeTextUI, Assembly-CSharp")),
            };
            for (Object* t : types) {
                if (!t) continue;
                for (Object* c : il2::elements<Object*>(children_of_type(button, t))) {
                    if (il2::alive(c)) CALL(void, Object_DestroyImmediate, c);
                }
            }
        }

        int set_label(Object* button, const char* text) {
            il2::String* s = il2::str(text);
            int n = 0;
            if (Object* t = il2::type_of(gen::t::T_UIText)) {
                for (Object* c : il2::elements<Object*>(children_of_type(button, t))) {
                    if (il2::alive(c)) { CALL(void, UIText_set_text, c, s); n++; }
                }
            }
            if (n == 0 && HAS(TMPText_set_text)) {
                if (Object* t = il2::type_of(gen::t::T_TMPText)) {
                    for (Object* c : il2::elements<Object*>(children_of_type(button, t))) {
                        if (il2::alive(c)) { CALL(void, TMPText_set_text, c, s); n++; }
                    }
                }
            }
            return n;
        }

        il2::Vector3 add(il2::Vector3 a, il2::Vector3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
        il2::Vector3 sub(il2::Vector3 a, il2::Vector3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }

        bool has_layout_group(Object* parentTransform) {
            Object* t = il2::type_by_name(OBF("UnityEngine.UI.LayoutGroup, UnityEngine.UI"));
            if (!t || !il2::alive(parentTransform)) return false;
            return il2::alive(CALL(Object*, Component_GetComponent, parentTransform, t));
        }

        Object* inject(Object* screen, const PauseButtons& b) {
            Object* optT = transform(b.options);
            Object* quitT = transform(b.quit);
            if (!optT || !quitT) return nullptr;
            Object* parent = CALL(Object*, Transform_get_parent, optT);
            if (!il2::alive(parent)) return nullptr;

            Object* clone = CALL(Object*, Object_Instantiate_Parent, b.options, parent);
            if (!il2::alive(clone)) {
                log("[menu] could not clone the Options button");
                return nullptr;
            }
            Object* cloneGo = game_object(clone);
            Object* cloneT = transform(clone);
            if (!cloneGo || !cloneT) return nullptr;
            CALL(void, Object_set_name, cloneGo, il2::str(kButtonName));
            strip_localisation(clone);

            bool sameParent = CALL(Object*, Transform_get_parent, quitT) == parent;
            if (sameParent) CALL(void, Transform_SetSiblingIndex, cloneT, CALL(int32_t, Transform_GetSiblingIndex, quitT));

            if (sameParent && has_layout_group(parent)) {
                log("[menu] pause buttons are laid out automatically; only the order was changed");
            } else {
                il2::Vector3 po = position(optT);
                il2::Vector3 pq = position(quitT);
                il2::Vector3 step = sub(pq, po);
                set_position(cloneT, pq);
                set_position(quitT, add(pq, step));
                Object* fleur = MS_bottomFleur::get(screen);
                if (il2::alive(fleur)) set_position(fleur, add(position(fleur), step));
            }
            return clone;
        }

        void link(Object* sel, Object* up, Object* down) {
            if (!il2::alive(sel)) return;
            Navigation n = CALL(Navigation, Selectable_get_navigation, sel);
            n.mode = kNavExplicit;
            n.selectOnUp = up;
            n.selectOnDown = down;
            CALL(void, Selectable_set_navigation, sel, n);
        }

        void link_navigation(const PauseButtons& b) {
            Object* order[4];
            int n = 0;
            for (Object* o : {b.cont, b.options, b.ours, b.quit}) {
                if (o) order[n++] = o;
            }
            if (n < 2) return;
            Navigation first = CALL(Navigation, Selectable_get_navigation, order[0]);
            bool wrap = first.wrapAround || (first.mode == kNavExplicit && first.selectOnUp == order[n - 1]);
            for (int i = 0; i < n; i++) {
                Object* up = i > 0 ? order[i - 1] : (wrap ? order[n - 1] : nullptr);
                Object* down = i < n - 1 ? order[i + 1] : (wrap ? order[0] : nullptr);
                link(order[i], up, down);
            }
        }

        PauseButtons g_cur;

        bool cur_alive() {
            return il2::alive(g_cur.ours) && il2::alive(g_cur.options) && il2::alive(g_cur.quit) &&
                   (!g_cur.cont || il2::alive(g_cur.cont));
        }

        void keep_linked() {
            if (!cur_alive()) return;
            Navigation n = CALL(Navigation, Selectable_get_navigation, g_cur.options);
            if (n.mode != kNavExplicit || n.selectOnDown != g_cur.ours) link_navigation(g_cur);
        }

        void refresh_pause_entry() {
            static bool s_warned = false;
            if (!apis_ok()) {
                if (!s_warned) { s_warned = true; log("[menu] pause-menu entry unavailable in this game build"); }
                return;
            }
            Object* screen = pause_screen();
            if (!screen) return;

            PauseButtons b;
            collect(screen, b);
            if (!b.ours) {
                if (!b.options || !b.quit) {
                    if (!s_warned) { s_warned = true; log("[menu] pause menu layout not recognised; entry not added"); }
                    return;
                }
                b.ours = inject(screen, b);
                if (!b.ours) return;
                log("[menu] added \"%s\" to the pause menu", kLabelOff);
            }
            if (set_label(b.ours, settings::get().menuEnabled ? kLabelOn : kLabelOff) == 0) {
                static bool s_noText = false;
                if (!s_noText) { s_noText = true; log("[menu] pause entry has no text component to label"); }
            }
            link_navigation(b);
            g_cur = b;
        }
    }

    void tick() {
        tick_recon();
        tick_tab();
        tick_list();
        tick_map_icons();
        if (!apis_ok() || !UI_uiState::available) return;
        Object* u = ui_loaded();
        if (!u) return;

        static int s_lastState = -1;
        static int s_frames = 0;
        int state = UI_uiState::get(u);
        bool paused = state == gen::e::E_UIState_PAUSED;
        if (paused && s_lastState != gen::e::E_UIState_PAUSED) s_frames = 4;
        s_lastState = state;
        if (!paused) {
            g_cur = PauseButtons{};
            return;
        }
        if (s_frames > 0) {
            s_frames--;
            refresh_pause_entry();
        } else {
            keep_linked();
        }
    }

    bool on_pause_submit(Object* button) {
        if (!is_ours(button)) return false;
        if (HAS(Selectable_get_interactable) && !CALL(bool, Selectable_get_interactable, button)) return true;

        auto& st = settings::get();
        st.menuEnabled = !st.menuEnabled;
        settings::mark_dirty();
        settings::save();
        set_label(button, st.menuEnabled ? kLabelOn : kLabelOff);

        Object* flash = PMB_flashEffect::get(button);
        if (il2::alive(flash)) {
            il2::String* trig = il2::str("Flash");
            CALL(void, Animator_ResetTrigger, flash, trig);
            CALL(void, Animator_SetTrigger, flash, trig);
        }
        CALL(void, MSel_PlaySubmitSound, button);

        log("[menu] in-game menu %s", st.menuEnabled ? "enabled" : "disabled");
        return true;
    }
}
