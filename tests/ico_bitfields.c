/* Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT */
/* Exact ICO physical spans through embedded and source-backed script hosts. */
#include "xxdatastructs/xxdatastructs.h"
#include "xxfclib/io/xx_io.h"
#include <stdio.h>
#include <string.h>

enum { RGB_MASKS, ALPHA_MASKS, XOR, AND, DATA, PNG_SIGNATURE, PNG_IHDR, PNG_DATA, SPANS };
static const char *names[SPANS] = {"BITMAP_BITFIELDS", "BITMAP_ALPHA_BITFIELDS", "ICO_XOR_BITMAP", "ICO_AND_MASK",
                                  "ICO_IMAGE_DATA", "ICO_PNG_SIGNATURE", "ICO_PNG_IHDR", "ICO_PNG_DATA"};
typedef struct span { size_t offset, length; } span;
typedef struct image_case {
    const char *name;
    unsigned header, bits, compression, masks, palette, payload, width, height, cut;
    int declared_delta;
    span expected[SPANS];
} image_case;
static unsigned checks, failures;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static const image_case cases[] = {
    {.name="reported-16-bit", .header=40, .bits=16, .compression=3, .masks=12, .payload=8,
     .expected={[RGB_MASKS]={62,12}, [XOR]={74,4}, [AND]={78,4}}},
    {.name="32-bit-bitfields", .header=40, .bits=32, .compression=3, .masks=12, .payload=8,
     .expected={[RGB_MASKS]={62,12}, [XOR]={74,4}, [AND]={78,4}}},
    {.name="16-bit-alpha", .header=40, .bits=16, .compression=6, .masks=16, .payload=8,
     .expected={[ALPHA_MASKS]={62,16}, [XOR]={78,4}, [AND]={82,4}}},
    {.name="32-bit-alpha", .header=40, .bits=32, .compression=6, .masks=16, .payload=8,
     .expected={[ALPHA_MASKS]={62,16}, [XOR]={78,4}, [AND]={82,4}}},
    {.name="padded-multiple-rows", .header=40, .bits=16, .compression=3, .masks=12, .payload=24, .width=3, .height=4,
     .expected={[RGB_MASKS]={62,12}, [XOR]={74,16}, [AND]={90,8}}},
    {.name="v2-embedded-rgb-masks", .header=52, .bits=16, .compression=3, .payload=8,
     .expected={[XOR]={74,4}, [AND]={78,4}}},
    {.name="v3-embedded-alpha-masks", .header=56, .bits=32, .compression=6, .payload=8,
     .expected={[XOR]={78,4}, [AND]={82,4}}},
    {.name="v4-bitfields", .header=108, .bits=32, .compression=3, .payload=8,
     .expected={[XOR]={130,4}, [AND]={134,4}}},
    {.name="v5-alpha", .header=124, .bits=32, .compression=6, .payload=8,
     .expected={[XOR]={146,4}, [AND]={150,4}}},
    {.name="rgb-unchanged", .header=40, .bits=24, .payload=8,
     .expected={[XOR]={62,4}, [AND]={66,4}}},
    {.name="core-rgb-unchanged", .header=12, .bits=24, .payload=8,
     .expected={[XOR]={34,4}, [AND]={38,4}}},
    {.name="palette-rgb-unchanged", .header=40, .bits=1, .palette=8, .payload=8,
     .expected={[XOR]={70,4}, [AND]={74,4}}},
    {.name="alpha-without-legacy-and", .header=40, .bits=32, .compression=6, .masks=16, .payload=4,
     .expected={[ALPHA_MASKS]={62,16}, [XOR]={78,4}}},
    {.name="partial-and", .header=40, .bits=32, .compression=3, .masks=12, .payload=6,
     .expected={[RGB_MASKS]={62,12}, [XOR]={74,4}, [DATA]={78,2}}},
    {.name="partial-xor", .header=40, .bits=32, .compression=3, .masks=12, .payload=3,
     .expected={[RGB_MASKS]={62,12}, [DATA]={74,3}}},
    {.name="trailing-image-data", .header=40, .bits=16, .compression=3, .masks=12, .payload=10,
     .expected={[RGB_MASKS]={62,12}, [XOR]={74,4}, [AND]={78,4}, [DATA]={82,2}}},
    {.name="entry-boundary", .header=40, .bits=32, .compression=3, .masks=12, .payload=10, .declared_delta=-2,
     .expected={[RGB_MASKS]={62,12}, [XOR]={74,4}, [AND]={78,4}}},
    {.name="file-boundary", .header=40, .bits=32, .compression=3, .masks=12, .payload=6, .declared_delta=2,
     .expected={[RGB_MASKS]={62,12}, [XOR]={74,4}, [DATA]={78,2}}},
    {.name="partial-rgb-masks", .header=40, .bits=16, .compression=3, .masks=8,
     .expected={[DATA]={62,8}}},
    {.name="partial-alpha-masks", .header=40, .bits=32, .compression=6, .masks=12,
     .expected={[DATA]={62,12}}},
    {.name="missing-embedded-alpha", .header=52, .bits=32, .compression=6, .payload=8,
     .expected={[DATA]={74,8}}},
    {.name="os2-huffman-is-not-bitfields", .header=64, .bits=16, .compression=3, .payload=8,
     .expected={[DATA]={86,8}}},
    {.name="rle8-is-not-raw", .header=40, .bits=8, .compression=1, .palette=8, .payload=8,
     .expected={[DATA]={70,8}}},
    {.name="rle4-is-not-raw", .header=40, .bits=4, .compression=2, .palette=8, .payload=8,
     .expected={[DATA]={70,8}}},
    {.name="jpeg-is-not-raw", .header=40, .bits=24, .compression=4, .payload=8,
     .expected={[DATA]={62,8}}},
    {.name="dib-png-is-not-raw", .header=40, .bits=24, .compression=5, .payload=8,
     .expected={[DATA]={62,8}}},
    {.name="cmyk-is-not-rgb", .header=40, .bits=32, .compression=11, .payload=8,
     .expected={[DATA]={62,8}}},
    {.name="cmyk-rle8-is-not-raw", .header=40, .bits=32, .compression=12, .payload=8,
     .expected={[DATA]={62,8}}},
    {.name="cmyk-rle4-is-not-raw", .header=40, .bits=32, .compression=13, .payload=8,
     .expected={[DATA]={62,8}}},
    {.name="unknown-compression", .header=40, .bits=32, .compression=42, .payload=8,
     .expected={[DATA]={62,8}}},
    {.name="unsupported-bitfield-depth", .header=40, .bits=24, .compression=3, .masks=12, .payload=8,
     .expected={[RGB_MASKS]={62,12}, [DATA]={74,8}}},
    {.name="odd-bitfield-height", .header=40, .bits=32, .compression=3, .masks=12, .payload=8, .height=3,
     .expected={[RGB_MASKS]={62,12}, [DATA]={74,8}}},
    {.name="partial-header", .header=40, .bits=16, .compression=3, .cut=2,
     .expected={[DATA]={22,38}}}
};

