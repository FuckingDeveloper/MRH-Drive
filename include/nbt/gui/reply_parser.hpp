// SPDX-License-Identifier: MPL-2.0
#ifndef NBT_GUI_REPLY_PARSER_HPP
#define NBT_GUI_REPLY_PARSER_HPP

#include "nbt/bundled.h"
#include "nbt/gui/ui_controller.hpp"

namespace nbt {
namespace gui {

// RUNNING includes the manager self-tests in addition to the user inventory.
static const size_t kAppReplyFields = 2 + kAppsMax + NBT_BUNDLED_COUNT;

class ReplyParser {
public:
    static bool isError(const char *reply);
    static bool samePackage(const WorkerStatus &a, const WorkerStatus &b);
    static int parseStatus(const char *reply, WorkerStatus &status);
    static int parseApps(UiController &ui, const char *reply);
    /* RUNNING. An application the last LIST lacks is left out, not an error: the
     * self test's (bundled), or one installed since, which sets ui.listStale so
     * the list is read again (crash-intake #36: Open on an install's result, the
     * GUI ended as the new application ran). Same for SERVICES, without the flag. */
    static int parseRunning(UiController &ui, const char *reply);
    /* SERVICES: the applications whose service runs (docs/service-bridge.md). */
    static int parseServices(UiController &ui, const char *reply);
    /* HIDDEN\t<count>: the installed applications beyond the kAppsMax LIST names. */
    static int parseHidden(const char *reply, unsigned &hidden);
    /* SETTINGS (settings_reply.cpp). */
    static int parseSettings(UiController &ui, const char *reply);
    static int parseSession(UiController &ui, const char *reply);
    /* BATCH: a phone's "Update all" batch, into ui.batch. */
    static int parseBatch(UiController &ui, const char *reply);
    /* PROGRESS\t<step>\t<percent>: the install's step (NBT_STEP_*) and its percentage. */
    static int parseProgress(const char *reply, unsigned &step, unsigned &percent);
    /* `reply`'s tab-separated fields, exactly `want` of them, in `copy`
     * (kReplyMax bytes): 0, else -1 (a control character, another count). Bytes from
     * 0x80 on are refused too unless `high`: the caller then checks each field's UTF-8. */
    static int split(char *copy, const char *reply, char **fields, size_t want, bool high = false);
};

} // namespace gui
} // namespace nbt

#endif
