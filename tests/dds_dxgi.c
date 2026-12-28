/* Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT */
/* Existing named formats checked against Microsoft's DXGI_FORMAT enumeration:
 * https://learn.microsoft.com/en-us/windows/win32/api/dxgiformat/ne-dxgiformat-dxgi_format
 * Tests consume actual field records, in embedded and isolated directory hosts. */
#include "xxdatastructs/xxdatastructs.h"
#include "xxfclib/io/xx_io.h"
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static unsigned checks, failures, images;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

/* The exact 1x1 RGBA8 DX10 fixture supplied in issue #16. */
static const unsigned char reported[] = {
    0x44,0x44,0x53,0x20,0x7c,0x00,0x00,0x00,0x0f,0x10,0x00,0x00,0x01,0x00,0x00,0x00,
    0x01,0x00,0x00,0x00,0x04,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x20,0x00,0x00,0x00,
    0x04,0x00,0x00,0x00,0x44,0x58,0x31,0x30,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x10,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x1c,0x00,0x00,0x00,0x03,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
};
typedef struct format_case { uint32_t id; const wchar_t *comment; } format_case;
static const format_case formats[] = {
    {0u, L"DXGI_FORMAT_UNKNOWN"},
    {1u, L"DXGI_FORMAT_R32G32B32A32_TYPELESS"},
    {2u, L"DXGI_FORMAT_R32G32B32A32_FLOAT"},
    {3u, L"DXGI_FORMAT_R32G32B32A32_UINT"},
    {4u, L"DXGI_FORMAT_R32G32B32A32_SINT"},
    {5u, L"DXGI_FORMAT_R32G32B32_TYPELESS"},
    {6u, L"DXGI_FORMAT_R32G32B32_FLOAT"},
    {7u, L"DXGI_FORMAT_R32G32B32_UINT"},
    {8u, L"DXGI_FORMAT_R32G32B32_SINT"},
    {9u, L"DXGI_FORMAT_R16G16B16A16_TYPELESS"},
    {10u, L"DXGI_FORMAT_R16G16B16A16_FLOAT"},
    {11u, L"DXGI_FORMAT_R16G16B16A16_UNORM"},
    {12u, L"DXGI_FORMAT_R16G16B16A16_UINT"},
    {13u, L"DXGI_FORMAT_R16G16B16A16_SNORM"},
    {14u, L"DXGI_FORMAT_R16G16B16A16_SINT"},
    {15u, L"DXGI_FORMAT_R32G32_TYPELESS"},
    {16u, L"DXGI_FORMAT_R32G32_FLOAT"},
    {17u, L"DXGI_FORMAT_R32G32_UINT"},
    {18u, L"DXGI_FORMAT_R32G32_SINT"},
    {23u, L"DXGI_FORMAT_R10G10B10A2_TYPELESS"},
    {24u, L"DXGI_FORMAT_R10G10B10A2_UNORM"},
    {25u, L"DXGI_FORMAT_R10G10B10A2_UINT"},
    {26u, L"DXGI_FORMAT_R11G11B10_FLOAT"},
    {27u, L"DXGI_FORMAT_R8G8B8A8_TYPELESS"},
    {28u, L"DXGI_FORMAT_R8G8B8A8_UNORM"},
    {29u, L"DXGI_FORMAT_R8G8B8A8_UNORM_SRGB"},
    {30u, L"DXGI_FORMAT_R8G8B8A8_UINT"},
    {31u, L"DXGI_FORMAT_R8G8B8A8_SNORM"},
    {32u, L"DXGI_FORMAT_R8G8B8A8_SINT"},
    {33u, L"DXGI_FORMAT_R16G16_TYPELESS"},
    {34u, L"DXGI_FORMAT_R16G16_FLOAT"},
    {35u, L"DXGI_FORMAT_R16G16_UNORM"},
    {36u, L"DXGI_FORMAT_R16G16_UINT"},
    {37u, L"DXGI_FORMAT_R16G16_SNORM"},
    {38u, L"DXGI_FORMAT_R16G16_SINT"},
    {39u, L"DXGI_FORMAT_R32_TYPELESS"},
    {40u, L"DXGI_FORMAT_D32_FLOAT"},
    {41u, L"DXGI_FORMAT_R32_FLOAT"},
    {42u, L"DXGI_FORMAT_R32_UINT"},
    {43u, L"DXGI_FORMAT_R32_SINT"},
    {48u, L"DXGI_FORMAT_R8G8_TYPELESS"},
    {49u, L"DXGI_FORMAT_R8G8_UNORM"},
    {50u, L"DXGI_FORMAT_R8G8_UINT"},
    {51u, L"DXGI_FORMAT_R8G8_SNORM"},
    {52u, L"DXGI_FORMAT_R8G8_SINT"},
    {53u, L"DXGI_FORMAT_R16_TYPELESS"},
    {54u, L"DXGI_FORMAT_R16_FLOAT"},
    {56u, L"DXGI_FORMAT_R16_UNORM"},
    {57u, L"DXGI_FORMAT_R16_UINT"},
    {58u, L"DXGI_FORMAT_R16_SNORM"},
    {59u, L"DXGI_FORMAT_R16_SINT"},
    {60u, L"DXGI_FORMAT_R8_TYPELESS"},
    {61u, L"DXGI_FORMAT_R8_UNORM"},
    {62u, L"DXGI_FORMAT_R8_UINT"},
    {63u, L"DXGI_FORMAT_R8_SNORM"},
    {64u, L"DXGI_FORMAT_R8_SINT"},
    {65u, L"DXGI_FORMAT_A8_UNORM"},
    {67u, L"DXGI_FORMAT_R9G9B9E5_SHAREDEXP"},
    {70u, L"DXGI_FORMAT_BC1_TYPELESS"},
    {71u, L"DXGI_FORMAT_BC1_UNORM"},
    {72u, L"DXGI_FORMAT_BC1_UNORM_SRGB"},
    {73u, L"DXGI_FORMAT_BC2_TYPELESS"},
    {74u, L"DXGI_FORMAT_BC2_UNORM"},
    {75u, L"DXGI_FORMAT_BC2_UNORM_SRGB"},
    {76u, L"DXGI_FORMAT_BC3_TYPELESS"},
    {77u, L"DXGI_FORMAT_BC3_UNORM"},
    {78u, L"DXGI_FORMAT_BC3_UNORM_SRGB"},
    {79u, L"DXGI_FORMAT_BC4_TYPELESS"},
    {80u, L"DXGI_FORMAT_BC4_UNORM"},
    {81u, L"DXGI_FORMAT_BC4_SNORM"},
    {82u, L"DXGI_FORMAT_BC5_TYPELESS"},
    {83u, L"DXGI_FORMAT_BC5_UNORM"},
    {84u, L"DXGI_FORMAT_BC5_SNORM"},
    {85u, L"DXGI_FORMAT_B5G6R5_UNORM"},
    {86u, L"DXGI_FORMAT_B5G5R5A1_UNORM"},
    {87u, L"DXGI_FORMAT_B8G8R8A8_UNORM"},
    {88u, L"DXGI_FORMAT_B8G8R8X8_UNORM"},
    {90u, L"DXGI_FORMAT_B8G8R8A8_TYPELESS"},
    {91u, L"DXGI_FORMAT_B8G8R8A8_UNORM_SRGB"},
    {92u, L"DXGI_FORMAT_B8G8R8X8_TYPELESS"},
    {93u, L"DXGI_FORMAT_B8G8R8X8_UNORM_SRGB"},
    {94u, L"DXGI_FORMAT_BC6H_TYPELESS"},
    {95u, L"DXGI_FORMAT_BC6H_UF16"},
    {96u, L"DXGI_FORMAT_BC6H_SF16"},
    {97u, L"DXGI_FORMAT_BC7_TYPELESS"},
    {98u, L"DXGI_FORMAT_BC7_UNORM"},
    {99u, L"DXGI_FORMAT_BC7_UNORM_SRGB"},
    {115u, L"DXGI_FORMAT_B4G4R4A4_UNORM"},
};

