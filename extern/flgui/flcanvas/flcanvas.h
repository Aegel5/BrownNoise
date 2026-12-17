#pragma once

#include "round_corner.h"
#include "utils.h"

#include <emmintrin.h>  // SSE2
#include <tmmintrin.h>  // SSSE3
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#if defined(_MSC_VER)
#include <malloc.h>
#endif

namespace flcanv {

class FlCanvasPRGB {
    uint32_t* buffer = nullptr;
    int width = 0;
    int height = 0;
    int stride = 0;  // в пикселях
    bool owns_memory = false;

    // Область отсечения (scissor)
    int clip_x0 = 0;
    int clip_y0 = 0;
    int clip_x1 = 0;
    int clip_y1 = 0;

    FlCornerCache<false> fill_corner_cache;
    FlCornerCache<true> border_corner_cache;

    static void* alloc_aligned(size_t size) {
        if (size == 0)
            return nullptr;
#if defined(_MSC_VER)
        return _aligned_malloc(size, 16);
#else
        // Выравнивание по 16 байт для _mm_store_si128 / _mm_load_si128
        size_t aligned_size = (size + 15) & ~size_t(15);
        return std::aligned_alloc(16, aligned_size);
#endif
    }
    static void free_aligned(void* ptr) {
        if (!ptr)
            return;
#if defined(_MSC_VER)
        _aligned_free(ptr);
#else
        std::free(ptr);
#endif
    }

    void release() {
        if (owns_memory && buffer) {
            free_aligned(buffer);
        }
        buffer = nullptr;
        owns_memory = false;
    }
    static inline uint32_t argb_to_prgb(uint32_t argb) {
        uint32_t a = argb >> 24;
        if (a == 255)
            return argb;
        if (a == 0)
            return 0;

        uint32_t r = ((argb >> 16) & 0xFF) * a + 128;
        uint32_t g = ((argb >> 8) & 0xFF) * a + 128;
        uint32_t b = (argb & 0xFF) * a + 128;

        r = (r + (r >> 8)) >> 8;
        g = (g + (g >> 8)) >> 8;
        b = (b + (b >> 8)) >> 8;

        return (a << 24) | (r << 16) | (g << 8) | b;
    }

    // SSE-смешивание 4 пикселей PRGB поверх 4 пикселей dst:
    // Формула PRGB Over: out = src + dst * (255 - src.a) / 255
    static inline __m128i blend_4_pixels_sse(__m128i src, __m128i dst) {
        const __m128i zero = _mm_setzero_si128();
        const __m128i c255 = _mm_set1_epi16(255);
        const __m128i c128 = _mm_set1_epi16(128);

        // Маска SSSE3 для извлечения байта альфы каждого из 4 пикселей в 16-битные слоты
        // В little-endian пиксель лежит как [B, G, R, A] -> индексы альфы: 3, 7, 11, 15
        const __m128i alpha_mask_lo = _mm_setr_epi8(3, -1, 3, -1, 3, -1, 3, -1, 7, -1, 7, -1, 7, -1, 7, -1);
        const __m128i alpha_mask_hi = _mm_setr_epi8(11, -1, 11, -1, 11, -1, 11, -1, 15, -1, 15, -1, 15, -1, 15, -1);

        // Распаковываем dst из 8-bit в 16-bit (по 2 пикселя в регистр)
        __m128i dst_lo = _mm_unpacklo_epi8(dst, zero);
        __m128i dst_hi = _mm_unpackhi_epi8(dst, zero);

        // Вычисляем (255 - src.a) для каждого канала
        __m128i inv_a_lo = _mm_sub_epi16(c255, _mm_shuffle_epi8(src, alpha_mask_lo));
        __m128i inv_a_hi = _mm_sub_epi16(c255, _mm_shuffle_epi8(src, alpha_mask_hi));

        // dst * (255 - src.a) + 128
        dst_lo = _mm_add_epi16(_mm_mullo_epi16(dst_lo, inv_a_lo), c128);
        dst_hi = _mm_add_epi16(_mm_mullo_epi16(dst_hi, inv_a_hi), c128);

        // Точное деление на 255 без ветвлений: (x + (x >> 8)) >> 8
        dst_lo = _mm_srli_epi16(_mm_add_epi16(dst_lo, _mm_srli_epi16(dst_lo, 8)), 8);
        dst_hi = _mm_srli_epi16(_mm_add_epi16(dst_hi, _mm_srli_epi16(dst_hi, 8)), 8);

        // Упаковываем обратно в 8-bit с насыщением
        __m128i dst_scaled = _mm_packus_epi16(dst_lo, dst_hi);

        // Итоговое сложение src + scaled_dst (насыщение защищает от переполнения)
        return _mm_adds_epu8(src, dst_scaled);
    }

