/* Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT */
#include "file_find_common.h"

static unsigned queries;
static int64_t reference(const find_data *data, int64_t start, int64_t size, size_t at, size_t length)
{
    if (!length || start < 0 || size < 0 || (uint64_t)start > data->size ||
        (uint64_t)size > data->size - (size_t)start || length > (uint64_t)size) return -1;
    for (size_t i = (size_t)start; i + length <= (size_t)(start + size); ++i)
        if (!memcmp(data->bytes + i, data->bytes + at, length)) return (int64_t)i;
    return -1;
}

static void query(const char *directory, const find_data *data, const char *file, int64_t start,
                  int64_t size, size_t at, size_t length, int64_t known)
{
    char expression[256];
    int64_t expected = reference(data, start, size, at, length);
    if (known != INT64_MIN) CHECK(expected == known);
    snprintf(expression, sizeof(expression), "File.find(%lld,%lld,File.bytes(%zu,%zu))", (long long)start, (long long)size, at, length);
    bool written = find_script(directory, expression);
    CHECK(written);
    if (!written) return;
    for (unsigned disk = 0; disk < 2; ++disk) {
        find_session session;
        unsigned before = find_failures;
        xx_io_device *device = disk ? xx_io_file_open(file, "rb") : xx_io_mem_open_ro(data->bytes, data->size);
        if (find_begin(&session, device, directory)) {
            CHECK(session.row.address == expected); /* scan's 16 KiB cache windows */
            find_record(&session, expected);        /* records' 1 KiB cache windows */
            find_record(&session, expected);        /* reuse the cached field layout */
        }
        find_end(&session);
        if (before != find_failures) fprintf(stderr, "%s (%s): expected %lld\n", expression, disk ? "file" : "memory", (long long)expected);
    }
    find_remove_script(directory);
    ++queries;
}

static void repeated(const char *directory)
{
    const size_t size = 4U * 1024U * 1024U, length = 32769;
    unsigned char *payload = (unsigned char *)malloc(size);
    find_data data;
    find_session session;
    char expression[256];
    clock_t before;
    CHECK(payload != NULL);
    if (!payload) return;
    memset(payload, 'A', size);
    payload[100 + length - 1] = 'B';
    data = find_gzip(payload, size);
    free(payload);
    if (!data.bytes) return;
    /* The only B is before the search range; stored block headers add no B. */
    snprintf(expression, sizeof(expression), "File.find(65550,%zu,File.bytes(115,%zu))", data.size - 8 - 65550, length);
    {
        bool written = find_script(directory, expression);
        CHECK(written);
        if (!written) { free(data.bytes); return; }
    }
    if (find_begin(&session, xx_io_mem_open_ro(data.bytes, data.size), directory)) {
        CHECK(session.row.address == -1);
        session.io.measure = true;
        before = clock();
        find_record(&session, -1);
        CHECK(session.io.bytes <= 2 * data.size + length + 16384);
        printf("repeated bytes: %.3f CPU seconds, %zu device reads, %zu bytes\n", (double)(clock() - before) / CLOCKS_PER_SEC, session.io.reads, session.io.bytes);
    }
    find_end(&session);
    find_remove_script(directory);
    free(data.bytes);
}

int main(int argc, char **argv)
{
    const size_t size = 196608, source = find_payload_offset(100), target = find_payload_offset(80000), next = find_payload_offset(150000);
    const size_t lengths[] = {1, 2, 255, 256, 257, 4095, 4096, 4097, 16384, 16385, 32769};
    unsigned char *payload;
    uint32_t random = 8;
    find_data data;
    char file[2048];
    FILE *output;
    if (argc != 2) { fprintf(stderr, "usage: %s empty-work-directory\n", argv[0]); return 2; }
    CHECK(xx_datastructs_register());
    payload = (unsigned char *)malloc(size);
    CHECK(payload != NULL);
    if (!payload) return 1;
    memset(payload, 0xcc, size);
    for (size_t i = 0; i < 32769; ++i) { random = random * UINT32_C(1664525) + UINT32_C(1013904223); payload[100 + i] = (unsigned char)(random >> 24); }
    payload[117] = payload[612] = payload[8292] = 0;
    memcpy(payload + 4080, payload + 100, 257);  /* raw offset 4095 */
    memcpy(payload + 16368, payload + 100, 257); /* raw offset 16383 */
    memcpy(payload + 50000, payload + 100, 4097);
    memcpy(payload + 80000, payload + 100, 32769);
    memcpy(payload + 150000, payload + 100, 32769);
    memset(payload + 40000, 'A', 1000);
    data = find_gzip(payload, size);
    free(payload);
    if (!data.bytes) return 1;
    snprintf(file, sizeof(file), "%s/input.gz", argv[1]);
    output = fopen(file, "wbx");
    CHECK(output != NULL);
    if (!output) { free(data.bytes); return 1; }
    CHECK(fwrite(data.bytes, 1, data.size, output) == data.size);
    CHECK(fclose(output) == 0);
    query(argv[1], &data, file, 0, (int64_t)data.size, 0, 256, 0);
    query(argv[1], &data, file, 0, (int64_t)data.size, 0, 257, 0);
    for (size_t i = 0; i < sizeof(lengths) / sizeof(lengths[0]); ++i)
        query(argv[1], &data, file, 70000, (int64_t)data.size - 70000, source, lengths[i], INT64_MIN);
    query(argv[1], &data, file, 4000, 1000, source, 257, 4095);
    query(argv[1], &data, file, 16000, 1000, source, 257, 16383);
    query(argv[1], &data, file, 49000, 7000, source, 4097, (int64_t)find_payload_offset(50000));
    query(argv[1], &data, file, (int64_t)target, 32769, source, 32769, (int64_t)target);
    query(argv[1], &data, file, (int64_t)target, 32768, source, 32769, -1);
    query(argv[1], &data, file, (int64_t)target - 5, 32774, source, 32769, (int64_t)target);
    query(argv[1], &data, file, (int64_t)target - 5, 32773, source, 32769, -1);
    query(argv[1], &data, file, (int64_t)target + 1, (int64_t)(data.size - target - 1), source, 32769, (int64_t)next);
    query(argv[1], &data, file, (int64_t)find_payload_offset(40000) + 1, 500, find_payload_offset(40000), 257, (int64_t)find_payload_offset(40000) + 1);
    query(argv[1], &data, file, 0, (int64_t)data.size, source + 17, 1, INT64_MIN);
    query(argv[1], &data, file, -1, 1, source, 257, -1);
    query(argv[1], &data, file, 0, -1, source, 257, -1);
    query(argv[1], &data, file, 0, (int64_t)data.size + 1, source, 257, -1);
    query(argv[1], &data, file, (int64_t)data.size - 1, 2, source, 257, -1);
    query(argv[1], &data, file, (int64_t)data.size, 0, source, 257, -1);
    query(argv[1], &data, file, (int64_t)data.size + 1, 0, source, 257, -1);
    query(argv[1], &data, file, INT64_C(9007199254740991), 100, source, 257, -1);
    query(argv[1], &data, file, 0, 0, source, 0, -1);
    query(argv[1], &data, file, 0, 100, source, 257, -1);
    CHECK(remove(file) == 0);
    free(data.bytes);
    repeated(argv[1]);
    xx_xxds_set_script_directory(NULL);
    xx_datastructs_shutdown();
    printf("File.find: %u queries on file and memory, %u checks, %u failures\n", queries, find_checks, find_failures);
    return find_failures ? 1 : 0;
}
