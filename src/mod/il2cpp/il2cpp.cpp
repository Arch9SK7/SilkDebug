#include "il2cpp/il2cpp.hpp"

#include "exlaunch.hpp"

namespace il2 {
    uintptr_t base() {
        static uintptr_t s_base = 0;
        if (s_base == 0) s_base = exl::util::modules::GetTargetStart();
        return s_base;
    }

    String* str(const char* s) {
        if (!s) s = "";
        char16_t buf[512];
        int n = 0;
        const int cap = (int)(sizeof(buf) / sizeof(buf[0]));
        const unsigned char* u = reinterpret_cast<const unsigned char*>(s);
        while (*u && n < cap) {
            uint32_t c = *u++;
            int extra = 0;
            if (c >= 0xF0 && c < 0xF8) { c &= 0x07; extra = 3; }
            else if (c >= 0xE0) { c &= 0x0F; extra = 2; }
            else if (c >= 0xC0) { c &= 0x1F; extra = 1; }
            else if (c >= 0x80) { c = '?'; }
            for (; extra > 0; extra--) {
                if ((*u & 0xC0) != 0x80) { c = '?'; break; }
                c = (c << 6) | (*u++ & 0x3F);
            }
            if (c >= 0x10000) {
                if (n + 2 > cap) break;
                c -= 0x10000;
                buf[n++] = static_cast<char16_t>(0xD800 | (c >> 10));
                buf[n++] = static_cast<char16_t>(0xDC00 | (c & 0x3FF));
            } else {
                buf[n++] = static_cast<char16_t>(c);
            }
        }
        return CALL(String*, String_Ctor, buf, 0, n);
    }

    int to_utf8(const String* s, char* out, int cap) {
        if (cap <= 0) return 0;
        out[0] = '\0';
        if (!s) return 0;
        int o = 0;
        for (int i = 0; i < s->length; i++) {
            char16_t c = s->chars[i];
            if (c < 0x80) {
                if (o + 1 >= cap) break;
                out[o++] = static_cast<char>(c);
            } else if (c < 0x800) {
                if (o + 2 >= cap) break;
                out[o++] = static_cast<char>(0xC0 | (c >> 6));
                out[o++] = static_cast<char>(0x80 | (c & 0x3F));
            } else {
                if (o + 3 >= cap) break;
                out[o++] = static_cast<char>(0xE0 | (c >> 12));
                out[o++] = static_cast<char>(0x80 | ((c >> 6) & 0x3F));
                out[o++] = static_cast<char>(0x80 | (c & 0x3F));
            }
        }
        out[o] = '\0';
        return o;
    }

    bool str_eq(const String* s, const char* ascii) {
        if (!s || !ascii) return false;
        int n = static_cast<int>(std::strlen(ascii));
        if (n != s->length) return false;
        for (int i = 0; i < n; i++) {
            if (s->chars[i] != static_cast<unsigned char>(ascii[i])) return false;
        }
        return true;
    }

    void* klass(uintptr_t typeinfo_rva) {
        if (typeinfo_rva == 0) return nullptr;
        auto* slot = reinterpret_cast<uintptr_t*>(base() + typeinfo_rva);
        uintptr_t v = *slot;
        if (v & 1) {
            if (gen::kInitRuntimeMetadata == 0) return nullptr;
            reinterpret_cast<void (*)(uintptr_t*)>(base() + ::obf::addr<gen::kInitRuntimeMetadata>())(slot);
            v = *slot;
            if (v & 1) return nullptr;
        }
        return reinterpret_cast<void*>(v);
    }

    Object* type_of(uintptr_t typeinfo_rva) {
        void* k = klass(typeinfo_rva);
        if (!k) return nullptr;
        intptr_t handle = reinterpret_cast<intptr_t>(static_cast<char*>(k) + ClassLayout::ByvalArg);
        return CALL(Object*, Type_GetTypeFromHandle, handle);
    }

    Object* type_by_name(const char* qualifiedName) {
        return CALL(Object*, Type_GetType, str(qualifiedName), false);
    }

    const char* class_name(const void* obj) {
        if (!obj) return nullptr;
        auto* k = static_cast<const Object*>(obj)->klass;
        if (!k) return nullptr;
        return *reinterpret_cast<const char* const*>(static_cast<const char*>(k) + ClassLayout::Name);
    }

    bool is_a(const void* obj, const char* name) {
        if (!obj) return false;
        const void* k = static_cast<const Object*>(obj)->klass;
        for (int depth = 0; k && depth < 32; depth++) {
            const char* n = *reinterpret_cast<const char* const*>(static_cast<const char*>(k) + ClassLayout::Name);
            if (n && std::strcmp(n, name) == 0) return true;
            k = *reinterpret_cast<const void* const*>(static_cast<const char*>(k) + ClassLayout::Parent);
        }
        return false;
    }

    bool runtime_ready() {
        return HAS(String_Ctor) && HAS(Type_GetTypeFromHandle);
    }
}

namespace obf {
    volatile uint8_t g_zero = 0;

    uint64_t game_key() {
        static uint64_t s_key = 0;
        static bool s_ready = false;
        if (!s_ready) {
            if (gen::kObfSampleA != 0 && gen::kObfSampleB != 0) {
                uint64_t h = 0xcbf29ce484222325ull;
                const uintptr_t samples[2] = {gen::kObfSampleA, gen::kObfSampleB};
                for (uintptr_t r : samples) {
                    const auto* p = reinterpret_cast<const volatile uint8_t*>(il2::base() + r);
                    for (int i = 0; i < 64; i++) {
                        h ^= p[i];
                        h *= 0x100000001b3ull;
                    }
                }
                s_key = mix(h);
            }
            s_ready = true;
        }
        return s_key;
    }
}
