#include <iostream>
#include <windows.h>
#include <string>
#include <thread>
#include <chrono>

#include "../scoped_guard.h"
#include "../string_conv.h"

inline bool SetClipboardTextWithRetry(const std::wstring& text, int maxRetries = 5, int delayMs = 100) {
    if (text.empty()) return false;

    size_t bufferSize = (text.length() + 1) * sizeof(wchar_t);

    for (int i = 0; i < maxRetries; ++i) {
        if (!OpenClipboard(nullptr)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
            continue;
        }
        ScopeGuard closeClipboardGuard([] { CloseClipboard(); });

        if (!EmptyClipboard()) return false;

        // 1. Выделяем память
        HGLOBAL hGlobal = GlobalAlloc(GMEM_MOVEABLE, bufferSize);
        if (!hGlobal) return false;

        // 2. Сразу вешаем гард на освобождение памяти. 
        // По умолчанию active = true (если вылетим по ошибке — память удалится).
        bool shouldFreeMemory = true;
        ScopeGuard memoryFreeGuard([hGlobal, &shouldFreeMemory] {
            if (shouldFreeMemory) GlobalFree(hGlobal);
        });

        // 3. Блокируем память
        wchar_t* pGlobalText = static_cast<wchar_t*>(GlobalLock(hGlobal));
        if (!pGlobalText) return false;

        // 4. Сразу вешаем гард на разблокировку
        ScopeGuard unlockGuard([hGlobal] { GlobalUnlock(hGlobal); });

        // Копируем данные
        wcscpy_s(pGlobalText, text.length() + 1, text.c_str());

        // 5. Передаем владение ОС Windows
        if (!SetClipboardData(CF_UNICODETEXT, hGlobal)) return false;

        // ПУШКА: Всё прошло успешно! 
        // Windows забрала hGlobal себе. Сообщаем гарду, что удалять память НЕ НАДО.
        shouldFreeMemory = false; 
        return true; 
    }

    return false;
}

inline bool SetClipboardTextWithRetry(std::string_view text, int maxRetries = 5, int delayMs = 50){
    return SetClipboardTextWithRetry(string_conv::utf8_to_wstring(text), maxRetries, delayMs);
}