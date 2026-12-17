#include <string>
#include <ranges>

namespace clipboard{
    std::string get_string();
    void set_string(std::string_view);
    void set_files_to_copy();
}