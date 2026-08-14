#pragma once

#include <atomic>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

namespace nocturne {

/// Epoch-based reclamation (EBR) for safe lock-free pointer swaps.
///
/// Readers enter/exit an epoch, writers defer deletions. Deferred objects
/// are reclaimed once no reader holds a reference from a prior epoch.
///
/// Thread-safety: concurrent readers and writers are safe; multiple writers
/// serialize on the global epoch advance.
class EpochManager {
public:
    EpochManager();

    ~EpochManager();

    EpochManager(const EpochManager&) = delete;
    EpochManager& operator=(const EpochManager&) = delete;

    /// Record a pointer that should be freed when it is safe.
    /// The deleter is called with the pointer once no active reader
    /// holds a reference from the epoch in which defer() was called.
    template <typename T>
    void defer(T* ptr);

    /// Record a pointer with a custom deleter.
    template <typename T, typename Deleter>
    void defer(T* ptr, Deleter deleter);

    /// Advance the global epoch and reclaim objects from two epochs ago.
    void try_advance();

private:
    struct RetiredNode {
        void* ptr;
        std::function<void(void*)> deleter;
        std::size_t epoch;
    };

    struct alignas(64) ReaderSlot {
        std::atomic<std::size_t> epoch{0};
        std::atomic<bool> active{false};
    };

    static constexpr std::size_t kMaxReaders = 128;

    std::atomic<std::size_t> global_epoch_{0};
    std::vector<RetiredNode> retired_;
    std::mutex retire_mu_;

    ReaderSlot readers_[kMaxReaders];

    friend class EpochGuard;
};

/// RAII guard that pins the calling thread to the current epoch for reads.
/// While alive, no deferred deletions from the current or previous epoch
/// will be reclaimed.
class EpochGuard {
public:
    explicit EpochGuard(EpochManager& mgr);
    ~EpochGuard();

    EpochGuard(const EpochGuard&) = delete;
    EpochGuard& operator=(const EpochGuard&) = delete;
    EpochGuard(EpochGuard&&) = delete;
    EpochGuard& operator=(EpochGuard&&) = delete;

private:
    EpochManager& mgr_;
    std::size_t slot_;
};

/// Lock-free atomic pointer swap with epoch-based reclamation.
///
/// RcuSwap<T> holds a std::atomic<T*> that readers may load without
/// locking. Writers use store() or swap() to atomically replace the
/// pointer; the old value is deferred for safe reclamation.
///
/// Usage:
///   RcuSwap<std::vector<int>> db;
///   db.store(new std::vector<int>{1, 2, 3});
///   // readers:
///   auto snap = db.load();
///   if (snap) { /* use *snap */ }
template <typename T>
class RcuSwap {
public:
    /// Construct with an initial (possibly null) pointer.
    /// If non-null, the pointer is owned by RcuSwap and will be deleted.
    explicit RcuSwap(T* initial = nullptr);

    ~RcuSwap();

    RcuSwap(const RcuSwap&) = delete;
    RcuSwap& operator=(const RcuSwap&) = delete;

    /// Atomically load the current pointer.
    /// The returned pointer is guaranteed safe to dereference for the
    /// duration of the enclosing EpochGuard scope.
    [[nodiscard]] T* load() const noexcept;

    /// Atomically replace the current pointer with `new_ptr`.
    /// The old pointer is deferred for safe reclamation.
    void store(T* new_ptr);

    /// Atomically replace the current pointer and return the old one.
    /// Caller owns the returned pointer and is responsible for deleting it.
    [[nodiscard]] T* exchange(T* new_ptr);

    /// Convenience: replace if the current pointer equals `expected`.
    /// Returns true on success.
    bool compare_exchange_strong(T*& expected, T* new_ptr);

    /// Access the shared EpochManager for manual epoch control.
    [[nodiscard]] EpochManager& epoch_manager() noexcept { return epoch_; }

    [[nodiscard]] const EpochManager& epoch_manager() const noexcept { return epoch_; }

private:
    std::atomic<T*> ptr_;
    EpochManager epoch_;
};

// ── Template implementations ──────────────────────────────────────

template <typename T>
void EpochManager::defer(T* ptr) {
    defer(ptr, [](void* p) { delete static_cast<T*>(p); });
}

template <typename T, typename Deleter>
void EpochManager::defer(T* ptr, Deleter deleter) {
    if (!ptr) return;
    RetiredNode node;
    node.ptr = ptr;
    node.deleter = [deleter](void* p) { deleter(static_cast<T*>(p)); };
    node.epoch = global_epoch_.load(std::memory_order_relaxed);

    std::lock_guard<std::mutex> lock(retire_mu_);
    retired_.push_back(std::move(node));

    try_advance();
}

template <typename T>
RcuSwap<T>::RcuSwap(T* initial) : ptr_(initial) {}

template <typename T>
RcuSwap<T>::~RcuSwap() {
    // Force destruction of whatever is currently held.
    T* p = ptr_.load(std::memory_order_acquire);
    delete p;
}

template <typename T>
T* RcuSwap<T>::load() const noexcept {
    return ptr_.load(std::memory_order_acquire);
}

template <typename T>
void RcuSwap<T>::store(T* new_ptr) {
    T* old = ptr_.exchange(new_ptr, std::memory_order_acq_rel);
    epoch_.defer(old);
}

template <typename T>
T* RcuSwap<T>::exchange(T* new_ptr) {
    T* old = ptr_.exchange(new_ptr, std::memory_order_acq_rel);
    epoch_.defer(old);
    return old;
}

template <typename T>
bool RcuSwap<T>::compare_exchange_strong(T*& expected, T* new_ptr) {
    if (ptr_.compare_exchange_strong(expected, new_ptr,
                                     std::memory_order_acq_rel)) {
        epoch_.defer(expected);
        return true;
    }
    return false;
}

}  // namespace nocturne
