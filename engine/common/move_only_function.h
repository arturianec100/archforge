#pragma once

#include <concepts>
#include <cstddef>
#include <functional>
#include <new>
#include <type_traits>
#include <utility>

namespace arf {

namespace detail {

// Type-erased storage of move_only_function: a small buffer or one heap block.
// Not for direct use. Definitions are in move_only_function.cpp.
class MoveOnlyStorage {
public:
    static constexpr std::size_t BUFFER_SIZE = 3 * sizeof(void*);
    static constexpr std::size_t BUFFER_ALIGN = alignof(void*);

    // Per-callable-type operations, built by the template below.
    struct Ops {
        // Move-constructs the callable at `to` from the one at `from`, then destroys the source.
        void (*relocate)(void* from, void* to) noexcept;
        void (*destroy)(void* object) noexcept;
        std::size_t size;
        std::size_t align;
    };

    MoveOnlyStorage() noexcept = default;
    MoveOnlyStorage(MoveOnlyStorage&& other) noexcept;
    MoveOnlyStorage& operator=(MoveOnlyStorage&& other) noexcept;
    MoveOnlyStorage(const MoveOnlyStorage&) = delete;
    MoveOnlyStorage& operator=(const MoveOnlyStorage&) = delete;
    ~MoveOnlyStorage();

    bool empty() const noexcept;

    // Address of the stored callable. Not valid if empty.
    void* object() noexcept;

    // Precondition: empty. Reserves room for one callable (inline or on the heap) and
    // returns its address. The caller constructs the callable there at once.
    void* acquire(const Ops& ops, bool fits_inline);

    // Destroys the callable and frees the heap block, if any. Afterwards: empty.
    void reset() noexcept;

    void swap(MoveOnlyStorage& other) noexcept;

private:
    // Precondition: this is empty.
    void take_from(MoveOnlyStorage& other) noexcept;

    alignas(BUFFER_ALIGN) unsigned char buffer_[BUFFER_SIZE];
    void* heap_ = nullptr;
    const Ops* ops_ = nullptr;
};

template <class F>
void relocate_inline(void* from, void* to) noexcept {
    F* source = static_cast<F*>(from);
    ::new (to) F(std::move(*source));
    source->~F();
}

template <class F>
void destroy_object(void* object) noexcept {
    static_cast<F*>(object)->~F();
}

template <class F>
inline constexpr MoveOnlyStorage::Ops MOVE_ONLY_OPS = {
    &relocate_inline<F>, &destroy_object<F>, sizeof(F), alignof(F)};

// A callable lives in the buffer if it fits and moving it cannot fail.
template <class F>
inline constexpr bool STORED_INLINE = sizeof(F) <= MoveOnlyStorage::BUFFER_SIZE &&
                                      alignof(F) <= MoveOnlyStorage::BUFFER_ALIGN &&
                                      std::is_nothrow_move_constructible_v<F>;

// Called when an empty move_only_function is invoked (B6). Never returns.
// Debug: message and stack trace to stderr, written and flushed, then trap.
// Release: trap only, no strings in the binary. Defined in move_only_function.cpp.
[[noreturn]] void fail_empty_call() noexcept;

}// namespace detail

// Plain signature only: R(Args...). No const, noexcept or reference variants.
// Later it may become an alias of std::move_only_function (C++23, Polyfills in conventions.md).
template <class Signature>
class move_only_function;

template <class R, class... Args>
class move_only_function<R(Args...)> {
public:
    move_only_function() noexcept = default;// empty (B6)

    move_only_function(std::nullptr_t) noexcept {
    }

    move_only_function(move_only_function&& other) noexcept
        : storage_(std::move(other.storage_)), invoke_(std::exchange(other.invoke_, nullptr)) {
    }

    move_only_function(const move_only_function&) = delete;

    template <class F>
        requires(!std::same_as<std::remove_cvref_t<F>, move_only_function> &&
                 std::is_move_constructible_v<std::decay_t<F>> &&
                 std::is_invocable_r_v<R, std::decay_t<F>&, Args...>)
    move_only_function(F&& callable) {
        using Callable = std::decay_t<F>;
        void* where = storage_.acquire(detail::MOVE_ONLY_OPS<Callable>,
                                       detail::STORED_INLINE<Callable>);
        ::new (where) Callable(std::forward<F>(callable));
        invoke_ = &invoke_object<Callable>;
    }

    ~move_only_function() = default;

    // The source becomes empty (B7).
    move_only_function& operator=(move_only_function&& other) noexcept {
        if (this != &other) {
            storage_ = std::move(other.storage_);
            invoke_ = std::exchange(other.invoke_, nullptr);
        }
        return *this;
    }

    move_only_function& operator=(std::nullptr_t) noexcept {
        storage_.reset();
        invoke_ = nullptr;
        return *this;
    }

    explicit operator bool() const noexcept {
        return invoke_ != nullptr;
    }

    friend bool operator==(const move_only_function& fn, std::nullptr_t) noexcept {
        return fn.invoke_ == nullptr;
    }

    // Precondition: not empty (B6). Contract class 3 of conventions.md, but `check` is not used
    // here (common cannot depend on logging): calling an empty one reports (debug) and traps.
    // Not const, like std::move_only_function<R(Args...)>.
    R operator()(Args... args) {
        if (invoke_ == nullptr) [[unlikely]] {
            detail::fail_empty_call();
        }
        return invoke_(storage_.object(), std::forward<Args>(args)...);
    }

    void swap(move_only_function& other) noexcept {
        storage_.swap(other.storage_);
        std::swap(invoke_, other.invoke_);
    }

private:
    template <class Callable>
    static R invoke_object(void* object, Args... args) {
        if constexpr (std::is_void_v<R>) {
            std::invoke(*static_cast<Callable*>(object), std::forward<Args>(args)...);
        } else {
            return std::invoke(*static_cast<Callable*>(object), std::forward<Args>(args)...);
        }
    }

    detail::MoveOnlyStorage storage_;
    R (*invoke_)(void*, Args...) = nullptr;
};

}// namespace arf
