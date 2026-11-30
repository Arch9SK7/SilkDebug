#include <cstdio>
#include <cstring>

#include "core/core.hpp"
#include "core/settings.hpp"
#include "features/features.hpp"
#include "features/ingame_menu.hpp"
#include "game/game.hpp"

using namespace game;
using core::console::log;

namespace ingame {
    namespace {
        constexpr int kMaxRows = 16;
        constexpr int kMaxCats = 24;
        constexpr int kMaxActs = 160;

        const char* const kHide[] = {
            "Enemy List Parent", "Enemy Sprite", "Light", "Notes Desc", "Text Completion",
            "Return Action", "Next Action", "Arrow Up", "Arrow Down", "Gradient Bottom", "Gradient Top",
        };

        struct Row {
            Object* text = nullptr;
            char shown[96] = "";
            float alpha = -1.0f;
        };

        struct Ui {
            Object* pane = nullptr;
            bool ok = false;
            Object* nameText = nullptr;
            Object* descText = nullptr;
            Object* cursor = nullptr;
            Object* hide[sizeof(kHide) / sizeof(kHide[0])] = {};
            Row header;
            Row rows[kMaxRows];
            int rowCount = 0;
            Row midHeader;
            Row mid[kMaxRows];
            int midCount = 0;
        } U;

        int g_cats[kMaxCats];
        int g_catCount = 0;
        int g_cat = 0;
        int g_acts[kMaxActs];
        int g_actCount = 0;
        int g_sel = 0;
        int g_scroll = 0;
        int g_retarget = 0;
        bool g_wasActive = false;
        const features::SubList* g_sub = nullptr;
        int g_focus = 0;
        int g_msel = 0;
        int g_mscroll = 0;
        core::Snapshot g_snap;

        Object* child_named(Object* parentT, const char* name) {
            if (!il2::alive(parentT)) return nullptr;
            int n = CALL(int32_t, Transform_get_childCount, parentT);
            char buf[64];
            for (int i = 0; i < n; i++) {
                Object* c = CALL(Object*, Transform_GetChild, parentT, i);
                name_of(c, buf, sizeof(buf));
                if (std::strcmp(buf, name) == 0) return c;
            }
            return nullptr;
        }

        Object* first_component_in_children(Object* root, const char* qualifiedType) {
            Object* t = il2::type_by_name(qualifiedType);
            if (!t || !il2::alive(root)) return nullptr;
            for (Object* c : il2::elements<Object*>(
                     CALL(il2::Array<Object*>*, Component_GetComponentsInChildren, root, t, true))) {
                if (il2::alive(c)) return c;
            }
            return nullptr;
        }

        void set_active(Object* t, bool on) {
            Object* go = game_object(t);
            if (go && CALL(bool, GameObject_get_activeSelf, go) != on) CALL(void, GameObject_SetActive, go, on);
        }

        bool apis_ok() {
            return HAS(TMPText_set_text) && HAS(TMPText_get_text) && HAS(TMPText_set_alignment) &&
                   HAS(TMPText_set_enableWordWrapping) && HAS(TMPText_get_rectTransform) && HAS(TMPText_set_color) &&
                   HAS(RectTransform_get_rect) && HAS(Transform_get_lossyScale) && HAS(GameObject_AddComponent) &&
                   HAS(BoxCollider2D_set_size) && HAS(Collider2D_set_offset) && HAS(InvCursor_SetTarget) &&
                   HAS(Object_Instantiate_Parent) && HAS(GameObject_SetActive) && gen::t::T_BoxCollider2D != 0;
        }

        void set_text(Object* tmp, const char* s) {
            if (!il2::alive(tmp)) return;
            if (il2::str_eq(CALL(il2::String*, TMPText_get_text, tmp), s)) return;
            CALL(void, TMPText_set_text, tmp, il2::str(s));
        }

        void set_row(Row& r, const char* s, float alpha) {
            if (!il2::alive(r.text)) return;
            if (std::strcmp(r.shown, s) != 0 ||
                !il2::str_eq(CALL(il2::String*, TMPText_get_text, r.text), s)) {
                std::snprintf(r.shown, sizeof(r.shown), "%s", s);
                CALL(void, TMPText_set_text, r.text, il2::str(r.shown));
            }
            if (alpha != r.alpha) {
                r.alpha = alpha;
                CALL(void, TMPText_set_color, r.text, il2::Color{1.0f, 1.0f, 1.0f, alpha});
            }
        }

