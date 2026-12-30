#include <span>

#include "context.h"
#include "flgui.h"

#if defined(__has_include)
    #if !__has_include("../extern/lib-utils/string_conv.h")
        #error "lib-utils not found. Please place 'lib-utils' directory next to 'flgui' (../../lib-utils)."
    #endif
#endif

#include "../extern/lib-utils/scoped_guard.h"

namespace flgui {

// static Context* g_ctx = 0;

// void set_ctx(Context* ctx) {
//     g_ctx = ctx;
// }

// Context* get_ctx() {
//     return g_ctx;
// }

static void move_to_end(auto& vec, std::size_t i) {
    std::rotate(vec.begin() + i, vec.begin() + i + 1, vec.end());
}

static void handle_focus_request(std::vector<BaseWndPtr>& list) {
    auto* ctx = get_ctx();
    if (!ctx->_focus_request) {
        return;
    }

    // Сразу забираем указатель и очищаем запрос в контексте
    auto* target = ctx->_focus_request;
    ctx->_focus_request = nullptr;

    // Если список пуст или окно уже самое верхнее (в конце), двигать ничего не нужно
    if (list.empty() || list.back().get() == target) {
        return;
    }

    // Ищем с конца: чаще всего фокус переключают между верхними окнами
    for (auto i = std::ssize(list) - 2; i >= 0; --i) {
        if (list[i].get() == target) {
            move_to_end(list, i);
            break;
        }
    }
}


static void calculate_overlap(const std::vector<BaseWndPtr>& list) {
    BoxF max_box{};
    float max_area = 0.0f;

    for (auto i = std::ssize(list) - 1; i >= 0; --i) {
        auto* cur = list[i].get();

        // Пропускаем невидимые/свернутые окна: они никого не перекрывают и сами не рисуются
        if (!cur->is_visible()) { // или ваша проверка видимости
            continue;
        }

        const auto cur_rect = cur->get_wnd_rect();

        cur->_impl_rect_max_overlaped = max_box;

        if (max2(max_area, cur_rect.w * cur_rect.h)) {
            max_box = cur_rect.to_boxf();
        }
    }
}


void draw_all() {
    auto* ctx = get_ctx();
    for (auto& vp : ctx->_vp_list.list) {
        vp->bk_start_frame();

        // setup vp context
        {
            auto ctx = get_ctx();
            ctx->_cur_vp = vp.get();
            ctx->_cur_mtrs = &vp->_impl_scaled_metrics; // for optimization because it very often called!            
        }

        auto& list = vp->win_list();

        handle_focus_request(list); // do before caclulating overlap!
        calculate_overlap(list);

        int i = 0;
        while (i < std::ssize(list)) {
            auto* w = list[i].get();

            if (!w->closed)
                w->draw_();

            if (w->closed) {
                // w->on_close();
                list.erase(list.begin() + i);
                continue;
            }

            i++;
        }
        vp->bk_end_frame();
    }
}

static void handle_focus(ViewportBase* vp, const VecF& mouse_click_pos) {
    // find first window in z-order and bring it to front
    auto& list = vp->win_list();
    for (int i = std::ssize(list) - 1; i >= 0; i--) {
        auto* w = list[i].get();
        if (w->get_wnd_rect().is_contains(mouse_click_pos)) {
            move_to_end(list, i);  // directly move to end - we are not inside draw loop, so it safe
            break;
        }
    }
}

void draw_frame(TimeTicks now) {
    auto* ctx = get_ctx();
    auto& events = ctx->events._get_internal_list();

    ScopeGuard _{[&]() { events.clear(); }};

    // TIME SECTION
    {
        constexpr int SEC_PERIOD = 2;

        auto elapsed = now - ctx->_period_start;
        auto elapsed_sec = elapsed / _ticks_per_sec;

        if (elapsed_sec >= SEC_PERIOD) {
            ctx->fps = (float)ctx->_period_frames_cnt / elapsed_sec;
            ctx->events_for_frame = ctx->_period_frames_cnt ? (float)ctx->_period_events_cnt / ctx->_period_frames_cnt : 0;
            ctx->_period_frames_cnt = 0;
            ctx->_period_events_cnt = 0;
            ctx->_period_start = now;
        }

        ctx->_last_time_ticks = now;  // always update
        ctx->_period_frames_cnt++;
        ctx->_period_events_cnt += events.size();

        // setup base redraw request after 100 seconds
        // auto val = now + ticks_from_ms(100 * 1000);
        ctx->_need_frame_time_point_ticks = now + ticks_from_ms(100 * 1000);
    }

    auto process_ev = [&](Event& e) {
        switch (e.type) {
            case Event::KeyDown:
                ctx->_hotkey_consume.setup(e.k.key | e.k.mods, e.k.is_repeat);
                return;
            // case Event::KeyUp:
            //     g_ctx->_keys_state.up(e.key);
            //     return;
            case Event::MouseDown:
                handle_focus(e.m.viewport, e.m.mouse_pos);
                ctx->_mouse_state.down(e.m.mouseKey, e.m.mouse_pos, false);
                return;
            case Event::MouseDoubleClick:
                handle_focus(e.m.viewport, e.m.mouse_pos);
                ctx->_mouse_state.down(e.m.mouseKey, e.m.mouse_pos, true);
                return;
            case Event::MouseUp:
                ctx->_mouse_state.up(e.m.mouseKey);
                return;
            case Event::MouseMove:
                ctx->_mouse_state.move(e.m.mouse_pos);
                return;
            case Event::Text:
                ctx->_last_text.append(e.text);
                return;
            case Event::MouseWheel:
                ctx->_mouse_state.wheel_y(e.wheel_y);
                return;
        }
    };

    // -------------
    if (events.empty()) {
        ctx->start_frame();
        set_frame_draw_enabled();
        draw_all();
        ctx->end_frame();
        return;
    }

    for (size_t i = 0; i < events.size(); ++i) {
        ctx->start_frame();
        process_ev(events[i]);

        // Проверяем следующие события и забираем все подряд идущие Event::Text
        while (i + 1 < events.size() && events[i + 1].type == Event::Text) {
            ++i;  // пропускаем это событие в основном цикле
            ctx->_last_text.append(events[i].text);
        }

        // Отрисовка сработает только на самом последнем элементе (i == events.size() - 1)
        set_frame_draw_enabled(i == events.size() - 1);
        draw_all();
        ctx->end_frame();
    }

    return;
}

}  // namespace flgui