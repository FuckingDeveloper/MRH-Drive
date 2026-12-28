// SPDX-License-Identifier: MPL-2.0
#ifndef NBT_LAUNCHER_PLUGIN_STATUS_HPP
#define NBT_LAUNCHER_PLUGIN_STATUS_HPP

#include <stdint.h>
#include <stdio.h>

namespace nbt {
namespace launcher {

/* Whether iDrive has loaded the manager plugin, as the installer reports it
 * after an install. "NotCoded" is the head unit that installs the plugin but
 * never loads it, because it is not coded for apps (docs/install-flow.md):
 * HmiMain3D restarted since the plugin was installed, has been up long enough
 * to have loaded it, and does not have it mapped. */
enum class PluginStatus {
    NotInstalled,   /* no installed plugin library to look for */
    NoIdrive,       /* HmiMain3D is not running */
    Loaded,         /* the plugin is mapped into HmiMain3D */
    PendingRestart, /* installed, not loaded, but iDrive has not (yet) restarted since */
    NotCoded,       /* installed, iDrive restarted since and ran long enough, still not loaded */
    Paused,         /* loaded, idle for this start: iDrive crashed after the last two */
    Off,            /* loaded, idle until the manager is installed or updated: a third crash */
};

const char *pluginStatusToken(PluginStatus status);

/* The decision from the four facts, kept pure so it can be tested off the car:
 * `hmiRestartedSinceInstall` is HmiMain3D's start time after the plugin's
 * install time; `hmiUpLongEnough` leaves the plugin time to map after a start,
 * so a probe during iDrive's first seconds does not read as NotCoded. */
PluginStatus decidePluginStatus(bool pluginInstalled, bool hmiRunning, bool pluginLoaded,
                                bool hmiRestartedSinceInstall, bool hmiUpLongEnough);

/* A loaded plugin that its guard keeps from working (nbt/storage/start_guard.hpp), from the
 * record in `guardFolder`. */
PluginStatus guardedPluginStatus(PluginStatus status, const char *guardFolder);

/* On the car: finds HmiMain3D, checks libNbtManager.so in its maps, and
 * compares HmiMain3D's start time with the installed plugin library's. `hmiRoot`
 * is iDrive's plugin root (capturePaths). Off QNX: NoIdrive. */
PluginStatus carPluginStatus(const char *hmiRoot);

/* Prints "PLUGIN <token>" to `out` and returns 0. `root`: the manager's. */
int pluginStatusReport(const char *root, const char *hmiRoot, FILE *out);

} // namespace launcher
} // namespace nbt

#endif
