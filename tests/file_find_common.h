/* Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT */
#ifndef XXDS_TEST_FILE_FIND_COMMON_H
#define XXDS_TEST_FILE_FIND_COMMON_H
#include "xxdatastructs/xxdatastructs.h"
#include "xxfclib/io/xx_io.h"
#include "xxfclib/algo/crc/xx_crc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wchar.h>

static unsigned find_checks, find_failures;
#define CHECK(c) do { ++find_checks; if (!(c)) { ++find_failures; fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
typedef struct find_data { unsigned char *bytes; size_t size; } find_data;

static inline void find_put32(unsigned char *p, uint32_t v)
{
    for (unsigned i = 0; i < 4; ++i) p[i] = (unsigned char)(v >> (8 * i));
}

/* RFC 1951 stored blocks inside a complete RFC 1952 member, including CRC32. */
static inline find_data find_gzip(const unsigned char *payload, size_t size)
{
    static const unsigned char header[10] = {0x1f, 0x8b, 8, 0, 0, 0, 0, 0, 0, 3};
    size_t blocks = size ? (size + 65534) / 65535 : 1, at = 10, done = 0;
    find_data data = {NULL, size + blocks * 5 + 18};
    data.bytes = (unsigned char *)malloc(data.size);
    CHECK(data.bytes != NULL);
    if (!data.bytes) return data;
    memcpy(data.bytes, header, sizeof(header));
    do {
        size_t part = size - done < 65535 ? size - done : 65535;
        unsigned n = (unsigned)part;
        data.bytes[at++] = done + part == size ? 1 : 0;
        data.bytes[at++] = (unsigned char)n;
        data.bytes[at++] = (unsigned char)(n >> 8);
        data.bytes[at++] = (unsigned char)~n;
        data.bytes[at++] = (unsigned char)(~n >> 8);
        if (part) memcpy(data.bytes + at, payload + done, part);
        at += part;
        done += part;
    } while (done < size);
    find_put32(data.bytes + at, xx_crc32_calc(0, payload, size));
    find_put32(data.bytes + at + 4, (uint32_t)size);
    CHECK(at + 8 == data.size);
    return data;
}

static inline size_t find_payload_offset(size_t offset)
{
    return 10 + 5 * (offset / 65535 + 1) + offset;
}

static inline bool find_script(const char *directory, const char *expression)
{
    char path[2048];
    FILE *file;
    bool ok;
    int n = snprintf(path, sizeof(path), "%s/gz.xxds", directory);
    if (n <= 0 || n >= (int)sizeof(path)) return false;
    file = fopen(path, "wbx");
    if (!file) return false;
    ok = fprintf(file, "function fileTypes() { return [\"GZ\"]; }\n"
        "function query() { return %s; }\n"
        "function structs() { var f=i64('result'); f.logical=query; return [{id:1,name:'SEARCH',fields:[f]}]; }\n"
        "function scan() { Structs.add(1,0,8,STRUCT,query()); }\n", expression) > 0;
    if (fclose(file)) ok = false;
    if (!ok) CHECK(!remove(path));
    return ok;
}

static inline void find_remove_script(const char *directory)
{
    char path[2048];
    xx_xxds_set_script_directory(NULL);
    snprintf(path, sizeof(path), "%s/gz.xxds", directory);
    CHECK(remove(path) == 0);
}

typedef struct find_io {
    xx_io_device device;
    xx_io_device *inner;
    bool measure;
    int64_t fail_at;
    size_t reads, bytes, faults;
} find_io;

static inline ssize_t find_io_read(xx_io_device *device, void *out, size_t size)
{
    find_io *io = (find_io *)device->priv;
    int64_t at = xx_io_tell(io->inner);
    ssize_t got;
    if (io->measure && io->fail_at >= 0 && (at >= io->fail_at || size > (uint64_t)(io->fail_at - at))) {
        ++io->faults;
        return -1;
    }
    got = xx_io_read(io->inner, out, size);
    if (io->measure) { ++io->reads; if (got > 0) io->bytes += (size_t)got; }
    return got;
}
static inline int find_io_seek64(xx_io_device *d, int64_t off, int whence) { return xx_io_seek64(((find_io *)d->priv)->inner, off, whence); }
static inline int find_io_seek(xx_io_device *d, long off, int whence) { return find_io_seek64(d, off, whence); }
static inline int64_t find_io_tell(xx_io_device *d) { return xx_io_tell(((find_io *)d->priv)->inner); }
static inline int64_t find_io_size(xx_io_device *d) { return xx_io_total_size(((find_io *)d->priv)->inner); }
static inline int find_io_close(xx_io_device *d) { return xx_io_close(((find_io *)d->priv)->inner); }

typedef struct find_session {
    find_io io;
    Abstractformat *format;
    xx_data_struct_state *state;
    xx_data_struct row;
} find_session;

static inline bool find_begin(find_session *s, xx_io_device *device, const char *directory)
{
    const xx_data_struct *row;
    memset(s, 0, sizeof(*s));
    s->io.inner = device;
    s->io.fail_at = -1;
    s->io.device.priv = &s->io;
    s->io.device.read = find_io_read;
    s->io.device.seek = find_io_seek;
    s->io.device.seek64 = find_io_seek64;
    s->io.device.tell = find_io_tell;
    s->io.device.total_size = find_io_size;
    s->io.device.close = find_io_close;
    CHECK(device != NULL);
    if (!device) return false;
    xx_xxds_set_script_directory(directory);
    s->format = xx_format_create_reader(XX_FILE_TYPE_GZ, &s->io.device, 0);
    CHECK(s->format != NULL);
    if (!s->format) return false;
    CHECK(xx_format_handle_base_info(s->format, NULL));
    s->state = xx_format_create_data_structs_reading(s->format, NULL);
    row = s->state ? xx_format_get_current_data_struct(s->format, s->state) : NULL;
    CHECK(row != NULL);
    if (!row) return false;
    s->row = *row;
    return true;
}

static inline bool find_record(find_session *s, int64_t expected)
{
    xx_data_struct_record_state *state = xx_format_create_data_struct_records_reading(s->format, &s->row, NULL);
    const xx_data_struct_record *record = state ? xx_format_get_current_data_struct_record(s->format, state) : NULL;
    bool ok = record && xx_var_get_type(&record->value) == XX_VAR_TYPE_INT64 && xx_var_get_i64(&record->value) == expected;
    CHECK(record != NULL);
    if (record) {
        wchar_t text[64];
        swprintf(text, sizeof(text) / sizeof(text[0]), L"%lld", (long long)expected);
        CHECK(xx_var_get_type(&record->value) == XX_VAR_TYPE_INT64);
        CHECK(xx_var_get_i64(&record->value) == expected);
        CHECK(record->display_value && !wcscmp(record->display_value, text));
        CHECK(record->raw_value && !wcscmp(record->raw_value, L"0x0000000000088B1F"));
        CHECK(!xx_format_data_struct_record_move_to_next(s->format, state, NULL));
    }
    if (state) xx_format_free_data_struct_records_reading(s->format, state);
    CHECK(!xx_xxds_last_error()[0]);
    return ok;
}

static inline void find_end(find_session *s)
{
    if (s->state) xx_format_free_data_structs_reading(s->format, s->state);
    if (s->format) xx_format_free_reader(s->format);
    if (s->io.inner) xx_io_close(&s->io.device);
}
#endif
