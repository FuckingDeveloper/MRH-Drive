// SPDX-License-Identifier: MPL-2.0
#include "nbt/navigation/glyph.hpp"
#include "nbt/navigation/guidance.hpp"
#include "nbt/process/terminal.hpp"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace nbt::navigation;
namespace {
void channel() {
    Guidance g;
    Publisher pub;
    Maneuver m = {true, true, 1, 2, 0, 0, 350, 3, true, "Тверская"};
    char tmp[] = "/tmp/nbt-guidance-XXXXXX";
    const int fd = mkstemp(tmp);
    assert(fd >= 0 && close(fd) == 0);
    const auto sample = pub.update(m, 1000);
    assert(publish(sample, tmp));
    poll(g, 1000, tmp);
    const auto bridge = nbt_hud_make(NBT_HUD_TURN, 1000, 111, Left);
    auto result = g.select(bridge, true, 1000);
    assert(result.source == Source::CarPlay && result.shown.detail == Right);
    assert(!strcmp(result.shown.label, m.road) && nbt_hud_number(result.shown) == 350);
    assert(result.output.kind == NBT_HUD_YIELD);
    assert(g.select(bridge, false, 1000).state == State::Factory);
    assert(g.select(nbt_hud_make(NBT_HUD_YIELD, 1000), true, 1000).state == State::External);
    assert(g.receive(pub.update(m, 2000), 2000));
    const auto fresh = nbt_hud_make(NBT_HUD_TURN, 2000, 111, Left);
    assert(g.select(fresh, true, 2200).state == State::Guiding);
    assert(g.select(fresh, true, 2201).state == State::Stale);
    m.metres = 250;
    assert(g.receive(pub.update(m, 2300), 2300));
    assert(nbt_hud_number(g.select(fresh, true, 2300).shown) == 250);
    assert(!g.receive(sample, 2301));
    assert(g.select(fresh, true, 2301).output.kind == NBT_HUD_YIELD);
    m.route = 5;
    assert(g.receive(pub.update(m, 2400), 2400));
    assert(g.select(fresh, true, 2400).state == State::Rerouting);
    m.route = 2;
    assert(g.receive(pub.update(m, 2500), 2500));
    assert(g.select(fresh, true, 2500).state == State::Arrived);
    m.route = 0;
    assert(g.receive(pub.update(m, 2600), 2600));
    assert(g.select(fresh, true, 2600).shown.kind == NBT_HUD_CLEAR);
    m.connected = false;
    assert(g.receive(pub.update(m, 2700), 2700));
    result = g.select(fresh, true, 2700);
    assert(result.source == Source::Bridge && !memcmp(&result.output, &fresh, sizeof(fresh)));
    assert(g.select(fresh, false, 2700).output.kind == NBT_HUD_YIELD);
    Publisher restart;
    m.connected = true;
    m.route = 1;
    assert(g.receive(restart.update(m, 2800), 2800));
    assert(!g.receive(pub.update(m, 2900), 2900));
    assert(g.receive(restart.update(m, 3000), 3000));
    assert(g.select(nbt_hud_make(NBT_HUD_CLEAR, 4300), true, 4300).state == State::Stale);
    assert(!truncate(tmp, 8));
    poll(g, 4300, tmp);
    assert(g.select(nbt_hud_make(NBT_HUD_CLEAR, 4300), true, 4300).output.kind == NBT_HUD_YIELD);
    assert(!unlink(tmp));
    Guidance absent;
    poll(absent, 1000, tmp);
    assert(absent.select(bridge, true, 1000).output.kind == NBT_HUD_TURN);
}
void ownership() {
    Guidance g;
    const auto image = nbt_hud_make(NBT_HUD_IMAGE, 1000);
    poll(g, 1000, "/dev/null/no-navigation-source");
    assert(g.select(image, true, 1000).output.kind == NBT_HUD_YIELD);
    Publisher p;
    Maneuver m = {};
    assert(g.receive(p.update(m, 1000), 1000));
    const auto pass = g.select(image, true, 1000);
    assert(!memcmp(&pass.output, &image, sizeof(image)));
    m.connected = true;
    assert(g.receive(p.update(m, 1100), 1100));
    assert(g.select(image, true, 1100).output.kind == NBT_HUD_YIELD);
    assert(g.select(image, false, 1100).state == State::Factory);
    m.valid = true;
    m.type = 23;
    m.route = 1;
    m.metres = 350;
    assert(g.receive(p.update(m, 1200), 1200));
    const auto exit = g.select(image, true, 1200);
    assert(exit.shown.detail == ExitRight && exit.output.kind == NBT_HUD_YIELD);
    assert(glyph(ExitRight).parts[1][3] < glyph(Right).parts[1][3]);
    assert(glyph(ExitLeft).parts[1][2] < glyph(ExitRight).parts[1][2]);
}
void validation() {
    Publisher p;
    Maneuver m = {true, true, 1, 1, 0, 0, 0, 0, false, ""};
    assert(p.update(m, 100).frame.kind == NBT_HUD_CLEAR);
    m.distanceText = true;
    assert(p.update(m, 200).frame.detail == Left);
    m.metres = UINT32_MAX;
    assert(p.update(m, 300).frame.kind == NBT_HUD_CLEAR);
    m.metres = 500;
    m.type = -1;
    assert(p.update(m, 400).frame.kind == NBT_HUD_CLEAR);
    m.type = 1;
    m.junction = 1;
    assert(p.update(m, 500).frame.kind == NBT_HUD_CLEAR);
    m.junction = 0;
    memset(m.road, 'x', 95);
    strcpy(m.road + 95, "ул.");
    auto r = p.update(m, 600);
    assert(strlen(r.frame.label) == 95 && nbt_hud_valid(r.frame, 600));
    Guidance g;
    assert(!g.receive(r, 599));
    assert(!g.receive(r, 1801));
    r.reserved = 1;
    assert(!g.receive(r, 600));
    r.reserved = 0;
    r.frame.label[0] = '\n';
    assert(!g.receive(r, 600));
    m.type = 4;
    assert(p.update(m, 700).frame.detail == UTurnLeft);
    m.side = 1;
    assert(p.update(m, 800).frame.detail == UTurnRight);
    for (unsigned profile = 0; profile < 3; profile++) {
        nbt::process::Transaction a = {}, b = {}, c = {};
        a.vector(nbt_hud_make(NBT_HUD_TURN, 100, 200, Left), profile == 1, profile == 2);
        b.vector(nbt_hud_make(NBT_HUD_TURN, 100, 200, UTurnLeft), profile == 1, profile == 2);
        c.vector(nbt_hud_make(NBT_HUD_TURN, 100, 200, UTurnRight), profile == 1, profile == 2);
        assert(a.count < b.count && b.count == c.count && b.count < 260);
        bool mirrored = false;
        for (unsigned i = 0; i < b.count; i++) {
            mirrored |= memcmp(b.commands[i].bytes, c.commands[i].bytes, b.commands[i].size) != 0;
        }
        assert(mirrored);
    }
}
} // namespace
int main() {
    channel();
    ownership();
    validation();
    puts("navigation core, IPC, priority and 6WA U-turns: OK");
}
