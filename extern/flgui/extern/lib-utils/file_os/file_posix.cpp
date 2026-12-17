
#ifndef WIN32

#include "file.h"
#include "../basic_cpp.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <string_view>
#include <unistd.h>

static std::error_code make_error_code_from_last_error() noexcept {
    // std::system_category() автоматически понимает коды ошибок Windows (Win32)
    // и позволяет в будущем форматировать их через .message()
    return std::error_code(errno, std::generic_category());
}

File::Handle File::_open_r(std::string_view s) {
    // В Linux пути обычно в UTF-8, поэтому _convert(s).c_str() может не понадобиться, 
    // если s уже в UTF-8. Но если нужна конвертация, оставь её: _convert(s).c_str()
    ASSERT_STRING_NULL_TERMINATED(s);
    int fd = open(s.data(), O_RDONLY);
    
    return (Handle)fd;
}

File::Handle File::_open_w(std::string_view s, bool allow_rewrite) {
    ASSERT_STRING_NULL_TERMINATED(s);
    // Настройка флагов открытия:
    // O_WRONLY — только запись
    // O_CREAT — создать файл, если его нет
    int flags = O_WRONLY | O_CREAT;
    
    if (allow_rewrite) {
        flags |= O_TRUNC;  // Если файл существует, очистить его (аналог CREATE_ALWAYS)
    } else {
        flags |= O_EXCL;   // Если файл существует, вернуть ошибку (аналог CREATE_NEW)
    }
    
    // В POSIX при создании файла (O_CREAT) обязательно нужно указывать права доступа (mode).
    // S_IRUSR | S_IWUSR | S_IRGRP | S_IROTH задает стандартные права: 0644 (чтение/запись для владельца, чтение для остальных)
    int fd = open(s.data(), flags, S_IRUSR | S_IWUSR | S_IRGRP | S_IROTH);
    
    return (Handle)fd;
}

int64_t File::size() {
    struct stat st;
    // fstat принимает дескриптор файла и заполняет структуру информацией о нем
    if (fstat(handle.get(), &st) == 0) {
        return st.st_size; // Поле st_size имеет тип off_t (обычно 64-битный int в современных Linux)
    }
    return 0; // Возвращаем -1 в случае ошибки (например, если дескриптор невалиден)
}

int64_t File::read_next(void* buf, int64_t count) {
    // Системный вызов read принимает int fd, void* buf и size_t count.
    // Возвращает количество успешно прочитанных байт, 0 при достижении конца файла (EOF), или -1 при ошибке.
    ssize_t bytesRead = read(handle.get(), buf, static_cast<size_t>(count));
    
    if (bytesRead < 0) {
        return 0; // Или возвращай bytesRead (-1), если твоя логика выше умеет обрабатывать ошибки чтения
    }
    return bytesRead;
}

int64_t File::write_next(const void* buf, int64_t count) {
    // Системный вызов write принимает int fd, const void* buf и size_t count.
    // Возвращает количество успешно записанных байт или -1 в случае ошибки.
    ssize_t bytesWritten = write(handle.get(), buf, static_cast<size_t>(count));
    
    if (bytesWritten < 0) {
        return 0; // Возвращаем 0 при ошибке, чтобы сохранить поведение Windows-версии
    }
    return bytesWritten;
}

std::error_code File::set_position(int64_t pos) {
    // SEEK_SET — смещение относительно начала файла (аналог FILE_BEGIN)
    off_t result = lseek(handle.get(), static_cast<off_t>(pos), SEEK_SET);
    
    if (result == -1) {
        // Возвращаем код ошибки POSIX (из переменной errno)
        return make_error_code_from_last_error();
    }

    return {};
}

void File::_close(Handle h) {
    // В Linux дескриптор — это int. Если он валиден (>= 0), закрываем его.
    // Приведение к int необходимо, если Handle является оберткой или enum.
    if (static_cast<int>(h) >= 0) {
        close(static_cast<int>(h));
    }
}

std::error_code File::resize(int64_t newSize) {
    // В POSIX для изменения размера открытого файла есть отличный вызов ftruncate.
    // В отличие от Windows, ему НЕ нужно предварительно двигать указатель файла через lseek!
    int result = ftruncate(handle.get(), static_cast<off_t>(newSize));
    
    if (result == -1) {
        return make_error_code_from_last_error();
    }

    return {};
}

std::error_code File::get_last_error(){
    return make_error_code_from_last_error();
}

#endif