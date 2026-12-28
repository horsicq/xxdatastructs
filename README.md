# xxdatastructs

A C11 library that uses `.xxds` scripts to describe fields and layouts in
binary formats. It runs the scripts through xxfclib's JavaScript engine.

Link `xxdatastructs::xxdatastructs` and call `xx_datastructs_register()` before
using xxfclib's DataStructs API. Use an xxfclib build with the JavaScript engine
and `XXFC_ENABLE_STREAM_DATASTRUCTS` enabled.

See the [public API](include/xxdatastructs/xxdatastructs.h) and
[script guide](src/datastructs/RULES.md). License: [MIT](LICENSE).

Top-level CMake builds enable tests and tools by default. Some source exports
omit the developer C tools. With `XXDATASTRUCTS_BUILD_TOOLS=ON`, each of
`xxds_dump`, `data_struct_coverage` and `test_data_struct_conditional` is built
when its `tools/<name>.c` source is present. CMake reports unavailable tools
and keeps the available ones enabled. Set the option to `OFF` to omit all tools.

With `XXDATASTRUCTS_BUILD_TESTS=ON`, optional Python checks require an interpreter
and their own scripts and support files. Missing inputs omit only the affected
check. The profiling probe also requires its C source. The registry freshness
check additionally needs xxfclib's file-type header. Building the library uses
the shipped embedded registry and does not require Python or the developer tools.
