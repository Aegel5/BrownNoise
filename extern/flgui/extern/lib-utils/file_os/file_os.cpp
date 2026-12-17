#include "file_os.h"
#include "../string_conv.h"
#include "../strings_collection/strings_collection.h"

#include "../basic_cpp.h"

#include <filesystem> // temporary

using std::error_code;
using std::string;
using std::string_view;

// ------ INCLUDES

#ifdef _WIN32

#include "../win_include.h"

#else

#include <sys/stat.h>  // Обязательно для mkdir
#include <unistd.h>    // POSIX-библиотека
#include <unistd.h>       // syscall()
#include <sys/syscall.h>  // SYS_renameat2
#include <fcntl.h>        // AT_FDCWD
#include <stdio.h>        // RENAME_NOREPLACE (или <linux/fs.h>)
#include <cerrno>         // errno
#include <system_error>   // std::error_code, std::generic_category

#endif

// ------ HELPERS

#ifdef _WIN32

// true - path OK, false - path different. new_path -> write correct path if exists
static bool check_win_fix_path_case(std::string_view path, string256z* new_path = 0) {
    // Получаем строку в формате wchar_t для корректной работы с Unicode
    wstring256z wp;
    string_conv::utf8_to_wstr_fly_pushback(path, wp);

    // Первый вызов с размером 0, чтобы узнать необходимую длину буфера
    DWORD size = GetLongPathNameW(wp.c_str(), nullptr, 0);
    if (size == 0) {
        return false;
    }

    wstring256z result_buffer;
    result_buffer.resize(size);
    // Второй вызов — заполняем буфер реальным путем с правильным регистром
    size = GetLongPathNameW(wp.c_str(), result_buffer.data(), size);
    if (size <= 0) {
        return false;
    }

    result_buffer.resize(size);
    if (result_buffer == wp)
        return true;  // path OK
    if (new_path)
        string_conv::wstr_to_utf8(result_buffer, *new_path);

    return false;
}
#endif

namespace file_os {

bool is_exists(string_view path, std::error_code& ec) {
#ifdef _WIN32
    wstring256z buf;
    string_conv::utf8_to_wstr_fly_pushback(path, buf);
    DWORD attributes = GetFileAttributesW(buf.c_str());

    // Если функция вернула INVALID_FILE_ATTRIBUTES, значит объекта не существует
    // (или к нему вообще нет доступа, например, из-за прав)
    return (attributes != INVALID_FILE_ATTRIBUTES);
#else
    // string256z buf {path};
    //  return access(buf.c_str(), F_OK) == 0;
    ASSERT_STRING_NULL_TERMINATED(path);
    return access(path.data(), F_OK) == 0;
#endif
}

bool is_exists(string_view path){
    std::error_code ec;
    return is_exists(path, ec);
}

bool is_directory(std::string_view path) {
    if (path.empty()) {
        return false;
    }

#ifdef _WIN32
    wstring256z buf;
    string_conv::utf8_to_wstr_fly_pushback(path, buf);

    DWORD dwAttrib = GetFileAttributesW(buf.c_str());
    return (dwAttrib != INVALID_FILE_ATTRIBUTES) && ((dwAttrib & FILE_ATTRIBUTE_DIRECTORY) != 0);

#else
    ASSERT_STRING_NULL_TERMINATED(path);

    struct stat st;
    return (::stat(path.data(), &st) == 0) && S_ISDIR(st.st_mode);
#endif
}

bool is_exists_exact_name(string_view path) {
#ifdef _WIN32
    return check_win_fix_path_case(path);
#else
    std::error_code ec;
    return is_exists(path, ec);
#endif
}

void fix_path_case_on_win(string256z& path) {
#ifdef _WIN32
    check_win_fix_path_case(path, &path);
#endif
}

error_code create_directory(string_view path) {
#ifdef _WIN32
    // todo - use stack
    std::wstring wp = string_conv::utf8_to_wstring(path);
    if (!CreateDirectoryW(wp.c_str(), NULL)) {
        DWORD err = GetLastError();
        if (err != ERROR_ALREADY_EXISTS) {  // Если уже есть, обычно это не ошибка
            return std::error_code(err, std::system_category());
        }
    }
#else
    ASSERT_STRING_NULL_TERMINATED(path);
    if (mkdir(path.data(), 0777) != 0) {
        if (errno != EEXIST) {  // Если директория уже существует, игнорируем
            return std::error_code(errno, std::generic_category());
        }
    }
#endif
    return {};
}

// Оптимизированное удаление файла или ПУСТОЙ папки.
// Возвращает true при успехе, либо std::error_code в случае системной ошибки.
std::expected<bool, std::error_code> remove(const std::wstring& path, std::optional<bool> is_folder = std::nullopt) {
#ifdef _WIN32

    // 1. Если тип объекта неизвестен — запрашиваем у ОС один раз
    if (!is_folder.has_value()) {
        DWORD attrs = GetFileAttributesW(path.c_str());
        if (attrs == INVALID_FILE_ATTRIBUTES) {
            // Возвращаем ошибку Windows, упакованную в стандартный error_code
            return std::unexpected(std::error_code(GetLastError(), std::system_category()));
        }
        is_folder = (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
    }

    // 2. Вызываем соответствующую низкоуровневую функцию API
    BOOL result = FALSE;
    if (*is_folder) {
        result = RemoveDirectoryW(path.c_str());
    } else {
        result = DeleteFileW(path.c_str());
    }

    // 3. Проверяем результат удаления
    if (!result) {
        return std::unexpected(std::error_code(GetLastError(), std::system_category()));
    }

    return true;  // Успешно удалено
#else
    return false;
#endif
}
std::error_code move_file_or_folder(std::string_view path, std::string_view dest_path, bool allow_rewrite) {
    std::error_code ec;

#ifdef _WIN32
    wstring256z w_src;
    string_conv::utf8_to_wstr_fly_pushback(path, w_src);

    wstring256z w_dst;
    string_conv::utf8_to_wstr_fly_pushback(dest_path, w_dst); // исправлено с path на dest_path

    // Если allow_rewrite == false, передаём 0 — Windows вернёт ERROR_ALREADY_EXISTS (std::errc::file_exists),
    // если целевой файл или папка уже существуют. Никакого MOVEFILE_COPY_ALLOWED.
    DWORD flags = allow_rewrite ? MOVEFILE_REPLACE_EXISTING : 0;

    if (MoveFileExW(w_src.c_str(), w_dst.c_str(), flags)) {
        return {};
    }

    DWORD err = GetLastError();

    // Если allow_rewrite == true и path — это папка, Windows не разрешает MOVEFILE_REPLACE_EXISTING
    // и возвращает ERROR_ACCESS_DENIED (5). Повторяем с флагом 0 (сработает, если целевой папки нет).
    if (allow_rewrite && err == ERROR_ACCESS_DENIED) {
        DWORD attrs = GetFileAttributesW(w_src.c_str());
        if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY)) {
            if (MoveFileExW(w_src.c_str(), w_dst.c_str(), 0)) {
                return {};
            }
            err = GetLastError();
        }
    }

