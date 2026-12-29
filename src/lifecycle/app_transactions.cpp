// SPDX-License-Identifier: MPL-2.0
/* AppTransactions (nbt/lifecycle/transactions.hpp): the typed face of
 * transactions.cpp and transaction_journal.cpp. */
#include "nbt/lifecycle/transactions.hpp"

#include "nbt/lifecycle/transaction_journal.hpp"
#include "nbt/transaction.h"

#include <errno.h>
#include <string.h>
#include <utility>

namespace nbt {
namespace lifecycle {
namespace {

core::Status operationFailed(const char *message) {
    return core::Status::error(errno ? errno : EIO, message);
}

} // namespace

core::Result<storage::AppTxLock> AppTransactions::lock(const storage::ManagedRoot &root,
                                                       const char *app) {
    core::Result<core::UniqueFd> fd = root.open(NBT_FS_LOCK, app, NULL, NBT_FS_OPEN_LOCK);
    if (!fd.ok()) {
        return core::Result<storage::AppTxLock>::failure(fd.status());
    }
    return storage::AppTxLock::acquire(std::move(fd.value()));
}

core::Result<nbt_installed> AppTransactions::installed(const storage::ManagedRoot &root,
                                                       const char *app) {
    nbt_installed record;
    memset(&record, 0, sizeof(record));
    if (!root.valid() || nbt_tx_installed(const_cast<nbt_fs *>(root.legacy()), app, &record)) {
        return core::Result<nbt_installed>::failure(
            operationFailed("installed record load failed"));
    }
    return core::Result<nbt_installed>::success(record);
}

core::Status AppTransactions::verify(const storage::AppTxLock &lock,
                                     const storage::ManagedRoot &root, const char *app,
                                     nbt_package *package) {
    (void)&lock;
    char error[256];
    if (!root.valid() || !package) {
        return core::Status::error(EINVAL, "invalid transaction arguments");
    }
    if (nbt_tx_verify(const_cast<nbt_fs *>(root.legacy()), app, package, error, sizeof(error))) {
        return operationFailed("package verification failed");
    }
    return core::Status();
}

core::Status AppTransactions::begin(const storage::AppTxLock &lock,
                                    const storage::ManagedRoot &root, const char *app,
                                    const unsigned char approvedHash[32], nbt_package *package) {
    (void)&lock;
    char error[256];
    if (!root.valid() || !approvedHash || !package) {
        return core::Status::error(EINVAL, "invalid transaction arguments");
    }
    if (nbt_tx_begin(const_cast<nbt_fs *>(root.legacy()), app, approvedHash, package, error,
                     sizeof(error))) {
        return operationFailed("application transaction failed");
    }
    return core::Status();
}

core::Status AppTransactions::confirm(const storage::AppTxLock &lock,
                                      const storage::ManagedRoot &root, const char *app) {
    (void)&lock;
    char error[256];
    if (!root.valid() ||
        nbt_tx_confirm(const_cast<nbt_fs *>(root.legacy()), app, error, sizeof(error))) {
        return operationFailed("transaction confirmation failed");
    }
    return core::Status();
}

core::Status AppTransactions::recover(const storage::AppTxLock &lock,
                                      const storage::ManagedRoot &root, const char *app) {
    (void)&lock;
    char error[256];
    if (!root.valid() ||
        nbt_tx_recover(const_cast<nbt_fs *>(root.legacy()), app, error, sizeof(error))) {
        return operationFailed("transaction recovery failed");
    }
    return core::Status();
}

core::Result<nbt_bridge_requirement>
AppTransactions::candidateBridge(const storage::AppTxLock &lock, const storage::ManagedRoot &root,
                                 const char *app) {
    (void)&lock;
    nbt_bridge_requirement bridge;
    memset(&bridge, 0, sizeof(bridge));
    if (!root.valid() ||
        nbt_tx_candidate_bridge(const_cast<nbt_fs *>(root.legacy()), app, &bridge)) {
        return core::Result<nbt_bridge_requirement>::failure(
            operationFailed("candidate bridge unavailable"));
    }
    return core::Result<nbt_bridge_requirement>::success(bridge);
}

#ifdef NBT_TESTING
core::Status AppTransactions::parseJournalForTesting(core::Span<const char> text) {
    return TransactionJournal::parseForTesting(text);
}
#endif

} // namespace lifecycle
} // namespace nbt
