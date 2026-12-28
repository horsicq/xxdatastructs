/* Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT */
/* Comment maps use their own keys while literal and function hooks stay intact. */
#include "xxdatastructs/xxdatastructs.h"
#include "xxfclib/io/xx_io.h"
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static unsigned checks, failures;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
static const wchar_t *comments[] = {
    NULL, L"Own toString", NULL, L"Alpha", NULL, NULL, L"Own constructor", NULL, L"Own hasOwnProperty",
    NULL, L"Own valueOf", L"Own shadow", NULL, L"Own normal", L"false", L"0", NULL, NULL,
    L"Literal comment", L"Hook comment", NULL, NULL, NULL, L"Numeric key", L"Boolean true", L"Boolean false",
    L"Array zero", NULL, L"Own toString"
};
#define ROWS (sizeof(comments)/sizeof(comments[0]))

static void put16(unsigned char *p, unsigned value) { p[0]=(unsigned char)value; p[1]=(unsigned char)(value>>8); }
static void put32(unsigned char *p, unsigned value) { put16(p,value); put16(p+2,value>>16); }

static size_t gzip_fixture(unsigned char *data)
{
    static const char payload[]="toString|a|missing|constructor|hasOwnProperty|valueOf|inherited|normal";
    size_t length=sizeof(payload)-1;
    memset(data,0,128);
    data[0]=0x1f; data[1]=0x8b; data[2]=8; data[9]=3;
    data[10]=1; put16(data+11,(unsigned)length); put16(data+13,~(unsigned)length);
    memcpy(data+15,payload,length);
    put32(data+15+length,0x4afba0d0); /* CRC32 of the payload. */
    put32(data+19+length,(unsigned)length);
    return 23+length;
}

static void check_record(Abstractformat *format, const xx_data_struct *ds, size_t index)
{
    xx_data_struct_record_state *state=xx_format_create_data_struct_records_reading(format,ds,NULL);
    const xx_data_struct_record *record;
    const wchar_t *actual;
    bool same;
    CHECK(state!=NULL);
    if (!state) return;
    record=xx_format_get_current_data_struct_record(format,state);
    CHECK(record!=NULL);
    if (record) {
        CHECK(record->name && !wcscmp(record->name,L"field"));
        actual=record->comment;
        same=comments[index] ? actual && !wcscmp(actual,comments[index]) : !actual || !*actual;
        CHECK(same);
        if (!same) fprintf(stderr,"row %zu: comment '%ls', expected '%ls'\n",index+1,actual ? actual : L"(null)",comments[index] ? comments[index] : L"(none)");
        if (index==27 || index==28) CHECK(record->display_value && !wcscmp(record->display_value,index==27 ? L"Hook display" : L"Literal display"));
        CHECK(!xx_format_data_struct_record_move_to_next(format,state,NULL));
    }
    xx_format_free_data_struct_records_reading(format,state);
}

int main(int argc, char **argv)
{
    unsigned char data[128];
    size_t size=gzip_fixture(data), count=0, i;
    xx_io_device *device=NULL;
    Abstractformat *format=NULL;
    xx_data_struct_state *state=NULL;
    xx_data_struct rows[ROWS];
    const xx_data_struct *ds;
    if (argc!=2) { fprintf(stderr,"usage: comment_maps <script directory>\n"); return 2; }
    xx_xxds_set_script_directory(argv[1]);
    CHECK(xx_datastructs_register());
    device=xx_io_mem_open_ro(data,size);
    CHECK(device!=NULL);
    if (!device) goto done;
    format=xx_format_create_reader(XX_FILE_TYPE_GZ,device,0);
    CHECK(format!=NULL);
    if (!format) goto done;
    state=xx_format_create_data_structs_reading(format,NULL);
    CHECK(state!=NULL);
    if (!state) goto done;
    for (ds=xx_format_get_current_data_struct(format,state);ds;) {
        CHECK(ds->offset==0 && ds->total_size==(int64_t)size);
        if (count<ROWS) rows[count]=*ds;
        ++count;
        if (!xx_format_data_struct_move_to_next(format,state,NULL)) break;
        ds=xx_format_get_current_data_struct(format,state);
    }
    CHECK(count==ROWS);
    if (count==ROWS) {
        for (i=0;i<ROWS;i++) check_record(format,&rows[i],i);
        for (i=ROWS;i>0;i--) check_record(format,&rows[i-1],i-1);
    }
    CHECK(!xx_xxds_last_error()[0]);
done:
    if (state) xx_format_free_data_structs_reading(format,state);
    if (format) xx_format_free_reader(format);
    if (device) xx_io_close(device);
    xx_datastructs_shutdown();
    printf("comment_maps: %u checks, %u failures\n",checks,failures);
    return failures ? 1 : 0;
}
