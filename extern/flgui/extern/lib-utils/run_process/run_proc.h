#include <string>
#include <span>

namespace native_process{
    bool run_process_forget(std::span<std::string> args, std::string_view working_dir = {});
}