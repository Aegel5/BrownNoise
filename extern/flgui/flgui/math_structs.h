// -----------------
// This contains Rect, Vec, Color structs and usefull utils for them.
//
#pragma once

#include <emmintrin.h> // SSE2 (входит в SSSE3)
#include <tuple>

#include <algorithm>
#include <cmath>
#include <compare>
#include <cstring>

#include "base_def.h"

namespace flgui {

// ------------- VECF
struct VecF {
    float x = 0;
    float y = 0;
    auto operator<=>(const VecF&) const = default;
    VecF& operator+=(const VecF& other) {
        x += other.x;
        y += other.y;
        return *this;
    }
    VecF& operator-=(const VecF& other) {
        x -= other.x;
        y -= other.y;
        return *this;
    }    
    VecF operator-(const VecF& other) const { return {x - other.x, y - other.y}; }
    VecF operator+(const VecF& other) const { return {x + other.x, y + other.y}; }
    VecF mult(float scalar) const { return VecF{x * scalar, y * scalar}; }
    VecF& mult_assign(float scalar) {
        x *= scalar;
        y *= scalar;
        return *this;
    }
};
inline void FLYTT_GUI_ASSERT_NO_FRACTION(float v) {  // todo - rename
    FLYTT_GUI_ASSERT((float)(int)v == v);
}
inline void FLYTT_GUI_ASSERT_NO_FRACTION(VecF v) {
    FLYTT_GUI_ASSERT_NO_FRACTION(v.x);
    FLYTT_GUI_ASSERT_NO_FRACTION(v.y);
}

inline void FL_GUI_ASSERT_POS(float v) {
    FLYTT_GUI_ASSERT(v >= 0);
}

// ------------ FUNCS


[[nodiscard]] inline float fl_floor(float value) noexcept {
    return std::floor(value);
}

[[nodiscard]] inline float fl_ceil(float value) noexcept {
    return std::ceil(value);
}

[[nodiscard]] inline float fl_round(float value) noexcept {
    return std::floor(value + 0.5f); // correct for around zero
}

inline void fl_round_ref(float& value) noexcept {
    value = std::round(value);
}

inline void fl_round_ref(VecF& value) noexcept {
    fl_round_ref(value.x);
    fl_round_ref(value.y);
}

// ------ SSE2 funcs


inline int fl_round_to_int(float f) noexcept {
    return _mm_cvtss_si32(_mm_set_ss(f));
}


inline std::tuple<int, int, int, int> fl_round_4_to_int(float a, float b, float c, float d) noexcept {
    __m128 vec = _mm_set_ps(d, c, b, a);
    __m128i res = _mm_cvtps_epi32(vec);

    alignas(16) int tmp[4];
    _mm_store_si128(reinterpret_cast<__m128i*>(tmp), res);

    return {tmp[0], tmp[1], tmp[2], tmp[3]};
}

inline std::tuple<int, int, int, int> fl_round_4_to_int(const auto& val) noexcept {
    static_assert(sizeof(val) == 4 * sizeof(float), "Type must be 16 bytes (4 floats)");
    static_assert(std::is_trivially_copyable_v<std::remove_cvref_t<decltype(val)>>, "Type must be trivially copyable");

    float f[4];
    std::memcpy(f, &val, sizeof(f));

    __m128 vec = _mm_loadu_ps(f);
    __m128i res = _mm_cvtps_epi32(vec);

    alignas(16) int tmp[4];
    _mm_store_si128(reinterpret_cast<__m128i*>(tmp), res);

    return {tmp[0], tmp[1], tmp[2], tmp[3]};
}

inline std::tuple<int, int> fl_round_2_to_int(const auto& val) noexcept {
    static_assert(sizeof(val) == 2 * sizeof(float), "Type must be 8 bytes (2 floats)");
    static_assert(std::is_trivially_copyable_v<std::remove_cvref_t<decltype(val)>>, "Type must be trivially copyable");

    __m64 m64_val;
    std::memcpy(&m64_val, &val, sizeof(m64_val));

    __m128 vec = _mm_loadl_pi(_mm_setzero_ps(), &m64_val);
    __m128i res = _mm_cvtps_epi32(vec);

    int x = _mm_cvtsi128_si32(res);
    int y = _mm_cvtsi128_si32(_mm_shuffle_epi32(res, _MM_SHUFFLE(1, 1, 1, 1)));

    return {x, y};
}

// -----------------

inline bool min2(auto& v, auto v2) {
    if (v <= v2)
        return false;
    v = v2;
    return true;
}

inline bool max2(auto& v, auto v2) {
    if (v >= v2)
        return false;
    v = v2;
    return true;
}

inline void clamp2(auto& v, auto v1, auto v2) {
    v = std::clamp(v, v1, v2);
}

// --------- VECI

struct VecI {
    int x = 0;
    int y = 0;
    bool empty() { return x == 0 && y == 0; }
    VecF to_vecf() { return VecF{(float)x, (float)y}; }
    auto operator<=>(const VecI&) const = default;
};

// --------------- RectF

enum class IntersectMode { FullyOut = 0, FullyIn = 1, PartiallyIn = 2 };

class RectI {
   public:
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

struct BoxF;

class RectF {
   public:
    float x = 0;
    float y = 0;
    float w = 0;
    float h = 0;

