#include <cstdint>
#include <cstdio>
#include <cstring>

#include "core/core.hpp"
#include "core/settings.hpp"
#include "features/ingame_menu.hpp"
#include "game/game.hpp"

using namespace game;
using core::console::log;

namespace ingame {
    namespace {
        struct Spot {
            const char* scene;
            int kind;
            const char* id;
            float x, y;
            int w, h;
            const char* saveScene = nullptr;
        };

        const Spot kSpots[] = {
            {"arborium_09", 1, "Silk Spool", 19.04f, 33.07f, 66, 112},
            {"bone_11b", 1, "Silk Spool", 31.37f, 7.24f, 52, 18},
            {"bone_east_13", 1, "Silk Spool", 41.74f, 26.62f, 128, 35},
            {"bone_east_20", 0, "Heart Piece", 95.13f, 12.18f, 150, 33},
            {"bone_east_14b", 0, "Heart Piece (1)", 187.53f, 23.60f, 309, 75, "bone_east_lavachallenge"},
            {"cog_07", 1, "Silk Spool", 83.57f, 16.28f, 90, 87},
            {"coral_19b", 0, "Heart Piece", 74.86f, 109.02f, 118, 117},
            {"crawl_02", 0, "Heart Piece", 22.23f, 4.84f, 30, 150},
            {"dock_03c", 1, "Silk Spool", 131.06f, 55.95f, 163, 80},
            {"dock_08", 0, "Heart Piece", 50.17f, 22.04f, 110, 35},
            {"greymoor_02", 1, "Silk Spool", 30.44f, 138.69f, 90, 150},
            {"hang_03_top", 1, "Silk Spool", 14.79f, 160.62f, 30, 170},
            {"library_05", 0, "Heart Piece", 16.84f, 71.22f, 49, 79},
            {"library_11b", 1, "Silk Spool", 23.08f, 7.95f, 115, 158},
            {"peak_01", 1, "Silk Spool", 84.44f, 192.71f, 100, 300},
            {"peak_04c", 0, "Heart Piece", 67.63f, 27.43f, 105, 48},
            {"peak_06b", 0, "Heart Piece", 29.94f, 35.69f, 46, 55, "peak_06"},
            {"shadow_13", 0, "Heart Piece", 309.27f, 63.56f, 320, 74},
            {"shellwood_14", 0, "Heart Piece", 127.89f, 12.67f, 135, 19},
            {"slab_17", 0, "Heart Piece", 19.24f, 69.74f, 81, 77},
            {"song_09", 0, "Heart Piece", 41.56f, 43.85f, 50, 85},
            {"song_19_entrance", 1, "Silk Spool", 21.12f, 94.90f, 75, 109},
            {"under_10", 1, "Silk Spool", 22.22f, 9.43f, 80, 20},
            {"ward_01", 1, "Silk Spool", 28.70f, 7.39f, 75, 111},
            {"weave_05b", 0, "Heart Piece", 159.07f, 28.71f, 221, 43},
            {"weave_11", 1, "Silk Spool", 13.30f, 15.09f, 130, 32},
            {"wisp_07", 0, "Heart Piece", 251.41f, 24.90f, 290, 39},
        };
        constexpr int kSpotCount = (int)(sizeof(kSpots) / sizeof(kSpots[0]));
        constexpr float kIconSize = 0.648f;

        const uint8_t kMaskPng[] = {
#include "features/map_icon_mask_png.inc"
        };
        const uint8_t kSpoolPng[] = {
#include "features/map_icon_spool_png.inc"
        };

        struct Bounds {
            Vector3 centre;
            Vector3 extents;
        };

