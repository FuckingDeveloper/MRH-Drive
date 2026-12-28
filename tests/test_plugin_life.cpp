// SPDX-License-Identifier: MPL-2.0
// How the plugin starts and stops within iDrive (plugin/plugin_life.hpp).
#include "../plugin/launcher_spawn.hpp"
#include "../plugin/plugin_life.hpp"

#include <stdio.h>
#include <stdlib.h>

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
} // namespace plugin
} // namespace nbt

using namespace nbt::plugin;

static bool stopped() {
    const Working work;
    return work.stopped();
}

int main() {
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
