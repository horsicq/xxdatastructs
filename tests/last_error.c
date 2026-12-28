/* Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT */
#include "xxdatastructs/xxdatastructs.h"
#include "xxfclib/io/xx_io.h"
#include <stdio.h>
#include <string.h>

static unsigned checks, failures;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
static const unsigned char gzip_data[] = {0x1f,0x8b,8,0,0,0,0,0,0,3,3,0,0,0,0,0,0,0,0,0};
static const unsigned char png_data[] = {
    0x89,0x50,0x4e,0x47,13,10,26,10,0,0,0,13,0x49,0x48,0x44,0x52,0,0,0,2,0,0,0,1,8,0,0,0,0,0xd1,0x49,0x20,0x56,
    0,0,0,11,0x49,0x44,0x41,0x54,0x78,0x9c,0x63,0x60,0x60,0,0,0,3,0,1,0xb8,0xad,0x3a,0x63,
    0,0,0,0,0x49,0x45,0x4e,0x44,0xae,0x42,0x60,0x82
};
static const char bad_gz[] = "function fileTypes(){return ['GZ'];}\nfunction structs(){return [{id:1,name:'A'},{id:1,name:'B'}];}\nfunction scan(){Structs.add(1,0,1);}\n";
static const char bad_png[] = "function fileTypes(){return ['PNG'];}\nfunction structs(){throw new Error('png-load-marker');}\nfunction scan(){}\n";
static const char good_gz[] = "function fileTypes(){return ['GZ'];}\nfunction structs(){return [{id:1,name:'A',fields:[u8('value')]}];}\nfunction scan(){Structs.add(1,0,1);}\n";
static const char good_png[] = "function fileTypes(){return ['PNG'];}\nfunction structs(){return [{id:1,name:'P',fields:[u8('value')]}];}\nfunction scan(){Structs.add(1,0,1);}\n";
static const char runtime_gz[] = "function fileTypes(){return ['GZ'];}\n"
    "function structs(){return [{id:1,name:'A',fields:function(ds){if(File.u8(4)===3)throw new Error('record-three');return layout([u8('value')]);}}];}\n"
    "function scan(){var n=File.u8(4);if(n===1)throw new Error('runtime-one');if(n===2)throw new Error('runtime-two');Structs.add(1,0,1);}\n";

static bool write_script(const char *path, const char *text, bool first)
{
    FILE *file = fopen(path, first ? "wbx" : "wb");
    bool ok;
    CHECK(file != NULL);
    if (!file) return false;
    ok = fwrite(text, 1, strlen(text), file) == strlen(text);
    if (fclose(file)) ok = false;
    CHECK(ok);
    if (!ok && first) CHECK(!remove(path));
    return ok;
}

static void failure(Abstractformat *reader, bool records, const char *marker, const char *expected, char saved[512])
{
    if (records) {
        xx_data_struct ds = {0};
        xx_data_struct_record_state *state;
        ds.id = 1; ds.entry_size = ds.total_size = 1;
        state = xx_format_create_data_struct_records_reading(reader, &ds, NULL);
        CHECK(state == NULL);
        if (state) xx_format_free_data_struct_records_reading(reader, state);
    } else {
        xx_data_struct_state *state = xx_format_create_data_structs_reading(reader, NULL);
        CHECK(state == NULL);
        if (state) xx_format_free_data_structs_reading(reader, state);
    }
    CHECK(strstr(xx_xxds_last_error(), marker) != NULL);
    if (expected) CHECK(!strcmp(xx_xxds_last_error(), expected));
    if (saved) snprintf(saved, 512, "%s", xx_xxds_last_error());
}

static void success(Abstractformat *reader)
{
    xx_data_struct_state *state = xx_format_create_data_structs_reading(reader, NULL);
    const xx_data_struct *ds = state ? xx_format_get_current_data_struct(reader, state) : NULL;
    CHECK(state && ds && ds->id == 1);
    CHECK(!xx_xxds_last_error()[0]);
    if (ds) {
        xx_data_struct copy = *ds;
        xx_data_struct_record_state *records = xx_format_create_data_struct_records_reading(reader, &copy, NULL);
        CHECK(records && xx_format_get_current_data_struct_record(reader, records));
        if (!records) fprintf(stderr, "successful record read failed: %s\n", xx_xxds_last_error());
        CHECK(!xx_xxds_last_error()[0]);
        if (records) xx_format_free_data_struct_records_reading(reader, records);
    }
    if (state) xx_format_free_data_structs_reading(reader, state);
}

