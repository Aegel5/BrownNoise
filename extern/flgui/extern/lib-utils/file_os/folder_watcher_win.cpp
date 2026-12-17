
#ifdef _WIN32
#include "../win_include.h"

#include <iostream>
#include <queue>
#include <string>
#include <vector>

#include "../string_conv.h"

#include "folder_watcher.h"

class FolderWatcher::Impl {
    // Вставьте это в объявление класса/структуры
    HANDLE hDir = INVALID_HANDLE_VALUE;
    OVERLAPPED overlapped = {};
    alignas(DWORD) std::array<BYTE, 64 * 1024> buffer;

    std::error_code request_next_change() {
        // Важно: обнуляем структуру overlapped, сохраняя hEvent
        HANDLE hEventTmp = overlapped.hEvent;
        overlapped = {};
        overlapped.hEvent = hEventTmp;

        // Запускаем асинхронную операцию
        BOOL success = ReadDirectoryChangesW(
            hDir, buffer.data(), static_cast<DWORD>(buffer.size()),
            FALSE,  // TRUE = включая подпапки
            FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_SIZE,
            NULL, &overlapped, NULL);

        if (!success && GetLastError() != ERROR_IO_PENDING) {
            return make_error_code_from_last_error();
        }
        return {};
    }

    void ProcessBuffer(std::move_only_function<void(FolderChange&)> func) {
        size_t offset = 0;
        while (true) {
            // Обязательно проверяем, чтобы offset не вылетел за границы буфера (безопасность!)
            if (offset + sizeof(FILE_NOTIFY_INFORMATION) > buffer.size()) {
                break;
            }

            PFILE_NOTIFY_INFORMATION pNotify = reinterpret_cast<PFILE_NOTIFY_INFORMATION>(&buffer[offset]);

            FolderChange change;
            // Расскомментируйте заполнение, когда исправите цикл:
            // change.name.assign(pNotify->FileName, pNotify->FileNameLength / sizeof(WCHAR));
            // change.action = pNotify->Action;

            func(change);

            // Если это была последняя запись, NextEntryOffset равен 0 — выходим из цикла
            if (pNotify->NextEntryOffset == 0) {
                break;
            }

            // Переходим к следующему элементу
            offset += pNotify->NextEntryOffset;
        }
    }

   public:
    void clear() {
        if (hDir != INVALID_HANDLE_VALUE) {
            // CloseHandle автоматически делает CancelIo внутри ОС
            CloseHandle(hDir);
            hDir = INVALID_HANDLE_VALUE;
        }

        // 3. Уничтожаем СТАРЫЙ event. Переиспользовать его НЕЛЬЗЯ,
        // так как на него завязана отмененная операция в ядре ОС.
        if (overlapped.hEvent) {
            CloseHandle(overlapped.hEvent);
            overlapped.hEvent = NULL;
        }
        overlapped = {};
    }

    ~Impl() { clear(); }

    // Запуск слежения за папкой

    std::error_code resubscribe(std::string_view s) {
        clear();

        if (s.empty())
            return std::make_error_code(std::errc::operation_not_permitted);

        // 4. Создаем АБСОЛЮТНО НОВЫЙ event для чистого старта
        overlapped.hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
        if (!overlapped.hEvent) {
            return make_error_code_from_last_error();
        }

        wstring256z buf = string_conv::utf8_to_wstring<wstring256z>(s);

        hDir = CreateFileW(buf.c_str(), FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                           OPEN_EXISTING,
                           FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED,  // Асинхронный флаг!
                           NULL);

        if (hDir == INVALID_HANDLE_VALUE) {
            return make_error_code_from_last_error();
        }

        return request_next_change();
    }
    std::error_code consume_updates(std::move_only_function<void(FolderChange&)> func) {
        // Проверяем, завершилась ли асинхронная операция Windows
        if (HasOverlappedIoCompleted(&overlapped)) {
            DWORD bytesTransferred = 0;
            // Получаем результат без блокировки (последний аргумент FALSE)
            if (!GetOverlappedResult(hDir, &overlapped, &bytesTransferred, FALSE)) {
                return make_error_code_from_last_error();
            }
            if (bytesTransferred == 0) {
                return std::make_error_code(std::errc::io_error);
            }

            ProcessBuffer(std::move(func));  // Переносим данные в changeQueue
            ResetEvent(overlapped.hEvent);   // Сбрасываем сигнал события
            return request_next_change();    // Сразу же заряжаем ОС на поиск следующих изменений
        }
        return {};
    }
};

FolderWatcher::FolderWatcher() : pimpl(std::make_unique<Impl>()) {}
FolderWatcher::~FolderWatcher() = default;
std::error_code FolderWatcher::consume_updates(std::move_only_function<void(FolderChange&)> func) {
    return pimpl->consume_updates(std::move(func));
}
void FolderWatcher::clear() {
    return pimpl->clear();
}

// Реализация методов
std::error_code FolderWatcher::resubscribe(std::string_view s) {
    return pimpl->resubscribe(s);
}
#endif