   public:
    FlCanvasPRGB() = default;
    ~FlCanvasPRGB() { release(); }

    uint32_t* data() const { return buffer; }
    int get_width() const { return width; }
    int get_height() const { return height; }
    int get_stride() const { return stride; }

    void recreate(int w, int h, int stride) {
        release();
        buffer = (uint32_t*)alloc_aligned(w * h*4);
        owns_memory = true;
        width = w;
        height = h;
        this->stride = stride;
        setup_clip_area(0, 0, w, h);
    }
    void recreate_from_exist(void* external_data, int w, int h, int stride) {
        release();
        buffer = static_cast<uint32_t*>(external_data);
        width = w;
        height = h;
        this->stride = stride;
        owns_memory = false;
        setup_clip_area(0, 0, w, h);
    }
    void clear_clipper() {
        clip_x0 = 0;
        clip_y0 = 0;
        clip_x1 = width;
        clip_y1 = height;
    }
    void setup_clip_area(int x, int y, int x_end, int y_end) {
        clip_x0 = std::max(0, std::min(x, width));
        clip_y0 = std::max(0, std::min(y, height));
        clip_x1 = std::max(clip_x0, std::min(x_end, width));
        clip_y1 = std::max(clip_y0, std::min(y_end, height));
    }

    // 1. Независимая функция для непрозрачной заливки (alpha == 255)

    void fill_rect_opaque(int x, int y, int x_end, int y_end, uint32_t opaque_prgb) noexcept {
        if (!buffer)
            return;

        const int dst_x0 = std::max(clip_x0, x);
        const int dst_y0 = std::max(clip_y0, y);
        const int dst_x1 = std::min(clip_x1, x_end);
        const int dst_y1 = std::min(clip_y1, y_end);

        if (dst_x0 >= dst_x1 || dst_y0 >= dst_y1)
            return;

        const int span_w = dst_x1 - dst_x0;
        const __m128i color4 = _mm_set1_epi32(static_cast<int>(opaque_prgb));

        uint32_t* row = buffer + static_cast<size_t>(dst_y0) * stride + dst_x0;

        for (int iy = dst_y0; iy < dst_y1; ++iy) {
            uint32_t* ptr = row;
            uint32_t* end = row + span_w;

            while (ptr + 16 <= end) {
                _mm_storeu_si128(reinterpret_cast<__m128i*>(ptr), color4);
                _mm_storeu_si128(reinterpret_cast<__m128i*>(ptr + 4), color4);
                _mm_storeu_si128(reinterpret_cast<__m128i*>(ptr + 8), color4);
                _mm_storeu_si128(reinterpret_cast<__m128i*>(ptr + 12), color4);
                ptr += 16;
            }
            while (ptr + 4 <= end) {
                _mm_storeu_si128(reinterpret_cast<__m128i*>(ptr), color4);
                ptr += 4;
            }
            while (ptr < end) {
                *ptr++ = opaque_prgb;
            }

            row += stride;
        }
    }

