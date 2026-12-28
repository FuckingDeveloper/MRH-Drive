// SPDX-License-Identifier: MPL-2.0
#include "nbt/worker/daemon.hpp"

#include "nbt/app_compat.h"
#include "nbt/app_host.h"
#include "nbt/autostart.h"
#include "nbt/bridge.h"
#include "nbt/core/system.hpp"
#include "nbt/crypto/threads.hpp"
#include "nbt/firewall.h"
#include "nbt/fs.h"
#include "nbt/gui/phone_wake.hpp"
#include "nbt/log.h"
#include "nbt/log/head_unit.hpp"
#include "nbt/manager_store.h"
#include "nbt/platform/unit.hpp"
#include "nbt/process/runner_path.hpp"
#include "nbt/process/sandbox_limits.hpp"
#include "nbt/transaction.h"
#include "nbt/worker/shortcut_dispatch.hpp"
#include "nbt/worker/storage_report.hpp"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <unistd.h>

namespace nbt {
namespace worker {
namespace {

const char *stateName(State state) {
    static const char *const names[] = {"idle",       "session",   "verified",
                                        "installing", "installed", "failed"};
    const unsigned index = static_cast<unsigned>(state);
    return index < sizeof(names) / sizeof(names[0]) ? names[index] : "unknown";
}

bool managerOnTrial(nbt_fs *fs) {
    nbt_manager_state state;
    return !nbt_manager_store_inspect(fs, &state) && state.pending;
}

} // namespace

Daemon::Daemon(int controlFd)
    : root_(), children_(), hosts_(), worker_(root_, children_, hosts_), web_(worker_), wfd_(),
      wfdJob_(wfd_), controlOwner_(controlFd), control_(controlFd),
      dispatcher_(root_, worker_, web_, wfdJob_, control_), loggedState_(State::Idle),
      loggedOpened_(false), loggedMessage_(), phoneGroup_(wfdJob_) {
    loggedMessage_[0] = 0;
}

core::Status Daemon::initialize(const char *root, const char *self) {
    if (fcntl(controlOwner_.get(), F_SETFD, FD_CLOEXEC) < 0) {
        return core::Status::fromErrno("cannot configure control descriptor");
    }
    core::Status status = root_.initialize(root);
    if (!status.ok()) {
        return status;
    }
    // First: what fails from here on is in the debug log, not only the exit status.
    const bool logging = nbt_log_open(root_.legacy(), "worker") > 0;
    if (logging) {
        nbt_logf("start");
    }
    // Phones are not the manager: without their folders it opens all the same
    // (NBTFoundry/manager#18) and tries again while it runs.
    startPhones(0);
    // Before any thread: verification and copies run on the worker's job.
    if (!crypto::initializeThreads() || !worker_.initializeJobs()) {
        return core::Status::error(ENOMEM, "worker job setup failed");
    }
    if (platform::unit().phoneGroup) { // its MOST client: none for an access point
        wfdJob_.initialize();
    }
    (void)web_.startUsb(); // both transports whenever their hardware and ownership allow
    // No manager lock of its own: the launcher, the worker's only parent,
    // holds the manager operation lock for the worker's whole life (setup,
    // staging and provisioning stay out) and must itself write the manager
    // state meanwhile, to confirm a trial after 30 healthy seconds.
#ifdef NBT_TESTING
    (void)nbt_app_host_set_self(self, root);
#else
    (void)nbt_app_host_set_self(self, NULL);
#endif
    process::setRunnerBeside(self); // the health check of a runner application
    clearLeftovers(root_.legacy());
    if (logging) {
        logStorage(root);
        log::logHeadUnit();
    }
    const int removed = nbt_firewall_close();
    if (removed > 0) {
        nbt_logf("firewall: removed %d session rule(s) left by an earlier worker", removed);
    }
    return core::Status();
}

void Daemon::logChanges() {
    const WorkerState &state = worker_.state();
    if (state.state == loggedState_ && !strcmp(state.message, loggedMessage_) &&
        state.session.opened() == loggedOpened_) {
        return;
    }
    if (state.session.opened() && !loggedOpened_) {
        nbt_logf("upload page opened");
    }
    if (state.state != loggedState_ || strcmp(state.message, loggedMessage_)) {
        nbt_logf("state %s: %s", stateName(state.state), state.message[0] ? state.message : "-");
    }
    loggedState_ = state.state;
    loggedOpened_ = state.session.opened();
    snprintf(loggedMessage_, sizeof(loggedMessage_), "%s", state.message);
}

core::Status Daemon::command(char *line, uint64_t nowMs) {
    return dispatcher_.dispatch(line, nowMs);
}

void Daemon::startPhones(uint64_t nowMs) {
    if (web_.ready() || nowMs < nextPhonesMs_) {
        return;
    }
    nextPhonesMs_ = nowMs + 10000;
    const core::Status status = web_.initialize();
    if (status.ok()) {
        if (phonesError_) {
            nbt_logf("phones: available again");
            (void)web_.startUsb();
        }
        phonesError_ = 0;
    } else if (status.code() != phonesError_) {
        phonesError_ = status.code();
        nbt_logf("phones: unavailable, %s cannot be used (errno %d); the manager runs without "
                 "phones and tries again",
                 status.message(), status.code());
    }
}

/* A reply that waited (SESSION, SETUP, SELFTEST PREPARE), as any command's: its
 * handler's failure is answered, only the channel's ends the worker. */
core::Status Daemon::pendingReply(uint64_t nowMs) {
    const unsigned before = control_.replies();
    const core::Status status = dispatcher_.poll(nowMs);
    return control_.answerFailure(status, "(pending reply)", before, dispatcher_.replyPending());
}

int Daemon::run() {
    int result = 1;
    core::Status ended; // what ended the loop, when not the GUI
    uint64_t nextListen = 0, nextAlso = 0, nextHandover = 0;
    bool autostartWaits = false; // handed over during an update: started once it ends
    while (!control_.quitting()) {
        core::Result<uint64_t> now = core::monotonicMs();
        if (!now.get()) {
            ended = now.status();
            break;
        }
        startPhones(now.value());
        worker_.poll(now.value());
        wfdJob_.poll(now.value());
        // This boot's automatic starts, and App shortcuts, handed over while
        // this session holds the manager operation lock (launcher/door.cpp).
        if (now.value() >= nextHandover) {
            nextHandover = now.value() + 250;
            if (gui::flagRecordTake(gui::autostartHandoverPath())) {
                nbt_logf("autostart: handed over by the boot's automatic start");
                autostartWaits = true;
            }
            // Not during an update (its host refuses: car, 0.13.0) nor while a
            // new manager is on trial (its health check: car, 0.15.0).
            const WorkerState &work = worker_.state();
            if (autostartWaits && !work.updateLock.valid() && work.state != State::Installing &&
                !managerOnTrial(root_.legacy())) {
                autostartWaits = false;
                web_.yieldUsbForAutostart(now.value());
                (void)autostartDispatch(root_.legacy());
            }
            const char slot = gui::flagRecordTakeValue(gui::shortcutHandoverPath());
            if (slot) { // an App shortcut pressed while this session holds the lock
                (void)shortcutDispatch(root_.legacy(), static_cast<unsigned>(slot - '0'));
            }
        }
        const platform::Unit &unit = platform::unit();
        if (unit.phoneGroup) {
            phoneGroup_.poll(now.value(), unit.phoneWifi,
                             web_.wifiAllowed(now.value()) && !dispatcher_.replyPending() &&
                                 worker_.state().state == State::Idle);
        }
        // Not while SESSION waits for Wi-Fi Direct: it listens on its own interface after.
        if (web_.wifiAllowed(now.value()) && !web_.listeningOn(unit.phoneWifi) &&
            !dispatcher_.replyPending() && now.value() >= nextListen) {
            if (web_.listening()) {
                (void)web_.listenAlso(unit.phoneWifi, 8080);
            } else {
                (void)web_.listen(unit.phoneWifi, 8080);
            }
            nextListen = now.value() + 1000;
        }
        // The CarPlay hotspot too, once up: a phone wireless projection keeps on it.
        if (unit.phoneWifiAlso && web_.wifiAllowed(now.value()) &&
            !web_.listeningOn(unit.phoneWifiAlso) && !dispatcher_.replyPending() &&
            now.value() >= nextAlso) {
            (void)web_.listenAlso(unit.phoneWifiAlso, 8080);
            nextAlso = now.value() + 1000;
        }
        logChanges();
        fd_set readers;
        fd_set writers;
        FD_ZERO(&readers);
        FD_ZERO(&writers);
        FD_SET(controlOwner_.get(), &readers);
        int highest = controlOwner_.get();
        web_.sets(&readers, &writers, &highest);
        wfdJob_.sets(&readers, &highest);
        worker_.sets(&readers, &highest);
        struct timeval timeout = {0, 200000};
        const int selected = select(highest + 1, &readers, &writers, NULL, &timeout);
        if (selected < 0) {
            if (errno == EINTR) {
                continue;
            }
            ended = core::Status::fromErrno("waiting for requests failed");
            break;
        }
        now = core::monotonicMs();
        if (!now.get()) {
            ended = now.status();
            break;
        }
        if (wfdJob_.fd() >= 0 && FD_ISSET(wfdJob_.fd(), &readers)) {
            wfdJob_.poll(now.value());
        }
        // A pending SESSION reply, then the commands that waited for it.
        if (dispatcher_.replyPending()) {
            ended = pendingReply(now.value());
            if (ended.ok() && !dispatcher_.replyPending()) {
                ended = control_.process(*this, now.value());
            }
            if (!ended.ok()) {
                break;
            }
        }
        web_.pollUsb(now.value()); // invalidate a detached proposal before a local Yes
        if (FD_ISSET(controlOwner_.get(), &readers)) {
            ended = control_.read(*this, now.value());
            if (!ended.ok()) {
                break;
            }
        }
        web_.handle(worker_, &readers, &writers, now.value());
        logChanges();
    }
    // The GUI closing its end is how every session ends (it never sends QUIT):
    // status 0. Anything else is a failure, and the log names it.
    if (control_.quitting() || control_.closed()) {
        result = 0;
        nbt_logf("exit (%s)", control_.quitting() ? "quit" : "control channel closed");
    } else {
        nbt_logf("exit (failed: %s, errno %d), status 1", ended.message(), ended.code());
        fprintf(stderr, "nbt-managerd: %s (%s)\n", ended.message(), strerror(ended.code()));
    }
    web_.stopUsb();
    web_.close(worker_);
    wfdJob_.shutdown();
    worker_.shutdown();
    return result;
}

} // namespace worker
} // namespace nbt
