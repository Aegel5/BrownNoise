#pragma once
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <numeric>

#include "math_structs.h"

namespace flgui {

    // Пока - без опций округления.
    
template <std::size_t N, bool need_round = false>
std::array<RectF, N + 1> layout_h_prc_last_wild(const RectF& rect, const float (&widths)[N], float space = 0) {
    std::array<RectF, N + 1> res{};

    // Общая ширина всех отступов между N + 1 элементами
    const float total_space = space * static_cast<float>(N);
    // Доступная ширина под сами элементы (защита от ухода в минус)
    const float avail_w = std::max(0.0f, rect.w - total_space);

    float cur_x = rect.x;
    float used_w = 0.0f;

    for (std::size_t i = 0; i < N; ++i) {
        // Если widths передаются в долях (0.0f..1.0f), умножаем на avail_w.
        // Если widths в процентах (0.0f..100.0f), замените (widths[i]) на (widths[i] * 0.01f)

        auto cur_w = avail_w * widths[i];
        if constexpr (need_round){
            cur_w = fl_round(avail_w * widths[i]);
        }
        const float w = std::max(0.0f, std::min(avail_w - used_w, cur_w));

        res[i] = RectF{ cur_x, rect.y, w, rect.h };

        cur_x += w + space;
        used_w += w;
    }

    // Последний элемент забирает всё, что осталось (без погрешностей float)
    const float last_w = std::max(0.0f, avail_w - used_w);
    res[N] = RectF{ cur_x, rect.y, last_w, rect.h };

    return res;
}

// template <std::size_t N>
// std::array<RectF, N + 1> layout_v_fixed_last_wild(RectF rect, const float (&widths)[N], float space = 0) {
//     return {};
// }


// TODO - ВЫПИЛИТЬ.
// inline RectF layout_padding(RectF rect, float padding){
//     rect.shrink(padding);
//     return rect;
// }
// inline RectF layout_padding(RectF rect, VecF padding){
//     rect.shrink(padding);
//     return rect;
// }


inline RectF layout_center_prc(const RectF& rect, VecF new_size_prc, bool need_round = true) {
    // Вычисляем итоговую ширину и высоту (new_size_prc задает финальный масштаб, например 0.8)
    float new_width = rect.w * new_size_prc.x;
    float new_height = rect.h * new_size_prc.y;
    // if(need_round){
    //     fl_round_ref(new_width);
    //     fl_round_ref(new_height);
    // }
    
    // Находим смещение, чтобы сжатие происходило ровно к центру
    float dx = (rect.w - new_width) / 2.0f;
    float dy = (rect.h - new_height) / 2.0f;

    // if(need_round){
    //     fl_round_ref(dx);
    //     fl_round_ref(dx);        
    // }
    
    // Возвращаем новый отцентрированный прямоугольник
    auto res = RectF{
        rect.x + dx,
        rect.y + dy,
        new_width,
        new_height
    };
    if(need_round){
        res = res.round_edges();
    }
    return res;
}

// template <std::size_t N>
// constexpr std::array<RectF, N + 1> layout_h_prc_one_wild(RectF rect, const float (&widths)[N], float padding = 0) {
//   // Проверяем, что padding целый
//     assert(padding == qfloor(padding) && "Padding must be an integer value!");

//     std::array<RectF, N> result{};
    
//     // 1. Вычисляем суммарный отступ между элементами
//     float total_padding = (N > 1) ? (static_cast<float>(N - 1) * padding) : 0.0f;
//     float available_width = rect.w - total_padding;
//     if (available_width < 0.0f) {
//         available_width = 0.0f; 
//     }

//     // 2. Считаем округленную ширину для фиксированных процентов
//     float allocated_width = 0.0f;
//     std::size_t wild_index = N; // N означает, что дикий элемент не найден

//     for (std::size_t i = 0; i < N; ++i) {
//         if (widths[i] == 0.0f) {
//             wild_index = i;
//         } else {
//             // Умножаем на доступную ширину и сразу округляем до целого пикселя
//             allocated_width += qround(widths[i] * available_width);
//         }
//     }

//     // 3. Вычисляем ширину для "дикого" элемента (остаток)
//     float wild_width = available_width - allocated_width;
//     if (wild_width < 0.0f) {
//         wild_width = 0.0f;
//     }

//     float current_x = rect.x; 
    
//     for (std::size_t i = 0; i < N; ++i) {
//         float current_w = 0.0f;
        
//         if (widths[i] == 0.0f) {
//             current_w = wild_width;
//         } else {
//             current_w = qround(widths[i] * available_width);
//         }

//         result[i] = RectF{ current_x, rect.y, current_w, rect.h };
        
//         // Сдвигаем X для следующего элемента (current_w и padding уже гарантированно целые)
//         current_x += current_w + padding;
//     }

//     return result;
// }

}  // namespace flgui