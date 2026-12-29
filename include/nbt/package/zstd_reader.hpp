// SPDX-License-Identifier: MPL-2.0
#ifndef NBT_PACKAGE_ZSTD_READER_HPP
#define NBT_PACKAGE_ZSTD_READER_HPP

#include "nbt/crypto/sha256.hpp"
#include "nbt/package/manifest_scanner.hpp"

#include <stddef.h>
#include <stdint.h>

struct ZSTD_DCtx_s;

namespace nbt {
namespace package {

/* All of `size` bytes written to fd, or `writeErr`. */
core::Status writeDecoded(int fd, const unsigned char *data, size_t size, const char *writeErr);

/* The decoded bytes of a payload (PackageStream::decodeStream, a patch's
 * segments), in order: counted, kept, hashed, written. */
class DecodedSink {
public:
    DecodedSink(const PackageStream::Decoded &out, uint64_t size);
    core::Status take(const unsigned char *data, size_t count, const char *writeErr);
    /* Every byte came; their digest. */
    core::Status finish();
    uint64_t done() const {
        return done_;
    }

private:
    const PackageStream::Decoded &out_;
    const uint64_t size_;
    uint64_t done_;
    crypto::Sha256 sha_;
};

/* One zstd frame at a time, which must end exactly with its stored bytes; its
 * window is bounded (NBT_ZSTD_WINDOW_LOG_MAX), so is the memory it takes. */
class ZstdReader {
public:
    ZstdReader();
    ~ZstdReader();
    ZstdReader(const ZstdReader &) = delete;
    ZstdReader &operator=(const ZstdReader &) = delete;
    /* The next frame. `prefix`: the bytes it was compressed against (zstd
     * --patch-from), which must outlive the frame's last feed(). */
    bool start(const uint8_t *prefix = NULL, size_t prefixSize = 0);
    bool ended() const {
        return ended_;
    }
    core::Status feed(const unsigned char *in, size_t count, DecodedSink &sink,
                      const char *writeErr);

private:
    ZSTD_DCtx_s *context_;
    bool ended_;
};

} // namespace package
} // namespace nbt

#endif
