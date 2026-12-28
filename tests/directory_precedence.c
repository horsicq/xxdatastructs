/* Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT */
#include "xxdatastructs/xxdatastructs.h"
#include "xxfclib/io/xx_io.h"
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static unsigned checks, failures;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
typedef struct directory_case { const char *directory, *expected; } directory_case;
static const directory_case cases[] = {
    {NULL, "elf_header64"}, {"empty", "elf_header64"}, {"demo", "MY_HEADER"},
    {"elf", "MY_HEADER"}, {"mismatch", "elf_header64"}, {"competing", "MY_HEADER"},
    {"named-fallback", "READER_NAMED"}, {"nested", "SUBDIR_HEADER"}
};

static void put16(unsigned char *p, unsigned value)
{
    p[0] = (unsigned char)value; p[1] = (unsigned char)(value >> 8);
}

static void put32(unsigned char *p, unsigned value)
{
    put16(p, value); put16(p + 2, value >> 16);
}

static void check_scan(xx_io_device *device, xx_file_type_t type, const char *expected, int reader_only)
{
    Abstractformat *format = device ? xx_format_create_reader(type, device, 0) : NULL;
    xx_data_struct_state *state = NULL;
    const xx_data_struct *ds;
    unsigned count = 0;
    bool override = !strcmp(expected, "MY_HEADER") || !strcmp(expected, "READER_NAMED") || !strcmp(expected, "SUBDIR_HEADER");
    CHECK(device && format);
    if (!format) return;
    CHECK(xx_format_handle_base_info(format, NULL));
    CHECK(format->is_valid);
    /* No declared file type applies: the real reader still selects its script. */
    if (reader_only) format->file_type = XX_FILE_TYPE_UNKNOWN;
    CHECK(xx_format_has_data_structs(format));
    state = xx_format_create_data_structs_reading(format, NULL);
    CHECK(state != NULL);
    for (ds = state ? xx_format_get_current_data_struct(format, state) : NULL; ds;) {
        const char *name = xx_format_data_struct_id_to_string(format, ds->id);
        if (!count) {
            xx_data_struct copy = *ds;
            xx_data_struct_record_state *records = xx_format_create_data_struct_records_reading(format, &copy, NULL);
            const xx_data_struct_record *record = records ? xx_format_get_current_data_struct_record(format, records) : NULL;
            CHECK(name && !strcmp(name, expected));
            if (!name || strcmp(name, expected)) fprintf(stderr, "first structure: %s, expected %s\n", name ? name : "(null)", expected);
            CHECK(name && xx_format_data_struct_string_to_id(format, name) == ds->id);
            CHECK(ds->offset == 0 && record != NULL);
            if (override && record) {
                CHECK(ds->id == 1 && ds->entry_size == 1 && ds->total_size == 1);
                CHECK(record->name && !wcscmp(record->name, L"code"));
                CHECK(record->offset == 0 && record->size == 1 && xx_var_get_u64(&record->value) == 0x7f);
                CHECK(!xx_format_data_struct_record_move_to_next(format, records, NULL));
            }
            if (records) xx_format_free_data_struct_records_reading(format, records);
        }
        ++count;
        if (!xx_format_data_struct_move_to_next(format, state, NULL)) break;
        ds = xx_format_get_current_data_struct(format, state);
    }
    CHECK(override ? count == 1 : count >= 1);
    CHECK(!xx_xxds_last_error()[0]);
    if (state) xx_format_free_data_structs_reading(format, state);
    xx_format_free_reader(format);
}

static void select_directory(const char *root, const char *name)
{
    char path[2048];
    if (!name) xx_xxds_set_script_directory(NULL);
    else {
        int size = snprintf(path, sizeof(path), "%s/%s", root, name);
        CHECK(size >= 0 && (size_t)size < sizeof(path));
        xx_xxds_set_script_directory(path);
    }
}

static void check_elf(const char *root, const unsigned char *data, size_t size, const char *file)
{
    size_t i;
    unsigned pass;
    for (pass = 0; pass < 2; ++pass) {
        for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
            const directory_case *c = &cases[pass ? sizeof(cases) / sizeof(cases[0]) - i - 1 : i];
            xx_io_device *device = file ? xx_io_file_open(file, "rb") : xx_io_mem_open_ro(data, size);
            select_directory(root, c->directory);
            check_scan(device, XX_FILE_TYPE_ELF64, c->expected, 0);
            if (device) xx_io_close(device);
        }
    }
}

int main(int argc, char **argv)
{
    unsigned char elf[64] = {0x7f, 'E', 'L', 'F', 2, 1, 1};
    unsigned char macho[32] = {0xcf, 0xfa, 0xed, 0xfe};
    unsigned char pe[312] = {'M', 'Z'};
    xx_io_device *device;
    int i;
    if (argc < 2) { fprintf(stderr, "usage: directory_precedence <scripts> [ELF64 files ...]\n"); return 2; }
    put16(elf + 16, 1); put16(elf + 18, 62); put32(elf + 20, 1); put16(elf + 52, sizeof(elf));
    put32(macho + 4, 0x0100000c); put32(macho + 12, 1);
    put32(pe + 60, 64); memcpy(pe + 64, "PE\0\0", 4);
    put16(pe + 68, 0x14c); put16(pe + 84, 224); put16(pe + 86, 2);
    put16(pe + 88, 0x10b); put32(pe + 120, 4096); put32(pe + 124, 512);
    put32(pe + 144, 4096); put32(pe + 148, sizeof(pe)); put16(pe + 156, 3);
    CHECK(xx_datastructs_register());
    check_elf(argv[1], elf, sizeof(elf), NULL);
    for (i = 2; i < argc; ++i) check_elf(argv[1], NULL, 0, argv[i]);
    select_directory(argv[1], "mismatch");
    device = xx_io_mem_open_ro(elf, sizeof(elf));
    check_scan(device, XX_FILE_TYPE_ELF64, "elf_header64", 1);
    if (device) xx_io_close(device);
    device = xx_io_mem_open_ro(macho, sizeof(macho));
    check_scan(device, XX_FILE_TYPE_MACHO64, "mach_header_64", 0);
    if (device) xx_io_close(device);
    device = xx_io_mem_open_ro(pe, sizeof(pe));
    check_scan(device, XX_FILE_TYPE_PE32, "IMAGE_DOS_HEADER", 0);
    if (device) xx_io_close(device);
    xx_xxds_set_script_directory(NULL);
    xx_datastructs_shutdown();
    printf("directory_precedence: %u checks, %u failures\n", checks, failures);
    return failures ? 1 : 0;
}
