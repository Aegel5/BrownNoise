#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string_view>
#include <system_error>

#include "file_info.h"

class EnumeratorFile {
    using file_time_type = std::chrono::time_point<std::chrono::file_clock>;

    static file_time_type convert_timespec_to_chrono(const struct timespec& ts) {
        auto duration = std::chrono::seconds{ts.tv_sec} + std::chrono::nanoseconds{ts.tv_nsec};
        auto sys_tp =
            std::chrono::system_clock::time_point(std::chrono::duration_cast<std::chrono::system_clock::duration>(duration));
        return std::chrono::clock_cast<std::chrono::file_clock>(sys_tp);
    }

    struct DirDeleter {
        void operator()(DIR* d) const {
            if (d)
                ::closedir(d);
        }
    };

    std::unique_ptr<DIR, DirDeleter> hFind;
    struct dirent* _entry = nullptr;
    int _dir_fd = -1;  // Дескриптор папки для атомарного fstatat

    mutable struct stat _stat_buf{};
    mutable bool _stat_loaded = false;
    mutable std::error_code ec;

    bool ensure_stat_loaded() const {
        if (_stat_loaded)
            return true;
        if (!_entry || _dir_fd == -1)
            return false;

        // fstatat работает относительно дескриптора папки. AT_SYMLINK_NOFOLLOW аналогичен lstat.
        // Если файл удалили в фоне, fstatat вернет -1, а ошибка запишется в ec.
        if (::fstatat(_dir_fd, _entry->d_name, &_stat_buf, AT_SYMLINK_NOFOLLOW) != 0) {
            ec = std::error_code(errno, std::generic_category());
            return false;
        }
        _stat_loaded = true;
        return true;
    }

   public:
    // ----------- API
    bool is_inited() const { return hFind != nullptr; }
    std::error_code get_last_error() const { return ec; }

    enum ResultNext { Result_Ok, Eof, Error };

    void close() {
        hFind.reset();
        _entry = nullptr;
        _dir_fd = -1;
        _stat_loaded = false;
        ec.clear();
    }

    bool init(std::string_view dirPath) {
        close();

        std::string path(dirPath);
        if (!path.empty() && (path.back() == '/' || path.back() == '\\')) {
            path.pop_back();
        }

        DIR* dir = ::opendir(path.empty() ? "." : path.c_str());
        if (!dir) {
            ec = std::error_code(errno, std::generic_category());
            return false;
        }

        // Получаем низкоуровневый дескриптор открытой директории
        _dir_fd = ::dirfd(dir);
        if (_dir_fd == -1) {
            ec = std::error_code(errno, std::generic_category());
            ::closedir(dir);
            return false;
        }

        hFind.reset(dir);
        return true;
    }

    ResultNext next() {
        if (!hFind)
            return Error;
        ec.clear();

        while (true) {
            _stat_loaded = false;
            errno = 0;
            _entry = ::readdir(hFind.get());

            if (!_entry) {
                if (errno != 0) {
                    ec = std::error_code(errno, std::generic_category());
                    return Error;
                }
                return Eof;
            }

            // Пропускаем точки "." и ".."
            if (std::strcmp(_entry->d_name, ".") == 0 || std::strcmp(_entry->d_name, "..") == 0) {
                continue;
            }

            return Result_Ok;
        }
    }

    std::string_view name() const { return _entry ? std::string_view(_entry->d_name) : std::string_view{}; }

    file_time_type last_write_time() const {
        if (!ensure_stat_loaded())
            return file_time_type{};
#ifdef __APPLE__
        return convert_timespec_to_chrono(_stat_buf.st_mtimespec);
#else
        return convert_timespec_to_chrono(_stat_buf.st_mtim);
#endif
    }

    file_time_type change_time() const {
        if (!ensure_stat_loaded()) return file_time_type{};
#ifdef __APPLE__
        return convert_timespec_to_chrono(_stat_buf.st_ctimespec);
#else
        return convert_timespec_to_chrono(_stat_buf.st_ctim);
#endif
    }

    file_time_type access_time() const {
        if (!ensure_stat_loaded()) return file_time_type{};
#ifdef __APPLE__
        return convert_timespec_to_chrono(_stat_buf.st_atimespec);
#else
        return convert_timespec_to_chrono(_stat_buf.st_atim);
#endif
    }
 

    file_time_type creation_time() const {
        if (!ensure_stat_loaded())
            return file_time_type{};
#ifdef __APPLE__
        return convert_timespec_to_chrono(_stat_buf.st_birthtimespec);
#else
        return convert_timespec_to_chrono(_stat_buf.st_ctim);
#endif
    }

    uint64_t get_size() const {
        if (!ensure_stat_loaded())
            return 0;
        return static_cast<uint64_t>(_stat_buf.st_size);
    }

    FileType get_type_follow_symlink() const {
        FileType res;
        if (!_entry || _dir_fd == -1)
            return res;

        // 1. Быстрый путь через d_type
        if (_entry->d_type != DT_UNKNOWN && _entry->d_type != DT_LNK) {
            if (_entry->d_type == DT_DIR)
                res.set_folder();
            return res;
        }

        // 2. Если это ссылка или DT_UNKNOWN — узнаем реальный тип самого объекта (lstat)
        bool is_link = (_entry->d_type == DT_LNK);
        if (!is_link) {
            if (!ensure_stat_loaded())
                return res;
            if (S_ISDIR(_stat_buf.st_mode))
                return res.set_folder();
            is_link = S_ISLNK(_stat_buf.st_mode);
        }

        // 3. Если объект оказался ссылкой — ставим флаг и переходим по ней к цели (stat)
        if (is_link) {
            res.set_symlink();
            struct stat st{};
            if (::fstatat(_dir_fd, _entry->d_name, &st, 0) == 0) {
                if (S_ISDIR(st.st_mode))
                    res.set_folder();
            } else {
                ec = std::error_code(errno, std::generic_category());
            }
        }

        return res;
    }

    FileType get_type() const {
        FileType res;
        if (!_entry)
            return res;

        if (_entry->d_type == DT_DIR)
            res.set_folder();
        else if (_entry->d_type == DT_LNK)
            res.set_symlink();

        return res;
    }
};
