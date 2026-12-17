#ifdef WIN32

#include <windows.h>
#include <string>

using std::string_view;

#include "_mp_windows.h"

static std::wstring _convert(std::string_view str){
    int size_needed = MultiByteToWideChar(65001, 0, str.data(), static_cast<int>(str.size()), nullptr, 0);
    if (size_needed <= 0) return L"";
    std::wstring result(size_needed, L'\0');
    MultiByteToWideChar(65001, 0, str.data(), static_cast<int>(str.size()), &result[0], size_needed);
    return result;
}

MappedFile::MappedFile(string_view filename) : MappedFile(_convert(filename).c_str()){}
MappedFile::MappedFile(const wchar_t* filename) {
    // 1. Open the file for reading
    hFile = CreateFileW(filename, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE)
        return;

    // 2. Get file size
    LARGE_INTEGER li;
    if (GetFileSizeEx(hFile, &li)) {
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
MappedFile::~MappedFile() {
    if (base_ptr)
        UnmapViewOfFile(base_ptr);
    if (hMap)
        CloseHandle(hMap);
    if (hFile != INVALID_HANDLE_VALUE)
        CloseHandle(hFile);
}

#endif