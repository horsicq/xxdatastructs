/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT
 *
 * DataStructs scripts (.xxds). The structures of a file type are described
 * by a script in src/datastructs; this host runs it and serves the public
 * DataStructs stream API of xxfclib from its answers. src/datastructs/RULES.md
 * is the script contract. Moved here from xxfclib (src/datastructs).
 *
 * xxfclib reports DataStructs only through a registered provider: call
 * xx_datastructs_register() (xxdatastructs.h) once at startup.
 */
#ifndef XXDATASTRUCTS_XX_XXDS_H
#define XXDATASTRUCTS_XX_XXDS_H

#include "xxfclib/formats/xx_format.h"
#include "xxfclib/formats/xx_format_streams.h"
#include "xxfclib/formats/xx_xxds_bridge.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The script-backed provider for a format, or NULL when no script serves it. */
const StreamDataStructs *xx_xxds_get_stream_datastructs(Abstractformat *format);

/* Load <name>.xxds from this directory in preference to the embedded copy.
 * A development and test aid: call it before the first DataStructs request.
 * NULL or "" restores the embedded scripts. */
void xx_xxds_set_script_directory(const char *path);

/* Message of the most recent script failure on any thread ("" when none).
 * A successful struct/record creation clears it. Cached load failures restore
 * their own diagnostic. Directory resets and shutdown also clear it.
 * Diagnostic only; valid until the next DataStructs call. */
const char *xx_xxds_last_error(void);

/* Releases every cached script context. Safe to call at exit. */
void xx_xxds_shutdown(void);

#ifdef __cplusplus
}
#endif

#endif /* XXDATASTRUCTS_XX_XXDS_H */