        Object* g_map = nullptr;
        Object* g_icons[kSpotCount] = {};
        Object* g_sprites[2] = {};
        bool g_built = false;
        int g_retry = 0;
        bool g_loggedApis = false;
        bool g_collected[kSpotCount] = {};
        bool g_loggedNoMap = false;
        int g_shownLogs = 0;
        bool g_mapWasShown = false;
        Vector3 g_lastTarget{};
        float g_targets[kSpotCount] = {};
        float g_unitsPerTile = 0.0f;
        Object* g_gameSprite[2] = {};
        bool g_usingGame[2] = {};
        int g_searchTimer = 0;
        bool g_loggedSearch = false;
        Object* g_spoolOverlay = nullptr;
        int g_collectedTimer = 0;

        bool apis_ok() {
            return gen::t::T_GameObject != 0 && gen::t::T_SpriteRenderer != 0 && HAS(GameObject_ctor_name) &&
                   HAS(GameObject_AddComponent) && HAS(GameObject_set_layer) && HAS(GameObject_get_layer) &&
                   HAS(SpriteRenderer_set_sprite) && HAS(SpriteRenderer_get_sprite) && HAS(Transform_TransformPoint) &&
                   HAS(Transform_SetParent2) && HAS(Transform_set_localScale) && HAS(Transform_get_lossyScale) &&
                   HAS(GameMapScene_get_BoundsSprite) && HAS(Sprite_get_bounds) && HAS(Renderer_get_sortingLayerID) &&
                   HAS(Renderer_set_sortingLayerID) && HAS(Renderer_get_sortingOrder) && HAS(Renderer_set_sortingOrder) &&
                   HAS(Renderer_get_sharedMaterial) && HAS(Renderer_set_sharedMaterial) && HAS(SpriteRenderer_set_color) &&
                   MapCache_gameObject::available && GameMap_compassIcon::available && GM_gameMap::available &&
                   GameMap_mapZoneInfo::available && ZoneInfo_Parents::available && ParentInfo_Maps::available &&
                   MapCache_sceneName::available;
        }

        bool scene_is(String* s, const char* lower) {
            if (!s) return false;
            int n = (int)std::strlen(lower);
            if (s->length != n) return false;
            for (int i = 0; i < n; i++) {
                char16_t c = s->chars[i];
                if (c >= 'A' && c <= 'Z') c = (char16_t)(c - 'A' + 'a');
                if (c != (char16_t)lower[i]) return false;
            }
            return true;
        }

        Object* find_room(Object* map, const char* scene) {
            for (Object* zone : il2::elements<Object*>(GameMap_mapZoneInfo::get(map))) {
                if (!zone) continue;
                for (Object* parent : il2::elements<Object*>(ZoneInfo_Parents::get(zone))) {
                    if (!parent) continue;
                    for (Object* cache : il2::elements<Object*>(ParentInfo_Maps::get(parent))) {
                        if (!cache || !scene_is(MapCache_sceneName::get(cache), scene)) continue;
                        Object* go = MapCache_gameObject::get(cache);
                        if (il2::alive(go)) return go;
                    }
                }
            }
            return nullptr;
        }

        Object* sprite_for(int kind) {
            if (!il2::alive(g_sprites[kind])) {
                g_sprites[kind] = kind == 0 ? png_sprite(kMaskPng, (long)sizeof(kMaskPng), 64.0f)
                                            : png_sprite(kSpoolPng, (long)sizeof(kSpoolPng), 64.0f);
            }
            return g_sprites[kind];
        }

        Object* first_sprite_renderer(Object* go) {
            if (!il2::alive(go)) return nullptr;
            Object* sr = get_component(go, gen::t::T_SpriteRenderer);
            if (sr) return sr;
            Object* type = il2::type_of(gen::t::T_SpriteRenderer);
            if (!type) return nullptr;
            for (Object* c : il2::elements<Object*>(
                     CALL(il2::Array<Object*>*, Component_GetComponentsInChildren, transform(go), type, true)))
                if (il2::alive(c)) return c;
            return nullptr;
        }

        struct Ref {
            Object* go = nullptr;
            Object* sr = nullptr;
            bool compass = false;
            float size = 0.0f;
        };

        float abs_f(float v) { return v < 0 ? -v : v; }