        bool visible_action(const features::Action& a, const char* cat) {
            return a.id[0] != '_' && a.category[0] != '_' && std::strcmp(a.category, cat) == 0;
        }

        void build_categories() {
            int n = 0;
            const char* const* cats = features::categories(&n);
            g_catCount = 0;
            for (int c = 0; c < n && g_catCount < kMaxCats; c++) {
                for (int i = 0; i < features::action_count(); i++) {
                    if (visible_action(features::actions()[i], cats[c])) { g_cats[g_catCount++] = c; break; }
                }
            }
            if (g_cat >= g_catCount) g_cat = 0;
        }

        const char* cat_name(int idx) {
            int n = 0;
            const char* const* cats = features::categories(&n);
            return (idx >= 0 && idx < g_catCount) ? cats[g_cats[idx]] : "";
        }

        void build_actions() {
            g_actCount = 0;
            const char* cat = cat_name(g_cat);
            for (int i = 0; i < features::action_count() && g_actCount < kMaxActs; i++) {
                if (visible_action(features::actions()[i], cat)) g_acts[g_actCount++] = i;
            }
            if (g_sel >= g_actCount) g_sel = g_actCount ? g_actCount - 1 : 0;
        }

        void keep_selection_visible() {
            if (g_sel < g_scroll) g_scroll = g_sel;
            if (g_sel >= g_scroll + U.rowCount) g_scroll = g_sel - U.rowCount + 1;
            if (g_scroll < 0) g_scroll = 0;
            if (g_sub) {
                if (g_msel < g_mscroll) g_mscroll = g_msel;
                if (g_msel >= g_mscroll + U.midCount) g_mscroll = g_msel - U.midCount + 1;
                if (g_mscroll < 0) g_mscroll = 0;
            }
        }

        void close_sub() {
            g_sub = nullptr;
            g_focus = 0;
            g_msel = 0;
            g_mscroll = 0;
        }

        void place(Object* tmp, float left, float centreY, float z, float width, float height) {
            Object* t = transform(tmp);
            Object* rt = CALL(Object*, TMPText_get_rectTransform, tmp);
            if (!t || !il2::alive(rt)) return;
            il2::Vector4 r = CALL(il2::Vector4, RectTransform_get_rect, rt);
            il2::Vector3 s = CALL(il2::Vector3, Transform_get_lossyScale, t);
            if (s.x == 0.0f || s.y == 0.0f) return;
            float midY = r.y + r.w * 0.5f;
            set_position(t, il2::Vector3{left - r.x * s.x, centreY - midY * s.y, z});

            Object* col = CALL(Object*, GameObject_GetComponent, game_object(tmp), il2::type_of(gen::t::T_BoxCollider2D));
            if (!il2::alive(col)) return;
            float wl = width / s.x, hl = height / s.y;
            CALL(void, Collider2D_set_offset, col, il2::Vector2{r.x + wl * 0.5f, midY});
            CALL(void, BoxCollider2D_set_size, col, il2::Vector2{wl, hl});
        }

        Object* make_text(Object* templ, Object* parentT, const char* name) {
            Object* c = CALL(Object*, Object_Instantiate_Parent, templ, parentT);
            if (!il2::alive(c)) return nullptr;
            Object* go = game_object(c);
            CALL(void, Object_set_name, go, il2::str(name));
            CALL(void, TMPText_set_enableWordWrapping, c, false);
            if (HAS(TMPText_set_OverflowMode)) CALL(void, TMPText_set_OverflowMode, c, (int32_t)gen::e::E_TMPOverflow_Ellipsis);
            CALL(void, TMPText_set_alignment, c, (int32_t)gen::e::E_TMPAlign_Left);
            Object* col = CALL(Object*, GameObject_AddComponent, go, il2::type_of(gen::t::T_BoxCollider2D));
            if (il2::alive(col) && HAS(Collider2D_set_isTrigger)) CALL(void, Collider2D_set_isTrigger, col, true);
            return c;
        }

