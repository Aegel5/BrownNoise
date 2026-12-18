#include "viewport.h"
#include "context.h"
#include "win_base.h"

namespace flgui {

ViewportBase::~ViewportBase() {}

void ViewportBase::setup_scale(float scale) {
    _impl_scaled_metrics.rescale_from_base(get_ctx()->base_metrics, scale);
}

void ViewportBase::_impl_start_frame() {
    is_requst_text_this_frame = false;
}
void ViewportBase::_impl_request_text_input() {
    is_requst_text_this_frame = true;

    if (!is_text_capture_active) {
        bk_text_input_start();
        is_text_capture_active = true;
    }
}
void ViewportBase::_impl_end_frame() {
    if (is_text_capture_active && !is_requst_text_this_frame) {
        bk_text_input_stop();
        is_text_capture_active = false;
    }
}
void ViewportBase::center_vp_on_main_monitor() {
    // 1. Получаем размер монитора (в вашей масштабированной сетке)
    auto monitor_sz = get_backend()->bk_get_main_monitor_working_size();
    if (monitor_sz.empty())
        return;

    // 2. Получаем текущий размер самого окна/вьюпорта
    // (подставьте ваш метод получения размера, например bk_get_vp_size() или аналогичный)
    auto window_sz = this->bk_get_viewport_size();

    // 3. Вычисляем координаты центра
    decltype(monitor_sz) center_pos;
    center_pos.x = (monitor_sz.x - window_sz.x) / 2;
    center_pos.y = (monitor_sz.y - window_sz.y) / 2;

    // 4. Устанавливаем новую позицию
    bk_set_vp_pos(center_pos);
}
// void ViewportBase::move_wnd_to_z_order_begin(const BaseWnd* w){
//     if (m_win_list.empty() || m_win_list.front().get() == w)
//         return;

//     auto it = std::find_if(m_win_list.begin() + 1, m_win_list.end(),
//                            [w](const BaseWndPtr& ptr) { return ptr.get() == w; });

//     if (it != m_win_list.end()) {
//         // Ставим найденный элемент (*it) в начало диапазона [begin, it + 1)
//         std::rotate(m_win_list.begin(), it, it + 1);
//     }
// }
// void ViewportBase::move_wnd_to_z_order_end(const BaseWnd* w) {
//     // if (m_win_list.back().get() == w)
//     //     return;
//     // 2. Поиск с конца вектора (активные окна обычно ближе к вершине Z-order)
//     // Используем индексы вместо reverse_iterator для максимально простого сдвига
//     for (size_t i = m_win_list.size() - 1; i > 0; --i) {
//         size_t idx = i - 1;
//         if (m_win_list[idx].get() == w) {
//             BaseWndPtr target = std::move(m_win_list[idx]);

//             // Сдвигаем хвост влево на 1 позицию через move
//             for (size_t j = idx; j < m_win_list.size() - 1; ++j) {
//                 m_win_list[j] = std::move(m_win_list[j + 1]);
//             }

//             m_win_list.back() = std::move(target);
//             return;
//         }
//     }
// }
void BackendBase::setup_as_current() {
    get_ctx()->_backend_impl = this;
}
}  // namespace flgui
