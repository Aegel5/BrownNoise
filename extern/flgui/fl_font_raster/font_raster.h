#pragma once

#include "../extern/ankerl/unordered_dense.h"
#include "../extern/lib-utils/string_conv.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include "font_face_dispatch.h"

namespace fl_font_raster {

struct TextSize {
    float width = 0;
    float height = 0;
};

struct GlyphInfo {
    uint32_t buffer_offset = 0;  // Смещение в байтах от начала buffer_
    int x = 0;                   // Смещение по X от левого верхнего угла (origin.x)
    int y = 0;                   // Смещение по Y от левого верхнего угла (origin.y)
    int width = 0;               // Ширина картинки в пикселях
    int height = 0;              // Высота картинки в пикселях
    GlyphFormat format = GlyphFormat::A8;
};

template <class TFace = TFontFace>  // type must have FontFace* p->get_face() function
class Font {
    TMemBuffer buffer_;
    ankerl::unordered_dense::map<uint64_t, CachedGlyph> glyph_cache_;
    std::vector<std::shared_ptr<TFace>> faces;

    static uint64_t make_glyph_key(uint32_t cp, float scale, uint32_t phase) noexcept {
        return (static_cast<uint64_t>(phase) << 62) | (static_cast<uint64_t>(cp) << 32) |
               static_cast<uint64_t>(std::bit_cast<uint32_t>(scale));
    }

    const CachedGlyph& get_or_rasterize_glyph(uint32_t cp, float scale, uint32_t phase) {
        const uint64_t key = make_glyph_key(cp, scale, phase);

        if (auto it = glyph_cache_.find(key); it != glyph_cache_.end()) {
            return it->second;
        }

        const float subpixel_shift_x = static_cast<float>(phase & 3u) * 0.25f;
        auto [inserted_it, _] = glyph_cache_.emplace(key, rasterize_single_glyph(cp, scale, subpixel_shift_x));
        return inserted_it->second;
    }

   public:
    TFace* get_prime_face() { return faces[0].get(); }
    void add_face(std::shared_ptr<TFace> face) {
        faces.push_back(std::move(face));  // check exists
    }

    void clear_cache() noexcept {
        buffer_.clear();
        glyph_cache_.clear();
    }

    const uint8_t* get_raw_image(const GlyphInfo& glyph) const noexcept {
        if (glyph.buffer_offset >= buffer_.size()) {
            return nullptr;
        }
        return buffer_.data() + glyph.buffer_offset;
    }
    CachedGlyph rasterize_single_glyph(uint32_t cp, float scale, float subpixel_shift_x) {
        for (auto& f : faces) {
            TFontFace* face = f->get_face();
            if (auto res = face->try_rasterize(cp, scale, subpixel_shift_x, buffer_)) {
                return *res;
            }
        }
        return {};
    }

    TextSize rasterize(std::string_view text, float scale, auto&& glyph_callback) {
        if (faces.empty() || text.empty() || scale <= 0.0f) {
            return {0, 0};
        }

        auto calc_subpixel_pos = [](float x, int& out_base_x, uint32_t& out_phase) noexcept {
            float shifted = x + 0.125f;
            out_base_x = static_cast<int>(std::floor(shifted));
            out_phase = static_cast<uint32_t>((shifted - static_cast<float>(out_base_x)) * 4.0f) & 3u;
        };

        TFontFace* face = faces[0]->get_face();
        const int baseline_y = f_round(face->get_baseline_offset(scale));  // snap base line to pixels

        float pen_x = 0.0f;

        int pos = 0;
        uint32_t cp = 0;

        while (string_conv::get_next_char(text, cp, pos)) {

            uint32_t phase = 0;
            int base_x;
            if constexpr (g_is_freetype) {
                base_x = (int)pen_x;  // freetype use hinting, so pen_x must be always integer
            } else {
                // for stb we do subpixel rendering
                calc_subpixel_pos(pen_x, base_x, phase);
            }

            const CachedGlyph* cached = &get_or_rasterize_glyph(cp, scale, phase);

            GlyphInfo out{};
            out.x = base_x + cached->left_from_pen;
            out.buffer_offset = cached->buffer_offset;
            out.y = baseline_y - cached->top_from_base;
            out.width = cached->width;
            out.height = cached->height;
            out.format = cached->format;

            pen_x += cached->advance_scaled;

            if(!glyph_callback(out, pen_x, pos))
                break;

        }

        return {pen_x, face->get_text_height(scale)};
    }
};
}  // namespace fl_font_raster