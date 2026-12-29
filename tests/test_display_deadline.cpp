// SPDX-License-Identifier: MPL-2.0
/* NBT: a call or the reverse camera takes the screen in the middle of an application's
 * frame, and the manager stops the application (SIGSTOP) until it comes back. The
 * runner's limit on display calls (the SDK's KdDeadline, at sdk.ref) must not count
 * that time: up to 0.57.4 it ended the application as it came back. */
#include "nbt/app/video_kd.hpp"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

void expired(void *, const char *, unsigned) {
}

/* The exit status of a process stopped for 1.2 s in a call that has 400 ms: 0 when it
 * went on, 7 when the limit ended it. `stuck`: its call does not return after that. */
int pausedInAFrame(bool stuck) {
    const pid_t child = fork();
    if (child == 0) {
        nbt::app::KdDeadline deadline;
        if (!deadline.start(expired, NULL, 7)) {
            _exit(90);
        }
        deadline.arm("presenting a frame", 400);
        usleep(50000);
        raise(SIGSTOP);
        usleep(stuck ? 5000000 : 100000);
        deadline.disarm();
        _exit(0);
    }
    int status = 0;
    if (waitpid(child, &status, WUNTRACED) != child || !WIFSTOPPED(status)) {
        return -1;
    }
    usleep(1200000);
    kill(child, SIGCONT);
    return waitpid(child, &status, 0) == child && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

void check(bool held, const char *what) {
    if (held) {
        return;
    }
    fprintf(stderr, "failed: %s\n", what);
    exit(1);
}

void test_a_pause_is_not_the_frames_time() {
    check(pausedInAFrame(false) == 0, "an application paused in a frame goes on");
}

void test_a_stuck_display_still_ends_it() {
    check(pausedInAFrame(true) == 7, "a call that does not return ends the application");
}

} // namespace

int main() {
    test_a_pause_is_not_the_frames_time();
    test_a_stuck_display_still_ends_it();
    printf("display deadline tests passed\n");
    return 0;
}
