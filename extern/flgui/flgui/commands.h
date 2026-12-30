#pragma once

#include <cstdint>
#include <new>
#include <type_traits>
#include <utility>
#include "../extern/lib-utils/containers/fast_vector.h"
#include "math_structs.h"

namespace flgui {

static_assert(sizeof(RectF) == 16 && alignof(RectF) == 4, "RectF must be 16 bytes");
static_assert(sizeof(Color) == 4, "Color must be 4 bytes");

enum class DrawCmdType : uint8_t {
    SetClip = 0,
    FillRect = 1,
    CustomBegin = 2
};

struct alignas(16) DrawCmd {
    union {
        uint8_t raw[28];

        RectF clip_rect;

        struct {
            RectF rect;
            Color color;
            float round_top;
            float round_bottom;
        } fill_rect;
    };

    DrawCmdType type;

    template <typename T>
    const T& cast() const noexcept {
        static_assert(sizeof(T) <= sizeof(raw) && alignof(T) <= alignof(decltype(raw)));
        return *std::launder(reinterpret_cast<const T*>(raw));
    }

    template <typename T>
    T& cast() noexcept {
        static_assert(sizeof(T) <= sizeof(raw) && alignof(T) <= alignof(decltype(raw)));
        return *std::launder(reinterpret_cast<T*>(raw));
    }
};

static_assert(sizeof(DrawCmd) == 32, "DrawCmd must remain 32 bytes");

class DrawCommandList {
   protected:
    libut_conts::FastVectorRealloc<DrawCmd> cmds;

   public:
    void clear_command_list() noexcept {
        cmds.clear();
    }

    void set_clip(RectF clip_rect) {
        DrawCmd cmd{};
        cmd.type = DrawCmdType::SetClip;
        cmd.clip_rect = clip_rect;
        cmds.push_back(cmd);
    }

    void fill_rect(RectF rect, Color color, float round_top = 0.0f, float round_bottom = 0.0f) {
        if (rect.w <= 0.0f || rect.h <= 0.0f)
            return;

        DrawCmd cmd{};
        cmd.type = DrawCmdType::FillRect;
        cmd.fill_rect.rect = rect;
        cmd.fill_rect.color = color;
        cmd.fill_rect.round_top = round_top;
        cmd.fill_rect.round_bottom = round_bottom;
        cmds.push_back(cmd);
    }

    template <typename T, typename... Args>
    T& push_custom(DrawCmdType custom_type, Args&&... args) {
        static_assert(sizeof(T) <= sizeof(DrawCmd::raw) && alignof(T) <= 16, "T does not fit into DrawCmd");
        static_assert(std::is_trivially_destructible_v<T>, "Custom header T must be trivially destructible");

        DrawCmd cmd{};
        cmd.type = custom_type;
        cmds.push_back(cmd);

        return *(new (cmds[cmds.size() - 1].raw) T(std::forward<Args>(args)...));
    }

    const DrawCmd* commands_data() const noexcept { return cmds.data(); }
    DrawCmd* commands_data() noexcept { return cmds.data(); }
    uint32_t commands_count() const noexcept { return static_cast<uint32_t>(cmds.size()); }
};

}  // namespace flgui
