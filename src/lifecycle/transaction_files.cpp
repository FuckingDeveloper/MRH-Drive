// SPDX-License-Identifier: MPL-2.0
#include "nbt/lifecycle/transaction_journal.hpp"

#include "nbt/manager_state.h"
#include "nbt/model/installed_record.hpp"
#include "nbt/storage/path_open.hpp"
#include "nbt/util.h"

#include <errno.h>
#include <openssl/sha.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

namespace nbt {
namespace lifecycle {

int transactionFileHash(nbt_fs *fs, nbt_fs_path_kind kind, const char *app, const char *tx,
                        char out[65]) {
    unsigned char bytes[8192];
    unsigned char digest[32];
    SHA256_CTX ctx;
    const int fd = nbt_fs_open(fs, kind, app, tx, NBT_FS_READ);
    if (fd < 0) {
        return -1;
    }
    SHA256_Init(&ctx);
    for (;;) {
        const ssize_t n = read(fd, bytes, sizeof(bytes));
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n < 0) {
            close(fd);
            return -1;
        }
        if (!n) {
            break;
        }
        SHA256_Update(&ctx, bytes, static_cast<size_t>(n));
    }
    close(fd);
    SHA256_Final(digest, &ctx);
    return nbt_hex(digest, sizeof(digest), out, 65);
}

} // namespace lifecycle
} // namespace nbt

int nbt_tx_lock(nbt_fs *fs, const char *app) {
    return nbt::storage::SafePathOpen::lockNonBlocking(fs, NBT_FS_LOCK, app);
}

int nbt_tx_manager_lock(nbt_fs *fs) {
    char text[NBT_MANAGER_STATE_MAX];
    char path[NBT_PATH_MAX];
    nbt_manager_state state;
    struct stat st;
    if (nbt_fs_path(fs, NBT_FS_STATE_DIR, "manager", NULL, path, sizeof(path))) {
        return -1;
    }
    if (lstat(path, &st)) {
        return errno == ENOENT ? -2 : -1;
    }
    int lock = nbt_fs_manager_operation_lock(fs);
    if (lock < 0) {
        lock = nbt_fs_manager_operation_parent(fs); // the worker under its launcher
    }
    if (lock < 0) {
        errno = EAGAIN; // another process holds it: App Manager is open, or another operation
        return -1;
    }
    const int present = nbt_fs_exists(fs, NBT_FS_MANAGER_STATE, "manager", NULL);
    if (present < 0 || nbt_fs_exists(fs, NBT_FS_MANAGER_STATE_NEXT, "manager", NULL) != 0 ||
        (present && (nbt::model::InstalledRecord::readText(fs, NBT_FS_MANAGER_STATE, "manager",
                                                           text, sizeof(text)) ||
                     nbt_manager_state_parse(text, strlen(text), &state) || state.pending))) {
        close(lock);
        errno = EBUSY; // a manager release waits for its trial's confirmation
        return -1;
    }
    return lock;
}

int nbt_tx_prune(nbt_fs *fs, const char *app) {
    const int lock = nbt_tx_lock(fs, app);
    if (lock < 0) {
        return 0; // an update is under way: it cleans up after itself
    }
    int removed = 0;
    if (nbt_fs_exists(fs, NBT_FS_JOURNAL, app, NULL) == 0 &&
        nbt_fs_exists(fs, NBT_FS_JOURNAL_NEXT, app, NULL) == 0) {
        removed = nbt_fs_discard_tx(fs, app);
        if (removed > 0) {
            (void)nbt_fs_barrier(fs, app, NULL);
        }
    }
    close(lock);
    return removed > 0 ? removed : 0;
}
