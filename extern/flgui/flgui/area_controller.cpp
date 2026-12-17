#include "area_controller.h"
#include "context.h"
#include "viewport.h"

namespace flgui {
namespace detail {
RectF Area::get_avail() {
    RectF res;
    if (!request_same) {
        res.set_pos_x(area.x);
        res.set_pos_y(y_next);
        res.set_width(area.w);
    } else {
        res.y = y_same;
        if (request_same == 1) {
            res.x = area.x + x_sm_lr;
            res.w = std::max(0.0f, area.w - x_sm_lr);
        } else {
            res.x = area.x;
            res.w = std::max(0.0f, area.w - x_sm_rl);
        }
    }
    res.set_ymax_checked(area.ymax());
    return res;
}
void Area::init(RectF rect) {
    area = rect;
    request_same = 0;
    y_same = y_next = area.y;
    x_sm_rl = x_sm_lr = 0;
}

RectF Area::acquire_rect(VecF size) {
    RectF res;

    if (!request_same) {
        res.set_pos_x(area.x);
        y_same = y_next;
        res.set_pos_y(y_next);
        y_next += size.y;
        x_sm_lr = size.x;
        x_sm_rl = 0;
    } else {
        res.y = y_same;
        max2(y_next, y_same + size.y); // can inrease current row
        if (request_same == 1) {
            res.x = area.x + x_sm_lr;
            x_sm_lr += size.x;
        } else {
            res.x = area.xmax() - x_sm_rl - size.x;
            x_sm_rl += size.x;
        }
        request_same = 0;
    }

    res.set_size(size);

    auto vp = get_ctx()->_cur_vp;
    if (!vp->scis_is_active()) {
        if (!scissor.is_contains(res)) {
            vp->scis_set(scissor);
        }
    }

    return res;
}
// RectF Area::consume_space(VecF size) {
//     RectF res;

//     if (!request_same) {
//         res.set_pos_x(area.x);
//         y_same = y_next;
//         res.set_pos_y(y_next);
//         y_next += size.y;
//         x_sm_lr = size.x;
//         x_sm_rl = 0;
//     } else {
//         res.y = y_same;
//         if (request_same == 1) {
//             res.x = area.x + x_sm_lr;
//             x_sm_lr += size.x;
//         } else {
//             res.x = area.xmax() - x_sm_rl - size.x;
//             x_sm_rl += size.x;
//         }
//         request_same = 0;
//     }

//     res.set_size(size);
//     return res;
// }
// bool Area::request_draw_with_scissor(RectF& rect, bool pixel_snap) {

//     if (pixel_snap) {
//         rect.extend_to_integer();
//     }

//     auto res = scissor.intersect_mode(rect);
//     if (res == IntersectMode::FullyOut) {
//         return false;
//     }

//     if (res == IntersectMode::PartiallyIn) {
//         auto vp = get_ctx()->_cur_vp;
//         if (!vp->scis_is_active()) {
//             vp->scis_set(scissor);
//         }
//     }

//     return true;
// }
void AreaController::init_last(RectF rect, RectF scissRect, ScissorArea sciss) {

    // todo - scissRect must be box
    // work with logical sciss, rounding can do backend if it want.
    // scissRect.shrink_to_integer();

    get_ctx()->_cur_vp->scis_clear();  // clear old

    auto& a = last();
    a.init(rect);
    if (areas.empty() || sciss == ScissorArea::exact) {
        a.scissor = scissRect;
    } else if (sciss == ScissorArea::parent) {
        a.scissor = prev().scissor;
    } else {
        a.scissor = scissRect.intersect_with(prev().scissor);
    }
}
void AreaController::pop() {
    get_ctx()->_cur_vp->scis_clear();  // clear old
    areas.pop_back();
}
void AreaController::clear() {
    get_ctx()->_cur_vp->scis_clear();  // clear old
    areas.clear();
}
}  // namespace detail
}  // namespace flgui