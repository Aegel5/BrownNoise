#include "widgets.h"
#include "flgui.h"

namespace flgui {

// void move_cursor(int delt) {}

std::optional<float> _draw_sld(float& drag_offset, bool& clicked, std::string_view text, float prc) {
    auto x = std::max(area_avail().w, mtrs_widget_fr_h() * 4);
    auto rect = area_acquire({x, mtrs_widget_fr_h()});

    rect.shrink(mtrs_widget_pad());

    float total_width = rect.w;
    auto pos = rect.get_pos();

    std::optional<float> res{};

    // calc rect
    auto text_w = canvas_text_measure(text).x;
    min2(text_w, total_width);

    // calc rect2
    RectF rect2;
    const float start_ = rect.x;
    const auto slider_w = std::min(mtrs_text_h(), total_width);
    const auto avalib_w = total_width - slider_w;
    const float end_ = start_ + avalib_w;

    float current_ = 0;

    auto calc_rect2 = [&]() {
        current_ = avalib_w * prc + start_;
        rect2 = rect;
        rect2.move_x_delt(avalib_w * prc);
        rect2.set_width(slider_w);
        rect2.shrink(scale_round({1.0f, 1.0f}));
    };
    calc_rect2();

    // ---- process mouse and RECALC percent!
    auto mouse_click = try_consume_mouse_click(rect, MouseKey::Left);
    if (mouse_click) {
        // user clicked on our slider!
        clicked = true;
        auto pos = mouse_click->pos;
        // В момент клика (где устанавливается clicked = true):
        if (rect2.is_contains(pos)) {
            // click on slider
            drag_offset = pos.x - current_; // 0.0f, если кликнули по треку и бегунок прыгает под курсор                
        } else {
            // click on empty space, center - slider!
            auto cur = pos.x;
            cur -= slider_w / 2;
            clamp2(cur, start_, end_);
            res = prc = (cur - start_) / avalib_w;
            calc_rect2();
            drag_offset = slider_w / 2;
        }
    } else {
        if (clicked && !is_mouse_pressed(MouseKey::Left)) {
            clicked = false;
            // do not round current_ by pixel grid for more precision (precision > render quality)
        }
    }

    if (clicked) {
        auto mouse_pos = last_mouse_pos();
        // Вычисляем новую позицию бегунка напрямую из абсолютной координаты курсора
        float new_pos = mouse_pos.x - drag_offset;
        current_ = std::clamp(new_pos, start_, end_);

        prc = (avalib_w > 0.0f) ? (current_ - start_) / avalib_w : 0.0f;
        res = prc;
        calc_rect2();
    }

    // ----- DRAW ALL UPDATED
    canvas_color_round_wdg(rect, get_color(ClInputBg));
    pos.x += fl_round((total_width - text_w) / 2);
    pos.y += mtrs_widget_fr_pad().y;
    canvas_text_draw_last(pos);
    canvas_color_round_wdg(rect2, get_color(ClSliderBg));

    return res;  // return new percent
}
}  // namespace flgui