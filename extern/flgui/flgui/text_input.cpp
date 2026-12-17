#include "text_input.h"
#include "flgui.h"

namespace flgui {

static size_t utf8_next_codepoint_len(const char* s) {
    if (!s)
        return 0;

    unsigned char c = static_cast<unsigned char>(*s);

    if (c == 0)
        return 0;  // Конец строки
    if ((c & 0x80) == 0)
        return 1;  // 0xxxxxxx (ASCII)
    if ((c & 0xE0) == 0xC0)
        return 2;  // 110xxxxx
    if ((c & 0xF0) == 0xE0)
        return 3;  // 1110xxxx
    if ((c & 0xF8) == 0xF0)
        return 4;  // 11110xxx

    return 0;  // Некорректный начальный байт UTF-8
}

static std::size_t utf8_prev_codepoint_len(const char* s, const char* start) {
    if (!s || !start || s <= start)
        return 0;

    std::size_t len = 0;

    // Безопасно идем назад, не заходя за границу start и не превышая 4 байт
    while (s > start && len < 4) {
        --s;
        unsigned char c = static_cast<unsigned char>(*s);
        len++;

        // Наткнулись на нулевой байт в памяти? (Признак повреждения данных)
        if (c == 0) {
            return 0;
        }

        // Если это НАЧАЛЬНЫЙ байт (не 10xxxxxx), мы нашли то, что искали
        if ((c & 0xC0) != 0x80) {
            // Дополнительная проверка: соответствует ли длина маркеру в байте
            if ((len == 1 && (c & 0x80) == 0) ||     // ASCII
                (len == 2 && (c & 0xE0) == 0xC0) ||  // 2-байт
                (len == 3 && (c & 0xF0) == 0xE0) ||  // 3-байт
                (len == 4 && (c & 0xF8) == 0xF0)) {  // 4-байт
                return len;
            }
            return 0;  // Структура UTF-8 нарушена
        }
    }

    return 0;  // Дошли до start, но корректного начала символа не нашли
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

        if (try_consume_hk(Key::ESCAPE)) {
            unfocus();
        }

        if (try_consume_hk(Key::RIGHT, true)) {
            cursorPos += utf8_next_codepoint_len(buf.c_str() + cursorPos);
        }

        if (try_consume_hk(Key::LEFT, true)) {
            cursorPos -= utf8_prev_codepoint_len(buf.c_str() + cursorPos, buf.c_str());
        }

        if (try_consume_hk(Key::HOME)) {
            cursorPos = 0;
        }

        if (try_consume_hk(Key::END)) {
            cursorPos = buf.size();
        }

        if (try_consume_hk(Key::BACKSPACE, true)) {
            if (cursorPos > 0) {
                res = true;
                auto to_del = utf8_prev_codepoint_len(buf.c_str() + cursorPos, buf.c_str());
                buf.erase(cursorPos - to_del, to_del);
                cursorPos -= to_del;
            }
        }
        if (try_consume_hk(Key::DELETE, true)) {
            if (cursorPos < buf.size()) {
                res = true;
                auto to_del = utf8_next_codepoint_len(buf.c_str() + cursorPos);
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

    if (try_consume_hk(Key::HOME | Key::CTRL)) { // todo - move to scroller by some flag?
        scroller.set_selected(0);
    }
    if (try_consume_hk(Key::END | Key::CTRL)) {
        scroller.set_selected(scroller.get_size()-1);
    }    

    auto [start, end] = scroller.begin(row_height);

    auto cursor_indx = scroller.get_selected();
    if (is_focused()) {
    }

    auto cursor_view = lines[cursor_indx].get();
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
    }

    if (is_focused()) {
        // DRAW CURSOR
        // rect.w = scale(2);
        // auto pref = ((std::string_view)buf).substr(0, cursorPos);
        // auto cursor_x = canvas_calc_text_size(pref).x;
        // rect.x += cursor_x;
        // canvas_color(rect, get_color(ClWndCaption));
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