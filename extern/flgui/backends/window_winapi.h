#pragma once


#include "../flgui/flgui.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "windows.h"

#include "_win_DC.h"

#include <dwmapi.h>
#pragma comment(lib, "dwmapi.lib")

#include "_win_timers_host.h"

//#include "../extern/lib-utils/measure.h"

namespace flgui {

Event process_winapi_event();

class Window_Winapi_Backend : public BackendBase {
    TimerHost timer_host;

   public:
    void setup_as_current() {
        get_ctx()->_backend_impl = this;
        // flgui::set_ctx(&ctx_lib);
    }
    bool init() { return true; }    

    virtual void bk_enable_dpi_awareness() {
        HMODULE user32 = GetModuleHandleW(L"user32.dll");
        if (!user32) {
            return;
        }

        using SetProcessDpiAwarenessContext_t = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
        auto fn = reinterpret_cast<SetProcessDpiAwarenessContext_t>(GetProcAddress(user32, "SetProcessDpiAwarenessContext"));

        if (fn) {
            if (!fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) {
                fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE);
            }
        }
    }

    virtual std::string bk_clipboard_get();
    virtual void bk_clipboard_set(std::string_view) {}
    virtual VecI bk_get_main_monitor_working_size() override {
        VecI result = {0, 0};

        RECT workArea = {0};
        // SPI_GETWORKAREA возвращает прямоугольник рабочей области главного монитора (без панели задач)
        if (SystemParametersInfo(SPI_GETWORKAREA, 0, &workArea, 0)) {
            result.x = workArea.right - workArea.left;
            result.y = workArea.bottom - workArea.top;
        }

        return result;
    }
    virtual void bk_add_timer(int pedirod_ms, std::move_only_function<void()> f) {
        timer_host.add_timer(pedirod_ms, std::move(f));
    }
};

class Window_Winapi_Viewport : public ViewportBase {
    VecI client_size{};

protected:    
    Win_DC mem_dc;

    void copy_memdc_to_windc(){
        //Measure g{"BitBlt"};
        BitBlt(windowDC, 0, 0, mem_dc.m_width, mem_dc.m_height, mem_dc.get_dc(), 0, 0, SRCCOPY);
    }

    // internal
   public:
    bool _update_client_size();
    virtual void _on_repaint(HDC hdc, const RECT& rc) {
        int x = rc.left;
        int y = rc.top;
        int w = rc.right - rc.left;
        int h = rc.bottom - rc.top;
        if (w > 0 && h > 0 && mem_dc.get_dc()) {
            BitBlt(hdc, x, y, w, h, mem_dc.get_dc(), x, y, SRCCOPY);
        }        
    };
    wchar_t _high_surrogate = 0;

   public:
    HDC windowDC = 0;
    HWND hwnd = 0;
    ~Window_Winapi_Viewport() {}
    bool create_window(const char* title, int w, int h);
    virtual VecI bk_get_viewport_size() { return client_size; }
    virtual void bk_set_title(std::string_view text) {
        if (!hwnd) {
            return;
        }

        if (text.empty()) {
            SetWindowTextW(hwnd, L"");
            return;
        }

        // 1. Вычисляем необходимый размер буфера для UTF-16
        int size_needed = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);

        if (size_needed <= 0) {
            return;  // Ошибка конвертации
        }

        // 2. Выделяем строку нужного размера и конвертируем
        std::wstring wide_text(size_needed, 0);
        MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide_text.data(), size_needed);

        // 3. Устанавливаем заголовок окна
        SetWindowTextW(hwnd, wide_text.c_str());
    }
    // virtual VecI bk_get_monitor_size() {
    //     VecI res{};
    //     // 1. Получаем дескриптор монитора для окна (ближайшего, если окно за пределами экрана)
    //     HMONITOR hMonitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    //     if (!hMonitor) {
    //         return res;
    //     }

    //     // 2. Заполняем структуру информацией о мониторе
    //     MONITORINFO mi = {0};
    //     mi.cbSize = sizeof(MONITORINFO);

    //     if (GetMonitorInfo(hMonitor, &mi)) {
    //         // Полный размер экрана в пикселях
    //         auto& rc = mi.rcWork;
    //         res.x = rc.right - rc.left;
    //         res.y = rc.bottom - rc.top;

    //         // Примечание: если нужна рабочая область (без панели задач),
    //         // используйте mi.rcWork вместо mi.rcMonitor
    //         return res;
    //     }

    //     return res;
    // }
    float bk_get_scale_from_os() {
        // 1. Windows 10 (1607+) — точный DPI монитора, на котором находится окно
        if (HMODULE user32 = GetModuleHandleW(L"user32.dll")) {
            using GetDpiForWindow_t = UINT(WINAPI*)(HWND);
            static auto fn = reinterpret_cast<GetDpiForWindow_t>(GetProcAddress(user32, "GetDpiForWindow"));

            if (fn && hwnd) {
                UINT dpi = fn(hwnd);
                if (dpi > 0) {
                    return dpi / 96.0f;
                }
            }
        }
        return 1.0f;
    }
    virtual void bk_set_vp_pos(VecI pos) {
        SetWindowPos(hwnd, NULL, pos.x, pos.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
};

inline void backend_main_cycle() {

    MSG msg = {};

    while (!flgui::get_ctx()->_exit_request) {
        while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            if (msg.message == WM_QUIT)
                return;
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
        }

        auto now = flgui::now_ticks();

        if (!flgui::get_ctx()->_is_fps_unlimited) [[likely]] {
            if (flgui::get_ctx()->events.empty() && flgui::get_ctx()->_need_frame_time_point_ticks > now) {
                auto to_wait = flgui::get_ctx()->_need_frame_time_point_ticks - now;
                DWORD wait_ms = static_cast<DWORD>(to_wait / flgui::_ticks_per_ms);
                if (wait_ms > 0) {
                    // Wait for OS events or timeout (MsgWaitForMultipleObjectsEx uses milliseconds)
                    DWORD res =
                        ::MsgWaitForMultipleObjectsEx(0, NULL, wait_ms, QS_ALLINPUT, MWMO_INPUTAVAILABLE | MWMO_ALERTABLE);
                    continue;
                }
            }
        }

        {
        //Measure g{"draw_frame"};
        draw_frame(now);
        }

        if (!flgui::get_ctx()->_is_fps_unlimited) [[likely]] {
            DwmFlush();
        }
    }
}

}  // namespace flgui