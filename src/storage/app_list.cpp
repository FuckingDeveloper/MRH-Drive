// SPDX-License-Identifier: MPL-2.0
/* The installed applications, by their profiles. One application's files never
 * cost the others their place: a profile that is no private file of the
 * manager's is left out, never trusted, and the rest are listed
 * (NBTFoundry/manager#18: one bad entry closed the manager for good). */
#include "nbt/bundled.h"
#include "nbt/fs.h"
#include "nbt/storage/path_open.hpp"

#include <dirent.h>
#include <errno.h>
#include <string.h>

int nbt_fs_list_apps_report(nbt_fs *fs, char names[NBT_APP_LIST_MAX][NBT_APP_NAME_MAX + 1],
                            nbt_fs_list_report *report) {
    char path[NBT_PATH_MAX];
    nbt_fs_list_report found;
    int count = 0;
    int result = -1;
    memset(&found, 0, sizeof(found));
    if (report) {
        *report = found;
    }
    if (nbt_fs_path(fs, NBT_FS_PROFILE, "placeholder", NULL, path, sizeof(path))) {
        return -1;
    }
    char *last = strrchr(path, '/');
    if (!last) {
        errno = EINVAL;
        return -1;
    }
    *last = 0;
    DIR *directory = opendir(path);
    if (!directory) {
        return -1;
    }
    struct dirent *entry = NULL;
    for (errno = 0; (entry = readdir(directory)) != NULL; errno = 0) {
        const size_t n = strlen(entry->d_name);
        char name[NBT_APP_NAME_MAX + 1];
        if (n <= 5 || n > NBT_APP_NAME_MAX + 5 || strcmp(entry->d_name + n - 5, ".conf")) {
            continue;
        }
        memcpy(name, entry->d_name, n - 5);
        name[n - 5] = 0;
        // The manager's own applications are not listed (nbt/bundled.h).
        if (!nbt::storage::SafePathOpen::validApp(name) || !strcmp(name, "manager") ||
            nbt_app_bundled(name)) {
            continue;
        }
        // Its file as an open would check it, without the open: asked every second.
        char profile[NBT_PATH_MAX];
        if (nbt_fs_path(fs, NBT_FS_PROFILE, name, NULL, profile, sizeof(profile))) {
            goto done; // the folders above it: nothing here can be trusted
        }
        if (nbt::storage::SafePathOpen::safeExisting(fs, profile)) {
            if (errno == ENOENT) {
                continue; // removed since it was read
            }
            // Not this one, and never loaded; the others are none the worse for it.
            if (!found.skipped++ || strcmp(name, found.first_skipped) < 0) {
                memcpy(found.first_skipped, name, strlen(name) + 1);
                found.skipped_errno = errno;
            }
            continue;
        }
        if (count == NBT_APP_LIST_MAX) {
            ++found.dropped;
            if (strcmp(names[count - 1], name) < 0) {
                continue;
            }
            --count; // the last by name makes room
        }
        int i = count;
        for (; i > 0 && strcmp(names[i - 1], name) > 0; --i) {
            memcpy(names[i], names[i - 1], sizeof(names[i]));
        }
        memcpy(names[i], name, strlen(name) + 1);
        ++count;
    }
    if (!errno) {
        result = count;
        if (report) {
            *report = found;
        }
    }
done:
    const int saved = errno;
    closedir(directory);
    errno = saved;
    return result;
}

int nbt_fs_list_apps(nbt_fs *fs, char names[NBT_APP_LIST_MAX][NBT_APP_NAME_MAX + 1]) {
    return nbt_fs_list_apps_report(fs, names, NULL);
}
