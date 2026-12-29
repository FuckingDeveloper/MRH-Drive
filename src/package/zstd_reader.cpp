// SPDX-License-Identifier: MPL-2.0
#include "nbt/package/zstd_reader.hpp"

#include "nbt/package.h"

#include <errno.h>
#include <string.h>
#include <unistd.h>
#include <zstd.h>

namespace nbt {
namespace package {
namespace {

core::Status failure(const char *message) {
    return core::Status::error(EINVAL, message);
}

} // namespace

core::Status writeDecoded(int fd, const unsigned char *data, size_t size, const char *writeErr) {
    size_t written = 0;
    while (written < size) {
        const ssize_t result = write(fd, data + written, size - written);
        if (result < 0 && errno == EINTR) {
            continue;
        }
        if (result <= 0) {
            return failure(writeErr);
        }
        written += static_cast<size_t>(result);
    }
    return core::Status();
}

DecodedSink::DecodedSink(const PackageStream::Decoded &out, uint64_t size)
    : out_(out), size_(size), done_(0), sha_() {
    if (out_.firstSize) {
        *out_.firstSize = 0;
    }
}

core::Status DecodedSink::take(const unsigned char *data, size_t count, const char *writeErr) {
    if (count > size_ - done_) {
        return failure("invalid compressed payload");
    }
    if (out_.firstSize && *out_.firstSize < out_.first.size()) {
        const size_t room = out_.first.size() - *out_.firstSize;
        const size_t copied = count < room ? count : room;
        memcpy(out_.first.data() + *out_.firstSize, data, copied);
        *out_.firstSize += copied;
    }
    if (!out_.memory.empty()) {
        if (out_.memory.size() != size_) {
            return failure(writeErr);
        }
        memcpy(out_.memory.data() + done_, data, count);
    }
    if (!sha_.update(core::Span<const uint8_t>(data, count)).ok()) {
        return failure("payload digest failed");
    }
    core::Status passed =
        out_.outputFd >= 0 ? writeDecoded(out_.outputFd, data, count, writeErr) : core::Status();
    if (passed.ok() && out_.consume) {
        passed = out_.consume(out_.consumer, data, count);
    }
    if (!passed.ok()) {
        return passed;
    }
    done_ += count;
    return core::Status();
}

core::Status DecodedSink::finish() {
    if (done_ != size_) {
        return failure("invalid compressed payload");
    }
    if (!out_.digest.empty() && !sha_.finish(out_.digest).ok()) {
        return failure("payload digest failed");
    }
    return core::Status();
}

ZstdReader::ZstdReader() : context_(NULL), ended_(false) {
}

ZstdReader::~ZstdReader() {
    ZSTD_freeDCtx(context_);
}

bool ZstdReader::start(const uint8_t *prefix, size_t prefixSize) {
    ended_ = false;
    if (!context_) {
        context_ = ZSTD_createDCtx();
        if (!context_ || ZSTD_isError(ZSTD_DCtx_setParameter(context_, ZSTD_d_windowLogMax,
                                                             NBT_ZSTD_WINDOW_LOG_MAX))) {
            return false;
        }
    }
    return !ZSTD_isError(ZSTD_DCtx_reset(context_, ZSTD_reset_session_only)) &&
           !ZSTD_isError(ZSTD_DCtx_refPrefix(context_, prefix, prefixSize));
}

core::Status ZstdReader::feed(const unsigned char *in, size_t count, DecodedSink &sink,
                              const char *writeErr) {
    unsigned char out[8192];
    ZSTD_inBuffer input = {in, count, 0};
    if (ended_) {
        return failure("invalid compressed payload"); // bytes after the frame
    }
    while (input.pos < input.size || !ended_) {
        ZSTD_outBuffer output = {out, sizeof(out), 0};
        const size_t left = ZSTD_decompressStream(context_, &output, &input);
        if (ZSTD_isError(left)) {
            return failure("invalid compressed payload");
        }
        const core::Status taken = sink.take(out, output.pos, writeErr);
        if (!taken.ok()) {
            return taken;
        }
        if (!left) { // the frame decoded and flushed
            ended_ = true;
            return input.pos < input.size ? failure("invalid compressed payload") : core::Status();
        }
        if (input.pos == input.size && output.pos < output.size) {
            return core::Status(); // all it can give: more input needed
        }
    }
    return core::Status();
}

} // namespace package
} // namespace nbt
