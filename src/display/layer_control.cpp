// SPDX-License-Identifier: MPL-2.0
#include "nbt/display/layer_manager.hpp"

#include "layer_tool.hpp"
#include "nbt/core/system.hpp"
#include "nbt/core/unique_fd.hpp"
#include "nbt/log.h"
#include "nbt/platform/unit.hpp"
#include "nbt/process/child_spawn.hpp"

#include <errno.h>
#include <fcntl.h>
#include <memory>
#include <new>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/wait.h>
#include <unistd.h>

extern "C" char **environ;

namespace nbt {
namespace display {
namespace {

const unsigned kControlMs = 3000, kExitMs = 1000, kSlowMs = 1000, kHookMs = 250;
const unsigned kArgumentsMax = 9;
WaitHook waitHook = NULL;
void *waitContext = NULL;

const char *controlPath() {
#ifdef NBT_TESTING
    const char *path = getenv("NBT_TEST_LAYER_MANAGER");
    if (path) {
        return path;
    }
#endif
    return platform::unit().screen == platform::kWayland ? "/usr/bin/LayerManagerControl"
                                                         : "/opt/sys/bin/LayerManagerControl";
}

struct Kept {
    char *output;
    size_t size, used;
};

void keep(void *context, const char *chunk, size_t count) {
    Kept &kept = *static_cast<Kept *>(context);
    const size_t room = kept.size - 1 - kept.used;
    const size_t taken = count < room ? count : room;
    memcpy(kept.output + kept.used, chunk, taken);
    kept.used += taken;
    kept.output[kept.used] = 0;
}

uint64_t nowOr(uint64_t fallback) {
    const core::Result<uint64_t> now = core::monotonicMs();
    return now.get() && now.value() > fallback ? now.value() : fallback;
}

// For the next report of a silent GUI: which part of a call took long.
void logSlow(char *const argv[], const uint64_t at[5], bool answered, bool ended) {
    if (at[4] - at[0] < kSlowMs) {
        return;
    }
    char call[80] = "";
    size_t used = 0;
    for (unsigned i = 1; argv[i] && used + 1 < sizeof(call); ++i) {
        const int n = snprintf(call + used, sizeof(call) - used, " %s", argv[i]);
        const size_t added = n > 0 ? static_cast<size_t>(n) : 0;
        used = used + added < sizeof(call) ? used + added : sizeof(call) - 1;
    }
    nbt_logf("slow call%s: %u ms for room, %u to start, %u to %s, %u to %s", call,
             static_cast<unsigned>(at[1] - at[0]), static_cast<unsigned>(at[2] - at[1]),
             static_cast<unsigned>(at[3] - at[2]), answered ? "answer" : "give up (no answer)",
             static_cast<unsigned>(at[4] - at[3]), ended ? "end" : "be left running");
}

} // namespace

namespace layer_tool {

void callWaitHook() {
    if (waitHook) {
        waitHook(waitContext);
    }
}

bool readTool(int fd, uint64_t deadline, ToolSink sink, void *context) {
    for (;;) {
        callWaitHook();
        const core::Result<uint64_t> now = core::monotonicMs();
        if (!now.get() || now.value() >= deadline) {
            return false;
        }
        const uint64_t left = deadline - now.value() < kHookMs ? deadline - now.value() : kHookMs;
        struct timeval wait = {0, static_cast<suseconds_t>(left * 1000)};
        fd_set readers;
        FD_ZERO(&readers);
        FD_SET(fd, &readers);
        const int ready = select(fd + 1, &readers, NULL, NULL, &wait);
        if (ready < 0 && errno == EINTR) {
            continue;
        }
        if (ready < 0) {
            return false;
        }
        if (ready == 0) {
            continue; // the deadline is checked at the top
        }
        char chunk[256];
        const ssize_t count = read(fd, chunk, sizeof(chunk));
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count <= 0) {
            return count == 0;
        }
        sink(context, chunk, static_cast<size_t>(count));
    }
}

} // namespace layer_tool

void setWaitHook(WaitHook hook, void *context) {
    waitHook = hook;
    waitContext = context;
}

int control(const char *const args[], char *output, size_t size) {
    return layer_tool::runTool(controlPath(), args, output, size);
}

int layer_tool::runTool(const char *path, const char *const args[], char *output, size_t size,
                        pid_t *spawned) {
    char *argv[kArgumentsMax + 2];
    unsigned count = 0;
    argv[count++] = const_cast<char *>(path);
    for (; args && args[count - 1] && count <= kArgumentsMax; ++count) {
        argv[count] = const_cast<char *>(args[count - 1]);
    }
    argv[count] = NULL;
    if (!output || !size || (args && args[count - 1])) {
        errno = EINVAL;
        return -1;
    }
    output[0] = 0;
    // at[]: asked, room found, started, answered (or given up), ended (or left running).
    uint64_t at[5];
    const core::Result<uint64_t> asked = core::monotonicMs();
    if (!asked.get()) {
        return -1;
    }
    at[0] = asked.value();
    callWaitHook(); // the start below cannot be interrupted: it begins on a fresh beat
    if (!awaitRoom(at[0], at[0] + kControlMs)) {
        errno = EAGAIN; // as many tools as are kept have not ended: no answer
        return -1;
    }
    at[1] = nowOr(at[0]);
    int ends[2];
    if (pipe(ends)) {
        return -1;
    }
    core::UniqueFd reader(ends[0]), writer(ends[1]);
    core::UniqueFd null(open("/dev/null", O_RDONLY));
    if (!null.valid() || fcntl(reader.get(), F_SETFD, FD_CLOEXEC) || reader.get() >= FD_SETSIZE) {
        return -1;
    }
    // LayerManagerControl does not use EGL/GLESv2/KD; omit LD_PRELOAD so it
    // does not initialize the HMI graphics stack on every poll.
    char *const *childEnv = environ;
    std::unique_ptr<char *[]> filteredEnv;
    if (getenv("LD_PRELOAD") && environ) {
        size_t envCount = 0;
        while (environ[envCount]) {
            ++envCount;
        }
        filteredEnv.reset(new (std::nothrow) char *[envCount + 1]);
        if (!filteredEnv) {
            errno = ENOMEM;
            return -1;
        }
        size_t out = 0;
        for (size_t i = 0; i < envCount; ++i) {
            if (strncmp(environ[i], "LD_PRELOAD=", 11)) {
                filteredEnv[out++] = environ[i];
            }
        }
        filteredEnv[out] = NULL;
        childEnv = filteredEnv.get();
    }
    const int fds[3] = {null.get(), writer.get(), writer.get()};
    pid_t pid = 0;
    const int error = process::spawnChild(argv[0], argv, childEnv, fds, 3, &pid);
    writer.reset();
    if (error) {
        errno = error;
        return -1;
    }
    if (spawned) {
        *spawned = pid;
    }
    at[2] = nowOr(at[1]);
    Kept kept = {output, size, 0};
    const bool answered = readTool(reader.get(), at[1] + kControlMs, keep, &kept);
    if (!answered) {
        (void)kill(pid, SIGKILL);
    }
    at[3] = nowOr(at[2]);
    // Never waitpid() without WNOHANG here (cars, 0.53.0 to 0.57.1; crash-intake #46): a tool
    // that had answered and took seconds to end held the GUI, with no beat, past the
    // launcher's 3 s.
    int status = 0;
    const bool ended = awaitExit(pid, at[3] + kExitMs, &status);
    if (!ended) {
        leave(pid, at[1], !answered);
    }
    at[4] = nowOr(at[3]);
    logSlow(argv, at, answered, ended);
    if (!answered) {
        errno = ETIMEDOUT;
        return -1;
    }
    if (!ended) {
        return kNoStatus;
    }
    if (status == -1 || !WIFEXITED(status)) {
        errno = EIO; // it ended on a signal: it ran, and gave no status
        return -1;
    }
    return WEXITSTATUS(status);
}

} // namespace display
} // namespace nbt
