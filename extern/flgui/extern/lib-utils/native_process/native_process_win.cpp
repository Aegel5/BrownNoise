#ifdef WIN32

#include "run_proc.h"
#include <windows.h>

#include "../string_conv.h"

bool native_process::run_process_forget(const ProcessArgs& args, std::string_view working_dir) {
    if (args.empty()) return false;

    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = { 0 };

    std::wstring cmd_line;
    
    // Оптимизация: резервируем память одним куском, чтобы избежать реалокаций
    auto argv = args.get_all_sv_z();

    size_t total_reserve = 0;
    for (const auto& arg : argv) {
        total_reserve += arg.size() + 3; // +3 под возможные кавычки и пробел
    }
    cmd_line.reserve(total_reserve);

    // Собираем аргументы напрямую в cmd_line
    for (int i = -1; const auto& arg : argv) {
        i++;

        // Проверяем, нужен ли охват кавычками (есть пробел и кавычек ещё нет)
        bool need_quotes = (arg.find(' ') != std::string::npos) && 
                           (arg.empty() || arg.front() != '"' || arg.back() != '"');

        auto warg = string_conv::utf8_to_wstring(arg);

        if (need_quotes) {
            cmd_line.push_back(L'"');
            cmd_line.append(warg);
            cmd_line.push_back(L'"');
        } else {
            cmd_line.append(warg);
        }

        // Добавляем пробел между аргументами
        if (i + 1 < args.size()) {
            cmd_line.push_back(L' ');
        }
    }

    std::wstring work_dir {};
    if(!working_dir.empty()){
        work_dir = string_conv::utf8_to_wstring(working_dir);
    }

    // CREATE_NEW_CONSOLE создает независимое окно и не блокирует текущий поток
    BOOL success = CreateProcessW(
        nullptr, 
        cmd_line.data(), // Передаем указатель на внутренний буфер
        nullptr, nullptr, FALSE, 
        CREATE_NEW_CONSOLE, 
        nullptr, work_dir.data(), &si, &pi
    );

    if (success) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        return true;
    }

    return false;
}

#endif
