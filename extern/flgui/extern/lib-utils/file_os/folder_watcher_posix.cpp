#ifndef _WIN32
#include "folder_watcher.h" // Укажите актуальное имя вашего заголовочного файла

#include <sys/inotify.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <array>
#include <string>
#include <string_view>
#include <system_error>
#include <functional>

struct FolderWatcher::Impl {
    int fd = -1;
    int wd = -1;

    Impl() {
        fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    }

    ~Impl() {
        if (fd >= 0) {
            if (wd >= 0) {
                inotify_rm_watch(fd, wd);
            }
            close(fd);
        }
    }
};

FolderWatcher::FolderWatcher()
    : pimpl(std::make_unique<Impl>()) {
}

FolderWatcher::~FolderWatcher() = default;

void FolderWatcher::clear() {
    if (pimpl->fd < 0) return;

    alignas(inotify_event) std::array<char, 4096> buf;
    while (read(pimpl->fd, buf.data(), buf.size()) > 0) {
        // Вычитываем и отбрасываем все накопившиеся события
    }
}

std::error_code FolderWatcher::resubscribe(std::string_view s) {

    ASSERT_STRING_NULL_TERMINATED(s);

    if (pimpl->fd < 0) {
        return std::error_code(errno, std::generic_category());
    }

    if (pimpl->wd >= 0) {
        inotify_rm_watch(pimpl->fd, pimpl->wd);
        pimpl->wd = -1;
    }

    clear();

    // inotify_add_watch требует null-terminated строку
    constexpr uint32_t mask = IN_CREATE | IN_MOVED_TO |
                              IN_DELETE | IN_MOVED_FROM | IN_DELETE_SELF |
                              IN_MODIFY | IN_ATTRIB;

    pimpl->wd = inotify_add_watch(pimpl->fd, s.data(), mask);
    if (pimpl->wd < 0) {
        return std::error_code(errno, std::generic_category());
    }

    return {};
}

std::error_code FolderWatcher::consume_updates(FunctionRef<void(FolderChange&)> func) {
    if (pimpl->fd < 0 || pimpl->wd < 0) {
        return std::make_error_code(std::errc::bad_file_descriptor);
    }

    alignas(inotify_event) std::array<char, 4096> buf;

    while (true) {
        ssize_t len = read(pimpl->fd, buf.data(), buf.size());
        if (len < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break; // Очередь пуста
            }
            if (errno == EINTR) {
                continue; // Прервано сигналом, повторяем чтение
            }
            return std::error_code(errno, std::generic_category());
        }

        if (len == 0) {
            break;
        }

        const char* ptr = buf.data();
        const char* end = buf.data() + len;

        while (ptr < end) {
            const auto* event = reinterpret_cast<const inotify_event*>(ptr);
            ptr += sizeof(inotify_event) + event->len;

            if (event->mask & IN_Q_OVERFLOW) {
                return std::make_error_code(std::errc::value_too_large);
            }

            if (event->wd != pimpl->wd) {
                continue; // Событие от старого дескриптора наблюдения
            }

            // Игнорируем события самой корневой папки (кроме её удаления), если имя пустое
            if (event->len == 0 && !(event->mask & IN_DELETE_SELF)) {
                continue;
            }

            Action action;
            if (event->mask & (IN_CREATE | IN_MOVED_TO)) {
                action = Action::Added;
            } else if (event->mask & (IN_DELETE | IN_MOVED_FROM | IN_DELETE_SELF)) {
                action = Action::Deleted;
            } else if (event->mask & (IN_MODIFY | IN_ATTRIB)) {
                action = Action::Modified;
            } else {
                continue;
            }

            // Извлекаем имя без завершающих нулей (event->len включает padding)
            std::string_view name_sv = (event->len > 0) ? std::string_view(event->name) : std::string_view{};
            
            FolderChange change{ string2(name_sv), action };
            func(change);
        }
    }

    return {};
}

#endif