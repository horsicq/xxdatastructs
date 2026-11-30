# xxdatastructs

A C11 library that uses `.xxds` scripts to describe fields and layouts in
binary formats. It runs the scripts through xxfclib's JavaScript engine.

Link `xxdatastructs::xxdatastructs` and call `xx_datastructs_register()` before
using xxfclib's DataStructs API. Use an xxfclib build with the JavaScript engine
and `XXFC_ENABLE_STREAM_DATASTRUCTS` enabled.

See the [public API](include/xxdatastructs/xxdatastructs.h) and
[script guide](src/datastructs/RULES.md). License: [MIT](LICENSE).
