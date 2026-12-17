#pragma once

#include <ft2build.h>
#include FT_FREETYPE_H

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "base.h"

namespace fl_font_raster {

class FontFaceFreeType {
   private:
    FT_Face m_face = nullptr;
    TMemBuffer m_owned_font_data;
    float m_base_pixel_height = 1.0f;
    float m_base_text_height = 0.0f;
    float m_base_baseline_offset = 0.0f;
    uint32_t m_current_pixel_size = 0;
    bool m_is_bitmap_only = false;

    static FT_Library get_ft_library() noexcept {
        static FT_Library s_library = nullptr;
        static bool s_inited = false;

        if (!s_inited) {
            s_inited = true;
            if (FT_Init_FreeType(&s_library) != 0) {
                s_library = nullptr;
            }
        }
        return s_library;
    }

    bool ensure_pixel_size(float scale) noexcept {
        if (!m_face) {
            return false;
        }

        const uint32_t target_px = static_cast<uint32_t>(std::max(1.0f, std::round(m_base_pixel_height * scale)));
        if (target_px == m_current_pixel_size) {
            return true;
        }

        if (m_is_bitmap_only && m_face->num_fixed_sizes > 0) {
            int best_index = 0;
            int best_diff = std::abs(static_cast<int>(m_face->available_sizes[0].height) - static_cast<int>(target_px));

            for (int i = 1; i < m_face->num_fixed_sizes; ++i) {
                const int diff = std::abs(static_cast<int>(m_face->available_sizes[i].height) - static_cast<int>(target_px));
                if (diff < best_diff) {
                    best_diff = diff;
                    best_index = i;
                }
            }

            if (FT_Select_Size(m_face, best_index) != 0) {
                return false;
            }
        } else {
            if (FT_Set_Pixel_Sizes(m_face, 0, target_px) != 0) {
                return false;
            }
        }

        m_current_pixel_size = target_px;
        return true;
    }

    void cleanup() noexcept {
        if (m_face) {
            FT_Done_Face(m_face);
            m_face = nullptr;
        }
        m_owned_font_data.clear();
        m_base_text_height = 0.0f;
        m_base_baseline_offset = 0.0f;
        m_current_pixel_size = 0;
        m_is_bitmap_only = false;
    }

    bool finalize_init(float base_pixel_height) noexcept {
        if (!m_face) {
            cleanup();
            return false;
        }

        m_base_pixel_height = base_pixel_height;
        m_is_bitmap_only = !FT_IS_SCALABLE(m_face);

        if (!m_is_bitmap_only && m_face->units_per_EM > 0) {
            const float px_per_unit = base_pixel_height / static_cast<float>(m_face->units_per_EM);
            m_base_text_height = static_cast<float>(m_face->ascender - m_face->descender) * px_per_unit;
            m_base_baseline_offset = static_cast<float>(m_face->ascender) * px_per_unit;
        } else {
            m_base_text_height = base_pixel_height;
            m_base_baseline_offset = base_pixel_height * 0.8f;
        }

        if (!ensure_pixel_size(1.0f)) {
            cleanup();
            return false;
        }
        return true;
    }

   public:
    FontFaceFreeType() = default;
    ~FontFaceFreeType() {
        cleanup();
    }

    FontFaceFreeType(const FontFaceFreeType&) = delete;
    FontFaceFreeType& operator=(const FontFaceFreeType&) = delete;
    FontFaceFreeType(FontFaceFreeType&&) = delete;
    FontFaceFreeType& operator=(FontFaceFreeType&&) = delete;

    std::optional<CachedGlyph> try_rasterize(uint32_t cp, float scale, float /*subpixel_shift_x*/, TMemBuffer& buf) {
        if (!m_face || !ensure_pixel_size(scale)) {
            return std::nullopt;
        }

        const FT_UInt glyph_index = FT_Get_Char_Index(m_face, cp);
        if (glyph_index == 0 && cp != 0) {
            return std::nullopt;
        }

        const FT_Int32 load_flags = FT_LOAD_DEFAULT | FT_LOAD_RENDER | FT_LOAD_COLOR;
        if (FT_Load_Glyph(m_face, glyph_index, load_flags) != 0) {
            return std::nullopt;
        }

        const FT_GlyphSlot slot = m_face->glyph;
        const FT_Bitmap& bmp = slot->bitmap;

        const bool is_bgra = (bmp.pixel_mode == FT_PIXEL_MODE_BGRA);
        const uint32_t bytes_per_pixel = is_bgra ? 4u : 1u;

        CachedGlyph result{};
        result.width = static_cast<uint16_t>(bmp.width);
        result.height = static_cast<uint16_t>(bmp.rows);
        result.left_from_pen = static_cast<int16_t>(slot->bitmap_left);
        result.top_from_base = static_cast<int16_t>(slot->bitmap_top);
        result.advance_scaled = static_cast<float>(slot->advance.x) / 64.0f;
        result.format = is_bgra ? GlyphFormat::PRGB32 : GlyphFormat::A8;

        if (bmp.width > 0 && bmp.rows > 0 && bmp.buffer != nullptr) {
            size_t offset = buf.size();
            if (is_bgra) {
                offset = (offset + 3u) & ~size_t{3u};
            }

            result.buffer_offset = static_cast<uint32_t>(offset);
            const size_t row_bytes = static_cast<size_t>(bmp.width) * bytes_per_pixel;
            const size_t glyph_bytes = row_bytes * static_cast<size_t>(bmp.rows);
            buf.resize_trivial_uninitialized(offset + glyph_bytes);

            uint8_t* dst = buf.data() + offset;
            const int pitch = bmp.pitch;

            if (pitch == static_cast<int>(row_bytes)) {
                std::memcpy(dst, bmp.buffer, glyph_bytes);
            } else {
                for (unsigned int row = 0; row < bmp.rows; ++row) {
                    const uint8_t* src_row = (pitch >= 0)
                                                 ? (bmp.buffer + row * pitch)
                                                 : (bmp.buffer + (bmp.rows - 1 - row) * (-pitch));
                    std::memcpy(dst + row * row_bytes, src_row, row_bytes);
                }
            }
        }

        return result;
    }

    bool initialize_from_file(std::string_view font_path, float base_pixel_height = 1.0f) {
        cleanup();

        FT_Library lib = get_ft_library();
        if (!lib) {
            return false;
        }

        std::string path_str(font_path);
        if (FT_New_Face(lib, path_str.c_str(), 0, &m_face) != 0) {
            cleanup();
            return false;
        }

        return finalize_init(base_pixel_height);
    }

    bool initialize_from_memory(std::span<const uint8_t> data, float base_pixel_height = 1.0f, bool copy_data = false) {
        cleanup();

        if (data.empty()) {
            return false;
        }

        FT_Library lib = get_ft_library();
        if (!lib) {
            return false;
        }

        const FT_Byte* font_ptr = data.data();
        if (copy_data) {
            m_owned_font_data.resize_trivial_uninitialized(data.size());
            std::memcpy(m_owned_font_data.data(), data.data(), data.size());
            font_ptr = m_owned_font_data.data();
        }

        if (FT_New_Memory_Face(lib, font_ptr, static_cast<FT_Long>(data.size()), 0, &m_face) != 0) {
            cleanup();
            return false;
        }

        return finalize_init(base_pixel_height);
    }

    float get_text_height(float scale = 1.0f) const noexcept {
        return m_base_text_height * scale;
    }

    // Delta from origin (left-top corner) to base line in pixels
    float get_baseline_offset(float scale) const noexcept {
        return m_base_baseline_offset * scale;
    }
};



}  // namespace fl_font_raster