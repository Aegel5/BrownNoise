#pragma once

// MAIN FILE TO INCLUDE FOR USER
// CONTAINS ALL FUNCTIONALITY

#include "_fl_base.h"
#include "win_base.h"

#include "scroll_area.h"
#include "scroll_area_list.h"
#include "table.h"

#include "widgets.h"
#include "text_input.h"

#include "commands.h"

namespace flgui{

    // ----- TEMPLATE WIN TOOLS (after win_base fully defined because it also use fl api in their header)

    template <typename T>
    bool _impl_wnd_check_same_type(const BaseWnd* wnd) {
        // typeid от разыменованного полиморфного указателя берет тип прямо из vtable.
        // Это не тяжелый dynamic_cast, это просто чтение заголовка объекта за O(1), хоть и использует RTTI
        return typeid(*wnd) == typeid(T); // TODO - REPLACE WITH NO RTTI
    }    
    
    template <typename T>
    T* _impl_wnd_append() {
        auto vp = get_ctx()->current_viewport();
        auto& list = vp->win_list();
        auto ptr = new T();
        list.emplace_back(ptr);

        ptr->on_create_(vp);
        return ptr;
    }

    template <typename T>
    T* wnd_create_new() {
        auto vp = get_ctx()->current_viewport();
        int id = 1;
        auto& list = vp->win_list();
        for (const auto& wnd : list) {
            if (_impl_wnd_check_same_type<T>(wnd.get())) {
                id++;
            }
        }

        auto* r = _impl_wnd_append<T>();
        r->_set_id(id);
        return r;
    }

    template <typename T>
    T* wnd_get_or_null() {    
        auto vp = get_ctx()->current_viewport();
        auto& list = vp->win_list();
        for (const auto& wnd : list) {
            if (_impl_wnd_check_same_type<T>(wnd.get())) {
                return static_cast<T*>(wnd.get());  // static_cast теперь безопасен
            }
        }
        return nullptr;
    }

    template <typename T>
    T* wnd_create_or_get() {
        auto* r = wnd_get_or_null<T>();
        return r ? r : _impl_wnd_append<T>();
    }  
    
    template <typename T>
    std::pair<T*, bool> wnd_create_or_get2() { // check was created
        auto* r = wnd_get_or_null<T>();
        if(r) return std::pair(r, false);
        return std::pair(_impl_wnd_append<T>(), true);
    }      

    inline ViewportBase* vp_create_add_to_manager(std::string_view title, int w, int h){
        auto ptr = get_backend()->bk_create_viewport();
        auto res = ptr.get();
        get_ctx()->_vp_list.list.push_back(std::move(ptr));
        res->bk_initialize_window(title, w, h);
        return res;
    }
}

//inline int f1_cnt = 0;