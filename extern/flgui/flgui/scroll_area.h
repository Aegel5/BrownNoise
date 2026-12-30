#pragma once

#include "math_structs.h"

namespace flgui {

class ScrollArea {

    bool virtual_h_inited = false;
    RectF virtual_area;
    float scroll_h = 0;

    void fix_scroll_h(){
        auto max_scorll_y = std::max(0.0f, virtual_area.h - client_area.h);
        clamp2(scroll_h, 0.0f, max_scorll_y);
    }

  protected:    
    RectF client_area;

   public:

    void set_virtual_h(float h) {
        virtual_h_inited = true;
        virtual_area.set_height(h);
        fix_scroll_h();
    }

    float get_scroll_h() { 
        return scroll_h;
    }

    void set_scroll_h(float h, bool check_clamp_value = true) {
        scroll_h = h;
        if(check_clamp_value)  // request to fix otherwise? scroll_to_selected request for scroll list?
            fix_scroll_h();
        virtual_area.y = client_area.y - scroll_h;    
    }

    const RectF& get_client_area() { return client_area; }
    const RectF& get_virtual_area() {return virtual_area;}

    void try_consume_mouse_wheel() {
        if (auto delt = flgui::try_consume_mouse_wheel(client_area)) {
            scroll_h -= delt * scale(50);
            fix_scroll_h(); 
        }
    }

    void begin(RectF rect = area_avail()) {
        client_area = rect;
        try_consume_mouse_wheel();        
        push_virtual();        
    }
    void end() {
        set_virtual_h(area_get_cursor_pos_y() - virtual_area.y); // setup actual drawned height each frame
        area_pop();
    }

   protected:

    void push_virtual() {

        virtual_area.x = client_area.x;
        virtual_area.w = client_area.w;
        virtual_area.y = client_area.y - scroll_h;        
        if(!virtual_h_inited) {
            // first run setup full client rect       
            virtual_area.h = client_area.h; 
        }

        area_push(virtual_area, client_area, ScissorArea::exact);
    }

};

}  // namespace flgui