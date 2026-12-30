// SPDX-License-Identifier: MPL-2.0
#include "input.hpp"
#include "nbt/gui/settings_sections.hpp"
#include "nbt/gui/ui_renderer.hpp"
#include "nbt/ui/motion.hpp"
#include <cassert>
#include <csignal>
#include <unistd.h>

bool prepareDemo(bool guest);
bool save(const preview::Session &, NSString *);

int main() {
    @autoreleasepool {
        using namespace nbt::gui;
        signal(SIGPIPE, SIG_IGN);
        unsetenv("NBT_SIM_APPS");
        unsetenv("NBT_SIM_ROOT");
        unsetenv("MRH_STOCK");
        setenv("NBT_THEME", "orbit", 1);
        setenv("NBT_LANGUAGE", "ru", 1);
        assert(prepareDemo(true));
        auto state = std::make_shared<preview::Session>();
        auto &s = *state;
        s.guest = preview::makeGuest();
        assert(s.guest && s.start());
        s.restore([NSFileManager.defaultManager.currentDirectoryPath
                      stringByAppendingPathComponent:@"build/preview/user-state"]
                      .fileSystemRepresentation);
        nbt::ui::set_motion(false);
        auto tick = [&] {
            @autoreleasepool {
                int result = s.tick();
                assert(result == 0 || result == 1);
                usleep(10000);
            }
        };
        auto key = [&](unichar k) {
            assert(input(s, k, true, false));
            assert(input(s, k, false, false));
            tick();
        };
        auto shot = [&](NSString *name) {
            if (getenv("MRH_CAPTURE_DIR")) {
                assert(save(s, [[NSString stringWithUTF8String:getenv("MRH_CAPTURE_DIR")]
                                   stringByAppendingPathComponent:name]));
            }
        };
        auto checkReturn = [&](NSString *name) {
            assert(!s.inside() && s.view.screen == Apps);
            shot(name);
            const auto first = s.pixels;
            const size_t width = s.width, height = s.height;
            Frame frame = {s.pixels.data(), s.pixels.size(), width, height, width * 4};
            UiRenderer::invalidate();
            UiRenderer renderer;
            assert(renderer.render(s.view, nullptr, frame).ok());
            assert(first == s.pixels);
        };
        for (int i = 0; i < 10; ++i) {
            tick();
        }
        assert(s.view.appTiles == 6 && s.view.appGrid);
        shot(@"home.png");
        // A non-touch display must reach every Settings tile, then the list.
        auto rotateTo = [&](size_t row, unichar direction) {
            for (size_t i = 0; i < s.ui.itemCount() && s.ui.focus != row; ++i) {
                key(direction);
            }
            assert(s.ui.focus == row);
        };
        rotateTo(s.ui.appCount, NSBackTabCharacter);
        key('\r');
        assert(s.view.screen == SettingsSections);
        for (int section = 0; section < kSettingsSections; ++section) {
            assert(s.ui.focus == size_t(section));
            key('\r');
            if (section == SectionShortcuts) {
                assert(s.view.screen == Shortcuts);
            } else {
                assert(s.view.screen == Settings && s.ui.settingsSection == section);
                assert(s.view.itemCount);
            }
            if (section == SectionDisplay) {
                rotateTo(s.ui.managerEntry(EntryNight), '\t');
                key('\r');
                assert(s.ui.settingsSection == SectionNight);
                for (size_t i = 1; i < NightOptions::Count; ++i) {
                    key('\t');
                    assert(s.view.focus == i);
                }
                key(27);
                assert(s.ui.settingsSection == SectionDisplay);
            }
            key(27);
            assert(s.view.screen == SettingsSections && s.ui.focus == size_t(section));
            key('\t');
        }
        key('\r');
        assert(s.view.modal.shown && !s.view.modal.focus);
        key(27);
        assert(!s.view.modal.shown);
        key(27);
        assert(s.view.screen == Apps);
        rotateTo(s.ui.appCount + 1, '\t');
        key('\r');
        assert(!s.view.appGrid);
        // A launcher with only three pins still exposes every other app.
        rotateTo(0, '\t');
        size_t selected = s.ui.appCount;
        for (size_t row = 0; row < s.ui.appCount; ++row) {
            assert(s.view.focus == row && row < s.view.itemCount);
            if (!strcmp(s.view.items[row], "MRH Ecosystem")) {
                selected = row;
            }
            key('\t');
        }
        assert(selected < s.ui.appCount);
        rotateTo(selected, NSBackTabCharacter);
        key('o');
        assert(s.view.screen == Settings && s.ui.dockEntry());
        key(27);
        assert(s.view.screen == Apps && !s.view.appGrid && s.view.focus == selected);
        shot(@"drive.png");
        key('\r');
        assert(s.inside() && s.guest->pid > 0);
        const int pid = s.guest->pid;
        for (int i = 0; i < 300 && !s.guest->online; ++i) {
            tick();
        }
        assert(s.guest->online);
        assert(!s.guest->recording && !s.guest->buffered);
        shot(@"vehicle.png");
        nbt::ui::set_motion(true);
        key(27);
        checkReturn(@"return-overview.png");
        nbt::ui::set_motion(false);
        key('\r');
        assert(s.inside() && s.guest->pid == pid);
        key('o');
        key(27);
        assert(s.inside()); // OPTION opened Settings. BACK only returned to Overview.
        key('\t');
        key('\r');
        for (int i = 0; i < 200 && s.guest->buffered < 4; ++i) {
            tick();
        }
        assert(s.guest->recording && s.guest->buffered >= 4);
        key('\r');
        for (int i = 0; i < 150 && !s.guest->remainingMs; ++i) {
            tick();
        }
        const unsigned marked = s.guest->eventSamples;
        assert(marked && s.guest->remainingMs);
        const auto before = s.guest->sequence;
        key('m');
        assert(s.view.focus == selected);
        checkReturn(@"return-list.png");
        key('+');
        for (int i = 0;
             i < 150 && (s.guest->sequence < before + 3 || s.guest->eventSamples <= marked); ++i) {
            tick();
        }
        const auto after = s.guest->sequence;
        assert(after >= before + 3 && s.instruments.speed == 91 && s.guest->pid == pid);
        assert(s.guest->lastEvent == "{\"speedDisplayed\":91}");
        assert(s.guest->eventSamples > marked);
        if (s.width == 1440) {
            for (int i = 0; i < 1300 && s.guest->remainingMs; ++i) {
                tick();
            }
            assert(s.guest->online && !s.guest->remainingMs && s.guest->eventSamples > marked);
        }
        const unsigned collected = s.guest->eventSamples;
        key('\r');
        assert(s.inside() && s.guest->recording && s.guest->pid == pid);
        assert(s.guest->eventSamples >= collected);
        shot(@"blackbox.png");
        s.click(685 * s.width / 1440, 40 * s.height / 540);
        tick();
        shot(@"signals.png");
        s.click(525 * s.width / 1440, 40 * s.height / 540);
        tick();
        s.click(70 * s.width / 1440, 40 * s.height / 540);
        tick();
        checkReturn(@"return-tap.png");
        assert(s.guest->recording);
        key('\r');
        assert(s.inside());
        key(27);
        assert(s.inside());
        key(27);
        checkReturn(@"return-back.png");
        assert(s.guest->recording);
        key('x');
        for (int i = 0; i < 35; ++i) {
            tick();
        }
        const auto atLoss = s.guest->sequence;
        for (int i = 0; i < 35; ++i) {
            tick();
        }
        assert(s.guest->sequence == atLoss && !s.instruments.hasSpeed);
        key('x');
        key('\r');
        key('\t');
        key('\t');
        key('\r');
        for (int i = 0; i < 150 && s.guest->recording; ++i) {
            tick();
        }
        assert(!s.guest->recording && !s.guest->buffered);
        assert(!s.guest->eventSamples && !s.guest->remainingMs);
        key('m');
        assert(!s.inside() && s.guest->pid == pid);
        // The recent tile should route through the same START as the list.
        s.click(657 * s.width / 720, 21 * s.height / 270);
        s.ui.release(KeySelect);
        tick();
        assert(s.view.appGrid);
        const int guestIndex = int(s.ui.appIndex("mrh-ecosystem"));
        assert(guestIndex >= 0 && guestIndex < int(s.ui.appCount));
        const int row = int(s.ui.appMenu.positionOf(size_t(guestIndex), s.ui.appCount));
        assert(s.view.dock[3] == row + 1);
        bool hit = false;
        for (int x = 0; x < s.width; ++x) {
            if (UiRenderer::itemAt(x, 246 * s.height / 270) != row) {
                continue;
            }
            s.click(x, 246 * s.height / 270);
            s.ui.release(KeySelect);
            hit = true;
            break;
        }
        tick();
        assert(hit && s.inside() && s.guest->pid == pid);
        key('m');
        checkReturn(@"return-dock.png");
        for (int i = 0; i < 250 && !s.ui.service[guestIndex]; ++i) {
            tick();
        }
        assert(s.ui.service[guestIndex] && !s.ui.running[guestIndex]);
        assert(input(s, 'o', true, false));
        for (int i = 0; i < 300 && s.guest->running; ++i) {
            tick();
        }
        assert(input(s, 'o', false, false));
        assert(!s.guest->running);
        for (int i = 0; i < 150 && !kill(pid, 0); ++i) {
            usleep(10000);
        }
        assert(kill(pid, 0) == -1 && errno == ESRCH);
        printf("Drive %dx%d: same service %d, background sequence %llu -> %llu, stop OK\n", s.width,
               s.height, pid, (unsigned long long)before, (unsigned long long)after);
    }
}