        Object* make_icon(Object* map, const Ref& ref, const Spot& s, Object* room) {
            Object* gmsType = il2::type_by_name(OBF("GameMapScene, Assembly-CSharp"));
            Object* gms = gmsType ? CALL(Object*, GameObject_GetComponent, room, gmsType) : nullptr;
            Object* boundsSprite = il2::alive(gms) ? CALL(Object*, GameMapScene_get_BoundsSprite, gms) : nullptr;
            if (s.w <= 0 || s.h <= 0) return nullptr;
            Vector3 world{};
            if (il2::alive(boundsSprite)) {
                Bounds b = CALL(Bounds, Sprite_get_bounds, boundsSprite);
                float bw = b.extents.x * 2.0f, bh = b.extents.y * 2.0f;
                if (bw <= 0.0f || bh <= 0.0f) return nullptr;
                Vector3 local{-bw * 0.5f + s.x / (float)s.w * bw, -bh * 0.5f + s.y / (float)s.h * bh, 0.0f};
                world = CALL(Vector3, Transform_TransformPoint, transform(room), local);
                if (g_unitsPerTile <= 0.0f) g_unitsPerTile = 0.5f * (bw / (float)s.w + bh / (float)s.h);
            } else {
                Object* rsr = first_sprite_renderer(room);
                Object* rsp = rsr ? CALL(Object*, SpriteRenderer_get_sprite, rsr) : nullptr;
                if (il2::alive(rsp)) {
                    Bounds b = CALL(Bounds, Sprite_get_bounds, rsp);
                    float bw = b.extents.x * 2.0f, bh = b.extents.y * 2.0f;
                    if (bw <= 0.0f || bh <= 0.0f) return nullptr;
                    Vector3 local{b.centre.x - b.extents.x + s.x / (float)s.w * bw,
                                  b.centre.y - b.extents.y + s.y / (float)s.h * bh, 0.0f};
                    world = CALL(Vector3, Transform_TransformPoint, transform(rsr), local);
                } else {
                    if (g_unitsPerTile <= 0.0f) return nullptr;
                    Vector3 local{(s.x - 0.5f * (float)s.w) * g_unitsPerTile, (s.y - 0.5f * (float)s.h) * g_unitsPerTile, 0.0f};
                    world = CALL(Vector3, Transform_TransformPoint, transform(room), local);
                }
            }

            Object* sprite = sprite_for(s.kind);
            if (!sprite) return nullptr;
            Object* go = object_new(il2::klass(gen::t::T_GameObject));
            if (!go) return nullptr;
            CALL(void, GameObject_ctor_name, go, il2::str(s.kind == 0 ? "SilkDebug Mask Shard Icon" : "SilkDebug Spool Icon"));
            Object* sr = CALL(Object*, GameObject_AddComponent, go, il2::type_of(gen::t::T_SpriteRenderer));
            if (!il2::alive(sr)) return nullptr;
            CALL(void, SpriteRenderer_set_sprite, sr, sprite);
            CALL(void, SpriteRenderer_set_color, sr,
                 s.kind == 0 ? il2::Color{1.0f, 1.0f, 1.0f, 1.0f} : il2::Color{1.0f, 0.82f, 0.93f, 1.0f});
            Object* refSr = ref.sr ? ref.sr : first_sprite_renderer(room);
            Object* refGo = ref.go ? ref.go : room;
            CALL(void, GameObject_set_layer, go, CALL(int32_t, GameObject_get_layer, game_object(refSr ? refSr : refGo)));
            if (refSr) {
                CALL(void, Renderer_set_sortingLayerID, sr, CALL(int32_t, Renderer_get_sortingLayerID, refSr));
                CALL(void, Renderer_set_sortingOrder, sr,
                     CALL(int32_t, Renderer_get_sortingOrder, refSr) + (ref.compass ? -1 : 20));
                Object* mat = CALL(Object*, Renderer_get_sharedMaterial, refSr);
                if (il2::alive(mat)) CALL(void, Renderer_set_sharedMaterial, sr, mat);
            }

            Object* t = transform(go);
            CALL(void, Transform_SetParent2, t, transform(map), false);
            float z = ref.compass ? position(ref.go).z : position(room).z - 0.5f;
            set_position(go, Vector3{world.x, world.y, z});

            float target = kIconSize;
            CALL(void, Transform_set_localScale, t, Vector3{target, target, 1.0f});
            g_targets[&s - kSpots] = target;
            g_lastTarget = Vector3{world.x, world.y, target};
            CALL(void, GameObject_SetActive, go, false);
            return go;
        }

