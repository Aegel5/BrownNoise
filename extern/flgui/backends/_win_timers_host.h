#pragma once

#include <vector>
#include <functional>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace flgui {
class TimerHost {
   private:
    HWND hwnd_host = nullptr;
    std::vector<std::move_only_function<void()>> timers_callbacks;

    // Статическая оконная процедура для перенаправления WM_TIMER в экземпляр класса
    static LRESULT CALLBACK TimerWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCT*>(lParam);
            SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
            return TRUE;
        }

        auto* self = reinterpret_cast<TimerHost*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
        if (self && msg == WM_TIMER) {
            size_t index = static_cast<size_t>(wParam) - 1;  // id начинается с 1
            if (index < self->timers_callbacks.size() && self->timers_callbacks[index]) {
                self->timers_callbacks[index]();
            }
            return 0;
        }

        return DefWindowProc(hwnd, msg, wParam, lParam);
    }

    // Ленивая инициализация фиктивного окна
    void ensure_timer_window() {
        if (hwnd_host != nullptr) {
            return;
        }

        const wchar_t* className = L"BkDummyTimerWindowClass";
        HINSTANCE hInstance = GetModuleHandle(nullptr);

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(WNDCLASSEXW);
        wc.lpfnWndProc = TimerWndProc;
        wc.hInstance = hInstance;
        wc.lpszClassName = className;

        // Регистрируем класс (игнорируем ошибку, если класс уже зарегистрирован другим экземпляром)
        RegisterClassExW(&wc);

        // Создаем Message-Only окно (HWND_MESSAGE)
        hwnd_host = CreateWindowExW(0, className, L"", 0, 0, 0, 0, 0,
                                    HWND_MESSAGE,  // Делает окно невидимым и чисто служебным
                                    nullptr, hInstance,
                                    this  // Передаем this в WM_NCCREATE
        );
    }

   public:
    virtual ~TimerHost() {
        if (hwnd_host) {
            // Останавливаем все активные таймеры перед уничтожением окна
            for (size_t i = 0; i < timers_callbacks.size(); ++i) {
                KillTimer(hwnd_host, i + 1);
            }
            DestroyWindow(hwnd_host);
        }
    }

    // Исправлен тип возвращаемого значения (было void при наличии return id) и имя параметра
    virtual size_t add_timer(int period_ms, std::move_only_function<void()> f) {
        ensure_timer_window();

        auto id = timers_callbacks.size() + 1;
        timers_callbacks.push_back(std::move(f));

        SetTimer(hwnd_host, id, static_cast<UINT>(period_ms), nullptr);
        return id;
    }
};
}  // namespace flgui