/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT
 *
 * Exercise a scan, successful field hooks and shutdown for profile.py.
 */
#include <stdio.h>
#include <string.h>

#include "xxdatastructs/xxdatastructs.h"
#include "xxfclib/io/xx_io.h"

/* A valid 1x1 RGB QOI: its red pixel followed by the eight-byte end marker. */
static const unsigned char k_qoi[] = {
    'q', 'o', 'i', 'f', 0, 0, 0, 1, 0, 0, 0, 1, 3, 0,
    0xfe, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};

int main(void)
{
    xx_io_device *device = xx_io_mem_open_ro(k_qoi, sizeof(k_qoi));
    Abstractformat *format = NULL;
    xx_data_struct_state *state = NULL;
    const xx_data_struct *ds;
    long structures = 0, header_records = 0;
    int ok = 0;

    if (!device || !xx_datastructs_register()) goto done;
    format = xx_format_create_reader(XX_FILE_TYPE_QOI, device, 0);
    if (!format) goto done;
    state = xx_format_create_data_structs_reading(format, NULL);
    if (!state) goto done;
    fputs("profile-test: scan complete\n", stderr);

    for (ds = xx_format_get_current_data_struct(format, state); ds;) {
        const char *name = xx_format_data_struct_id_to_string(format, ds->id);
        structures++;
        if (name && strcmp(name, "QOI_HEADER") == 0) {
            xx_data_struct copy = *ds;
            xx_data_struct_record_state *records = xx_format_create_data_struct_records_reading(format, &copy, NULL);
            const xx_data_struct_record *record;
            if (!records) goto done;
            for (record = xx_format_get_current_data_struct_record(format, records); record;) {
                header_records++;
                if (!xx_format_data_struct_record_move_to_next(format, records, NULL)) break;
                record = xx_format_get_current_data_struct_record(format, records);
            }
            xx_format_free_data_struct_records_reading(format, records);
        }
        if (!xx_format_data_struct_move_to_next(format, state, NULL)) break;
        ds = xx_format_get_current_data_struct(format, state);
    }
    fputs("profile-test: records complete\n", stderr);
    ok = structures == 3 && header_records == 5 && xx_xxds_last_error()[0] == '\0';
    if (ok) printf("structures=%ld header_records=%ld\n", structures, header_records);

done:
    if (state) xx_format_free_data_structs_reading(format, state);
    if (format) xx_format_free_reader(format);
    if (device) xx_io_close(device);
    fputs("profile-test: before shutdown\n", stderr);
    xx_datastructs_shutdown();
    fputs("profile-test: after shutdown\n", stderr);
    if (!ok) fprintf(stderr, "profile test failed: structures=%ld header_records=%ld: %s\n", structures, header_records, xx_xxds_last_error());
    return ok ? 0 : 1;
}
