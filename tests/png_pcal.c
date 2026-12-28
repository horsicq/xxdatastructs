/* Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT */
#include "xxdatastructs/xxdatastructs.h"
#include "xxfclib/io/xx_io.h"
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static unsigned checks, failures;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

/* The complete PNG from issue #19, including its unterminated final parameter. */
static const unsigned char original[] = {
    0x89,0x50,0x4e,0x47,0x0d,0x0a,0x1a,0x0a,0x00,0x00,0x00,0x0d,0x49,0x48,0x44,0x52,
    0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x01,0x08,0x00,0x00,0x00,0x00,0xd1,0x49,0x20,
    0x56,0x00,0x00,0x00,0x23,0x70,0x43,0x41,0x4c,0x43,0x61,0x6c,0x69,0x62,0x72,0x61,
    0x74,0x69,0x6f,0x6e,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xff,0x00,0x02,0x6d,
    0x65,0x74,0x72,0x65,0x00,0x31,0x2e,0x35,0x00,0x32,0x2e,0x35,0x47,0xef,0x07,0xf9,
    0x00,0x00,0x00,0x0b,0x49,0x44,0x41,0x54,0x78,0x9c,0x63,0x60,0x60,0x00,0x00,0x00,
    0x03,0x00,0x01,0xb8,0xad,0x3a,0x63,0x00,0x00,0x00,0x00,0x49,0x45,0x4e,0x44,0xae,
    0x42,0x60,0x82
};

typedef struct text_field {
    const wchar_t *name, *display;
    size_t offset, size;
} text_field;
typedef struct pcal_case {
    const char *label, *tail;
    size_t tail_size;
    unsigned count;
    text_field fields[6];
    unsigned field_count;
} pcal_case;
#define T(name, display, offset, size) {L##name, L##display, offset, size}
static const pcal_case cases[] = {
    {"reported", "metre\0001.5\0002.5", 13, 2,
     {T("unit", "\"metre\"", 22, 6), T("parameter_0", "\"1.5\"", 28, 4), T("parameter_1", "\"2.5\"", 32, 3)}, 3},
    {"empty-unit", "\0001\0002", 4, 2,
     {T("unit", "\"\"", 22, 1), T("parameter_0", "\"1\"", 23, 2), T("parameter_1", "\"2\"", 25, 1)}, 3},
    {"one-parameter", "m\000-1.25e+2", 10, 1,
     {T("unit", "\"m\"", 22, 2), T("parameter_0", "\"-1.25e+2\"", 24, 8)}, 2},
    {"three-parameters", "m\0001\0002\0003", 7, 3,
     {T("unit", "\"m\"", 22, 2), T("parameter_0", "\"1\"", 24, 2), T("parameter_1", "\"2\"", 26, 2), T("parameter_2", "\"3\"", 28, 1)}, 4},
    {"four-parameters", "m\0001\0002\0003\0004", 9, 4,
     {T("unit", "\"m\"", 22, 2), T("parameter_0", "\"1\"", 24, 2), T("parameter_1", "\"2\"", 26, 2), T("parameter_2", "\"3\"", 28, 2),
      T("parameter_3", "\"4\"", 30, 1)}, 5},
    {"zero-parameters", "metre", 5, 0, {T("unit", "\"metre\"", 22, 5)}, 1},
    {"empty-zero-parameters", "", 0, 0, {{0}}, 0},
    {"missing-unit-separator", "metre", 5, 2, {T("incomplete_strings", "6D 65 74 72 65", 22, 5)}, 1},
    {"missing-parameter-separator", "m\0001.5", 5, 2,
     {T("unit", "\"m\"", 22, 2), T("incomplete_strings", "31 2E 35", 24, 3)}, 2},
    {"missing-final-parameter", "m\0001\000", 4, 2,
     {T("unit", "\"m\"", 22, 2), T("parameter_0", "\"1\"", 24, 2)}, 2},
    {"missing-all-parameters", "m\000", 2, 2, {T("unit", "\"m\"", 22, 2)}, 1},
    {"missing-unit", "", 0, 2, {{0}}, 0},
    {"terminated-final", "m\0001\0002\000", 6, 2,
     {T("unit", "\"m\"", 22, 2), T("parameter_0", "\"1\"", 24, 2), T("parameter_1", "\"2\"", 26, 2)}, 3},
    {"trailing-bytes", "m\0001\0002\000X", 7, 2,
     {T("unit", "\"m\"", 22, 2), T("parameter_0", "\"1\"", 24, 2), T("parameter_1", "\"2\"", 26, 2), T("trailing_data", "58", 28, 1)}, 4}
};

