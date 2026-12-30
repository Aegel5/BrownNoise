#include "area_controller.h"
#include "context.h"
#include "viewport.h"

namespace flgui {
namespace detail {

void AreaController::init_last(const RectF& rect, const RectF& scissRect, ScissorArea sciss) {
    auto& a = last();
    a.init(rect);
    if (areas.size() == 1 || sciss == ScissorArea::exact) {
        a.scissor = scissRect.to_boxf();
    } else if (sciss == ScissorArea::parent) {
        a.scissor = prev().scissor;
    } else {
        a.scissor = scissRect.to_boxf().intersect_with(prev().scissor);
    }

    get_ctx()->_cur_vp->bk_set_scissor(a.scissor);
}

void AreaController::pop() {
    areas.pop_back();

    assert(!areas.empty());

    // restore prev scissor. we always have some area, so not check empty.
    get_ctx()->_cur_vp->bk_set_scissor(areas.back().scissor);
}
void AreaController::clear() {
    areas.clear();
}
}  // namespace detail
}  // namespace flgui