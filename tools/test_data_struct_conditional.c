/* Copyright (c) 2026 hors<horsicq@gmail.com> */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <xxdatastructs/xxdatastructs.h>
#include <xxfclib/formats/xx_format.h>
#include <xxfclib/formats/archive/xorarchive/xx_xorarchive.h>
#include <xxfclib/formats/archive/zip/xx_zip.h>
#include <xxfclib/io/xx_io.h>
#include "data_struct_coverage_samples.h"
static unsigned checks,errors,walks,members;
#define C(x) do{checks++;if(!(x)){errors++;if(errors<15)fprintf(stderr,"line%d %s\n",__LINE__,#x);}}while(0)
static Abstractformat*reader(xx_file_type_t t,xx_io_device*d,int64_t b,int factory){return factory?xx_format_create_reader(t,d,b):t==XX_FILE_TYPE_XORARCHIVE?(Abstractformat*)xx_xorarchive_create(d,b):(Abstractformat*)xx_zip_create(d,b);}
static void run(const unsigned char*plain,const unsigned char*encoded,size_t size,int arj,int64_t base,int factory){
 unsigned char*a=calloc(size+(size_t)base,1),*b=calloc(size+(size_t)base,1);memcpy(a+base,plain,size);memcpy(b+base,encoded,size);
 xx_io_device*ad=xx_io_mem_open_ro(a,size+base),*bd=xx_io_mem_open_ro(b,size+base);
 Abstractformat*f=reader(XX_FILE_TYPE_XORARCHIVE,bd,base,factory),*g=arj?NULL:reader(XX_FILE_TYPE_ZIP,ad,base,factory);C(f);if(!f)goto done;
 C(xx_format_is_valid(f,NULL));C(xx_format_handle_base_info(f,NULL));
 if(arj){C(!xx_format_has_data_structs(f));goto done;}
 C(g);if(!g)goto done;C(xx_format_is_valid(g,NULL));C(xx_format_handle_base_info(g,NULL));C(xx_format_has_data_structs(f));
 xx_data_struct_state*fs=xx_format_create_data_structs_reading(f,NULL),*gs=xx_format_create_data_structs_reading(g,NULL);C(fs&&gs);
 if(fs&&gs){do{const xx_data_struct*x=xx_format_get_current_data_struct(f,fs),*y=xx_format_get_current_data_struct(g,gs);C((x!=NULL)==(y!=NULL));if(!x||!y)break;
 C(x->offset-f->base_address==y->offset-g->base_address);C(x->entry_size==y->entry_size&&x->total_size==y->total_size&&x->count==y->count&&x->type==y->type);C(x->id==y->id);
 xx_data_struct_record_state*xs=xx_format_create_data_struct_records_reading(f,x,NULL),*ys=xx_format_create_data_struct_records_reading(g,y,NULL);C((xs!=NULL)==(ys!=NULL));
 if(xs&&ys){do{const xx_data_struct_record*xr=xx_format_get_current_data_struct_record(f,xs),*yr=xx_format_get_current_data_struct_record(g,ys);C((xr!=NULL)==(yr!=NULL));if(!xr||!yr)break;members++;C(!wcscmp(xr->name,yr->name)&&!wcscmp(xr->type,yr->type));C(xr->offset==yr->offset&&xr->size==yr->size&&xr->property==yr->property);C(!wcscmp(xr->raw_value,yr->raw_value)&&!wcscmp(xr->display_value,yr->display_value));bool xn=xx_format_data_struct_record_move_to_next(f,xs,NULL),yn=xx_format_data_struct_record_move_to_next(g,ys,NULL);C(xn==yn);if(!xn||!yn)break;}while(1);}
 if(xs)xx_data_struct_record_state_free(xs);if(ys)xx_data_struct_record_state_free(ys);
 bool xn=xx_format_data_struct_move_to_next(f,fs,NULL),yn=xx_format_data_struct_move_to_next(g,gs,NULL);C(xn==yn);if(!xn||!yn)break;
 }while(1);walks++;}
 if(fs)xx_data_struct_state_free(fs);if(gs)xx_data_struct_state_free(gs);
 /* Values come from the decoded device, although coordinates stay physical. */
 {unsigned char raw[4];C(xx_io_read_at(f->device,f->base_address,raw,4));C(!memcmp(raw,plain,4));C(memcmp(raw,encoded,4)!=0);}
 done:if(f)xx_format_free_reader(f);if(g)xx_format_free_reader(g);xx_io_close(ad);xx_io_close(bd);free(a);free(b);
}
int main(void){int64_t bases[]={0,37,4096};xx_datastructs_register();for(int fac=0;fac<2;fac++)for(unsigned k=0;k<3;k++){run(coverage_xor_zip_plain,coverage_xor_zip_masked,sizeof(coverage_xor_zip_plain),0,bases[k],fac);run(coverage_xor_arj_plain,coverage_xor_arj_masked,sizeof(coverage_xor_arj_plain),1,bases[k],fac);}unsigned char bad[sizeof(coverage_xor_zip_masked)];memcpy(bad,coverage_xor_zip_masked,sizeof(bad));memset(bad,0,4);xx_io_device*d=xx_io_mem_open_ro(bad,sizeof(bad));Abstractformat*f=reader(XX_FILE_TYPE_XORARCHIVE,d,0,1);C(f&&!xx_format_is_valid(f,NULL));if(f)xx_format_free_reader(f);xx_io_close(d);printf("{\"checks\":%u,\"errors\":%u,\"zip_equivalence_walks\":%u,\"members\":%u,\"native_paths\":12}\n",checks,errors,walks,members);return errors?1:0;}
