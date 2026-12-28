// SPDX-License-Identifier: MPL-2.0
#ifndef NBT_WORKER_CONTROL_PROTOCOL_HPP
#define NBT_WORKER_CONTROL_PROTOCOL_HPP

#include "nbt/core/status.hpp"
#include "nbt/core/unique_fd.hpp"

#include <stddef.h>
#include <stdint.h>

namespace nbt {
namespace worker {

class ControlHandler {
public:
    virtual ~ControlHandler() {
    }
    virtual core::Status command(char *line, uint64_t nowMs) = 0;
    /* A command's reply is still to come (SESSION while Wi-Fi Direct is being
     * prepared on its thread): later commands wait, so replies keep their order. */
    virtual bool replyPending() const {
        return false;
    }
};

class ControlProtocol {
public:
    explicit ControlProtocol(int fd);
    ControlProtocol(const ControlProtocol &) = delete;
    ControlProtocol &operator=(const ControlProtocol &) = delete;

    core::Status respond(const char *message);
    core::Status read(ControlHandler &handler, uint64_t nowMs);
    /* Dispatches the complete commands received, until a reply is pending. A command whose
     * handler fails is answered `ERR internal` and the next one is served: only the channel
     * itself ends the worker (a reply that cannot be written, input that is no command). */
    core::Status process(ControlHandler &handler, uint64_t nowMs);
    /* What `failed` did not answer gets `ERR internal`; ok unless the channel is broken. */
    core::Status answerFailure(const core::Status &failed, const char *command,
                               unsigned repliesBefore, bool replyPending);
    /* The GUI closed its end: the worker's normal end (it never sends QUIT). */
    bool closed() const {
        return closed_;
    }
    /* A reply could not be written: nothing more can be said on this channel. */
    bool broken() const {
        return broken_;
    }
    unsigned replies() const {
        return replies_;
    }
    bool negotiated() const {
        return negotiated_;
    }
    void setNegotiated(bool negotiated) {
        negotiated_ = negotiated;
    }
    bool quitting() const {
        return quitting_;
    }
    void quit() {
        quitting_ = true;
    }

private:
    int fd_;
    bool quitting_;
    bool negotiated_;
    bool closed_;
    bool broken_;
    unsigned replies_;
    char input_[1024];
    size_t inputSize_;
};

} // namespace worker
} // namespace nbt

#endif
