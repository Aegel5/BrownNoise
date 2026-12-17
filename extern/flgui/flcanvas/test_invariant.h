#include "flcanvas.h"

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

namespace flcanv {

// Компактный детерминированный CRC32 без внешних зависимостей
// static inline uint32_t calc_crc32(const uint32_t* data, size_t count) noexcept {
//     uint32_t crc = 0xFFFFFFFFu;
//     const auto* bytes = reinterpret_cast<const uint8_t*>(data);
//     const size_t total_bytes = count * sizeof(uint32_t);

//     for (size_t i = 0; i < total_bytes; ++i) {
//         crc ^= bytes[i];
//         for (int bit = 0; bit < 8; ++bit) {
//             const uint32_t mask = -(crc & 1u);
//             crc = (crc >> 1) ^ (0xEDB88320u & mask);
//         }
//     }
//     return ~crc;
// }

inline uint32_t RandomTest() {
    constexpr int W = 127;  // Нечётные размеры проверяют хвосты SIMD (1..3 px)
    constexpr int H = 97;

    FlCanvasPRGB canvas;
    canvas.recreate(W, H, W);
    canvas.clear_clipper();
    canvas.fill_all_opaque(0xFF181A20u);

    std::mt19937 rng(42);  // Фиксированный seed для повторяемости
    std::uniform_int_distribution<uint32_t> dist_u32(0, 0xFFFFFFFFu);
    std::uniform_int_distribution<int> dist_x(-20, W + 10);
    std::uniform_int_distribution<int> dist_y(-20, H + 10);
    std::uniform_int_distribution<int> dist_size(1, 55);
    std::uniform_int_distribution<int> dist_round(0, 16);
    std::uniform_int_distribution<int> dist_op(0, 6);

    // 1. Тестовая A8-маска (проверяет fast-path 0, 255 и полутона сглаживания)
    constexpr int GW = 19;
    constexpr int GH = 23;
    std::vector<uint8_t> glyph_mask(GW * GH, 0);
    for (int i = 0; i < GW * GH; ++i) {
        int r = i % 7;
        if (r == 0 || r == 1)
            glyph_mask[i] = 0;
        else if (r == 2 || r == 3)
            glyph_mask[i] = 255;
        else
            glyph_mask[i] = static_cast<uint8_t>(dist_u32(rng) & 0xFFu);
    }

    // 2. Тестовое PRGB32-изображение (строго валидный premultiplied alpha: R, G, B <= A)
    constexpr int IW = 21;
    constexpr int IH = 17;
    std::vector<uint32_t> prgb_img(IW * IH, 0);
    for (int i = 0; i < IW * IH; ++i) {
        uint32_t raw = dist_u32(rng);
        uint32_t a = (i % 5 == 0) ? 0u : ((i % 5 == 1) ? 255u : (raw >> 24));
        uint32_t r = ((raw >> 16) & 0xFFu) * a / 255u;
        uint32_t g = ((raw >> 8) & 0xFFu) * a / 255u;
        uint32_t b = (raw & 0xFFu) * a / 255u;
        prgb_img[i] = (a << 24) | (r << 16) | (g << 8) | b;
    }

    for (int step = 0; step < 600; ++step) {
        // Периодически меняем и сбрасываем область отсечения
        if (step % 30 == 0) {
            if (step % 90 == 0) {
                canvas.clear_clipper();
            } else {
                int cx0 = dist_x(rng);
                int cy0 = dist_y(rng);
                canvas.setup_clip_area(cx0, cy0, cx0 + dist_size(rng) + 15, cy0 + dist_size(rng) + 15);
            }
        }

        int x = dist_x(rng);
        int y = dist_y(rng);
        int x_end = x + dist_size(rng);
        int y_end = y + dist_size(rng);
        uint32_t color = dist_u32(rng);

        switch (dist_op(rng)) {
            case 0:  // Сплошной непрозрачный прямоугольник
                canvas.fill_rect_opaque(x, y, x_end, y_end, color | 0xFF000000u);
                break;

            case 1:  // Полупрозрачный прямоугольник
                canvas.fill_rect_blend(x, y, x_end, y_end, color);
                break;

            case 2:  // Прямоугольник с граничной альфой (0 или 255)
                color = (step & 1) ? (color | 0xFF000000u) : (color & 0x00FFFFFFu);
                canvas.fill_rect_blend(x, y, x_end, y_end, color);
                break;

            case 3:  // Глиф A8 с непрозрачным цветом
                canvas.fill_glyph_a8(glyph_mask.data(), GW, GW, GH, x, y, color | 0xFF000000u);
                break;

            case 4:  // Глиф A8 с полупрозрачным цветом
                canvas.fill_glyph_a8(glyph_mask.data(), GW, GW, GH, x, y, color);
                break;

            case 5:  // Блиттинг PRGB32-изображения
                canvas.fill_image_prgb(prgb_img.data(), IW, IH, x, y);
                break;

            case 6:  // Универсальный fill_color со случайным скруглением (включая 0)
                canvas.fill_color(x, y, x_end, y_end, color, dist_round(rng));
                break;
        }
    }

    // Если buffer не равен width * height (если вдруг есть выравнивание stride), считаем построчно
    uint32_t crc = 0xFFFFFFFFu;
    for (int row = 0; row < canvas.get_height(); ++row) {
        const auto* row_bytes = reinterpret_cast<const uint8_t*>(canvas.data() + static_cast<size_t>(row) * canvas.get_stride());
        const size_t row_len = static_cast<size_t>(canvas.get_width()) * sizeof(uint32_t);
        for (size_t i = 0; i < row_len; ++i) {
            crc ^= row_bytes[i];
            for (int bit = 0; bit < 8; ++bit) {
                const uint32_t mask = -(crc & 1u);
                crc = (crc >> 1) ^ (0xEDB88320u & mask);
            }
        }
    }

    return ~crc;
}
}  // namespace flcanv