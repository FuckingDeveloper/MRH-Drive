// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/hmi_hold.hpp"
#include "nbt/navigation/guidance.hpp"
#include <errno.h>

namespace nbt {
namespace navigation {
bool publish(const Record &record, const char *path) {
    return gui::shmemWriteLine(path, reinterpret_cast<const char *>(&record), sizeof(record)) == 0;
}
void poll(Guidance &guidance, uint64_t now, const char *path) {
    char buf[sizeof(Record) + 1];
    const int size = gui::shmemReadLine(path, buf, sizeof(buf));
    if (size < 0 && errno == ENOENT) {
        return;
    }
    if (size != static_cast<int>(sizeof(Record))) {
        guidance.unavailable();
        return;
    }
    Record record;
    memcpy(&record, buf, sizeof(record));
    guidance.receive(record, now);
}
} // namespace navigation
} // namespace nbt
