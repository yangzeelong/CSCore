#pragma once

#include <cassert>
#include <cstddef>
#include <memory>
#include <type_traits>
#include <utility>

namespace bbcore {

template <typename Signature>
class FunctionRef;

namespace detail {

template <typename T>
struct IsFunctionRef : std::false_type {};

template <typename Sig>
struct IsFunctionRef<FunctionRef<Sig>> : std::true_type {};

template <typename R, typename Fn, typename... Args>
inline typename std::enable_if<std::is_void<R>::value, void>::type invokeReturn(Fn&& fn,
                                                                                Args&&... args) {
    static_cast<void>(std::forward<Fn>(fn)(std::forward<Args>(args)...));
}

template <typename R, typename Fn, typename... Args>
inline typename std::enable_if<!std::is_void<R>::value, R>::type invokeReturn(Fn&& fn,
                                                                              Args&&... args) {
    return static_cast<R>(std::forward<Fn>(fn)(std::forward<Args>(args)...));
}

template <typename Void, typename R, typename Fn, typename... Args>
struct IsInvocableRImpl : std::false_type {};

template <typename R, typename Fn, typename... Args>
struct IsInvocableRImpl<
    typename std::enable_if<
        std::is_void<R>::value ||
        std::is_convertible<decltype(std::declval<Fn>()(std::declval<Args>()...)), R>::value>::type,
    R,
    Fn,
    Args...> : std::true_type {};

template <typename R, typename Fn, typename... Args>
struct IsInvocableR : IsInvocableRImpl<void, R, Fn, Args...> {};

template <bool IsConst, typename R, typename... Args>
class FunctionRefBase {
protected:
    union Storage {
        void* obj;
        const void* constObj;
        void (*fn)();

        constexpr Storage() noexcept : obj(nullptr) {}
    };

    using Trampoline = R (*)(Storage, Args&&...);

    Storage m_storage;
    Trampoline m_trampoline;

    constexpr FunctionRefBase() noexcept : m_storage(), m_trampoline(nullptr) {}

    template <typename FnPtr>
    static R invokeFnPtr(Storage storage, Args&&... args) {
        FnPtr target = reinterpret_cast<FnPtr>(storage.fn);
        return invokeReturn<R>(target, std::forward<Args>(args)...);
    }

    template <typename Callable>
    static R invokeMutCallable(Storage storage, Args&&... args) {
        Callable* target = static_cast<Callable*>(storage.obj);
        return invokeReturn<R>(*target, std::forward<Args>(args)...);
    }

    template <typename Callable>
    static R invokeConstCallable(Storage storage, Args&&... args) {
        const Callable* target = static_cast<const Callable*>(storage.constObj);
        return invokeReturn<R>(*target, std::forward<Args>(args)...);
    }

    template <typename FnPtr>
    void assignFnPtr(FnPtr ptr) noexcept {
        if (ptr == nullptr) {
            m_storage.fn = nullptr;
            m_trampoline = nullptr;
        } else {
            m_storage.fn = reinterpret_cast<void (*)()>(ptr);
            m_trampoline = &invokeFnPtr<FnPtr>;
        }
    }

    template <typename Callable,
              typename std::enable_if<!std::is_const<Callable>::value, int>::type = 0>
    void assignCallable(Callable& callable) noexcept {
        m_storage.obj = static_cast<void*>(std::addressof(callable));
        m_trampoline = &invokeMutCallable<Callable>;
    }

    template <typename Callable>
    void assignCallable(const Callable& callable) noexcept {
        m_storage.constObj = static_cast<const void*>(std::addressof(callable));
        m_trampoline = &invokeConstCallable<Callable>;
    }

public:
    explicit constexpr operator bool() const noexcept { return m_trampoline != nullptr; }

