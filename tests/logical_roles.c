/* Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT */
#include "xxdatastructs/xxdatastructs.h"
#include "xxfclib/io/xx_io.h"
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static unsigned failures, checks;
#define CHECK(c) do { ++checks; if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)
#define F XX_DATA_STRUCT_RECORD_PROPERTY_FLAGS
#define I XX_DATA_STRUCT_RECORD_PROPERTY_ID
#define C XX_DATA_STRUCT_RECORD_PROPERTY_CHECKSUM
#define S XX_DATA_STRUCT_RECORD_PROPERTY_SIGNATURE
#define Z XX_DATA_STRUCT_RECORD_PROPERTY_SIZE
#define N XX_DATA_STRUCT_RECORD_PROPERTY_COUNT

static const unsigned char k_gzip[] = {
    0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03,
    0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

typedef struct expected_record {
    const wchar_t *type;
    int64_t size;
    uint32_t role;
    xx_var_type_t value_type;
    uint64_t unsigned_value;
    int64_t signed_value;
    const wchar_t *display, *comment;
} expected_record;

static const expected_record expected[] = {
    {L"uint8", 1, F, XX_VAR_TYPE_UINT8, 15, 0, L"0x0F", NULL},
    {L"uint8", 1, I, XX_VAR_TYPE_UINT8, 15, 0, L"0x0F", NULL},
    {L"uint8", 1, C, XX_VAR_TYPE_UINT8, 15, 0, L"0x0F", NULL},
    {L"uint8", 1, S, XX_VAR_TYPE_UINT8, 15, 0, L"0x0F", NULL},
    {L"uint8", 1, F | I | Z, XX_VAR_TYPE_UINT8, 15, 0, L"0x0F", NULL},
    {L"uint8", 1, 0, XX_VAR_TYPE_UINT8, 15, 0, L"15", NULL},
    {L"uint8", 1, Z, XX_VAR_TYPE_UINT8, 15, 0, L"15", NULL},
    {L"uint8", 1, N, XX_VAR_TYPE_UINT8, 15, 0, L"15", NULL},
    {L"uint16", 2, F, XX_VAR_TYPE_UINT16, 15, 0, L"0x000F", NULL},
    {L"uint32", 4, F, XX_VAR_TYPE_UINT32, UINT32_C(0x89abcdef), 0, L"0x89ABCDEF", NULL},
    {L"uint64", 8, F, XX_VAR_TYPE_UINT64, UINT64_C(0x123456789ab), 0, L"0x00000123456789AB", NULL},
    {L"uint64", 8, C, XX_VAR_TYPE_UINT64, UINT64_MAX, 0, L"0xFFFFFFFFFFFFFFFF", NULL},
    {L"int8", 1, F, XX_VAR_TYPE_INT8, 0, -1, L"0xFF", NULL},
    {L"int16", 2, I, XX_VAR_TYPE_INT16, 0, -129, L"0xFF7F", NULL},
    {L"int32", 4, S, XX_VAR_TYPE_INT32, 0, -1, L"0xFFFFFFFF", NULL},
    {L"int64", 8, C, XX_VAR_TYPE_INT64, 0, -1, L"0xFFFFFFFFFFFFFFFF", NULL},
    {L"int8", 1, 0, XX_VAR_TYPE_INT8, 0, -1, L"-1", NULL},
    {L"uint8", 1, F, XX_VAR_TYPE_BOOL, 1, 0, L"true", NULL},
    {L"uint8", 1, I, XX_VAR_TYPE_BOOL, 0, 0, L"false", NULL},
    {L"uint8", 1, F, XX_VAR_TYPE_UINT8, 0, 0, L"0x00", NULL},
    {L"uint8", 1, F, XX_VAR_TYPE_UINT8, 255, 0, L"0xFF", NULL},
    {L"uint8", 1, F, XX_VAR_TYPE_UINT8, 15, 0, L"decimal 15", L"number 15"},
    {L"uint16", 2, I, XX_VAR_TYPE_UINT16, 15, 0, L"custom 15", NULL},
    {L"uint32", 4, S, XX_VAR_TYPE_UINT32, 15, 0, L"0x0000000F", NULL},
    {L"uint8", 1, C, XX_VAR_TYPE_UINT8, 15, 0, L"0x0F", L"Fifteen"},
    {L"uint8", 1, F, XX_VAR_TYPE_UINT8, 31, 0, L"0x1F", NULL},
    {L"uint16", 2, I, XX_VAR_TYPE_UINT16, UINT16_C(0x8b1f), 0, L"0x8B1F", NULL},
    {L"uint64", 1, F, XX_VAR_TYPE_UINT64, 31000, 0, L"0x7918", NULL},
    {L"int24", 3, F, XX_VAR_TYPE_INT64, 0, -1, L"0xFFFFFF", NULL},
    {L"int40", 5, C, XX_VAR_TYPE_INT64, 0, -1, L"0xFFFFFFFFFF", NULL},
    {L"int48", 6, I, XX_VAR_TYPE_INT64, 0, -1, L"0xFFFFFFFFFFFF", NULL},
    {L"int56", 7, S, XX_VAR_TYPE_INT64, 0, -1, L"0xFFFFFFFFFFFFFF", NULL},
    {L"uint8", 1, F, XX_VAR_TYPE_UINT8, 15, 0, L"0x0F", NULL},
    {L"uint16", 2, I, XX_VAR_TYPE_UINT16, 15, 0, L"0x000F", NULL},
    {L"uint32", 4, C, XX_VAR_TYPE_UINT32, 15, 0, L"0x0000000F", NULL},
    {L"uint64", 8, S, XX_VAR_TYPE_UINT64, 15, 0, L"0x000000000000000F", NULL},
    {L"uint8", 1, F, XX_VAR_TYPE_UINT8, 31, 0, L"spec label", NULL},
    {L"int16", 2, I, XX_VAR_TYPE_INT16, 0, -129, L"0xFF7F", NULL}
};

static void check_text(const wchar_t *actual, const wchar_t *wanted, unsigned id)
{
    ++checks;
    if ((actual || wanted) && (!actual || !wanted || wcscmp(actual, wanted))) {
        fprintf(stderr, "row %u: text '%ls', expected '%ls'\n", id, actual ? actual : L"(null)", wanted ? wanted : L"(null)");
        ++failures;
    }
}

static void check_record(Abstractformat *format, const xx_data_struct *ds)
{
    static const wchar_t *raw[] = {L"0x1F", L"0x8B1F", L"0x088B1F", L"0x00088B1F", L"0x0000088B1F", L"0x000000088B1F", L"0x00000000088B1F", L"0x0000000000088B1F"};
    const expected_record *e;
    xx_data_struct_record_state *state;
    const xx_data_struct_record *record;
    bool alternate = ds->offset == 1;
    CHECK(ds->id >= 1 && ds->id <= sizeof(expected) / sizeof(expected[0]));
    if (!ds->id || ds->id > sizeof(expected) / sizeof(expected[0])) return;
    e = &expected[ds->id - 1];
    state = xx_format_create_data_struct_records_reading(format, ds, NULL);
    CHECK(state != NULL);
    if (!state) return;
    record = xx_format_get_current_data_struct_record(format, state);
    CHECK(record != NULL);
    if (record) {
        CHECK(record->offset == 0 && record->size == e->size && record->property == e->role);
        CHECK(xx_var_get_type(&record->value) == e->value_type);
        if (e->value_type >= XX_VAR_TYPE_INT8 && e->value_type <= XX_VAR_TYPE_INT64) CHECK(xx_var_get_i64(&record->value) == e->signed_value);
        else if (e->value_type == XX_VAR_TYPE_BOOL) CHECK(xx_var_get_bool(&record->value) == (e->unsigned_value != 0));
        else CHECK(xx_var_get_u64(&record->value) == (alternate ? 11 : e->unsigned_value));
        check_text(record->name, L"field", ds->id);
        check_text(record->type, e->type, ds->id);
        check_text(record->raw_value, alternate ? L"0x8B" : raw[e->size - 1], ds->id);
        check_text(record->display_value, alternate ? L"0x0B" : e->display, ds->id);
        check_text(record->comment, e->comment, ds->id);
        CHECK(!xx_format_data_struct_record_move_to_next(format, state, NULL));
    }
    xx_format_free_data_struct_records_reading(format, state);
}

int main(int argc, char **argv)
{
    xx_io_device *device = NULL;
    Abstractformat *format = NULL;
    xx_data_struct_state *state = NULL;
    xx_data_struct rows[sizeof(expected) / sizeof(expected[0]) + 4];
    const xx_data_struct *ds;
    size_t count = 0;
    if (argc != 2) { fprintf(stderr, "usage: logical_roles <scripts>\n"); return 2; }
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
        CHECK(ds->offset == 0 || (ds->id <= 4 && ds->offset == 1));
        if (count < sizeof(rows) / sizeof(rows[0])) rows[count] = *ds;
        ++count;
        if (!xx_format_data_struct_move_to_next(format, state, NULL)) break;
        ds = xx_format_get_current_data_struct(format, state);
    }
    CHECK(count == sizeof(rows) / sizeof(rows[0]));
    if (count == sizeof(rows) / sizeof(rows[0])) {
        for (size_t i = 0; i < count; ++i) check_record(format, &rows[i]);
        for (size_t i = count; i > 0; --i) check_record(format, &rows[i - 1]);
    }
    CHECK(xx_xxds_last_error()[0] == '\0');
done:
    if (state) xx_format_free_data_structs_reading(format, state);
    if (format) xx_format_free_reader(format);
    if (device) xx_io_close(device);
    xx_datastructs_shutdown();
    printf("logical_roles: %u checks, %u failures\n", checks, failures);
    return failures ? 1 : 0;
}
