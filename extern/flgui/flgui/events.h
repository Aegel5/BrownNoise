#pragma once
#include <cstdint>
#include "math_structs.h"
#include "keys.h"


namespace flgui {

class ViewportBase;

struct Event {
    enum Type {
        None,
        KeyDown,
        KeyUp,
        MouseDown,
        MouseDoubleClick,
        MouseUp,
        MouseMove,
        Text,
        Redraw,
        MouseWheel
    };

    struct KeyEvent {
        Key key;
        HotKey mods;
        bool is_repeat;
    };

    struct MouseEvent {
        MouseKey mouseKey;
        VecF mouse_pos;
        ViewportBase* viewport;
    };

    uint8_t type = None;

    union {
        KeyEvent k;
        MouseEvent m;
        char text[16];
        float wheel_y;
    };

    Event() noexcept : text{} {} // Инициализируем самую большую/простую ветку нулями
    ~Event() noexcept {}

    bool empty() const { return type == None; }
};

static_assert(sizeof(Event) <= 32);

}