    void fill_all_opaque(uint32_t opaque_prgb) noexcept {
        const size_t total_pixels = static_cast<size_t>(width) * static_cast<size_t>(height);
        uint32_t* ptr = buffer;
        uint32_t* end = buffer + total_pixels;

        const __m128i color_vec = _mm_set1_epi32(static_cast<int>(opaque_prgb));

        // Основной цикл: заливаем по 16 пикселей (64 байта = 1 кэш-линия) за проход
        while (ptr + 16 <= end) {
            _mm_storeu_si128(reinterpret_cast<__m128i*>(ptr), color_vec);
            _mm_storeu_si128(reinterpret_cast<__m128i*>(ptr + 4), color_vec);
            _mm_storeu_si128(reinterpret_cast<__m128i*>(ptr + 8), color_vec);
            _mm_storeu_si128(reinterpret_cast<__m128i*>(ptr + 12), color_vec);
            ptr += 16;
        }

        // Добиваем блоками по 4 пикселя
        while (ptr + 4 <= end) {
            _mm_storeu_si128(reinterpret_cast<__m128i*>(ptr), color_vec);
            ptr += 4;
        }

        // Хвост (0..3 пикселя)
        while (ptr < end) {
            *ptr++ = opaque_prgb;
        }
    }

    // 2. Независимая функция для полупрозрачной заливки (PRGB Alpha Blending)
    void fill_rect_blend(int x, int y, int x_end, int y_end, uint32_t argb) {
        uint32_t a = argb >> 24;
        if (a == 0)
            return;

        int dst_x0 = std::max(clip_x0, x);
        int dst_y0 = std::max(clip_y0, y);
        int dst_x1 = std::min(clip_x1, x_end);
        int dst_y1 = std::min(clip_y1, y_end);

        if (dst_x0 >= dst_x1 || dst_y0 >= dst_y1)
            return;

        int span_w = dst_x1 - dst_x0;
        uint32_t prgb = argb_to_prgb(argb);
        uint16_t inv_a_scalar = static_cast<uint16_t>(255 - a);

        const __m128i src4 = _mm_set1_epi32(static_cast<int>(prgb));
        const __m128i inv_a8 = _mm_set1_epi16(static_cast<short>(inv_a_scalar));
        const __m128i zero = _mm_setzero_si128();
        const __m128i c128 = _mm_set1_epi16(128);

        for (int iy = dst_y0; iy < dst_y1; ++iy) {
            uint32_t* row = buffer + iy * stride + dst_x0;
            int ix = 0;

            for (; ix <= span_w - 4; ix += 4) {
                __m128i dst = _mm_loadu_si128(reinterpret_cast<const __m128i*>(row + ix));

                __m128i dst_lo = _mm_unpacklo_epi8(dst, zero);
                __m128i dst_hi = _mm_unpackhi_epi8(dst, zero);

                dst_lo = _mm_add_epi16(_mm_mullo_epi16(dst_lo, inv_a8), c128);
                dst_hi = _mm_add_epi16(_mm_mullo_epi16(dst_hi, inv_a8), c128);

                dst_lo = _mm_srli_epi16(_mm_add_epi16(dst_lo, _mm_srli_epi16(dst_lo, 8)), 8);
                dst_hi = _mm_srli_epi16(_mm_add_epi16(dst_hi, _mm_srli_epi16(dst_hi, 8)), 8);

                __m128i dst_scaled = _mm_packus_epi16(dst_lo, dst_hi);
                __m128i res = _mm_adds_epu8(src4, dst_scaled);

                _mm_storeu_si128(reinterpret_cast<__m128i*>(row + ix), res);
            }

            for (; ix < span_w; ++ix) {
                row[ix] = blend_1_pixel(prgb, row[ix]);
            }
        }
    }

    // Отрисовка изображения в формате PRGB32 (premultiplied 0xAARRGGBB) с альфа-смешиванием
    // Умножение 4 пикселей PRGB на постоянный цвет PRGB (tint): (src * tint + 128) / 255
    static inline __m128i modulate_4_pixels_sse(__m128i src, __m128i tint_lo, __m128i tint_hi) {
        const __m128i zero = _mm_setzero_si128();
        const __m128i c128 = _mm_set1_epi16(128);

        __m128i src_lo = _mm_unpacklo_epi8(src, zero);
        __m128i src_hi = _mm_unpackhi_epi8(src, zero);

        src_lo = _mm_add_epi16(_mm_mullo_epi16(src_lo, tint_lo), c128);
        src_hi = _mm_add_epi16(_mm_mullo_epi16(src_hi, tint_hi), c128);

        src_lo = _mm_srli_epi16(_mm_add_epi16(src_lo, _mm_srli_epi16(src_lo, 8)), 8);
        src_hi = _mm_srli_epi16(_mm_add_epi16(src_hi, _mm_srli_epi16(src_hi, 8)), 8);

        return _mm_packus_epi16(src_lo, src_hi);
    }

