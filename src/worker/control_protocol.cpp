// SPDX-License-Identifier: MPL-2.0
#include "nbt/worker/control_protocol.hpp"

#include "nbt/app_compat.h"
#include "nbt/app_faults.h"
#include "nbt/app_host.h"
#include "nbt/bundled.h"
#include "nbt/core/checked.hpp"
#include "nbt/core/span.hpp"
#include "nbt/core/system.hpp"
#include "nbt/core/text.hpp"
#include "nbt/fs.h"
#include "nbt/log.h"
#include "nbt/permissions.h"
#include "nbt/transaction.h"
#include "nbt/util.h"
#include "nbt/worker/ipc_dispatcher.hpp"
#include "nbt/worker/receiving_status.hpp"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

namespace nbt {
namespace worker {
ControlProtocol::ControlProtocol(int fd)
    : fd_(fd), quitting_(false), negotiated_(false), closed_(false), broken_(false), replies_(0),
      inputSize_(0) {
}

core::Status ControlProtocol::respond(const char *message) {
    if (!message) {
        return core::Status::error(EINVAL, "missing control response");
    }
    core::Result<uint64_t> now = core::monotonicMs();
    if (!now.get()) {
        return now.status();
    }
    uint64_t deadline;
    if (!core::checkedAdd(now.value(), UINT64_C(15000), &deadline)) {
        return core::Status::error(ERANGE, "control deadline overflow");
    }
    const core::Status written = core::writeWithDeadline(
        fd_, core::Span<const uint8_t>(reinterpret_cast<const uint8_t *>(message), strlen(message)),
        deadline);
    if (written.ok()) {
        ++replies_;
    } else {
        broken_ = true;
    }
    return written;
}

core::Status ControlProtocol::read(ControlHandler &handler, uint64_t nowMs) {
    if (inputSize_ >= sizeof(input_)) {
        return core::Status::error(EOVERFLOW, "control input too large");
    }
    const ssize_t count = ::read(fd_, input_ + inputSize_, sizeof(input_) - inputSize_);
    if (count < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) {
        return core::Status();
    }
    if (count < 0) {
        return core::Status::fromErrno("control channel read failed");
    }
    if (!count) {
        closed_ = true;
        return core::Status::error(ECONNRESET, "control channel closed");
    }
    inputSize_ += static_cast<size_t>(count);
    return process(handler, nowMs);
}

core::Status ControlProtocol::answerFailure(const core::Status &failed, const char *command,
                                            unsigned repliesBefore, bool replyPending) {
    if (failed.ok() || broken_) {
        return failed;
    }
    // Its first word only: what follows may be a code or a digest.
    nbt_logf("command %.*s failed: %s (errno %d); the worker goes on",
             static_cast<int>(strcspn(command, " ")), command, failed.message(), failed.code());
    return replies_ == repliesBefore && !replyPending ? respond("ERR internal\n") : core::Status();
}

core::Status ControlProtocol::process(ControlHandler &handler, uint64_t nowMs) {
    size_t start = 0;
    for (size_t i = 0; i < inputSize_ && !handler.replyPending(); ++i) {
        const unsigned char c = static_cast<unsigned char>(input_[i]);
        if (c == '\n') {
            input_[i] = 0;
            const unsigned before = replies_;
            core::Status status = handler.command(input_ + start, nowMs);
            status = answerFailure(status, input_ + start, before, handler.replyPending());
            if (!status.ok()) {
                return status;
            }
            start = i + 1;
        } else if (c < 32 || c > 126) {
            return core::Status::error(EINVAL, "invalid control byte");
        }
    }
    if (start) {
        memmove(input_, input_ + start, inputSize_ - start);
        inputSize_ -= start;
    }
    return inputSize_ == sizeof(input_)
               ? core::Status::error(EOVERFLOW, "control command too large")
               : core::Status();
}

core::Status IpcDispatcher::handleStatus() {
    nbt_installed installed;
    char hash[65] = "-";
    char output[512];
    const char *version = "-";
    const char *pending = "-";
    unsigned long long sequence = 0;
    const WorkerState &state = worker_.state();
    // A package arriving from a paired phone, before its session: the GUI
    // shows its download (PROTOCOL.md "Install progress").
    const UpdateBatch &batch = state.batch;
    if (web_.api().receiving() && state.state != State::Verified &&
        state.state != State::Installing) {
        receivingStatus(root_, batch, output, sizeof(output));
        return control_.respond(output);
    }
    if (batch.phase != BatchPhase::None) {
        const core::Result<bool> handled = batchStatus(output, sizeof(output));
        if (!handled.get()) {
            return handled.status();
        }
        if (handled.value()) {
            return control_.respond(output);
        }
    }
    int stateNumber = static_cast<int>(state.state);
    if (state.state == State::Session && state.session.opened()) {
        stateNumber = 6;
    }
    const char *app = state.generic || !state.app[0] ? "-" : state.app;
    if (state.managerUpdate) {
        version = state.managerInstalled;
    } else if (strcmp(app, "-") && !nbt_tx_installed(root_.legacy(), state.app, &installed)) {
        version = installed.version;
    }
    if (state.state == State::Verified || state.state == State::Installing) {
        pending = state.pending.version;
        sequence = static_cast<unsigned long long>(state.pending.sequence);
        if (!core::hexEncode(core::Span<const uint8_t>(state.pending.package_hash, 32),
                             core::Span<char>(hash, sizeof(hash)))
                 .ok()) {
            return core::Status::error(EIO, "cannot format package hash");
        }
    }
    // The pending package's ninth field names the developer whose key signed
    // it, a tenth its permissions and those an update adds (docs/permissions.md).
    const bool reviewed = state.state == State::Verified || state.state == State::Installing;
    const bool developer = reviewed && state.developer[0];
    const bool permissions = reviewed && state.permissions;
    char tenth[24] = "\t";
    if (!permissions ||
        nbt_permissions_format(state.permissions, state.newPermissions, tenth + 1, 23) < 0) {
        tenth[0] = 0;
    }
    // An eleventh, `run:<index>:<total>`, for a package of an update run
    // (update_run.hpp); the ninth and tenth are then always there.
    char eleventh[24] = "";
    const bool run = reviewed && updateRunIndex(state.run) != 0;
    if (run) {
        snprintf(eleventh, sizeof(eleventh), "\trun:%u:%u", updateRunIndex(state.run),
                 state.run.total);
        if (!tenth[0]) {
            snprintf(tenth, sizeof(tenth), "\tperm:0:0");
        }
    }
    const int length = snprintf(
        output, sizeof(output), "STATUS\t%d\t%s\t%s\t%s\t%llu\t%s\t%s%s%s%s%s\n", stateNumber, app,
        version, pending, sequence, hash, state.message[0] ? state.message : "-",
        developer || permissions || run ? "\t" : "",
        developer            ? state.developer
        : permissions || run ? "-"
                             : "",
        tenth, eleventh);
    return length < 0 || length >= static_cast<int>(sizeof(output))
               ? core::Status::error(ERANGE, "status response too large")
               : control_.respond(output);
}

core::Status IpcDispatcher::handleStopRemove(bool removing, const char *app, bool fault,
                                             uint64_t nowMs) {
    if (!removing) {
        const core::Status stopped = worker_.stop(app, nowMs);
        if (stopped.ok() && fault && app) {
            (void)nbt_app_fault_record(root_.legacy(), app);
        }
        return control_.respond(stopped.ok() ? "OK\n" : "ERR stop\n");
    }
    if (!app) {
        return control_.respond("ERR invalid-command\n");
    }
    // In NBT_APP_REMOVE*'s order: removed, running, busy, missing.
    static const char *const kReplies[] = {"OK\n", "ERR running\n", "ERR busy\n", "ERR missing\n"};
    static const char *const kLogs[] = {"uninstalled", "refused, it is running",
                                        "refused, the manager is busy", "not installed"};
    const core::Result<int> removed = worker_.remove(app, nowMs);
    if (!removed.get()) {
        nbt_logf("uninstall %s: failed (errno %d)", app, removed.status().code());
        return control_.respond(removed.status().code() == EINVAL ? "ERR invalid-command\n"
                                                                  : "ERR remove\n");
    }
    nbt_logf("uninstall %s: %s", app, kLogs[removed.value()]);
    return control_.respond(kReplies[removed.value()]);
}

core::Status IpcDispatcher::handleUnblock(const char *app) {
    if (!app || !nbt_token_valid(app, NBT_ID_MAX, 0) || !strcmp(app, "manager") ||
        nbt_fs_exists(root_.legacy(), NBT_FS_PROFILE, app, NULL) != 1) {
        return control_.respond("ERR invalid-command\n");
    }
    return control_.respond(nbt_app_fault_clear(root_.legacy(), app) ? "ERR unblock\n" : "OK\n");
}

} // namespace worker
} // namespace nbt
