// SPDX-License-Identifier: MPL-2.0
#include "nbt/storage/asset_tree.hpp"

#include "nbt/core/unique_fd.hpp"
#include "nbt/crypto/sha256.hpp"
#include "nbt/package.h"

#include <algorithm>
#include <array>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace nbt {
namespace storage {
namespace {

typedef std::array<uint8_t, 32> Digest;

struct Walk {
    char path[NBT_PATH_MAX];
    size_t start; // of the path within the assets folder
    dev_t device;
    std::vector<Digest> files;
};

core::Span<const uint8_t> bytes(const void *data, size_t size) {
    return core::Span<const uint8_t>(static_cast<const uint8_t *>(data), size);
}

bool hashFile(Walk &walk, const struct stat &listed) {
    int flags = O_RDONLY;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
    core::UniqueFd fd(open(walk.path, flags));
    struct stat st;
    if (!fd.valid() || fstat(fd.get(), &st) || !S_ISREG(st.st_mode) || st.st_ino != listed.st_ino) {
        return false;
    }
    crypto::Sha256 sha;
    const char *name = walk.path + walk.start;
    if (!sha.update(bytes(st.st_mode & S_IXUSR ? "x" : "f", 1)).ok() ||
        !sha.update(bytes(name, strlen(name) + 1)).ok()) {
        return false;
    }
    for (;;) {
        unsigned char buffer[8192];
        const ssize_t count = read(fd.get(), buffer, sizeof(buffer));
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count < 0) {
            return false;
        }
        if (!count) {
            break;
        }
        if (!sha.update(bytes(buffer, static_cast<size_t>(count))).ok()) {
            return false;
        }
    }
    Digest digest;
    if (!sha.finish(core::Span<uint8_t>(digest.data(), digest.size())).ok()) {
        return false;
    }
    walk.files.push_back(digest);
    return true;
}

/* Every file under walk.path (`length` bytes, restored on return). */
bool hashFolder(Walk &walk, size_t length, unsigned depth) {
    DIR *list = depth <= NBT_ASSET_DEPTH_MAX ? opendir(walk.path) : NULL;
    if (!list) {
        return false;
    }
    bool ok = true;
    while (ok) {
        errno = 0;
        const struct dirent *entry = readdir(list);
        if (!entry) {
            ok = !errno;
            break;
        }
        const size_t name = strlen(entry->d_name);
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..")) {
            continue;
        }
        struct stat st;
        if (length + 1 + name >= sizeof(walk.path) || walk.files.size() >= NBT_ASSETS_MAX) {
            ok = false;
            break;
        }
        walk.path[length] = '/';
        memcpy(walk.path + length + 1, entry->d_name, name + 1);
        ok = !lstat(walk.path, &st) && st.st_dev == walk.device &&
             (S_ISDIR(st.st_mode)   ? hashFolder(walk, length + 1 + name, depth + 1)
              : S_ISREG(st.st_mode) ? hashFile(walk, st)
                                    : false);
        walk.path[length] = 0;
    }
    closedir(list);
    return ok;
}

} // namespace

int assetTreeDigest(nbt_fs *fs, const char *app, unsigned char out[32]) {
    Walk walk;
    if (nbt_fs_assets_exists(fs, NBT_FS_ASSETS, app, NULL) != 1 ||
        nbt_fs_path(fs, NBT_FS_ASSETS, app, NULL, walk.path, sizeof(walk.path))) {
        return -1;
    }
    const size_t length = strlen(walk.path);
    walk.start = length + 1;
    walk.device = fs->device;
    if (!hashFolder(walk, length, 1)) {
        return -1;
    }
    std::sort(walk.files.begin(), walk.files.end());
    crypto::Sha256 sha;
    for (const Digest &file : walk.files) {
        if (!sha.update(bytes(file.data(), file.size())).ok()) {
            return -1;
        }
    }
    return sha.finish(core::Span<uint8_t>(out, 32)).ok() ? 0 : -1;
}

} // namespace storage
} // namespace nbt