    RectF(float a, float b, float c, float d) : x(a), y(b), w(c), h(d) {}

   public:
    // -------- constructors

    RectF() = default;
    RectF(VecF pos, VecF size) {
        x = pos.x;
        y = pos.y;
        w = size.x;
        h = size.y;
    }
    inline static RectF from_start_end(float x, float y, float xend, float yend) { return RectF(x, y, xend - x, yend - y); }
    // inline static RectF from_w_h(float x, float y, float w, float h) { return RectF(x, y, w, h); }

    // --------- GET 6 CHARS

    float x_end() const { return x + w; }  // not including
    float y_end() const { return y + h; }  // not including

    // ----------- SET X, Y, MOVE, RAW
    void move_x_delt(float v) { x += v; }
    void move_y_delt(float v) { y += v; }
    void set_pos_x(float v) { x = v; }
    void set_pos_y(float v) { y = v; }
    void set_pos_x_raw(float v) {
        auto delt = x - v;
        x = v;
        w += delt;
    }
    void set_pos_y_raw(float v) {
        auto delt = y - v;
        y = v;
        h += delt;
    }
    void set_x_and_w(float x, float w) {
        x = x;
        w = w;
    }

    // ------------- SET H,W,MINX,MAXX

    void set_height(float v) { h = v; }
    void set_width(float v) { w = v; }
    void set_y_end_checked(float v) {
        if (v <= y)
            h = 0;
        else
            h = v - y;
    }
    void set_height_check(float v) { h = v < 0 ? 0.0f : v; }

    //  ----------- SIZE, POS
    void set_pos(VecF sz) {
        x = sz.x;
        y = sz.y;
    }
    VecF get_size() const { return {w, h}; }
    void set_size(VecF sz) {
        w = sz.x;
        h = sz.y;
    }
    VecF get_pos() const { return {x, y}; }

    // -------------- UTILS

    auto operator<=>(const RectF&) const = default;

    bool is_contains(VecF pos) const { return pos.x >= x && pos.x < x_end() && pos.y >= y && pos.y < y_end(); }
    bool is_contains(RectF inner_rect) const {
        return inner_rect.x >= x && inner_rect.y >= y && inner_rect.x_end() <= x_end() && inner_rect.y_end() <= y_end();
    }

    inline RectF intersect_with(const RectF& b) noexcept {
        float res_x = std::max(x, b.x);
        float res_y = std::max(y, b.y);

        float res_right = std::min(x_end(), b.x_end());
        float res_bottom = std::min(y_end(), b.y_end());

        return from_start_end(res_x, res_y, res_right, res_bottom);
    }
    void shrink_x(float v) {
        x += v;
        w -= v * 2;
    }
    void shrink_y(float v) {
        y += v;
        h -= v * 2;
    }
    void shrink_checked(float v) {
        shrink_x(v);
        shrink_y(v);
        check_fix_w();
        check_fix_h();
    }
    void shrink(float v) {
        shrink_x(v);
        shrink_y(v);
    }
    void shrink(VecF v) {
        shrink_x(v.x);
        shrink_y(v.y);
    }
    [[nodiscard]] RectF shrink2(VecF v) {
        RectF res = *this;
        res.shrink(v);
        return res;
    }
    [[nodiscard]] RectF shrink2(float v) {
        RectF res = *this;
        res.shrink(v);
        return res;
    }
    void shrink_checked(VecF v) {
        shrink(v);
        check_fix_w();
        check_fix_h();
    }

