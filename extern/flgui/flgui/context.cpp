
#include "context.h"
#include "win_base.h"
#include "widgets.h"

namespace flgui {
namespace detail {
void CursorManager::apply() {
    if (requested_this_frame != current_active) {
        get_ctx()->_backend_impl->bk_set_mouse_cursor(requested_this_frame);
        current_active = requested_this_frame;
    }
}
}  // namespace detail
bool Context::is_cur_wnd_focused() const {
    return _cur_wnd->is_focused();
}
ViewportBase* Context::current_viewport() {
    if (_cur_wnd)
        return _cur_wnd->get_viewport();
    return _vp_list.list.back().get();
}

bool is_frame_draw_enabled() {
    return !get_ctx()->_is_frame_skip_draw_mode;
}
void set_frame_draw_enabled(bool v) {
    get_ctx()->_is_frame_skip_draw_mode = !v;
}

bool is_rounding_layout() {
    return true;  // currently only one mode
}

bool WidgetFocusable::is_focused() const {
    return get_ctx()->_cur_wnd->wdg_is_focused(focus_id);
}
void WidgetFocusable::focus() {
    focus_id = get_ctx()->_cur_wnd->wdg_acquire_focus();
}
}  // namespace flgui