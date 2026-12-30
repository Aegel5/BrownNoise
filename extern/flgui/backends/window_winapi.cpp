#include "window_winapi.h"

#include <windowsx.h>  // Важно! Здесь объявлены GET_X_LPARAM и GET_Y_LPARAM

#include "../extern/lib-utils/clipboard/__get_str_win.h"
#include "../extern/lib-utils/clipboard/__set_str_win.h"
#include "../extern/lib-utils/string_conv.h"

#include <format>
// inline static std::vector<std::string> log1;

// #undef DELETE

namespace flgui {

std::string Window_Winapi_Backend::bk_clipboard_get() {
    // return {};
    return GetClipboardTextWithRetry();
}
void Window_Winapi_Backend::bk_clipboard_set(std::string_view s) {
    SetClipboardTextWithRetry(s);
}

bool Window_Winapi_Viewport::_update_client_size() {
    RECT rect;
    if (GetClientRect(hwnd, &rect)) {
        VecI sz{rect.right - rect.left, rect.bottom - rect.top};

        // Если окно свёрнуто в панель задач, не перезаписываем валидный размер нулями
        if (sz.x <= 0 || sz.y <= 0)
            return false;

        if (sz != client_size) {
            client_size = sz;
            return true;
        }
    }
    return false;
}

Key to_key(uint32_t vk) {
    if (vk >= 'A' && vk <= 'Z') {
        return static_cast<Key>(vk - 'A' + 4);  // 'A' (65) -> 4, 'Z' (90) -> 29
    }

    switch (vk) {
        case VK_CONTROL:
        case VK_LCONTROL:
        case VK_RCONTROL:
            return Key::CTRL;  // 0b1 << 16

        case VK_SHIFT:
        case VK_LSHIFT:
        case VK_RSHIFT:
            return Key::SHIFT;  // 0b10 << 16

        case VK_MENU:
        case VK_LMENU:
        case VK_RMENU:
            return Key::ALT;  // 0b100 << 16

        case '1':
            return Key::KEY_1;  // 30 (0x31)
        case '2':
            return Key::KEY_2;  // 31 (0x32)
        case '3':
            return Key::KEY_3;  // 32 (0x33)
        case '4':
            return Key::KEY_4;  // 33 (0x34)
        case '5':
            return Key::KEY_5;  // 34 (0x35)
        case '6':
            return Key::KEY_6;  // 35 (0x36)
        case '7':
            return Key::KEY_7;  // 36 (0x37)
        case '8':
            return Key::KEY_8;  // 37 (0x38)
        case '9':
            return Key::KEY_9;  // 38 (0x39)
        case '0':
            return Key::KEY_0;  // 39 (0x30)

        case VK_RETURN:
            return Key::ENTER;  // 40
        case VK_ESCAPE:
            return Key::ESCAPE;  // 41
        case VK_BACK:
            return Key::BACKSPACE;  // 42
        case VK_TAB:
            return Key::TAB;  // 43
        case VK_SPACE:
            return Key::SPACE;  // 44
        case VK_OEM_MINUS:
            return Key::MINUS;  // 45 (- и _)
        case VK_OEM_PLUS:
            return Key::EQUALS;  // 46 (= и +)
        case VK_OEM_4:
            return Key::LEFTBRACKET;  // 47 ([ и {)
        case VK_OEM_6:
            return Key::RIGHTBRACKET;  // 48 (] и })
        case VK_OEM_5:
            return Key::BACKSLASH;  // 49 (\ и |)
        case VK_OEM_102:
            return Key::NONUSHASH;  // 50 (доп. клавиша \ и | на ISO-клавиатурах)
        case VK_OEM_1:
            return Key::SEMICOLON;  // 51 (; и :)
        case VK_OEM_7:
            return Key::APOSTROPHE;  // 52 (' и ")
        case VK_OEM_3:
            return Key::GRAVE;  // 53 (` и ~)
        case VK_OEM_COMMA:
            return Key::COMMA;  // 54 (, и <)
        case VK_OEM_PERIOD:
            return Key::PERIOD;  // 55 (. и >)
        case VK_OEM_2:
            return Key::SLASH;  // 56 (/ и ?)
        case VK_CAPITAL:
            return Key::CAPSLOCK;  // 57

        case VK_F1:
            return Key::F1;  // 58
        case VK_F2:
            return Key::F2;  // 59
        case VK_F3:
            return Key::F3;  // 60
        case VK_F4:
            return Key::F4;  // 61
        case VK_F5:
            return Key::F5;  // 62
        case VK_F6:
            return Key::F6;  // 63
        case VK_F7:
            return Key::F7;  // 64
        case VK_F8:
            return Key::F8;  // 65
        case VK_F9:
            return Key::F9;  // 66
        case VK_F10:
            return Key::F10;  // 67
        case VK_F11:
            return Key::F11;  // 68
        case VK_F12:
            return Key::F12;  // 69

        case VK_SNAPSHOT:
            return Key::PRINTSCREEN;  // 70
        case VK_SCROLL:
            return Key::SCROLLLOCK;  // 71
        case VK_PAUSE:
            return Key::PAUSE;  // 72
        case VK_INSERT:
            return Key::INSERT;  // 73
        case VK_HOME:
            return Key::HOME;  // 74
        case VK_PRIOR:
            return Key::PAGEUP;  // 75
        case VK_DELETE:
            return Key::DEL;  // 76
        case VK_END:
            return Key::END;  // 77
        case VK_NEXT:
            return Key::PAGEDOWN;  // 78
        case VK_RIGHT:
            return Key::RIGHT;  // 79
        case VK_LEFT:
            return Key::LEFT;  // 80
        case VK_DOWN:
            return Key::DOWN;  // 81
        case VK_UP:
            return Key::UP;  // 82

        case VK_NUMLOCK:
            return Key::NUMLOCKCLEAR;  // 83
        case VK_DIVIDE:
            return Key::KP_DIVIDE;  // 84
        case VK_MULTIPLY:
            return Key::KP_MULTIPLY;  // 85
        case VK_SUBTRACT:
            return Key::KP_MINUS;  // 86
        case VK_ADD:
            return Key::KP_PLUS;  // 87
        // В WinAPI у Numpad Enter код VK_RETURN с флагом KF_EXTENDED (см. примечание)
        case VK_NUMPAD1:
            return Key::KEY_KP_1;  // 89
        case VK_NUMPAD2:
            return Key::KEY_KP_2;  // 90
        case VK_NUMPAD3:
            return Key::KEY_KP_3;  // 91
        case VK_NUMPAD4:
            return Key::KEY_KP_4;  // 92
        case VK_NUMPAD5:
            return Key::KEY_KP_5;  // 93
        case VK_NUMPAD6:
            return Key::KEY_KP_6;  // 94
        case VK_NUMPAD7:
            return Key::KEY_KP_7;  // 95
        case VK_NUMPAD8:
            return Key::KEY_KP_8;  // 96
        case VK_NUMPAD9:
            return Key::KEY_KP_9;  // 97
        case VK_NUMPAD0:
            return Key::KEY_KP_0;  // 98
        case VK_DECIMAL:
            return Key::KP_PERIOD;  // 99
    }
    return 0;
}

static LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    // 1. Обрабатываем WM_NCCREATE ДО проверки ptr!
    if (message == WM_NCCREATE) {
        auto cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        auto* ptr = reinterpret_cast<Window_Winapi_Viewport*>(reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        ptr->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return DefWindowProcW(hwnd, message, wParam, lParam);  // Обязательно передаём в DefWindowProcW (вернёт TRUE)
    }

    auto* ptr = reinterpret_cast<Window_Winapi_Viewport*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!ptr)
        return DefWindowProcW(hwnd, message, wParam, lParam);

