#pragma once
#include <string>
#include <variant>
#include "_fl_base.h"
#include "math_structs.h"
#include "scroll_area_list.h"
#include "widgets.h"

namespace flgui {

class TextInput : public WidgetFocusable {
    int cursorPos = 0;  // in phisic chars
    std::string buf;
    //WidgetFocusable focus_handler;

   public:
    // void set_focus(bool active = true) { focus_handler.set_focus(active); }
    // bool is_focused() const override { return focus_handler.is_focused(); }
    // void focus() override { focus_handler.focus(); }
    std::string_view get_view() const { return buf; }
    void set_string(std::string_view s) { buf = s; }
    void clear() {
        buf.clear();
        cursorPos = 0;
    }
    TextInput() = default;
    bool draw() { return draw(buf); }
    bool draw(std::string& buffer);
};

class TextInputMultiLine : public WidgetFocusable {
    //WidgetFocusable focus_handler;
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

   public:
    void set_stretch_h(bool on = true) { stretch_height = on; }
    //void set_focus(bool active = true) { focus_handler.set_focus(active); }
    void reset_string(std::string_view s, bool is_lazy = false);  // if lazy - s must LIVE with buffer!
    bool draw();
};
}  // namespace flgui