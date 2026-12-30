#pragma once

#include "../unique_res.h"

class File{
#ifdef _WIN32    
    using Handle = uintptr_t ;
    static inline const Handle bad_handle = -1;
    void* win_handle();
#else
    using Handle = int;
    static constexpr Handle bad_handle = -1;
#endif
    static Handle _open_r(std::string_view s);
    static Handle _open_attributes(std::string_view s);
    static Handle _open_w(std::string_view s, bool allow_rewrite);
    static void _close(Handle h);
    unique_res<Handle, decltype([](auto h){_close(h);}), bad_handle> handle;
    File(Handle h):handle(h){}
public:
    File(){};
    bool is_valid() const {return handle.is_valid();}
    static File open_r(std::string_view s){
        return File {_open_r(s)};
    }
    static File open_attr(std::string_view s){
        return File {_open_attributes(s)};
    }    
    static File open_w(std::string_view s, bool allow_rewrite = true){
        return File {_open_w(s, allow_rewrite)};
    }    
    operator bool() const {return is_valid();}
    int64_t size();
    int64_t read_next(void* buf, int64_t count);
    int64_t write_next(const void* buf, int64_t count);
    std::error_code resize(int64_t newSize);
    std::error_code set_position(int64_t pos);
    static std::error_code get_last_error();
};