// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/hmi_hold.hpp"
#include "nbt/gui/telemetry.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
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
    char outside[80], weather[80];
    snprintf(outside, sizeof(outside), "%s/outside", dir);
    snprintf(weather, sizeof(weather), "%s/weather", dir);
    auto sensor = [&](uint64_t t, const char *line) {
        return publishExterior(t, line, request, outside);
    };
    auto sky = [&](uint64_t t) {
        read(t);
        return reader.weather(t, outside, weather);
    };
    const char *zero = "{\"temperatureExterior\":0.0}";
    assert(!sensor(102, zero)); // inactive
    assert(sky(9000).kind == Weather::NoWeather);
    for (const char *badJson :
         {"", "{}", "{\"temperatureExterior\":-}", "{\"temperatureExterior\":null}",
          "{\"temperatureExterior\":2.}", "{\"temperatureExterior\":03}",
          "{\"temperatureExterior\":-80.1}", "{\"temperatureExterior\":31.0}tail",
          "{\"temperatureExterior\":99}"}) {
        assert(!sensor(9010, badJson));
    }
    assert(sensor(9100, zero));
    const Weather cold = {Weather::Outside, 0, 101};
    assert(sky(10000) == cold);
    assert(publishForecast(10000, "61:1:107:80", weather) == ForecastSaved);
    const Weather mixed = {Weather::Rain, 0, 80};
    assert(sky(11000) == mixed);
    assert(sensor(11000, "{\"temperatureExterior\":-5.5}"));
    assert(sky(12000).celsius == -6);
    for (const char *badValue :
         {"", "1:0:100", "3:3:100:0", "7:1:100:20", "2:0:181:5", "61:1:9:4", "0:0:98:102",
          "1:0:012:1", "1:1:100:0:", "0:0:100:-1", "18446744073709551616:0:9:0", "off "}) {
        assert(publishForecast(12001, badValue, weather) == ForecastInvalid);
    }
    const Weather rain = {Weather::Rain, 7, 80};
    assert(sky(41000) == rain);   // independent expiry
    assert(!sensor(44000, zero)); // request timed out
    assert(sky(1810000).kind == Weather::NoWeather);
    assert(publishForecast(1811000, "0:0:100:0", weather) == ForecastSaved);
    assert(sky(1811000).kind == Weather::Moon);
    assert(publishForecast(1812000, "off", weather) == ForecastSaved);
    assert(sky(1812000).kind == Weather::NoWeather);
    assert(sensor(1812001, "{\"temperatureExterior\":12.5}"));
    assert(sky(1813000).celsius == 13);
    read(1813100, false);
    assert(sky(1813200).kind == Weather::NoWeather); // previous session
    assert(publishForecast(1813300, "95:1:120:101", weather) == ForecastSaved);
    assert(sky(1814300).kind == Weather::Storm);
    assert(!unlink(outside) && !unlink(weather));
    assert(!unlink(request) && !unlink(reply) && !rmdir(dir));
    puts("Orbit telemetry checks passed");
}
