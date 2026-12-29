// SPDX-License-Identifier: MPL-2.0
#ifndef NBT_GUI_APP_MENU_HPP
#define NBT_GUI_APP_MENU_HPP

#include "nbt/gui/dock.hpp"
#include "nbt/storage/managed_root.hpp"

namespace nbt {
namespace gui {

class UiController;

/* The GUI owns presentation order. The worker's app indices continue to
 * address the inventory, running statuses, and lifecycle requests. */
class AppMenu {
public:
    Dock dock;
    void start(const char *root);
    // The preview keeps demo artwork and persistent preferences in separate roots.
    void loadPreferences(const char *root);
    void reconcile(UiController &ui);
    void leave(size_t focus);
    // Reset on actual input. A true result consumes the gesture that woke the menu.
    bool wake();
    const NightOptions &night() const {
        return night_;
    }
    bool changeNight(size_t row);
    void updateIdle(UiView &view, uint64_t now, bool allow);
    bool reset(UiController &ui);
    bool pick(UiController &ui);
    bool enabled() const {
        return enabled_;
    }
    bool picked() const {
        return pickedFrom_ < kAppsMax;
    }
    /* Picked up, not moved yet: where OPTION is iDrive's, a push opens its settings. */
    bool settingsPush(size_t focus) const;
    /* Holding the knob does something with so many applications. */
    bool canPick(size_t apps) const;
    size_t items(size_t apps) const {
        return apps + (enabled_ ? 2u : 1u);
    }
    size_t appAt(size_t position, size_t count) const;
    size_t positionOf(size_t index, size_t count) const;
    bool press(UiController &ui, Key key);
    bool tap(UiController &ui, size_t item, bool hold);
    bool icons() const {
        return icons_;
    }
    /* The list still says what OPTION and holding do (app_hint.hpp). */
    bool hint() const {
        return hint_;
    }

private:
    void move(size_t from, size_t to);
    bool save(bool icons, const UiController *ordered);

    storage::ManagedRoot root_;
    char ids_[kAppsMax][kIdMax + 1] = {};
    size_t savedCount_ = 0;
    unsigned char order_[kAppsMax] = {};
    enum class Mode { Memory, ReadOnly, Writable };
    Mode mode_ = Mode::Memory;
    bool enabled_ = false, icons_ = false, hint_ = true;
    size_t pickedFrom_ = kAppsMax;
    void loadNight();
    NightOptions night_ = {};
    Mode nightMode_ = Mode::Memory;
    uint64_t idleSince_ = 0;
    bool timing_ = false, hidden_ = false;
};

inline unsigned appColumns(size_t count) {
    return count == 0 ? 1u : count < 5 ? static_cast<unsigned>(count) : 5u;
}
void appMenuView(const UiController &ui, UiView &view);

} // namespace gui
} // namespace nbt
#endif
