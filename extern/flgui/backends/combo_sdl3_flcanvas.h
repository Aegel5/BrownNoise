#pragma once

#include "../flgui/flgui.h"
#include "SDL3/SDL.h"
#include "render_flcanvas.h"
#include "window_sdl3.h"

namespace flgui {

class SDL3_FlCanvas_Viewport : public Render_FlCanvas_Viewport<Window_SDL3_Viewport, Window_SDL3_Backend> {
   public:
    virtual void bk_end_frame() override { SDL_UpdateWindowSurface(window); }
    virtual void bk_start_frame() override {
        auto* surface = SDL_GetWindowSurface(window);
        int surf_w = surface->w;
        int surf_h = surface->h;
        int surf_stride = surface->pitch / 4;  // Длина строки в БАЙТАХ (не в пикселях!)
        uint32_t* surf_buff = static_cast<uint32_t*>(surface->pixels);

        assert(surface->format == SDL_PIXELFORMAT_XRGB8888 || surface->format == SDL_PIXELFORMAT_ARGB8888);

        if (canvas.data() == surface->pixels && surf_w == canvas.get_width() && surf_h == canvas.get_height()) {
            return;
        }

        canvas.recreate_from_exist(surf_buff, surf_w, surf_h, surf_stride);
    }
};

class SDL3_Flcanvas_Backend : public Render_FlCanvas_Backend<Window_SDL3_Backend> {
   public:
    bool bk_init() override {
        // Разрешить сон экрана (по умолчанию "0" — блокирует)
        SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");

        // Не отключать эффекты композитора в X11/KDE (по умолчанию "1" — просит отключить)
        SDL_SetHint(SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR, "0");

        // Передавать первый клик при активации неактивного окна (по умолчанию "0" — съедает клик)
        SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");

        // Не генерировать дублирующие клики мыши от тача (по умолчанию "1")
        SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");

        // Не опрашивать геймпады в цикле событий (по умолчанию "1")
        SDL_SetHint(SDL_HINT_AUTO_UPDATE_JOYSTICKS, "0");

        if (!SDL_Init(SDL_INIT_VIDEO))
            return false;

        return true;
    }

    virtual ViewportBasePtr bk_create_viewport() override { return std::make_unique<SDL3_FlCanvas_Viewport>(); }

    ~SDL3_Flcanvas_Backend() { SDL_Quit(); }
};

inline void backend_main_cycle() {
    SDL_Event event;

    // OPTIONAL: process SDL_EVENT_WINDOW_EXPOSED as filter for resize callback on windows for little better resize
#ifdef _WIN32
    SDL_SetEventFilter(
        [](void* userdata, SDL_Event* event) -> bool {
            if (event->type == SDL_EVENT_WINDOW_EXPOSED) {
                draw_frame(flgui::now_ticks());
                return false;
            }
            return true;
        },
        NULL);
#endif

    [&]() {
        while (!flgui::get_ctx()->_exit_request) {
            // ---- PROCESS ALL
            while (SDL_PollEvent(&event)) {
                if (event.type == SDL_EVENT_QUIT) {
                    return;
                }
                process_sdl3_event(event);
            }

            auto now = flgui::now_ticks();

            auto& timers = get_backend_cast<Window_SDL3_Backend>()->timers;

            timers.process_all(now);  // OPTIONAL - process timers

            // ----- WAIT NEXT EVENT

            if (!flgui::get_ctx()->_is_fps_unlimited) [[likely]] {
                auto next_request_point = flgui::get_ctx()->_need_frame_time_point_ticks;
                if (flgui::get_ctx()->events.empty() && next_request_point > now) {
                    auto next_time_point = std::min(next_request_point, timers.get_next_time_point());
                    if (next_time_point > now) {
                        auto to_wait = next_time_point - now;
                        auto to_wait_ms = to_wait / flgui::_ticks_per_ms;
                        if (to_wait_ms > 0) {
                            SDL_WaitEventTimeout(nullptr, static_cast<Sint32>(to_wait_ms));
                            continue;
                        }
                    }
                }
            }


            // ----- RENDER
            draw_frame(now);         
        }
    }();
}

}  // namespace flgui