    R operator()(Args... args) const {
        assert(m_trampoline != nullptr);
        return m_trampoline(m_storage, std::forward<Args>(args)...);
    }
};

}  // namespace detail

// Non-owning, zero-allocation view over any callable matching `R(Args...)`.
// Size is two pointers (type-erased pointer + trampoline). The caller must keep
// the referenced callable alive for the duration of any invocation.
template <typename R, typename... Args>
class FunctionRef<R(Args...)> : public detail::FunctionRefBase<false, R, Args...> {
    using Base = detail::FunctionRefBase<false, R, Args...>;

public:
    constexpr FunctionRef() noexcept = default;
    constexpr FunctionRef(std::nullptr_t) noexcept : Base() {}

    template <typename Fn,
              typename std::enable_if<
                  std::is_function<Fn>::value &&
                      detail::IsInvocableR<R, Fn*, Args...>::value,
                  int>::type = 0>
    FunctionRef(Fn* fn) noexcept {
        this->assignFnPtr(fn);
    }

    template <typename Callable,
              typename Decayed = typename std::decay<Callable>::type,
              typename NonRef = typename std::remove_reference<Callable>::type,
              typename std::enable_if<
                  !detail::IsFunctionRef<Decayed>::value &&
                      !std::is_same<Decayed, std::nullptr_t>::value &&
                      !(std::is_pointer<Decayed>::value &&
                        std::is_function<typename std::remove_pointer<Decayed>::type>::value) &&
                      detail::IsInvocableR<R, NonRef&, Args...>::value,
                  int>::type = 0>
    FunctionRef(Callable&& callable) noexcept {
        this->assignCallable(callable);
    }

    FunctionRef(const FunctionRef&) noexcept = default;
    FunctionRef& operator=(const FunctionRef&) noexcept = default;

    FunctionRef& operator=(std::nullptr_t) noexcept {
        this->m_storage.obj = nullptr;
        this->m_trampoline = nullptr;
        return *this;
    }
};

// Const-qualified variant: only binds to callables invocable through a const reference
// or plain function pointers.
template <typename R, typename... Args>
class FunctionRef<R(Args...) const> : public detail::FunctionRefBase<true, R, Args...> {
    using Base = detail::FunctionRefBase<true, R, Args...>;

public:
    constexpr FunctionRef() noexcept = default;
    constexpr FunctionRef(std::nullptr_t) noexcept : Base() {}

    template <typename Fn,
              typename std::enable_if<
                  std::is_function<Fn>::value &&
                      detail::IsInvocableR<R, Fn*, Args...>::value,
                  int>::type = 0>
    FunctionRef(Fn* fn) noexcept {
        this->assignFnPtr(fn);
    }

    template <typename Callable,
              typename Decayed = typename std::decay<Callable>::type,
              typename ConstNonRef = const typename std::remove_reference<Callable>::type,
              typename std::enable_if<
                  !detail::IsFunctionRef<Decayed>::value &&
                      !std::is_same<Decayed, std::nullptr_t>::value &&
                      !(std::is_pointer<Decayed>::value &&
                        std::is_function<typename std::remove_pointer<Decayed>::type>::value) &&
                      detail::IsInvocableR<R, ConstNonRef&, Args...>::value,
                  int>::type = 0>
    FunctionRef(Callable&& callable) noexcept {
        this->assignCallable(static_cast<ConstNonRef&>(callable));
    }

    FunctionRef(const FunctionRef&) noexcept = default;
    FunctionRef& operator=(const FunctionRef&) noexcept = default;

    FunctionRef& operator=(std::nullptr_t) noexcept {
        this->m_storage.constObj = nullptr;
        this->m_trampoline = nullptr;
        return *this;
    }
};

template <typename Sig>
inline bool operator==(const FunctionRef<Sig>& ref, std::nullptr_t) noexcept {
    return !static_cast<bool>(ref);
}

template <typename Sig>
inline bool operator==(std::nullptr_t, const FunctionRef<Sig>& ref) noexcept {
    return !static_cast<bool>(ref);
}

template <typename Sig>
inline bool operator!=(const FunctionRef<Sig>& ref, std::nullptr_t) noexcept {
    return static_cast<bool>(ref);
}

template <typename Sig>
inline bool operator!=(std::nullptr_t, const FunctionRef<Sig>& ref) noexcept {
    return static_cast<bool>(ref);
}

}  // namespace bbcore