        bool g_loggedRef = false;


        void build(Object* map) {
            g_built = false;
            for (Object*& i : g_icons) i = nullptr;
            g_usingGame[0] = g_usingGame[1] = false;
            g_searchTimer = 0;
            Ref ref;
            Object* compassGo = GameMap_compassIcon::get(map);
            Object* compassSr = first_sprite_renderer(compassGo);
            if (compassSr) {
                ref.go = compassGo;
                ref.sr = compassSr;
                ref.compass = true;
                Object* cs = CALL(Object*, SpriteRenderer_get_sprite, compassSr);
                if (il2::alive(cs)) {
                    Bounds cb = CALL(Bounds, Sprite_get_bounds, cs);
                    Vector3 cl = CALL(Vector3, Transform_get_lossyScale, transform(compassSr));
                    ref.size = cb.extents.x * 2.0f * abs_f(cl.x) * 0.85f;
                }
            }
            if (!g_loggedRef) {
                g_loggedRef = true;
                char nm[48] = "-";
                if (il2::alive(compassGo)) name_of(compassGo, nm, sizeof(nm));
                log("[map icons] compass object '%s' (%s), renderer %s; %s", nm, il2::alive(compassGo) ? "found" : "missing",
                    compassSr ? "found" : "missing",
                    compassSr ? "icons copy its look" : "icons copy each map room's look instead");
            }
            int placed = 0, rooms = 0;
            char missing[256] = "";
            int retry[kSpotCount];
            int retries = 0;
            for (int pass = 0; pass < 2; pass++) {
                int count = pass == 0 ? kSpotCount : retries;
                for (int j = 0; j < count; j++) {
                    int i = pass == 0 ? j : retry[j];
                    Object* room = find_room(map, kSpots[i].scene);
                    if (!room) {
                        size_t l = std::strlen(missing);
                        if (l < sizeof(missing) - 32)
                            std::snprintf(missing + l, sizeof(missing) - l, "%s%s", l ? ", " : "", kSpots[i].scene);
                        continue;
                    }
                    if (pass == 0) rooms++;
                    g_icons[i] = make_icon(map, ref, kSpots[i], room);
                    if (g_icons[i]) {
                        placed++;
                    } else if (pass == 0) {
                        retry[retries++] = i;
                    } else {
                        size_t l = std::strlen(missing);
                        if (l < sizeof(missing) - 40)
                            std::snprintf(missing + l, sizeof(missing) - l, "%s%s (no room outline)", l ? ", " : "",
                                          kSpots[i].scene);
                    }
                }
            }
            if (rooms == 0) {
                static bool s_loggedRooms = false;
                if (!s_loggedRooms) {
                    s_loggedRooms = true;
                    log("[map icons] no map rooms found yet; trying again later");
                }
                return;
            }
            g_built = true;
            log("[map icons] placed %d of %d icons%s%s", placed, kSpotCount, missing[0] ? "; not placed: " : "", missing);
            Vector3 cp = il2::alive(compassGo) ? position(compassGo) : Vector3{};
            Vector3 ml = CALL(Vector3, Transform_get_lossyScale, transform(map));
            log("[map icons] compass at (%.2f, %.2f, %.2f), map scale %.3f, last icon at (%.2f, %.2f) size %.3f",
                (double)cp.x, (double)cp.y, (double)cp.z, (double)ml.x, (double)g_lastTarget.x, (double)g_lastTarget.y,
                (double)g_lastTarget.z);
        }
    }

