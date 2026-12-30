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

static bool is_word_char(unsigned char c) {
    // Любой UTF-8 байт не-ASCII (>= 0x80), буквы, цифры и '_' считаются частью слова
    if (c >= 0x80)
        return true;
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

static void find_word_bounds(std::string_view s, int pos, int& out_start, int& out_end) {
    const int len = static_cast<int>(s.size());
    if (len == 0) {
        out_start = 0;
        out_end = 0;
        return;
    }

    // Если кликнули в самый конец строки, сдвигаемся на предыдущий символ
    int idx = (pos >= len) ? (len - utf8_prev_codepoint_len(s, len)) : pos;
    const bool target_is_word = is_word_char(static_cast<unsigned char>(s[idx]));

    // Идём влево, пока тип символов совпадает (слово или группа пробелов/пунктуации)
    int left = idx;
    while (left > 0) {
        const int prev_len = utf8_prev_codepoint_len(s, left);
        const int prev_pos = left - prev_len;
        if (is_word_char(static_cast<unsigned char>(s[prev_pos])) != target_is_word) {
            break;
        }
        left = prev_pos;
    }

    // Идём вправо
    int right = idx;
    while (right < len) {
        if (is_word_char(static_cast<unsigned char>(s[right])) != target_is_word) {
            break;
        }
        right += utf8_next_codepoint_len(s, right);
    }

    out_start = left;
    out_end = right;
}

static bool cursor_hk(int& curs, std::string_view s) {
    bool moved = false;

    if (try_consume_hk(Key::HOME)) {
        curs = 0;
        moved = true;
    }

    if (try_consume_hk(Key::END)) {
        curs = static_cast<int>(s.size());
        moved = true;
    }

    if (try_consume_hk(Key::RIGHT, true)) {
        if (curs < static_cast<int>(s.size())) {
            curs += utf8_next_codepoint_len(s, curs);
        }
        moved = true;
    }

    if (try_consume_hk(Key::LEFT, true)) {
        if (curs > 0) {
            curs -= utf8_prev_codepoint_len(s, curs);
        }
        moved = true;
    }

    return moved;
}

static void cursor_hk_select(int& curs, std::string_view s, int& sel_start, int& sel_end) {
    const int prev_curs = curs;

    if (try_consume_hk(Key::HOME | Key::SHIFT)) {
        curs = 0;
    }

    if (try_consume_hk(Key::END | Key::SHIFT)) {
        curs = static_cast<int>(s.size());
    }

    if (try_consume_hk(Key::RIGHT | Key::SHIFT, true)) {
        if (curs < static_cast<int>(s.size())) {
            curs += utf8_next_codepoint_len(s, curs);
        }
    }

    if (try_consume_hk(Key::LEFT | Key::SHIFT, true)) {
        if (curs > 0) {
            curs -= utf8_prev_codepoint_len(s, curs);
        }
    }

    if (curs != prev_curs) {
        // Неподвижный край выделения: если выделения не было — это prev_curs,
        // если курсор был на правом краю (sel_end) — якорь слева (sel_start), иначе справа (sel_end)
        const int anchor = (sel_start == sel_end) ? prev_curs : (prev_curs == sel_end) ? sel_start : sel_end;

        if (anchor < curs) {
            sel_start = anchor;
            sel_end = curs;
        } else {
            sel_start = curs;
            sel_end = anchor;
        }
    }
}

static int calc_byte_offset(const RectF& rect, std::string_view text, float mouse_x) {
    const float x_delt = mouse_x - rect.x - mtrs_widget_fr_pad().x;
    int pos = get_ctx()->_cur_vp->bk_text_nearest_byte_offset_to_x(text, x_delt);
    clamp2(pos, 0, static_cast<int>(text.size()));
    return pos;
}

void TextInput::process_mouse(const RectF& rect, std::string_view ext_buf) {

    if (is_mouse_inside(rect)) {
        get_ctx()->_mouse_cursor.request(MouseCursorType::Edit);
    }

    if (auto info = try_consume_mouse_click(rect, MouseKey::Left)) {  // frame rect with padding
        focus();
        cursor_pos = calc_byte_offset(rect, ext_buf, info->pos.x);

        if (info->cnt_click == 2) {
            find_word_bounds(ext_buf, cursor_pos, sel_start, sel_end);
            cursor_pos = sel_end;
            is_dragging = false;
        } else {
            reset_selection();
            drag_anchor = cursor_pos;
            is_dragging = true;
        }
    }

    if (is_dragging) {
        if (is_mouse_pressed(MouseKey::Left) && is_focused()) {
            cursor_pos = calc_byte_offset(rect, ext_buf, last_mouse_pos().x);
            if (drag_anchor < cursor_pos) {
                sel_start = drag_anchor;
                sel_end = cursor_pos;
            } else {
                sel_start = cursor_pos;
                sel_end = drag_anchor;
            }
        } else {
            is_dragging = false;
        }
    }
}

bool TextInput::draw(std::string& ext_buf) {
    const int max_len = static_cast<int>(ext_buf.size());
    clamp2(cursor_pos, 0, max_len);
    clamp2(sel_start, 0, max_len);
    clamp2(sel_end, 0, max_len);

    auto x = std::max(area_avail_width(), mtrs_widget_fr_h() * 4);

    RectF rect = area_consume_space({x, mtrs_widget_fr_h()});
    rect.shrink(mtrs_widget_pad());

    auto delete_selection = [&]() -> bool {
        if (!has_selected()) {
            return false;
        }
        const auto [s_min, s_max] = std::minmax(sel_start, sel_end);
        ext_buf.erase(s_min, s_max - s_min);
        cursor_pos = s_min;
        reset_selection();
        return true;
    };

    bool res = false;
    if (is_focused()) {
        // request input
        get_ctx()->_cur_vp->_impl_request_text_input();

        // PROCESS KEYS

        if (try_consume_hk(Key::A | Key::CTRL)) {
            sel_start = 0;
            sel_end = static_cast<int>(ext_buf.size());
            cursor_pos = sel_end;
        }

        try_consume_text([&](std::string_view s) {
            delete_selection();
            ext_buf.insert(cursor_pos, s);
            cursor_pos += static_cast<int>(s.size());
            res = true;
        });

        if (try_consume_hk(Key::V | Key::CTRL)) {
            auto s = get_backend()->bk_clipboard_get();
            if (!s.empty() || has_selected()) {
                delete_selection();
                ext_buf.insert(cursor_pos, s);
                cursor_pos += static_cast<int>(s.size());
                res = true;
            }
        }

        if (try_consume_hk(Key::C | Key::CTRL)) {
            if (has_selected()) {
                const auto [s_min, s_max] = std::minmax(sel_start, sel_end);
                auto selected_view = std::string_view(ext_buf).substr(s_min, s_max - s_min);
                get_backend()->bk_clipboard_set(selected_view);
            }
        }

        if (cursor_hk(cursor_pos, ext_buf)) {
            reset_selection();
        }
        cursor_hk_select(cursor_pos, ext_buf, sel_start, sel_end);

        if (try_consume_hk(Key::BACKSPACE, true)) {
            if (delete_selection()) {
                res = true;
            } else if (cursor_pos > 0) {
                res = true;
                auto to_del = utf8_prev_codepoint_len(ext_buf, cursor_pos);
                ext_buf.erase(cursor_pos - to_del, to_del);
                cursor_pos -= to_del;
            }
        }

        if (try_consume_hk(Key::DEL, true)) {
            if (delete_selection()) {
                res = true;
            } else if (cursor_pos < static_cast<int>(ext_buf.size())) {
                res = true;
                auto to_del = utf8_next_codepoint_len(ext_buf, cursor_pos);
                ext_buf.erase(cursor_pos, to_del);
            }
        }
    }

    process_mouse(rect, ext_buf);


    // ---------- DRAW AT THE END OF PROCESS

    canvas_color_round_wdg(rect, get_color(ClInputBg));
    rect.shrink(mtrs_widget_fr_pad());

    const std::string_view sv = ext_buf;

    if (has_selected()) {
        const auto [s_min, s_max] = std::minmax(sel_start, sel_end);
        const float start_x = canvas_text_measure(sv.substr(0, s_min)).x;
        const float end_x = canvas_text_measure(sv.substr(0, s_max)).x;

        RectF sel_rect = rect;
        sel_rect.x += start_x;
        sel_rect.w = end_x - start_x;
        canvas_color(sel_rect, get_color(ClTextSelection), scale(2));
    }

    canvas_text_draw(rect.get_pos(), ext_buf);

    if (is_focused()) {
        // DRAW CURSOR
        rect.w = scale(2);
        auto pref = sv.substr(0, cursor_pos);
        auto cursor_x = canvas_text_measure(pref).x;
        rect.x += cursor_x;
        canvas_color(rect, get_color(ClWndCaption));
    }

    return res;
}

void TextInputMultiLine::draw_line(VecF pos, std::string_view cur_view, float x_area_end) {
    if (pos.x >= x_area_end || cur_view.empty()) return;

    if(comment_color.is_invisible() || string_color.is_invisible()){
        canvas_text_draw(pos, cur_view);
        return;
    }

    const auto c_symb = comment_symb.to_string_view(); // или std::string_view(comment_symb)
    const Color base_color = get_color(ClText);

    // Возвращает false, если после отрисовки чанка вышли за x_area_end
    auto emit_chunk = [&](std::string_view chunk, Color col) -> bool {
        if (chunk.empty()) return true;
        if (pos.x >= x_area_end) return false;

        pos.x += canvas_text_draw(pos, chunk, col).x;
        return pos.x < x_area_end;
    };

    size_t i = 0;
    size_t chunk_start = 0;

    while (i < cur_view.size()) {
        // 1. Линейный комментарий
        if (!c_symb.empty() && cur_view.substr(i).starts_with(c_symb)) {
            if (emit_chunk(cur_view.substr(chunk_start, i - chunk_start), base_color)) {
                emit_chunk(cur_view.substr(i), comment_color);
            }
            return;
        }

        // 2. Строковый литерал ("..." или '...')
        const char ch = cur_view[i];
        if (ch == '"' || (single_quot_as_string && ch == '\'') || ch == '`') {
            if (!emit_chunk(cur_view.substr(chunk_start, i - chunk_start), base_color)) {
                return;
            }

            const char quote = ch;
            const size_t str_start = i++;
            while (i < cur_view.size()) {
                if (cur_view[i] == '\\' && i + 1 < cur_view.size()) {
                    i += 2;
                    continue;
                }
                if (cur_view[i] == quote) {
                    ++i;
                    break;
                }
                ++i;
            }

            if (!emit_chunk(cur_view.substr(str_start, i - str_start), string_color)) {
                return;
            }

            chunk_start = i;
            continue;
        }

        ++i;
    }

    // Остаток обычного текста до конца строки
    emit_chunk(cur_view.substr(chunk_start), base_color);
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
    area_consume_space(area.get_size());  // acqure full area for scissors;
    auto start_pos = area.get_pos();

    if (stretch_height)
        max2(area.h, scroller.get_client_area().h);  // for background fill all rect.

    canvas_color_round_wdg(area, get_color(ClInputBg));  // write background once

    auto x_end = area.x_end();

    for (int row = start; row < end; row++) {
        auto cur_view = lines[row].get();
        auto pos = start_pos;
        pos.y += row * row_height;
        pos += mtrs_widget_pad();

        draw_line(pos, cur_view, x_end);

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