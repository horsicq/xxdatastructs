/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT
 */
#include "xxdatastructs/xxdatastructs.h"

bool xx_datastructs_register(void)
{
#if defined(XXFC_ENABLE_STREAM_DATASTRUCTS) && !XXFC_ENABLE_STREAM_DATASTRUCTS
    return false;
#else
    xx_format_set_datastructs_provider(xx_xxds_get_stream_datastructs);
    return true;
#endif
}

void xx_datastructs_shutdown(void)
{
    if (xx_format_get_datastructs_provider() == xx_xxds_get_stream_datastructs)
        xx_format_set_datastructs_provider(NULL);
    xx_xxds_shutdown();
}
