// ------------------
// Main file to include
// -----------------------

#pragma once
#include <cstdint>
#include <string_view>

#include "context.h"
#include "events.h"
#include "layout_utils.h"

#include "canvas.h"

#include "../extern/lib-utils/strings_collection/static_string_buf.h"

// #include "lib-utils_include.h"
// #include INCLUDE_LIB_UTILS(strings_collection/static_string_buf.h)

namespace flgui {

// ------- PROXY CURSOR CTRL

inline RectF area_consume_space(VecF size) {  // always success! event if after area bounds
    return get_ctx()->_area_ctrl.last().consume_space(size);
}
inline RectF area_avail() {
    return get_ctx()->_area_ctrl.last().get_avail();
}
inline float area_avail_width() {
    return get_ctx()->_area_ctrl.last().get_avail_width();
}
inline VecF area_get_cursor_pos() {
    return get_ctx()->_area_ctrl.last().cursor_pos();
}
inline void area_set_cursor_pos(VecF pos) {
    get_ctx()->_area_ctrl.last().set_cursor_pos(pos);
}
inline void area_set_cursor_y(float y){
    get_ctx()->_area_ctrl.last().set_cursor_y(y);
}
inline void area_set_cursor_x(float x){
    get_ctx()->_area_ctrl.last().set_cursor_x(x);
}
inline void area_move_cursor_y(float y_delt){
    get_ctx()->_area_ctrl.last().move_cursor_y(y_delt);
}
inline void area_push(const RectF& rect, ScissorArea scissor = ScissorArea::parent) {
    return get_ctx()->_area_ctrl.push(rect, scissor);
}
inline void area_push(const RectF& rect, const RectF& sciss_rect, ScissorArea scissor = ScissorArea::parent) {
    return get_ctx()->_area_ctrl.push(rect, sciss_rect, scissor);
}
inline void area_pop() {
    return get_ctx()->_area_ctrl.pop();
}
inline float area_get_cursor_pos_x() {
    return area_get_cursor_pos().x;
}
inline float area_get_cursor_pos_y() {
    return get_ctx()->_area_ctrl.last().cursor_pos_y();
}
inline float area_get_y_end() {
    return get_ctx()->_area_ctrl.last().get_y_end();
}
inline void area_pop_push(const RectF& rect, ScissorArea scissor = ScissorArea::parent) {
    return get_ctx()->_area_ctrl.pop_push(rect, scissor);
}

inline void same_line() {
    return get_ctx()->_area_ctrl.last().same_line();
}
inline void same_line_rl() {
    return get_ctx()->_area_ctrl.last().same_line_rl();
}

inline void align_text_as_framed(){
    auto delt = mtrs_widget_fr_pad().y;
    area_move_cursor_y(delt);
}

// ------------------
// Request to redraw ui.
inline void request_frame_delay_ms(TimeMs ms = 0) {
    auto* g = get_ctx();
    min2(g->_need_frame_time_point_ticks, g->_last_time_ticks + ms * _ticks_per_ms);
}

inline std::optional<MouseConsumeResult> try_consume_mouse_click(const RectF& rect, MouseKey key, bool allow_single = true, bool allow_double = true) {
    auto* ctx = get_ctx();
    if (!ctx->is_cur_wnd_focused())  // forbidden for not focused.
        return {};
    return ctx->_mouse_state.try_consume(rect, key, allow_single, allow_double);
}

inline std::optional<MouseConsumeResult> check_mouse_click(const RectF& rect, MouseKey key) {
    auto* ctx = get_ctx();
    if (!ctx->is_cur_wnd_focused())  // forbidden for not focused.
        return {};
    return ctx->_mouse_state.check_click(rect, key);
}

inline bool is_mouse_pressed(MouseKey key) {
    return get_ctx()->_mouse_state.is_pressed(key);
}

inline std::optional<VecF> last_mouse_move_delt() {
    return get_ctx()->_mouse_state.get_last_move_delt();
}
inline VecF last_mouse_pos() {
    return get_ctx()->_mouse_state.get_last_mouse_pos();
}

inline bool is_mouse_inside(RectF rect) {
    auto* ctx = get_ctx();
    if (!ctx->is_cur_wnd_focused())  // forbidden for not focused.
        return {};
    return ctx->_mouse_state.is_mouse_inside(rect);
}

inline bool try_consume_text(auto callback) {
    if (!get_ctx()->is_cur_wnd_focused())  // forbidden for not focused.
        return false;
    bool has = get_ctx()->_last_text[0] != 0;
    if (has) {
        callback((std::string_view)get_ctx()->_last_text);
        get_ctx()->clear_text_input();
    }
    return has;
}
inline float try_consume_mouse_wheel(const RectF& rect) {
    if (!get_ctx()->is_cur_wnd_focused())  // forbidden for not focused.
        return {};
    return get_ctx()->_mouse_state.try_consume_wheel_y(rect);
}

inline bool try_consume_hk(HotKey hk, bool allow_repeat = false, bool force_focus = false) {
    if (!force_focus && !get_ctx()->is_cur_wnd_focused())  // forbidden for not focused.
        return false;
    return get_ctx()->_hotkey_consume.try_consume_hk(hk, allow_repeat);
}

void draw_frame(TimeTicks now = flgui::now_ticks());

inline void exit_request(){
    get_ctx()->_exit_request = true;
}

// ----------------------------- Widgets

inline void text(std::string_view s) {
    auto sz = canvas_text_measure(s);
    sz += mtrs_widget_pad().mult(2);
    auto r = area_consume_space(sz);
    canvas_text_draw_last(r.get_pos() + mtrs_widget_pad());
}

inline void text_align_as_fr(std::string_view s){
    MtrsScopeAlignAsFr _s;
    text(s);
}


template <size_t SIZE = 64, typename... Args>
void text_format(std::format_string<Args...> fmt, Args&&... args) {
    libut_ns::static_string_buf<SIZE> buf;
    buf.format(fmt, std::forward<Args>(args)...);
    text(buf);
}

template <size_t SIZE = 64, typename... Args>
void text_format_align_as_fr(std::format_string<Args...> fmt, Args&&... args) {
    MtrsScopeAlignAsFr _s;
    text_format(fmt, std::forward<Args>(args)...);    
}

inline void image_with_pad(TextureHandle texture, VecF sz){
    sz += mtrs_widget_pad().mult(2);
    auto r = area_consume_space(sz);
    auto pos = r.get_pos() + mtrs_widget_pad();
    canvas_texture(texture, pos);
}

inline bool button(std::string_view s) {

    auto text_w = canvas_text_measure(s).x;
    auto rect = area_consume_space({mtrs_widget_fr_x(text_w), mtrs_widget_fr_h()});

    rect.shrink(mtrs_widget_pad());
    canvas_color_round_wdg(rect, get_color(ClButtonBg));

    rect.shrink(mtrs_widget_fr_pad());
    canvas_text_draw_last(rect.get_pos());

    if (try_consume_mouse_click(rect, MouseKey::Left)) {
        return true;
    }

    return false;
}

inline void separator(){

}

inline bool check_box(std::string_view s, bool& val) {
    bool res = false;

    const float h = mtrs_widget_fr_h();
    const auto pad = mtrs_widget_pad();

    // Сторона внешнего квадрата (по вертикальной метрике фрейма)
    const float outer_sz = std::max(0.0f, h - pad.y * 2.0f);

    // Резервируем не квадрат: ширина учитывает горизонтальный pad.x, высота — pad.y
    auto r = area_consume_space({outer_sz + pad.x * 2.0f, h});
    r.shrink(pad); // Теперь r гарантированно квадратный: {outer_sz, outer_sz}

    canvas_color_round_wdg(r, get_color(ClInputBg));

    if (try_consume_mouse_click(r, MouseKey::Left)) {
        val = !val;
        res = true;
    }

    if (val) {
        const float inner_sz = std::min(outer_sz, mtrs_text_h() - scale(4)); // todo -> some text metrics
        r.x += (outer_sz - inner_sz) * 0.5f;
        r.y += (outer_sz - inner_sz) * 0.5f;
        r.set_size({inner_sz, inner_sz});
        canvas_color_round_wdg(r, get_color(ClText));
    }

    if (!s.empty()) {
        same_line();
        text_align_as_fr(s);
    }

    return res;
}



}  // namespace flgui