static void put16(unsigned char *p, unsigned value) { p[0]=(unsigned char)value; p[1]=(unsigned char)(value>>8); }
static void put32(unsigned char *p, unsigned value) { put16(p,value); put16(p+2,value>>16); }

static size_t make_image(unsigned char *data, const image_case *c)
{
    unsigned width=c->width ? c->width : 1, height=c->height ? c->height : 2, i;
    size_t image=c->header+c->masks+c->palette+c->payload-c->cut;
    memset(data,0,512);
    put16(data+2,1); put16(data+4,1);
    data[6]=(unsigned char)width; data[7]=(unsigned char)(height/2);
    put16(data+10,1); put16(data+12,c->bits);
    put32(data+14,(unsigned)(image+c->declared_delta)); put32(data+18,22);
    put32(data+22,c->header);
    if (c->header==12) {
        put16(data+26,width); put16(data+28,height); put16(data+30,1); put16(data+32,c->bits);
    } else {
        put32(data+26,width); put32(data+30,height); put16(data+34,1); put16(data+36,c->bits);
        put32(data+38,c->compression); put32(data+42,4);
        if (c->palette) put32(data+54,c->palette/4);
        for (i=0;i<4;i++) {
            unsigned mask=c->bits==16 ? (i==0 ? (c->compression==6 ? 0x7c00 : 0xf800) : i==1 ? (c->compression==6 ? 0x03e0 : 0x07e0) : i==2 ? 0x001f : 0x8000)
                                      : (i==0 ? 0x00ff0000 : i==1 ? 0x0000ff00 : i==2 ? 0x000000ff : 0xff000000);
            if ((c->header==40 && (i+1)*4<=c->masks) || (c->header!=64 && c->header>=40+(i+1)*4)) put32(data+62+i*4,mask);
        }
    }
    return 22+image;
}

