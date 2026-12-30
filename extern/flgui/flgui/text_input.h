#pragma once
#include <string>
#include <variant>
#include "_fl_base.h"
#include "math_structs.h"
#include "scroll_area_list.h"
#include "widgets.h"
#include <climits>

namespace flgui {

class TextInput : public WidgetFocusable {
    int drag_anchor = 0;
    bool is_dragging = false;    
    int cursor_pos = 0;  // in UTF-8 bytes
    int sel_start = 0;   // in UTF-8 bytes
    int sel_end = 0;     // in UTF-8 bytes
    std::string buf;

    void reset_drag(){
        drag_anchor = 0;
        is_dragging = false;
    }

    void reset_selection() {
        sel_start = 0;
        sel_end = 0;
    }

   public:
    TextInput() = default;

    std::string_view get_view() const { return buf; }

    void set_string(std::string_view s) {
        buf = s;
        reset_selection();
        cursor_pos = static_cast<int>(buf.size());
        reset_drag();
    }

    void clear() {
        buf.clear();
        cursor_pos = 0;
        reset_selection();
        reset_drag();
    }

    bool draw() { return draw(buf); }
    bool draw(std::string& buffer);

    void select_all(std::string_view target) {
        sel_start = 0;
        sel_end = 1'000'000'000;
        cursor_pos = sel_end;
        reset_drag();
    }

    bool has_selected() const { return sel_start != sel_end; }

    void set_cursor_to_end() {
        cursor_pos = 1'000'000'000;
    }

    void process_mouse(const RectF& rect, std::string_view ext_buf);
};


class TextInputMultiLine : public WidgetFocusable {
    Color comment_color {};
    Color string_color{};
    libut_ns::static_string_buf<2> comment_symb {};
    bool single_quot_as_string = true;
    int cursorPos = 0;
    bool stretch_height = false;  // todo - some smart system for width/height ?
    struct LazyLine {
        std::variant<std::string_view, std::string> _data;

        std::string_view get() const {
            return std::visit([](const auto& str) -> std::string_view { return str; }, _data);
        }

        static LazyLine create(std::string_view s, bool lazy = false) {
            LazyLine res;
            if (lazy) {
                res._data = s;
            } else {
                res._data = std::string(s);
            }
            return res;
        }
    };
    std::vector<LazyLine> lines;
    ScrollAreaList scroller;

    void draw_line(VecF pos, std::string_view sv, float x_area_end);

   public:
    void set_stretch_h(bool on = true) { stretch_height = on; }
    // void set_focus(bool active = true) { focus_handler.set_focus(active); }
    void reset_string(std::string_view s, bool is_lazy = false);  // if lazy - s must LIVE with buffer!
    bool draw();
    void set_comment_line_symb(std::string_view s){
        comment_symb = s;
    }
    void set_comment_color(Color c){
        comment_color = c;
    }
    void set_string_color(Color c){
        string_color = c;
    }
    void set_allow_single_quotes(bool val = true){
        single_quot_as_string = val;
    }
};
}  // namespace flgui