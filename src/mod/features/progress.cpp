#include <cstdio>
#include <cstring>

#include "core/core.hpp"
#include "features/ingame_menu.hpp"
#include "game/game.hpp"

using namespace game;
using core::console::log;

namespace ingame {
    namespace {
        struct DictEntry {
            int32_t hashCode;
            int32_t next;
            Object* key;
            Object* value;
        };

        bool str_ieq(String* s, const char* lower) {
            if (!s) return false;
            int n = (int)std::strlen(lower);
            if (s->length != n) return false;
            for (int i = 0; i < n; i++) {
                char16_t c = s->chars[i];
                if (c >= 'A' && c <= 'Z') c = (char16_t)(c - 'A' + 'a');
                char16_t want = (char16_t)lower[i];
                if (want >= 'A' && want <= 'Z') want = (char16_t)(want - 'A' + 'a');
                if (c != want) return false;
            }
            return true;
        }

        Object* dict_find(Object* dict, const char* key, bool ignoreCase) {
            if (!il2::alive(dict)) return nullptr;
            auto* entries = *reinterpret_cast<il2::Array<DictEntry>**>(reinterpret_cast<char*>(dict) + 0x18);
            int32_t count = *reinterpret_cast<int32_t*>(reinterpret_cast<char*>(dict) + 0x20);
            if (!entries || count <= 0) return nullptr;
            if (count > (int32_t)entries->max_length) count = (int32_t)entries->max_length;
            for (int32_t i = 0; i < count; i++) {
                const DictEntry& e = entries->items[i];
                if (e.next < -1 || !e.key) continue;
                String* k = reinterpret_cast<String*>(e.key);
                if (ignoreCase ? str_ieq(k, key) : il2::str_eq(k, key)) return e.value;
            }
            return nullptr;
        }
    }

    bool scene_bool_set(const char* scene, const char* id, bool value) {
        if (!HAS(SceneData_get_instance) || !SceneData_persistentBools::available) return false;
        Object* sd = CALL(Object*, SceneData_get_instance);
        if (!il2::alive(sd)) return false;
        Object* coll = SceneData_persistentBools::get(sd);
        if (!coll) return false;
        Object* scenes = *reinterpret_cast<Object**>(reinterpret_cast<char*>(coll) + 0x18);
        Object* inner = dict_find(scenes, scene, true);
        Object* item = inner ? dict_find(inner, id, false) : nullptr;
        if (!item) return false;
        *reinterpret_cast<uint8_t*>(reinterpret_cast<char*>(item) + 0x21) = value ? 1 : 0;
        return true;
    }

    int scene_bool(const char* scene, const char* id) {
        if (!HAS(SceneData_get_instance) || !SceneData_persistentBools::available) return -1;
        Object* sd = CALL(Object*, SceneData_get_instance);
        if (!il2::alive(sd)) return -1;
        Object* coll = SceneData_persistentBools::get(sd);
        if (!coll) return -1;
        Object* scenes = *reinterpret_cast<Object**>(reinterpret_cast<char*>(coll) + 0x18);
        Object* inner = dict_find(scenes, scene, true);
        if (!inner) return 0;
        Object* item = dict_find(inner, id, false);
        if (!item) return 0;
        return *reinterpret_cast<uint8_t*>(reinterpret_cast<char*>(item) + 0x21) ? 1 : 0;
    }
}
