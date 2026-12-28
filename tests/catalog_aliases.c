/* Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT */
/* Catalog names and aliases share one case-sensitive namespace per script. */
#include "xxdatastructs/xxdatastructs.h"
#include "xxfclib/io/xx_io.h"
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static unsigned checks, failures;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#c); } } while (0)
static const unsigned char gzip_data[]={0x1f,0x8b,8,0,0,0,0,0,0,3,3,0,0,0,0,0,0,0,0,0};
#define CATALOG_MAX_ID UINT32_C(0xfffeffff)
#define ID_DIAGNOSTIC "id must be an integer in 1..0xFFFEFFFF"
_Static_assert(XX_DATA_STRUCT_ID_RAW_DATA == UINT32_C(0xffff0001), "RAW_DATA must match the public script contract");
_Static_assert(CATALOG_MAX_ID + 2U == XX_DATA_STRUCT_ID_RAW_DATA, "The reserved id range starts after the catalog limit");
typedef struct catalog_case {
    const char *label, *catalog, *scan, *conflict, *lookup1, *lookup2;
    unsigned count, ids[4];
    const char *diagnostic;
} catalog_case;
static const catalog_case cases[]={
    {"canonical-before-alias", "[E(1,'A'),E(2,'B',['A'])]", "Structs.add('A',0,1);", "A"},
    {"alias-before-canonical", "[E(2,'B',['A']),E(1,'A')]", "Structs.add('A',0,1);", "A"},
    {"self-alias", "[E(1,'A',['A'])]", "Structs.add('A',0,1);", "A"},
    {"repeated-alias", "[E(1,'A',['X','X'])]", "Structs.add('A',0,1);", "X"},
    {"alias-before-alias", "[E(1,'A',['X']),E(2,'B',['X'])]", "Structs.add('A',0,1);", "X"},
    {"aliases-reversed", "[E(2,'B',['X']),E(1,'A',['X'])]", "Structs.add('A',0,1);", "X"},
    {"repeated-canonical", "[E(1,'A'),E(2,'A')]", "Structs.add('A',0,1);", "A"},
    {"reserved-alias", "[E(1,'A',['RAW_DATA'])]", "Structs.add('A',0,1);", "RAW_DATA"},
    {"reserved-canonical", "[E(1,'RAW_DATA')]", "Structs.raw(0,1);", "RAW_DATA"},
    {"nonstring-alias", "[E(1,'A',[3])]", "Structs.add('A',0,1);", ""},
    {"empty-alias", "[E(1,'A',[''])]", "Structs.add('A',0,1);", ""},
    {"duplicate-id", "[E(1,'A'),E(1,'B')]", "Structs.add('A',0,1);", ""},
    {"too-many-aliases", "[E(1,'A',['n0','n1','n2','n3','n4','n5','n6','n7','n8','n9','n10','n11','n12','n13','n14','n15','n16'])]",
     "Structs.add('A',0,1);", ""},
    {"no-aliases", "[E(1,'A'),E(2,'B')]", "Structs.add('A',0,1);Structs.add('B',0,1);", NULL,"A","B",2,{1,2}},
    {"empty-alias-list", "[E(1,'A',[])]", "Structs.add('A',0,1);", NULL,"A",NULL,1,{1}},
    {"multiple-aliases", "[E(1,'A',['alpha','beta']),E(2,'B',['gamma','delta'])]",
     "Structs.add('alpha',0,1);Structs.add('beta',0,1);Structs.add('gamma',0,1);Structs.add('delta',0,1);", NULL,"alpha","gamma",4,{1,1,2,2}},
    {"valid-reverse-order", "[E(2,'B',['gamma']),E(1,'A',['alpha'])]", "Structs.add('alpha',0,1);Structs.add('gamma',0,1);", NULL,"alpha","gamma",2,{1,2}},
    {"case-sensitive-names", "[E(1,'A',['a']),E(2,'B',['b'])]", "Structs.add('a',0,1);Structs.add('b',0,1);", NULL,"a","b",2,{1,2}},
    {"lowercase-raw-alias", "[E(1,'A',['raw_data'])]", "Structs.add('raw_data',0,1);", NULL,"raw_data",NULL,1,{1}},
    {"sixteen-aliases", "[E(1,'A',['n0','n1','n2','n3','n4','n5','n6','n7','n8','n9','n10','n11','n12','n13','n14','n15'])]",
     "Structs.add('n15',0,1);", NULL,"n15",NULL,1,{1}},
    {"last-two-ids", "[E(0xfffefffe,'A',['alpha']),E(0xfffeffff,'B',['beta'])]",
     "Structs.add('alpha',0,1);Structs.add('beta',0,1);Structs.add(0xfffefffe,0,1);Structs.add(0xfffeffff,0,1);",
     NULL,"alpha","beta",4,{CATALOG_MAX_ID-1,CATALOG_MAX_ID,CATALOG_MAX_ID-1,CATALOG_MAX_ID}},
    {"minimum-and-builtin-raw", "[E(1,'A',['alpha'])]",
     "Structs.add('A',0,1);Structs.add('alpha',0,1);Structs.raw(0,1);Structs.raw(0,1,0xffff0001);",
     NULL,"alpha",NULL,4,{1,1,XX_DATA_STRUCT_ID_RAW_DATA,XX_DATA_STRUCT_ID_RAW_DATA}},
    {"integral-number-string", "[E('4294901759','A')]", "Structs.add('A',0,1);",NULL,"A",NULL,1,{CATALOG_MAX_ID}},
    {"boolean-coercion", "[E(true,'A')]", "Structs.add('A',0,1);",NULL,"A",NULL,1,{1}},
    {"first-reserved-id", "[E(0xffff0000,'A')]", "Structs.add('A',0,1);", "",.diagnostic=ID_DIAGNOSTIC},
    {"builtin-raw-id", "[E(0xffff0001,'A')]", "Structs.add('A',0,1);", "",.diagnostic=ID_DIAGNOSTIC},
    {"above-builtin-raw-id", "[E(0xffff0002,'A')]", "Structs.add('A',0,1);", "",.diagnostic=ID_DIAGNOSTIC},
    {"maximum-uint32", "[E(0xffffffff,'A')]", "Structs.add('A',0,1);", "",.diagnostic=ID_DIAGNOSTIC},
    {"above-uint32", "[E(0x100000000,'A')]", "Structs.add('A',0,1);", "",.diagnostic=ID_DIAGNOSTIC},
    {"zero-id", "[E(0,'A')]", "Structs.add('A',0,1);", "",.diagnostic=ID_DIAGNOSTIC},
    {"negative-id", "[E(-1,'A')]", "Structs.add('A',0,1);", "",.diagnostic=ID_DIAGNOSTIC},
    {"fraction-below-minimum", "[E(0.5,'A')]", "Structs.add('A',0,1);", "",.diagnostic=ID_DIAGNOSTIC},
    {"fraction-above-minimum", "[E(1.5,'A')]", "Structs.add('A',0,1);", "",.diagnostic=ID_DIAGNOSTIC},
    {"fraction-below-maximum", "[E(0xfffeffff-0.5,'A')]", "Structs.add('A',0,1);", "",.diagnostic=ID_DIAGNOSTIC},
    {"fraction-above-maximum", "[E(0xfffeffff+0.5,'A')]", "Structs.add('A',0,1);", "",.diagnostic=ID_DIAGNOSTIC},
    {"fractional-number-string", "[E('1.5','A')]", "Structs.add('A',0,1);", "",.diagnostic=ID_DIAGNOSTIC},
    {"not-a-number", "[E(0/0,'A')]", "Structs.add('A',0,1);", "",.diagnostic=ID_DIAGNOSTIC},
    {"positive-infinity", "[E(1/0,'A')]", "Structs.add('A',0,1);", "",.diagnostic=ID_DIAGNOSTIC},
    {"negative-infinity", "[E(-1/0,'A')]", "Structs.add('A',0,1);", "",.diagnostic=ID_DIAGNOSTIC},
    {"huge-number", "[E(1e100,'A')]", "Structs.add('A',0,1);", "",.diagnostic=ID_DIAGNOSTIC},
    {"valid-after-invalid", "[E(1,'A')]", "Structs.add('A',0,1);",NULL,"A",NULL,1,{1}}
};

