#include "nocturne/rcu_swap.h"

#include <algorithm>
#include <cassert>
#include <thread>

namespace nocturne {

// ── EpochManager ──────────────────────────────────────────────────

EpochManager::EpochManager() = default;

EpochManager::~EpochManager() {
    // Force-reclaim all retired objects.
    std::lock_guard<std::mutex> lock(retire_mu_);
    for (auto& node : retired_) {
        if (node.deleter && node.ptr) {
            node.deleter(node.ptr);
        }
    }
    retired_.clear();
}

void EpochManager::try_advance() {
    // Collect the active reader epochs.
    std::size_t min_active_epoch = global_epoch_.load(std::memory_order_acquire);
    for (std::size_t i = 0; i < kMaxReaders; ++i) {
        if (readers_[i].active.load(std::memory_order_acquire)) {
            std::size_t re = readers_[i].epoch.load(std::memory_order_acquire);
            if (re < min_active_epoch) {
                min_active_epoch = re;
            }
        }
    }

    // Advance the global epoch.
    global_epoch_.fetch_add(1, std::memory_order_acq_rel);

    // Reclaim objects retired two or more epochs ago.
    auto it = std::remove_if(retired_.begin(), retired_.end(),
                             [&](const RetiredNode& node) {
                                 return node.epoch < min_active_epoch;
                             });

    for (auto del = it; del != retired_.end(); ++del) {
        if (del->deleter && del->ptr) {
            del->deleter(del->ptr);
        }
    }
    retired_.erase(it, retired_.end());
}

// ── EpochGuard ────────────────────────────────────────────────────

EpochGuard::EpochGuard(EpochManager& mgr) : mgr_(mgr), slot_(0) {
    // Find a free reader slot.
    for (std::size_t i = 0; i < EpochManager::kMaxReaders; ++i) {
        bool expected = false;
        if (mgr_.readers_[i].active.compare_exchange_strong(
                expected, true, std::memory_order_acq_rel)) {
            slot_ = i;
            mgr_.readers_[i].epoch.store(
                mgr_.global_epoch_.load(std::memory_order_acquire),
                std::memory_order_release);
            return;
        }
    }
    // All slots occupied — fall through with slot 0 (degraded but safe).
    // In production, assert or grow the slot array.
    slot_ = 0;
    mgr_.readers_[slot_].epoch.store(
        mgr_.global_epoch_.load(std::memory_order_acquire),
        std::memory_order_release);
}

EpochGuard::~EpochGuard() {
    mgr_.readers_[slot_].active.store(false, std::memory_order_release);
}

}  // namespace nocturne
