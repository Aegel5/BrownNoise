#pragma once


#ifdef FL_FONT_RASTER_USE_FREETYPE
#include "font_face_freetype.h"
namespace fl_font_raster {
    using TFontFace = FontFaceFreeType;
    //constexpr bool g_is_freetype = true;
    constexpr bool g_use_phase = false;
}
#else
#include "font_face_stb.h"
namespace fl_font_raster {
    using TFontFace = FontFaceStb;
    //constexpr bool g_is_freetype = false;
    constexpr bool g_use_phase = true;
}
#endif