    // Скалярный фоллбэк для модуляции 1 пикселя PRGB на tint PRGB
    static inline uint32_t modulate_1_pixel(uint32_t src, uint32_t tint) {
        if (tint == 0xFFFFFFFFu || src == 0)
            return src;
        uint32_t res = 0;
        for (int shift = 0; shift < 32; shift += 8) {
            uint32_t sc = (src >> shift) & 0xFFu;
            uint32_t tc = (tint >> shift) & 0xFFu;
            uint32_t v = sc * tc + 128;
            v = (v + (v >> 8)) >> 8;
            res |= (v << shift);
        }
        return res;
    }

    // Отрисовка изображения PRGB32 с опциональной тонировкой argb (0xFFFFFFFF = без изменений)
    template <bool HasTint = false>
    void fill_image_prgb(const void* data, int w, int h, int x_pos, int y_pos, uint32_t argb = 0xFFFFFFFFu) {
        if (!buffer || !data || w <= 0 || h <= 0)
            return;

        // Отсечение (scissor)
        int dst_x0 = std::max(clip_x0, x_pos);
        int dst_y0 = std::max(clip_y0, y_pos);
        int dst_x1 = std::min(clip_x1, x_pos + w);
        int dst_y1 = std::min(clip_y1, y_pos + h);

        if (dst_x0 >= dst_x1 || dst_y0 >= dst_y1)
            return;

        int copy_w = dst_x1 - dst_x0;
        int src_x0 = dst_x0 - x_pos;
        int src_y0 = dst_y0 - y_pos;

        const uint32_t* src_base = static_cast<const uint32_t*>(data);

        uint32_t tint_prgb = 0xFFFFFFFFu;
        __m128i tint_lo = _mm_setzero_si128();
        __m128i tint_hi = _mm_setzero_si128();

        const __m128i zero = _mm_setzero_si128();
        const __m128i opaque_mask = _mm_set1_epi32(0xFF000000);
        const __m128i c255 = _mm_set1_epi16(255);
        const __m128i c128 = _mm_set1_epi16(128);

        if constexpr (HasTint) {
            tint_prgb = argb_to_prgb(argb);
            __m128i tint4 = _mm_set1_epi32(static_cast<int>(tint_prgb));
            tint_lo = _mm_unpacklo_epi8(tint4, zero);
            tint_hi = _mm_unpackhi_epi8(tint4, zero);
        }

        const __m128i alpha_mask_lo = _mm_setr_epi8(3, -1, 3, -1, 3, -1, 3, -1, 7, -1, 7, -1, 7, -1, 7, -1);
        const __m128i alpha_mask_hi = _mm_setr_epi8(11, -1, 11, -1, 11, -1, 11, -1, 15, -1, 15, -1, 15, -1, 15, -1);

        for (int y = dst_y0; y < dst_y1; ++y) {
            const uint32_t* src_row = src_base + (src_y0 + (y - dst_y0)) * w + src_x0;
            uint32_t* dst_row = buffer + y * stride + dst_x0;

            int x = 0;
            for (; x <= copy_w - 4; x += 4) {
                __m128i src = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src_row + x));

                if (_mm_movemask_epi8(_mm_cmpeq_epi32(src, zero)) == 0xFFFF) {
                    continue;
                }

                if constexpr (HasTint) {
                    src = modulate_4_pixels_sse(src, tint_lo, tint_hi);
                }

                __m128i alpha_only = _mm_and_si128(src, opaque_mask);
                if (_mm_movemask_epi8(_mm_cmpeq_epi32(alpha_only, opaque_mask)) == 0xFFFF) {
                    _mm_storeu_si128(reinterpret_cast<__m128i*>(dst_row + x), src);
                    continue;
                }

                __m128i dst = _mm_loadu_si128(reinterpret_cast<const __m128i*>(dst_row + x));

                __m128i dst_lo = _mm_unpacklo_epi8(dst, zero);
                __m128i dst_hi = _mm_unpackhi_epi8(dst, zero);

                __m128i inv_a_lo = _mm_sub_epi16(c255, _mm_shuffle_epi8(src, alpha_mask_lo));
                __m128i inv_a_hi = _mm_sub_epi16(c255, _mm_shuffle_epi8(src, alpha_mask_hi));

                dst_lo = _mm_add_epi16(_mm_mullo_epi16(dst_lo, inv_a_lo), c128);
                dst_hi = _mm_add_epi16(_mm_mullo_epi16(dst_hi, inv_a_hi), c128);

                dst_lo = _mm_srli_epi16(_mm_add_epi16(dst_lo, _mm_srli_epi16(dst_lo, 8)), 8);
                dst_hi = _mm_srli_epi16(_mm_add_epi16(dst_hi, _mm_srli_epi16(dst_hi, 8)), 8);

                __m128i dst_scaled = _mm_packus_epi16(dst_lo, dst_hi);
                __m128i res = _mm_adds_epu8(src, dst_scaled);

                _mm_storeu_si128(reinterpret_cast<__m128i*>(dst_row + x), res);
            }

