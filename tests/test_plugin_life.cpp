// SPDX-License-Identifier: MPL-2.0
// How the plugin starts and stops within iDrive (plugin/plugin_life.hpp).
#include "../plugin/launcher_spawn.hpp"
#include "../plugin/plugin_life.hpp"
#include "nbt/storage/start_guard.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <unistd.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition);          \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

namespace nbt {
namespace plugin {
void logError(const char *message, int error) { // launcher_spawn.cpp's, without the launcher
    fprintf(stderr, "%s (errno %d)\n", message, error);
}
static int watchers = 0;
bool spawnLauncher(const char *mode, bool includePreload) {
    CHECK(!strcmp(mode, "--watch-idrive") && !includePreload);
    ++watchers;
    return true;
}
} // namespace plugin
} // namespace nbt

using namespace nbt::plugin;

static bool stopped() {
    const Working work;
    return work.stopped();
}

/* The NBT EVO: a start is proven after two minutes or by onFinalize, and iDrive that crashes
 * twice in a row starts once without the plugin (nbt/storage/start_guard.hpp). */
static void testGuard() {
    char place[] = "/tmp/nbt-plugin-life-XXXXXX";
    CHECK(mkdtemp(place));
    const std::string folder = place, beat = folder + "/beat";
    CHECK(!setenv("NBT_TEST_GUARD_FOLDER", place, 1));
    CHECK(!setenv("NBT_TEST_PLUGIN_BEAT", beat.c_str(), 1));
    nbt::storage::StartRecord record;
    lifeBegin();
    CHECK(watchers == 1 && nbt::storage::guardRead(place, record) && record.idrive == getpid());
    CHECK(!nbt::storage::guardBeatRead(beat.c_str())); // silent until onInit
    CHECK(lifeOpen(1000) && nbt::storage::guardBeatRead(beat.c_str()) == 1000);
    lifePoll(2000);
    CHECK(nbt::storage::guardBeatRead(beat.c_str()) == 2000);
    lifePoll(120999);
    CHECK(nbt::storage::guardRead(place, record));
    lifePoll(121000); // proven
    CHECK(!nbt::storage::guardRead(place, record));
    lifePoll(122000); // and no more writing
    CHECK(nbt::storage::guardBeatRead(beat.c_str()) == 120999);
    lifeBegin();
    CHECK(lifeOpen(1000) && nbt::storage::guardRead(place, record));
    lifeFinish(); // iDrive stops by itself
    CHECK(!nbt::storage::guardRead(place, record));
    watchers = 0;
    for (int i = 0; i < 2; ++i) {
        lifeBegin();
        CHECK(lifeOpen(1000) && nbt::storage::guardRead(place, record));
        CHECK(nbt::storage::guardNoteCrash(place, record.start));
    }
    lifeBegin();
    CHECK(!lifeOpen(1000) && watchers == 2);
    lifeFinish(); // proves nothing
    CHECK(nbt::storage::guardRead(place, record));
    lifeBegin();
    CHECK(lifeOpen(1000));
    CHECK(!unsetenv("NBT_TEST_GUARD_FOLDER") && !unsetenv("NBT_TEST_PLUGIN_BEAT"));
    CHECK(!system(("rm -rf '" + folder + "'").c_str()));
}

int main() {
    testGuard();
    lifeBegin();
    CHECK(lifeOpen(1000) && !stopped());
    lifePoll(2000);
    // onFinalize: the poll and the callbacks touch nothing from here.
    lifeFinish();
    CHECK(stopped());
    // iDrive starts the same object again (onInit with no new create): the
    // plugin works again. Up to 0.57.1 it stayed stopped, the manager dead.
    CHECK(lifeOpen(5000) && !stopped());
    lifeFinish();
    lifeFinish(); // twice in a row
    CHECK(stopped());
    lifeBegin(); // a new object
    CHECK(!stopped() && lifeOpen(9000) && !stopped());
    puts("plugin life tests passed");
    return 0;
}