static bool write_script(const char *path, const catalog_case *c)
{
    FILE *file=fopen(path,"wbx");
    bool ok;
    if (!file) return false;
    ok=fprintf(file,"function fileTypes() { return [\"GZ\"]; }\n"
                    "function E(id,name,aliases) { var e={id:id,name:name,fields:[u8(name==='A'?'f':'g')]}; if(aliases!==undefined)e.aliases=aliases; return e; }\n"
                    "function structs() { return %s; }\nfunction scan() { %s }\n",c->catalog,c->scan)>0;
    if (fclose(file)) ok=false;
    if (!ok) CHECK(!remove(path)); /* Only a file this call created. */
    return ok;
}

static bool check_existing_guard(const char *path)
{
    static const char sentinel[]="preexisting fixture sentinel\n";
    char bytes[64];
    size_t size=0;
    bool ok, unchanged;
    FILE *file=fopen(path,"wbx");
    CHECK(file!=NULL);
    if (!file) return false; /* Do not read or remove somebody else's file. */
    ok=fwrite(sentinel,1,sizeof(sentinel)-1,file)==sizeof(sentinel)-1;
    if (fclose(file)) ok=false;
    CHECK(ok);
    if (!ok) { CHECK(!remove(path)); return false; }
    ok=write_script(path,&cases[0]);
    CHECK(!ok);
    file=fopen(path,"rb"); /* This sentinel was created exclusively above. */
    CHECK(file!=NULL);
    if (file) {
        size=fread(bytes,1,sizeof(bytes),file);
        CHECK(!ferror(file));
        CHECK(!fclose(file));
    }
    unchanged=!ok && size==sizeof(sentinel)-1 && !memcmp(bytes,sentinel,sizeof(sentinel)-1);
    CHECK(unchanged);
    CHECK(!remove(path));
    return unchanged;
}