static void put32(unsigned char *p, uint32_t value)
{
    p[0]=(unsigned char)value; p[1]=(unsigned char)(value>>8);
    p[2]=(unsigned char)(value>>16); p[3]=(unsigned char)(value>>24);
}

static void check_dx10_records(Abstractformat *format, const xx_data_struct *ds, uint32_t id, const wchar_t *expected)
{
    static const wchar_t *names[] = {L"dxgi_format", L"resource_dimension", L"misc_flag", L"array_size", L"misc_flags2"};
    const uint32_t values[] = {id, 3, 0, 1, 0};
    xx_data_struct_record_state *state=xx_format_create_data_struct_records_reading(format,ds,NULL);
    const xx_data_struct_record *record;
    unsigned index=0;
    CHECK(state!=NULL);
    for (record=state ? xx_format_get_current_data_struct_record(format,state) : NULL; record;) {
        CHECK(index<5);
        if (index<5) {
            CHECK(record->name && !wcscmp(record->name,names[index]));
            CHECK(record->offset==(int64_t)(index*4) && record->size==4);
            CHECK(xx_var_get_u64(&record->value)==values[index]);
            if (!index) {
                CHECK(record->comment && !wcscmp(record->comment,expected));
                if (!record->comment || wcscmp(record->comment,expected))
                    fprintf(stderr,"DXGI %u: comment '%ls', expected '%ls'\n",id,record->comment ? record->comment : L"(null)",expected);
            }
        }
        ++index;
        if (!xx_format_data_struct_record_move_to_next(format,state,NULL)) break;
        record=xx_format_get_current_data_struct_record(format,state);
    }
    CHECK(index==5);
    if (state) xx_format_free_data_struct_records_reading(format,state);
}

/* mode -1 checks labels only: the reported four-byte payload can legitimately
 * fall back to raw data for larger formats. Modes 0/1 assert raw/surface spans. */
