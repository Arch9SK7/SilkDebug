#include <cstdint>
#include <cstring>

#include "core/core.hpp"
#include "features/ingame_menu.hpp"
#include "game/game.hpp"
#include "nn/fs.h"

using namespace game;
using core::console::log;

namespace ingame {
    namespace {
        constexpr uintptr_t kObjectNewRva = 0xA502D0;
        constexpr uintptr_t kObjectNewCallSiteRva = 0x279FE04;
    }

    bool object_new_ok() {
        if (gen::m::InvCursor_SetTarget != 0x279FA20) return false;
        uintptr_t site = ::obf::addr<kObjectNewCallSiteRva>();
        uint32_t insn = *reinterpret_cast<const uint32_t*>(il2::base() + site);
        if ((insn & 0xFC000000u) != 0x94000000u) return false;
        int64_t imm = static_cast<int64_t>(static_cast<int32_t>(insn << 6) >> 6) * 4;
        return site + imm == ::obf::addr<kObjectNewRva>();
    }

    Object* object_new(void* klass) {
        if (!klass || !object_new_ok()) return nullptr;
        return reinterpret_cast<Object* (*)(void*)>(il2::base() + ::obf::addr<kObjectNewRva>())(klass);
    }

    Object* png_texture(const uint8_t* png, long size, int32_t* w, int32_t* h) {
        if (size < 24 || !gen::t::T_Texture2D || !HAS(Texture2D_ctor) || !HAS(ImageConversion_LoadImage) ||
            !HAS(Array_CreateInstance))
            return nullptr;
        Object* byteType = il2::type_by_name(OBF("System.Byte"));
        if (!byteType) return nullptr;
        auto* bytes = reinterpret_cast<il2::Array<uint8_t>*>(CALL(Object*, Array_CreateInstance, byteType, (int32_t)size));
        if (!bytes || (long)bytes->max_length != size) return nullptr;
        std::memcpy(bytes->items, png, size);
        Object* tex = object_new(il2::klass(gen::t::T_Texture2D));
        if (!tex) return nullptr;
        CALL(void, Texture2D_ctor, tex, 2, 2, (int32_t)gen::e::E_TexFmt_RGBA32, false);
        if (!CALL(bool, ImageConversion_LoadImage, tex, reinterpret_cast<Object*>(bytes))) return nullptr;
        *w = (png[16] << 24) | (png[17] << 16) | (png[18] << 8) | png[19];
        *h = (png[20] << 24) | (png[21] << 16) | (png[22] << 8) | png[23];
        if (*w <= 0 || *h <= 0) return nullptr;
        if (HAS(Object_set_hideFlags)) CALL(void, Object_set_hideFlags, tex, (int32_t)32);
        return tex;
    }

    Object* png_sprite(const uint8_t* png, long size, float pixelsPerUnit) {
        if (!HAS(Sprite_Create)) return nullptr;
        int32_t w = 0, h = 0;
        Object* tex = png_texture(png, size, &w, &h);
        if (!tex) return nullptr;
        Object* sprite = CALL(Object*, Sprite_Create, tex, il2::Vector4{0, 0, (float)w, (float)h}, il2::Vector2{0.5f, 0.5f},
                              pixelsPerUnit);
        if (!il2::alive(sprite)) return nullptr;
        if (HAS(Object_set_hideFlags)) CALL(void, Object_set_hideFlags, sprite, (int32_t)32);
        return sprite;
    }

    namespace {
        constexpr const char* kIconPath = "sd:/config/silksong-debugmod/tab_icon.png";
        constexpr long kMaxIconBytes = 1024 * 1024;

        const uint8_t kBuiltinPng[] = {
#include "features/tab_icon_png.inc"
        };

        bool apis_ok() {
            return IP_listIcon::available && gen::t::T_Texture2D && HAS(Texture2D_ctor) &&
                   HAS(ImageConversion_LoadImage) && HAS(Sprite_Create) && HAS(Sprite_get_rect) &&
                   HAS(Sprite_get_pivot) && HAS(Sprite_get_pixelsPerUnit) && HAS(Array_CreateInstance) &&
                   HAS(Type_GetType);
        }

        uint8_t* read_sd_png(long& size) {
            nn::fs::FileHandle h{};
            if (nn::fs::OpenFile(&h, kIconPath, nn::fs::OpenMode_Read) != 0) return nullptr;
            size = 0;
            nn::fs::GetFileSize(&size, h);
            uint8_t* buf = nullptr;
            if (size > 8 && size <= kMaxIconBytes) {
                buf = new uint8_t[size];
                if (nn::fs::ReadFile(h, 0, buf, size) != 0) {
                    delete[] buf;
                    buf = nullptr;
                }
            }
            nn::fs::CloseFile(h);
            static const uint8_t kSig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
            if (buf && std::memcmp(buf, kSig, 8) != 0) {
                log("[menu] %s isn't a PNG; using the built-in tab icon", kIconPath);
                delete[] buf;
                buf = nullptr;
            }
            return buf;
        }

        Object* make_sprite(const uint8_t* png, long size, Object* like) {
            int32_t w = 0, h = 0;
            Object* tex = png_texture(png, size, &w, &h);
            if (!tex) {
                log("[menu] tab icon: the PNG could not be decoded");
                return nullptr;
            }

            il2::Vector4 lr = CALL(il2::Vector4, Sprite_get_rect, like);
            il2::Vector2 lp = CALL(il2::Vector2, Sprite_get_pivot, like);
            float lppu = CALL(float, Sprite_get_pixelsPerUnit, like);
            if (lr.z <= 0 || lr.w <= 0 || lppu <= 0) return nullptr;
            float worldSize = (lr.z > lr.w ? lr.z : lr.w) / lppu;
            float ppu = (float)(w > h ? w : h) / worldSize;
            il2::Vector2 pivot{lp.x / lr.z, lp.y / lr.w};

            Object* sprite = CALL(Object*, Sprite_Create, tex, il2::Vector4{0, 0, (float)w, (float)h}, pivot, ppu);
            if (!il2::alive(sprite)) return nullptr;
            if (HAS(Object_set_hideFlags)) CALL(void, Object_set_hideFlags, sprite, (int32_t)32);
            return sprite;
        }
    }

    void apply_tab_icon(Object* pane) {
        if (!il2::alive(pane) || !apis_ok()) return;
        if (!object_new_ok()) {
            log("[menu] tab icon: this game build isn't the one the icon code was checked against; keeping the Journal icon");
            return;
        }
        Object* like = IP_listIcon::get(pane);
        if (!il2::alive(like)) return;

        long size = 0;
        uint8_t* sd = read_sd_png(size);
        Object* sprite = sd ? make_sprite(sd, size, like) : nullptr;
        if (sd) {
            delete[] sd;
            if (sprite) log("[menu] tab icon loaded from %s", kIconPath);
        }
        if (!sprite) sprite = make_sprite(kBuiltinPng, (long)sizeof(kBuiltinPng), like);
        if (!sprite) {
            log("[menu] tab icon: couldn't build the icon; keeping the Journal one");
            return;
        }
        IP_listIcon::set(pane, sprite);
    }
}
