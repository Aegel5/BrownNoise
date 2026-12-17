#pragma once


#ifdef _WIN32
    // LEAK windows.h, so do not include in common header!
    #include "file_enumerator_win.h"
#else
    #include "file_enumerator_posix.h"
#endif