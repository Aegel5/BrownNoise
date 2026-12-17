#pragma once

#include <cstdint>
#include <chrono>

class FileType{
    bool f = 0;
    bool s = 0;
public:    
    void clear(){f=s=0;}
    bool is_folder() const {return f;}
    bool is_symlink()const {return s;}
    FileType& set_folder(){f = true; return *this;}
    FileType& set_symlink(){s = true; return *this;}
    bool is_folder_no_symlink() const{
        return is_folder() && !is_symlink();
    }
};

using FileSize = uint64_t;
constexpr inline FileSize FileSize_Unknown = -1; 

using FileTime = std::chrono::time_point<std::chrono::file_clock>;
constexpr inline FileTime FileTime_Unknown = {}; 