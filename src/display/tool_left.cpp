// SPDX-License-Identifier: MPL-2.0
/* The end of a tool run by layer_tool::runTool(), awaited without blocking: the caller's wait
 * hook is called meanwhile, the wait has a limit, and a tool that has not ended by then is
 * left here for the calls that follow to collect. */
#include "layer_tool.hpp"

#include "nbt/core/mutex.hpp"
#include "nbt/core/system.hpp"
#include "nbt/display/layer_manager.hpp"

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>

namespace nbt {
namespace display {
namespace {

// A tool still running this long after its start is ended (SIGKILL): LayerManagerControl
// answers in well under a second, and a call gives up after 4 s at most.
const uint64_t kOutliveMs = 10000;
const unsigned kLeftMax = 8, kHookEveryMs = 100, kPauseMaxMs = 32;

struct Left {
    pid_t pid;
    uint64_t startedMs;
    bool killed;
};

core::StaticMutex leftLock = NBT_STATIC_MUTEX_INITIALIZER;
Left left[kLeftMax];
unsigned leftCount = 0;

// 1 ended (its status in `status`), 0 still running, -1 not ours to wait for.
int ended(pid_t pid, int *status) {
    pid_t result;
    do {
        result = waitpid(pid, status, WNOHANG);
    } while (result < 0 && errno == EINTR);
    return result == pid ? 1 : (result < 0 ? -1 : 0);
}

// Collects the tools left that have ended and ends those that are too old (or all, with
// `endAll`). Returns how many remain.
unsigned sweep(uint64_t nowMs, bool endAll) {
    core::LockGuard guard(leftLock);
    unsigned kept = 0;
    for (unsigned i = 0; i < leftCount; ++i) {
        Left tool = left[i];
        int status = 0;
        if (ended(tool.pid, &status)) {
            continue;
        }
        const bool old = nowMs >= tool.startedMs && nowMs - tool.startedMs >= kOutliveMs;
        if (!tool.killed && (old || endAll)) {
            (void)kill(tool.pid, SIGKILL);
            tool.killed = true;
        }
        left[kept++] = tool;
    }
    leftCount = kept;
    return kept;
}

// Short at first (a tool ends as it closes its output), then up to 32 ms; the hook at most
// every 100 ms. False once `deadlineMs` has passed.
struct Pacer {
    explicit Pacer(uint64_t deadline) : deadlineMs(deadline), hookMs(0), pauseMs(1) {
    }
    bool wait(uint64_t &nowMs) {
        const core::Result<uint64_t> now = core::monotonicMs();
        if (!now.get() || now.value() >= deadlineMs) {
            return false;
        }
        nowMs = now.value();
        if (nowMs >= hookMs) {
            layer_tool::callWaitHook();
            hookMs = nowMs + kHookEveryMs;
        }
        (void)poll(NULL, 0, static_cast<int>(pauseMs));
        pauseMs = pauseMs * 2 > kPauseMaxMs ? kPauseMaxMs : pauseMs * 2;
        return true;
    }
    uint64_t deadlineMs, hookMs;
    unsigned pauseMs;
};

} // namespace

namespace layer_tool {

bool awaitRoom(uint64_t nowMs, uint64_t deadlineMs) {
    Pacer pacer(deadlineMs);
    while (sweep(nowMs, false) >= kLeftMax) {
        if (!pacer.wait(nowMs)) {
            return false;
        }
    }
    return true;
}

bool awaitExit(pid_t pid, uint64_t deadlineMs, int *status) {
    Pacer pacer(deadlineMs);
    uint64_t nowMs = 0;
    for (;;) {
        const int result = ended(pid, status);
        if (result) {
            if (result < 0) {
                *status = -1; // collected elsewhere: no status to give
            }
            return true;
        }
        if (!pacer.wait(nowMs)) {
            return false;
        }
    }
}

void leave(pid_t pid, uint64_t startedMs, bool killed) {
    core::LockGuard guard(leftLock);
    if (leftCount < kLeftMax) { // awaitRoom() made room; two threads at once may still fill it
        const Left tool = {pid, startedMs, killed};
        left[leftCount++] = tool;
    } else {
        (void)kill(pid, SIGKILL); // not kept: its parent's end collects it
    }
}

} // namespace layer_tool

void endTools() {
    const core::Result<uint64_t> now = core::monotonicMs();
    if (!sweep(now.get() ? now.value() : 0, true)) {
        return;
    }
    // Ended by SIGKILL: collected within a moment.
    for (unsigned i = 0; i < 10; ++i) {
        (void)poll(NULL, 0, 10);
        if (!sweep(now.get() ? now.value() : 0, true)) {
            return;
        }
    }
}

} // namespace display
} // namespace nbt