            for (; x < copy_w; ++x) {
                uint32_t s = src_row[x];
                if constexpr (HasTint) {
                    s = modulate_1_pixel(s, tint_prgb);
                }
                dst_row[x] = blend_1_pixel(s, dst_row[x]);
            }
        }
    }

    // Общая диспетчерская функция
    void fill_color(int x, int y, int x_end, int y_end, uint32_t argb, int rounding = 0) {  // 0xAARRGGBB
        uint32_t a = argb >> 24;
        if (a == 0)
            return;

        int w = x_end - x;
        int h = y_end - y;
        if (w <= 0 || h <= 0)
            return;

        // 1. Прямой путь без скругления
        if (rounding <= 0) {
            if (a == 255)
                fill_rect_opaque(x, y, x_end, y_end, argb);
            else
                fill_rect_blend(x, y, x_end, y_end, argb);
            return;
        }

        // Ограничиваем радиус половиной меньшей стороны прямоугольника
        int r = std::min({rounding, w / 2, h / 2});

        auto draw_rect = [this, argb, a](int rx0, int ry0, int rx1, int ry1) {
            if (rx0 >= rx1 || ry0 >= ry1)
                return;
            if (a == 255)
                fill_rect_opaque(rx0, ry0, rx1, ry1, argb);
            else
                fill_rect_blend(rx0, ry0, rx1, ry1, argb);
        };

        // 2. Рисуем 3 непересекающихся прямоугольника (центральный столб + левое/правое уши)
        draw_rect(x + r, y, x_end - r, y_end);
        draw_rect(x, y + r, x + r, y_end - r);
        draw_rect(x_end - r, y + r, x_end, y_end - r);

        // 3. Четыре скруглённых угла рамки из кэша
        const FlRoundCorners_A8* corners = fill_corner_cache.get_corner_images(r);
        if (corners) {
            fill_glyph_a8_w_stride(corners->tl(), r, r, x, y, argb);                  // Top-Left
            fill_glyph_a8_w_stride(corners->tr(), r, r, x_end - r, y, argb);          // Top-Right
            fill_glyph_a8_w_stride(corners->bl(), r, r, x, y_end - r, argb);          // Bottom-Left
            fill_glyph_a8_w_stride(corners->br(), r, r, x_end - r, y_end - r, argb);  // Bottom-Right
        }
    }
    void fill_color_corners_v(int x, int y, int x_end, int y_end, uint32_t argb, int r_top, int r_bot) {  // 0xAARRGGBB
        uint32_t a = argb >> 24;
        if (a == 0)
            return;

        int w = x_end - x;
        int h = y_end - y;
        if (w <= 0 || h <= 0)
            return;

        r_top = std::max(0, r_top);
        r_bot = std::max(0, r_bot);

        // 1. Прямой путь без скругления
        if ((r_top | r_bot) == 0) {
            if (a == 255)
                fill_rect_opaque(x, y, x_end, y_end, argb);
            else
                fill_rect_blend(x, y, x_end, y_end, argb);
            return;
        }

        // 2. Ограничиваем радиусы: каждый <= w / 2, а их сумма <= h
        int half_w = w / 2;
        r_top = std::min(r_top, half_w);
        r_bot = std::min(r_bot, half_w);

        if (r_top + r_bot > h) {
            float scale = float(h) / (r_top + r_bot);
            r_top = int(r_top * scale);
            r_bot = int(r_bot * scale);
        }

        auto draw_rect = [this, argb, a](int rx0, int ry0, int rx1, int ry1) {
            if (rx0 >= rx1 || ry0 >= ry1)
                return;
            if (a == 255)
                fill_rect_opaque(rx0, ry0, rx1, ry1, argb);
            else
                fill_rect_blend(rx0, ry0, rx1, ry1, argb);
        };

        // 3. Рисуем 3 непересекающиеся горизонтальные полосы
        draw_rect(x + r_top, y, x_end - r_top, y + r_top);          // Верхняя полоса между углами
        draw_rect(x, y + r_top, x_end, y_end - r_bot);              // Центральная часть на всю ширину
        draw_rect(x + r_bot, y_end - r_bot, x_end - r_bot, y_end);  // Нижняя полоса между углами

        // 4. Верхние и нижние скруглённые углы из кэша
        if (r_top > 0) {
            if (const FlRoundCorners_A8* c = fill_corner_cache.get_corner_images(r_top)) {
                fill_glyph_a8_w_stride(c->tl(), r_top, r_top, x, y, argb);
                fill_glyph_a8_w_stride(c->tr(), r_top, r_top, x_end - r_top, y, argb);
            }
        }

        if (r_bot > 0) {
            if (const FlRoundCorners_A8* c = fill_corner_cache.get_corner_images(r_bot)) {
                fill_glyph_a8_w_stride(c->bl(), r_bot, r_bot, x, y_end - r_bot, argb);
                fill_glyph_a8_w_stride(c->br(), r_bot, r_bot, x_end - r_bot, y_end - r_bot, argb);
            }
        }
    }

    // Скалярный фоллбэк для 1 пикселя A8-маски поверх dst PRGB32
    static inline uint32_t blend_1_pixel_a8(uint8_t coverage, uint32_t color_prgb, uint32_t dst) {
        if (coverage == 0)
            return dst;

        // Умножаем цвет текста PRGB на покрытие глифа (coverage / 255)
        uint32_t rb = (((color_prgb & 0x00FF00FFu) * coverage) + 0x00800080u);
        rb = ((rb + ((rb >> 8) & 0x00FF00FFu)) >> 8) & 0x00FF00FFu;

        uint32_t ag = ((((color_prgb >> 8) & 0x00FF00FFu) * coverage) + 0x00800080u);
        ag = (ag + ((ag >> 8) & 0x00FF00FFu)) & 0xFF00FF00u;

        uint32_t src = rb | ag;
        return blend_1_pixel(src, dst);
    }

    // Отрисовка одноканального A8-глифа (или саб-региона из A8-атласа) заданным цветом argb
    void fill_glyph_a8(const uint8_t* mask_data, int src_stride, int w, int h, int x_pos, int y_pos, uint32_t argb) noexcept {
        // if (!buffer || !mask_data || w <= 0 || h <= 0)
        //     return;

        const uint32_t text_a = argb >> 24;
        if (text_a == 0)
            return;

        const int dst_x0 = std::max(clip_x0, x_pos);
        const int dst_y0 = std::max(clip_y0, y_pos);
        const int dst_x1 = std::min(clip_x1, x_pos + w);
        const int dst_y1 = std::min(clip_y1, y_pos + h);

        if (dst_x0 >= dst_x1 || dst_y0 >= dst_y1)
            return;

        const int copy_w = dst_x1 - dst_x0;
        const int src_x0 = dst_x0 - x_pos;
        const int src_y0 = dst_y0 - y_pos;

        const uint32_t color_prgb = argb_to_prgb(argb);

        const __m128i zero = _mm_setzero_si128();
        const __m128i c128 = _mm_set1_epi16(128);
        const __m128i c255 = _mm_set1_epi16(255);
        const __m128i color4 = _mm_set1_epi32(static_cast<int>(color_prgb));
        const __m128i color_lo = _mm_unpacklo_epi8(color4, zero);
        const __m128i color_hi = _mm_unpackhi_epi8(color4, zero);

        // Маски SSSE3 для раскладки 4 байт покрытия [m0, m1, m2, m3] в 16-битные слоты
        const __m128i cov_mask_lo = _mm_setr_epi8(0, -1, 0, -1, 0, -1, 0, -1, 1, -1, 1, -1, 1, -1, 1, -1);
        const __m128i cov_mask_hi = _mm_setr_epi8(2, -1, 2, -1, 2, -1, 2, -1, 3, -1, 3, -1, 3, -1, 3, -1);

        // Маски SSSE3 для раскладки альфа-канала (каждый 4-й байт: 3, 7, 11, 15) для вычисления inv_a
        const __m128i alpha_mask_lo = _mm_setr_epi8(3, -1, 3, -1, 3, -1, 3, -1, 7, -1, 7, -1, 7, -1, 7, -1);
        const __m128i alpha_mask_hi = _mm_setr_epi8(11, -1, 11, -1, 11, -1, 11, -1, 15, -1, 15, -1, 15, -1, 15, -1);

        const uint8_t* src_row = mask_data + static_cast<size_t>(src_y0) * src_stride + src_x0;
        uint32_t* dst_row = buffer + static_cast<size_t>(dst_y0) * stride + dst_x0;
        const int rows = dst_y1 - dst_y0;

        for (int row = 0; row < rows; ++row) {
            int x = 0;

            for (; x <= copy_w - 4; x += 4) {
                uint32_t mask4;
                std::memcpy(&mask4, src_row + x, sizeof(uint32_t));

                if (mask4 == 0) {
                    continue;
                }

                if (mask4 == 0xFFFFFFFFu && text_a == 255) {
                    _mm_storeu_si128(reinterpret_cast<__m128i*>(dst_row + x), color4);
                    continue;
                }

                const __m128i m_vec = _mm_cvtsi32_si128(static_cast<int>(mask4));
                const __m128i cov_lo = _mm_shuffle_epi8(m_vec, cov_mask_lo);
                const __m128i cov_hi = _mm_shuffle_epi8(m_vec, cov_mask_hi);

                // src = round(color_prgb * cov / 255) — оставляем в 16 битах без лишней упаковки
                __m128i src_lo = _mm_add_epi16(_mm_mullo_epi16(color_lo, cov_lo), c128);
                __m128i src_hi = _mm_add_epi16(_mm_mullo_epi16(color_hi, cov_hi), c128);
                src_lo = _mm_srli_epi16(_mm_add_epi16(src_lo, _mm_srli_epi16(src_lo, 8)), 8);
                src_hi = _mm_srli_epi16(_mm_add_epi16(src_hi, _mm_srli_epi16(src_hi, 8)), 8);

                // Получаем inv_a = 255 - src.a (упаковываем только для быстрого шаффла альфы)
                const __m128i src_8 = _mm_packus_epi16(src_lo, src_hi);
                const __m128i inv_a_lo = _mm_sub_epi16(c255, _mm_shuffle_epi8(src_8, alpha_mask_lo));
                const __m128i inv_a_hi = _mm_sub_epi16(c255, _mm_shuffle_epi8(src_8, alpha_mask_hi));

                // Смешиваем с фоном напрямую в 16 битах: dst = round(dst * inv_a / 255)
                const __m128i dst = _mm_loadu_si128(reinterpret_cast<const __m128i*>(dst_row + x));
                __m128i dst_lo = _mm_add_epi16(_mm_mullo_epi16(_mm_unpacklo_epi8(dst, zero), inv_a_lo), c128);
                __m128i dst_hi = _mm_add_epi16(_mm_mullo_epi16(_mm_unpackhi_epi8(dst, zero), inv_a_hi), c128);
                dst_lo = _mm_srli_epi16(_mm_add_epi16(dst_lo, _mm_srli_epi16(dst_lo, 8)), 8);
                dst_hi = _mm_srli_epi16(_mm_add_epi16(dst_hi, _mm_srli_epi16(dst_hi, 8)), 8);

                const __m128i dst_scaled = _mm_packus_epi16(dst_lo, dst_hi);
                const __m128i res = _mm_adds_epu8(src_8, dst_scaled);

                _mm_storeu_si128(reinterpret_cast<__m128i*>(dst_row + x), res);
            }

            for (; x < copy_w; ++x) {
                dst_row[x] = blend_1_pixel_a8(src_row[x], color_prgb, dst_row[x]);
            }

            src_row += src_stride;
            dst_row += stride;
        }
    }

    void fill_glyph_a8_w_stride(const uint8_t* mask_data, int w, int h, int x_pos, int y_pos, uint32_t argb) {
        fill_glyph_a8(mask_data, w, w, h, x_pos, y_pos, argb);
    }
    void draw_round_border(int x, int y, int x_end, int y_end, uint32_t argb, int border_size = 1, int rounding = 0) {
        uint32_t a = argb >> 24;
        if (a == 0 || border_size <= 0)
            return;

        int w = x_end - x;
        int h = y_end - y;
        if (w <= 0 || h <= 0)
            return;

        // Если толщина рамки перекрывает половину ширины или высоты — это сплошная заливка
        if (border_size * 2 >= w || border_size * 2 >= h) {
            fill_color(x, y, x_end, y_end, argb, rounding);
            return;
        }

        auto draw_rect = [this, argb, a](int rx0, int ry0, int rx1, int ry1) {
            if (rx0 >= rx1 || ry0 >= ry1)
                return;
            if (a == 255)
                fill_rect_opaque(rx0, ry0, rx1, ry1, argb);
            else
                fill_rect_blend(rx0, ry0, rx1, ry1, argb);
        };

        // 1. Обычная прямоугольная рамка без скругления (4 непересекающиеся полосы)
        if (rounding <= 0) {
            draw_rect(x, y, x_end, y + border_size);                                      // Верх
            draw_rect(x, y_end - border_size, x_end, y_end);                              // Низ
            draw_rect(x, y + border_size, x + border_size, y_end - border_size);          // Лево
            draw_rect(x_end - border_size, y + border_size, x_end, y_end - border_size);  // Право
            return;
        }

        // Ограничиваем радиус половиной меньшей стороны
        int r = std::min({rounding, w / 2, h / 2});

        // 2. Четыре прямых отрезка рамки между скруглёнными углами
        draw_rect(x + r, y, x_end - r, y + border_size);          // Верхняя грань
        draw_rect(x + r, y_end - border_size, x_end - r, y_end);  // Нижняя грань
        draw_rect(x, y + r, x + border_size, y_end - r);          // Левая грань
        draw_rect(x_end - border_size, y + r, x_end, y_end - r);  // Правая грань

        // 3. Четыре скруглённых угла рамки из кэша
        const FlRoundCorners_A8* corners = fill_corner_cache.get_corner_images(r, border_size);
        if (corners) {
            fill_glyph_a8(corners->tl(), r, r, r, x, y, argb);                  // Top-Left
            fill_glyph_a8(corners->tr(), r, r, r, x_end - r, y, argb);          // Top-Right
            fill_glyph_a8(corners->bl(), r, r, r, x, y_end - r, argb);          // Bottom-Left
            fill_glyph_a8(corners->br(), r, r, r, x_end - r, y_end - r, argb);  // Bottom-Right
        }
    }
    void fill_line_h(int x, int y, int width, int border_width, uint32_t color) {  // 0xAARRGGBB
        if (width <= 0 || border_width <= 0)
            return;

        uint32_t a = color >> 24;
        if (a == 255) {
            fill_rect_opaque(x, y, x + width, y + border_width, color);
        } else if (a > 0) {
            fill_rect_blend(x, y, x + width, y + border_width, color);
        }
    }
    void fill_line_v(int x, int y, int height, int border_width, uint32_t color) {  // 0xAARRGGBB
        if (height <= 0 || border_width <= 0)
            return;

        uint32_t a = color >> 24;
        if (a == 255) {
            fill_rect_opaque(x, y, x + border_width, y + height, color);
        } else if (a > 0) {
            fill_rect_blend(x, y, x + border_width, y + height, color);
        }
    }
};
}  // namespace flcanv