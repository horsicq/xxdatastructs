/* Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT */
/* SPEC and logical values through the actual reader bridge and JS runtime. */
#include "xxdatastructs/xxdatastructs.h"
#include "xxfclib/io/xx_io.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static unsigned checks, failures;
#define CHECK(c) do { ++checks; if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)
static const unsigned char gzip[] = {
    0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03,
    0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
typedef struct expected {
    const wchar_t *name;
    xx_var_type_t type;
    double value;
    const wchar_t *display, *comment;
    int64_t size;
} expected;
#define F32 XX_VAR_TYPE_FLOAT
#define F64 XX_VAR_TYPE_DOUBLE
static const expected spec[] = {
    {L"pos32", F32, 1.5, L"1.5", L"decoded fraction", 4},
    {L"neg32", F32, -2.25, L"-2.25", NULL, 4},
    {L"round32", F32, (double)(float)0.1, L"0.100000001", NULL, 4},
    {L"precise32", F32, 1.00000011920928955078125, L"1.00000012", NULL, 4},
    {L"tie32", F32, 1, L"1", NULL, 4},
    {L"integer32", F32, 2, L"2", NULL, 4},
    {L"pos64", F64, 1.5, L"1.5", NULL, 8},
    {L"neg64", F64, -2.25, L"-2.25", NULL, 8},
    {L"round64", F64, 0.1, L"0.10000000000000001", NULL, 8},
    {L"precise64", F64, 1.0000000000000002, L"1.0000000000000002", NULL, 8},
    {L"negative_precise64", F64, -1.0000000000000002, L"-1.0000000000000002", NULL, 8},
    {L"negative_zero64", F64, -0.0, L"-0", NULL, 8},
    {L"float_alias", F32, 1.5, L"1.5", NULL, 4},
    {L"double_alias", F64, -2.25, L"-2.25", NULL, 8},
    {L"flags32", F32, 3.5, L"3.5", NULL, 4},
    {L"unsigned", XX_VAR_TYPE_UINT32, 42, L"42", NULL, 4},
    {L"signed", XX_VAR_TYPE_INT32, -42, L"-42", NULL, 4},
    {L"unsigned_fraction", XX_VAR_TYPE_UINT16, 7, L"7", NULL, 2},
    {L"signed_fraction", XX_VAR_TYPE_INT16, -7, L"-7", NULL, 2},
    {L"true_value", XX_VAR_TYPE_BOOL, 1, L"true", NULL, 1},
    {L"false_value", XX_VAR_TYPE_BOOL, 0, L"false", NULL, 1},
    {L"string_display", F32, 0, L"supplied", NULL, 4},
    {L"raw64", F64, 0, L"0", NULL, 8},
    {L"raw32", F32, 0, L"0", NULL, 4},
    {L"integer64", F64, 2, L"2", NULL, 8}
};
static const expected hooks[] = {
    {L"hook32", F32, 1.5, L"1.5", L"number 1.5", 4},
    {L"hook64", F64, -2.25, L"custom -2.25", L"number -2.25", 8},
    {L"rounded_hook", F32, (double)(float)0.1, L"0.100000001", L"float32 rounded", 4}
};

static void text(const wchar_t *got, const wchar_t *want)
{
    CHECK((!got && !want) || (got && want && !wcscmp(got, want)));
    if (got && want && wcscmp(got, want)) fprintf(stderr, "got %ls, expected %ls\n", got, want);
}

static void records(Abstractformat *format, const xx_data_struct *ds, const expected *items, size_t count)
{
    xx_data_struct_record_state *state = xx_format_create_data_struct_records_reading(format, ds, NULL);
    const xx_data_struct_record *record;
    size_t index = 0;
    CHECK(state != NULL);
    if (!state) return;
    for (record = xx_format_get_current_data_struct_record(format, state); record;) {
        const expected *e;
        double value;
        CHECK(index < count);
        if (index >= count) break;
        e = &items[index];
        text(record->name, e->name);
        CHECK(xx_var_get_type(&record->value) == e->type);
        value = e->type == XX_VAR_TYPE_BOOL ? (double)xx_var_get_bool(&record->value) : xx_var_get_double(&record->value);
        CHECK(value == e->value);
        if (value != e->value) fprintf(stderr, "%ls: got %.17g expected %.17g\n", e->name, value, e->value);
        if ((e->type == F32 || e->type == F64) && e->value == 0) CHECK(signbit(value) == signbit(e->value));
        text(record->display_value, e->display);
        text(record->comment, e->comment);
        CHECK(record->offset == 12 && record->size == e->size);
        CHECK(record->property == (!wcscmp(e->name, L"flags32") ? XX_DATA_STRUCT_RECORD_PROPERTY_FLAGS : XX_DATA_STRUCT_RECORD_PROPERTY_NONE));
        CHECK(record->raw_value && wcslen(record->raw_value) == (size_t)e->size * 2 + 2);
        if (record->raw_value) {
            CHECK(record->raw_value[0] == L'0' && record->raw_value[1] == L'x');
            for (size_t k = 2; record->raw_value[k]; ++k) CHECK(record->raw_value[k] == L'0');
        }
        if (!index && items == spec) text(record->description, L"SPEC fraction");
        ++index;
        if (!xx_format_data_struct_record_move_to_next(format, state, NULL)) break;
        record = xx_format_get_current_data_struct_record(format, state);
    }
    CHECK(index == count);
    xx_format_free_data_struct_records_reading(format, state);
}

static void device(xx_io_device *input)
{
    Abstractformat *format = NULL;
    xx_data_struct_state *state = NULL;
    xx_data_struct rows[2];
    const xx_data_struct *ds;
    size_t count = 0;
    CHECK(input != NULL);
    if (!input) return;
    format = xx_format_create_reader(XX_FILE_TYPE_GZ, input, 0);
    CHECK(format != NULL);
    if (!format) goto done;
    state = xx_format_create_data_structs_reading(format, NULL);
    CHECK(state != NULL);
    for (ds = state ? xx_format_get_current_data_struct(format, state) : NULL; ds;) {
        if (count < 2) rows[count] = *ds;
        ++count;
        if (!xx_format_data_struct_move_to_next(format, state, NULL)) break;
        ds = xx_format_get_current_data_struct(format, state);
    }
    CHECK(count == 2);
    if (count == 2) {
        CHECK(rows[0].type == XX_DATA_STRUCT_TYPE_SPEC);
        for (unsigned pass = 0; pass < 3; ++pass) {
            records(format, &rows[0], spec, sizeof(spec) / sizeof(spec[0]));
            records(format, &rows[1], hooks, sizeof(hooks) / sizeof(hooks[0]));
        }
    }
    CHECK(xx_xxds_last_error()[0] == '\0');
    {
        unsigned char after[sizeof(gzip)];
        bool read = xx_io_read_at(input, 0, after, sizeof(after));
        CHECK(read);
        if (read) CHECK(!memcmp(after, gzip, sizeof(gzip)));
    }
done:
    if (state) xx_format_free_data_structs_reading(format, state);
    if (format) xx_format_free_reader(format);
    xx_io_close(input);
}

int main(int argc, char **argv)
{
    FILE *f;
    if (argc != 3) { fprintf(stderr, "usage: spec_floats <scripts> <temporary gzip>\n"); return 2; }
    xx_xxds_set_script_directory(argv[1]);
    CHECK(xx_datastructs_register());
    device(xx_io_mem_open_ro(gzip, sizeof(gzip)));
    f = fopen(argv[2], "wbx");
    CHECK(f != NULL);
    if (f) {
        CHECK(fwrite(gzip, 1, sizeof(gzip), f) == sizeof(gzip));
        CHECK(fclose(f) == 0);
        device(xx_io_file_open(argv[2], "rb"));
        CHECK(remove(argv[2]) == 0);
    }
    xx_datastructs_shutdown();
    printf("spec_floats: %u checks, %u failures\n", checks, failures);
    return failures ? 1 : 0;
}
