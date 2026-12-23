/*
 * SPDX-FileCopyrightText: 2026 StackChan Upgrades contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <atomic>
#include <cstdint>

namespace stackchan::motion {

/** Who may hold the head. One holder at a time. */
enum class LockOwner : uint8_t { None = 0, Imu, Gesture, Tracking };

/**
 * @brief The motion modify lock, with an owner (D-114).
 *
 * A plain bool let any holder free a lock it never took: the shake reaction
 * unlocked the head under face tracking, and a finished gesture could do the same.
 * Only the holder can release. Safe across tasks.
 */
class ModifyLock {
public:
    /** Take the lock if it is free. True if `who` holds it after the call. */
    bool acquire(LockOwner who)
    {
        uint8_t free = (uint8_t)LockOwner::None;
        if (_owner.compare_exchange_strong(free, (uint8_t)who)) return true;
        return free == (uint8_t)who;
    }

    /** Free the lock if `who` holds it. True if it was released. */
    bool release(LockOwner who)
    {
        uint8_t held = (uint8_t)who;
        return who != LockOwner::None && _owner.compare_exchange_strong(held, (uint8_t)LockOwner::None);
    }

    bool locked() const { return _owner.load() != (uint8_t)LockOwner::None; }
    LockOwner owner() const { return (LockOwner)_owner.load(); }

private:
    std::atomic<uint8_t> _owner{(uint8_t)LockOwner::None};
};

}  // namespace stackchan::motion
