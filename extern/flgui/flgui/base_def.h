#pragma once

#include <cassert>
#include <chrono>
#include <cstdint>
namespace flgui {

enum class RoundingStrategy {
    layout_rounded,
    //round_edges_to_int,
    //use_float,
};

// enum class FrameDrawType {
//     normal,
//     only_events,
//     measures_or_events,
// };

bool is_frame_draw_enabled();
void set_frame_draw_enabled(bool need_draw = true);
bool is_layout_rounded();

class ScopedFrameNeedDraw {
    bool prev_;

public:
    explicit ScopedFrameNeedDraw(bool enabled) noexcept
        : prev_(is_frame_draw_enabled()) {
        set_frame_draw_enabled(enabled);
    }

    ~ScopedFrameNeedDraw() noexcept {
        set_frame_draw_enabled(prev_);
    }

    ScopedFrameNeedDraw(const ScopedFrameNeedDraw&) = delete;
    ScopedFrameNeedDraw& operator=(const ScopedFrameNeedDraw&) = delete;
};



#define FLYTT_GUI_ASSERT(x) assert(x)




// Time utils

using TimeTicks = int64_t;
using TimeMs = int64_t;

static constexpr TimeTicks _ticks_per_sec = std::chrono::steady_clock::period::den / std::chrono::steady_clock::period::num;
static constexpr TimeTicks _ticks_per_ms =
    std::chrono::steady_clock::period::den / (std::chrono::steady_clock::period::num * 1000ll);

inline TimeTicks now_ticks() {
    return std::chrono::steady_clock::now().time_since_epoch().count();
}

inline TimeTicks ticks_from_ms(TimeMs ms) {
    return ms * _ticks_per_ms;
}

}  // namespace flgui