static void check_case(const char *directory, const catalog_case *c)
{
    xx_io_device *device;
    Abstractformat *format;
    xx_data_struct_state *state;
    const xx_data_struct *ds;
    unsigned count=0;
    xx_xxds_set_script_directory(directory);
    device=xx_io_mem_open_ro(gzip_data,sizeof(gzip_data));
    format=device ? xx_format_create_reader(XX_FILE_TYPE_GZ,device,0) : NULL;
    CHECK(device && format);
    state=format ? xx_format_create_data_structs_reading(format,NULL) : NULL;
    if (c->conflict) {
        const char *error=xx_xxds_last_error();
        const char *diagnostic=c->diagnostic ? c->diagnostic : "unique";
        CHECK(state==NULL);
        CHECK(strstr(error,"gz:") && strstr(error,diagnostic));
        if (state || !strstr(error,diagnostic)) fprintf(stderr,"%s: rejected catalog expected, error '%s'\n",c->label,error);
        if (*c->conflict) {
            char quoted[144];
            snprintf(quoted,sizeof(quoted),"'%s'",c->conflict);
            CHECK(strstr(error,quoted)!=NULL);
            if (!strstr(error,quoted)) fprintf(stderr,"%s: expected conflict %s in: %s\n",c->label,quoted,error);
        }
    } else {
        uint32_t first=c->ids[0], second=0;
        size_t i;
        for (i=0;i<c->count;i++) if (c->ids[i]!=first && c->ids[i]!=XX_DATA_STRUCT_ID_RAW_DATA) { second=c->ids[i]; break; }
        CHECK(state!=NULL);
        CHECK(xx_format_data_struct_string_to_id(format,c->lookup1)==first);
        if (c->lookup2) CHECK(xx_format_data_struct_string_to_id(format,c->lookup2)==second);
        CHECK(xx_format_data_struct_string_to_id(format,"RAW_DATA")==XX_DATA_STRUCT_ID_RAW_DATA);
        for (ds=state ? xx_format_get_current_data_struct(format,state) : NULL;ds;) {
            const char *name=xx_format_data_struct_id_to_string(format,ds->id);
            xx_data_struct copy=*ds;
            xx_data_struct_record_state *records=xx_format_create_data_struct_records_reading(format,&copy,NULL);
            const xx_data_struct_record *record=records ? xx_format_get_current_data_struct_record(format,records) : NULL;
            CHECK(count<c->count && ds->id==c->ids[count]);
            if (ds->id==XX_DATA_STRUCT_ID_RAW_DATA) {
                CHECK(name && !strcmp(name,"RAW_DATA"));
                CHECK(ds->type==XX_DATA_STRUCT_TYPE_RAW_DATA && records==NULL);
            } else {
                CHECK(name && !strcmp(name,ds->id==first ? "A" : "B"));
                CHECK(record && record->name && !wcscmp(record->name,ds->id==first ? L"f" : L"g"));
                if (record) CHECK(record->offset==0 && record->size==1 && xx_var_get_u64(&record->value)==gzip_data[0]);
            }
            if (records) xx_format_free_data_struct_records_reading(format,records);
            ++count;
            if (!xx_format_data_struct_move_to_next(format,state,NULL)) break;
            ds=xx_format_get_current_data_struct(format,state);
        }
        CHECK(count==c->count);
        CHECK(!xx_xxds_last_error()[0]);
    }
    if (state) xx_format_free_data_structs_reading(format,state);
    if (format) xx_format_free_reader(format);
    if (device) xx_io_close(device);
}

