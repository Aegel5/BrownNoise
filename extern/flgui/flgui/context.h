#pragma once

#include "area_controller.h"
#include "base_def.h"
#include "events.h"
#include "keys_state.h"
#include "metrics.h"
#include "viewport.h"

#include <memory>
#include <vector>

namespace flgui {

namespace detail {

struct ViewportList {
    std::vector<std::unique_ptr<ViewportBase>> list;

    // public:
    // template <class T>
    // T* create_new() {
    //     auto ptr = std::make_unique<T>();
    //     auto* res = ptr.get();
    //     list.push_back(std::move(ptr));
    //     return res;
    // }
};

class CursorManager {
    MouseCursorType requested_this_frame{};
    MouseCursorType current_active{};
    void apply();

   public:
    void start_frame() { 
        requested_this_frame = {}; 
    }
    void end_frame() { 
        apply(); 
    }
    void request(MouseCursorType c) {
        requested_this_frame = c;
        apply();
    }
};
}  // namespace detail

enum { ClText, ClWindowBg, ClButtonBg, ClInputBg, ClSliderBg, ClBorder, ClWndCaption, ClItemSelected, ClTextSelection, _ClEnd };
struct ClType {
    uint8_t v = 0;
    operator uint8_t() const { return v; }
    ClType(uint8_t v_) { v = v_; }
    ClType() = default;
};

inline std::string_view ClType_to_str(ClType t) {
    switch (t) {
        case ClText:
            return "ClText";
        case ClWindowBg:
            return "ClWindowBg";
        case ClButtonBg:
            return "ClButtonBg";
        case ClInputBg:
            return "ClInputBg";
        case ClSliderBg:
            return "ClSliderBg";
        case ClWndCaption:
            return "ClWndCaption";
        case ClItemSelected:
            return "ClItemSelected";
        case ClTextSelection:
            return "ClTextSelection";            
    }
    return "ClError";
}

class EventList {
    std::vector<Event> events;
    Event unused;

   public:
    Event* add(Event::Type type) {
        if (type == Event::KeyUp) {
            return &unused;  // currently ignore!
        }

        if (type == Event::MouseMove && !events.empty() && events.back().type == Event::MouseMove) {
            events.pop_back();  // rewrite current
        }

        if(type == Event::Redraw && !events.empty() && events.back().type == Event::Redraw){
            events.pop_back();  // rewrite current
        }

        auto res = &events.emplace_back();
        res->type = type;
        return res;
    }
    std::vector<Event>& _get_internal_list() { return events; }
    void clear() { events.clear(); }
    bool empty() { return events.empty(); }
};

struct Context {
    // --------- PRIVATE FIELDS
    BackendBase* _backend_impl{};
    HotKeyConsume _hotkey_consume;
    MouseState _mouse_state;
    detail::ViewportList _vp_list;
    TimeTicks _need_frame_time_point_ticks = 0;
    bool _exit_request = false;
    bool _is_fps_unlimited = false;
    BaseWnd* _cur_wnd = 0;
    ViewportBase* _cur_vp;
    Metrics* _cur_mtrs;
    std::string _last_text;
    detail::CursorManager _mouse_cursor;
    detail::AreaController _area_ctrl;
    FontManager _font_manager{};
    // FontBase* _current_font = nullptr;
    //  uint64_t _last_focus_id = 1;
    BaseWnd* _focus_request = 0;

    // --- current settings
    bool _is_frame_skip_draw_mode{};
    RoundingStrategy _rounding_strat{};

    // -------- STATISTICS
    TimeTicks _last_time_ticks{};
    TimeTicks _period_start = 0;
    uint32_t _period_frames_cnt = 0;
    uint32_t _period_events_cnt = 0;
    float fps = 0;
    float events_for_frame = 0;

    // --------- EVENT QUEUE
    EventList events;

    // -------- METRICS
    Metrics base_metrics{};  // must be not scaled in logical size

