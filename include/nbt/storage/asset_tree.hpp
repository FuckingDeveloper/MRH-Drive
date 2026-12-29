// SPDX-License-Identifier: MPL-2.0
#ifndef NBT_STORAGE_ASSET_TREE_HPP
#define NBT_STORAGE_ASSET_TREE_HPP

#include "nbt/fs.h"

namespace nbt {
namespace storage {

/* The digest of an application's installed asset files (PROTOCOL.md "Patch
 * updates"): the SHA-256 of every file's own digest, sorted, each that of
 * "x" (executable) or "f", its path, a zero byte and its bytes. Folders do
 * not count. A link, anything else that is no file, or more than a package
 * may hold fails. 0 or -1. */
int assetTreeDigest(nbt_fs *fs, const char *app, unsigned char out[32]);

} // namespace storage
} // namespace nbt

#endif
