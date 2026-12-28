// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/hmi_hold.hpp"
#include "nbt/gui/telemetry.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

using namespace nbt::gui;

int main() {
    const char *names[] = {"--", "N",  "R",  "P",  "D1", "D2", "D3",
                           "D4", "D5", "D6", "D7", "D8", "--"};
    for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        assert(!strcmp(names[i], gearLabel(i)));
    }
    const Telemetry none = {};
    const CarSample unknown = {10000, 10000, 401, 65535}, parked = {10000, 10000, 0, 3};
    assert(unknown.display(10000) == none);
    assert(parked.display(9999) == none);
    assert(parked.display(12500).hasSpeed && parked.display(12501) == none);

    char dir[] = "/tmp/mrh-telemetry-XXXXXX";
    assert(mkdtemp(dir));
    char request[80], reply[80];
    snprintf(request, sizeof(request), "%s/request", dir);
    snprintf(reply, sizeof(reply), "%s/reply", dir);
    OrbitReader reader;
    auto read = [&](uint64_t t, bool active = true) {
        return reader.poll(active, t, request, reply);
    };
    auto publish = [&](uint64_t t, const CarSample &v) {
        return publishOrbit(t, v, request, reply);
    };
    assert(read(9900, false) == none && access(request, F_OK) < 0);
    assert(!publish(9999, parked));
    assert(read(10000) == none && publish(10010, parked));
    const Telemetry stop = {0, 3, true, false};
    assert(read(10199) == none && read(10200) == stop);
    const CarSample moving = {10500, 10800, 86, 8};
    assert(publish(10801, moving));
    assert(read(10900) == moving.display(10900));
    const Telemetry gearOnly = {0, 8, false, false};
    assert(read(13001) == gearOnly && read(13301) == none);
    assert(publish(13400, CarSample{13400, 13400, 0, 3}));
    assert(read(13501) == stop);
    assert(read(13600, false) == none && !publish(13601, moving));
    assert(read(13700) == none); // prior session's reply is still fresh
    uint64_t now = 13700;
    const char *bad[] = {"13700 13700 12 13700 4",
                         "13700 13700 12 13700 4\ntail",
                         "13700 13700 012 13700 4\n",
                         "13700 13700 -1 13700 4\n",
                         "13700 13700 18446744073709551616 13700 4\n",
                         "13700 13700 401 13700 4\n",
                         "13700 13700 12 13700 12\n",
                         "13700 17000 12 13700 4\n"};
    for (const char *line : bad) {
        assert(!shmemWriteLine(reply, line, strlen(line)));
        now += 200;
        assert(read(now) == none);
    }
    assert(publish(now, CarSample{now, 0, 120, 0}));
    const Telemetry speedOnly = {120, 0, true, false};
    assert(read(now + 200) == speedOnly);
    assert(!publish(now + 3000, moving)); // no more heartbeats
    assert(read(100) == none);            // monotonic clock reset
    assert(!shmemWriteLine(request, "999 100\n", 8));
    assert(!publish(101, parked));
    assert(!unlink(request) && !unlink(reply) && !rmdir(dir));
    puts("Orbit telemetry checks passed");
}
