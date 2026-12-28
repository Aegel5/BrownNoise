#include "file.h"

using std::string_view;

#ifdef WIN32
#include "../win_include2.h"

static std::wstring _convert(std::string_view str) {
    int size_needed = MultiByteToWideChar(65001, 0, str.data(), static_cast<int>(str.size()), nullptr, 0);
    if (size_needed <= 0)
        return L"";
    std::wstring result(size_needed, L'\0');
    MultiByteToWideChar(65001, 0, str.data(), static_cast<int>(str.size()), &result[0], size_needed);
    return result;
}

File::Handle File::_open_r(string_view s) {
    HANDLE hFile =
        CreateFileW(_convert(s).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    return (Handle)hFile;
}
File::Handle File::_open_w(string_view s, bool allow_rewrite) {
    HANDLE hFile = CreateFileW(_convert(s).c_str(),
                               GENERIC_WRITE,  // Открываем на запись
                               0,  // 0 означает монопольный доступ (обычно для записи используют 0 или FILE_SHARE_READ)
                               nullptr,
                               allow_rewrite ? CREATE_ALWAYS : CREATE_NEW,  // Создает новый файл. Если файл существует, он будет перезаписан (уничтожен)
                               FILE_ATTRIBUTE_NORMAL, nullptr);
    return (Handle)hFile;
}
HANDLE File::win_handle(){
    return reinterpret_cast<HANDLE>(handle.get());
}
void File::_close(Handle h) {
    CloseHandle((HANDLE)h);
}
int64_t File::size() {
    LARGE_INTEGER sz = {0};
    GetFileSizeEx(win_handle(), &sz);
    return sz.QuadPart;
}
int64_t File::read_next(void* buf, int64_t count) {
    DWORD bytesRead = 0;
    ReadFile(win_handle(),  // Получаем сырой HANDLE
             buf, count, &bytesRead, nullptr);
    return bytesRead;
}
int64_t File::write_next(const void* buf, int64_t count) {
        DWORD bytesWritten = 0;
        BOOL result = WriteFile(
            win_handle(), 
            buf, 
            count, 
            &bytesWritten, 
            nullptr
        );   
    return bytesWritten; 
}
std::error_code File::set_position(int64_t pos){
    // Смещаем указатель от начала файла (FILE_BEGIN)
    BOOL success = SetFilePointerEx(win_handle(), LARGE_INTEGER{ .QuadPart = pos }, NULL, FILE_BEGIN);
    
    if (!success) {
        // Получаем код ошибки Windows и оборачиваем в std::error_code
        return make_error_code_from_last_error();
    }

    // Возвращаем успешный статус (код 0)
    return {};
}
std::error_code File::resize(int64_t newSize){

    if(auto ec = set_position(newSize))
        return ec;

    if (!SetEndOfFile(win_handle())) {
        return make_error_code_from_last_error();
    }

    return {};
}

std::error_code File::get_last_error(){
    return make_error_code_from_last_error();
}





#endif
