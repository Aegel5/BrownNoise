#pragma once

#include <SDL3/SDL.h>
#include "../flgui/flgui.h"
#include "../flgui/timers.h"

namespace flgui {

void process_sdl3_event(SDL_Event& event);

class Vp_WinId_Map {
   private:
    std::vector<ViewportBase*> map_;

   public:
    ViewportBase* get(SDL_WindowID id) const { return (id < map_.size()) ? map_[id] : nullptr; }

    void assign(SDL_WindowID id, ViewportBase* vp) {
        if (id >= map_.size()) {
            map_.resize(id + 1, nullptr);
        }
        map_[id] = vp;
    }

    void remove(SDL_WindowID id) {
        if (id < map_.size()) {
            map_[id] = nullptr;
        }
    }
};

class Window_SDL3_Backend : public BackendBase {
    SDL_Cursor* cursor{};

    void clear_cursor() {
        if (cursor) {
            SDL_DestroyCursor(cursor);
            cursor = 0;
        }
    }

   public:
    Timers timers;
    Vp_WinId_Map vp_map;

    void set_cursor(SDL_SystemCursor curs);
    ~Window_SDL3_Backend() { clear_cursor(); }

    virtual void bk_add_timer(int pedirod_ms, std::move_only_function<void()> f) override {
        timers.add(pedirod_ms, true, std::move(f));
    }

    virtual void bk_set_mouse_cursor(MouseCursorType type) override {
        auto sdl_type = [&]() {
            switch (type) {
                case MouseCursorType::Edit:
                    return SDL_SYSTEM_CURSOR_TEXT;
                case MouseCursorType::ResizeV:
                    return SDL_SYSTEM_CURSOR_NS_RESIZE;
                case MouseCursorType::ResizeH:
                    return SDL_SYSTEM_CURSOR_EW_RESIZE;
                default:
                    return SDL_SYSTEM_CURSOR_DEFAULT;
            }
        }();

        set_cursor(sdl_type);
    }
    virtual VecI bk_get_main_monitor_working_size() override {
        SDL_DisplayID primary = SDL_GetPrimaryDisplay();
        if (primary == 0) {
            return {};
        }

        SDL_Rect usable_bounds{};
        if (!SDL_GetDisplayUsableBounds(primary, &usable_bounds)) {
            return {};
        }

        return VecI{usable_bounds.w, usable_bounds.h};
    }
    std::string bk_clipboard_get() override {
        auto* data = SDL_GetClipboardText();
        std::string s;
        if (data) {
            s = data;
            SDL_free(data);
        }
        return s;
    }
    void bk_clipboard_set(std::string_view text) override {
        // Преобразуем в std::string, чтобы гарантировать наличие '\0' в конце буфера
        std::string temp(text);
        if (!SDL_SetClipboardText(temp.c_str())) {
            SDL_Log("Can't set clipboard text: %s", SDL_GetError());
        }
    }
};

class Window_SDL3_Viewport : public ViewportBase {
    void clear() {
        if (window) {
            SDL_DestroyWindow(window);
            window = 0;
        }
    }

   public:
    SDL_Window* window = nullptr;

    virtual bool bk_initialize_window(std::string_view title, int w, int h) override {
        clear();

        // Гарантируем наличие null-терминатора для C-функции SDL
        std::string title_str(title);
        window = SDL_CreateWindow(title_str.c_str(), w, h, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);

        if (!window) {
            SDL_Log("Can't create window: %s", SDL_GetError());
            return false;
        }

        if (auto* backend = get_backend_cast<Window_SDL3_Backend>()) {
            backend->vp_map.assign(SDL_GetWindowID(window), this);
        }

        // Получаем реальный DPI-масштаб созданного окна (вернет > 0.0f, при ошибке 0.0f)
        float display_scale = SDL_GetWindowDisplayScale(window);
        float dens = SDL_GetWindowPixelDensity(window);
        setup_scale(display_scale > 0.0f ? display_scale : 1.0f);
        
        return true;
    }

    virtual void bk_text_input_start() override { SDL_StartTextInput(window); }

    virtual void bk_text_input_stop() override { SDL_StopTextInput(window); }

    virtual VecI bk_get_viewport_size() override {
        auto* surface = SDL_GetWindowSurface(window);
        VecI res{surface->w, surface->h};
        return res;
    }
    // virtual float bk_get_scale() { return SDL_GetWindowDisplayScale(window); }
    ~Window_SDL3_Viewport() {}
};

}  // namespace flgui