static void check_embedded(void)
{
    static const struct { xx_file_type_t type; const char *name,*alias; uint32_t id; } aliases[]={
        {XX_FILE_TYPE_CAB,"CFHEADER","cab_header",1}, {XX_FILE_TYPE_CAB,"CFFOLDER","cab_folder",2},
        {XX_FILE_TYPE_CAB,"CFFILE","cab_file",3}, {XX_FILE_TYPE_CAB,"CFDATA","cab_data",4},
        {XX_FILE_TYPE_MSDOS,"IMAGE_DOS_HEADER","mz_header",1}, {XX_FILE_TYPE_MSDOS,"DOS_RELOCATION","mz_relocation",2},
        {XX_FILE_TYPE_GIF,"RGB_COLOR","GIF_COLOR_TABLE_ENTRY",0x60010008},
        {XX_FILE_TYPE_PNG,"RGB_COLOR","PNG_PLTE_ENTRY",0x60010008}
    };
    size_t i;
    xx_xxds_set_script_directory("");
    for (i=0;i<sizeof(aliases)/sizeof(aliases[0]);i++) {
        xx_io_device *device=xx_io_mem_open_ro(gzip_data,sizeof(gzip_data));
        Abstractformat *format=device ? xx_format_create_reader(aliases[i].type,device,0) : NULL;
        const char *name;
        CHECK(format!=NULL);
        if (format) {
            CHECK(xx_format_data_struct_string_to_id(format,aliases[i].name)==aliases[i].id);
            CHECK(xx_format_data_struct_string_to_id(format,aliases[i].alias)==aliases[i].id);
            name=xx_format_data_struct_id_to_string(format,aliases[i].id);
            CHECK(name && !strcmp(name,aliases[i].name));
            if (xx_xxds_last_error()[0]) fprintf(stderr,"embedded %s: %s\n",aliases[i].name,xx_xxds_last_error());
            CHECK(!xx_xxds_last_error()[0]);
            xx_format_free_reader(format);
        }
        if (device) xx_io_close(device);
    }
}

int main(int argc, char **argv)
{
    char script[4096];
    size_t i;
    int length;
    if (argc!=2) { fprintf(stderr,"usage: catalog_aliases <build scratch directory>\n"); return 2; }
    length=snprintf(script,sizeof(script),"%s/gz.xxds",argv[1]);
    if (length<0 || (size_t)length>=sizeof(script)) return 2;
    CHECK(xx_datastructs_register());
    if (!check_existing_guard(script)) { xx_datastructs_shutdown(); return 1; }
    for (i=0;i<sizeof(cases)/sizeof(cases[0]);i++) {
        bool created=write_script(script,&cases[i]);
        CHECK(created);
        if (created) {
            check_case(argv[1],&cases[i]);
            CHECK(!remove(script));
        }
    }
    check_embedded();
    xx_datastructs_shutdown();
    printf("catalog_aliases: %zu cases and 8 embedded aliases, %u checks, %u failures\n",sizeof(cases)/sizeof(cases[0]),checks,failures);
    return failures ? 1 : 0;
}