    ec.assign(static_cast<int>(err), std::system_category());
    return ec;

#else
    std::string src_str(path);
    std::string dst_str(dest_path);

    if (allow_rewrite) {
        if (std::rename(src_str.c_str(), dst_str.c_str()) != 0) {
            ec.assign(errno, std::generic_category());
        }
        return ec;
    }

    // Режим allow_rewrite == false (атомарный отказ с EEXIST / std::errc::file_exists)
#if defined(__linux__)
    if (syscall(SYS_renameat2, AT_FDCWD, src_str.c_str(), AT_FDCWD, dst_str.c_str(), RENAME_NOREPLACE) != 0) {
        ec.assign(errno, std::generic_category());
    }
#elif defined(__APPLE__)
    if (renameatx_np(AT_FDCWD, src_str.c_str(), AT_FDCWD, dst_str.c_str(), RENAME_EXCL) != 0) {
        ec.assign(errno, std::generic_category());
    }
#else
    if (link(src_str.c_str(), dst_str.c_str()) != 0) {
        ec.assign(errno, std::generic_category());
        return ec;
    }
    if (unlink(src_str.c_str()) != 0) {
        ec.assign(errno, std::generic_category());
    }
#endif

    return ec;
#endif
}

// Удаляет файл или пустую папку (включая симлинки/junction).
// Если передан is_folder_hint (true/false), экономит системный вызов GetFileAttributesW на Windows.
std::error_code remove_file_or_folder(std::string_view path, std::optional<bool> is_folder_hint) {
    if (path.empty()) {
        return std::make_error_code(std::errc::invalid_argument);
    }

    std::error_code ec;

#ifdef _WIN32
    wstring256z buf;
    string_conv::utf8_to_wstr_fly_pushback(path, buf);
    const wchar_t* wpath = buf.c_str();

    DWORD attrs = INVALID_FILE_ATTRIBUTES;
    bool is_dir = false;

    if (is_folder_hint.has_value()) {
        is_dir = *is_folder_hint;
    } else {
        attrs = GetFileAttributesW(wpath);
        if (attrs == INVALID_FILE_ATTRIBUTES) {
            ec.assign(static_cast<int>(GetLastError()), std::system_category());
            return ec;
        }
        is_dir = (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
    }

    auto try_remove = [&]() -> bool {
        return is_dir ? (RemoveDirectoryW(wpath) != 0) : (DeleteFileW(wpath) != 0);
    };

    if (try_remove()) {
        return {};
    }

    DWORD err = GetLastError();

    // Если получили Access Denied, возможно на файле/папке стоит флаг Read-Only (например, файлы .git)
    if (err == ERROR_ACCESS_DENIED) {
        if (attrs == INVALID_FILE_ATTRIBUTES) {
            attrs = GetFileAttributesW(wpath);
        }
        if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_READONLY)) {
            if (SetFileAttributesW(wpath, attrs & ~FILE_ATTRIBUTE_READONLY)) {
                if (try_remove()) {
                    return {};
                }
                err = GetLastError();
            }
        }
    }

    ec.assign(static_cast<int>(err), std::system_category());
    return ec;

#else
    ASSERT_STRING_NULL_TERMINATED(path);
    const char* cpath = path.data();

    if (is_folder_hint.has_value()) {
        int res = *is_folder_hint ? ::rmdir(cpath) : ::unlink(cpath);
        if (res != 0) {
            ec.assign(errno, std::generic_category());
        }
        return ec;
    }

    // Если подсказки нет: сначала пробуем как файл (самый частый случай — 1 сисколл вместо 2 с stat).
    // В Linux unlink() на директорию возвращает EISDIR, в macOS/BSD — EPERM.
    if (::unlink(cpath) == 0) {
        return {};
    }

    if (errno == EISDIR || errno == EPERM) {
        if (::rmdir(cpath) == 0) {
            return {};
        }
    }

    ec.assign(errno, std::generic_category());
    return ec;
#endif
}

}  // namespace file_os
