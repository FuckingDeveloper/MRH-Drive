// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "nbt/gui/text.hpp"
#include "nbt/gui/theme.hpp"
#include "nbt/gui/ui_controller.hpp"
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <sys/stat.h>
#include <unistd.h>

static void checkDock() {
    using namespace nbt::gui;
    char temp[] = "/tmp/mrh-dock-XXXXXX";
    assert(mkdtemp(temp));
    const std::string manager = std::string(temp) + "/manager",
                      state = std::string(temp) + "/state";
    assert(!mkdir(manager.c_str(), 0700) && !mkdir(state.c_str(), 0700) &&
           !mkdir((state + "/manager").c_str(), 0700));
    auto ptr = std::make_shared<UiController>();
    auto &ui = *ptr;
    setCurrentTheme(nbt::model::ThemeBmw, true);
    auto load = [&] {
        ui.appMenu.start(temp);
        ui.outstanding = R_LIST;
        assert(!ui.reply("APPS\t6\tf\te\td\tc\tb\ta", 1));
        ui.queued = R_NONE;
        ui.go(Apps);
    };
    auto check = [&](int a, int b, int c, int d, int e) {
        unsigned char visible[5];
        ui.appMenu.dock.slots(ui, visible);
        assert(visible[0] == a && visible[1] == b && visible[2] == c && visible[3] == d &&
               visible[4] == e);
    };
    auto launch = [&](const char *id, const char *reply) {
        strcpy(ui.target, id);
        ui.outstanding = R_START;
        assert(!ui.reply(reply, 2));
        ui.queued = R_NONE;
        ui.handover = 0;
    };
    load();
    check(1, 2, 3, 0, 0);
    setCurrentLanguage(nbt::model::LangRu);
    assert(!strcmp(text(T_LANGUAGE), "Язык"));
    assert(!strcmp(ui.appMenu.dock.label("b"), "Открепить от панели"));
    setCurrentLanguage(nbt::model::LangEn);
    launch("e", "ERR running");
    check(1, 2, 3, 0, 0);
    launch("e", "OK");
    launch("f", "OK screen");
    launch("d", "OK");
    launch("a", "OK");
    check(1, 2, 3, 4, 6);
    launch("f", "OK");
    check(1, 2, 3, 6, 4);
    ui.go(Settings);
    strcpy(ui.settingsApp, "f");
    ui.focus = ui.dockItem();
    assert(ui.press(KeySelect));
    check(1, 2, 6, 4, 5);
    load();
    check(1, 2, 6, 4, 5);
    assert(ui.appMenu.dock.toggle("f"));
    check(1, 2, 0, 6, 4);
    assert(ui.appMenu.dock.toggle("e"));
    assert(ui.appMenu.dock.step(ui, true) == 1);
    ui.focus = 1;
    assert(ui.appMenu.dock.step(ui, true) == 4);
    ui.focus = 4;
    assert(ui.appMenu.dock.step(ui, true) == 5);
    ui.focus = 5;
    assert(ui.appMenu.dock.step(ui, true) == 3);
    load();
    check(1, 2, 5, 6, 4);
    ui.outstanding = R_LIST;
    assert(!ui.reply("APPS\t4\ta\tb\td\tc", 3));
    check(1, 2, 0, 4, 0);
    // An unreadable profile is not a first launch. A writable parent would
    // still allow rename() over the original even with the file mode at 0000.
    const std::string path = manager + "/dock";
    if (geteuid() != 0) {
        assert(!chmod(path.c_str(), 0000));
        load();
        check(1, 2, 3, 0, 0);
        launch("d", "OK");
        assert(!ui.appMenu.dock.toggle("e"));
        assert(!chmod(path.c_str(), 0600));
        load();
        check(1, 2, 0, 4, 0);
    }
    for (const char *bad : {"v1\n+b\n+b\n", "v1\n+../a\n", "v1\n+b", "v1\n+a\n+b\n+c\n+d\n"}) {
        std::ofstream(manager + "/dock") << bad;
        load();
        check(1, 2, 3, 0, 0);
        launch("e", "OK");
        std::ifstream saved(path);
        assert(std::string(std::istreambuf_iterator<char>(saved), {}) == bad);
    }
    assert(!unlink((manager + "/dock").c_str()) && !unlink((state + "/manager/sync").c_str()));
    assert(!unlink((manager + "/app-hints").c_str()));
    assert(!rmdir((state + "/manager").c_str()) && !rmdir(state.c_str()) &&
           !rmdir(manager.c_str()) && !rmdir(temp));
    setCurrentTheme(nbt::model::ThemeBmw, false);
}
