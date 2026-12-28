#pragma once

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

#include "../extern/lib-utils/containers/fast_vector.h"

namespace fl_font_raster {

using TMemBuffer = libut_conts::FastVectorRealloc<uint8_t>;

inline uint16_t read_u16_be(const uint8_t* p) noexcept {
    return static_cast<uint16_t>((p[0] << 8) | p[1]);
}

inline uint32_t read_u32_be(const uint8_t* p) noexcept {
    return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) | (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

// Поиск OpenType-таблицы по 4-буквенному тегу ("COLR", "CPAL" и т.д.)
inline uint32_t find_ttf_table(const uint8_t* data, uint32_t font_start, const char tag[4]) noexcept {
    const uint8_t* header = data + font_start;
    uint16_t num_tables = read_u16_be(header + 4);
    const uint8_t* table_dir = header + 12;

    for (uint16_t i = 0; i < num_tables; ++i) {
        const uint8_t* entry = table_dir + i * 16;
        if (entry[0] == static_cast<uint8_t>(tag[0]) && entry[1] == static_cast<uint8_t>(tag[1]) &&
            entry[2] == static_cast<uint8_t>(tag[2]) && entry[3] == static_cast<uint8_t>(tag[3])) {
            return read_u32_be(entry + 8);  // offset таблицы от начала файла
        }
    }
    return 0;
}

[[nodiscard]] inline float f_round(float value) noexcept {
    return std::floor(value + 0.5f); // correct for around zero
}

enum class GlyphFormat : uint8_t { A8 = 1, PRGB32 = 4 };

struct CachedGlyph {
    uint32_t buffer_offset = 0;
    uint16_t width = 0;
    uint16_t height = 0;
    int16_t left_from_pen = 0;
    int16_t top_from_base = 0;
    float advance_scaled = 0.0f;
    GlyphFormat format = GlyphFormat::A8;
};

// struct GammaLut {
//     std::array<uint8_t, 256> table{};

//     explicit GammaLut(float gamma = 1.4f) noexcept {
//         for (int i = 0; i < 256; ++i) {
//             float norm = static_cast<float>(i) / 255.0f;
//             float corrected = std::pow(norm, 1.0f / gamma);
//             table[i] = static_cast<uint8_t>(std::lround(corrected * 255.0f));
//         }
//     }

//     uint8_t operator[](uint8_t value) const noexcept { return table[value]; }
// } g_gamma_lut;

}  // namespace fl_font_raster