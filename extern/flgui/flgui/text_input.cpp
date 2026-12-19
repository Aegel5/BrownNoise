#include "text_input.h"
#include "flgui.h"

namespace flgui {

static size_t utf8_next_codepoint_len(std::string_view s, size_t pos) {
    if (pos >= s.size())
        return 0;

    unsigned char c = static_cast<unsigned char>(s[pos]);
    size_t len = 1;

    if ((c & 0x80) == 0)
        len = 1;  // 0xxxxxxx (ASCII)
    else if ((c & 0xE0) == 0xC0)
        len = 2;  // 110xxxxx
    else if ((c & 0xF0) == 0xE0)
        len = 3;  // 1110xxxx
    else if ((c & 0xF8) == 0xF0)
        len = 4;  // 11110xxx

    return std::min(len, s.size() - pos);
}

static std::size_t utf8_prev_codepoint_len(std::string_view s, std::size_t pos) {
    if (pos == 0 || s.empty())
        return 0;

    std::size_t len = 0;

    // Безопасно идем назад, не заходя за начало строки и не превышая 4 байт
    while (pos > 0 && len < 4) {
        --pos;
        unsigned char c = static_cast<unsigned char>(s[pos]);
        ++len;

        // Если это НАЧАЛЬНЫЙ байт (не 10xxxxxx), мы нашли начало символа
        if ((c & 0xC0) != 0x80) {
            if ((len == 1 && (c & 0x80) == 0) ||     // ASCII
                (len == 2 && (c & 0xE0) == 0xC0) ||  // 2-байт
                (len == 3 && (c & 0xF0) == 0xE0) ||  // 3-байт
                (len == 4 && (c & 0xF8) == 0xF0)) {  // 4-байт
                return len;
            }
            return 1;  // Структура UTF-8 нарушена — сдвигаем на 1 байт
        }
    }

    return 1;  // Дошли до начала строки без корректного стартового байта — сдвигаем на 1
}

static void cursor_hk(int& curs, std::string_view s) {
    if (try_consume_hk(Key::HOME)) {
        curs = 0;
    }

    if (try_consume_hk(Key::END)) {
        curs = s.size();
    }

    if (try_consume_hk(Key::RIGHT, true)) {
        curs += utf8_next_codepoint_len(s, curs);
    }

    if (try_consume_hk(Key::LEFT, true)) {
        curs -= utf8_prev_codepoint_len(s, curs);
    }
}

bool TextInput::draw(std::string& buf) {
    clamp2(cursorPos, 0, (int)buf.size());  // can be size()!

    auto x = std::max(area_avail().w, mtrs_widget_fr_h() * 4);

    RectF rect = area_acquire({x, mtrs_widget_fr_h()});
    rect.shrink(mtrs_widget_pad());

    bool res = false;
    if (is_focused()) {
        // request input
        get_ctx()->_cur_vp->_impl_request_text_input();

        // PROCESS KEYS

        try_consume_text([&](std::string_view s) {
            buf.insert(cursorPos, s);
            cursorPos += s.size();
            res = true;
        });

        if (try_consume_hk(Key::V | Key::CTRL)) {
            auto s = get_backend()->bk_clipboard_get();
            buf.insert(cursorPos, s);
            cursorPos += s.size();
            res = true;
        }

        // if (try_consume_hk(Key::ESCAPE)) {
        //     unfocus();
        // }

        cursor_hk(cursorPos, buf);

        if (try_consume_hk(Key::BACKSPACE, true)) {
            if (cursorPos > 0) {
                res = true;
                auto to_del = utf8_prev_codepoint_len(buf, +cursorPos);
                buf.erase(cursorPos - to_del, to_del);
                cursorPos -= to_del;
            }
        }
        if (try_consume_hk(Key::DELETE, true)) {
            if (cursorPos < buf.size()) {
                res = true;
                auto to_del = utf8_next_codepoint_len(buf, cursorPos);
                buf.erase(cursorPos, to_del);
            }
        }
    }

    // -------------- MOUSE PROCESS

    if (is_mouse_inside(rect)) {
        // request change cursor
        get_ctx()->_mouse_cursor.request(MouseCursorType::Edit);
    }

    if (auto info = try_consume_mouse_click(rect, MouseKey::Left)) {  // frame rect with padding
        focus();
        // try to found cursor position
        auto x_delt = info->pos.x - rect.x;
        x_delt -= mtrs_widget_fr_pad().x;  // get coord relative to exact text rect
        cursorPos = get_ctx()->_cur_vp->bk_text_nearest_byte_offset_to_x(buf, x_delt);
        clamp2(cursorPos, 0, (int)buf.size());
    }

    // ---------- DRAW AT THE END OF PROCESS
    canvas_color_round_wdg(rect, get_color(ClInputBg));
    rect.shrink(mtrs_widget_fr_pad());
    canvas_text_draw(rect.get_pos(), buf);

    if (is_focused()) {
        // DRAW CURSOR
        rect.w = scale(2);
        auto pref = ((std::string_view)buf).substr(0, cursorPos);
        auto cursor_x = canvas_text_measure(pref).x;
        rect.x += cursor_x;
        canvas_color(rect, get_color(ClWndCaption));
    }

    return res;
}
bool TextInputMultiLine::draw() {
    bool res = false;
    auto row_height = mtrs_widget_h();

    scroller.process_hotkeys_selected(false);

    if (try_consume_hk(Key::HOME | Key::CTRL)) {  // todo - move to scroller by some flag?
        scroller.set_selected(0);
    }
    if (try_consume_hk(Key::END | Key::CTRL)) {
        scroller.set_selected(scroller.get_size() - 1);
    }

    auto [start, end] = scroller.begin(row_height);

    auto cursor_indx = scroller.get_selected();
    auto cursor_view = lines[cursor_indx].get();

    auto is_focus = is_focused();
    if (is_focus) {
        cursor_hk(cursorPos, cursor_view);
    }

    clamp2(cursorPos, 0, (int)cursor_view.size());  // can be size()!

    // ---------- DRAW AT THE END OF PROCESS
    auto area = scroller.get_virtual_area();
    area_acquire(area.get_size());  // acqure full area for scissors;
    auto start_pos = area.get_pos();

    if (stretch_height)
        max2(area.h, scroller.get_client_area().h);  // for background fill all rect.

    canvas_color_round_wdg(area, get_color(ClInputBg));  // write background once

    for (int row = start; row < end; row++) {
        auto cur_view = lines[row].get();
        auto pos = start_pos;
        pos.y += row * row_height;
        pos += mtrs_widget_pad();
        canvas_text_draw(pos, cur_view);

        if (is_focus && row == scroller.get_selected()) {
            // DRAW CURSOR
            RectF rect;
            rect.set_pos(pos);
            rect.w = scale(2);
            rect.h = mtrs_text_h();
            auto pref = cur_view.substr(0, cursorPos);
            auto cursor_x = canvas_text_measure(pref).x;
            rect.x += cursor_x;
            canvas_color(rect, get_color(ClWndCaption));
        }
    }

    scroller.end();

    return res;
}
void TextInputMultiLine::reset_string(std::string_view s, bool is_lazy) {
    lines.clear();

    if (s.empty()) {
        lines.emplace_back();
    } else {
        size_t start = 0;
        const size_t len = s.size();

        while (start <= len) {
            // Ищем ближайший символ переноса строки (\n или \r)
            size_t end = s.find_first_of("\r\n", start);

            if (end == std::string::npos) {
                // Добавляем остаток текста после последнего переноса (даже если он пустой)
                lines.push_back(LazyLine::create(s.substr(start), is_lazy));
                break;
            }

            // Сохраняем срез строки без \r и \n
            lines.push_back(LazyLine::create(s.substr(start, end - start), is_lazy));

            // Сдвигаем указатель: если встретили \r\n, перешагиваем сразу оба символа
            if (s[end] == '\r' && end + 1 < len && s[end + 1] == '\n') {
                start = end + 2;
            } else {
                start = end + 1;
            }
        }
    }

    scroller.reset_size(lines.size());
}
}  // namespace flgui