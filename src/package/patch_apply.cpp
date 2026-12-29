// SPDX-License-Identifier: MPL-2.0
/* The new file out of a verified patch (nbt/package/patch.hpp): segment by
 * segment, each one zstd frame compressed against a range of the installed
 * file, in bounded memory. */
#include "nbt/package/patch.hpp"

#include "nbt/core/secure.hpp"
#include "nbt/package/manifest_scanner.hpp"
#include "nbt/package/package_manifest.hpp"
#include "nbt/package/zstd_reader.hpp"
#include "nbt/util.h"

#include <errno.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

namespace nbt {
namespace package {
namespace {

const size_t kSegmentHeader = 12; // base offset, base length, frame length

core::Status failure(const char *message) {
    return core::Status::error(EINVAL, message);
}

/* A range of the installed file, held for the segments compressed against it. */
class BaseRange {
public:
    BaseRange() : bytes_(NULL), room_(0), offset_(0), size_(0) {
    }
    ~BaseRange() {
        free(bytes_);
    }
    BaseRange(const BaseRange &) = delete;
    BaseRange &operator=(const BaseRange &) = delete;
    core::Status load(int fd, uint32_t offset, uint32_t size) {
        if (size_ == size && offset_ == offset) {
            return core::Status();
        }
        if (size > room_) {
            free(bytes_);
            size_ = room_ = 0;
            bytes_ = static_cast<uint8_t *>(malloc(size));
            if (!bytes_) {
                return core::Status::error(ENOMEM, "no memory for the patch");
            }
            room_ = size;
        }
        size_ = 0; // until it is read whole
        if (size && (lseek(fd, static_cast<off_t>(offset), SEEK_SET) < 0 ||
                     !PackageStream::readExact(fd, core::Span<uint8_t>(bytes_, size)).ok())) {
            return core::Status::error(EIO, "the installed version cannot be read");
        }
        offset_ = offset;
        size_ = size;
        return core::Status();
    }
    const uint8_t *data() const {
        return size_ ? bytes_ : NULL;
    }
    size_t size() const {
        return size_;
    }

private:
    uint8_t *bytes_;
    uint32_t room_, offset_, size_;
};

bool sizeMatches(int baseFd, const Patch &patch) {
    struct stat st;
    return !patch.baseSize || (baseFd >= 0 && !fstat(baseFd, &st) && S_ISREG(st.st_mode) &&
                               static_cast<uint64_t>(st.st_size) == patch.baseSize);
}

} // namespace

bool isPatchBase(int baseFd, const Patch &patch) {
    core::SecureBytes<32> digest;
    return !patch.baseSize ||
           (sizeMatches(baseFd, patch) && !lseek(baseFd, 0, SEEK_SET) &&
            PackageStream::hashStream(baseFd, patch.baseSize, -1, core::Span<uint8_t>(), NULL, NULL,
                                      core::Span<uint8_t>(digest.data(), digest.size()),
                                      "read failed", "digest failed", NULL)
                .ok() &&
            nbt_constant_equal(digest.data(), patch.baseHash, digest.size()));
}

core::Status applyPatch(int fd, const Patch &patch, int baseFd, int outputFd,
                        void (*progress)(void *, uint64_t), void *context) {
    core::SecureBytes<32> digest;
    core::SecureBytes<52> first;
    size_t firstSize = 0;
    PackageStream::Decoded out;
    out.outputFd = outputFd;
    out.digest = core::Span<uint8_t>(digest.data(), digest.size());
    out.first = core::Span<uint8_t>(first.data(), first.size());
    out.firstSize = &firstSize;
    if (!sizeMatches(baseFd, patch)) {
        return failure("not a patch of the installed version");
    }
    if (patch.segments <= 0 || lseek(fd, patch.segments, SEEK_SET) != patch.segments) {
        return failure("truncated patch");
    }
    DecodedSink sink(out, patch.size);
    ZstdReader zstd;
    BaseRange base;
    uint64_t used = 0;
    while (sink.done() < patch.size) {
        unsigned char head[kSegmentHeader];
        if (patch.segmentsSize - used <= sizeof(head) ||
            !PackageStream::readExact(fd, core::Span<uint8_t>(head)).ok()) {
            return failure("truncated patch");
        }
        used += sizeof(head);
        const uint32_t offset = PackageStream::be32(head), length = PackageStream::be32(head + 4);
        const uint32_t frame = PackageStream::be32(head + 8);
        if (length > kPatchBaseMax || offset > patch.baseSize || length > patch.baseSize - offset ||
            !frame || frame > patch.segmentsSize - used) {
            return failure("invalid patch segment");
        }
        const core::Status loaded = base.load(baseFd, offset, length);
        if (!loaded.ok()) {
            return loaded;
        }
        if (!zstd.start(base.data(), base.size())) {
            return core::Status::error(ENOMEM, "no memory for the patch");
        }
        const uint64_t before = sink.done(), left = patch.size - before;
        for (uint32_t taken = 0; taken < frame;) {
            unsigned char buffer[8192];
            const size_t count = frame - taken < sizeof(buffer) ? frame - taken : sizeof(buffer);
            if (!PackageStream::readExact(fd, core::Span<uint8_t>(buffer, count)).ok()) {
                return failure("truncated patch");
            }
            const core::Status fed = zstd.feed(buffer, count, sink, "patched file write failed");
            if (!fed.ok()) {
                return fed;
            }
            taken += static_cast<uint32_t>(count);
        }
        used += frame;
        if (!zstd.ended() ||
            sink.done() - before != (left < kPatchSegment ? left : kPatchSegment)) {
            return failure("invalid patch segment");
        }
        if (progress) {
            progress(context, used);
        }
    }
    const core::Status finished = sink.finish();
    if (!finished.ok()) {
        return finished;
    }
    if (used != patch.segmentsSize ||
        !nbt_constant_equal(digest.data(), patch.hash, digest.size())) {
        return failure("the patch does not give the signed version");
    }
    if (!patch.manager &&
        !PackageStream::validElf(core::Span<const uint8_t>(first.data(), firstSize), false,
                                 nbt_bridge_cap_has(patch.target.bridge.uses, "runner"))) {
        return failure("invalid payload hash or ARM ELF");
    }
    return core::Status();
}

core::Status patchedPackage(int fd, const Patch &patch, int baseFd, int outputFd) {
    unsigned char head[kPackageHeaderSize + NBT_MANIFEST_MAX + NBT_SIGNATURE_SIZE];
    const size_t size = static_cast<size_t>(patch.headSize);
    const off_t at = patch.segments - static_cast<off_t>(patch.headSize);
    if (patch.manager || patch.headSize > sizeof(head) || at <= 0 ||
        lseek(fd, at, SEEK_SET) != at ||
        !PackageStream::readExact(fd, core::Span<uint8_t>(head, size)).ok()) {
        return failure("invalid patch");
    }
    const core::Status written = writeDecoded(outputFd, head, size, "patched file write failed");
    return written.ok() ? applyPatch(fd, patch, baseFd, outputFd) : written;
}

} // namespace package
} // namespace nbt
