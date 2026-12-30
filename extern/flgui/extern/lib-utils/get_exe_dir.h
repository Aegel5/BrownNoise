#pragma once

#include <cstddef>
#include <string>


#if defined(_WIN32)
#include "string_conv.h"
#if defined(_MSC_VER)
#pragma comment(lib, "kernel32.lib")
#endif

struct HINSTANCE__; // точный тип HMODULE из WinAPI

extern "C" {
    __declspec(dllimport) unsigned long __stdcall GetModuleFileNameW(
        HINSTANCE__* hModule,
        wchar_t* lpFilename,
        unsigned long nSize
    );
}
#elif defined(__linux__)
extern "C" {
    std::ptrdiff_t readlink(const char* path, char* buf, std::size_t bufsiz);
}
#endif

inline std::string get_exe_path() {
    #if defined(_WIN32)
    std::wstring buf(0x1000, L'\0');
    while (true) {
        unsigned long size = GetModuleFileNameW(
            nullptr, buf.data(), static_cast<unsigned long>(buf.size())
        );
        if (size == 0) {
            return {};
        }
        if (size < buf.size()) {
            return string_conv::wstr_to_utf8({buf.data(), size});
        }
        if (buf.size() >= 0x8000) {
            return {};
        }
        buf.resize(buf.size() * 2);
    }

    #elif defined(__linux__)
    std::string buf(4096, '\0');
    while (true) {
        std::ptrdiff_t size = readlink("/proc/self/exe", buf.data(), buf.size());
        if (size <= 0) {
            return {};
        }
        auto usize = static_cast<std::size_t>(size);
        if (usize < buf.size()) {
            buf.resize(usize);
            return buf;
        }
        if (buf.size() >= 0x8000) {
            return {};
        }
        buf.resize(buf.size() * 2);
    }

    #else
    return {};
    #endif
}

inline std::string get_exe_dir() {
    std::string path = get_exe_path();
    const auto pos = path.find_last_of("/\\");
    if (pos == std::string::npos) {
        return {};
    }
    // Если исполняемый файл лежит прямо в корне (например, "/app" или "C:\app.exe"),
    // сохраняем корневой слэш ("/" или "C:\")
    if (pos == 0 || (pos == 2 && path[1] == ':')) {
        path.resize(pos + 1);
    } else {
        path.resize(pos);
    }
    return path;
}
