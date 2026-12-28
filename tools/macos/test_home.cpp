// SPDX-License-Identifier: MPL-2.0
#include "home.hpp"
#include "nbt/gui/ui_renderer.hpp"
#include "nbt/ui/draw.hpp"
#include "nbt/ui/motion.hpp"
#include "session.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

int main(int argc, char **) {
    using namespace nbt::gui;
    const bool multiple = argc > 1;
    unsetenv("NBT_SIM_ROOT");
    unsetenv("MRH_STOCK");
    setenv("NBT_THEME", "apple", 1);
    setenv("NBT_SIM_APPS", multiple ? "a,b,c,d,e,f,g,h,i,j,k,l" : "a|Active,b,c,d,e", 1);
    auto session = std::make_shared<preview::Session>();
    auto &s = *session;
    assert(s.start());
    nbt::ui::set_motion(false);
    uint64_t now = 10000;
    auto draw = [&] {
        for (int i = 0; i < 5; ++i) {
            int result = s.tick(now);
            assert(result == 0 || result == 1);
            now += 10;
        }
    };
    draw();
    const int scale = nbt::ui::draw::density();
    const int w = s.width, h = s.height;
    const int y = scale * (multiple ? 20 : 29), list = w - 78 * scale, settings = w - 39 * scale;
    const int count = multiple ? 12 : 5;
    assert(s.view.appGrid && s.view.appTiles == static_cast<size_t>(count));
    assert(UiRenderer::itemAt(list, y) == count + 1);
    assert(UiRenderer::itemAt(settings, y) == count);
    assert(UiRenderer::itemAt(0, 0) < 0);
    for (int col = 0; col < 5; col++) {
        const int x = (2 * col + 1) * w / 10;
        assert(UiRenderer::itemAt(x, multiple ? h / 3 : h / 2) == col);
        if (multiple) {
            assert(UiRenderer::itemAt(x, h * 3 / 4) == col + 5);
        }
    }
    // Interrupt the animated cursor repeatedly while wrapping across both header buttons.
    nbt::ui::set_motion(true);
    for (Key key : {KeyDown, KeyUp}) {
        for (int step = 0; step < (count + 2) * 3; ++step) {
            s.ui.press(key);
            now += 33;
            assert(s.tick(now) == 1);
            assert(s.view.screen == Apps && !s.ui.wantsExit());
        }
        assert(s.view.focus == 0);
    }
    nbt::ui::set_motion(false);
    draw();
    assert(s.ui.appMenu.tap(s.ui, 0, true));
    draw();
    assert(s.view.appPicked);
    s.ui.press(KeyDown);
    draw();
    assert(s.view.focus == 1);
    s.ui.press(KeyBack);
    draw();
    assert(!s.view.appPicked && s.view.focus == 0);
    for (int i = 0; i < count; ++i) {
        s.ui.press(KeyDown);
        draw();
        if (multiple && i == 9) {
            assert(UiRenderer::itemAt(w / 10, h * 3 / 4) == 10);
            assert(UiRenderer::itemAt(9 * w / 10, h * 3 / 4) < 0);
        }
    }
    assert(s.view.focus == static_cast<size_t>(count + 1));
    s.ui.press(KeyDown);
    draw();
    assert(s.view.focus == static_cast<size_t>(count));
    s.click(list, y);
    s.ui.release(KeySelect);
    draw();
    assert(!s.view.appGrid);
    s.ui.press(KeySelect);
    s.ui.release(KeySelect);
    draw();
    assert(s.view.appGrid);
    s.click(settings, y);
    s.ui.release(KeySelect);
    draw();
    assert(s.view.screen == SettingsSections);
    auto click = [&](int x, int rowY) {
        s.click(x, rowY);
        s.ui.release(KeySelect);
        draw();
    };
    auto press = [&](Key key) {
        s.ui.press(key);
        s.ui.release(key);
        draw();
    };
    click(0, 0);
    assert(s.view.screen == SettingsSections);
    click(w / 6, h / 3);
    assert(s.view.screen == Settings && strstr(s.view.items[0], "apple design"));
    click(w / 2, 88 * scale);
    assert(s.view.screen == Choice && strstr(s.view.items[0], "apple design"));
    press(KeyDown);
    press(KeyDown);
    press(KeySelect);
    assert(s.view.screen == Settings && !preview::useHome());
    press(KeySelect);
    assert(s.view.screen == Choice && s.view.focus == 2);
    press(KeyUp);
    press(KeyUp);
    press(KeySelect);
    assert(s.view.screen == Settings && preview::useHome());
    click(w / 2, 127 * scale);
    assert(s.view.screen == LanguagePick);
    for (int step = 0; step < 10; ++step) {
        press(KeyDown);
    }
    assert(s.view.focus == s.view.itemCount - 1);
    click(31 * scale, 24 * scale);
    assert(s.view.screen == Settings);
    click(31 * scale, 24 * scale);
    assert(s.view.screen == SettingsSections);
    click(w * 5 / 6, h * 2 / 3);
    assert(s.view.screen == Settings && s.view.itemCount == 4);
    press(KeyBack);
    click(w / 2, h * 2 / 3);
    assert(s.view.screen == Shortcuts && s.view.itemCount == 3);
    press(KeySelect);
    assert(s.view.screen == ShortcutPick);
    press(KeyBack);
    press(KeyBack);
    click(w / 6, h * 2 / 3);
    press(KeySelect);
    assert(s.view.screen == PairMethod);
    press(KeySelect);
    assert(s.view.screen == Pairing);
    s.upload();
    now += 1100;
    draw();
    assert(s.view.screen == PhoneConfirm && s.ui.phoneUsb);
    printf("%dx%d, %d apps: OK\n", w, h, count);
}
