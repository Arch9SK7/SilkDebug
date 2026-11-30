#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "core/core.hpp"
#include "core/settings.hpp"
#include "features/ingame_menu.hpp"
#include "game/game.hpp"
#include "nn/fs.h"

using namespace game;
using core::console::log;

namespace ingame {
    namespace {
        constexpr const char* kDumpDir1 = "sd:/config";
        constexpr const char* kDumpDir2 = "sd:/config/silksong-debugmod";
        constexpr const char* kDumpPath = "sd:/config/silksong-debugmod/inventory_dump.txt";

        constexpr int kCap = 768 * 1024;
        char g_buf[kCap];
        int g_len = 0;
        bool g_full = false;

        void out(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
        void out(const char* fmt, ...) {
            if (g_full) return;
            va_list ap;
            va_start(ap, fmt);
            int n = std::vsnprintf(g_buf + g_len, kCap - g_len, fmt, ap);
            va_end(ap);
            if (n < 0 || g_len + n >= kCap - 64) {
                g_full = true;
                g_len += std::snprintf(g_buf + g_len, kCap - g_len, "\n... output truncated ...\n");
                return;
            }
            g_len += n;
        }

        void indent(int depth) {
            for (int i = 0; i < depth; i++) out("  ");
        }

        const char* s8(il2::String* s) {
            static char bufs[4][160];
            static int k = 0;
            char* b = bufs[k++ & 3];
            if (!s) { std::strcpy(b, "<null>"); return b; }
            il2::to_utf8(s, b, sizeof(bufs[0]));
            return b;
        }

        const char* obj_name(Object* o) {
            static char bufs[2][96];
            static int k = 0;
            char* b = bufs[k++ & 1];
            if (!il2::alive(o)) { std::strcpy(b, "<none>"); return b; }
            name_of(o, b, sizeof(bufs[0]));
            return b;
        }

        const char* cls(const void* o) {
            const char* c = il2::class_name(o);
            return c ? c : "?";
        }

        bool active_self(Object* t) {
            Object* go = game_object(t);
            return go && CALL(bool, GameObject_get_activeSelf, go);
        }

        template <typename T>
        T rd(const void* obj, int off) {
            T v{};
            if (obj && off >= 0) std::memcpy(&v, static_cast<const char*>(obj) + off, sizeof(T));
            return v;
        }

        const char* short_type(const char* full) {
            const char* dot = std::strrchr(full, '.');
            return dot ? dot + 1 : full;
        }

        void dump_fsm(Object* pfsm, int depth, bool detail) {
            Object* fsm = rd<Object*>(pfsm, gen::f::PFSM_fsm);
            indent(depth);
            if (!fsm) { out("FSM <no Fsm>\n"); return; }
            out("FSM '%s'  start='%s'  active='%s'%s\n", s8(rd<il2::String*>(fsm, gen::f::Fsm_name)),
                s8(rd<il2::String*>(fsm, gen::f::Fsm_startState)), s8(rd<il2::String*>(fsm, gen::f::Fsm_activeStateName)),
                rd<bool>(fsm, gen::f::Fsm_initialized) ? "" : "  (not initialised)");
            if (!detail) return;
            for (Object* st : il2::elements<Object*>(rd<Object*>(fsm, gen::f::Fsm_states))) {
                if (!st) continue;
                indent(depth + 1);
                out("state '%s'", s8(rd<il2::String*>(st, gen::f::FsmState_name)));
                int na = 0;
                Object* acts = rd<Object*>(st, gen::f::FsmState_actions);
                if (acts) {
                    for (Object* act : il2::elements<Object*>(acts)) {
                        if (act) out(na++ ? ", %s" : "  actions: %s", cls(act));
                    }
                } else if (Object* ad = rd<Object*>(st, gen::f::FsmState_actionData)) {
                    for (il2::String* an : il2::elements<il2::String*>(rd<Object*>(ad, gen::f::ActionData_actionNames))) {
                        out(na++ ? ", %s" : "  actions: %s", short_type(s8(an)));
                    }
                }
                int nt = 0;
                for (Object* t : il2::elements<Object*>(rd<Object*>(st, gen::f::FsmState_transitions))) {
                    if (!t) continue;
                    Object* ev = rd<Object*>(t, gen::f::FsmTransition_fsmEvent);
                    out(nt++ ? ", %s->%s" : "  |  %s->%s", ev ? s8(rd<il2::String*>(ev, gen::f::FsmEvent_name)) : "<none>",
                        s8(rd<il2::String*>(t, gen::f::FsmTransition_toState)));
                }
                out("\n");
            }
        }

        void dump_node(Object* t, int depth, int maxDepth, int fsmDetailDepth) {
            if (!il2::alive(t) || g_full) return;
            indent(depth);
            out("%s%s  [", obj_name(t), active_self(t) ? "" : "  (inactive)");
            Object* compType = il2::type_of(gen::t::T_Component);
            auto* comps = compType ? CALL(il2::Array<Object*>*, Component_GetComponents, t, compType) : nullptr;
            int nc = 0;
            for (Object* c : il2::elements<Object*>(comps)) {
                if (!il2::alive(c)) continue;
                out(nc++ ? ", %s" : "%s", cls(c));
            }
            out("]\n");
            for (Object* c : il2::elements<Object*>(comps)) {
                if (!il2::alive(c)) continue;
                if (il2::is_a(c, "PlayMakerFSM")) dump_fsm(c, depth + 1, depth <= fsmDetailDepth);
                else if (il2::is_a(c, "InventoryPaneInput")) {
                    indent(depth + 1);
                    out("InventoryPaneInput paneControl=%d\n", IPI_paneControl::get(c, -1));
                }
            }
            int n = CALL(int32_t, Transform_get_childCount, t);
            if (depth >= maxDepth) {
                if (n > 0) { indent(depth + 1); out("(%d children not listed)\n", n); }
                return;
            }
            constexpr int kMaxChildren = 60;
            for (int i = 0; i < n && i < kMaxChildren; i++) {
                dump_node(CALL(Object*, Transform_GetChild, t, i), depth + 1, maxDepth, fsmDetailDepth);
            }
            if (n > kMaxChildren) { indent(depth + 1); out("(%d more children)\n", n - kMaxChildren); }
        }

        void dump_path(Object* t) {
            Object* chain[24];
            int n = 0;
            for (Object* p = t; il2::alive(p) && n < 24; p = CALL(Object*, Transform_get_parent, p)) chain[n++] = p;
            for (int i = n - 1; i >= 0; i--) out("%s%s", obj_name(chain[i]), i ? " / " : "\n");
        }

        Object* pane_list() {
            Object** inst = SFIELD(Object*, T_InventoryPaneList, IPL__instance);
            Object* pl = inst ? *inst : nullptr;
            return il2::alive(pl) ? pl : nullptr;
        }

        bool apis_ok() {
            return HAS(Component_GetComponents) && HAS(Transform_get_childCount) && HAS(Transform_GetChild) &&
                   HAS(Transform_get_parent) && HAS(GameObject_get_activeSelf) && gen::f::PFSM_fsm >= 0 &&
                   gen::f::Fsm_states >= 0 && gen::f::FsmState_name >= 0 && gen::f::FsmState_transitions >= 0 &&
                   gen::f::FsmTransition_toState >= 0 && gen::f::FsmEvent_name >= 0 && IPL_panes::available &&
                   gen::t::T_InventoryPaneList != 0;
        }

        void build_dump(Object* pl) {
            g_len = 0;
            g_full = false;
            out("SilkDebug inventory dump (in-game menu, phase 2 recon)\n\n");

            Object* plT = transform(pl);
            out("== InventoryPaneList path: ");
            dump_path(plT);

            out("\n== panes array\n");
            auto* panes = IPL_panes::get(pl);
            int i = 0;
            Object* firstPane = nullptr;
            for (Object* p : il2::elements<Object*>(panes)) {
                if (!il2::alive(p)) { out("  [%d] <none>\n", i++); continue; }
                if (!firstPane) firstPane = p;
                bool avail = HAS(IPL_IsPaneAvailable) && CALL(bool, IPL_IsPaneAvailable, pl, p, (int32_t)i);
                out("  [%d] %s  class=%s  available=%d  active=%d  title='%s'\n    path: ", i, obj_name(p), cls(p),
                    avail ? 1 : 0, active_self(p) ? 1 : 0,
                    HAS(IP_get_DisplayName) ? s8(CALL(il2::String*, IP_get_DisplayName, p)) : "?");
                dump_path(transform(p));
                i++;
            }

            out("\n== ancestors of the pane list (components + FSM detail, no children)\n");
            int d = 0;
            for (Object* a = CALL(Object*, Transform_get_parent, plT); il2::alive(a) && d < 4;
                 a = CALL(Object*, Transform_get_parent, a), d++) {
                dump_node(a, 0, 0, 0);
            }

            out("\n== pane list subtree\n");
            dump_node(plT, 0, 6, 1);

            if (firstPane) {
                Object* paneParent = CALL(Object*, Transform_get_parent, transform(firstPane));
                out("\n== common parent of the panes (one level)\n");
                dump_node(paneParent, 0, 1, 0);
            }

            i = 0;
            for (Object* p : il2::elements<Object*>(panes)) {
                if (il2::alive(p)) {
                    out("\n== pane [%d] subtree\n", i);
                    dump_node(transform(p), 0, 3, 1);
                }
                i++;
            }

            Object* disp = IPL_paneListDisplay::get(pl);
            if (il2::alive(disp)) {
                out("\n== tab strip (InventoryPaneListDisplay) subtree\n");
                dump_node(transform(disp), 0, 4, 0);
            }
            out("\n== end\n");
        }

        bool write_file() {
            nn::fs::CreateDirectory(kDumpDir1);
            nn::fs::CreateDirectory(kDumpDir2);
            nn::fs::DeleteFile(kDumpPath);
            if (nn::fs::CreateFile(kDumpPath, g_len) != 0) return false;
            nn::fs::FileHandle h{};
            if (nn::fs::OpenFile(&h, kDumpPath, nn::fs::OpenMode_Write) != 0) return false;
            nn::fs::WriteFile(h, 0, g_buf, g_len, nn::fs::WriteOption::CreateOption(nn::fs::WriteOptionFlag_Flush));
            nn::fs::CloseFile(h);
            return true;
        }

        int g_countdown = -1;
        bool g_done = false;
    }

    constexpr bool kDumpInventory = false;

    void on_inventory_open(bool open) {
        reopen_hint(open);
        if (!open) settings::save_if_dirty();
        if (kDumpInventory && open && !g_done && g_countdown < 0) g_countdown = 45;
    }

    void tick_recon() {
        if (g_done || g_countdown < 0) return;
        if (--g_countdown > 0) return;
        g_done = true;
        if (!apis_ok()) { log("[menu] inventory dump: APIs missing in this build"); return; }
        Object* pl = pane_list();
        if (!pl) { log("[menu] inventory dump: no InventoryPaneList found"); return; }
        build_dump(pl);
        if (write_file()) log("[menu] wrote %s (%d bytes)", kDumpPath, g_len);
        else log("[menu] could not write %s", kDumpPath);
    }
}