    void extend_to_integer() {
        const float right = x + w;
        const float bottom = y + h;

        // Левый и верхний край сдвигаем наружу (влево/вверх -> floor)
        const float new_x = std::floor(x);
        const float new_y = std::floor(y);

        // Правый и нижний край сдвигаем наружу (вправо/вниз -> ceil)
        const float new_right = std::ceil(right);
        const float new_bottom = std::ceil(bottom);

        x = new_x;
        y = new_y;
        w = new_right - new_x;
        h = new_bottom - new_y;
    }

    void shrink_to_integer() {
        const float right = x + w;
        const float bottom = y + h;

        // Левый и верхний край сдвигаем внутрь (вправо/вниз -> ceil)
        const float new_x = std::ceil(x);
        const float new_y = std::ceil(y);

        // Правый и нижний край сдвигаем внутрь (влево/вверх -> floor)
        const float new_right = std::floor(right);
        const float new_bottom = std::floor(bottom);

        x = new_x;
        y = new_y;
        // Если прямоугольник был меньше 1 пикселя, границы могли пересечься (new_right < new_x)
        w = std::max(0.0f, new_right - new_x);
        h = std::max(0.0f, new_bottom - new_y);
    }

    [[nodiscard]] constexpr IntersectMode intersect_mode(const RectF& inner) const noexcept {
        // Вычисляем все 4 границы (независимые сложения для конвейера CPU)
        const float r1 = x + w;
        const float b1 = y + h;
        const float r2 = inner.x + inner.w;
        const float b2 = inner.y + inner.h;

        // Находим область пересечения (компилируется в инструкции minss / maxss)
        const float ix = std::max(x, inner.x);
        const float iy = std::max(y, inner.y);
        const float ir = std::min(r1, r2);
        const float ib = std::min(b1, b2);

        // Если область пересечения вырождена (включая случаи, когда исходные w <= 0 или inner.w <= 0)
        // Побитовое | вместо логического || убирает условные переходы
        if ((ix >= ir) | (iy >= ib)) {
            return IntersectMode::FullyOut;
        }

        // Если область пересечения совпала с inner, значит он вошел целиком.
        // Иначе — частичное пересечение. (Компилируется в cmov / setcc без прыжков)
        const bool is_fully_in = (ix == inner.x) & (iy == inner.y) & (ir == r2) & (ib == b2);
        return is_fully_in ? IntersectMode::FullyIn : IntersectMode::PartiallyIn;
    }

    // ---------- correctness check
    void check_fix_w() { max2(w, 0.0f); }
    void check_fix_h() { max2(h, 0.0f); }

    [[nodiscard]] inline RectF round_edges() {
        const float x0 = fl_round(x);
        const float y0 = fl_round(y);
        const float x1 = fl_round(x_end());
        const float y1 = fl_round(y_end());

        return RectF{x0, y0, std::max(0.0f, x1 - x0), std::max(0.0f, y1 - y0)};
    }

    constexpr BoxF to_boxf() const noexcept;
};

struct BoxF {
    float x{};
    float y{};
    float x_end{};  // not including
    float y_end{};  // not including
    bool is_contains(const RectF& inner_rect) const {
        return inner_rect.x >= x && inner_rect.y >= y && inner_rect.x_end() <= x_end && inner_rect.y_end() <= y_end;
    }
    void clear() { *this = {}; }
    constexpr BoxF intersect_with(const BoxF& b) const noexcept {
        return BoxF{
            std::max(x, b.x),
            std::max(y, b.y),
            std::min(x_end, b.x_end),
            std::min(y_end, b.y_end)
        };
    }
};

constexpr BoxF RectF::to_boxf() const noexcept {
    return BoxF{x, y, x + w, y + h};
}

inline void FLYTT_GUI_ASSERT_NO_FRACTION(const RectF& v) {
    FLYTT_GUI_ASSERT_NO_FRACTION(v.x);
    FLYTT_GUI_ASSERT_NO_FRACTION(v.y);
    FLYTT_GUI_ASSERT_NO_FRACTION(v.w);
    FLYTT_GUI_ASSERT_NO_FRACTION(v.h);
}

#include <algorithm>
#include <compare>
#include <cstdint>

#include <algorithm>
#include <compare>
#include <cstdint>

class Color {  // 0xAARRGGBB
    uint32_t v{};

