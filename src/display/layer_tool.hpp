// SPDX-License-Identifier: MPL-2.0
#ifndef NBT_DISPLAY_LAYER_TOOL_HPP
#define NBT_DISPLAY_LAYER_TOOL_HPP

/* What layer_manager.cpp, panel_composer.cpp and the WAL side (wal_layer.cpp) share.
 * Private to src/display. */

#include "nbt/platform/build.hpp"

#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

namespace nbt {
namespace display {
namespace layer_tool {

const char kLayer[] = "0x80000000";

// A LayerManager command, its output dropped.
int run(const char *a, const char *b, const char *c, const char *d = NULL, const char *e = NULL,
        const char *f = NULL, const char *g = NULL, const char *h = NULL, const char *i = NULL);
// One of the manager's own surfaces.
bool ours(long id);
void setSurfaceRegions(const char *id, int panelWidth, int panelHeight);
// runTool(): the tool answered (it closed its output) and had not ended a second later. Its
// answer is its output; its status is not known, and is no success to those who ask for it.
const int kNoStatus = 256;
// control() with another tool: `path` run with `args`, its output kept as control()'s;
// `spawned`, when given, receives its pid. No wait in it is without a limit, and the wait
// hook is called in each: at most 3 s for the answer and 1 s more for the tool's end.
int runTool(const char *path, const char *const args[], char *output, size_t size,
            pid_t *spawned = NULL);
// A tool's output handed to `sink` as it comes, until the tool closes it (true) or the
// monotonic `deadlineMs` passes (false); the wait hook called meanwhile.
typedef void (*ToolSink)(void *context, const char *chunk, size_t size);
bool readTool(int fd, uint64_t deadlineMs, ToolSink sink, void *context);
void callWaitHook();

// The tools runTool() stopped waiting for (tool_left.cpp): at most 8, collected by the calls
// that follow, so none stays a zombie, and ended once 10 s old.
// Room for one more, waited for until `deadlineMs` (false: none; no tool is started).
bool awaitRoom(uint64_t nowMs, uint64_t deadlineMs);
// The end of `pid` with its wait status, awaited until `deadlineMs` (false: still running).
bool awaitExit(pid_t pid, uint64_t deadlineMs, int *status);
void leave(pid_t pid, uint64_t startedMs, bool killed);

} // namespace layer_tool
} // namespace display
} // namespace nbt

#endif
