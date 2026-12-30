#pragma once

#include "context.h"

// Helper draw utils. paint + metrics

namespace flgui {

// ------------- COLOR

inline Color get_color(ClType cltype) {
    return get_ctx()->colors[cltype];
}

// inline uint32_t get_color_32(ClType cltype) {
//     return get_ctx()->colors[cltype].to_argb32();
// }

class ColorPop{
    Color restore;
    ClType cl = _ClEnd;
    bool need_restore = false;
    public:
    ColorPop(ClType cl_){cl = cl_;}
    ColorPop(ClType cl_, Color col){
        cl = cl_;
        setup(col);
    }
    void setup(Color col){
        if(!need_restore){
            restore = get_ctx()->colors[cl];
            need_restore = true;            
        }
        get_ctx()->colors[cl] = col;
    }
    ~ColorPop(){
        if(need_restore){
            get_ctx()->colors[cl] = restore;
        }
    }
};

// ---------------- METRICS ALL SCALED

inline auto mtrs_widget_pad() {
    return get_ctx()->_cur_mtrs->widget_padding;
}
inline auto mtrs_widget_fr_pad() {
    return get_ctx()->_cur_mtrs->widget_frame_padding;
}

inline float mtrs_text_h() {
    return get_ctx()->_cur_vp->bk_text_measure_h();
    //return font_get_current()->bk_get_base_h(get_ctx()->_cur_mtrs->scale);
    //return get_ctx()->_cur_mtrs->text_base_h;
}

inline float mtrs_widget_h() {
    return mtrs_text_h() + mtrs_widget_pad().y * 2;
}  

inline float mtrs_widget_fr_x(float content_x){
    return content_x + mtrs_widget_pad().x * 2 + mtrs_widget_fr_pad().x * 2;
}
inline float mtrs_widget_fr_h() {
    return mtrs_widget_h() + mtrs_widget_fr_pad().y * 2;
} 

inline float mtrs_widget_fr_corner_round(){
    return get_ctx()->_cur_mtrs->widget_frame_corner_round;
}

inline float mtrs_wnd_corner_round(){
    return get_ctx()->_cur_mtrs->wnd_border_round;
}

inline float mtrs_wnd_border(){
    return get_ctx()->_cur_mtrs->wnd_border;
}

inline void mtrs_push_align_as_fr(){
    auto* mtrs = get_ctx()->_cur_mtrs;
    mtrs->widget_padding.y += mtrs->widget_frame_padding.y;
}
inline void mtrs_pop_align_as_fr(){
    auto* mtrs = get_ctx()->_cur_mtrs;
    mtrs->widget_padding.y -= mtrs->widget_frame_padding.y;    
}
struct MtrsScopeAlignAsFr{
    MtrsScopeAlignAsFr(){mtrs_push_align_as_fr();}
    ~MtrsScopeAlignAsFr(){mtrs_pop_align_as_fr();}
};


// inline float mtrs_border_width() {
//     return get_ctx()->_cur_mtrs->border_width;
// }

// inline float mtrs_border_width(float preset_border) {
//     return preset_border == -1 ? mtrs_border_width() : preset_border;
// }

inline float scale_get(){
    return get_ctx()->_cur_mtrs->scale;
}
inline  float scale(float v) {
    return v * scale_get();
}

inline  float scale_round(float v) {
    return fl_round(scale(v));
}

// inline VecF scale_round(VecF v) {
//     return {scale_round(v.x), scale_round(v.y)};
// }

// --------------- CANVAS


inline void canvas_color(const RectF& rect, Color c, float round_corners = 0) {
    get_ctx()->_cur_vp->bk_fill_color(rect, c, round_corners);
}
inline void canvas_clear(Color c){
    get_ctx()->_cur_vp->bk_clear_canvas(c);
}

inline void canvas_texture(TextureHandle texture, VecF pos){
    get_ctx()->_cur_vp->bk_draw_texture(texture, pos);
}

inline void canvas_color_round_wdg(const RectF& rect, Color c) {
    canvas_color(rect, c, mtrs_widget_fr_corner_round());
}
inline VecF canvas_text_draw(VecF pos, std::string_view s, Color color) {
    return get_ctx()->_cur_vp->bk_text_draw(pos, s, color);
}
inline VecF canvas_text_draw(VecF pos, std::string_view s) {
    return canvas_text_draw(pos, s, get_color(ClText));
}
inline VecF canvas_text_draw_last(VecF pos) {
    return get_ctx()->_cur_vp->bk_text_draw_last(pos, get_color(ClText));
}
// inline VecF canvas_text_draw_and_measure(VecF pos, std::string_view s) {
//     return get_ctx()->_cur_vp->bk_text_draw_and_measure(pos, s, get_color(ClText));
// }
inline VecF canvas_text_measure(std::string_view s) {
    return get_ctx()->_cur_vp->bk_text_measure(s);
}
inline float canvas_text_measure_width_ceil(std::string_view s) {
    return fl_ceil(get_ctx()->_cur_vp->bk_text_measure(s).x);
}
inline void canvas_border(RectF rect, float width, float round) {
    get_ctx()->_cur_vp->bk_draw_border(rect, get_color(ClBorder), width, round);
}
}  // namespace flgui