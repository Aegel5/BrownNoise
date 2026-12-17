// Include windows + somo very basic utils
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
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