    auto& events = get_ctx()->events;

    switch (message) {
            // case WM_GETMINMAXINFO: {
            //     auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
            //     mmi->ptMaxTrackSize.x = 4096;
            //     mmi->ptMaxTrackSize.y = 2560;

            //     static bool resized = false;
            //     if (!resized) {
            //         resized = true;
            //         SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

            //         RECT rc = {0, 0, 3840, 2160};
            //         DWORD style = static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_STYLE));
            //         DWORD exStyle = static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_EXSTYLE));
            //         AdjustWindowRectEx(&rc, style, FALSE, exStyle);

            //         SetWindowPos(hwnd, nullptr, 0, 0, rc.right - rc.left, rc.bottom - rc.top, SWP_NOZORDER | SWP_NOACTIVATE);
            //     }
            //     return 0;
            // }
        // case WM_SETCURSOR: {
        //     if (get_backend_cast<Window_Winapi_Backend>()->skip_cursor_m) {
        //         get_backend_cast<Window_Winapi_Backend>()->skip_cursor_m = false;
        //         return TRUE;  // запрещаем DefWindowProc сбрасывать курсор на стандартный
        //     }
        // }
        case WM_CREATE: {
            float scale = ptr->get_scale_from_os();

            if (scale != 1.0f) {
                ptr->setup_scale(scale);
                // Если окно создавалось с размерами под 100% (96 DPI), масштабируем его под текущий монитор
                RECT rc{};
                GetWindowRect(hwnd, &rc);
                int scaled_w = static_cast<int>((rc.right - rc.left) * scale);
                int scaled_h = static_cast<int>((rc.bottom - rc.top) * scale);
                SetWindowPos(hwnd, nullptr, 0, 0, scaled_w, scaled_h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
            }
            return 0;
        }
        case WM_DPICHANGED: {
            // 1. Новое значение DPI (по X и Y обычно совпадают, базовый 100% = 96)
            UINT dpi_x = LOWORD(wParam);
            UINT dpi_y = HIWORD(wParam);
            float scale = static_cast<float>(dpi_x) / 96.0f;

            // 2. Рекомендуемые системой новые координаты и размер окна (в физических пикселях)
            const RECT* suggested_rect = reinterpret_cast<const RECT*>(lParam);

            SetWindowPos(hwnd, nullptr, suggested_rect->left, suggested_rect->top, suggested_rect->right - suggested_rect->left,
                         suggested_rect->bottom - suggested_rect->top, SWP_NOZORDER | SWP_NOACTIVATE);

            // 3. Здесь пересчитайте ваши UI-элементы, шрифты или пересоздайте буфер рендера
            // on_dpi_changed(dpi_x, scale);
            ptr->setup_scale(scale);

            return 0;
        }
        case WM_CHAR: {
            wchar_t ch = static_cast<wchar_t>(wParam);

            // Фильтруем управляющие символы (Backspace, Enter, Escape, Tab и т.д.),
            // так как они обычно обрабатываются через WM_KEYDOWN
            if (ch < 32 || ch == 127) {
                return 0;
            }

            if (ch == L' ' && (GetKeyState(VK_CONTROL) & 0x8000)) {
                return 0;
            }

            wchar_t utf16_buf[2];
            int utf16_len = 0;

            if (IS_HIGH_SURROGATE(ch)) {
                ptr->_high_surrogate = ch;
                return 0;  // Ждем вторую половину (low surrogate) в следующем WM_CHAR
            } else if (IS_LOW_SURROGATE(ch)) {
                if (ptr->_high_surrogate != 0) {
                    utf16_buf[0] = ptr->_high_surrogate;
                    utf16_buf[1] = ch;
                    utf16_len = 2;
                    ptr->_high_surrogate = 0;
                } else {
                    return 0;  // Некорректный суррогат, игнорируем
                }
            } else {
                ptr->_high_surrogate = 0;
                utf16_buf[0] = ch;
                utf16_len = 1;
            }

            // Конвертируем UTF-16 в UTF-8 (максимум 4 байта + нуль-терминатор)
            char utf8_buf[5] = {};
            int utf8_len =
                WideCharToMultiByte(CP_UTF8, 0, utf16_buf, utf16_len, utf8_buf, sizeof(utf8_buf) - 1, nullptr, nullptr);

            if (utf8_len > 0) {
                Event* ev = events.add(Event::Text);
                // Предполагается, что в Event есть char text[5] или std::string
                memcpy(ev->text, utf8_buf, utf8_len + 1);
            }

            // log1.push_back(std::format("char {}", utf8_buf));

            return 0;
        }
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
        case WM_KEYUP:
        case WM_SYSKEYUP: {
            bool is_down = (message == WM_KEYDOWN || message == WM_SYSKEYDOWN);

            // Бит 30 в lParam равен 1, если клавиша уже была зажата до этого события (автоповтор)
            bool is_repeat = is_down && ((lParam & (1 << 30)) != 0);

            Event* ev = events.add(is_down ? Event::KeyDown : Event::KeyUp);
            ev->k.key = to_key(static_cast<uint32_t>(wParam));  // Виртуальный код (VK_ESCAPE, 'A', 'W', VK_SPACE и т.д.)
            ev->k.is_repeat = is_repeat;

            // log1.push_back(std::format("key {}, down {}", wParam, is_down));

            // Модификаторы (если нужны сразу в событии)
            ev->k.mods = 0;
            if ((GetKeyState(VK_CONTROL) & 0x8000) != 0)
                ev->k.mods.add(Key::CTRL);
            if ((GetKeyState(VK_SHIFT) & 0x8000) != 0)
                ev->k.mods.add(Key::SHIFT);
            if ((GetKeyState(VK_MENU) & 0x8000) != 0)
                ev->k.mods.add(Key::ALT);

            // Для WM_SYSKEYDOWN (например, F10 или Alt+клавиша) лучше передать управление дальше,
            // чтобы не сломать системные шорткаты вроде Alt+F4
            if (message == WM_SYSKEYDOWN || message == WM_SYSKEYUP) {
                return DefWindowProcW(hwnd, message, wParam, lParam);
            }
            return 0;
        }
        case WM_MOUSEMOVE: {
            Event* ev = events.add(Event::MouseMove);
            ev->m.mouse_pos.x = GET_X_LPARAM(lParam);
            ev->m.mouse_pos.y = GET_Y_LPARAM(lParam);
            ev->m.viewport = ptr;  // Не забудьте заполнять viewport и здесь, если у вас мультиокна!
            return 0;
        }
        case WM_MOUSEWHEEL: {
            Event* ev = events.add(Event::MouseWheel);

            // Получаем дельту прокрутки (стандартный шаг колеса = WHEEL_DELTA = 120)
            // Делим на WHEEL_DELTA (или 120.0f), чтобы получить удобное значение (обычно 1.0 или -1.0)
            ev->wheel_y = (float)GET_WHEEL_DELTA_WPARAM(wParam) / (float)WHEEL_DELTA;

            // ВНИМАНИЕ: в WM_MOUSEWHEEL координаты в lParam ЭКРАННЫЕ, а не клиентские!
            // POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            // ScreenToClient(hwnd, &pt); // Переводим в координаты окна
            // ev->mouse_pos.x = pt.x;
            // ev->mouse_pos.y = pt.y;
            return 0;
        }
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_RBUTTONUP: {
            bool is_up = (message == WM_LBUTTONUP || message == WM_RBUTTONUP);
            if (!is_up)
                SetCapture(hwnd);  // Ловим отпускание кнопки, даже если мышь увели за пределы окна
            else
                ReleaseCapture();

            Event* ev = events.add(is_up ? Event::MouseUp : Event::MouseDown);
            ev->m.mouseKey = (message == WM_LBUTTONUP || message == WM_LBUTTONDOWN) ? MouseKey::Left : MouseKey::Right;
            ev->m.mouse_pos.x = GET_X_LPARAM(lParam);
            ev->m.mouse_pos.y = GET_Y_LPARAM(lParam);
            ev->m.viewport = ptr;
            return 0;
        }
        case WM_LBUTTONDBLCLK:
        case WM_RBUTTONDBLCLK: {
            SetCapture(hwnd);  // Симметрично для будущего WM_*BUTTONUP

            Event* ev = events.add(Event::MouseDoubleClick);  // Ваш тип события
            ev->m.mouseKey = (message == WM_LBUTTONDBLCLK) ? MouseKey::Left : MouseKey::Right;
            ev->m.mouse_pos.x = GET_X_LPARAM(lParam);
            ev->m.mouse_pos.y = GET_Y_LPARAM(lParam);
            ev->m.viewport = ptr;
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = ::BeginPaint(hwnd, &ps);
            // Передаём полный прямоугольник ps.rcPaint (left, top, right, bottom)
            ptr->_on_repaint(hdc, ps.rcPaint);
            ::EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_SIZE: {
            if (ptr->_update_client_size()) {
                events.add(Event::Redraw);
            }
            return 0;
        }
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, message, wParam, lParam);
    }
}

bool Window_Winapi_Viewport::bk_initialize_window(std::string_view title_, int w, int h) {
    auto title = string_conv::utf8_to_wstring(title_);

    const wchar_t CLASS_NAME[] = L"_FLGUI_WinAPI_Class";
    HINSTANCE hInstance = GetModuleHandleW(nullptr);

    static bool class_registered = false;
    if (!class_registered) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = WindowProc;
        wc.hInstance = hInstance;
        wc.lpszClassName = CLASS_NAME;
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC | CS_DBLCLKS;

        if (!RegisterClassW(&wc))
            return false;
        class_registered = true;
    }

    // will scale on WM_CREATE message on high dpi
    hwnd = CreateWindowExW(0, CLASS_NAME, title.c_str(), WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, w, h, NULL, NULL,
                           hInstance, this);

    if (hwnd == NULL)
        return false;

    windowDC = GetDC(hwnd);

    _update_client_size();

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    return true;
}
}  // namespace flgui