int main(int argc, char **argv)
{
    char gz[4096], png[4096], a[512], b[512];
    unsigned char data[4][sizeof(gzip_data)];
    xx_io_device *devices[5] = {0};
    Abstractformat *readers[5] = {0};
    bool own_gz = false, own_png = false;
    int n;
    if (argc != 2) return 2;
    n = snprintf(gz, sizeof(gz), "%s/gz.xxds", argv[1]);
    if (n < 0 || (size_t)n >= sizeof(gz)) return 2;
    n = snprintf(png, sizeof(png), "%s/png.xxds", argv[1]);
    if (n < 0 || (size_t)n >= sizeof(png)) return 2;
    own_gz = write_script(gz, bad_gz, true);
    if (!own_gz) goto done;
    own_png = write_script(png, bad_png, true);
    if (!own_png) goto done;
    CHECK(xx_datastructs_register());
    xx_xxds_set_script_directory(argv[1]);
    for (unsigned i = 0; i < 5; ++i) {
        if (i < 4) {
            memcpy(data[i], gzip_data, sizeof(gzip_data)); data[i][4] = (unsigned char)i;
            devices[i] = xx_io_mem_open_ro(data[i], sizeof(data[i]));
        } else devices[i] = xx_io_mem_open_ro(png_data, sizeof(png_data));
        readers[i] = devices[i] ? xx_format_create_reader(i < 4 ? XX_FILE_TYPE_GZ : XX_FILE_TYPE_PNG, devices[i], 0) : NULL;
        CHECK(devices[i] && readers[i]);
        if (!readers[i]) goto done;
    }
    failure(readers[0], false, "unique", NULL, a);
    failure(readers[0], false, "unique", a, NULL);
    failure(readers[1], true, "unique", a, NULL);
    failure(readers[4], false, "png-load-marker", NULL, b);
    failure(readers[0], false, "unique", a, NULL);
    failure(readers[4], true, "png-load-marker", b, NULL);
    CHECK(write_script(png, good_png, false));
    failure(readers[4], false, "png-load-marker", b, NULL); /* File edits do not invalidate cached failures. */
    xx_xxds_set_script_directory(argv[1]);
    CHECK(!xx_xxds_last_error()[0]);
    success(readers[4]);
    failure(readers[0], false, "unique", NULL, a);
    success(readers[4]);
    CHECK(xx_format_data_struct_string_to_id(readers[1], "A") == 0);
    CHECK(!strcmp(xx_xxds_last_error(), a));
    CHECK(write_script(gz, good_gz, false));
    failure(readers[0], false, "unique", a, NULL);
    xx_xxds_set_script_directory(argv[1]);
    CHECK(!xx_xxds_last_error()[0]);
    success(readers[0]); success(readers[1]);
    CHECK(write_script(gz, runtime_gz, false));
    xx_xxds_set_script_directory(argv[1]);
    failure(readers[1], false, "runtime-one", NULL, a);
    failure(readers[2], false, "runtime-two", NULL, b);
    failure(readers[1], false, "runtime-one", a, NULL);
    success(readers[0]);
    failure(readers[3], true, "record-three", NULL, a);
    failure(readers[3], true, "record-three", a, NULL);
    success(readers[0]);
    failure(readers[2], false, "runtime-two", b, NULL);
    xx_xxds_shutdown();
    CHECK(!xx_xxds_last_error()[0]);
    success(readers[0]);
done:
    for (unsigned i = 0; i < 5; ++i) {
        if (readers[i]) xx_format_free_reader(readers[i]);
        if (devices[i]) xx_io_close(devices[i]);
    }
    xx_xxds_set_script_directory(NULL);
    xx_datastructs_shutdown();
    if (own_png) CHECK(!remove(png));
    if (own_gz) CHECK(!remove(gz));
    printf("last_error: %u checks, %u failures\n", checks, failures);
    return failures ? 1 : 0;
}