        bool build(Object* pane) {
            U = Ui{};
            U.pane = pane;
            Object* paneT = transform(pane);
            if (!paneT) return false;

            Object* textNameT = child_named(paneT, "Text Name");
            Object* textDescT = child_named(paneT, "Text Desc");
            Object* arrowUp = child_named(paneT, "Arrow Up");
            Object* arrowDown = child_named(paneT, "Arrow Down");
            U.nameText = textNameT ? CALL(Object*, GameObject_GetComponent, game_object(textNameT), il2::type_of(gen::t::T_TMPText)) : nullptr;
            U.descText = textDescT ? CALL(Object*, GameObject_GetComponent, game_object(textDescT), il2::type_of(gen::t::T_TMPText)) : nullptr;
            U.cursor = first_component_in_children(pane, OBF("InventoryCursor, Assembly-CSharp"));
            if (!il2::alive(U.descText) || !il2::alive(U.nameText) || !arrowUp || !arrowDown || !il2::alive(U.cursor)) {
                log("[menu] SilkDebug tab: Journal layout not recognised (text %d/%d, arrows %d/%d, cursor %d)",
                    il2::alive(U.nameText), il2::alive(U.descText), arrowUp != nullptr, arrowDown != nullptr,
                    il2::alive(U.cursor));
                return false;
            }

            il2::Vector3 up = position(arrowUp), down = position(arrowDown), nm = position(textNameT);
            float halfW = 0.17f * (nm.x - up.x);
            if (halfW <= 0.0f) halfW = 1.0f;
            float left = up.x - halfW, width = 2.0f * halfW;
            float span = up.y - down.y;
            if (span <= 0.0f) return false;
            int rows = kMaxRows;
            float rowH = span / (float)(rows + 2);
            float z = position(textDescT).z;

            for (size_t i = 0; i < sizeof(kHide) / sizeof(kHide[0]); i++) U.hide[i] = child_named(paneT, kHide[i]);

            U.header.text = make_text(U.descText, paneT, "SilkDebug Header");
            place(U.header.text, left, up.y - rowH * 0.5f, z, width, rowH * 0.9f);
            for (int i = 0; i < rows; i++) {
                char nmBuf[32];
                std::snprintf(nmBuf, sizeof(nmBuf), "SilkDebug Row %d", i);
                U.rows[i].text = make_text(U.descText, paneT, nmBuf);
                if (!il2::alive(U.rows[i].text)) return false;
                place(U.rows[i].text, left, up.y - rowH * (1.7f + (float)i), z, width, rowH * 0.9f);
                U.rowCount++;
            }

            float D = nm.x - up.x;
            Object* spriteT = child_named(paneT, "Enemy Sprite");
            float colL = up.x + halfW + 0.06f * D;
            float centre = spriteT ? position(spriteT).x : up.x + 0.5f * D;
            float w2 = 2.0f * (centre - colL);
            float left2 = colL;
            if (w2 < 0.25f * D) w2 = 0.34f * D;
            else {
                if (w2 > 0.5f * D) w2 = 0.5f * D;
                left2 = centre - w2 * 0.5f;
            }
            U.midHeader.text = make_text(U.descText, paneT, "SilkDebug Mid Header");
            place(U.midHeader.text, left2, up.y - rowH * 0.5f, z, w2, rowH * 0.9f);
            set_active(transform(U.midHeader.text), false);
            for (int i = 0; i < rows; i++) {
                char nmBuf[32];
                std::snprintf(nmBuf, sizeof(nmBuf), "SilkDebug Mid %d", i);
                U.mid[i].text = make_text(U.descText, paneT, nmBuf);
                if (!il2::alive(U.mid[i].text)) break;
                place(U.mid[i].text, left2, up.y - rowH * (1.7f + (float)i), z, w2, rowH * 0.9f);
                set_active(transform(U.mid[i].text), false);
                U.midCount++;
            }
            log("[menu] SilkDebug tab: middle list at x=%.2f width %.2f (left list %.2f-%.2f, name %.2f)",
                (double)left2, (double)w2, (double)left, (double)(left + width), (double)nm.x);
            U.ok = true;
            log("[menu] SilkDebug tab: built %d rows", U.rowCount);
            return true;
        }

