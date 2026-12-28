// SPDX-License-Identifier: MPL-2.0
/* The GUI's lists (PROTOCOL.md): LIST, the installed applications; SERVICES and
 * RUNNING, which of them run. */
#include "nbt/app_compat.h"
#include "nbt/app_host.h"
#include "nbt/bridge.h"
#include "nbt/bundled.h"
#include "nbt/fs.h"
#include "nbt/log.h"
#include "nbt/worker/control_protocol.hpp"
#include "nbt/worker/ipc_dispatcher.hpp"

#include <errno.h>
#include <stdio.h>
#include <string.h>

namespace nbt {
namespace worker {
namespace {

bool terminateLine(char *list, size_t capacity, size_t used) {
    if (used + 2 > capacity) {
        return false;
    }
    list[used] = '\n';
    list[used + 1] = 0;
    return true;
}

} // namespace

/* What the list leaves out, said once and again when it changes: LIST is asked every second. */
void IpcDispatcher::noteListed(const nbt_fs_list_report &report) {
    const bool same = !listFailed_ && report.skipped == listed_.skipped &&
                      report.dropped == listed_.dropped &&
                      !strcmp(report.first_skipped, listed_.first_skipped);
    listFailed_ = false;
    if (same) {
        return;
    }
    listed_ = report;
    if (report.skipped) {
        nbt_logf("applications: %u left out, their profile is not the manager's own file (first: "
                 "%s, errno %d); uninstall removes them",
                 report.skipped, report.first_skipped, report.skipped_errno);
    }
    if (report.dropped) {
        nbt_logf("applications: %u more than the %d listed; uninstall one to see the next",
                 report.dropped, NBT_APP_LIST_MAX);
    }
    if (!report.skipped && !report.dropped) {
        nbt_logf("applications: all listed again");
    }
}

core::Status IpcDispatcher::handleList() {
    char names[NBT_APP_LIST_MAX][NBT_APP_NAME_MAX + 1];
    char list[4096]; // the GUI's kReplyMax
    nbt_fs_list_report report;
    const int count = nbt_fs_list_apps_report(root_.legacy(), names, &report);
    if (count < 0) {
        if (!listFailed_) {
            nbt_logf("applications: the list cannot be read (errno %d)", errno);
        }
        listFailed_ = true;
        return control_.respond("ERR list\n");
    }
    noteListed(report);
    int length = snprintf(list, sizeof(list), "APPS\t%d", count);
    if (length < 0 || length >= static_cast<int>(sizeof(list))) {
        return core::Status::error(ERANGE, "list too large");
    }
    size_t used = static_cast<size_t>(length);
    for (int i = 0; i < count; ++i) {
        // "|update": disabled until updated (app_compat.h); an unreadable record
        // is listed as is, and starting it says so.
        const bool update = nbt_app_compatible(root_.legacy(), names[i], NULL, 0) == 1;
        length =
            snprintf(list + used, sizeof(list) - used, "\t%s%s", names[i], update ? "|update" : "");
        if (length < 0 || static_cast<size_t>(length) >= sizeof(list) - used) {
            return core::Status::error(ERANGE, "list too large");
        }
        used += static_cast<size_t>(length);
    }
    if (!terminateLine(list, sizeof(list), used)) {
        return core::Status::error(ERANGE, "list too large");
    }
    return control_.respond(list);
}

// How many installed applications LIST leaves out for want of room: the GUI says it.
core::Status IpcDispatcher::handleHidden() {
    char names[NBT_APP_LIST_MAX][NBT_APP_NAME_MAX + 1];
    nbt_fs_list_report report;
    if (nbt_fs_list_apps_report(root_.legacy(), names, &report) < 0) {
        return control_.respond("ERR list\n");
    }
    char reply[24];
    snprintf(reply, sizeof(reply), "HIDDEN\t%u\n", report.dropped > 99999 ? 99999 : report.dropped);
    return control_.respond(reply);
}

// The applications whose service runs (docs/service-bridge.md), as RUNNING names them.
core::Status IpcDispatcher::handleServices() {
    char names[NBT_APP_LIST_MAX][NBT_APP_NAME_MAX + 1];
    char list[4096]; // the GUI's kReplyMax
    const int count = nbt_fs_list_apps(root_.legacy(), names);
    if (count < 0) {
        return control_.respond("ERR list\n");
    }
    int running = 0;
    for (int i = 0; i < count; ++i) {
        core::Result<bool> service = worker_.serviceRunning(names[i]);
        if (service.get() && service.value()) {
            memmove(names[running++], names[i], sizeof(names[i]));
        }
    }
    int length = snprintf(list, sizeof(list), "SERVICES\t%d", running);
    size_t used = length > 0 ? static_cast<size_t>(length) : 0;
    for (int i = 0; length >= 0 && i < running; ++i) {
        length = snprintf(list + used, sizeof(list) - used, "\t%s", names[i]);
        if (length < 0 || static_cast<size_t>(length) >= sizeof(list) - used) {
            length = -1;
        } else {
            used += static_cast<size_t>(length);
        }
    }
    if (length < 0 || !terminateLine(list, sizeof(list), used)) {
        return core::Status::error(ERANGE, "list too large");
    }
    return control_.respond(list);
}

core::Status IpcDispatcher::handleRunning(char *cursor) {
    // The manager's own applications too, while a self test runs them (nbt/bundled.h).
    char names[NBT_APP_LIST_MAX + NBT_BUNDLED_COUNT][NBT_APP_NAME_MAX + 1];
    char list[4096];
    const bool withStatus = cursor != NULL;
    const int count = nbt_fs_list_apps(root_.legacy(), names);
    int runningCount = 0;
    if (count < 0) {
        return control_.respond("ERR list\n");
    }
    for (int i = 0; i < count; ++i) {
        core::Result<bool> running = worker_.running(names[i]);
        if (running.get() && running.value()) {
            memmove(names[runningCount++], names[i], sizeof(names[i]));
        }
    }
    for (unsigned i = 0; i < NBT_BUNDLED_COUNT; ++i) {
        core::Result<bool> running = worker_.running(nbt_bundled_apps[i].app);
        if (running.get() && running.value()) {
            snprintf(names[runningCount++], sizeof(names[0]), "%s", nbt_bundled_apps[i].app);
        }
    }
    int length = snprintf(list, sizeof(list), "RUNNING\t%d", runningCount);
    if (length < 0 || length >= static_cast<int>(sizeof(list))) {
        return core::Status::error(ERANGE, "list too large");
    }
    size_t used = static_cast<size_t>(length);
    for (int i = 0; i < runningCount; ++i) {
        char appStatus[NBT_BRIDGE_STATUS_MAX + 1] = "";
        // Statuses while they leave room for the names after them.
        const size_t rest = static_cast<size_t>(runningCount - i) * (NBT_APP_NAME_MAX + 2);
        if (withStatus && used + NBT_BRIDGE_STATUS_MAX + 1 + rest < sizeof(list)) {
            (void)nbt_app_host_status(root_.legacy(), names[i], appStatus);
        }
        length = snprintf(list + used, sizeof(list) - used, "\t%s%s%s", names[i],
                          appStatus[0] ? "|" : "", appStatus);
        if (length < 0 || static_cast<size_t>(length) >= sizeof(list) - used) {
            return core::Status::error(ERANGE, "list too large");
        }
        used += static_cast<size_t>(length);
    }
    if (!terminateLine(list, sizeof(list), used)) {
        return core::Status::error(ERANGE, "list too large");
    }
    return control_.respond(list);
}

} // namespace worker
} // namespace nbt
