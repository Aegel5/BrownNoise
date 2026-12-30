#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace flgui {
class Win_DC {
   public:
    HDC memDC = nullptr;
    HBITMAP hBitmap = nullptr;
    HGDIOBJ oldBitmap = nullptr;
    int m_width = 0;
    int m_height = 0;
    
    Win_DC() = default;
    ~Win_DC() { cleanup(); }

    // Запрещаем копирование, чтобы не словить двойное освобождение GDI-ресурсов
    Win_DC(const Win_DC&) = delete;
    Win_DC& operator=(const Win_DC&) = delete;

    void cleanup() {
        if (memDC && oldBitmap) {
            SelectObject(memDC, oldBitmap);  // Возвращаем стандартный 1x1 битмап на место
            oldBitmap = nullptr;
        }
        if (hBitmap) {
            DeleteObject(hBitmap);  // Удаляем старый битмап (освобождает и pixelData)
            hBitmap = nullptr;
        }
        if (memDC) {
            DeleteDC(memDC);  // Удаляем контекст
            memDC = nullptr;
        }
    }
    void* recreate(HWND hwnd, int x, int y) {
        // 3. Удаляем старый битмап (memDC можно оставить, если он уже создан)
        if (memDC && oldBitmap) {
            SelectObject(memDC, oldBitmap);
            oldBitmap = nullptr;
        }
        if (hBitmap) {
            DeleteObject(hBitmap);
            hBitmap = nullptr;
        }

        // Создаём memDC только один раз при первом запуске
        if (!memDC) {
            HDC hdc = GetDC(hwnd);
            memDC = CreateCompatibleDC(hdc);
            ReleaseDC(hwnd, hdc);
        }

        // 4. Создаём новый DIBSection под новый размер
        BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = x;
        bmi.bmiHeader.biHeight = -y;  // top-down
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        void* pixelData = nullptr;
        hBitmap = CreateDIBSection(memDC, &bmi, DIB_RGB_COLORS, &pixelData, nullptr, 0);
        if (!hBitmap || !pixelData)
            return 0;

        oldBitmap = SelectObject(memDC, hBitmap);
        m_width = x;
        m_height = y;

        return pixelData;
    }
    HDC get_dc() { return memDC; }
};
}  // namespace flgui