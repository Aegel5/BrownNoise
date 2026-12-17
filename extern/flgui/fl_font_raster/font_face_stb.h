#pragma once

#include "../extern/stb_truetype.h"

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
#include <climits>

#include "base.h"

namespace fl_font_raster {

class FontFaceStb {
    struct FontEntry {
        std::vector<uint8_t> owned_data;    // Заполняется только при загрузке из файла или take_owning == true
        const uint8_t* data_ptr = nullptr;  // Всегда указывает на актуальные байты шрифта
        stbtt_fontinfo info{};
        float base_scale = 1.0f;
        int ascent = 0;
        int descent = 0;
        float height_base_scale = 0;
        int line_gap = 0;
        uint32_t colr_offset = 0;
        uint32_t cpal_offset = 0;
    } entry;

    // Общий хелпер инициализации FontEntry из уже подготовленного entry.data_ptr
    bool finalize_font_entry(FontEntry& entry, float base_pixel_height) {
        if (!entry.data_ptr) {
            return false;
        }

        int font_offset = stbtt_GetFontOffsetForIndex(entry.data_ptr, 0);
        if (font_offset < 0) {
            return false;
        }

        if (!stbtt_InitFont(&entry.info, entry.data_ptr, font_offset)) {
            return false;
        }

        entry.base_scale = stbtt_ScaleForPixelHeight(&entry.info, base_pixel_height);
        stbtt_GetFontVMetrics(&entry.info, &entry.ascent, &entry.descent, &entry.line_gap);

        entry.height_base_scale = (entry.ascent - entry.descent) * entry.base_scale;

        // Проверяем, поддерживает ли шрифт многослойные цветные глифы (COLR + CPAL)
        uint32_t colr = find_ttf_table(entry.data_ptr, static_cast<uint32_t>(font_offset), "COLR");
        uint32_t cpal = find_ttf_table(entry.data_ptr, static_cast<uint32_t>(font_offset), "CPAL");
        if (colr != 0 && cpal != 0) {
            entry.colr_offset = colr;
            entry.cpal_offset = cpal;
        }

        return true;
    }

    static bool read_file_bytes(std::string_view path, std::vector<uint8_t>& out_data) {
        std::ifstream file(std::filesystem::path(path), std::ios::binary | std::ios::ate);
        if (!file.is_open())
            return false;

        std::streamsize size = file.tellg();
        if (size <= 0)
            return false;

        file.seekg(0, std::ios::beg);
        out_data.resize(static_cast<size_t>(size));
        return static_cast<bool>(file.read(reinterpret_cast<char*>(out_data.data()), size));
    }

   public:
    std::optional<CachedGlyph> try_rasterize(uint32_t cp, float scale, float subpixel_shift_x, TMemBuffer& buf) {
        int idx = stbtt_FindGlyphIndex(&entry.info, static_cast<int>(cp));
        if (idx == 0)
            return {};

        std::optional<CachedGlyph> res;
        CachedGlyph& cached = res.emplace();

        const float s = entry.base_scale * scale;

        int advance_width = 0;
        int left_side_bearing = 0;
        stbtt_GetGlyphHMetrics(&entry.info, idx, &advance_width, &left_side_bearing);

        cached.advance_scaled = static_cast<float>(advance_width) * s;

        // 1. Цветные эмодзи (COLR -> PRGB32)
        if (try_rasterize_colr_glyph(idx, s, cached, buf)) {
            return cached;
        }

        // 2. Обычные монохромные глифы с учётом субпиксельного сдвига (A8)
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        stbtt_GetGlyphBitmapBoxSubpixel(&entry.info, idx, s, s, subpixel_shift_x, 0.0f, &x0, &y0, &x1, &y1);

        cached.width = x1 - x0;
        cached.height = y1 - y0;
        cached.left_from_pen = x0;
        cached.top_from_base = -y0;
        cached.format = GlyphFormat::A8;
        cached.buffer_offset = buf.size();

        if (cached.width > 0 && cached.height > 0) {
            size_t byte_size = static_cast<size_t>(cached.width) * cached.height;
            buf.resize_trivial_uninitialized(cached.buffer_offset + byte_size);

            uint8_t* dst = buf.data() + cached.buffer_offset;
            stbtt_MakeGlyphBitmapSubpixel(&entry.info, dst, cached.width, cached.height, cached.width, s, s, subpixel_shift_x,
                                          0.0f, idx);

            // for (size_t i = 0; i < byte_size; ++i) {
            //     dst[i] = g_gamma_lut[dst[i]];
            // }
        }

        return res;
    }
    bool initialize_from_file(std::string_view font_path, float base_pixel_height = 1.0f) {
        if (!read_file_bytes(font_path, entry.owned_data)) {
            return false;
        }
        entry.data_ptr = entry.owned_data.data();
        return finalize_font_entry(entry, base_pixel_height);
    }