    static uint8_t float_to_u8(float f) {
        return static_cast<uint8_t>(std::clamp(f, 0.0f, 1.0f) * 255.0f + 0.5f);
    }

   public:
    uint8_t a8() const { return static_cast<uint8_t>((v >> 24) & 0xFF); }
    uint8_t r8() const { return static_cast<uint8_t>((v >> 16) & 0xFF); }
    uint8_t g8() const { return static_cast<uint8_t>((v >> 8) & 0xFF); }
    uint8_t b8() const { return static_cast<uint8_t>(v & 0xFF); }

    float a_float() const { return a8() / 255.0f; }
    float r_float() const { return r8() / 255.0f; }
    float g_float() const { return g8() / 255.0f; }
    float b_float() const { return b8() / 255.0f; }

    void set_a(uint8_t a) { 
        v = (v & 0x00FFFFFFu) | (static_cast<uint32_t>(a) << 24); 
    }
    void set_r(uint8_t r) {
         v = (v & 0xFF00FFFFu) | (static_cast<uint32_t>(r) << 16); 
        }
    void set_g(uint8_t g) { v = (v & 0xFFFF00FFu) | (static_cast<uint32_t>(g) << 8); }
    void set_b(uint8_t b) { v = (v & 0xFFFFFF00u) | static_cast<uint32_t>(b); }

    void set_a_float(float a) { set_a(float_to_u8(a)); }
    void set_r_float(float r) { set_r(float_to_u8(r)); }
    void set_g_float(float g) { set_g(float_to_u8(g)); }
    void set_b_float(float b) { set_b(float_to_u8(b)); }

    void add_a(int a) { set_a(static_cast<uint8_t>(std::clamp(static_cast<int>(a8()) + a, 0, 255))); }
    void add_r(int r) { set_r(static_cast<uint8_t>(std::clamp(static_cast<int>(r8()) + r, 0, 255))); }
    void add_g(int g) { set_g(static_cast<uint8_t>(std::clamp(static_cast<int>(g8()) + g, 0, 255))); }
    void add_b(int b) { set_b(static_cast<uint8_t>(std::clamp(static_cast<int>(b8()) + b, 0, 255))); }    

    bool is_invisible() const { return a8() == 0; }
    bool empty() const { return v == 0; }
    void set_invisible() { v &= 0x00FFFFFFu; }

    uint32_t to_argb32() const { return v; }

    auto operator<=>(const Color& c) const = default;

    constexpr static inline Color from_argb32(uint32_t argb) {
        Color c;
        c.v = argb;
        return c;
    }

    static Color from_channels(int r, int g, int b, int a = 255) {
        uint32_t ur = std::clamp(r, 0, 255);
        uint32_t ug = std::clamp(g, 0, 255);
        uint32_t ub = std::clamp(b, 0, 255);
        uint32_t ua = std::clamp(a, 0, 255);
        return from_argb32((ua << 24) | (ur << 16) | (ug << 8) | ub);
    }
    void adjust_brightness(float amount) {
        float factor = std::max(0.0f, 1.0f + amount);
        uint32_t r = std::clamp(static_cast<int>(r8() * factor + 0.5f), 0, 255);
        uint32_t g = std::clamp(static_cast<int>(g8() * factor + 0.5f), 0, 255);
        uint32_t b = std::clamp(static_cast<int>(b8() * factor + 0.5f), 0, 255);
        v = (v & 0xFF000000u) | (r << 16) | (g << 8) | b;
    }  
};




}  // namespace flgui