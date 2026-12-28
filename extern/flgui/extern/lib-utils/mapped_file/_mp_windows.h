#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "../string_conv.h"

class MappedFile {
   public:
    explicit MappedFile(const wchar_t* filename) {
        // 1. Open the file for reading
        hFile = CreateFileW(filename, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile == INVALID_HANDLE_VALUE)
            return;

        // 2. Get file size
        LARGE_INTEGER li;
        if (GetFileSizeEx(hFile, &li) && li.QuadPart > 0) {
            file_size = static_cast<size_t>(li.QuadPart);
        }

        // 3. Create mapping object and map the view
        if (file_size > 0) {
            hMap = CreateFileMappingW(hFile, nullptr, PAGE_READONLY, 0, 0, nullptr);
            if (hMap) {
                base_ptr = MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, 0);
            }
        }
    }

    explicit MappedFile(std::string_view filename)
        : MappedFile(string_conv::utf8_to_wstring(filename).c_str()) {}

    // RAII: cleanup handles and unmap view on destruction
    ~MappedFile() {
        if (base_ptr)
            UnmapViewOfFile(base_ptr);
        if (hMap)
            CloseHandle(hMap);
        if (hFile != INVALID_HANDLE_VALUE)
            CloseHandle(hFile);
    }

    // for debug
    size_t get_resident_size() const;

    // Accessors
    const void* data() const { return base_ptr; }
    size_t size() const { return file_size; }
    std::span<const uint8_t> span() const { return {static_cast<const uint8_t*>(data()), size()}; }
    bool is_valid() const { return base_ptr != nullptr; }

    // Disable copy to prevent double-freeing handles
    MappedFile(const MappedFile&) = delete;
    MappedFile& operator=(const MappedFile&) = delete;

   private:
    HANDLE hFile = INVALID_HANDLE_VALUE;
    HANDLE hMap = nullptr;
    void* base_ptr = nullptr;
    size_t file_size = 0;
};
