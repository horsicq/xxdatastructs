/* Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT */
/* The production host is compiled once into this test, with translation-unit
 * local allocation faults. No runtime test hooks or normal host archive. */
#include "file_find_common.h"
#include "xxfclib/memory/xx_memory.h"

static bool track_prefix, fail_prefix;
static size_t prefix_size, prefix_attempts, prefix_live;
static void *prefix_pointer;

static void *find_test_alloc(size_t size)
{
    void *result;
    if (track_prefix && size == prefix_size) {
        ++prefix_attempts;
        if (fail_prefix) return NULL;
    }
    result = xx_mem_alloc(size);
    if (track_prefix && size == prefix_size && result) {
        CHECK(prefix_pointer == NULL);
        prefix_pointer = result;
        ++prefix_live;
    }
    return result;
}

static void find_test_free(void *pointer)
{
    if (pointer && pointer == prefix_pointer) {
        prefix_pointer = NULL;
        CHECK(prefix_live == 1);
        --prefix_live;
    }
    xx_mem_free(pointer);
}

#define xx_mem_alloc find_test_alloc
#define xx_mem_free find_test_free
#include "../src/datastructs/xx_xxds.c"
#undef xx_mem_alloc
#undef xx_mem_free

static void check_case(const char *directory, const find_data *data, unsigned mode)
{
    const char *expression = mode == 2 ? "File.find(8192,File.size()-8192,File.bytes(0,32))" :
                             mode == 3 ? "File.find(0,256,File.bytes(0,257))" :
                             mode == 5 ? "File.find(0,File.size(),File.bytes(0,257))" :
                             "File.find(8192,File.size()-8192,File.bytes(0,257))";
    find_session session;
    bool written = find_script(directory, expression);
    CHECK(written);
    if (!written) return;
    if (find_begin(&session, xx_io_mem_open_ro(data->bytes, data->size), directory)) {
        xx_data_struct_record_state *records;
        const xx_data_struct_record *record;
        CHECK(session.row.address == (mode == 5 ? 0 : -1));
        prefix_size = 257 * sizeof(size_t);
        prefix_attempts = prefix_live = 0;
        prefix_pointer = NULL;
        fail_prefix = mode == 0 || mode == 2 || mode == 3;
        track_prefix = true;
        session.io.measure = true;
        if (mode == 1) session.io.fail_at = 16384;
        if (mode < 2) {
            records = xx_format_create_data_struct_records_reading(session.format, &session.row, NULL);
            record = records ? xx_format_get_current_data_struct_record(session.format, records) : NULL;
            CHECK(record == NULL);
            CHECK(strstr(xx_xxds_last_error(), mode == 0 ? "out of memory" : "read outside") != NULL);
            if (records) xx_format_free_data_struct_records_reading(session.format, records);
            CHECK(prefix_attempts == 1);
            CHECK(mode != 1 || session.io.faults > 0);
        } else {
            find_record(&session, mode == 5 ? 0 : -1);
            CHECK(prefix_attempts == (mode < 4 ? 0 : 1)); /* short / too-short searches need no heap prefix */
        }
        CHECK(prefix_live == 0 && prefix_pointer == NULL);
        track_prefix = false;
        fail_prefix = false;
    }
    find_end(&session);
    find_remove_script(directory);
}

int main(int argc, char **argv)
{
    unsigned char payload[32768];
    find_data data;
    if (argc != 2) { fprintf(stderr, "usage: %s empty-work-directory\n", argv[0]); return 2; }
    memset(payload, 'A', sizeof(payload));
    data = find_gzip(payload, sizeof(payload));
    if (!data.bytes) return 1;
    CHECK(xx_datastructs_register());
    for (unsigned mode = 0; mode < 6; ++mode) check_case(argv[1], &data, mode);
    xx_xxds_set_script_directory(NULL);
    xx_datastructs_shutdown();
    free(data.bytes);
    printf("File.find resources: %u checks, %u failures\n", find_checks, find_failures);
    return find_failures ? 1 : 0;
}
