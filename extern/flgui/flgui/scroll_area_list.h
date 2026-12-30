#pragma once
#include "_fl_base.h"
#include "scroll_area.h"

namespace flgui {

class ScrollAreaList : public flgui::ScrollArea {
    int selected = 0;
    int size = 0;
    int elements_in_page = 0;
    float row_height = 0;
    bool scroll_to_selected_request = false;

    void scroll_to_selected() {
        auto region_height = get_client_area().h;

        float item_top = selected * row_height;
        float item_bottom = item_top + row_height;
        float current_scroll = get_scroll_h();
        if (item_top < current_scroll) {
            set_scroll_h(item_top);
            return;
        } else if (item_bottom > current_scroll + region_height) {
            auto newy = item_bottom - region_height;
            set_scroll_h(newy);
            return;
        }
    }

   public:
    int get_selected() { return selected; }
    int get_size(){
        return size;
    }
    void reset_size(int size_) {

        if(size == size_) return;
        size = size_;

        if (row_height > 0)
            set_virtual_h(row_height * size);   // recalc virtual from last known row_heigt

        if (selected >= size) {
            set_selected(size - 1);
        }

    }
    void set_selected(int sel) {
        if (sel == selected)
            return;
        if (size == 0)
            selected = 0;
        else
            selected = std::clamp(sel, 0, size - 1);
        scroll_to_selected(); // do scrolling by current known info for possible function call before begin() like mouse_consume to be correct (rare case)
        scroll_to_selected_request = true; // also request to scroll when we have full actual info before drawing
    }
    // enum Process_hotkeys_flags{
    //     hk_home_end = 0b1,
    //     hk_up_down = 0b10,
    //     hk_pgup_pgdonw = 0b100,
    //     hk_jk = 0b1000,
    //     hk_default = 0b111,
    // };
    void process_hotkeys_selected(bool home_end = true, bool up_down = true, bool pg_up_down = true) {
        if (pg_up_down) {
            if (try_consume_hk(Key::PAGEUP, true)) {
                set_selected(selected - elements_in_page);
            }

            if (try_consume_hk(Key::PAGEDOWN, true)) {
                set_selected(selected + elements_in_page);
            }
        }

        if (home_end) {
            if (try_consume_hk(Key::HOME)) {
                set_selected(0);
            }
            if (try_consume_hk(Key::END)) {
                set_selected(size - 1);
            }
        }

        if (up_down) {
            if (try_consume_hk(Key::DOWN, true)) {
                set_selected(selected + 1);
            }
            if (try_consume_hk(Key::UP, true)) {
                set_selected(selected - 1);
            }
        }
    }
    struct ResultMouseConsume {
        int row;
        int is_double;
    };
    ResultMouseConsume try_consume_mouse_click(MouseKey key) {
        const auto& client_area = get_client_area();
        if (auto res = flgui::try_consume_mouse_click(client_area, key)) {
            float y = res->pos.y - client_area.y;
            y += get_scroll_h();
            int row = y / row_height;
            return ResultMouseConsume{row, res->cnt_click > 1};
        }
        return {-1, -1};
    }
    std::pair<int, int> begin(float row_height, RectF area = area_avail(), bool setup_cursor_to_first_visible = true) {
        this->client_area = area;
        this->row_height = row_height;
        this->elements_in_page = (int)std::ceil(client_area.h / row_height);
        set_virtual_h(row_height * size);

        if(scroll_to_selected_request){
            scroll_to_selected_request = false;
            scroll_to_selected();
        }

        try_consume_mouse_wheel();
        push_virtual();  // push after setup height

        auto start = (int)(get_scroll_h() / row_height);
        int end = std::min(start + elements_in_page + 1, size);

        if (setup_cursor_to_first_visible && start > 0) {
            flgui::area_consume_space({1, row_height * start});  // skip non visible rows on already pushed area
        }

        return {start, end};
    }
    void end() {
        // override base end() - we are need pop, because we manually setup virtual in begin
        // also -> move cursor to parent area but never exceed max
        auto cur_y = area_get_cursor_pos_y();
        area_pop();
        area_set_cursor_y(std::min(cur_y, area_get_y_end()));

    }
};

}  // namespace flgui