        void describe(char* name, int nameCap, char* desc, int descCap) {
            if (g_focus == 1 && g_sub) {
                int n = g_sub->count();
                std::snprintf(name, nameCap, "%s", g_sub->label(g_msel));
                int st = g_sub->state(g_msel);
                bool on = st > 0;
                std::snprintf(desc, descCap, "%s\n%s\n%s\n\n%s  (%d/%d)\nLeft: back to the list", st < 0 ? "" : on ? g_sub->onWord : g_sub->offWord,
                              g_sub->toggleId ? "Press A to switch it.\n" : "",
                              g_sub->help, g_sub->title, g_msel + 1, n);
                return;
            }
            if (g_actCount == 0) {
                std::snprintf(name, nameCap, "%s", cat_name(g_cat));
                std::snprintf(desc, descCap, "Nothing here.");
                return;
            }
            const features::Action& a = features::actions()[g_acts[g_sel]];
            std::snprintf(name, nameCap, "%s", a.label);
            int st = a.state ? a.state(g_snap) : -1;
            const char* what;
            const features::SubList* sl = features::sublist_for(a.id);
            if (sl && a.available()) what = (g_sub == sl) ? "OPEN\nThe list is in the middle. Right: go to it.\nPress A to close it."
                                                         : "Press A to open the list in the middle.";
            else if (!a.available()) what = "Not available right now.";
            else if (a.closesMenu) what = "Opens another menu. Turn on \"ZL+R3 opens Team Cherry cheat menu\" and use ZL+R3 in game.";
            else if (st > 0) what = "ON\nPress A to turn it off.";
            else if (st == 0) what = "OFF\nPress A to turn it on.";
            else what = "Press A to use.";
            char bind[48];
            settings::describe(settings::bind_for(a.id), bind, sizeof(bind));
            std::snprintf(desc, descCap, "%s\n\n%s  (%d/%d)\nBound to: %s\n\nLeft / Right: change category", what,
                          cat_name(g_cat), g_sel + 1, g_actCount, bind);
        }

        void draw() {
            char line[128];
            std::snprintf(line, sizeof(line), "<  %s  >", cat_name(g_cat));
            set_row(U.header, line, 1.0f);
            for (int i = 0; i < U.rowCount; i++) {
                int idx = g_scroll + i;
                if (idx >= g_actCount) {
                    set_row(U.rows[i], "", 1.0f);
                    set_active(transform(U.rows[i].text), false);
                    continue;
                }
                set_active(transform(U.rows[i].text), true);
                const features::Action& a = features::actions()[g_acts[idx]];
                int st = a.state ? a.state(g_snap) : -1;
                bool ok = a.available() && !a.closesMenu;
                if (st >= 0) std::snprintf(line, sizeof(line), "%s   %s", a.label, st ? "ON" : "off");
                else std::snprintf(line, sizeof(line), "%s", a.label);
                set_row(U.rows[i], line, ok ? 1.0f : 0.45f);
            }
            for (int i = 0; i < U.midCount; i++) {
                int idx = g_mscroll + i;
                if (!g_sub || idx >= g_sub->count()) {
                    set_row(U.mid[i], "", 1.0f);
                    set_active(transform(U.mid[i].text), false);
                    continue;
                }
                set_active(transform(U.mid[i].text), true);
                int st = g_sub->state(idx);
                bool on = st > 0;
                if (st < 0) std::snprintf(line, sizeof(line), "%s", g_sub->label(idx));
                else std::snprintf(line, sizeof(line), "%s   %s", g_sub->label(idx), on ? g_sub->onWord : g_sub->offWord);
                set_row(U.mid[i], line, (on || st < 0) ? 1.0f : 0.6f);
            }
            if (g_sub) {
                set_active(transform(U.midHeader.text), true);
                set_row(U.midHeader, g_sub->title, 1.0f);
            } else {
                set_active(transform(U.midHeader.text), false);
            }

            char name[96], desc[640];
            describe(name, sizeof(name), desc, sizeof(desc));
            set_text(U.nameText, name);
            set_text(U.descText, desc);
            for (Object* h : U.hide) set_active(h, false);
        }

        bool g_loggedClamp = false;
        void unclamp() {
            if (!InvCursor_isPosClamped::available || !InvCursor_isPosClamped::get(U.cursor)) return;
            if (!g_loggedClamp && InvCursor_minPos::available && InvCursor_maxPos::available) {
                g_loggedClamp = true;
                Vector2 lo = InvCursor_minPos::get(U.cursor), hi = InvCursor_maxPos::get(U.cursor);
                log("[menu] SilkDebug tab: removed the cursor clamp (%.2f,%.2f)-(%.2f,%.2f)", (double)lo.x,
                    (double)lo.y, (double)hi.x, (double)hi.y);
            }
            InvCursor_isPosClamped::set(U.cursor, false);
        }

        bool cursor_live(Object* c) {
            if (!il2::alive(c)) return false;
            Object* go = game_object(c);
            return go && CALL(bool, GameObject_get_activeInHierarchy, go);
        }

        void log_cursor_choice(Object* c, const char* how) {
            char nm[48] = "?", parent[48] = "?";
            name_of(c, nm, sizeof(nm));
            if (HAS(Transform_get_parent)) {
                Object* p = CALL(Object*, Transform_get_parent, transform(c));
                if (il2::alive(p)) name_of(p, parent, sizeof(parent));
            }
            log("[menu] SilkDebug tab: using the cursor '%s' under '%s' (%s)", nm, parent, how);
        }

