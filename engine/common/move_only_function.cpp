#include "common/move_only_function.h"

#include "diagnostics/stacktrace.h"

#include <cstdio>
#include <new>
#include <utility>

namespace arf::detail {

MoveOnlyStorage::MoveOnlyStorage(MoveOnlyStorage&& other) noexcept {
    take_from(other);
}

MoveOnlyStorage& MoveOnlyStorage::operator=(MoveOnlyStorage&& other) noexcept {
    if (this != &other) {
        reset();
        take_from(other);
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

void* MoveOnlyStorage::acquire(const Ops& ops, const bool fits_inline) {
    ops_ = &ops;
    if (fits_inline) {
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

void MoveOnlyStorage::take_from(MoveOnlyStorage& other) noexcept {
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

void fail_empty_call() {
#ifndef NDEBUG
    // Synchronous on purpose: write is flushed before the trap.
    std::fputs("arf: call of an empty move_only_function (null function pointer)\n", stderr);
    std::fputs(diagnostics::stacktrace().c_str(), stderr);
    std::fflush(stderr);
#endif
    __builtin_trap();
}

}// namespace arf::detail
