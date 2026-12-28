#pragma once

// Adding very simple structs

#include "win_include.h"

#ifdef _WIN32
#include <system_error>

inline std::error_code make_error_code_from_last_error(DWORD last_error = ::GetLastError()) noexcept {
    return std::error_code(static_cast<int>(last_error), std::system_category());
}

// friendly to unique_res struct for HANDLE
struct WIN_HANDLE{
    uintptr_t h;
    const static uintptr_t invalid = (uintptr_t)-1;
public:    
    constexpr WIN_HANDLE() {h = invalid;}
    constexpr WIN_HANDLE(HANDLE v) {h = (uintptr_t)v;}
    constexpr operator HANDLE() const {return (HANDLE)h;}
    bool is_valid() {return h != invalid;}
};

#endif