        int g_cursorScan = 0;
        void refresh_cursor() {
            if (cursor_live(U.cursor)) return;
            if (g_cursorScan > 0) { g_cursorScan--; return; }
            g_cursorScan = 15;
            Object* t = il2::type_by_name(OBF("InventoryCursor, Assembly-CSharp"));
            Object* root = HAS(Transform_get_parent) ? CALL(Object*, Transform_get_parent, transform(U.pane)) : nullptr;
            if (!t || !il2::alive(root)) return;
            Object* inputType = il2::type_by_name(OBF("InventoryPaneInput, Assembly-CSharp"));
            Object* ourInput = inputType ? CALL(Object*, GameObject_GetComponent, game_object(U.pane), inputType) : nullptr;
            Object* pick = nullptr;
            bool pickOurs = false;
            for (Object* c : il2::elements<Object*>(
                     CALL(il2::Array<Object*>*, Component_GetComponentsInChildren, root, t, false))) {
                if (!cursor_live(c)) continue;
                bool ours = InvCursor_paneInput::available && ourInput && InvCursor_paneInput::get(c) == ourInput;
                if (!pick || (ours && !pickOurs)) {
                    pick = c;
                    pickOurs = ours;
                }
            }
            if (pick && pick != U.cursor) {
                U.cursor = pick;
                log_cursor_choice(pick, pickOurs ? "wired to our tab" : "the live one");
            }
        }

        Object* wanted_target() {
            if (!il2::alive(U.cursor)) return nullptr;
            if (g_focus == 1 && g_sub) {
                int r = g_msel - g_mscroll;
                if (r < 0 || r >= U.midCount || !il2::alive(U.mid[r].text)) return nullptr;
                return transform(U.mid[r].text);
            }
            if (g_actCount == 0) return nullptr;
            int r = g_sel - g_scroll;
            if (r < 0 || r >= U.rowCount || !il2::alive(U.rows[r].text)) return nullptr;
            return transform(U.rows[r].text);
        }

        void point_cursor(bool force) {
            refresh_cursor();
            Object* target = wanted_target();
            if (!target) return;
            Object* go = game_object(U.cursor);
            if (!go || !CALL(bool, GameObject_get_activeInHierarchy, go)) return;
            unclamp();
            if (!force && InvCursor_currentTarget::available && InvCursor_currentTarget::get(U.cursor) == target) return;
            if (InvCursor_skipNextLerp::available) InvCursor_skipNextLerp::set(U.cursor, true);
            CALL(void, InvCursor_SetTarget, U.cursor, target);
        }

        bool active_pane(Object*& pane) {
            pane = our_pane();
            return pane && il2::alive(pane) && settings::get().menuEnabled && IPB_IsPaneActive::get(pane);
        }

        int g_diagFrames = 0;
        int g_diagLogs = 0;
        int g_overrideLogs = 0;

        void cursor_diag() {
            if (g_diagFrames <= 0 || --g_diagFrames != 0 || g_diagLogs >= 3) return;
            g_diagLogs++;
            Object* want = wanted_target();
            if (!want) { log("[menu] cursor check: no row to point at"); return; }
            Object* go = game_object(U.cursor);
            int active = go ? (int)CALL(bool, GameObject_get_activeInHierarchy, go) : -1;
            int enabled = HAS(Behaviour_get_enabled) ? (int)CALL(bool, Behaviour_get_enabled, U.cursor) : -1;
            Object* cur = InvCursor_currentTarget::available ? InvCursor_currentTarget::get(U.cursor) : nullptr;
            char curName[48] = "-";
            if (il2::alive(cur)) name_of(cur, curName, sizeof(curName));
            Object* tl = InvCursor_topLeft::available ? InvCursor_topLeft::get(U.cursor) : nullptr;
            Object* pin = InvCursor_paneInput::available ? InvCursor_paneInput::get(U.cursor) : nullptr;
            Object* inputType = il2::type_by_name(OBF("InventoryPaneInput, Assembly-CSharp"));
            Object* ourInput = inputType ? CALL(Object*, GameObject_GetComponent, game_object(U.pane), inputType) : nullptr;
            Vector3 cp = position(U.cursor), rp = position(want);
            Vector3 tp = il2::alive(tl) ? position(tl) : Vector3{0, 0, 0};
            log("[menu] cursor check: row %d at y=%.2f, cursor y=%.2f, corner y=%.2f, on '%s' (ours %d), "
                "active %d, enabled %d, input ours %d",
                g_sel - g_scroll, (double)rp.y, (double)cp.y, (double)tp.y, curName, cur == want, active, enabled,
                pin != nullptr && pin == ourInput);
        }
    }