    // -------- COLORS
    std::array<Color, _ClEnd> colors{};
    void init_colors() {
        colors[ClText] = Color::from_argb32(0xffe4e7ed);
        colors[ClWindowBg] = Color::from_argb32(0xff677EA3);
        colors[ClButtonBg] = Color::from_argb32(0xff406ca3);
        colors[ClInputBg] = Color::from_argb32(0xd94F95E6);
        colors[ClSliderBg] = Color::from_argb32(0x7f1983e6);
        colors[ClBorder] = Color::from_argb32(0xffa37ec2);
        colors[ClWndCaption] = Color::from_argb32(0xffa2c754);
        colors[ClItemSelected] = Color::from_argb32(0xff3287a8);
        colors[ClTextSelection] = Color::from_argb32(0xff94bcd6);
    }

    // ------------
    std::vector<std::unique_ptr<ViewportBase>>& get_viewport_list() { return _vp_list.list; }
    ViewportBase* current_viewport();
    void start_frame() {
        _mouse_cursor.start_frame();
        _hotkey_consume.clear();
        _mouse_state.frame_start();
        clear_text_input();
        for (auto& h : _vp_list.list) {
            h->_impl_start_frame();
        }
    }

    void end_frame() {
        _mouse_cursor.end_frame();
        for (auto& h : _vp_list.list) {
            h->_impl_end_frame();
        }

    }

    void clear_text_input() { _last_text.clear(); }

    bool is_cur_wnd_focused() const;

    Context() {
        init_colors();
        clear_text_input();
    }
    void clear() {
        // clear logic that must be called before context start destruct.
        _vp_list.list.clear();
    }
};

#ifdef FLGUI_CONTEXT_SUPPORT_LOCAL
// todo - some mechanics to change or thread local context
void set_ctx(Context* ctx);
Context* get_ctx();
#else
inline constinit std::optional<Context> _g_ctx;
inline Context* get_ctx() {
    // use * instead of value() because value() do brances!
    return &(*_g_ctx);
}
inline void ctx_create_global() {
    _g_ctx.emplace();
}
inline void ctx_clear_global() {
    _g_ctx->clear();  // cleanup before starting destruct context to process clenaup logic with live context
    _g_ctx.reset();
}

// Или как функция-фабрика (если ctx_create_global уже есть):
[[nodiscard]] inline auto ctx_create_global_scoped() {
    ctx_create_global();
    struct guard {
        ~guard() { ctx_clear_global(); }
    };
    return guard{};
}
#endif

inline BackendBase* get_backend() {
    return get_ctx()->_backend_impl;
}

inline auto& get_vp_list() {
    return get_ctx()->get_viewport_list();
}

inline ViewportBase* get_current_viewport(){
    return get_ctx()->_cur_vp;
}

template <class T>
inline T* get_current_viewport_cast(){
    return get_ctx()->_cur_vp->cast<T>;
}

template <class T>
T* get_backend_cast() {
    return get_ctx()->_backend_impl->cast<T>();
}

inline FontBase* font_get_current() {
    return get_ctx()->_font_manager._current;
}

template <class T>
inline T* font_get_current_cast() {
    return font_get_current()->cast<T>();
}

// memory owned by shared
inline FontFaceShared font_face_create_shared(const FontSource& src) {
    return get_backend()->bk_font_face_create(src);
}

inline FontBase* font_create_add_to_manager(const FontSource& src) {
    auto res = get_backend()->bk_font_create();
    auto f = font_face_create_shared(src);
    if(!f) return {};
    res->bk_append_face(f);
    return get_ctx()->_font_manager.add(std::move(res));
}

// template <bool CheckExists = false>
// class ScopeFont {
//    private:
//     FontBase* prev_;

//    public:
//     ScopeFont(FontBase* font) {
//         auto& mgr = get_ctx()->_font_manager;
//         prev_ = mgr._current;
//         if constexpr (CheckExists) {
//             if (mgr.is_exists(font)) {
//                 mgr._current = font;
//             }
//         } else {
//             if (font) {
//                 mgr._current = font;
//             }
//         }
//     }

//     ~ScopeFont() {
//         auto& mgr = get_ctx()->_font_manager;
//         mgr._current = prev_;
//     }

//     ScopeFont(const ScopeFont&) = delete;
//     ScopeFont& operator=(const ScopeFont&) = delete;
// };

// inline FontBase* push_font(FontBasePtr font) {
//     return get_ctx()->_fonts.emplace_back(std::move(font)).get();
// }

}  // namespace flgui