#pragma once

#include "math_structs.h"

namespace flgui {

struct Metrics{
    
    float scale = 1.0f;

    float wnd_border{0.0f};
    float wnd_border_round{4.0f};

    // padding for a whole widget in rect.
    VecF widget_padding = VecF{2.0f, 2.0f};

    // padding after frame (if any) f.e. - in button.
    VecF widget_frame_padding = VecF{3.0f, 2.0f};

    // rounding for widget rect frame
    float widget_frame_corner_round = 4.0f;

    
    void rescale_from_base(const Metrics& base_m, float new_scale) {
        assert(base_m.scale == 1.0f && "base_m must have scale == 1.0f");
        assert(new_scale > 0.0f && "new_scale must be positive");

        if (scale == new_scale) {
            return;
        }

        if (new_scale == 1.0f) {
            *this = base_m;
            return;
        }

        scale = new_scale;
        wnd_border = base_m.wnd_border * new_scale;
        wnd_border_round = base_m.wnd_border_round * new_scale;
        widget_padding = VecF{
            base_m.widget_padding.x * new_scale,
            base_m.widget_padding.y * new_scale
        };
        widget_frame_padding = VecF{
            base_m.widget_frame_padding.x * new_scale,
            base_m.widget_frame_padding.y * new_scale
        };
        widget_frame_corner_round = base_m.widget_frame_corner_round * new_scale;
    }


};

}  // namespace flgui