    namespace {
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

        Object* sprite_of(Object* goOrT) {
            Object* sr = goOrT ? get_component(goOrT, gen::t::T_SpriteRenderer) : nullptr;
            Object* sp = sr ? CALL(Object*, SpriteRenderer_get_sprite, sr) : nullptr;
            return il2::alive(sp) ? sp : nullptr;
        }

        Object* first_of_type(const char* qualified) {
            Object* type = il2::type_by_name(qualified);
            if (!type) return nullptr;
            for (Object* o : il2::elements<Object*>(CALL(il2::Array<Object*>*, Resources_FindObjectsOfTypeAll, type)))
                if (il2::alive(o)) return o;
            return nullptr;
        }

        void find_game_sprites() {
            if (!HAS(Resources_FindObjectsOfTypeAll)) return;
            if (!g_gameSprite[0]) {
                Object* hp = first_of_type(OBF("InventoryItemHeartPieces, Assembly-CSharp"));
                if (hp) g_gameSprite[0] = sprite_of(child_named(transform(hp), "Pieces 4"));
            }
            if (!g_gameSprite[1]) {
                Object* sp = first_of_type(OBF("InventoryItemSpoolPieces, Assembly-CSharp"));
                if (sp) {
                    g_gameSprite[1] = sprite_of(sp);
                    g_spoolOverlay = sprite_of(child_named(transform(sp), "Full"));
                }
            }
        }

        void add_overlay(Object* icon, Object* baseSr, Object* sprite) {
            Object* go = object_new(il2::klass(gen::t::T_GameObject));
            if (!go) return;
            CALL(void, GameObject_ctor_name, go, il2::str("Overlay"));
            Object* sr = CALL(Object*, GameObject_AddComponent, go, il2::type_of(gen::t::T_SpriteRenderer));
            if (!il2::alive(sr)) return;
            CALL(void, SpriteRenderer_set_sprite, sr, sprite);
            CALL(void, GameObject_set_layer, go, CALL(int32_t, GameObject_get_layer, game_object(icon)));
            CALL(void, Renderer_set_sortingLayerID, sr, CALL(int32_t, Renderer_get_sortingLayerID, baseSr));
            CALL(void, Renderer_set_sortingOrder, sr, CALL(int32_t, Renderer_get_sortingOrder, baseSr) + 1);
            Object* mat = CALL(Object*, Renderer_get_sharedMaterial, baseSr);
            if (il2::alive(mat)) CALL(void, Renderer_set_sharedMaterial, sr, mat);
            CALL(void, Transform_SetParent2, transform(go), transform(icon), false);
            CALL(void, Transform_set_localPosition, transform(go), Vector3{0.0f, 0.0f, -0.01f});
            CALL(void, Transform_set_localScale, transform(go), Vector3{1.0f, 1.0f, 1.0f});
        }

        void apply_game_sprites() {
            for (int k = 0; k < 2; k++) {
                if (g_usingGame[k] || !il2::alive(g_gameSprite[k])) continue;
                Bounds b = CALL(Bounds, Sprite_get_bounds, g_gameSprite[k]);
                float size = b.extents.x > b.extents.y ? b.extents.x * 2.0f : b.extents.y * 2.0f;
                if (size <= 0.0f) continue;
                for (int i = 0; i < kSpotCount; i++) {
                    if (kSpots[i].kind != k || !il2::alive(g_icons[i]) || g_targets[i] <= 0.0f) continue;
                    Object* sr = get_component(g_icons[i], gen::t::T_SpriteRenderer);
                    if (!sr) continue;
                    CALL(void, SpriteRenderer_set_sprite, sr, g_gameSprite[k]);
                    CALL(void, SpriteRenderer_set_color, sr, il2::Color{1.0f, 1.0f, 1.0f, 1.0f});
                    if (k == 1 && il2::alive(g_spoolOverlay)) add_overlay(g_icons[i], sr, g_spoolOverlay);
                    float sc = g_targets[i] / size;
                    CALL(void, Transform_set_localScale, transform(g_icons[i]), Vector3{sc, sc, 1.0f});
                }
                g_usingGame[k] = true;
                log("[map icons] using the inventory's %s picture", k == 0 ? "ancient mask" : "spool");
            }
        }
    }