    bool initialize_from_memory(std::span<const uint8_t> data, float base_pixel_height = 1.0f, bool copy_data = false) {
        if (data.empty()) {
            return false;
        }
        if (copy_data) {
            entry.owned_data.assign(data.begin(), data.end());
            entry.data_ptr = entry.owned_data.data();
        } else {
            entry.data_ptr = data.data();
        }

        return finalize_font_entry(entry, base_pixel_height);
    }

    float get_text_height(float scale = 1.0f) const noexcept {  // height in floats
        return entry.height_base_scale * scale;
    }

    // Delta from origin (left-top corner) to base line in pixels
    float get_baseline_offset(float scale) { return entry.ascent * entry.base_scale * scale; }
    bool try_rasterize_colr_glyph(int base_glyph_idx, float s, CachedGlyph& out_cached, TMemBuffer& buf) {
        if (entry.colr_offset == 0 || entry.cpal_offset == 0) {
            return false;
        }

        const uint8_t* colr = entry.data_ptr + entry.colr_offset;
        uint16_t version = read_u16_be(colr + 0);
        if (version != 0) {
            return false;  // Поддерживаем COLR v0 (Twemoji, Segoe UI Emoji)
        }

        uint16_t num_base_records = read_u16_be(colr + 2);
        uint32_t base_records_offset = read_u32_be(colr + 4);
        uint32_t layer_records_offset = read_u32_be(colr + 8);

        // 1. Бинарный поиск base_glyph_idx в BaseGlyphRecords (каждая запись = 6 байт)
        const uint8_t* base_records = colr + base_records_offset;
        int left = 0;
        int right = static_cast<int>(num_base_records) - 1;
        uint16_t first_layer_idx = 0;
        uint16_t num_layers = 0;
        bool found = false;

        while (left <= right) {
            int mid = left + (right - left) / 2;
            const uint8_t* rec = base_records + mid * 6;
            uint16_t gid = read_u16_be(rec + 0);

            if (gid == static_cast<uint16_t>(base_glyph_idx)) {
                first_layer_idx = read_u16_be(rec + 2);
                num_layers = read_u16_be(rec + 4);
                found = true;
                break;
            }
            if (gid < static_cast<uint16_t>(base_glyph_idx)) {
                left = mid + 1;
            } else {
                right = mid - 1;
            }
        }

        if (!found || num_layers == 0) {
            return false;
        }

        // 2. Получаем указатель на палитру #0 из таблицы CPAL (формат цвета: [B, G, R, A])
        // 2. Читаем заголовок CPAL (colorRecordIndices хранит uint16_t индексы записей цвета!)
        const uint8_t* cpal = entry.data_ptr + entry.cpal_offset;
        uint32_t color_records_array_offset = read_u32_be(cpal + 8);
        uint16_t first_palette_color_idx = read_u16_be(cpal + 12);
        const uint8_t* palette = cpal + color_records_array_offset + first_palette_color_idx * 4;

        const uint8_t* layer_records = colr + layer_records_offset;

        // 3. Первый проход: вычисляем общий bounding box всех слоёв
        int min_x = INT_MAX, min_y = INT_MAX;
        int max_x = INT_MIN, max_y = INT_MIN;

        for (uint16_t i = 0; i < num_layers; ++i) {
            const uint8_t* lrec = layer_records + (first_layer_idx + i) * 4;
            uint16_t layer_gid = read_u16_be(lrec + 0);

            int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
            stbtt_GetGlyphBitmapBox(&entry.info, layer_gid, s, s, &x0, &y0, &x1, &y1);
            if (x1 > x0 && y1 > y0) {
                min_x = std::min(min_x, x0);
                min_y = std::min(min_y, y0);
                max_x = std::max(max_x, x1);
                max_y = std::max(max_y, y1);
            }
        }

        if (min_x >= max_x || min_y >= max_y) {
            return false;
        }

        const int total_w = max_x - min_x;
        const int total_h = max_y - min_y;

        // Выравниваем смещение в buffer_ по 4 байтам для безопасного чтения uint32_t*
        {
            size_t rem = buf.size() % 4;
            if (rem != 0) {
                buf.resize_trivial_uninitialized(buf.size() + (4 - rem));
            }
        }

        out_cached.buffer_offset = buf.size();
        out_cached.width = total_w;
        out_cached.height = total_h;
        out_cached.left_from_pen = min_x;
        out_cached.top_from_base = -min_y;
        out_cached.format = GlyphFormat::PRGB32;

        size_t total_bytes = static_cast<size_t>(total_w) * total_h * 4;
        buf.resize(out_cached.buffer_offset + total_bytes);  // resize - because we need zero buffer
        uint8_t* dst_canvas = buf.data() + out_cached.buffer_offset;

        // 4. Второй проход: растеризуем слои и склеиваем их в PRGB32 (Premultiplied Alpha)
        std::vector<uint8_t> layer_mask;

        for (uint16_t i = 0; i < num_layers; ++i) {
            const uint8_t* lrec = layer_records + (first_layer_idx + i) * 4;
            uint16_t layer_gid = read_u16_be(lrec + 0);
            uint16_t pal_idx = read_u16_be(lrec + 2);

            int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
            stbtt_GetGlyphBitmapBox(&entry.info, layer_gid, s, s, &x0, &y0, &x1, &y1);
            int lw = x1 - x0;
            int lh = y1 - y0;
            if (lw <= 0 || lh <= 0) {
                continue;
            }

            layer_mask.resize(static_cast<size_t>(lw) * lh);
            stbtt_MakeGlyphBitmap(&entry.info, layer_mask.data(), lw, lh, lw, s, s, layer_gid);

            uint8_t cb = 0, cg = 0, cr = 0, ca = 255;
            if (pal_idx != 0xFFFF) {
                const uint8_t* c = palette + pal_idx * 4;
                cb = c[0];
                cg = c[1];
                cr = c[2];
                ca = c[3];
            }

            int off_x = x0 - min_x;
            int off_y = y0 - min_y;

            for (int y = 0; y < lh; ++y) {
                for (int x = 0; x < lw; ++x) {
                    uint8_t mask = layer_mask[y * lw + x];
                    if (mask == 0)
                        continue;

                    // Итоговая альфа пикселя слоя
                    uint32_t src_a = (static_cast<uint32_t>(ca) * mask + 127) / 255;
                    if (src_a == 0)
                        continue;

                    // Предумноженные каналы (BGRA)
                    uint32_t src_b = (static_cast<uint32_t>(cb) * src_a + 127) / 255;
                    uint32_t src_g = (static_cast<uint32_t>(cg) * src_a + 127) / 255;
                    uint32_t src_r = (static_cast<uint32_t>(cr) * src_a + 127) / 255;

                    uint8_t* dst_px = dst_canvas + ((off_y + y) * total_w + (off_x + x)) * 4;
                    uint32_t inv_a = 255 - src_a;

                    // Porter-Duff Source-Over
                    dst_px[0] = static_cast<uint8_t>(src_b + (dst_px[0] * inv_a + 127) / 255);
                    dst_px[1] = static_cast<uint8_t>(src_g + (dst_px[1] * inv_a + 127) / 255);
                    dst_px[2] = static_cast<uint8_t>(src_r + (dst_px[2] * inv_a + 127) / 255);
                    dst_px[3] = static_cast<uint8_t>(src_a + (dst_px[3] * inv_a + 127) / 255);
                }
            }
        }

        return true;
    }
};

// template <class T>
// struct FontFaceAdapter {
//     std::shared_ptr<T> face;
//     float scale_norm{};
// };

}  // namespace fl_font_raster