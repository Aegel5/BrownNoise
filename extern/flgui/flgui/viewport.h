#pragma once

#include <functional>
#include <memory>
#include <string_view>

#include "base_def.h"

#include "fonts.h"
#include "math_structs.h"
#include "metrics.h"

namespace flgui {

enum class MouseCursorType { standart, Edit, ResizeH, ResizeV };

class BaseWnd;

struct _BaseWndDeleter {  // do not use lambda because of gcc bug internal linkage
    template <typename T>
    void operator()(T* w) const {
        w->on_close();
        delete w;
    }
};

using BaseWndPtr = std::unique_ptr<BaseWnd, _BaseWndDeleter>;

using TextureHandle = void*;

class ViewportBase {
    std::vector<BaseWndPtr> m_win_list;

    bool is_requst_text_this_frame = false;
    bool is_text_capture_active = false;

    //bool scis_act = false;

    // ----------- SCISSOR API (moved to backend responsobilyty)
//    public:
//     void scis_set(RectF rect) {
//         scis_act = true;
//         // currently the scissor is always integer for simpifyity.
//         // maybe some time we add some option to it
//         rect.shrink_to_integer();
//         bk_set_scissor(rect);
//     }
//     bool scis_is_active() const { return scis_act; }
//     void scis_clear() {
//         if (scis_act) {
//             bk_clear_scissor();
//             scis_act = false;
//         }
//     }

    // -------- INTERNAL API
   public:
    Metrics _impl_scaled_metrics;  // текущие метрики для view port
    float get_scale() { return _impl_scaled_metrics.scale; }
    void setup_scale(float scale);
    void _impl_start_frame();
    void _impl_end_frame();
    void _impl_request_text_input();
    std::vector<BaseWndPtr>& win_list() { return m_win_list; }
    bool is_wnd_z_order_last(const BaseWnd* w) { return m_win_list.back().get() == w; }
    // void move_wnd_to_z_order_end(const BaseWnd* w);
    // void move_wnd_to_z_order_begin(const BaseWnd* w);

    // ------ BACKEND API
   public:
    virtual ~ViewportBase();

    // ------- draw function
    void bk_fill_color(const RectF& rect, Color color, float round_corner) {
        if (!is_frame_draw_enabled())
            return;
        // FLYTT_GUI_ASSERT_NO_FRACTION(rect);
        _bk_fill_color(rect, color, round_corner);
    }
    void bk_draw_border(const RectF& rect, Color color, float border_width, float round_corner) {
        if (!is_frame_draw_enabled())
            return;
        // FLYTT_GUI_ASSERT_NO_FRACTION(rect);
        // FLYTT_GUI_ASSERT_NO_FRACTION(border_width);
        _bk_draw_border(rect, color, border_width, round_corner);
    }
    // VecF bk_text_draw_and_measure(VecF pos, std::string_view text, Color color) {
    //     if (!is_frame_draw_mode())
    //         color.set_invisible();
    //     return _bk_text_draw_and_measure(pos, text, color);
    // }
    void bk_text_draw(VecF pos, std::string_view text, Color color) {
        if (!is_frame_draw_enabled())
            return;
        // FLYTT_GUI_ASSERT_NO_FRACTION(pos);
        _bk_text_draw_and_measure(pos, text, color, false);
    }
    void bk_text_draw_last(VecF pos, Color color) {
        if (!is_frame_draw_enabled())
            return;
        // FLYTT_GUI_ASSERT_NO_FRACTION(pos);
        _bk_text_draw_and_measure(pos, {}, color, true);
    }
    virtual VecF bk_text_measure(std::string_view text) {
        auto res = _bk_text_draw_and_measure({}, text, {}, false);
        // FLYTT_GUI_ASSERT_NO_FRACTION(res);
        return res;
    }
    void bk_draw_texture(TextureHandle texture, VecF pos) {
        if (!is_frame_draw_enabled())
            return;
        // FLYTT_GUI_ASSERT_NO_FRACTION(pos);
        _bk_draw_texture(texture, pos);
    }

    void bk_set_scissor(const BoxF& rect) {
        if (!is_frame_draw_enabled())
            return;
        // FLYTT_GUI_ASSERT_NO_FRACTION(rect);
        _bk_set_scissor(rect);
    }
    void bk_clear_scissor() {
        if (!is_frame_draw_enabled())
            return;
        _bk_clear_scissor();
    }
    void bk_clear_canvas(Color color) {
        if (!is_frame_draw_enabled())
            return;
        _bk_clear_canvas(color);
    }
    virtual float bk_text_measure_h() { return {}; }
    // to override
   private:
    virtual void _bk_draw_border(const RectF& rect, Color color, float border_width, float round_corner) {}
    virtual VecF _bk_text_draw_and_measure(VecF pos, std::string_view text, Color color, bool use_last_text_cache) { return {}; }
    virtual void _bk_draw_texture(TextureHandle texture, VecF pos) {}
    virtual void _bk_fill_color(const RectF& rect, Color color, float round_corner) {}
    virtual void _bk_clear_scissor() {}    
    virtual void _bk_set_scissor(const BoxF& rect) {}
    virtual void _bk_clear_canvas(Color color) {}

   public:
    // --------- others function

    virtual int bk_text_nearest_byte_offset_to_x(std::string_view text, float x_pos) { return {}; }
    virtual void bk_text_input_start() {}
    virtual void bk_text_input_stop() {}
    virtual void bk_set_mouse_cursor(MouseCursorType type) {}  // todo - move to backend
    virtual VecI bk_get_viewport_size() { return {}; }
    virtual void bk_set_title(std::string_view text) {}
    virtual void bk_set_vp_pos(VecI pos) {};
    virtual void bk_start_frame() {}
    virtual void bk_end_frame() {}
    virtual bool bk_initialize_window(std::string_view title, int w, int h) {return {};}
    // virtual float bk_get_scale_from_os() {return 1.0f;}
 
   public:
    RectF bk_get_area() {
        auto sz = bk_get_viewport_size();
        return {0, 0, (float)sz.x, (float)sz.y};
    }
    template <class T>
    T* cast() {
        return static_cast<T*>(this);
    }
    virtual void center_vp_on_main_monitor();
};

using ViewportBasePtr = std::unique_ptr<ViewportBase>;

class BackendBase {
   public:
    virtual void bk_set_mouse_cursor(MouseCursorType type) {}
    virtual TextureHandle bk_load_texture_from_prgb32(const void* data, int w, int h) { return {}; }
    virtual void bk_release_texture(TextureHandle) {}
    virtual FontBasePtr bk_font_create() { return {}; }
    virtual FontFaceShared bk_font_face_create(const FontSource& src) { return {}; }
    virtual ViewportBasePtr bk_create_viewport() { return {}; }
    virtual std::string bk_clipboard_get() { return {}; }
    virtual void bk_clipboard_set(std::string_view) {}
    virtual ~BackendBase() = default;
    virtual VecI bk_get_main_monitor_working_size() { return {}; }
    virtual void bk_add_timer(int pedirod_ms, std::move_only_function<void()> f) {}
    //virtual void bk_enable_dpi_awareness() {}
    virtual bool bk_init() {return true;}
    // ---------
    void setup_as_current();

    template <class T>
    T* cast() {
        return static_cast<T*>(this);
    }
};

}  // namespace flgui