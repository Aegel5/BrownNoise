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
    using KeyMap = uint64_t;
    TMemBuffer buffer_;
    ankerl::unordered_dense::map<uint64_t, CachedGlyph> glyph_cache_;
    std::vector<std::shared_ptr<TFace>> faces;
    ankerl::unordered_dense::map<uint32_t, CachedGlyph> error_glyphs_;

    static constexpr KeyMap make_glyph_key(uint32_t cp, float scale, uint32_t phase) noexcept {
        uint64_t key = (static_cast<uint64_t>(cp & 0x1FFFFFu) << 32) |
                       static_cast<uint64_t>(std::bit_cast<uint32_t>(scale));
        if constexpr (g_use_phase) {
            key |= (static_cast<uint64_t>(phase) << 62);
        } else {
            (void)phase;
        }
        return key;
    }

    const CachedGlyph& get_or_rasterize_glyph(uint32_t cp, float scale, uint32_t phase) {
        const KeyMap key = make_glyph_key(cp, scale, phase);

        if (auto it = glyph_cache_.find(key); it != glyph_cache_.end()) {
            return it->second;
        }

        const float subpixel_shift_x = static_cast<float>(phase & 3u) * 0.25f;
        auto [inserted_it, _] = glyph_cache_.emplace(key, rasterize_single_glyph(cp, scale, g_use_phase ? subpixel_shift_x : 0));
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
        error_glyphs_.clear();
    }

    const uint8_t* get_raw_image(const GlyphInfo& glyph) const noexcept {
        if (glyph.buffer_offset >= buffer_.size()) {
            return nullptr;
        }
        return buffer_.data() + glyph.buffer_offset;
    }
    CachedGlyph rasterize_single_glyph(uint32_t cp, float scale, float subpixel_shift_x) {
        if (cp == '\t') {
            int k = 0;
        }

        if (cp == '\n' || cp == '\r') {
            return get_or_create_error_glyph(scale);  // consider as invalid
        }

        for (auto& f : faces) {
            TFontFace* face = f->get_face();
            if (auto res = face->try_rasterize(cp, scale, subpixel_shift_x, buffer_)) {
                if (res->advance_scaled == 0) {
                    return get_or_create_error_glyph(scale);  // consider as invalid
                }

                return *res;
            }
        }

        return get_or_create_error_glyph(scale);
    }

    CachedGlyph generate_error_glyph(int text_h, int baseline_offset) {
        CachedGlyph glyph{};
        glyph.format = GlyphFormat::A8;

        // Отступы от краев ячейки строки
        const int pad_y = std::max(1, text_h / 8);
        const int box_h = std::max(4, text_h - pad_y * 2);
        const int box_w = std::max(4, box_h * 2 / 3);
        const int pad_x = std::max(1, text_h / 10);
        const int border = std::max(1, text_h / 14);

        glyph.width = static_cast<uint16_t>(box_w);
        glyph.height = static_cast<uint16_t>(box_h);
        glyph.left_from_pen = static_cast<int16_t>(pad_x);

        // Верхняя граница бокса находится на уровне pad_y от верха строки,
        // а базовая линия — на уровне baseline_offset от верха строки.
        // Тогда расстояние от базовой линии вверх до верха бокса:
        glyph.top_from_base = static_cast<int16_t>(baseline_offset - pad_y);

        glyph.advance_scaled = static_cast<float>(box_w + pad_x * 2);

        // Запись в буфер (предполагается std::vector<uint8_t> glyph_buffer_)
        const uint32_t offset = static_cast<uint32_t>(buffer_.size());
        const size_t byte_count = static_cast<size_t>(box_w) * static_cast<size_t>(box_h);
        buffer_.resize(offset + byte_count);
        glyph.buffer_offset = offset;

        uint8_t* dst = buffer_.data() + offset;

        for (int y = 0; y < box_h; ++y) {
            const bool is_y_border = (y < border) || (y >= box_h - border);
            uint8_t* row = dst + y * box_w;

            if (is_y_border) {
                std::memset(row, 0xFF, box_w);
            } else {
                std::memset(row, 0xFF, border);
                std::memset(row + box_w - border, 0xFF, border);
            }
        }

        return glyph;
    }

    CachedGlyph get_or_create_error_glyph(float scale) {
        // Преобразуем scale в битовый ключ (нормализуя -0.0f в 0.0f)
        const uint32_t scale_key = std::bit_cast<uint32_t>(scale == 0.0f ? 0.0f : scale);

        if (auto it = error_glyphs_.find(scale_key); it != error_glyphs_.end()) {
            return it->second;
        }

        TFontFace* face = faces[0]->get_face();
        const int baseline_y = f_round(face->get_baseline_offset(scale));
        const auto h = f_round(face->get_text_height(scale));

        CachedGlyph glyph = generate_error_glyph(h, baseline_y);
        error_glyphs_.emplace(scale_key, glyph);
        return glyph;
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
            if constexpr (!g_use_phase) {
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

            if (!glyph_callback(out, pen_x, pos))
                break;
        }

        return {pen_x, face->get_text_height(scale)};
    }
};
}  // namespace fl_font_raster