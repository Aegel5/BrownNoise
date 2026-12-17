
#include <windows.h>
#include <chrono>
#include <iostream>
#include <string>
#include <thread>


#include "../scoped_guard.h"
#include "../string_conv.h"


inline std::string GetClipboardTextWithRetry(int maxRetries = 5, int delayMs = 50) {
    for (int i = 0; i < maxRetries; ++i) {
        if (!OpenClipboard(nullptr)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
            continue;
        }

        // Как только буфер открыт, гарантируем его закрытие при любом выходе из этой итерации
        ScopeGuard closeClipboardGuard([] { CloseClipboard(); });

        if (!IsClipboardFormatAvailable(CF_UNICODETEXT)) {
            return {};
        }

        HANDLE hData = GetClipboardData(CF_UNICODETEXT);
        if (!hData) {
            return {};
        }

        wchar_t* pszText = static_cast<wchar_t*>(GlobalLock(hData));
        if (!pszText) {
            return {};
        }
        // Как только память заблокирована, гарантируем её разблокировку
        ScopeGuard unlockGuard([hData] { GlobalUnlock(hData); });

        return string_conv::wstr_to_utf8(pszText);
    }
    return {};
}