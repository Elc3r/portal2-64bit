#ifndef VPHYSICS_BRINGUP_STUBS_H
#define VPHYSICS_BRINGUP_STUBS_H

#include "tier0/dbg.h"
#include <atomic>

// Deliberate temporary Portal 2 compatibility stubs. These do not implement
// prediction, alternate gravity or the other missing gameplay behavior.
// Warn once per entry point so callers cannot mistake this for full support.
#define VPHYSICS_BRINGUP_STUB() do { \
    static std::atomic_flag warned = ATOMIC_FLAG_INIT; \
    if (!warned.test_and_set(std::memory_order_relaxed)) \
        Warning("VPHYSICS BRINGUP STUB: %s\n", __FUNCTION__); \
} while (0)

#endif
