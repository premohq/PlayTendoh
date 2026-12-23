// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: Porpoise as a core file (tools/build-core.sh), played in Playtendeux's own process instead of
// a program of its own. The same header on both sides (Playtendeux: port/retro/runtime/playtendeux_core.h);
// a change to it raises the version, and Playtendeux then starts the program instead of a core it doesn't know.
// A core built with the header from before the app's new name (Porpoise X's src/playtendoh_core.h) exports
// the same three functions as playtendoh_core_version, _run and _error, for the same host: the app takes those
// too (port/ps5/core_play.cpp).
#pragma once
#include <stddef.h>
#include <stdint.h>

#define PLAYTENDEUX_CORE_VERSION 1

#ifdef __cplusplus
extern "C" {
#endif

/* What the app does for the core while it runs. */
struct PlaytendeuxHost
{
    uint32_t version; /* PLAYTENDEUX_CORE_VERSION */
    /* A line for the app's boot log. */
    void (*log)(const char *line);
    /* The TV's output as the driver has it open, or -1: the driver is the app's, and opens it once, for the
     * process's life. The core puts it back at 59.94 Hz before it returns, and never closes it. */
    int (*video_out)(void);
    /* The game's first picture is on screen. */
    void (*first_picture)(void);
    /* A core this core loaded (Dolphin) is at [base, base + size), for crash reports; size 0: it is about
     * to be unloaded, said in the thread that ran it, which its thread_local objects are ended in. */
    void (*module)(const char *name, uintptr_t base, size_t size);
};

/* Exported by the core file.
 *
 * The core's own folder (its Dolphin, its assets) is the environment's PORPOISE_APP_FOLDER, set before the
 * file is loaded: Playtendeux's process may have no /app0 (src/porpoise_app_folder.hpp).
 *
 * playtendeux_core_version: PLAYTENDEUX_CORE_VERSION as it was built.
 * playtendeux_core_run: from the first loading screen to the game's end, on the calling thread, with the
 * arguments the program takes (--rom, --ecam-return and the rest). When it returns, everything it opened is
 * closed and its threads are ending, so the file can be unloaded. 0: the game ended; 1: nothing could be
 * shown; 2: the game didn't start, and playtendeux_core_error says why. */
int playtendeux_core_version(void);
int playtendeux_core_run(const struct PlaytendeuxHost *host, int argc, char **argv);
const char *playtendeux_core_error(void);

#ifdef __cplusplus
}
#endif
