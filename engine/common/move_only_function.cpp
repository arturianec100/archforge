#include "common/move_only_function.h"

#include <cstdio>
#include <new>
#include <utility>

#ifndef NDEBUG
#if defined(__EMSCRIPTEN__)
#include <emscripten/em_log.h>// verify
#elif defined(__linux__)
#include <execinfo.h>
#include <unistd.h>
#endif
#endif

namespace arf::detail {

MoveOnlyStorage::MoveOnlyStorage(MoveOnlyStorage&& other) noexcept {
    takeFrom(other);
}

MoveOnlyStorage& MoveOnlyStorage::operator=(MoveOnlyStorage&& other) noexcept {
    if (this != &other) {
        reset();
        takeFrom(other);
    }
    return *this;
}

MoveOnlyStorage::~MoveOnlyStorage() {
    reset();
}

bool MoveOnlyStorage::empty() const noexcept {
    return ops_ == nullptr;
}

void* MoveOnlyStorage::object() noexcept {
    return heap_ != nullptr ? heap_ : static_cast<void*>(buffer_);
}

void* MoveOnlyStorage::acquire(const Ops& ops, bool fitsInline) {
    ops_ = &ops;
    if (fitsInline) {
        return buffer_;
    }
    // verify: aligned operator new under emcc with -fno-exceptions.
    heap_ = ::operator new(ops.size, std::align_val_t{ops.align});
    return heap_;
}

void MoveOnlyStorage::reset() noexcept {
    if (ops_ == nullptr) {
        return;
    }
    ops_->destroy(object());
    if (heap_ != nullptr) {
        ::operator delete(heap_, std::align_val_t{ops_->align});
        heap_ = nullptr;
    }
    ops_ = nullptr;
}

void MoveOnlyStorage::swap(MoveOnlyStorage& other) noexcept {
    MoveOnlyStorage temp(std::move(other));
    other = std::move(*this);
    *this = std::move(temp);
}

void MoveOnlyStorage::takeFrom(MoveOnlyStorage& other) noexcept {
    if (other.ops_ == nullptr) {
        return;
    }
    if (other.heap_ != nullptr) {
        heap_ = other.heap_;
        other.heap_ = nullptr;
    } else {
        other.ops_->relocate(other.buffer_, buffer_);
    }
    ops_ = other.ops_;
    other.ops_ = nullptr;
}

void failEmptyCall() noexcept {
#ifndef NDEBUG
    // Synchronous on purpose: every write is flushed before the trap.
    std::fputs("arf: call of an empty move_only_function (null function pointer)\n", stderr);
    std::fflush(stderr);
#if defined(__EMSCRIPTEN__)
    // verify: EM_LOG_C_STACK prints the C stack; needs a build with function names.
    emscripten_log(EM_LOG_ERROR | EM_LOG_C_STACK, "stack trace:");
#elif defined(__linux__)
    // backtrace_symbols_fd writes straight to the fd with write(), no buffering.
    // Function names need the executable linked with -rdynamic (verify); else addresses.
    void* frames[64];
    const int count = backtrace(frames, 64);
    backtrace_symbols_fd(frames, count, STDERR_FILENO);
#else
    std::fputs("arf: no stack trace on this platform\n", stderr);
#endif
    std::fflush(stderr);
#endif
    __builtin_trap();
}

}// namespace arf::detail
