#if defined(_WIN32) || defined(__CYGWIN__)
#define CLIP_BACKEND_WIN32
#else
#if _LIB_UTILS_CLIPBOARD_USE_GLFW
#define CLIP_BACKEND_GLFW
#else
#define CLIP_BACKEND_SDL3 // use SDL3 - by default on non-windows
#endif
#endif

#if defined(CLIP_BACKEND_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "__get_str_win.h"
#include "__set_str_win.h"

#elif defined(CLIP_BACKEND_SDL3)
#include <SDL3/SDL.h>
#elif defined(CLIP_BACKEND_GLFW)
#include "GLFW/glfw3.h"
#endif

#include <string>

namespace clipboard {

void set_string(std::string_view s) {
#ifdef CLIP_BACKEND_WIN32
    SetClipboardTextWithRetry(s);
#elifdef CLIP_BACKEND_SDL3
    SDL_SetClipboardText(s.data());
#elifdef CLIP_BACKEND_GLFW
    return glfwSetClipboardString(0, s.data());    
#endif
}

std::string get_string() {
    // 1. Проверяем Windows
#ifdef CLIP_BACKEND_WIN32
    return GetClipboardTextWithRetry();
#elif defined(CLIP_BACKEND_GLFW)
    return glfwGetClipboardString(0);
#elif defined(CLIP_BACKEND_SDL3)
    auto* data = SDL_GetClipboardText();
    std::string s = data;
    SDL_free(data);
    return s;
#endif
    return "";
}
}  // namespace clipboard
