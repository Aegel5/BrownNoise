#pragma once
#include <algorithm>
#include <ranges>
#include <vector>
#include "keys.h"
#include "math_structs.h"

namespace flgui {

class HotKeyConsume {
    HotKey hk_to_consume{};
    bool hk_to_consume_is_repeat = false;
public:
    void setup(HotKey key, bool is_repeat){
        hk_to_consume = key;
        hk_to_consume_is_repeat =is_repeat;
    }
    void clear(){
        hk_to_consume.clear();
    }
    bool try_consume_hk(HotKey key, bool allow_repeat = false) {
        if (key.empty())
            return false;
        if (!allow_repeat && hk_to_consume_is_repeat)
            return false;  // last state is repeated!
        if (key == hk_to_consume) {
            hk_to_consume = 0;
            return true;
        }
        return false;
    }    
};

// class KeysState {
//     struct Info {
//         Key key;
//         bool is_repeat;
//     };

//     std::vector<Info> state;

//     HotKey hk_to_consume{};
//     bool hk_to_consume_is_repeat = false;

//    public:
//     bool try_consume_hk(HotKey key, bool allow_repeat = false) {
//         if (key.empty())
//             return false;
//         if (!allow_repeat && hk_to_consume_is_repeat)
//             return false;  // last state is repeated!
//         if (key == hk_to_consume) {
//             hk_to_consume = 0;
//             return true;
//         }
//         return false;
//     }
//     void frame_start() { hk_to_consume = 0; }
//     void down(Key key, bool is_repeat) {
//         // ------ update hk_to_consume
//         hk_to_consume_is_repeat = is_repeat;  // store last is_repeat value!
//         hk_to_consume.assign(key);
//         // also add all possible modifiers!
//         for (auto k : state) {
//             if (k.key.is_mod())
//                 hk_to_consume.add(k.key);
//         }

//         // ------ update stable state
//         auto it = std::ranges::find(state, key, &Info::key);
//         if (it == state.end()) {
//             state.push_back(Info{key, is_repeat});
//         } else {
//             it->is_repeat = is_repeat;  // rewrite old
//         }
//     }
//     void up(Key key) {
//         std::erase_if(state, [&](const auto& el) { return key == el.key; });

//         // currently we are supported only down, and only "just-down" events,
//         // so clear cur hk, next down will pupulate it with all modifiers.
//         hk_to_consume.clear();
//     }
// };

struct MouseConsumeResult{
    VecF pos {};
    int cnt_click = 1;
    bool is_double() {return cnt_click > 1;}
};
class MouseState {
    struct ConsumeData {
        VecF pos{};
        bool is_double{};
        bool exists{};
    };
    std::array<std::optional<VecF>, MouseKey::End> state;
    std::array<ConsumeData, MouseKey::End> state_to_consume;
    std::optional<VecF> last_move_delt{};
    VecF last_mouse_pos{-10000.0f, -10000.0f};
    float last_wheel_y{};

   public:
    void frame_start() {
        last_move_delt = {};
        state_to_consume = {};
        last_wheel_y = {};
    }
    std::optional<MouseConsumeResult> try_consume(RectF rect, MouseKey key, bool allow_single = true, bool allow_double = true) {
        auto& st = state_to_consume[key];
        if (st.exists) {
            if(st.is_double && !allow_double)
                return {};
            if(!st.is_double && !allow_single)
                return {};
            if (rect.is_contains(st.pos)) {
                auto res = MouseConsumeResult {st.pos, st.is_double ? 2 : 1};
                st.exists = false; // consume
                return res;
            }
        }
        return {};
    }
    std::optional<MouseConsumeResult> check_click(const RectF& rect, MouseKey key){
        auto& st = state_to_consume[key];
        if (st.exists) {
            if (rect.is_contains(st.pos)) {
                return MouseConsumeResult {st.pos, st.is_double ? 2 : 1};
            }
        }
        return {};
    }
    void down(MouseKey key, VecF pos, bool is_double) {
        state[key] = pos;

        state_to_consume[key].pos = pos;
        state_to_consume[key].is_double = is_double;
        state_to_consume[key].exists = true;
    }
    void up(MouseKey key) {
        state[key] = {};
        state_to_consume[key] = {};
    }
    bool is_pressed(MouseKey key) const { return state[key].has_value(); }
    void move(VecF pos) {
        last_move_delt = pos - last_mouse_pos;
        last_mouse_pos = pos;
    }
    std::optional<VecF> get_last_move_delt() const { return last_move_delt; }
    VecF get_last_mouse_pos(){
        return last_mouse_pos;
    }
    bool is_mouse_inside(RectF rect) { return rect.is_contains(last_mouse_pos); }
    void wheel_y(float y_delt) { last_wheel_y = y_delt; }
    float try_consume_wheel_y(const RectF& rect) {
        if (rect.is_contains(last_mouse_pos)) {
            return std::exchange(last_wheel_y, {});
        }
        return 0.0f;
    }
};

}  // namespace flgui