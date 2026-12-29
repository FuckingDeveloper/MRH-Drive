// SPDX-License-Identifier: MPL-2.0
#include "nbt/worker/control_protocol.hpp"
#include "nbt/worker/session.hpp"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {

/* Answers OK; "BROKEN" fails before any answer, "LATE" after its own. */
class Commands : public nbt::worker::ControlHandler {
public:
    explicit Commands(nbt::worker::ControlProtocol &control) : control_(control), served(0) {
    }
    nbt::core::Status command(char *line, uint64_t) override {
        ++served;
        if (!strcmp(line, "BROKEN")) {
            return nbt::core::Status::error(ERANGE, "list too large");
        }
        const nbt::core::Status answered = control_.respond("OK\n");
        return strcmp(line, "LATE") ? answered : nbt::core::Status::error(EIO, "after its answer");
    }

private:
    nbt::worker::ControlProtocol &control_;

public:
    unsigned served;
};

/* A command whose handler fails is answered `ERR internal` and the next ones are served
 * (it ended the worker, and the manager with it); the GUI closing its end is the
 * worker's normal end, told from a failure. */
int test_a_failed_command_is_answered_and_the_worker_goes_on() {
    int ends[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, ends)) {
        return 1;
    }
    nbt::worker::ControlProtocol control(ends[1]);
    Commands commands(control);
    const char requests[] = "FIRST\nBROKEN\nLATE\nLAST\n";
    char replies[64] = {0};
    if (write(ends[0], requests, sizeof(requests) - 1) !=
            static_cast<ssize_t>(sizeof(requests) - 1) ||
        !control.read(commands, 1).ok() || commands.served != 4 || control.closed() ||
        control.broken()) {
        fprintf(stderr, "session-test: a failed command ended the channel\n");
        return 1;
    }
    const ssize_t count = read(ends[0], replies, sizeof(replies) - 1);
    if (count <= 0 || strcmp(replies, "OK\nERR internal\nOK\nOK\n")) {
        fprintf(stderr, "session-test: replies %s\n", replies);
        return 1;
    }
    close(ends[0]);
    const int result = !control.read(commands, 2).ok() && control.closed() && !control.broken();
    close(ends[1]);
    return result ? 0 : 1;
}

} // namespace

int main() {
    if (test_a_failed_command_is_answered_and_the_worker_goes_on()) {
        return 1;
    }
    nbt::worker::Session session;
    if (!session.start(100).ok() || !session.active(100) || session.uploaded()) {
        return 1;
    }
    session.setUploaded(true);
    if (session.active(100 + nbt::worker::Session::kTtlMs) || session.started() ||
        session.uploaded()) {
        return 1;
    }
    if (session.start(UINT64_MAX).ok() || session.started()) {
        return 1;
    }
    if (!session.start(200).ok()) {
        return 1;
    }
    nbt::worker::Session moved(static_cast<nbt::worker::Session &&>(session));
    if (session.started() || !moved.active(200)) {
        return 1;
    }
    moved.end();
    return moved.started() ? 1 : 0;
}
