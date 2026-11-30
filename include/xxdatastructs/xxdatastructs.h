/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT
 *
 * xxdatastructs: the DataStructs of every file type xxfclib reads, described
 * by .xxds scripts and run in xxfclib's JS engine.
 *
 * Usage: call xx_datastructs_register() once at program start. From then on
 * xxfclib's DataStructs API (xx_format_get_stream_datastructs(),
 * xx_format_create_data_structs_reading(), xx_format_has_data_structs(), ...)
 * is served by the scripts. Call xx_datastructs_shutdown() at exit.
 */
#ifndef XXDATASTRUCTS_XXDATASTRUCTS_H
#define XXDATASTRUCTS_XXDATASTRUCTS_H

#include "xxdatastructs/xx_xxds.h"

#ifdef __cplusplus
extern "C" {
#endif

#define XXDATASTRUCTS_VERSION "1.0.0"

/* Installs the script host as xxfclib's DataStructs provider. Idempotent.
 * False only when xxfclib was built without the DataStructs stream. */
bool xx_datastructs_register(void);

/* Removes the provider (if it is this library's) and releases the cached
 * script contexts. */
void xx_datastructs_shutdown(void);

#ifdef __cplusplus
}
#endif

#endif /* XXDATASTRUCTS_XXDATASTRUCTS_H */
