
#pragma once
#include <span>
#include <vector>
#include <string_view>
#include <system_error>
#include <functional>

#include "../strings_collection/strings_collection.h"
#include "../basic_cpp.h"
#include "../function_ref.h"

// -------------------
// TODO: instead of IMPL go to c++ modules that automaticly hide all includes (like heavy winndows.h)
// And get rid of std::funtions (use template)
// ---------------------

class FolderWatcher {
    struct Impl;
    std::unique_ptr<Impl> pimpl;
    DISALLOW_COPY_MOVE_AND_ASSIGN(FolderWatcher);

   public:
    FolderWatcher();
    ~FolderWatcher();
    enum Action { Added, Deleted, Modified };

    struct FolderChange {
        string2 name;
        Action action;
    };
    void clear();
    std::error_code resubscribe(std::string_view s);
    std::error_code consume_updates(FunctionRef<void(FolderChange&)> func);  
};