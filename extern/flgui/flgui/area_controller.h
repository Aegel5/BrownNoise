#pragma once

#include <vector>
#include "math_structs.h"

#include "../extern/lib-utils/containers/fast_vector.h"

namespace flgui {

// All coordinates ALWAYS in VIEWPORT coord system.

enum class ScissorArea { parent, exact, intersect_with_parent };

namespace detail {

struct Area {
    enum class LineMode : uint8_t { NewLine, SameLineLR, SameLineRL };

    RectF area;

   private:
    LineMode mode = LineMode::NewLine;
    float row_y = 0.0f;
    float row_height = 0.0f;
    float used_left = 0.0f;
    float used_right = 0.0f;

   public:
    void init(const RectF& rect) {
        area = rect;
        mode = LineMode::NewLine;
        row_y = area.y;
        row_height = 0.0f;
        used_left = 0.0f;
        used_right = 0.0f;
    }

    void same_line() { mode = LineMode::SameLineLR; }
    void same_line_rl() { mode = LineMode::SameLineRL; }

    RectF consume_space(VecF size) {
        RectF res;
        res.set_size(size);

        if (mode == LineMode::NewLine) {
            row_y += row_height;
            row_height = size.y;
            used_left = size.x;
            used_right = 0.0f;

            res.x = area.x;
            res.y = row_y;
            return res;
        }

        res.y = row_y;
        row_height = std::max(row_height, size.y);

        if (mode == LineMode::SameLineLR) {
            res.x = area.x + used_left;
            used_left += size.x;
        } else {
            res.x = area.x_end() - used_right - size.x;
            used_right += size.x;
        }

        mode = LineMode::NewLine;
        return res;
    }

    float get_avail_width() const {
        if (mode == LineMode::NewLine) {
            return area.w;
        }
        return std::max(0.0f, area.w - used_left - used_right);
    }

    RectF get_avail() const {
        RectF res;
        if (mode == LineMode::NewLine) {
            res.set_pos_x(area.x);
            res.set_pos_y(row_y + row_height);
            res.set_width(area.w);
        } else {
            res.set_pos_x(area.x + used_left);
            res.set_pos_y(row_y);
            res.set_width(std::max(0.0f, area.w - used_left - used_right));
        }
        res.set_y_end_checked(area.y_end());
        return res;
    }

    VecF cursor_pos() const {
        if (mode == LineMode::NewLine) {
            return {area.x, row_y + row_height};
        }
        if (mode == LineMode::SameLineLR) {
            return {area.x + used_left, row_y};
        }
        return {area.x_end() - used_right, row_y};
    }

    float cursor_pos_y() const { return (mode == LineMode::NewLine) ? (row_y + row_height) : row_y; }

    float get_y_end() const {
        return area.y_end();
    }

    void set_cursor_x(float x) {
        used_left = std::max(0.0f, x - area.x);
        mode = LineMode::SameLineLR;
    }

    void set_cursor_y(float y) {
        row_y = y;
        row_height = 0.0f;
    }

    void set_cursor_pos(VecF pos) {
        row_y = pos.y;
        row_height = 0.0f;
        used_left = std::max(0.0f, pos.x - area.x);
        used_right = 0.0f;
        mode = LineMode::SameLineLR;
    }

    void move_cursor_y(float delta_y) { row_y += delta_y; }
};

class AreaController {
   public:
    struct AreaItem : Area {
        BoxF scissor;
    };

   private:
   libut_conts::FastVectorRealloc<AreaItem> areas;

   public:
    AreaItem& prev() { return areas[areas.size() - 2]; }
    AreaItem& last() { return areas.back(); }
    void init_last(const RectF& rect, const RectF& scissRect, ScissorArea sciss);
    void push(const RectF& rect, ScissorArea sciss) {
        areas.emplace_back();
        init_last(rect, rect, sciss);
    }
    void push(const RectF& rect, const RectF& scis_rect, ScissorArea sciss) {
        areas.emplace_back();
        init_last(rect, scis_rect, sciss);
    }
    void pop();
    void pop_push(const RectF& rect, ScissorArea sciss) { init_last(rect, rect, sciss); }
    void clear();
};
}  // namespace detail

}  // namespace flgui