/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT
 * Reproducible capability inventory, not a completeness or valid-file test.
 * Link this developer tool against a full xxfclib build. It enumerates every
 * named catalog type using a zero-length read-only memory device, records the
 * native factory separately, and invokes the public capability query. A
 * provider is a DataStructs script (src/datastructs/<fmt>.xxds, run by the
 * script host behind xx_xxds_get_stream_datastructs()) in src/datastructs or src/datastructs/sx);
 * the "native_provider" columns and statuses name the first kind.
 * PE32/PE64 use the same direct-reader fallback as CXDataStruct when their
 * abstract extractor does not expose a factory. No external files are opened or read. XORARCHIVE additionally uses a
 * deterministic embedded valid ZIP container because its callbacks are conditional.
 */
#include <stdio.h>
#include "data_struct_coverage_samples.h"
#include <xxdatastructs/xxdatastructs.h>
#include <xxfclib/formats/xx_format.h>
#include <xxfclib/formats/executable/pe/xx_pe.h>
#include <xxfclib/io/xx_io.h>
#include <xxfclib/list/xx_list.h>

static void free_direct_pe(Abstractformat *format)
{
    xx_pe_free((xx_pe *)format);
}

/* Empty construction cannot expose XORArchive's provider: the script host
 * serves it with zip.xxds only once the container unmasks to ZIP. Probe the
 * ZIP family, requiring a readable member stream; ARJ has no script. */
static int conditional_native_sample(const unsigned char*bytes,size_t size)
{
 xx_io_device*d=xx_io_mem_open_ro(bytes,size);Abstractformat*f=d?xx_format_create_reader(XX_FILE_TYPE_XORARCHIVE,d,0):NULL;int ok=0;
 if(f&&xx_format_is_valid(f,NULL)&&xx_format_handle_base_info(f,NULL)&&xx_format_has_data_structs(f)){
  xx_data_struct_state*st=xx_format_create_data_structs_reading(f,NULL);
  if(st){do{const xx_data_struct*q=xx_format_get_current_data_struct(f,st);if(!q)break;
   if(q->type==XX_DATA_STRUCT_TYPE_STRUCT){xx_data_struct_record_state*r=xx_format_create_data_struct_records_reading(f,q,NULL);if(r){const xx_data_struct_record*v=xx_format_get_current_data_struct_record(f,r);ok=v&&v->name&&v->type&&v->raw_value;xx_data_struct_record_state_free(r);if(ok)break;}}
  }while(xx_format_data_struct_move_to_next(f,st,NULL));xx_data_struct_state_free(st);}
 }
 if(f)xx_format_free_reader(f);if(d)xx_io_close(d);return ok;
}
static int conditional_native_provider(xx_file_type_t type)
{
 return type==XX_FILE_TYPE_XORARCHIVE&&conditional_native_sample(coverage_xor_zip_masked,sizeof(coverage_xor_zip_masked));
}

int main(void)
{
    xx_datastructs_register();
    static const unsigned char empty[1] = {0};
    xx_io_device *device = xx_io_mem_open_ro(empty, 0);
    xx_list_t *types = xx_format_get_supported_file_types();
    int result = 0;
    if (!device || !types) {
        result = 1;
        goto done;
    }
    puts("type_id\tname\textractor\tfactory\treader_created\treader_origin\tstructure_callback_before_query\tmember_callback_before_query\thas_data_structs\tstructure_callback\tmember_callback\tconditional_native_provider");
    for (size_t index = 0; index < xx_list_count(types); ++index) {
        xx_file_type_t type;
        Abstractextractor *extractor;
        Abstractformat *format = NULL;
        void (*release)(Abstractformat *) = xx_format_free_reader;
        const char *origin = "none";
        int factory, structure_before, members_before, available, conditional;
        const StreamDataStructs *stream;
        if (!xx_list_get(types, index, &type)) {
            result = 2;
            break;
        }
        extractor = xx_abstract_extractor_get(type);
        factory = extractor && extractor->create_reader && extractor->free_reader;
        if (factory) {
            origin = "factory";
            format = xx_format_create_reader(type, device, 0);
        } else if (type == XX_FILE_TYPE_PE32 || type == XX_FILE_TYPE_PE64) {
            origin = "direct_pe";
            release = free_direct_pe;
            format = xx_pe_to_format(xx_pe_create(device, 0));
        }
        /* Columns retain the inventory TSV contract. Provider lookup is now
         * immutable; the capability query does not install callbacks. */
        stream = xx_format_get_stream_datastructs(format);
        structure_before = stream && stream->create_data_structs_reading != NULL;
        members_before = stream && stream->create_data_struct_records_reading != NULL;
        available = format && xx_format_has_data_structs(format);
        conditional = !available && conditional_native_provider(type);
        printf("%d\t%s\t%d\t%d\t%d\t%s\t%d\t%d\t%d\t%d\t%d\t%d\n",
               (int)type, xx_format_file_type_to_string(type), extractor != NULL,
               factory, format != NULL, origin, structure_before, members_before,
               available || conditional, conditional || (stream && stream->create_data_structs_reading != NULL),
               conditional || (stream && stream->create_data_struct_records_reading != NULL), conditional);
        if (format) release(format);
        if (fflush(stdout) != 0) {
            result = 3;
            break;
        }
    }
done:
    if (types) xx_list_destroy(types);
    if (device) xx_io_close(device);
    return result;
}