    void tick_map_icons() {
        const auto& st = settings::get();
        bool want[2] = {st.mapMaskIcons, st.mapSpoolIcons};
        if (!want[0] && !want[1] && !g_built) return;
        if (!apis_ok()) {
            if (!g_loggedApis) {
                g_loggedApis = true;
                log("[map icons] some game functions weren't found; map icons are off");
            }
            return;
        }
        Object* map = GM_gameMap::get(gm());
        if (!il2::alive(map)) {
            if (!g_loggedNoMap && gm()) {
                g_loggedNoMap = true;
                log("[map icons] the game's map isn't loaded yet");
            }
            return;
        }
        if (map != g_map) {
            g_map = map;
            g_built = false;
            g_retry = 0;
        }
        if (!g_built) {
            if (!want[0] && !want[1]) return;
            if (g_retry > 0) { g_retry--; return; }
            g_retry = 120;
            if (!object_new_ok()) {
                if (!g_loggedApis) {
                    g_loggedApis = true;
                    log("[map icons] this game build isn't the one the icon code was checked against; map icons are off");
                }
                return;
            }
            build(map);
            if (!g_built) return;
        }
        if ((want[0] || want[1]) && (!g_usingGame[0] || !g_usingGame[1]) && --g_searchTimer <= 0) {
            g_searchTimer = 300;
            find_game_sprites();
            apply_game_sprites();
            if ((!g_usingGame[0] || !g_usingGame[1]) && !g_loggedSearch) {
                g_loggedSearch = true;
                log("[map icons] the game's %s icon isn't loaded yet; using SilkDebug's until it is",
                    !g_usingGame[0] && !g_usingGame[1] ? "mask shard and spool" : !g_usingGame[0] ? "mask shard" : "spool");
            }
        }
        if (--g_collectedTimer <= 0) {
            g_collectedTimer = 60;
            for (int i = 0; i < kSpotCount; i++) g_collected[i] = scene_bool(kSpots[i].saveScene ? kSpots[i].saveScene : kSpots[i].scene, kSpots[i].id) == 1;
        }
        int active = 0, collected = 0, first = -1;
        for (int i = 0; i < kSpotCount; i++) {
            Object* go = g_icons[i];
            if (g_collected[i]) collected++;
            if (!il2::alive(go)) continue;
            bool on = want[kSpots[i].kind] && !g_collected[i];
            if (CALL(bool, GameObject_get_activeSelf, go) != on) CALL(void, GameObject_SetActive, go, on);
            if (on) {
                active++;
                if (first < 0) first = i;
            }
        }
        Object* mapGo = game_object(map);
        bool shown = mapGo && CALL(bool, GameObject_get_activeInHierarchy, mapGo);
        if (shown && !g_mapWasShown && g_shownLogs < 3) {
            g_shownLogs++;
            int built = 0;
            for (Object* go : g_icons) built += il2::alive(go) ? 1 : 0;
            if (first >= 0) {
                Object* go = g_icons[first];
                Vector3 p = position(go);
                Vector3 sc = CALL(Vector3, Transform_get_lossyScale, transform(go));
                log("[map icons] map opened: %d icons built, %d showing, %d collected; %s icon at (%.2f, %.2f, %.2f) "
                    "scale %.3f, visible %d",
                    built, active, collected, kSpots[first].scene, (double)p.x, (double)p.y, (double)p.z, (double)sc.x,
                    (int)CALL(bool, GameObject_get_activeInHierarchy, go));
            } else {
                log("[map icons] map opened: %d icons built, none showing (%d collected)", built, collected);
            }
        }
        g_mapWasShown = shown;
    }
}