static void check_image(const char *label, const unsigned char *data, size_t size, const span *expected)
{
    xx_io_device *device=xx_io_mem_open_ro(data,size);
    Abstractformat *format=device ? xx_format_create_reader(XX_FILE_TYPE_ICO,device,0) : NULL;
    xx_data_struct_state *state=format ? xx_format_create_data_structs_reading(format,NULL) : NULL;
    const xx_data_struct *ds;
    unsigned found[SPANS]={0};
    size_t i;
    CHECK(device && format && state);
    for (ds=state ? xx_format_get_current_data_struct(format,state) : NULL; ds;) {
        const char *name=xx_format_data_struct_id_to_string(format,ds->id);
        CHECK(ds->offset>=0 && ds->total_size>=0 && (uint64_t)ds->offset<=size && (uint64_t)ds->total_size<=size-(uint64_t)ds->offset);
        for (i=0;name && i<SPANS;i++) {
            if (strcmp(name,names[i])) continue;
            ++found[i];
            CHECK(ds->offset==(int64_t)expected[i].offset && ds->total_size==(int64_t)expected[i].length);
            if (ds->offset!=(int64_t)expected[i].offset || ds->total_size!=(int64_t)expected[i].length)
                fprintf(stderr,"%s %s: got %lld+%lld, expected %zu+%zu\n",label,name,(long long)ds->offset,(long long)ds->total_size,expected[i].offset,expected[i].length);
        }
        if (!xx_format_data_struct_move_to_next(format,state,NULL)) break;
        ds=xx_format_get_current_data_struct(format,state);
    }
    for (i=0;i<SPANS;i++) {
        CHECK(found[i]==(expected[i].length ? 1U : 0U));
        if (found[i]!=(expected[i].length ? 1U : 0U)) fprintf(stderr,"%s %s: got %u occurrences\n",label,names[i],found[i]);
    }
    CHECK(!xx_xxds_last_error()[0]);
    if (state) xx_format_free_data_structs_reading(format,state);
    if (format) xx_format_free_reader(format);
    if (device) xx_io_close(device);
}

int main(int argc, char **argv)
{
    /* A complete 1x1 RGBA PNG: IHDR, deflated transparent row, IEND. */
    static const unsigned char png[]={
        0x89,0x50,0x4e,0x47,0x0d,0x0a,0x1a,0x0a,0,0,0,0x0d,0x49,0x48,0x44,0x52,
        0,0,0,1,0,0,0,1,8,6,0,0,0,0x1f,0x15,0xc4,0x89,
        0,0,0,0x0b,0x49,0x44,0x41,0x54,0x78,0x9c,0x63,0x60,0,2,0,0,5,0,1,0x7a,0x5e,0xab,0x3f,
        0,0,0,0,0x49,0x45,0x4e,0x44,0xae,0x42,0x60,0x82};
    static const span png_expected[SPANS]={[PNG_SIGNATURE]={22,8},[PNG_IHDR]={30,25},[PNG_DATA]={55,35}};
    unsigned char data[512];
    unsigned pass;
    size_t i;
    if (argc!=2) { fprintf(stderr,"usage: ico_bitfields <isolated script directory>\n"); return 2; }
    for (pass=0;pass<2;pass++) {
        xx_xxds_set_script_directory(pass ? argv[1] : "");
        CHECK(xx_datastructs_register());
        for (i=0;i<sizeof(cases)/sizeof(cases[0]);i++) {
            size_t size=make_image(data,&cases[i]);
            check_image(cases[i].name,data,size,cases[i].expected);
        }
        memset(data,0,sizeof(data));
        put16(data+2,1); put16(data+4,1); data[6]=data[7]=1;
        put16(data+10,1); put16(data+12,32); put32(data+14,sizeof(png)); put32(data+18,22);
        memcpy(data+22,png,sizeof(png));
        check_image("PNG stream",data,22+sizeof(png),png_expected);
        xx_datastructs_shutdown();
    }
    printf("ico_bitfields: %zu cases through both script sources, %u checks, %u failures\n",1+sizeof(cases)/sizeof(cases[0]),checks,failures);
    return failures ? 1 : 0;
}
