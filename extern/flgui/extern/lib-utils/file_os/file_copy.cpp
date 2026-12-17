
#include "../string_conv.h"
#include "../strings_collection/strings_collection.h"
#include "file_os.h"
#include "../basic_cpp.h"

#ifdef _WIN32
#include "../win_include.h"
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#endif

#include <atomic>
#include <functional>
#include <iostream>
#include <string>

// Сигнатура callback-функции: (текущий_размер, общий_размер) -> возвращает true, если нужно продолжить

// -------------- WINDOWS
#ifdef _WIN32
// Функция-прослойка для связи WinAPI с C++ callback'ом
static DWORD CALLBACK WinApiProgressRoutine(LARGE_INTEGER TotalFileSize,
                                            LARGE_INTEGER TotalBytesTransferred,
                                            LARGE_INTEGER StreamSize,
                                            LARGE_INTEGER StreamBytesTransferred,
                                            DWORD dwStreamNumber,
                                            DWORD dwCallbackReason,
                                            HANDLE hSourceFile,
                                            HANDLE hDestinationFile,
                                            LPVOID lpData) {
    if (lpData) {
        auto* callback = static_cast<file_os::CopyProgressCallback*>(lpData);
        // Вызываем пользовательский callback. Если он вернет false, Windows отменит копирование.
        if (!(*callback)(TotalBytesTransferred.QuadPart, TotalFileSize.QuadPart)) {
            return PROGRESS_CANCEL;
        }
    }
    return PROGRESS_CONTINUE;
}

std::error_code file_os::copy_file(std::string_view from,
                                   std::string_view to,
                                   bool allow_rewrite,
                                   bool forceReadOnly,
                                   CopyProgressCallback callback) {
    wstring256z from_;
    wstring256z to_;

    string_conv::utf8_to_wstring(from, from_);
    string_conv::utf8_to_wstring(to, to_);

    BOOL cancelFlag = FALSE;

    auto copy = [&]() {
        auto res = CopyFileExW(from_.c_str(), to_.c_str(),
                               callback ? WinApiProgressRoutine : nullptr,  // Передаем прослойку, если callback задан
                               &callback,                                   // Передаем указатель на сам callback в lpData
                               &cancelFlag,  // Дополнительный флаг отмены (не используем, так как отменяем через callback)
                               !allow_rewrite ? COPY_FILE_FAIL_IF_EXISTS : 0);
        return res;
    };

    if (copy()) {
        return {};
    }

    if (forceReadOnly && GetLastError() == ERROR_ACCESS_DENIED) {
        DWORD attributes = GetFileAttributesW(to_.c_str());

        // Если файл действительно существует и у него есть атрибут READONLY или HIDDEN
        if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_READONLY)) {
            // Сбрасываем ReadOnly, чтобы дать CopyFileExW сделать свою работу

            if (SetFileAttributesW(to_.c_str(), FILE_ATTRIBUTE_NORMAL)) {
                if (copy()) {
                    return {};  // second pass is OK!
                }

                // restore old attributes
                SetFileAttributesW(to_.c_str(), attributes);
            }
        }
        return make_error_code_from_last_error(ERROR_ACCESS_DENIED);  // restore original error
    }

    return make_error_code_from_last_error();
}

#endif

// -------------- LINUX

#ifndef _WIN32

namespace file_os {

namespace {
struct UniqueFd {
    int fd = -1;
    ~UniqueFd() { if (fd >= 0) close(fd); }
    UniqueFd(const UniqueFd&) = delete;
    UniqueFd& operator=(const UniqueFd&) = delete;
    explicit UniqueFd(int f) noexcept : fd(f) {}
};

// Вызывается только если copy_file_range не поддерживается (FUSE, /proc и т.д.)
[[gnu::noinline]]
std::error_code copy_fallback_loop(int in_fd,
                                   int out_fd,
                                   const char* to_c_str,
                                   uint64_t copied,
                                   uint64_t total_size,
                                   CopyProgressCallback callback) {
    std::array<char, 128 * 1024> buf;

    while (true) {
        ssize_t n = read(in_fd, buf.data(), buf.size());
        if (n < 0) {
            if (errno == EINTR) continue;
            return std::error_code(errno, std::generic_category());
        }
        if (n == 0) {
            break;
        }

        size_t written = 0;
        while (written < static_cast<size_t>(n)) {
            ssize_t w = write(out_fd, buf.data() + written, static_cast<size_t>(n) - written);
            if (w < 0) {
                if (errno == EINTR) continue;
                return std::error_code(errno, std::generic_category());
            }
            written += static_cast<size_t>(w);
        }

        copied += static_cast<uint64_t>(n);

        if (!callback(copied, total_size)) {
            unlink(to_c_str);
            return std::make_error_code(std::errc::operation_canceled);
        }
    }

    return {};
}
} // namespace

std::error_code copy_file(std::string_view from,
                          std::string_view to,
                          bool allow_rewrite,
                          bool forceReadOnly,
                          CopyProgressCallback callback) {

    ASSERT_STRING_NULL_TERMINATED(from);
    ASSERT_STRING_NULL_TERMINATED(to);

    const char* from_c_str = from.data();
    const char* to_c_str = to.data();

    UniqueFd in_fd(open(from_c_str, O_RDONLY | O_CLOEXEC));
    if (in_fd.fd < 0) {
        return std::error_code(errno, std::generic_category());
    }

    struct stat st{};
    if (fstat(in_fd.fd, &st) < 0) {
        return std::error_code(errno, std::generic_category());
    }
    if (S_ISDIR(st.st_mode)) {
        return std::make_error_code(std::errc::is_a_directory);
    }

    const uint64_t total_size = static_cast<uint64_t>(st.st_size);

    if (!callback(0, total_size)) {
        return std::make_error_code(std::errc::operation_canceled);
    }    

    if (allow_rewrite && forceReadOnly) {
        struct stat dst_st{};
        if (stat(to_c_str, &dst_st) == 0 && (dst_st.st_mode & S_IWUSR) == 0) {
            chmod(to_c_str, dst_st.st_mode | S_IWUSR);
        }
    }

    int out_flags = O_WRONLY | O_CREAT | O_CLOEXEC;
    out_flags |= allow_rewrite ? O_TRUNC : O_EXCL;

    UniqueFd out_fd(open(to_c_str, out_flags, st.st_mode & 07777));
    if (out_fd.fd < 0) {
        return std::error_code(errno, std::generic_category());
    }

    constexpr size_t kChunkSize = 2 * 1024 * 1024;
    uint64_t copied = 0;

    while (copied < total_size || total_size == 0) {
        ssize_t n = copy_file_range(in_fd.fd, nullptr, out_fd.fd, nullptr, kChunkSize, 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            if (copied == 0 && (errno == EXDEV || errno == ENOSYS || errno == EOPNOTSUPP || errno == EINVAL)) {
                return copy_fallback_loop(in_fd.fd, out_fd.fd, to_c_str, copied, total_size, callback);
            }
            return std::error_code(errno, std::generic_category());
        }

        if (n == 0) {
            break;
        }

        copied += static_cast<uint64_t>(n);

        if (!callback(copied, total_size)) {
            unlink(to_c_str);
            return std::make_error_code(std::errc::operation_canceled);
        }
    }

    return {};
}



}  // namespace file_os

// copy_file_range - already do FICLONE under hood
// #include <linux/fs.h>
// #include <sys/ioctl.h>
// // Мгновенный клон всего файла на Btrfs/XFS. Отмена не нужна, так как это занимает 0 секунд.
// int result = ioctl(dest_fd, FICLONE, src_fd);

#endif
