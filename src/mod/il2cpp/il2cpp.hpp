#pragma once

#include <cstring>
#include <type_traits>

#include "il2cpp/il2cpp_types.hpp"
#include "game/offsets.hpp"
#include "il2cpp/obf.hpp"

namespace il2 {
    namespace ClassLayout {
        constexpr int Name = 0x10;
        constexpr int Namespace = 0x18;
        constexpr int ByvalArg = 0x20;
        constexpr int Parent = 0x58;
        constexpr int StaticFields = 0xB8;
    }

    constexpr int kNamedListListOffset = 0x18;

    uintptr_t base();

    template <typename R = void, typename... A>
    inline R call_raw(uintptr_t rva, A... a) {
        if (rva == 0) {
            if constexpr (std::is_void_v<R>) return;
            else return R{};
        }
        using Fn = R (*)(A..., uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
        return reinterpret_cast<Fn>(base() + rva)(a..., 0, 0, 0, 0, 0, 0, 0, 0);
    }

    template <typename R, int Argc, bool Static, typename... A>
    inline R call_checked(uintptr_t rva, A... a) {
        static_assert(Argc < 0 || (int)sizeof...(A) == Argc + (Static ? 0 : 1),
                      "argument count does not match the method signature in dump.cs");
        return call_raw<R>(rva, a...);
    }

#define CALL(R, Id, ...) \
    ::il2::call_checked<R, ::gen::m::Id##_argc, ::gen::m::Id##_static>(::obf::addr<::gen::m::Id>() __VA_OPT__(,) __VA_ARGS__)
#define HAS(Id) (::gen::m::Id != 0)

    template <typename Gen, typename T>
    constexpr bool member_type_ok() {
        if constexpr (std::is_same_v<Gen, Missing>) return true;
        else if constexpr (std::is_same_v<Gen, T>) return true;
        else if constexpr (std::is_same_v<Gen, Object*>) return std::is_pointer_v<T>;
        else if constexpr (std::is_enum_v<T>) return sizeof(T) == sizeof(Gen);
        else return false;
    }

    template <typename T, typename Gen, int Off, uintptr_t Get, uintptr_t Set>
    struct Member {
        static_assert(member_type_ok<Gen, T>(), "member type in the C++ code differs from the type in dump.cs");
        static constexpr bool available = Off >= 0 || Get != 0;
        static constexpr bool writable = Off >= 0 || Set != 0;

        static T get(const void* obj, T dflt = T{}) {
            if (!obj) return dflt;
            if constexpr (Off >= 0) {
                T v;
                std::memcpy(&v, static_cast<const char*>(obj) + Off, sizeof(T));
                return v;
            } else if constexpr (Get != 0) {
                return call_raw<T>(::obf::addr<Get>(), obj);
            } else {
                return dflt;
            }
        }

        static bool set(void* obj, T value) {
            if (!obj) return false;
            if constexpr (Off >= 0) {
                std::memcpy(static_cast<char*>(obj) + Off, &value, sizeof(T));
                return true;
            } else if constexpr (Set != 0) {
                call_raw<void>(::obf::addr<Set>(), obj, value);
                return true;
            } else {
                return false;
            }
        }

        static bool toggle(void* obj) {
            static_assert(std::is_same_v<T, bool>);
            return set(obj, !get(obj));
        }
    };

    template <typename T, typename Gen, uintptr_t Get, uintptr_t Set>
    struct StaticMember {
        static_assert(member_type_ok<Gen, T>(), "member type in the C++ code differs from the type in dump.cs");
        static constexpr bool available = Get != 0;
        static T get(T dflt = T{}) {
            if constexpr (Get != 0) return call_raw<T>(::obf::addr<Get>());
            else return dflt;
        }
        static void set(T v) {
            if constexpr (Set != 0) call_raw<void>(::obf::addr<Set>(), v);
        }
    };

#define IL2_MEMBER(Id, T) \
    using Id = ::il2::Member<T, ::gen::f::Id##_t, ::gen::f::Id, ::gen::m::Id##_get, ::gen::m::Id##_set>
#define IL2_STATIC(Id, T) \
    using Id = ::il2::StaticMember<T, ::gen::f::Id##_t, ::gen::m::Id##_get, ::gen::m::Id##_set>

    void* klass(uintptr_t typeinfo_rva);
    template <typename T>
    T* static_field(uintptr_t typeinfo_rva, int offset) {
        if (offset < 0) return nullptr;
        char* k = static_cast<char*>(klass(typeinfo_rva));
        if (!k) return nullptr;
        char* statics = *reinterpret_cast<char**>(k + ClassLayout::StaticFields);
        return statics ? reinterpret_cast<T*>(statics + offset) : nullptr;
    }
#define SFIELD(T, TypeInfoId, FieldId) ::il2::static_field<T>(::gen::t::TypeInfoId, ::gen::f::FieldId)

    String* str(const char* s);
    int to_utf8(const String* s, char* out, int cap);
    bool str_eq(const String* s, const char* ascii);

    void* klass(uintptr_t typeinfo_rva);
    Object* type_of(uintptr_t typeinfo_rva);
    Object* type_by_name(const char* qualifiedName);
    const char* class_name(const void* obj);
    bool is_a(const void* obj, const char* name);

    inline bool alive(const void* uobj) {
        if (!uobj) return false;
        intptr_t cached;
        std::memcpy(&cached, static_cast<const char*>(uobj) + 0x10, sizeof(cached));
        return cached != 0;
    }

    template <typename T>
    struct Span {
        T* data = nullptr;
        int count = 0;
        T* begin() const { return data; }
        T* end() const { return data + count; }
    };

    template <typename T>
    Span<T> elements(const void* arrayOrList) {
        Span<T> s;
        if (!arrayOrList) return s;
        const char* nm = class_name(arrayOrList);
        if (nm && std::strncmp(nm, "List`", 5) == 0) {
            auto* l = static_cast<const List<T>*>(arrayOrList);
            if (l->items) {
                s.data = l->items->items;
                s.count = l->size < (int)l->items->max_length ? l->size : (int)l->items->max_length;
            }
        } else {
            auto* a = static_cast<const Array<T>*>(arrayOrList);
            s.data = const_cast<T*>(a->items);
            s.count = (int)a->max_length;
        }
        return s;
    }

    bool runtime_ready();
}
