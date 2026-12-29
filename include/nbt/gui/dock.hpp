// SPDX-License-Identifier: MPL-2.0
#ifndef NBT_GUI_DOCK_HPP
#define NBT_GUI_DOCK_HPP
#include "nbt/gui/ui_view.hpp"
#include "nbt/storage/managed_root.hpp"
namespace nbt {
namespace gui {
class UiController;
class Dock {
public:
    void start(const char *root);
    void reconcile(const UiController &ui);
    void used(const UiController &ui, const char *id);
    bool toggle(const char *id);
    const char *label(const char *id) const;
    void slots(const UiController &ui, unsigned char out[5]) const;
    void normalize(UiController &ui) const;
    size_t step(const UiController &ui, bool forward) const;

private:
    using Id = char[kIdMax + 1];
    struct Data {
        Id pins[3] = {};
        Id recent[kAppsMax] = {};
        bool ready = false;
    } data;
    storage::ManagedRoot root_;
    enum class Mode { Memory, ReadOnly, Writable };
    Mode mode = Mode::Memory;
    bool save() const;
    static size_t find(const Id *list, size_t n, const char *id);
    static void remove(Id *list, size_t n, size_t i);
};
} // namespace gui
} // namespace nbt
#endif
