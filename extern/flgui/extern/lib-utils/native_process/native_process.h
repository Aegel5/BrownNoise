#pragma once

#include <ranges>
#include <string>
#include <string_view>
#include <vector>
#include <variant>

#include "process_args.h"

namespace native_process {

bool run_process_forget(const ProcessArgs& args, std::string_view working_dir = {});
}  // namespace native_process