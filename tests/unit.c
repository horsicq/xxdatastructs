/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT
 *
 * xxdatastructs_unit <work dir>
 *
 * Writes a minimal GZIP member and checks the provider contract: no
 * DataStructs before xx_datastructs_register(), the gz.xxds structures
 * after it, and none again after xx_datastructs_shutdown(). Also checks that a
 * reader whose base info fails is not parsed again for every record list.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "xxdatastructs/xxdatastructs.h"
#include "xxfclib/fs/xx_fs.h"
#include "xxfclib/io/xx_io.h"

static int failures;

#define CHECK(cond)                                                                \
    do {                                                                           \
        if (!(cond)) {                                                             \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                            \
        }                                                                          \
    } while (0)

/* Empty payload: header, a final stored-empty deflate block, CRC32 0, ISIZE 0. */
static const unsigned char k_gzip[] = {
    0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03,
    0x03, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

/* A PNG: signature, IHDR (1x1 greyscale), IEND. */
static const unsigned char k_png[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a,
    0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,
    0x08, 0x00, 0x00, 0x00, 0x00, 0x3a, 0x7e, 0x9b, 0x55,
    0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82};

static int base_info_calls;

/* Stands in for a reader that rejects a damaged file. */
static bool failing_base_info(Abstractformat *self, xx_pd_struct *pd)
{
    (void)self;
    (void)pd;
    base_info_calls++;
    return false;
}

static int write_file(const char *path, const unsigned char *data, size_t size)
{
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    if (fwrite(data, 1, size, f) != size) {
        fclose(f);
        return 0;
    }
    fclose(f);
    return 1;
}

/* Lists the structures of a PNG whose base info always fails and reads the records of each. Returns the
 * number of record lists read; *calls gets the number of base-info attempts (one is expected: the listing). */
static long records_with_failing_reader(const char *path, int *calls)
{
    xx_io_device *device = xx_io_file_open(path, "rb");
    Abstractformat *format;
    xx_data_struct_state *state;
    const xx_data_struct *ds;
    long lists = 0;
    *calls = -1;
    if (!device) return -1;
    format = xx_format_create_reader(XX_FILE_TYPE_PNG, device, 0);
    if (!format) {
        xx_io_close(device);
        return -1;
    }
    format->handle_base_info = failing_base_info;
    format->base_info_handled = false;
    base_info_calls = 0;
    state = xx_format_create_data_structs_reading(format, NULL);
    for (ds = state ? xx_format_get_current_data_struct(format, state) : NULL; ds;) {
        xx_data_struct copy = *ds;
        xx_data_struct_record_state *records = xx_format_create_data_struct_records_reading(format, &copy, NULL);
        if (records) {
            lists++;
            xx_format_free_data_struct_records_reading(format, records);
        }
        if (!xx_format_data_struct_move_to_next(format, state, NULL)) break;
        ds = xx_format_get_current_data_struct(format, state);
    }
    if (state) xx_format_free_data_structs_reading(format, state);
    *calls = base_info_calls;
    xx_format_free_reader(format);
    xx_io_close(device);
    return lists;
}

/* Counts the structures and checks that one named `expect` is present. */
static long count_structs(const char *path, const char *expect, int *found)
{
    xx_io_device *device = xx_io_file_open(path, "rb");
    Abstractformat *format;
    xx_data_struct_state *state;
    const xx_data_struct *ds;
    long count = 0;
    *found = 0;
    if (!device) return -1;
    format = xx_format_create_reader(XX_FILE_TYPE_GZ, device, 0);
    if (!format) {
        xx_io_close(device);
        return -1;
    }
    state = xx_format_create_data_structs_reading(format, NULL);
    for (ds = state ? xx_format_get_current_data_struct(format, state) : NULL; ds;) {
        const char *name = xx_format_data_struct_id_to_string(format, ds->id);
        if (name && strcmp(name, expect) == 0) *found = 1;
        count++;
        if (!xx_format_data_struct_move_to_next(format, state, NULL)) break;
        ds = xx_format_get_current_data_struct(format, state);
    }
    if (state) xx_format_free_data_structs_reading(format, state);
    xx_format_free_reader(format);
    xx_io_close(device);
    return count;
}

int main(int argc, char **argv)
{
    char path[1024];
    FILE *f;
    int found;
    long n;

    if (argc < 2) {
        fprintf(stderr, "usage: xxdatastructs_unit <work dir>\n");
        return 2;
    }
    if (!xx_fs_is_dir(argv[1])) (void)xx_fs_make_dir(argv[1]);
    snprintf(path, sizeof(path), "%s/empty.gz", argv[1]);
    f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "cannot create %s\n", path);
        return 2;
    }
    if (fwrite(k_gzip, 1, sizeof(k_gzip), f) != sizeof(k_gzip)) {
        fclose(f);
        fprintf(stderr, "cannot write %s\n", path);
        return 2;
    }
    fclose(f);

    /* Without the provider xxfclib reports nothing. */
    CHECK(xx_format_get_datastructs_provider() == NULL);
    n = count_structs(path, "MEMBER_HEADER", &found);
    CHECK(n == 0);

    CHECK(xx_datastructs_register());
    CHECK(xx_datastructs_register()); /* idempotent */
    CHECK(xx_format_get_datastructs_provider() == xx_xxds_get_stream_datastructs);
    n = count_structs(path, "MEMBER_HEADER", &found);
    CHECK(n >= 1);
    CHECK(found);
    CHECK(xx_xxds_last_error()[0] == '\0');

    /* A reader that rejects the file is tried once, not once per record list. */
    {
        char png[1024];
        int calls;
        snprintf(png, sizeof(png), "%s/tiny.png", argv[1]);
        CHECK(write_file(png, k_png, sizeof(k_png)));
        n = records_with_failing_reader(png, &calls);
        CHECK(n >= 4);
        CHECK(calls == 1);
        if (calls != 1) fprintf(stderr, "base info tried %d times for %ld record lists\n", calls, n);
    }

    xx_datastructs_shutdown();
    CHECK(xx_format_get_datastructs_provider() == NULL);
    n = count_structs(path, "MEMBER_HEADER", &found);
    CHECK(n == 0);

    /* Registering again after shutdown works. */
    CHECK(xx_datastructs_register());
    n = count_structs(path, "MEMBER_HEADER", &found);
    CHECK(n >= 1 && found);
    xx_datastructs_shutdown();

    if (failures) {
        fprintf(stderr, "xxdatastructs_unit: %d failure(s)\n", failures);
        return 1;
    }
    printf("xxdatastructs_unit: ok\n");
    return 0;
}
