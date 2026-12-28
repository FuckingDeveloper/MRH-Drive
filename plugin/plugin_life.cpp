// SPDX-License-Identifier: MPL-2.0
#include "plugin_life.hpp"

#include "launcher_spawn.hpp"
#include "nbt/platform/build.hpp"
#include "nbt/storage/start_guard.hpp"
#include "nbt/storage/unit_storage.hpp"

#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <unistd.h>

namespace nbt {
namespace plugin {
namespace {
const unsigned kFinishMs = 500;
volatile int working = 0, finalizing = 0;
bool allowed = true;
uint64_t provenAt = 0; // 0: proven

/* The NBT EVO's guard; the EntryNav2 has pluginStartAllowed(), as its iDrive restarts alone. */
#if NBT_EVO_ONLY
const char *guardFolder() {
    return storage::kGuardFolder;
}
const char *guardBeatPath() {
    return storage::kGuardBeat;
}
#elif defined(NBT_TESTING)
const char *guardFolder() {
    return getenv("NBT_TEST_GUARD_FOLDER");
}
const char *guardBeatPath() {
    return getenv("NBT_TEST_PLUGIN_BEAT");
}
#else
const char *guardFolder() {
    return NULL;
}
const char *guardBeatPath() {
    return NULL;
}
#endif

bool startAllowed() {
    if (!guardFolder()) {
        return storage::pluginStartAllowed();
    }
    storage::StartRecord record;
    (void)unlink(guardBeatPath());
    if (!storage::guardBegin(guardFolder(), getpid(), record)) {
        return false;
    }
    (void)spawnLauncher("--watch-idrive", false);
    return true;
}

void startProven() {
    if (guardFolder()) {
        storage::guardClear(guardFolder());
    } else {
        storage::pluginStartProven();
    }
}

void beat(uint64_t now) {
    if (guardFolder()) {
        storage::guardBeat(guardBeatPath(), now);
    }
}
} // namespace

void lifeBegin() {
    finalizing = 0;
    allowed = startAllowed();
}

bool lifeOpen(uint64_t now) {
    if (!allowed) {
        logError("this start goes without NBT Manager: iDrive ended after the last ones", 0);
        return false;
    }
    // onInit again on the object onFinalize stopped: its callbacks work again.
    finalizing = 0;
    provenAt = now + storage::kStartProvenMs;
    beat(now);
    const char *problem = storage::openUnitStorage();
    if (problem) { // no program starts, and iDrive runs on
        logError(problem, errno);
    }
    return true;
}

void lifePoll(uint64_t now) {
    if (provenAt && now >= provenAt) {
        provenAt = 0;
        startProven();
    } else if (provenAt) {
        beat(now);
    }
}

void lifeFinish() {
    (void)__sync_add_and_fetch(&finalizing, 1);
    for (unsigned ms = 0; ms < kFinishMs && __sync_add_and_fetch(&working, 0); ms += 5) {
        (void)usleep(5000);
    }
    if (allowed) {
        provenAt = 0;
        startProven(); // iDrive stops by itself
    }
}

Working::Working() {
    (void)__sync_add_and_fetch(&working, 1);
}

Working::~Working() {
    (void)__sync_sub_and_fetch(&working, 1);
}

bool Working::stopped() const {
    return __sync_add_and_fetch(&finalizing, 0) != 0;
}

} // namespace plugin
} // namespace nbt
