// SPDX-License-Identifier: MPL-2.0
#include "nbt/lifecycle/transaction_journal.hpp"

#include "nbt/app_settings.h"
#include "nbt/core/fault.hpp"
#include "nbt/core/text.hpp"
#include "nbt/model/installed_record.hpp"
#include "nbt/storage/app_assets.hpp"
#include "nbt/util.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

namespace nbt {
namespace lifecycle {
namespace {

using model::InstalledRecord;

const size_t kJournalSize = 1024 + 2 * NBT_BRIDGE_TEXT_MAX + NBT_MANIFEST_MAX;

bool validTx(const char *s) {
    unsigned char value[16];
    return s && !nbt_hex_decode(s, value, sizeof(value));
}

bool validPhase(const char *s) {
    return s && (!strcmp(s, "PREPARED") || !strcmp(s, "BACKED_UP") || !strcmp(s, "INSTALLED") ||
                 !strcmp(s, "CONFIRMED"));
}

} // namespace

TransactionJournal::TransactionJournal()
    : tx_(), phase_(), oldRecord_(), newRecord_(), settings_(), hasSchema_(false) {
}

void TransactionJournal::reset(const nbt_installed &oldRecord, const nbt_package &package) {
    memset(tx_, 0, sizeof(tx_));
    memset(phase_, 0, sizeof(phase_));
    oldRecord_ = oldRecord;
    settings_ = package.settings;
    hasSchema_ = true;
    memset(&newRecord_, 0, sizeof(newRecord_));
    newRecord_.bridge = package.bridge;
    newRecord_.sequence = static_cast<unsigned long long>(package.sequence);
    newRecord_.highwater =
        oldRecord.highwater > package.sequence ? oldRecord.highwater : package.sequence;
    memcpy(newRecord_.version, package.version, strlen(package.version) + 1);
}

int TransactionJournal::parse(char *text) {
    const int level = InstalledRecord::levelOf(text, "NBTJ");
    if (level < 0) {
        return -1;
    }
    char *p = InstalledRecord::afterLevel(text);
    char *value = nbt_field(&p, "tx");
    if (!validTx(value)) {
        return -1;
    }
    memcpy(tx_, value, sizeof(tx_));
    value = nbt_field(&p, "phase");
    if (!validPhase(value)) {
        return -1;
    }
    memcpy(phase_, value, strlen(value) + 1);
    if (InstalledRecord::parseFields(&p, "old_", &oldRecord_, static_cast<unsigned>(level)) ||
        InstalledRecord::parseFields(&p, "new_", &newRecord_, static_cast<unsigned>(level)) ||
        newRecord_.highwater < oldRecord_.highwater) {
        return -1;
    }
    // Journals from earlier releases have no schema. A declared empty schema
    // still carries the NBTSETTINGS1 header and clears old declarations.
    hasSchema_ = *p != 0;
    if (hasSchema_) {
        uint64_t length = 0;
        const char *field = nbt_field(&p, "settings_bytes");
        if (!field || nbt_parse_u64(field, &length, 0) || length > NBT_MANIFEST_MAX ||
            length != strlen(p) || nbt_settings_schema_parse(p, strlen(p), &settings_)) {
            return -1;
        }
    }
    const unsigned oldLvl = InstalledRecord::recordLevel(&oldRecord_);
    const unsigned newLvl = InstalledRecord::recordLevel(&newRecord_);
    const unsigned used = oldLvl > newLvl ? oldLvl : newLvl;
    return used == static_cast<unsigned>(level) ? 0 : -1;
}

int TransactionJournal::load(nbt_fs *fs, const char *app, nbt_fs_path_kind kind) {
    char text[kJournalSize];
    if (InstalledRecord::readText(fs, kind, app, text, sizeof(text)) || parse(text)) {
        errno = EINVAL;
        return -1;
    }
    return 0;
}

int TransactionJournal::writePhase(nbt_fs *fs, const char *app, const char *phase) {
    char text[kJournalSize];
    char oldBridge[NBT_BRIDGE_TEXT_MAX + 80];
    char newBridge[NBT_BRIDGE_TEXT_MAX + 80];
    snprintf(phase_, sizeof(phase_), "%s", phase);
    // Each record's bridge lines, then its asset line.
    const int oldN =
        nbt_bridge_requirement_format(&oldRecord_.bridge, "old_", oldBridge, sizeof(oldBridge));
    const int newN =
        nbt_bridge_requirement_format(&newRecord_.bridge, "new_", newBridge, sizeof(newBridge));
    if (oldN < 0 || newN < 0 ||
        InstalledRecord::formatAssets(&oldRecord_, "old_", oldBridge + oldN,
                                      sizeof(oldBridge) - static_cast<size_t>(oldN)) < 0 ||
        InstalledRecord::formatAssets(&newRecord_, "new_", newBridge + newN,
                                      sizeof(newBridge) - static_cast<size_t>(newN)) < 0) {
        return -1;
    }
    const unsigned oldLvl = InstalledRecord::recordLevel(&oldRecord_);
    const unsigned newLvl = InstalledRecord::recordLevel(&newRecord_);
    const int n = snprintf(
        text, sizeof(text),
        "NBTJ%u\ntx=%s\nphase=%s\n"
        "old_sequence=%020llu\nold_highwater=%020llu\nold_version=%s\nold_sha256=%s\n%s"
        "new_sequence=%020llu\nnew_highwater=%020llu\nnew_version=%s\nnew_sha256=%s\n%s",
        oldLvl > newLvl ? oldLvl : newLvl, tx_, phase_, oldRecord_.sequence, oldRecord_.highwater,
        oldRecord_.version, oldRecord_.sha256, oldBridge, newRecord_.sequence, newRecord_.highwater,
        newRecord_.version, newRecord_.sha256, newBridge);
    if (n < 0 || n >= static_cast<int>(sizeof(text))) {
        errno = EINVAL;
        return -1;
    }
    if (hasSchema_) {
        char schema[NBT_MANIFEST_MAX + 1];
        const int length = nbt_settings_schema_format(&settings_, schema, sizeof(schema));
        const size_t available = sizeof(text) - static_cast<size_t>(n);
        if (length < 0) {
            return -1;
        }
        const int added = snprintf(text + n, available, "settings_bytes=%d\n%s", length, schema);
        if (added < 0 || static_cast<size_t>(added) >= available) {
            return -1;
        }
    }
    return InstalledRecord::atomicText(fs, app, NBT_FS_JOURNAL_NEXT, NBT_FS_JOURNAL, text);
}

int TransactionJournal::confirm(nbt_fs *fs, const char *app, char *error, unsigned errorSize,
                                bool *settingsFailed) {
    TransactionJournal j;
    char active[65];
    if (j.load(fs, app) || strcmp(j.phase(), "INSTALLED") ||
        transactionFileHash(fs, NBT_FS_ACTIVE, app, NULL, active) ||
        strcmp(active, j.newRecord().sha256)) {
        return errorOut(error, errorSize, "cannot confirm transaction");
    }
    if (j.writePhase(fs, app, "CONFIRMED")) {
        return errorOut(error, errorSize, "cannot persist confirmation");
    }
    NBT_FAULT_POINT("NBT_TEST_FAULT", "confirmed");
    if (InstalledRecord::writeRecord(fs, app, &j.newRecord())) {
        return errorOut(error, errorSize, "cannot persist installed version");
    }
    NBT_FAULT_POINT("NBT_TEST_FAULT", "recorded");
    const bool failed = j.hasSchema_ && nbt_app_settings_save_schema(fs, app, &j.settings_);
    if (settingsFailed) {
        *settingsFailed = failed;
    } else if (failed) {
        return errorOut(error, errorSize, "confirmed settings require recovery");
    }
    NBT_FAULT_POINT("NBT_TEST_FAULT", "schema-published");
    if (nbt_fs_unlink(fs, NBT_FS_JOURNAL, app, NULL) || nbt_fs_barrier(fs, app, j.tx())) {
        return errorOut(error, errorSize, "cannot complete transaction");
    }
    // The previous executable has no use from here on, and each update used
    // to leave one (car, 0.13.0: 65 MiB left of 368, and FBNeo's update no
    // longer fitted). Left by a crash here: the next update removes it.
    if (nbt_fs_discard_tx(fs, app) > 0) {
        (void)nbt_fs_barrier(fs, app, NULL);
    }
    if (errorSize) {
        *error = 0;
    }
    return 0;
}

int TransactionJournal::recover(nbt_fs *fs, const char *app, char *error, unsigned errorSize) {
    TransactionJournal j;
    char hash[65];
    int exists = nbt_fs_exists(fs, NBT_FS_JOURNAL, app, NULL);
    int next = nbt_fs_exists(fs, NBT_FS_JOURNAL_NEXT, app, NULL);
    if (exists < 0 || next < 0) {
        return errorOut(error, errorSize, "unsafe journal path");
    }
    if (!exists && next) {
        if (j.load(fs, app, NBT_FS_JOURNAL_NEXT) || strcmp(j.phase(), "PREPARED") ||
            nbt_fs_rename(fs, NBT_FS_JOURNAL_NEXT, NBT_FS_JOURNAL, app, NULL)) {
            return errorOut(error, errorSize, "incomplete or invalid journal");
        }
        exists = 1;
        next = 0;
    }
    if (!exists) {
        if (nbt_fs_exists(fs, NBT_FS_RECORD_NEXT, app, NULL) != 0) {
            return errorOut(error, errorSize, "unexpected pending record");
        }
        // An update stopped before its journal: what it staged goes.
        if (nbt_fs_discard_tx(fs, app) > 0) {
            (void)nbt_fs_barrier(fs, app, NULL);
        }
        if (errorSize) {
            *error = 0;
        }
        return 0;
    }
    if (j.load(fs, app)) {
        return errorOut(error, errorSize, "invalid transaction journal");
    }
    if (next && nbt_fs_unlink(fs, NBT_FS_JOURNAL_NEXT, app, NULL)) {
        return errorOut(error, errorSize, "cannot remove pending journal");
    }
    const int recordNext = nbt_fs_exists(fs, NBT_FS_RECORD_NEXT, app, NULL);
    if (recordNext < 0 || (recordNext && nbt_fs_unlink(fs, NBT_FS_RECORD_NEXT, app, NULL))) {
        return errorOut(error, errorSize, "unsafe pending record");
    }
    const int active = nbt_fs_exists(fs, NBT_FS_ACTIVE, app, NULL);
    const int backup = nbt_fs_exists(fs, NBT_FS_BACKUP, app, j.tx());
    const int candidate = nbt_fs_exists(fs, NBT_FS_CANDIDATE, app, j.tx());
    if (active < 0 || backup < 0 || candidate < 0) {
        return errorOut(error, errorSize, "unsafe transaction files");
    }
    if (!strcmp(j.phase(), "CONFIRMED")) {
        if (!active || !backup || transactionFileHash(fs, NBT_FS_ACTIVE, app, NULL, hash) ||
            strcmp(hash, j.newRecord().sha256) ||
            transactionFileHash(fs, NBT_FS_BACKUP, app, j.tx(), hash) ||
            strcmp(hash, j.oldRecord().sha256) ||
            InstalledRecord::writeRecord(fs, app, &j.newRecord())) {
            return errorOut(error, errorSize, "confirmed transaction cannot be recovered");
        }
        if (j.hasSchema_ && nbt_app_settings_save_schema(fs, app, &j.settings_)) {
            return errorOut(error, errorSize, "cannot recover confirmed settings");
        }
    } else if (backup) {
        if (transactionFileHash(fs, NBT_FS_BACKUP, app, j.tx(), hash) ||
            strcmp(hash, j.oldRecord().sha256)) {
            return errorOut(error, errorSize, "previous executable is invalid");
        }
        if (active && (transactionFileHash(fs, NBT_FS_ACTIVE, app, NULL, hash) ||
                       strcmp(hash, j.newRecord().sha256))) {
            return errorOut(error, errorSize, "unexpected installed executable");
        }
        if (nbt_fs_rename(fs, NBT_FS_BACKUP, NBT_FS_ACTIVE, app, j.tx()) ||
            nbt_fs_barrier(fs, app, j.tx())) {
            return errorOut(error, errorSize, "cannot restore previous executable");
        }
        NBT_FAULT_POINT("NBT_TEST_FAULT", "recovery-restored");
    } else if (!active || transactionFileHash(fs, NBT_FS_ACTIVE, app, NULL, hash) ||
               strcmp(hash, j.oldRecord().sha256)) {
        return errorOut(error, errorSize, "previous executable unavailable");
    }
    if (strcmp(j.phase(), "CONFIRMED") &&
        storage::restoreAssets(fs, app, j.tx(), j.oldRecord().assets[0] != 0)) {
        return errorOut(error, errorSize, "cannot restore previous assets");
    }
    NBT_FAULT_POINT("NBT_TEST_FAULT", "recovery-assets");
    if ((candidate && nbt_fs_unlink(fs, NBT_FS_CANDIDATE, app, j.tx())) ||
        nbt_fs_assets_remove(fs, NBT_FS_ASSETS_CANDIDATE, app, j.tx())) {
        return errorOut(error, errorSize, "cannot remove staged executable");
    }
    NBT_FAULT_POINT("NBT_TEST_FAULT", "recovery-cleaned");
    if (nbt_fs_unlink(fs, NBT_FS_JOURNAL, app, NULL) || nbt_fs_barrier(fs, app, j.tx())) {
        return errorOut(error, errorSize, "cannot finish recovery");
    }
    NBT_FAULT_POINT("NBT_TEST_FAULT", "recovery-finished");
    if (nbt_fs_discard_tx(fs, app) > 0) {
        (void)nbt_fs_barrier(fs, app, NULL);
    }
    if (errorSize) {
        *error = 0;
    }
    return 0;
}

#ifdef NBT_TESTING
core::Status TransactionJournal::parseForTesting(core::Span<const char> text) {
    char copy[kJournalSize];
    TransactionJournal parsed;
    if (!core::copyTerminated(core::StringRef(text.data(), text.size()),
                              core::Span<char>(copy, sizeof(copy)))
             .ok()) {
        return core::Status::error(EINVAL, "invalid transaction journal size");
    }
    return parsed.parse(copy) ? core::Status::error(EINVAL, "invalid transaction journal")
                              : core::Status();
}
#endif

} // namespace lifecycle
} // namespace nbt
