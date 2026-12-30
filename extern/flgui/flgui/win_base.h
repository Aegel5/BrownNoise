// ---------------------
// Windows subsystem
// -------------------------------
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "_fl_base.h"
#include "layout_utils.h"

#pragma once

namespace flgui {

class BaseWnd {
    // friends
    template <class T>
    friend T* _impl_wnd_append();
    friend void draw_all();

    uint32_t id = 0;
    ViewportBase* viewport{};
    std::string title = "MyWindow";
    bool closed = false;
    bool is_full_screen = false;
    bool capt_enabled = true;
    bool move_started = false;
    bool m_close_on_focus_lost = false;
    bool m_close_on_esc = false;
    uint8_t visible_mode = 0;
    bool m_user_inited{};
    RectF full_rect;  // only if not fullscreen
    uint64_t widget_focus_last_id = 1;
    VecF drag_offset{};

   public:  // internal fields
    BoxF _impl_rect_max_overlaped{};
    // bool _is_full_overlapped;

   private:
    void on_create_(ViewportBase* vp) {
        viewport = vp;
        // on_create();
    }
    void draw_() {
        // --------- setup global context
        auto ctx = get_ctx();
        ctx->_cur_wnd = this;  // set self as current
        ctx->_area_ctrl.clear();

        // --------- user init we do after global contex setuped (or we must restore previous context)
        if (!m_user_inited) {
            m_user_inited = true;
            on_create();
        }

        if (!is_visible() || is_full_overlapped()) {
            if (visible_mode == InvisibleSkipDraw)
                return;  // full skip drawing, but check here for performance because invisible is rare.
            ScopedFrameNeedDraw _guard(false);
            draw_2();
            return;
        }

        // normal draw
        draw_2();
    }

    void process_move(const RectF& drag_rect) {
        if (is_full_screen || !is_focused()) {
            move_started = false;
            return;
        }

        if (auto click_pos = try_consume_mouse_click(drag_rect, MouseKey::Left)) {
            move_started = true;
            drag_offset = click_pos->pos - full_rect.get_pos();
        } else if (!is_mouse_pressed(MouseKey::Left)) {
            move_started = false;
        }

        if (move_started) {
            VecF new_pos = last_mouse_pos() - drag_offset;
            // As we use pixel snapping in flcanvas - we must always round window origin
            // But if we ever have pure float rasterizer (like blend2d) we must have option to it.
            fl_round_ref(new_pos);
            full_rect.set_pos(new_pos);
        }
    }

    void draw_2();
    RectF _draw_caption() {  // true - close
        RectF rect{};
        if (!capt_enabled)
            return rect;

        auto w = area_avail().w;
        rect = area_consume_space({w, mtrs_widget_h()});
        canvas_color(rect, get_color(ClWndCaption), 0);

        auto pos = rect.get_pos();
        pos += mtrs_widget_pad();
        canvas_text_draw(pos, title);

        auto close_size = canvas_text_measure("X");
        pos.x = rect.x + rect.w - close_size.x - mtrs_widget_pad().x - 2;
        RectF rect_close{pos, close_size};
        canvas_text_draw_last(pos);
        if (try_consume_mouse_click(rect_close, MouseKey::Left)) {
            closed = true;
        }
        return rect;
    }

   public:
    virtual void on_close() {}
    virtual void on_destroy() {};

   protected:
    virtual void on_create() {}
    virtual void draw() {};

    // ------- PROXY CURSOR?
    void same_line() { return flgui::same_line(); }

    // -------- caption control

   public:
    void set_caption(bool enabled) { capt_enabled = enabled; }
    void set_title(std::string_view s) { title = s; }
    std::string_view get_title() { return title; }

    RectF get_wnd_rect() const {
        if (is_full_screen) {
            auto size = get_viewport()->bk_get_viewport_size();
            return RectF(VecF{}, size.to_vecf());
        }
        return full_rect;
    }
    bool is_full_overlapped() { return is_full_overlapped(this->get_wnd_rect()); }
    bool is_full_overlapped(const RectF& rec) { return _impl_rect_max_overlaped.is_contains(rec); }
    void set_area(RectF rect) { full_rect = rect; }
    void set_centered_size_ratio(VecF new_size_prc, bool round = true) {
        set_area(flgui::layout_center_prc(get_viewport()->bk_get_area(), new_size_prc));
    }
    VecF get_size() const { return full_rect.get_size(); }
    void set_fullscreen(bool v) { is_full_screen = v; }
    virtual ~BaseWnd() = default;

    bool is_focused() const {
        return viewport->is_wnd_z_order_last(this);
        // return focus_id == get_ctx()->_last_focus_id;
    }
    void focus_request() {
        // todo - frame request if not setuped yet?
        get_ctx()->_focus_request = this;
        // focus_id = ++get_ctx()->_last_focus_id;
        // viewport->move_wnd_to_z_order_end(this);
    }
    // void unfocus_move_to_z_bottom() {
    //     // unlike focus, as we enumerate our windows always from bottom to top, we can safe move to bottom on the fly,
    //     // because cylce never read already enumerated
    //     auto move_to_start = [](auto& vec, const auto& value) {
    //         auto it = std::find(vec.begin(), vec.end(), value);
    //         if (it != vec.end()) {
    //             std::rotate(vec.begin(), it, it + 1);
    //         }
    //     };
    //     auto& list = viewport->win_list();
    //     move_to_start(list, this);
    // }
    // void unfocus(){
    //     focus_id = 0;
    //     //viewport->move_wnd_to_z_order_begin(this);
    // }
    void close_on_focus_lost(bool enabled = true) { m_close_on_focus_lost = enabled; }
    void close_on_esc(bool enabled = true) { m_close_on_esc = enabled; }

    ViewportBase* get_viewport() const { return viewport; }

    void set_border_width(float width) {
        // metrics.set_wnd_border(width);
    }
    void set_border_corner_round(float val) {
        // metrics.set_wnd_border_round(val);
    }

    uint32_t get_id() const { return id; }
    void _set_id(uint32_t id_) { id = id_; }

    void set_fullscreen_no_decor() {
        set_fullscreen(true);
        set_border_width(0);
        set_border_corner_round(0);
        set_caption(false);
    }

    void close(bool val = true) { closed = val; }
    bool is_close_request() { return closed; }

    bool is_visible() { return !visible_mode; }
    enum VisibleMode : uint8_t { VisbleNormal = 0, InvisibleWithDraw, InvisibleSkipDraw };
    void set_visible(VisibleMode mode = VisbleNormal) {
        if (visible_mode == mode)
            return;
        visible_mode = mode;
        if (mode) {
            // try clear our focus
            if (is_focused()) {
                auto& lst = get_viewport()->win_list();
                if (lst.size() >= 2) {
                    lst[lst.size() - 2]->focus_request();  // do previous focused
                }
            }
        } else {
            focus_request();
        }
    }
    uint64_t wdg_acquire_focus() { return ++widget_focus_last_id; }
    bool wdg_is_focused(uint64_t id) const { return id == widget_focus_last_id; }
};

}  // namespace flgui