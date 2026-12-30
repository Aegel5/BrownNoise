#pragma once

#if defined(_WIN32) && defined(ENABLE_LEAK_CHECK_DEBUG)
    #define _CRTDBG_MAP_ALLOC
    #include <cstdlib>
    #include <crtdbg.h>

    inline void leak_check_init() noexcept {
        _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
        _CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_DEBUG | _CRTDBG_MODE_FILE);
        _CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDERR);
    }

    inline void leak_check_break(long alloc_num) noexcept {
        _CrtSetBreakAlloc(alloc_num);
    }

    inline void test_leak() noexcept {
        void* p = std::malloc(64);
        (void)p;
    }
#else
    inline void leak_check_init() noexcept {}
    inline void leak_check_break(long) noexcept {}
    inline void test_leak() noexcept {}
#endif
