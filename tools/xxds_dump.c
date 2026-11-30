/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT
 *
 * xxds_dump <file> [--xxds-dir DIR] [--type NAME] [--no-records] [--time]
 *
 * --records-of NAME builds the records of that structure only.
 * --create-only builds each record list without reading its records;
 * --quiet reads the records without printing them (timing runs).
 * --no-records lists the occurrences only, which is what opening a file in a
 * viewer costs; --time prints the scan time and the records time to stderr.
 *
 * Prints every DataStructs occurrence and record of a file as reported by
 * the .xxds scripts (src/datastructs/RULES.md, "Verifying a script").
 * --xxds-dir loads scripts from disk in preference to the embedded copies.
 * --type forces a file type (an XX_FILE_TYPE_ suffix, e.g. PE64) instead of
 * detection. Exit status: 0 structures printed, 1 none, 2 error.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wchar.h>

#include "xxdatastructs/xxdatastructs.h"
#include "xxfclib/io/xx_io.h"

static void put_wide(const wchar_t *text)
{
    if (!text) return;
    for (; *text; text++) {
        unsigned long c = (unsigned long)*text;
        if (sizeof(wchar_t) == 2 && c >= 0xD800 && c <= 0xDBFF && text[1] >= 0xDC00 && text[1] <= 0xDFFF) {
            c = 0x10000UL + ((c - 0xD800UL) << 10) + ((unsigned long)text[1] - 0xDC00UL);
            text++;
        }
        if (c == '\t' || c == '\n' || c == '\r') c = ' ';
        if (c < 0x80) {
            putchar((int)c);
        } else if (c < 0x800) {
            putchar((int)(0xC0 | (c >> 6)));
            putchar((int)(0x80 | (c & 0x3F)));
        } else if (c < 0x10000) {
            putchar((int)(0xE0 | (c >> 12)));
            putchar((int)(0x80 | ((c >> 6) & 0x3F)));
            putchar((int)(0x80 | (c & 0x3F)));
        } else {
            putchar((int)(0xF0 | (c >> 18)));
            putchar((int)(0x80 | ((c >> 12) & 0x3F)));
            putchar((int)(0x80 | ((c >> 6) & 0x3F)));
            putchar((int)(0x80 | (c & 0x3F)));
        }
    }
}

static xx_file_type_t type_from_name(const char *name)
{
    /* XX_FILE_TYPE_ suffixes of the executable readers, which detection often
     * reports under a more specific type (an SFX, a packer, .NET resources). */
    static const struct {
        const char *name;
        xx_file_type_t type;
    } k_suffixes[] = {
        {"MSDOS", XX_FILE_TYPE_MSDOS}, {"NE", XX_FILE_TYPE_NE},       {"LE", XX_FILE_TYPE_LE},
        {"LX", XX_FILE_TYPE_LX},       {"PE32", XX_FILE_TYPE_PE32},   {"PE64", XX_FILE_TYPE_PE64},
        {"DOTNET", XX_FILE_TYPE_DOTNET}, {"ELF32", XX_FILE_TYPE_ELF32}, {"ELF64", XX_FILE_TYPE_ELF64},
        {"MACHO32", XX_FILE_TYPE_MACHO32}, {"MACHO64", XX_FILE_TYPE_MACHO64}};
    size_t k;
    int t;
    for (k = 0; k < sizeof(k_suffixes) / sizeof(k_suffixes[0]); k++)
        if (strcmp(k_suffixes[k].name, name) == 0) return k_suffixes[k].type;
    /* Otherwise the display name xx_format_file_type_to_string() prints. */
    for (t = 0; t < 100000; t++) {
        const char *n = xx_format_file_type_to_string((xx_file_type_t)t);
        if (n && strcmp(n, name) == 0) return (xx_file_type_t)t;
    }
    return XX_FILE_TYPE_UNKNOWN;
}

