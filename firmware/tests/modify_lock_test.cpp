// Host test for the owner-based motion lock (D-114).
#include "stackchan/motion/modify_lock.h"
#include <cassert>
#include <cstdio>

using namespace stackchan::motion;

int main()
{
    ModifyLock lock;
    assert(!lock.locked());

    // Tracking takes the head. The shake reaction cannot take it, and cannot free it.
    assert(lock.acquire(LockOwner::Tracking));
    assert(!lock.acquire(LockOwner::Imu));
    assert(!lock.release(LockOwner::Imu));
    assert(lock.locked() && lock.owner() == LockOwner::Tracking);

    // A gesture that never got the lock leaves it alone when it ends.
    assert(!lock.release(LockOwner::Gesture));
    assert(lock.owner() == LockOwner::Tracking);

    // Taking it twice is fine; one release frees it.
    assert(lock.acquire(LockOwner::Tracking));
    assert(lock.release(LockOwner::Tracking));
    assert(!lock.locked());
    assert(!lock.release(LockOwner::Tracking));

    // Free again: the next one in gets it.
    assert(lock.acquire(LockOwner::Imu));
    assert(!lock.acquire(LockOwner::Gesture));
    assert(lock.release(LockOwner::Imu));

    // None is not an owner.
    assert(!lock.release(LockOwner::None));
    assert(!lock.locked());

    std::puts("modify_lock_test OK");
    return 0;
}
