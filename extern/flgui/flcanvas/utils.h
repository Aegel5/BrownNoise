#pragma once

#include <cstdint>
#include <cstdlib>

namespace flcanv {

inline uint32_t blend_1_pixel(uint32_t src, uint32_t dst) noexcept {
    const uint32_t a = src >> 24;
    if (a == 255) return src;
    if (a == 0)   return dst;

    const uint32_t inv_a = 255 - a;

    uint32_t rb = (((dst & 0x00FF00FF) * inv_a) + 0x00800080);
    rb = ((rb + ((rb >> 8) & 0x00FF00FF)) >> 8) & 0x00FF00FF;

    uint32_t ag = ((((dst >> 8) & 0x00FF00FF) * inv_a) + 0x00800080);
    ag = (ag + ((ag >> 8) & 0x00FF00FF)) & 0xFF00FF00;

    const uint32_t d_scaled = rb | ag;

// #ifndef NDEBUG
//     // Проверяем отсутствие переноса (overflow > 255) в каждом из 4 каналов
//     const uint32_t check_rb = (src & 0x00FF00FF) + (d_scaled & 0x00FF00FF);
//     const uint32_t check_ag = ((src >> 8) & 0x00FF00FF) + ((d_scaled >> 8) & 0x00FF00FF);
//     assert(((check_rb | check_ag) & 0xFF00FF00) == 0 && "PRGB channel overflow in blend_1_pixel");
// #endif

    return src + d_scaled;
}

// blend with protection

// static inline uint32_t blend_1_pixel_safe(uint32_t src, uint32_t dst) noexcept {
//     const uint32_t a = src >> 24;
//     if (a == 255) return src;
//     if (a == 0)   return dst;

//     const uint32_t inv_a = 255 - a;

//     uint32_t rb = (((dst & 0x00FF00FF) * inv_a) + 0x00800080);
//     rb = ((rb + ((rb >> 8) & 0x00FF00FF)) >> 8) & 0x00FF00FF;

//     uint32_t ag = ((((dst >> 8) & 0x00FF00FF) * inv_a) + 0x00800080);
//     ag = (ag + ((ag >> 8) & 0x00FF00FF)) & 0xFF00FF00;

//     // SWAR насыщающее сложение байтов (аналог _mm_adds_epu8)
//     const uint32_t d_scaled = rb | ag;
//     const uint32_t sum_lo = (src & 0x00FF00FF) + (d_scaled & 0x00FF00FF);
//     const uint32_t sum_hi = ((src >> 8) & 0x00FF00FF) + ((d_scaled >> 8) & 0x00FF00FF);

//     const uint32_t sat_lo = (sum_lo | (((sum_lo >> 8) & 0x00FF00FF) * 255)) & 0x00FF00FF;
//     const uint32_t sat_hi = (sum_hi | (((sum_hi >> 8) & 0x00FF00FF) * 255)) & 0x00FF00FF;

//     return sat_lo | (sat_hi << 8);
// }

}  // namespace flcanv