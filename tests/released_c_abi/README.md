# Run a released C object against an installed Etch SDK

The ordinary downstream smoke builds against the current SDK. This check instead compiles the **released C consumer and its released header together**, then links the resulting object without rebuilding it. It checks the runtime behavior exercised by that client, not every public symbol. Use mutually compatible target architectures, runtime libraries and build configurations.

Starting with an old source checkout (e.g. v0.1.3) and a candidate SDK installed to a fresh prefix:

```sh
cmake -S tests/released_c_abi -B out/old-object -DETCH_RELEASED_SOURCE_DIR=/absolute/path/to/old/Etch -DCMAKE_BUILD_TYPE=Release
cmake --build out/old-object --config Release
cmake -S tests/released_c_abi -B out/new-link -DETCH_RELEASED_OBJECT=/absolute/path/to/out/old-object/released_consumer.o -DCMAKE_PREFIX_PATH=/absolute/path/to/sdk -DCMAKE_BUILD_TYPE=Release
cmake --build out/new-link --config Release
ctest --test-dir out/new-link -C Release --output-on-failure
```

Use `.obj` with MSVC. Provide dependent SDL3 and HarfBuzz package/runtime paths as for any installed Etch consumer. The object build does not find Etch; the link build does not require the old sources or a C compiler. You can retain the object and repeat just the link and test steps for another compatible SDK.
