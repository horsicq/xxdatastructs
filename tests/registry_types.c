/* Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT */
/* Test the generated table and directory routing through the real host. */
#include "xxdatastructs/xxdatastructs.h"
#include "xxfclib/io/xx_io.h"
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static unsigned checks, failures;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
typedef struct type_entry { const char *name; xx_file_type_t type; } type_entry;
static const type_entry registry[] = {
#include "../src/datastructs/xx_xxds_types.inc"
};
static const type_entry added[] = {
#define TYPE(name) {#name, XX_FILE_TYPE_##name}
    TYPE(EBT), TYPE(ALPHASKIN_ASZ), TYPE(GTA_IMG_V1), TYPE(ONESTORE), TYPE(CISCO_SGZ),
    TYPE(SYGIC_PAK), TYPE(SIMH_TAP), TYPE(TINSTALL), TYPE(ANGELICA), TYPE(INSTALLSHIELD_JAVA),
    TYPE(INSTYLER_SFX), TYPE(SETUP_SPECIALIST), TYPE(MIOPLANET), TYPE(SAX_SETUP), TYPE(CHILKAT_SFX),
    TYPE(STARDUST_SFX), TYPE(FXC), TYPE(MIKROTIK_NPK), TYPE(READIMG), TYPE(NETZIP_ULEB),
    TYPE(RNSETUP), TYPE(NYF), TYPE(SKY_DNR)
#undef TYPE
};

static void check_type(const type_entry *entry)
{
    static const unsigned char marker[] = {0x5a};
    unsigned char readimg[0x600] = {0};
    const void *data = marker;
    size_t size = sizeof(marker);
    xx_io_device *device;
    /* READIMG validates its carrier header before constructing a FAT reader.
     * The script reads the marker at the inner reader's base (0x400). */
    if (entry->type == XX_FILE_TYPE_READIMG) {
        memset(readimg, 0xff, 0x1fe);
        readimg[0x1fe] = readimg[0x1ff] = 'R';
        readimg[0x400] = 0x5a;
        readimg[0x40c] = 2;  /* 512-byte sectors */
        readimg[0x40d] = readimg[0x40e] = readimg[0x410] = readimg[0x413] = 1;
        readimg[0x5fe] = 0x55;
        readimg[0x5ff] = 0xaa;
        data = readimg;
        size = sizeof(readimg);
    }
    device = xx_io_mem_open_ro(data, size);
    Abstractformat *format = device ? xx_format_create_reader(entry->type, device, 0) : NULL;
    xx_data_struct_state *state = NULL;
    const xx_data_struct *ds;
    bool found = false;
    for (size_t i = 0; i < sizeof(registry) / sizeof(registry[0]); ++i)
        if (!strcmp(registry[i].name, entry->name)) { CHECK(registry[i].type == entry->type); found = true; }
    CHECK(found);
    CHECK(device && format);
    if (!format) { fprintf(stderr, "%s: reader construction failed\n", entry->name); goto done; }
    CHECK(xx_format_has_data_structs(format));
    state = xx_format_create_data_structs_reading(format, NULL);
    CHECK(state != NULL);
    if (!state) { fprintf(stderr, "%s: %s\n", entry->name, xx_xxds_last_error()); goto done; }
    ds = xx_format_get_current_data_struct(format, state);
    CHECK(ds && ds->id == 1 && ds->offset == format->base_address && ds->entry_size == 1 && ds->total_size == 1);
    if (ds) {
        xx_data_struct copy = *ds;
        xx_data_struct_record_state *records = xx_format_create_data_struct_records_reading(format, &copy, NULL);
        const xx_data_struct_record *record = records ? xx_format_get_current_data_struct_record(format, records) : NULL;
        wchar_t expected[64];
        size_t i;
        for (i = 0; entry->name[i]; ++i) expected[i] = (unsigned char)entry->name[i];
        expected[i] = 0;
        CHECK(record != NULL);
        if (record) {
            CHECK(record->name && !wcscmp(record->name, L"marker"));
            CHECK(xx_var_get_u64(&record->value) == 0x5a);
            CHECK(record->comment && !wcscmp(record->comment, expected));
            CHECK(!xx_format_data_struct_record_move_to_next(format, records, NULL));
        }
        if (records) xx_format_free_data_struct_records_reading(format, records);
    }
    CHECK(!xx_format_data_struct_move_to_next(format, state, NULL));
    CHECK(!xx_xxds_last_error()[0]);
done:
    if (state) xx_format_free_data_structs_reading(format, state);
    if (format) xx_format_free_reader(format);
    if (device) xx_io_close(device);
}

int main(int argc, char **argv)
{
    if (argc != 2) { fprintf(stderr, "usage: %s script-directory\n", argv[0]); return 2; }
    CHECK(xx_datastructs_register());
    xx_xxds_set_script_directory(argv[1]);
    for (size_t i = 0; i < sizeof(added) / sizeof(added[0]); ++i) check_type(&added[i]);
    xx_xxds_set_script_directory(NULL);
    xx_datastructs_shutdown();
    printf("registry types: %u checks, %u failures\n", checks, failures);
    return failures ? 1 : 0;
}
