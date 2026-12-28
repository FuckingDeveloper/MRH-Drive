// SPDX-License-Identifier: MPL-2.0
// More applications installed than LIST names (kAppsMax): the driver is told how many are
// out of sight and how to reach them.
#include "nbt/gui/reply_parser.hpp"
#include "nbt/gui/ui_controller.hpp"
#include "nbt/gui/view_builder.hpp"

#include <stdio.h>
#include <string.h>

namespace nbt {
namespace gui {

int ReplyParser::parseHidden(const char *reply, unsigned &hidden) {
    static const char kTag[] = "HIDDEN\t";
    const char *digit = reply + sizeof(kTag) - 1;
    if (strncmp(reply, kTag, sizeof(kTag) - 1) || !*digit || strlen(digit) > 5) {
        return -1;
    }
    unsigned count = 0;
    for (; *digit; ++digit) {
        if (*digit < '0' || *digit > '9') {
            return -1;
        }
        count = count * 10u + static_cast<unsigned>(*digit - '0');
    }
    hidden = count;
    return 0;
}

void UiController::hiddenReply(const char *replyText) {
    unsigned hidden = 0;
    hiddenDue = false;
    if (!ReplyParser::isError(replyText) && !ReplyParser::parseHidden(replyText, hidden)) {
        if (hidden > appsHidden) { // not again after each one uninstalled
            char number[12];
            snprintf(number, sizeof(number), "%u", hidden);
            textf(notice, sizeof(notice), T_APPS_HIDDEN, number);
        }
        appsHidden = hidden;
    }
    if (screen == Apps && !queued && !holding) {
        queued = R_PHONE_STATUS;
    }
}

} // namespace gui
} // namespace nbt
