

#include <string_view>
#include <chrono>
#include <system_error>

#include "../win_include2.h"
#include "../string_conv.h"
#include "../strings_collection/strings_collection.h"
#include "../unique_res.h"
#include "file_info.h"




class EnumeratorFile {
    
    using file_time_type = std::chrono::time_point<std::chrono::file_clock>;

    static file_time_type convert_filetime_to_chrono(const FILETIME& ft) {
        // FILETIME и std::chrono::file_clock::duration в MSVC имеют одинаковый размер (8 байт)
        // и одинаковое внутреннее представление.
        return file_time_type(std::bit_cast<std::chrono::file_clock::duration>(ft));
    }

    static FILETIME convert_chrono_to_filetime_direct(file_time_type tp) {
        return std::bit_cast<FILETIME>(tp.time_since_epoch());
    }

    using TFind = unique_res<WIN_HANDLE,  decltype([](auto h) { 
        FindClose(h); 
    })>;
    TFind hFind;
    WIN32_FIND_DATAW _data = {};
    uint8_t init_step = 0;
    std::error_code ec;

    void close() {
        hFind.reset();
        init_step = 0;
    }

   public:

    // ----------- API
    bool is_inited() const { return init_step; }
    std::error_code get_last_error() { return ec; }
    enum ResultNext { Result_Ok, Eof, Error };
    bool init(std::string_view dirPath) {
        close();
        wstring256z buf;
        string_conv::utf8_to_wstring(dirPath, buf);
        buf.append(L"\\*");
        hFind.reset(FindFirstFileW(buf.c_str(), &_data));
        if (!hFind) {
            ec = make_error_code_from_last_error();
            return false;
        }
        return init_step = 1;
    }

    ResultNext next() {
        while (true) {
            if (init_step == 1) {
                init_step = 2;
            } else {
                _data = {};
                if (!FindNextFileW(hFind.get(), &_data)) {
                    ec = make_error_code_from_last_error();
                    auto res = (GetLastError() == ERROR_NO_MORE_FILES) ? Eof : Error;
                    // close();
                    return res;
                }
            }

            // Пропускаем точки
            if (wcscmp(_data.cFileName, L".") == 0 || wcscmp(_data.cFileName, L"..") == 0) {
                continue;
            }

            return Result_Ok;
        }
    }

    // Возвращаем чистое имя из структуры ОС без копирования строки
    auto name() const {
        string256z res;
        string_conv::wstr_to_utf8(_data.cFileName, res);
        return res;
    }
    FileType get_type() const { 
        FileType res;
        if(_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) res.set_folder();
        if(_data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) res.set_symlink();
        return res;
    }
    auto access_time() {return convert_filetime_to_chrono(_data.ftLastAccessTime);}
    auto last_write_time() { return convert_filetime_to_chrono(_data.ftLastWriteTime); }
    auto creation_time() { return convert_filetime_to_chrono(_data.ftCreationTime); }
    FileTime change_time() { return {}; } // do not have this info on windows
    uint64_t get_size() const { 
        return (static_cast<unsigned long long>(_data.nFileSizeHigh) << 32) | _data.nFileSizeLow; 
    }
};