#pragma once
#include <string>
#include "_fl_base.h"
#include "math_structs.h"

namespace flgui {

std::optional<float> _draw_sld(float&,bool& clicked, std::string_view text, float prc);

template <class T, T min = (T)0, T max = (T)1>
struct NumSliderStatic {
    bool clicked = false;
    float draw_offset{};

   public:
    T get_min() const { return min; }
    T get_max() const { return max; }
    T get_dist() const { return max - min; }

    bool draw(T& val) {
        val = std::clamp(val, get_min(), get_max());
        auto prc = val / get_dist();
        libut_ns::static_string_buf_32 buf ("{}", val);
        auto new_prc = _draw_sld(draw_offset, clicked, buf, prc);
        if (new_prc) {
            val = get_min() + get_dist() * *new_prc;
            return true;
        }
        return false;
    }
};

class Tabs {
    VecF buttonsPos{};
    int cur_index = -1;
    int active_index = 0;
    int next_frame_active = -1;

   public:
    bool begin() {
        // reserve space for buttons
        auto h = mtrs_widget_fr_h();  // + scale_round(1.0f); // 1 - px for line
        buttonsPos = area_get_cursor_pos();
        area_set_cursor_y(buttonsPos.y + h);
        cur_index = -1;
        if(next_frame_active>=0){
            active_index = next_frame_active;
            next_frame_active = -1;
        }
        // draw line
        return true;
    }
    bool item(std::string_view title) {
        cur_index++;

        auto prev = area_get_cursor_pos();
        // write button
        {
            area_set_cursor_pos(buttonsPos);
            if (button(title)) {
                if(cur_index <= active_index){
                    active_index = cur_index; // can do instantly!
                }else{
                    next_frame_active = cur_index; // schedule activation
                    request_frame_delay_ms(); // or even can full redraw!
                }
            }
            flgui::same_line();
            buttonsPos = area_get_cursor_pos();
        }
        area_set_cursor_pos(prev);

        return active_index == cur_index;
    }
};

struct IWidgetFocusable {
    virtual ~IWidgetFocusable() = default;
    virtual void focus() = 0;
    virtual bool is_focused() const = 0;
    virtual bool can_focus() const { return true; }
};

class WidgetFocusable : public IWidgetFocusable {
    uint64_t focus_id{};

   public:
    bool is_focused() const override;
    void focus() override;
    void unfocus() { focus_id = 0; }
    void set_focus(bool val = true) {
        // todo: focus request for be independent for current window?
        if (val)
            focus();
        else
            unfocus();
    }

};

class TabFocusOrder {
    std::vector<IWidgetFocusable*> elements;

    void move_focus(int step) {
        const size_t n = elements.size();
        if (n == 0) {
            return;
        }

        // Ищем индекс текущего элемента в фокусе
        size_t current = n;
        for (size_t i = 0; i < n; ++i) {
            if (elements[i]->is_focused()) {
                current = i;
                break;
            }
        }

        // Определяем стартовую точку для перебора
        size_t idx = (current == n) ? (step > 0 ? 0 : n - 1) : (current + n + step) % n;

        // Ищем первый доступный элемент, делая максимум n шагов
        for (size_t attempt = 0; attempt < n; ++attempt) {
            if (elements[idx]->can_focus()) {
                elements[idx]->focus();
                return;
            }
            idx = (idx + n + step) % n;
        }
    }

   public:
    void add(IWidgetFocusable* wdg) {
        if (wdg && std::find(elements.begin(), elements.end(), wdg) == elements.end()) {
            elements.push_back(wdg);
        }
    }

    void remove(IWidgetFocusable* wdg) { elements.erase(std::remove(elements.begin(), elements.end(), wdg), elements.end()); }

    void process_hotkeys() {
        if (elements.empty()) {
            return;
        }

        if (try_consume_hk(Key::TAB | Key::SHIFT)) {
            move_focus(-1);
        } else if (try_consume_hk(Key::TAB)) {
            move_focus(1);
        }
    }
};

}  // namespace flgui