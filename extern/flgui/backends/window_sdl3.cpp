#include <vector>

#include <SDL3/SDL.h>
#include "window_sdl3.h"

namespace flgui {
static ViewportBase* vp_from_wind_id(SDL_WindowID id) {
    return get_backend_cast<Window_SDL3_Backend>()->vp_map.get(id);
}
static VecF get_mouse_pos(const SDL_Event& event) noexcept {
    SDL_WindowID win_id = 0;
    VecF raw_pos{};

    switch (event.type) {
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            win_id = event.button.windowID;
            raw_pos = {event.button.x, event.button.y};
            break;
        case SDL_EVENT_MOUSE_MOTION:
            win_id = event.motion.windowID;
            raw_pos = {event.motion.x, event.motion.y};
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            win_id = event.wheel.windowID;
            raw_pos = {event.wheel.mouse_x, event.wheel.mouse_y};
            break;
        default:
            return {};
    }

    if (SDL_Window* window = SDL_GetWindowFromID(win_id)) {
        const float scale = SDL_GetWindowDisplayScale(window);
        if (scale > 0.0f) {
            return {raw_pos.x * scale, raw_pos.y * scale};
        }
    }

    return raw_pos;
}

void process_sdl3_event(SDL_Event& event) {
    auto convert_mouse = [](int i) {
        switch (i) {
            case SDL_BUTTON_LEFT:
                return MouseKey::Left;
            case SDL_BUTTON_RIGHT:
                return MouseKey::Right;
            case SDL_BUTTON_MIDDLE:
                return MouseKey::Middle;
            default:
                return MouseKey::None;  // Или другое дефолтное значение
        }
    };

    auto& events = get_ctx()->events;

    switch (event.type) {
        case SDL_EVENT_WINDOW_EXPOSED: {
            events.add(Event::Redraw);
        } break;
        case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED: {
            if (auto* vp = vp_from_wind_id(event.window.windowID)) {
                float display_scale = SDL_GetWindowDisplayScale(vp->cast<Window_SDL3_Viewport>()->window);
                if (display_scale > 0.0f && display_scale != vp->get_scale()) {
                    vp->setup_scale(display_scale);
                    events.add(Event::Redraw);
                }
            }
        } break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP: {
            Event* ev = events.add(event.type == SDL_EVENT_KEY_DOWN ? Event::KeyDown : Event::KeyUp);
            ev->k.key = event.key.scancode;  // we are compatibile with SDL3
            ev->k.is_repeat = event.key.repeat;
            ev->k.mods = 0;
            // if(event.type == SDL_EVENT_KEY_DOWN){
            //     if(event.key.scancode == Key::F1){
            //         f1_cnt++;
            //     }
            // }
            if (event.key.mod & SDL_KMOD_CTRL) {
                ev->k.mods.add(Key::CTRL);
            }
            if (event.key.mod & SDL_KMOD_SHIFT) {
                ev->k.mods.add(Key::SHIFT);
            }
            if (event.key.mod & SDL_KMOD_ALT) {
                ev->k.mods.add(Key::ALT);
            }
            // if (event.type == SDL_EVENT_KEY_DOWN) {
            //     if (ev->key == Key::T) {
            //         static int cnt = 0;
            //         cnt++;
            //         if (cnt == 2) {
            //             int k = 0;
            //         }
            //     }
            // }
        } break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: {
            if (auto* vp = vp_from_wind_id(event.button.windowID)) {
                const VecF pos = get_mouse_pos(event);
                bool is_double = false;

                if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                    static VecF last_click_pos{-1000.0f, -1000.0f};

                    if (event.button.clicks % 2 == 0) {
                        const float limit = 4.0f * vp->get_scale();
                        if (std::abs(pos.x - last_click_pos.x) <= limit && std::abs(pos.y - last_click_pos.y) <= limit) {
                            is_double = true;
                        }
                    }

                    last_click_pos = pos;
                }

                Event* ev = events.add(event.type == SDL_EVENT_MOUSE_BUTTON_UP
                                           ? Event::MouseUp
                                           : (is_double ? Event::MouseDoubleClick : Event::MouseDown));
                ev->m.viewport = vp;
                ev->m.mouseKey = convert_mouse(event.button.button);
                ev->m.mouse_pos = pos;
            }
        } break;
        case SDL_EVENT_MOUSE_MOTION: {
            if (auto* vp = vp_from_wind_id(event.button.windowID)) {
                Event* ev = events.add(Event::MouseMove);
                ev->m.viewport = vp;
                ev->m.mouse_pos = get_mouse_pos(event);
            }
        } break;
        case SDL_EVENT_TEXT_INPUT: {
            Event* ev = events.add(Event::Text);
            SDL_strlcpy(ev->text, event.text.text, sizeof(ev->Text));
        } break;
        case SDL_EVENT_MOUSE_WHEEL: {
            Event* ev = events.add(Event::MouseWheel);
            float scrollX = event.wheel.x;  // Горизонтальная прокрутка
            float scrollY = event.wheel.y;  // Вертикальная прокрутка
            ev->wheel_y = scrollY;
        } break;
    }
}
}  // namespace flgui

static SDL_Cursor* CreateEmbeddedGrayTextCursor() {
    const int width = 8;
    const int height = 15;

    // Шаблон курсора первой версии
    const char* shape[] = {
        "********",  // Шляпка
        "   **   ",  // Ножка
        "   **   ", "   **   ", "   **   ", "   **   ", "   **   ", "   **   ",
        "   **   ", "   **   ", "   **   ", "   **   ", "   **   ", "   **   ",
        "********"  // Основание
    };

    // В SDL3 для формата RGBA8888 цвет кодируется как 0xRRGGBBAA
    const Uint32 grayColor = 0xE0E0E0FF;         // Серый (R=128, G=128, B=128, A=255)
    const Uint32 transparentColor = 0x00000000;  // Прозрачный

    // Выделяем временный буфер пикселей в памяти
    std::vector<Uint32> pixels(width * height);

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (shape[y][x] == '*') {
                pixels[y * width + x] = grayColor;
            } else {
                pixels[y * width + x] = transparentColor;
            }
        }
    }

    // В SDL3 создание поверхности из готовых пикселей делается одной функцией:
    SDL_Surface* surface = SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_RGBA8888, pixels.data(),
                                                 width * sizeof(Uint32)  // Pitch (длина строки в байтах)
    );

    if (!surface) {
        SDL_Log("Ошибка создания поверхности SDL3: %s", SDL_GetError());
        return nullptr;
    }

    // Создаем цветной курсор. Горячая точка по центру (3, 7)
    SDL_Cursor* custom_cursor = SDL_CreateColorCursor(surface, 3, 7);

    // В SDL3 поверхность также нужно освободить после создания курсора
    SDL_DestroySurface(surface);

    return custom_cursor;
}

namespace flgui {
void Window_SDL3_Backend::set_cursor(SDL_SystemCursor curs) {
    return;
    clear_cursor();

    if (curs == SDL_SYSTEM_CURSOR_DEFAULT) {
        SDL_SetCursor(SDL_GetDefaultCursor());
        return;
    }

    if ((cursor = curs == SDL_SYSTEM_CURSOR_TEXT ? CreateEmbeddedGrayTextCursor() : SDL_CreateSystemCursor(curs))) {
        SDL_SetCursor(cursor);
    } else {
        SDL_SetCursor(SDL_GetDefaultCursor());
    }
}
}  // namespace flgui