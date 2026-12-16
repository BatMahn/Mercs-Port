/* Native startup helpers for choosing a game folder or importing a disc. */
#ifndef MERCS_PICKER_H
#define MERCS_PICKER_H

#include <stddef.h>
#include "portcfg.h"

/* Absolute path to this executable, suitable for relaunching a mission child.
 * Returns 0 on success, -1 if it cannot be determined without truncation. */
int mercs_executable_path(const char *argv0, char *out, size_t n);

/* Native setup. Select an existing game folder or import a disc image.
 * Returns 1 on selection, 0 on quit and -1 if setup could not open. */
int mercs_pick_game_folder(portcfg *cfg, const char *exe_dir);

/* Also reports to stderr for launches from a terminal. Returns SDL's result. */
int mercs_gui_error(const char *message);

#endif