static void check_dds(const unsigned char *data, size_t size, uint32_t id, const wchar_t *expected, int mode, size_t surface_size)
{
    xx_io_device *device=xx_io_mem_open_ro(data,size);
    Abstractformat *format=device ? xx_format_create_reader(XX_FILE_TYPE_DDS,device,0) : NULL;
    xx_data_struct_state *state=format ? xx_format_create_data_structs_reading(format,NULL) : NULL;
    const xx_data_struct *ds;
    unsigned header=0, dx10=0, surfaces=0, fallback=0;
    size_t payload=expected ? 148 : 128;
    ++images;
    CHECK(device && format && state);
    for (ds=state ? xx_format_get_current_data_struct(format,state) : NULL; ds;) {
        CHECK(ds->offset>=0 && ds->total_size>=0 && (uint64_t)ds->offset<=size && (uint64_t)ds->total_size<=size-(uint64_t)ds->offset);
        if (ds->id==0x60060004u) { ++header; CHECK(ds->offset==0 && ds->total_size==128); }
        if (ds->id==0x60060005u) {
            ++dx10;
            CHECK(expected!=NULL && ds->offset==128 && ds->total_size==20);
            if (expected) check_dx10_records(format,ds,id,expected);
        }
        if (ds->id==0x60060200u) {
            ++surfaces;
            if (mode>=0) CHECK(ds->offset==(int64_t)payload && ds->total_size==(int64_t)surface_size);
        }
        if (ds->id==0x60060201u) {
            ++fallback;
            if (mode>=0) CHECK(ds->offset==(int64_t)payload && ds->total_size==(int64_t)(size-payload));
        }
        if (!xx_format_data_struct_move_to_next(format,state,NULL)) break;
        ds=xx_format_get_current_data_struct(format,state);
    }
    CHECK(header==1 && dx10==(expected ? 1u : 0u));
    if (mode>=0) { CHECK(surfaces==(mode ? 1u : 0u)); CHECK(fallback==(mode ? 0u : 1u)); }
    CHECK(!xx_xxds_last_error()[0]);
    if (state) xx_format_free_data_structs_reading(format,state);
    if (format) xx_format_free_reader(format);
    if (device) xx_io_close(device);
}

int main(int argc, char **argv)
{
    static const uint32_t unknown[] = {19,22,44,47,55,66,68,69,89,116,UINT32_MAX};
    unsigned char data[164];
    size_t i;
    if (argc!=2) { fprintf(stderr,"usage: dds_dxgi <isolated script directory>\n"); return 2; }
    CHECK(sizeof(reported)==152);
    CHECK(sizeof(formats)/sizeof(formats[0])==88);
    for (unsigned pass=0;pass<2;++pass) {
        xx_xxds_set_script_directory(pass ? argv[1] : "");
        CHECK(xx_datastructs_register());
        check_dds(reported,sizeof(reported),28,L"DXGI_FORMAT_R8G8B8A8_UNORM",1,4);
        for (i=0;i<sizeof(formats)/sizeof(formats[0]);++i) {
            memcpy(data,reported,sizeof(reported));
            put32(data+128,formats[i].id);
            check_dds(data,sizeof(reported),formats[i].id,formats[i].comment,formats[i].id>=23 && formats[i].id<=43 ? 1 : -1,4);
        }
        for (i=0;i<sizeof(unknown)/sizeof(unknown[0]);++i) {
            wchar_t comment[64];
            memcpy(data,reported,sizeof(reported));
            put32(data+128,unknown[i]);
            swprintf(comment,sizeof(comment)/sizeof(comment[0]),L"Unknown (%u)",unknown[i]);
            check_dds(data,sizeof(reported),unknown[i],comment,unknown[i]==22 ? 0 : -1,4);
        }
        /* Corrected lower bound 23 must use the same 32-bit surface sizing
         * as its neighbours, including an image larger than one pixel. */
        for (uint32_t id=23;id<=24;++id) {
            memcpy(data,reported,sizeof(reported));
            memset(data+148,0,16);
            put32(data+12,2); put32(data+16,2); put32(data+20,8); put32(data+128,id);
            check_dds(data,sizeof(data),id,id==23 ? L"DXGI_FORMAT_R10G10B10A2_TYPELESS" : L"DXGI_FORMAT_R10G10B10A2_UNORM",1,16);
        }
        /* Non-DX10 paths retain their existing layouts and have no DXGI field. */
        memcpy(data,reported,128); memset(data+128,0,8);
        put32(data+8,0x81007); put32(data+20,8); put32(data+84,0x31545844);
        check_dds(data,136,0,NULL,1,8);
        memcpy(data,reported,128); memset(data+128,0,4);
        put32(data+80,0x41); put32(data+84,0); put32(data+88,32);
        put32(data+92,0xff0000); put32(data+96,0xff00); put32(data+100,0xff); put32(data+104,0xff000000);
        check_dds(data,132,0,NULL,1,4);
        xx_datastructs_shutdown();
    }
    printf("dds_dxgi: %u images, embedded and directory, %u checks, %u failures\n",images,checks,failures);
    return failures ? 1 : 0;
}
