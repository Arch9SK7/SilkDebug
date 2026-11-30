#pragma once

#include <cstddef>
#include <cstdint>

enum class RetKind { missing, none, integer, fp, indirect };

namespace il2 {
    struct Object {
        void* klass;
        void* monitor;
    };

    struct String {
        Object obj;
        int32_t length;
        char16_t chars[1];
    };

    template <typename T>
    struct Array {
        Object obj;
        void* bounds;
        uint64_t max_length;
        T items[1];
    };

    template <typename T>
    struct List {
        Object obj;
        Array<T>* items;
        int32_t size;
        int32_t version;
    };

    struct Vector2 { float x, y; };
    struct Vector3 { float x, y, z; };
    struct Vector4 { float x, y, z, w; };
    struct Vector2Int { int32_t x, y; };
    struct Color { float r, g, b, a; };
    struct Bounds { Vector3 center; Vector3 extents; };

    struct Missing {};
    struct Opaque;
}