static void put32(unsigned char *p, uint32_t n)
{
    p[0] = (unsigned char)(n >> 24); p[1] = (unsigned char)(n >> 16);
    p[2] = (unsigned char)(n >> 8); p[3] = (unsigned char)n;
}

static uint32_t crc32(const unsigned char *p, size_t n)
{
    uint32_t crc = UINT32_MAX;
    size_t i;
    unsigned bit;
    for (i = 0; i < n; ++i) {
        crc ^= p[i];
        for (bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (UINT32_C(0xedb88320) & (0U - (crc & 1U)));
    }
    return ~crc;
}

static size_t make_png(unsigned char *data, const char *tail, size_t tail_size, unsigned count, size_t header_size)
{
    size_t payload = header_size + tail_size;
    memcpy(data, original, 63);
    memcpy(data + 63, tail, tail_size);
    data[62] = (unsigned char)count;
    data[61] = count == 3 ? 1 : count == 4 ? 3 : 0;
    put32(data + 33, (uint32_t)payload);
    put32(data + 41 + payload, crc32(data + 37, payload + 4));
    memcpy(data + 45 + payload, original + 80, sizeof(original) - 80);
    return 45 + payload + sizeof(original) - 80;
}

static void check_records(Abstractformat *format, const xx_data_struct *ds, const pcal_case *c, int complete_header, int maximum)
{
    static const wchar_t *header[] = {L"calibration_name", L"original_zero", L"original_max", L"equation_type", L"parameter_count"};
    static const size_t offsets[] = {0, 12, 16, 20, 21}, sizes[] = {12, 4, 4, 1, 1};
    xx_data_struct_record_state *state = xx_format_create_data_struct_records_reading(format, ds, NULL);
    const xx_data_struct_record *record;
    unsigned index = 0, expected = complete_header ? 5 + (maximum ? 256 : c->field_count) : 0;
    CHECK(complete_header ? state != NULL : state == NULL);
    for (record = state ? xx_format_get_current_data_struct_record(format, state) : NULL; record;) {
        CHECK(record->offset >= 0 && record->size >= 0 && record->offset <= ds->total_size && record->size <= ds->total_size - record->offset);
        CHECK(index < expected);
        if (index < expected && index < 5) {
            CHECK(record->name && !wcscmp(record->name, header[index]));
            CHECK(record->offset == (int64_t)offsets[index] && record->size == (int64_t)sizes[index]);
            if (index == 1) CHECK(xx_var_get_i64(&record->value) == 0);
            if (index == 2) CHECK(xx_var_get_i64(&record->value) == 255);
            if (index == 4) CHECK(xx_var_get_u64(&record->value) == c->count);
        } else if (index < expected) {
            wchar_t name[32];
            text_field max_field = {L"unit", L"\"\"", 22, 1};
            const text_field *e = &max_field;
            if (!maximum) e = &c->fields[index - 5];
            else if (index > 5) {
                swprintf(name, sizeof(name) / sizeof(*name), L"parameter_%u", index - 6);
                max_field.name = name; max_field.display = L"\"1\"";
                max_field.offset = 23 + 2 * (index - 6); max_field.size = index == expected - 1 ? 1 : 2;
            }
            CHECK(record->name && !wcscmp(record->name, e->name));
            CHECK(record->offset == (int64_t)e->offset && record->size == (int64_t)e->size);
            CHECK(record->display_value && !wcscmp(record->display_value, e->display));
            if (!record->name || wcscmp(record->name, e->name) || !record->display_value || wcscmp(record->display_value, e->display))
                fprintf(stderr, "%s row %u: %ls = %ls, expected %ls = %ls\n", c->label, index,
                        record->name ? record->name : L"(null)", record->display_value ? record->display_value : L"(null)", e->name, e->display);
        }
        ++index;
        if (!xx_format_data_struct_record_move_to_next(format, state, NULL)) break;
        record = xx_format_get_current_data_struct_record(format, state);
    }
    CHECK(index == expected);
    if (state) xx_format_free_data_struct_records_reading(format, state);
}

static void check_png(const unsigned char *data, size_t size, const pcal_case *c, int complete_header, int truncated, int maximum)
{
    xx_io_device *device = xx_io_mem_open_ro(data, size);
    Abstractformat *format = device ? xx_format_create_reader(XX_FILE_TYPE_PNG, device, 0) : NULL;
    xx_data_struct_state *state = format ? xx_format_create_data_structs_reading(format, NULL) : NULL;
    const xx_data_struct *ds;
    unsigned found = 0, cut = 0;
    CHECK(device && format && state);
    for (ds = state ? xx_format_get_current_data_struct(format, state) : NULL; ds;) {
        const char *name = xx_format_data_struct_id_to_string(format, ds->id);
        CHECK(ds->offset >= 0 && ds->total_size >= 0 && (uint64_t)ds->offset <= size && (uint64_t)ds->total_size <= size - (uint64_t)ds->offset);
        if (name && !strcmp(name, "PNG_pCAL")) {
            ++found;
            CHECK(ds->offset == 41 && ds->total_size == (int64_t)(size - 80));
            check_records(format, ds, c, complete_header, maximum);
        }
        if (name && !strcmp(name, "PNG_TRUNCATED_CHUNK")) ++cut;
        if (!xx_format_data_struct_move_to_next(format, state, NULL)) break;
        ds = xx_format_get_current_data_struct(format, state);
    }
    CHECK(found == (truncated ? 0U : 1U));
    CHECK(cut == (truncated ? 1U : 0U));
    CHECK(!xx_xxds_last_error()[0]);
    if (state) xx_format_free_data_structs_reading(format, state);
    if (format) xx_format_free_reader(format);
    if (device) xx_io_close(device);
}

int main(int argc, char **argv)
{
    unsigned char data[1024];
    char maximum[510];
    unsigned pass;
    size_t i, size;
    pcal_case max_case = {.label = "255-parameters", .count = 255};
    if (argc != 2) { fprintf(stderr, "usage: png_pcal <isolated script directory>\n"); return 2; }
    maximum[0] = 0;
    for (i = 0; i < 255; ++i) { maximum[1 + 2 * i] = '1'; if (i < 254) maximum[2 + 2 * i] = 0; }
    for (pass = 0; pass < 2; ++pass) {
        xx_xxds_set_script_directory(pass ? argv[1] : "");
        CHECK(xx_datastructs_register());
        check_png(original, sizeof(original), &cases[0], 1, 0, 0);
        for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
            size = make_png(data, cases[i].tail, cases[i].tail_size, cases[i].count, 22);
            check_png(data, size, &cases[i], 1, 0, 0);
        }
        size = make_png(data, maximum, sizeof(maximum), 255, 22);
        check_png(data, size, &max_case, 1, 0, 1);
        for (i = 1; i < 22; ++i) {
            size = make_png(data, "", 0, 2, i);
            check_png(data, size, &cases[0], 0, 0, 0);
        }
        for (i = 42; i < 80; ++i) check_png(original, i, &cases[0], 0, 1, 0);
        xx_datastructs_shutdown();
    }
    printf("png_pcal: embedded and source-backed, %u checks, %u failures\n", checks, failures);
    return failures ? 1 : 0;
}
