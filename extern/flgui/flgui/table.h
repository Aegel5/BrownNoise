
#pragma once

#include <vector>

namespace flgui {
class Table {
    struct ColumnInfo {
        float w = -1;
        float actual_w{};
        float startx = 0;
        bool is_visible = true;
    };
    RectF rect;
    std::vector<ColumnInfo> columns;  // relative
    float next_draw_y = 0;
    float cur_draw_y = 0;
    bool dirty_columns = true;
    float cur_row_h = -1;
    ColumnInfo& ensure_col(int indx) {
        if (columns.size() <= indx) {
            columns.resize(indx + 1);
        }
        return columns[indx];
    }

   public:
    // struct ColumnSetInfo{
    //     float width = 0;
    //     bool is_visible = true;
    // };
    // void set_column_info(int indx, const ColumnSetInfo& info) {
    //     ensure_col(indx);
    //     columns[indx].w = info.width;
    //     columns[indx].is_visible = info.is_visible;
    //     dirty_columns = true;
    // }
    void set_column_width(int indx, float width) {
        ensure_col(indx).w = width;
        dirty_columns = true;
    }
    void set_column_visible(int indx, float vis = true) {
        ensure_col(indx).is_visible = vis;
        dirty_columns = true;
    }
    bool get_column_visible(int indx) { return columns[indx].is_visible; }
    void begin(RectF rect = area_avail()) {
        if (dirty_columns) {
            float fixed_width = 0.0f;
            int stretch_count = 0;

            // 1. Считаем ширину фиксированных колонок и количество растягиваемых
            for (const auto& col : columns) {
                if (!col.is_visible)
                    continue;
                if (col.w == -1.0f) {  // или col.w < 0
                    stretch_count++;
                } else {
                    fixed_width += col.w;
                }
            }

            // 2. Вычисляем ширину для каждой растягиваемой колонки (не меньше 0)
            float remaining_width = std::max(0.0f, rect.w - fixed_width);
            float stretch_width = (stretch_count > 0) ? (remaining_width / stretch_count) : 0.0f;

            // 3. Расставляем координаты startx
            float current_x = 0.0f;
            for (auto& col : columns) {
                if (!col.is_visible)
                    continue;
                col.startx = current_x;
                col.actual_w = (col.w == -1.0f) ? stretch_width : col.w;
                current_x += col.actual_w;
            }

            dirty_columns = false;
        }

        this->rect = rect;
        area_push(rect);
        next_draw_y = cur_draw_y = rect.y;
    }
    // void commit_row() {
    //     max2(next_draw_y, area_get_cursor_pos_y());
    //     cur_draw_y = next_draw_y;
    // }
    void start_new_row(float height = -1) {
#ifndef NDEBUG
        if (cur_row_h > 0.0f) {
            auto row_h_by_drawing = area_get_cursor_pos_y() - cur_draw_y;
            if (row_h_by_drawing - cur_row_h > 0.001f) {
                assert(false && "was written more than requested");
            }
        }
#endif
        max2(next_draw_y, area_get_cursor_pos_y());
        cur_draw_y = next_draw_y;
        cur_row_h = height;
        area_pop_push(rect);  // restore clipping after cell drawing (for now just all)
        area_set_cursor_y(cur_draw_y);
    }
    RectF get_row_rect() {
        auto rc = rect;
        rc.set_pos_y_raw(cur_draw_y);
        if (cur_row_h != -1)
            rc.set_height(cur_row_h);
        return rc;
    }
    void row_color_bg(Color c, float round_corners = 0) { flgui::canvas_color(get_row_rect(), c, round_corners); }
    bool start_column(int indx) {       // return visibility
        if (!columns[indx].is_visible)  // todo - check inside scissors
            return false;
        max2(next_draw_y, area_get_cursor_pos_y());
        auto rc = rect;
        rc.set_pos_y_raw(cur_draw_y);
        rc.move_x_delt(columns[indx].startx);
        rc.set_width(columns[indx].actual_w);
        if (cur_row_h != -1)
            rc.set_height(cur_row_h);
        area_pop_push(rc, ScissorArea::intersect_with_parent);

        return true;
    }
    void end() { area_pop(); }
};
}  // namespace flgui