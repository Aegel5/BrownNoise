#pragma once

#include <utility>  // Необходим для std::forward и std::move

#include "basic_cpp.h"

template <typename F>
class ScopeGuard {
    
    F func;
    DISALLOW_COPY_MOVE_AND_ASSIGN(ScopeGuard);

   public:
    ScopeGuard(F&& f, typename std::enable_if<!std::is_lvalue_reference<F>::value, int>::type = 0) : func(s_move(f)) {}
    ~ScopeGuard() noexcept { func(); }
};