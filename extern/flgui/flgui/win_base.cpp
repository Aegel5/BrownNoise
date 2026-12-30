#include "win_base.h"
#include "context.h"
#include "flgui.h"

namespace flgui {

void BaseWnd::draw_2() {
    // ---- auto close
    if (m_close_on_focus_lost && !is_focused()) {
        closed = true;  // will be destroyed right after function exit.

        // can't do return because it avoid call is_close_request. todo: move to on_try_close arch?
        // return;
    }

    if (m_close_on_esc && try_consume_hk(Key::ESCAPE)) {
        closed = true;

        // return;
    }

    auto rect = get_wnd_rect();

    get_viewport()->bk_clear_scissor();  // clear scissor before fill color

    // FILL ALL RECT WITH COLOR
    if (is_full_screen) {
        canvas_clear(get_color(ClWindowBg));
    } else {
        canvas_color(rect, get_color(ClWindowBg), mtrs_wnd_corner_round());
    }

    auto brd = mtrs_wnd_border();
    if (brd > 0) {
        rect.shrink(brd);
    }

    area_push(rect, ScissorArea::exact);  // set global window area + scissor

    auto capt_rect = _draw_caption();
    if (brd > 0) {
        canvas_border(rect, brd, mtrs_wnd_corner_round());
    }

    // USER DRAWNING
    draw();

    // AFTER user drawing try to comsume mouse click to start moving!
    process_move(capt_rect);

    if (is_close_request()) {
        on_close();  // user can cancel closing
        if (is_close_request()) {
            // this is last window draw
            request_frame_delay_ms();  // todo - if this not the last event?
        }
    }
}

}  // namespace flgui