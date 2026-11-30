/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT
 *
 * The seam between the script host (xx_xxds.c) and the readers
 * (xxfclib src/formats/xx_xxds_readers.c, declared in xx_xxds_bridge.h). Readers contribute three things and no structure
 * logic: which script serves a reader the file type alone does not identify,
 * the decoded inner format of a wrapper type, and fact tables.
 */
#ifndef XX_XXDS_INTERNAL_H
#define XX_XXDS_INTERNAL_H

#include "xxdatastructs/xx_xxds.h"

/* The reader functions (xx_xxds_reader_*) and the fact table type are
 * declared by xxfclib in xxfclib/formats/xx_xxds_bridge.h. */

/* Decodes one field of an occurrence into a record: the common formatter
 * plus the extended field types (xx_xxds_fields.c). `format` is the format
 * the script ran on; the record is owned by the caller on success. */
bool xx_xxds_populate_field(xx_data_struct_record *record, Abstractformat *format, const xx_data_struct *parent, const xx_data_struct_field_desc *field, bool big_endian);

#endif /* XX_XXDS_INTERNAL_H */
