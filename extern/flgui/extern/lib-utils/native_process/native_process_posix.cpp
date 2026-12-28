#ifndef WIN32

#include "run_proc.h"

#include <sys/wait.h>
#include <unistd.h>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace native_process {
bool run_process_forget(const ProcessArgs& args, std::string_view working_dir) {
    if (args.empty())
        return false;

    // 1. Готовим массив указателей и нуль-терминированную строку пути ДО fork().
    auto argv = args.get_all_argv();

    std::string dir_str;
    if (!working_dir.empty()) {
        dir_str = working_dir;  // Гарантируем '\0' в конце и отсутствие аллокаций после fork()
    }

    // 2. Первый fork
    pid_t pid = fork();

    if (pid < 0) {
        return false;
    } else if (pid == 0) {
        // --- Мы внутри первого дочернего процесса ---

        // Меняем рабочую директорию до второго fork (или внутри «внука»).
        // Если папка не существует или нет прав, сразу завершаем процесс с ошибкой.
        if (!dir_str.empty()) {
            if (::chdir(dir_str.c_str()) != 0) {
                _exit(1);
            }
        }

        pid_t grandchild = fork();

        if (grandchild < 0) {
            _exit(1);
        } else if (grandchild > 0) {
            _exit(0);
        }

        // --- Мы внутри «внука» ---
        execvp(argv[0], argv.data());

        // Сюда попадем только если execvp завершился ошибкой
        _exit(1);
    } else {
        // --- Мы внутри основного родительского процесса ---
        int status;
        waitpid(pid, &status, 0);
        return true;
    }
}
}  // namespace native_process

#endif