int main(int argc, char **argv)
{
    const char *path = NULL, *dir = NULL, *forced = NULL, *only = NULL;
    xx_io_device *device;
    xx_file_type_t type;
    Abstractformat *format;
    xx_data_struct_state *state;
    const xx_data_struct *ds;
    unsigned long count = 0;
    int i, status, script_error = 0, no_records = 0, timing = 0, create_only = 0, quiet = 0;
    clock_t start, scan_time, records_time = 0;

    int bad_args = 0;
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--xxds-dir") == 0 || strcmp(argv[i], "--type") == 0) {
            if (i + 1 >= argc) {
                bad_args = 1;
                break;
            }
            if (argv[i][2] == 'x') dir = argv[++i];
            else forced = argv[++i];
        } else if (strcmp(argv[i], "--records-of") == 0 && i + 1 < argc) {
            only = argv[++i];
        } else if (strcmp(argv[i], "--no-records") == 0) {
            no_records = 1;
        } else if (strcmp(argv[i], "--create-only") == 0) {
            create_only = 1;
        } else if (strcmp(argv[i], "--quiet") == 0) {
            quiet = 1;
        } else if (strcmp(argv[i], "--time") == 0) {
            timing = 1;
        } else if (!path && strncmp(argv[i], "--", 2) != 0) {
            path = argv[i];
        } else {
            bad_args = 1;
            break;
        }
    }
    if (bad_args || !path) {
        fprintf(stderr, "usage: xxds_dump <file> [--xxds-dir DIR] [--type NAME] [--no-records] [--records-of NAME] [--create-only] [--quiet] [--time]\n");
        return 2;
    }
    if (!xx_datastructs_register()) {
        fprintf(stderr, "xxds_dump: xxfclib has no DataStructs stream\n");
        return 2;
    }
    if (dir) xx_xxds_set_script_directory(dir);

    device = xx_io_file_open(path, "rb");
    if (!device) {
        fprintf(stderr, "xxds_dump: cannot open %s\n", path);
        return 2;
    }
    type = forced ? type_from_name(forced) : xx_format_get_file_type_device(device);
    if (type == XX_FILE_TYPE_UNKNOWN) {
        fprintf(stderr, "xxds_dump: %s\n", forced ? "unknown --type" : "file type not recognized");
        xx_io_close(device);
        return 2;
    }
    format = xx_format_create_reader(type, device, 0);
    if (!format) {
        fprintf(stderr, "xxds_dump: no reader for %s\n", xx_format_file_type_to_string(type));
        xx_io_close(device);
        return 2;
    }
    printf("type %s\n", xx_format_file_type_to_string(type));
    start = clock();
    state = xx_format_create_data_structs_reading(format, NULL);
    scan_time = clock() - start;
    /* The host clears its last error at the start of each call: check after every step. */
    if (xx_xxds_last_error()[0]) {
        fprintf(stderr, "xxds_dump: script error: %s\n", xx_xxds_last_error());
        script_error = 1;
    }
    for (ds = state ? xx_format_get_current_data_struct(format, state) : NULL; ds;) {
        const char *name = xx_format_data_struct_id_to_string(format, ds->id);
        xx_data_struct_record_state *records;
        printf("%s offset=0x%llx size=0x%llx\n", name ? name : "?", (unsigned long long)ds->offset,
               (unsigned long long)ds->total_size);
        count++;
        start = clock();
        records = !no_records && ds->offset >= 0 && (!only || (name && strcmp(name, only) == 0)) ? xx_format_create_data_struct_records_reading(format, ds, NULL) : NULL;
        if (records && !create_only) {
            const xx_data_struct_record *r;
            for (r = xx_format_get_current_data_struct_record(format, records); r;) {
                if (quiet) {
                    if (!xx_format_data_struct_record_move_to_next(format, records, NULL)) break;
                    r = xx_format_get_current_data_struct_record(format, records);
                    continue;
                }
                printf("  +0x%llx [%lld] ", (unsigned long long)r->offset, (long long)r->size);
                put_wide(r->name);
                fputs(" : ", stdout);
                put_wide(r->type);
                fputs(" = ", stdout);
                put_wide(r->display_value);
                if (r->comment && r->comment[0]) {
                    fputs("  ; ", stdout);
                    put_wide(r->comment);
                }
                putchar('\n');
                if (!xx_format_data_struct_record_move_to_next(format, records, NULL)) break;
                r = xx_format_get_current_data_struct_record(format, records);
            }
        }
        if (records) xx_format_free_data_struct_records_reading(format, records);
        records_time += clock() - start;
        if (xx_xxds_last_error()[0]) {
            fprintf(stderr, "xxds_dump: script error in %s: %s\n", name ? name : "?", xx_xxds_last_error());
            script_error = 1;
        }
        if (!xx_format_data_struct_move_to_next(format, state, NULL)) break;
        ds = xx_format_get_current_data_struct(format, state);
    }
    if (state) xx_format_free_data_structs_reading(format, state);
    printf("structures %lu\n", count);
    if (timing) {
        fprintf(stderr, "xxds_dump: scan %.3f s, records %.3f s (%lu occurrences)\n", (double)scan_time / CLOCKS_PER_SEC,
                (double)records_time / CLOCKS_PER_SEC, count);
    }
    status = script_error ? 2 : count ? 0 : 1;
    xx_format_free_reader(format);
    xx_io_close(device);
    xx_datastructs_shutdown();
    return status;
}
