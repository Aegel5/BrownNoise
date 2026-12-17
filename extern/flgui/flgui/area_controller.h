#pragma once

#include <vector>
#include "math_structs.h"

namespace flgui {

// All coordinates ALWAYS in VIEWPORT coord system.

enum class ScissorArea { parent, exact, intersect_with_parent };

namespace detail {

struct Area {
    RectF area;
    RectF scissor;

    uint8_t request_same;

    float y_same;
    float y_next;
    float x_sm_lr;
    float x_sm_rl;

   public:
    RectF acquire_rect(VecF size);
    // RectF consume_space(VecF size);
    // bool request_draw_with_scissor(RectF& rect, bool pixel_snap);
    void init(RectF rect);
    void same_line() { request_same = 1; }
    void same_line_rl() { request_same = 2; }
    float get_avail_width() {
        if (!request_same) {
            return area.w;
        } else {
            if (request_same == 1) {
                return std::max(0.0f, area.w - x_sm_lr);
            } else {
                return std::max(0.0f, area.w - x_sm_rl);
            }
        }
    }
    RectF get_avail();
    VecF cursor_pos() {
        VecF res;
        if (!request_same) {
            res.x = area.x;
            res.y = y_next;
        } else {
            res.y = y_same;
            if (request_same == 1) {
                res.x = area.x + x_sm_lr;
            } else {
                res.x = area.x;  // pos x can't be determinate!
            }
        }
        return res;
    }
    // void set_cursor_y() {}
    float cursor_pos_y() const { return y_next; }
    void set_cursor_y(float y) {  // setup as LR (todo check RL?)
        y_same = y_next = y;
        x_sm_lr = x_sm_rl = 0;
        request_same = 1;
    }
    void set_cursor_pos(VecF pos) {  // setup as LR (todo check RL?)
        y_same = y_next = pos.y;
        x_sm_lr = pos.x - area.x;
        x_sm_rl = 0;
        request_same = 1;
    }
    void move_cursor_y(float y_delt) {
        y_next += y_delt;
        y_same += y_delt;
    }
};

class AreaController {
    std::vector<Area> areas;

   public:
    Area& prev() { return areas[areas.size() - 2]; }
    Area& last() { return areas.back(); }
    void init_last(RectF rect, RectF scissRect, ScissorArea sciss);
    void push(RectF rect, ScissorArea sciss) {
        areas.emplace_back();
        init_last(rect, rect, sciss);
    }
    void push(RectF rect, RectF scis_rect, ScissorArea sciss) {
        areas.emplace_back();
        init_last(rect, scis_rect, sciss);
    }
    void pop();
    void pop_push(RectF rect, ScissorArea sciss) { init_last(rect, rect, sciss); }
    void clear();
};
}  // namespace detail

}  // namespace flgui