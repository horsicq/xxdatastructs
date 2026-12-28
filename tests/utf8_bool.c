/* Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT */
/* Actual script fields and special rows, on file and memory devices. */
#include "xxdatastructs/xxdatastructs.h"
#include "xxfclib/io/xx_io.h"
#include <stdio.h>
#include <wchar.h>

static unsigned failures, checks;
#define CHECK(c) do { ++checks; if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

/* Valid empty GZIP member with a byte-oriented FNAME containing C3 A9, 8B, A. */
static const unsigned char k_gzip[] = {
    0x1f, 0x8b, 0x08, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03,
    0xc3, 0xa9, 0x8b, 0x41, 0x00, 0x03, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

static void check_record(Abstractformat *format, const xx_data_struct *ds, unsigned index)
{
    unsigned kind = (index % 9) / 3, utf8 = index % 3 == 2;
    bool rejected = kind == 1 && utf8;
    const wchar_t *expected = kind == 0 ? (utf8 ? L"\x00e9" : L"\x00c3\x00a9") : kind == 1 ? L"\x008b" : L"A";
    xx_data_struct_record_state *state = xx_format_create_data_struct_records_reading(format, ds, NULL);
    const xx_data_struct_record *record;
    CHECK((state == NULL) == rejected);
    if (rejected || !state) goto done;
    record = xx_format_get_current_data_struct_record(format, state);
    CHECK(record != NULL);
    if (!record) goto done;
    CHECK(record->name && !wcscmp(record->name, L"text"));
    CHECK(xx_var_get_u64(&record->value) == k_gzip[0]);
    CHECK(record->display_value && !wcscmp(record->display_value, expected));
    if (!record->display_value || wcscmp(record->display_value, expected))
        fprintf(stderr, "case %u: expected %ls\n", index + 1, expected);
    CHECK(!xx_format_data_struct_record_move_to_next(format, state, NULL));
done:
    if (state) xx_format_free_data_struct_records_reading(format, state);
}

static void check_device(xx_io_device *device)
{
    Abstractformat *format = NULL;
    xx_data_struct_state *state = NULL;
    xx_data_struct rows[27];
    const xx_data_struct *ds;
    unsigned count = 0, i;
    CHECK(device != NULL);
    if (!device) return;
    format = xx_format_create_reader(XX_FILE_TYPE_GZ, device, 0);
    CHECK(format != NULL);
    if (!format) goto done;
    state = xx_format_create_data_structs_reading(format, NULL);
    CHECK(state != NULL);
    if (!state) goto done;
    for (ds = xx_format_get_current_data_struct(format, state); ds;) {
        CHECK(ds->offset == 0 && ds->total_size == sizeof(k_gzip));
        if (count < 27) rows[count] = *ds;
        ++count;
        if (!xx_format_data_struct_move_to_next(format, state, NULL)) break;
        ds = xx_format_get_current_data_struct(format, state);
    }
    CHECK(count == 27);
    if (count == 27) {
        for (i = 0; i < count; ++i) check_record(format, &rows[i], i);
        /* Revisit cached layouts and successes after a rejected UTF-8 field. */
        for (i = count; i > 0; --i) check_record(format, &rows[i - 1], i - 1);
    }
done:
    if (state) xx_format_free_data_structs_reading(format, state);
    if (format) xx_format_free_reader(format);
    xx_io_close(device);
}

int main(int argc, char **argv)
{
    FILE *fixture;
    if (argc != 3) { fprintf(stderr, "usage: utf8_bool <scripts> <fixture path>\n"); return 2; }
    fixture = fopen(argv[2], "wb");
    CHECK(fixture != NULL);
    if (!fixture) return 1;
    CHECK(fwrite(k_gzip, 1, sizeof(k_gzip), fixture) == sizeof(k_gzip));
    CHECK(!fclose(fixture));
    xx_xxds_set_script_directory(argv[1]);
    CHECK(xx_datastructs_register());
    check_device(xx_io_mem_open_ro(k_gzip, sizeof(k_gzip)));
    check_device(xx_io_file_open(argv[2], "rb"));
    xx_datastructs_shutdown();
    CHECK(!remove(argv[2]));
    printf("utf8_bool: %u checks, %u failures\n", checks, failures);
    return failures ? 1 : 0;
}
