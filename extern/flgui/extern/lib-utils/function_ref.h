#pragma once
#include <type_traits>
#include <utility>

template <typename Signature>
class FunctionRef;

template <typename Ret, typename... Args>
class FunctionRef<Ret(Args...)> {
    using ErasedFn = Ret(*)(void*, Args...);

    void* obj_ = nullptr;
    ErasedFn fn_ = nullptr;

public:
    // Конструктор от любой лямбды, функтора или обычной функции
    template <typename F>
    requires (!std::is_same_v<std::remove_cvref_t<F>, FunctionRef> &&
    std::is_invocable_r_v<Ret, F&, Args...>)
    FunctionRef(F&& f) noexcept
    : obj_(const_cast<void*>(static_cast<const void*>(std::addressof(f))))
    , fn_([](void* obj, Args... args) -> Ret {
        return (*static_cast<std::remove_reference_t<F>*>(obj))(std::forward<Args>(args)...);
    }) {}

    Ret operator()(Args... args) const {
        return fn_(obj_, std::forward<Args>(args)...);
    }
};
