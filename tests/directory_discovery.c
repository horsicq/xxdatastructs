/* Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT */
/* Discovery is tested through records on the real GZ reader, without xxds_dump. */
#include "xxdatastructs/xxdatastructs.h"
#include "xxfclib/io/xx_io.h"
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static unsigned checks, failures;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
static const unsigned char gzip_data[] = {0x1f, 0x8b, 8, 0, 0, 0, 0, 0, 0, 3, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static const char body[] =
    "function structs() { return [{id:1,name:'MY_HEADER',fields:[u8('code')]}]; }\n"
    "function scan() { Structs.add('MY_HEADER',0,1); }\n";
static const struct discovery_case { const char *label, *source, *file; bool custom; } cases[] = {
    {"byte-zero declaration", "function fileTypes() { return [\"GZ\"]; }\n", "demo.xxds", true},
    {"two spaces", "function  fileTypes() { return [\"GZ\"]; }\n", "demo.xxds", true},
    {"tabs and newlines", "function\t\nfileTypes \t( \n)\t{\r\nreturn\t[\"GZ\"];\r\n}\r\n", "demo.xxds", true},
    {"comments between tokens", "function /* a */ fileTypes /* b */ (/* c */) { /* d */ return /* e */ [/* f */\"GZ\"/* g */]; }\n", "demo.xxds", true},
    {"single quotes and trailing comma", "function fileTypes() { return ['ZIP', 'GZ',]; }\n", "demo.xxds", true},
    {"optional semicolon", "function fileTypes() { return [\"GZ\"] }\n", "demo.xxds", true},
    {"UNKNOWN is a known enum", "function fileTypes() { return [\"UNKNOWN\",\"GZ\"]; }\n", "demo.xxds", true},
    {"sx discovery", "function\tfileTypes() { return [\"GZ\"]; }\n", "sx/demo.xxds", true},
    {"library is not a route", "function fileTypes() { return [\"GZ\"]; }\n", "_demo.xxds", false},
    {"same basename override", "function fileTypes() { return [\"GZ\"]; }\n", "gz.xxds", true},
    {"opaque regex tail", "function fileTypes() { return [\"GZ\"]; }\nvar re = /\"/;\n", "demo.xxds", true},
    {"stub at byte zero", "// XXDS-STUB\nfunction fileTypes() { return [\"GZ\"]; }\n", "demo.xxds", false},
    {"stub after newline", "\n// XXDS-STUB\nfunction fileTypes() { return [\"GZ\"]; }\n", "demo.xxds", false},
    {"indented stub", " \t //\t XXDS-STUB placeholder\r\nfunction fileTypes() { return [\"GZ\"]; }\n", "demo.xxds", false},
    {"stub without space", "//XXDS-STUB\nfunction fileTypes() { return [\"GZ\"]; }\n", "demo.xxds", false},
    {"stub after declaration", "function fileTypes() { return [\"GZ\"]; }\n// XXDS-STUB\n", "demo.xxds", false},
    {"block-comment stub text", "/* documentation\n// XXDS-STUB\n*/\nfunction fileTypes() { return [\"GZ\"]; }\n", "demo.xxds", true},
    {"string stub text", "var note='// XXDS-STUB';\nfunction fileTypes() { return [\"GZ\"]; }\n", "demo.xxds", true},
    {"inline comment is not directive", "var note=1; // XXDS-STUB\nfunction fileTypes() { return [\"GZ\"]; }\n", "demo.xxds", true},
    {"marker prefix is not directive", "\n// XXDS-STUBBY\nfunction fileTypes() { return [\"GZ\"]; }\n", "demo.xxds", true},
    {"line comment before registration", "// function fileTypes() { return [\"ZIP\"]; }\nfunction fileTypes() { return [\"GZ\"]; }\n", "demo.xxds", true},
    {"false line-comment registration", "// function fileTypes() { return [\"GZ\"]; }\nfunction fileTypes() { return [\"ZIP\"]; }\n", "demo.xxds", false},
    {"false block-comment registration", "/* function fileTypes() { return [\"GZ\"]; } */\nfunction fileTypes() { return [\"ZIP\"]; }\n", "demo.xxds", false},
    {"false string registration", "var note='function fileTypes() { return [\"GZ\"]; }';\nfunction fileTypes() { return [\"ZIP\"]; }\n", "demo.xxds", false},
    {"nested function", "function helper() { function fileTypes() { return [\"GZ\"]; } }\n", "demo.xxds", false},
    {"identifier prefix", "function fileTypesExtra() { return [\"GZ\"]; }\n", "demo.xxds", false},
    {"computed array", "function fileTypes() { return [\"GZ\"].concat([]); }\n", "demo.xxds", false},
    {"array elsewhere", "function fileTypes() { return names; }\nvar names=[\"GZ\"];\n", "demo.xxds", false},
    {"extra statement", "function fileTypes() { return [\"GZ\"]; var ignored=1; }\n", "demo.xxds", false},
    {"duplicate type", "function fileTypes() { return [\"GZ\",\"GZ\"]; }\n", "demo.xxds", false},
    {"unknown type", "function fileTypes() { return [\"TYPO\",\"GZ\"]; }\n", "demo.xxds", false},
    {"empty registration", "function fileTypes() { return []; }\n", "demo.xxds", false}
};

static void check_reader(bool custom)
{
    xx_io_device *device = xx_io_mem_open_ro(gzip_data, sizeof(gzip_data));
    Abstractformat *format = device ? xx_format_create_reader(XX_FILE_TYPE_GZ, device, 0) : NULL;
    xx_data_struct_state *state = format ? xx_format_create_data_structs_reading(format, NULL) : NULL;
    const xx_data_struct *ds = state ? xx_format_get_current_data_struct(format, state) : NULL;
    unsigned rows = 0;
    CHECK(device && format && state && ds);
    if (ds) {
        xx_data_struct copy = *ds;
        const char *name = xx_format_data_struct_id_to_string(format, ds->id);
        xx_data_struct_record_state *records = xx_format_create_data_struct_records_reading(format, &copy, NULL);
        const xx_data_struct_record *record = records ? xx_format_get_current_data_struct_record(format, records) : NULL;
        CHECK(name && !strcmp(name, custom ? "MY_HEADER" : "MEMBER_HEADER"));
        CHECK(ds->offset == 0 && ds->entry_size == (custom ? 1 : 10));
        CHECK(record != NULL);
        if (record) {
            CHECK(record->name && !wcscmp(record->name, custom ? L"code" : L"id1"));
            CHECK(xx_var_get_u64(&record->value) == 0x1f);
        }
        if (records) xx_format_free_data_struct_records_reading(format, records);
        do { ++rows; } while (xx_format_data_struct_move_to_next(format, state, NULL));
        CHECK(rows == (custom ? 1 : 3));
        CHECK(!xx_xxds_last_error()[0]);
    }
    if (state) xx_format_free_data_structs_reading(format, state);
    if (format) xx_format_free_reader(format);
    if (device) xx_io_close(device);
}

int main(int argc, char **argv)
{
    if (argc != 2) { fprintf(stderr, "usage: %s empty-work-directory\n", argv[0]); return 2; }
    CHECK(xx_datastructs_register());
    check_reader(false);
    xx_xxds_set_script_directory(argv[1]);
    check_reader(false);
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        char path[2048];
        unsigned before = failures;
        FILE *file;
        int length = snprintf(path, sizeof(path), "%s/%s", argv[1], cases[i].file);
        CHECK(length > 0 && length < (int)sizeof(path));
        if (length <= 0 || length >= (int)sizeof(path)) break;
        file = fopen(path, "wbx");
        CHECK(file != NULL);
        if (!file) break; /* Do not touch a pre-existing fixture. */
        CHECK(fputs(cases[i].source, file) >= 0);
        CHECK(fputs(body, file) >= 0);
        CHECK(fclose(file) == 0);
        xx_xxds_set_script_directory(argv[1]);
        check_reader(cases[i].custom);
        xx_xxds_set_script_directory(NULL);
        CHECK(remove(path) == 0);
        check_reader(false); /* cached directory routes and sources were released */
        if (failures != before) fprintf(stderr, "discovery case: %s\n", cases[i].label);
    }
    xx_xxds_set_script_directory(NULL);
    xx_datastructs_shutdown();
    printf("directory discovery: %zu cases, %u checks, %u failures\n", sizeof(cases) / sizeof(cases[0]), checks, failures);
    return failures ? 1 : 0;
}
