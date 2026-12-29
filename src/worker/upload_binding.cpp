// SPDX-License-Identifier: MPL-2.0
/* An uploaded file bound to what it names: an installed application, a new
 * one or NBT Manager. Its check follows (upload_session.cpp). */
#include "nbt/worker/worker.hpp"

#include "nbt/bundled.h"
#include "nbt/fs.h"
#include "nbt/package/package_verifier.hpp"
#include "nbt/package/patch.hpp"

#include <stdio.h>
#include <string.h>

namespace nbt {
namespace worker {
namespace {

core::Result<nbt_package> patched(const core::Result<package::Patch> &patch) {
    return patch.ok() ? core::Result<nbt_package>::success(patch.value().target)
                      : core::Result<nbt_package>::failure(patch.status());
}

} // namespace

core::Status Worker::bindUpload() {
    state_.batch.naming[0] = 0;
    if (uploadIsManagerRelease()) {
        return batchAdmits("manager", 1).ok() ? bindManager()
                                              : core::Status::error(EINVAL, "left out");
    }
    core::Result<core::UniqueFd> upload =
        root_.open(NBT_FS_SESSION_UPLOAD, "manager", NULL, NBT_FS_READ);
    if (!upload.get()) {
        return reject("upload missing");
    }
    core::Result<nbt_package> named = state_.patch
                                          ? patched(package::peekPatch(upload.value().get()))
                                          : package::PackageVerifier::peekApp(upload.value().get());
    (void)upload.value().reset();
    if (!named.get()) {
        const char *why = named.status().message();
        return reject(strstr(why, NBT_NEWER_MANAGER) ? "this package " NBT_NEWER_MANAGER
                                                       ": update NBT Manager first"
                      : strstr(why, NBT_OTHER_UNIT) ? "this application " NBT_OTHER_UNIT
                                                    : "not an NBT Manager package");
    }
    const char *app = named.value().app;
    const int installed = nbt_fs_exists(root_.legacy(), NBT_FS_PROFILE, app, NULL);
    if (!strcmp(app, "manager") || nbt_app_bundled(app) || installed < 0) {
        return reject("not an application package");
    }
    const core::Status admitted = batchAdmits(app, installed);
    if (!admitted.ok()) {
        return admitted;
    }
    if (!installed) {
        return state_.patch ? reject("not installed") : bindNewApp(app);
    }
    if (!selectApp(app).ok()) {
        char message[sizeof(state_.message)];
        memcpy(message, state_.message, sizeof(message));
        if (!removeSessionUpload().ok()) {
            return fail("cannot remove rejected upload");
        }
        state_.generic = false;
        snprintf(state_.message, sizeof(state_.message), "Package rejected: %.100s", message);
        return core::Status::error(EBUSY, "application unavailable");
    }
    state_.generic = false;
    if (!removeUpload().ok() ||
        nbt_fs_rename(root_.legacy(), NBT_FS_SESSION_UPLOAD, NBT_FS_UPLOAD, state_.app, NULL)) {
        state_.generic = true;
        return reject("cannot stage upload");
    }
    return core::Status();
}

// A new app keeps its session upload through verification against the apps
// key and compatibility ID, then installNew installs it after approval.
core::Status Worker::bindNewApp(const char *app) {
    core::Result<core::UniqueFd> upload =
        root_.open(NBT_FS_SESSION_UPLOAD, "manager", NULL, NBT_FS_READ);
    if (!upload.get()) {
        return reject("upload missing");
    }
    core::Result<nbt_package> named = package::PackageVerifier::peekApp(upload.value().get());
    if (!named.get()) {
        return reject("not an NBT Manager package");
    }
    clearTask(task_);
    task_.task = Task::VerifyNew;
    snprintf(task_.app, sizeof(task_.app), "%s", app);
    snprintf(task_.compatibility, sizeof(task_.compatibility), "%s", named.value().compatibility);
    task_.fd = upload.value().release();
    memcpy(state_.app, app, strlen(app) + 1);
    state_.generic = false;
    state_.newApp = true;
    return core::Status();
}

} // namespace worker
} // namespace nbt
