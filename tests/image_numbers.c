/* Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT */
/* Shared image formatting through the real JS runtime and embedded TIFF script. */
#include "xxdatastructs/xxdatastructs.h"
#include "xxfclib/io/xx_io.h"
#include "xxfclib/js/xx_js.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static unsigned failures, checks;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static char *read_text(const char *path)
{
    FILE *f = fopen(path, "rb");
    char *text;
    long size;
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) || (size = ftell(f)) < 0 || fseek(f, 0, SEEK_SET)) { fclose(f); return NULL; }
    text = (char *)malloc((size_t)size + 1);
    if (!text) { fclose(f); return NULL; }
    if (fread(text, 1, (size_t)size, f) != (size_t)size) { free(text); fclose(f); return NULL; }
    text[size] = 0;
    fclose(f);
    return text;
}

static void check_numbers(const char *path)
{
    static const struct { double value; const char *expected; } cases[] = {
        {0, "0"}, {-0.0, "0"}, {1e-7, "1e-7"}, {-1e-7, "-1e-7"},
        {1.23456789e-7, "1.23457e-7"}, {-1.23456789e-7, "-1.23457e-7"},
        {0.000123456789, "0.000123457"}, {-0.000123456789, "-0.000123457"},
        {1.23456789, "1.23457"}, {1234.56789, "1234.57"}, {-1234.56789, "-1234.57"},
        {0.1, "0.1"}, {0.123456, "0.123456"}, {0.9999999, "1"}, {-0.9999999, "-1"},
        {999999999999999.0, "999999999999999"}, {1e-300, "1e-300"}, {-1e-300, "-1e-300"},
        {1e300, "1e+300"}, {NAN, "NaN"}, {INFINITY, "Infinity"}, {-INFINITY, "-Infinity"}
    };
    char *source = read_text(path);
    JSCtx *ctx = js_new();
    JSVal result = js_undefined(), global, function;
    size_t i;
    int ok;
    CHECK(source && ctx);
    if (!source || !ctx) { free(source); js_free(ctx); return; }
    ok = js_eval(ctx, source, path, &result);
    CHECK(ok);
    js_release(ctx, result);
    free(source);
    if (!ok) { fprintf(stderr, "%s\n", js_error(ctx)); js_free(ctx); return; }
    global = js_global(ctx);
    function = js_get(ctx, global, "imgNum");
    CHECK(js_is_callable(function));
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        JSVal value = js_num(cases[i].value);
        const char *text;
        result = js_call(ctx, function, js_undefined(), 1, &value);
        text = js_str_data(result);
        CHECK(text && !strcmp(text, cases[i].expected));
        if (!text || strcmp(text, cases[i].expected)) fprintf(stderr, "value %.17g: got %s, expected %s (%s)\n", cases[i].value, text ? text : "(null)", cases[i].expected, js_error(ctx));
        js_release(ctx, result);
    }
    js_release(ctx, function);
    js_release(ctx, global);
    js_free(ctx);
}

static void check_tiff(const char *path)
{
    xx_io_device *device = xx_io_file_open(path, "rb");
    Abstractformat *format = NULL;
    xx_data_struct_state *state = NULL;
    const xx_data_struct *ds;
    unsigned found = 0;
    CHECK(device != NULL);
    CHECK(xx_datastructs_register());
    if (!device) goto done;
    format = xx_format_create_reader(XX_FILE_TYPE_TIFF, device, 0);
    CHECK(format != NULL);
    if (!format) goto done;
    state = xx_format_create_data_structs_reading(format, NULL);
    CHECK(state != NULL);
    for (ds = state ? xx_format_get_current_data_struct(format, state) : NULL; ds;) {
        const char *name = xx_format_data_struct_id_to_string(format, ds->id);
        if (name && !strcmp(name, "TIFF_VALUE")) {
            xx_data_struct copy = *ds;
            xx_data_struct_record_state *records = xx_format_create_data_struct_records_reading(format, &copy, NULL);
            const xx_data_struct_record *record;
            CHECK(records != NULL);
            for (record = records ? xx_format_get_current_data_struct_record(format, records) : NULL; record;) {
                if (record->name && !wcscmp(record->name, L"ModelPixelScaleTag")) {
                    ++found;
                    CHECK(record->display_value && !wcscmp(record->display_value, L"1e-7, 1e-7, 0"));
                    printf("ModelPixelScaleTag: %ls\n", record->display_value ? record->display_value : L"(null)");
                }
                if (!xx_format_data_struct_record_move_to_next(format, records, NULL)) break;
                record = xx_format_get_current_data_struct_record(format, records);
            }
            if (records) xx_format_free_data_struct_records_reading(format, records);
        }
        if (!xx_format_data_struct_move_to_next(format, state, NULL)) break;
        ds = xx_format_get_current_data_struct(format, state);
    }
    CHECK(found == 1);
    CHECK(xx_xxds_last_error()[0] == '\0');
done:
    if (state) xx_format_free_data_structs_reading(format, state);
    if (format) xx_format_free_reader(format);
    if (device) xx_io_close(device);
    xx_datastructs_shutdown();
}

int main(int argc, char **argv)
{
    if (argc != 3) { fprintf(stderr, "usage: image_numbers <_image_common.xxds> <image_scale.tif>\n"); return 2; }
    check_numbers(argv[1]);
    check_tiff(argv[2]);
    printf("image_numbers: %u checks, %u failures\n", checks, failures);
    return failures ? 1 : 0;
}