    void tick_list() {
        Object* pane = nullptr;
        bool active = apis_ok() && active_pane(pane);
        if (!active) {
            g_wasActive = false;
            return;
        }
        if (U.pane != pane) {
            if (!build(pane)) {
                U.pane = pane;
                U.ok = false;
            }
            build_categories();
            build_actions();
        }
        if (!U.ok) return;
        if (!g_wasActive) {
            g_wasActive = true;
            close_sub();
            build_categories();
            build_actions();
            keep_selection_visible();
            g_retarget = 20;
        }
        core::snapshot_read(g_snap);
        draw();
        cursor_diag();
        if (g_retarget > 0) {
            g_retarget--;
            point_cursor(true);
        } else {
            point_cursor(false);
        }
    }

    bool on_pane_direction(Object* input, int direction) {
        Object* pane = nullptr;
        if (!active_pane(pane) || !il2::alive(input) || IPI_pane::get(input) != pane) return false;
        if (!U.ok) return true;
        if (g_focus == 1 && g_sub) {
            int n = g_sub->count();
            switch (direction) {
                case 2: if (n) g_msel = (g_msel + n - 1) % n; break;
                case 3: if (n) g_msel = (g_msel + 1) % n; break;
                case 0: g_focus = 0; break;
                default: return true;
            }
            keep_selection_visible();
            draw();
            point_cursor(true);
            return true;
        }
        switch (direction) {
            case 2: if (g_actCount) g_sel = (g_sel + g_actCount - 1) % g_actCount; break;
            case 3: if (g_actCount) g_sel = (g_sel + 1) % g_actCount; break;
            case 0: case 1:
                if (direction == 1 && g_sub) {
                    g_focus = 1;
                    break;
                }
                close_sub();
                if (g_catCount) {
                    g_cat = (g_cat + (direction == 0 ? g_catCount - 1 : 1)) % g_catCount;
                    g_sel = 0;
                    g_scroll = 0;
                    build_actions();
                }
                break;
            default: return true;
        }
        keep_selection_visible();
        draw();
        point_cursor(true);
        if (direction == 2 || direction == 3) g_diagFrames = 3;
        return true;
    }

    Object* cursor_target(Object* cursor, Object* target) {
        if (!U.ok || !target) return target;
        Object* pane = nullptr;
        if (!active_pane(pane)) return target;
        if (cursor != U.cursor) {
            if (cursor_live(U.cursor) || !cursor_live(cursor)) return target;
            U.cursor = cursor;
            log_cursor_choice(cursor, "the game moved it");
        }
        Object* want = wanted_target();
        if (!want || target == want) return target;
        if (g_overrideLogs < 4) {
            g_overrideLogs++;
            char nm[64] = "?";
            if (il2::alive(target)) name_of(target, nm, sizeof(nm));
            log("[menu] SilkDebug tab: kept the cursor on our row (the game asked for '%s')", nm);
        }
        return want;
    }

    bool on_pane_submit(Object* input) {
        Object* pane = nullptr;
        if (!active_pane(pane) || !il2::alive(input) || IPI_pane::get(input) != pane) return false;
        if (!U.ok) return true;
        if (g_focus == 1 && g_sub) {
            int t = g_sub->toggleId ? features::find_action(g_sub->toggleId) : -1;
            if (t >= 0 && g_msel < g_sub->count()) core::enqueue(t, g_msel);
            return true;
        }
        if (g_actCount == 0) return true;
        int idx = g_acts[g_sel];
        const features::Action& a = features::actions()[idx];
        if (!a.available() || a.closesMenu) return true;
        if (const features::SubList* sl = features::sublist_for(a.id)) {
            if (g_sub == sl) {
                close_sub();
            } else {
                g_sub = sl;
                g_focus = 1;
                g_msel = 0;
                g_mscroll = 0;
            }
            keep_selection_visible();
            draw();
            point_cursor(true);
            return true;
        }
        core::enqueue(idx);
        return true;
    }

    bool sublist_open(const char* actionId) {
        return g_sub && std::strcmp(g_sub->actionId, actionId) == 0;
    }
}
