/* Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT */
/* A logical field's comment/display hooks receive JavaScript booleans. */
#include "xxdatastructs/xxdatastructs.h"
#include "xxfclib/io/xx_io.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

/* Valid empty GZIP member: bytes 0 and 1 are odd; bytes 2 and 3 are even. */
static const unsigned char k_gzip[] = {
    0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03,
    0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

static void check_text(const wchar_t *actual, const wchar_t *expected)
{
    if (!actual || wcscmp(actual, expected)) {
        fprintf(stderr, "text '%ls', expected '%ls'\n", actual ? actual : L"(null)", expected);
        failures++;
    }
}

static void check_records(Abstractformat *format, const xx_data_struct *ds, bool value)
{
    xx_data_struct_record_state *state = xx_format_create_data_struct_records_reading(format, ds, NULL);
    const xx_data_struct_record *record;
    unsigned count = 0;
    CHECK(state != NULL);
    if (!state) return;
    for (record = xx_format_get_current_data_struct_record(format, state); record;) {
        CHECK(xx_var_get_type(&record->value) == XX_VAR_TYPE_BOOL);
        CHECK(xx_var_get_bool(&record->value) == value);
        if (count == 0) {
            check_text(record->name, L"flag");
            check_text(record->display_value, value ? L"true" : L"false");
            check_text(record->comment, value ? L"boolean true" : L"boolean false");
        } else if (count == 1) {
            check_text(record->name, L"display_flag");
            check_text(record->display_value, value ? L"boolean true" : L"boolean false");
            check_text(record->comment, value ? L"yes" : L"no");
        }
        count++;
        if (!xx_format_data_struct_record_move_to_next(format, state, NULL)) break;
        record = xx_format_get_current_data_struct_record(format, state);
    }
    CHECK(count == 2);
    xx_format_free_data_struct_records_reading(format, state);
}

int main(int argc, char **argv)
{
    xx_io_device *device = NULL;
    Abstractformat *format = NULL;
    xx_data_struct_state *state = NULL;
    xx_data_struct rows[2];
    const xx_data_struct *ds;
    unsigned count = 0;
    if (argc != 2) { fprintf(stderr, "usage: logical_bool <script directory>\n"); return 2; }
    xx_xxds_set_script_directory(argv[1]);
    CHECK(xx_datastructs_register());
    device = xx_io_mem_open_ro(k_gzip, sizeof(k_gzip));
    CHECK(device != NULL);
    if (!device) goto done;
    format = xx_format_create_reader(XX_FILE_TYPE_GZ, device, 0);
    CHECK(format != NULL);
    if (!format) goto done;
    state = xx_format_create_data_structs_reading(format, NULL);
    CHECK(state != NULL);
    if (!state) goto done;
    for (ds = xx_format_get_current_data_struct(format, state); ds;) {
        if (count < 2) rows[count] = *ds;
        CHECK(ds->offset == (int64_t)count * 2 && ds->total_size == 2);
        CHECK(!strcmp(xx_format_data_struct_id_to_string(format, ds->id), "ROW"));
        count++;
        if (!xx_format_data_struct_move_to_next(format, state, NULL)) break;
        ds = xx_format_get_current_data_struct(format, state);
    }
    CHECK(count == 2);
    if (count == 2) {
        /* Reuse the cached layout and visit both values in both orders. */
        check_records(format, &rows[0], true);
        check_records(format, &rows[1], false);
        check_records(format, &rows[1], false);
        check_records(format, &rows[0], true);
    }
    CHECK(xx_xxds_last_error()[0] == '\0');
done:
    if (state) xx_format_free_data_structs_reading(format, state);
    if (format) xx_format_free_reader(format);
    if (device) xx_io_close(device);
    xx_datastructs_shutdown();
    if (failures) { fprintf(stderr, "logical_bool: %d failures\n", failures); return 1; }
    puts("logical_bool: ok");
    return 0;
}
