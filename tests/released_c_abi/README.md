# Run a released C object against an installed Etch SDK

Compile `tests/consumer_smoke/main_c.c` with the header from the same source checkout. Link that object against an installed SDK and run `released_c_object`. The test covers only the calls the consumer makes. Match the target architecture, runtime library, and build configuration across both steps.

Choose a checkout that targets ABI 3 and uses the inline `etch_box_desc_default()` helper. It calls `etch_box_desc_init` with the caller's descriptor size. An object that references the removed by-value `etch_box_desc_default` export will fail to link. Recompile that client with the current header before using the SDK.

Run these commands from the Etch repository root:

```sh
cmake -S tests/released_c_abi -B out/old-object -DETCH_RELEASED_SOURCE_DIR=/absolute/path/to/old/Etch -DCMAKE_BUILD_TYPE=Release
cmake --build out/old-object --config Release
cmake -S tests/released_c_abi -B out/new-link -DETCH_RELEASED_OBJECT=/absolute/path/to/out/old-object/released_consumer.o -DCMAKE_PREFIX_PATH=/absolute/path/to/sdk -DCMAKE_BUILD_TYPE=Release
cmake --build out/new-link --config Release
ctest --test-dir out/new-link -C Release --output-on-failure
```

With MSVC, replace `released_consumer.o` with `released_consumer.obj`. Supply the SDL3 and HarfBuzz package and runtime paths required by the SDK. The first build needs only the source checkout and a C compiler. To check another SDK, reuse the object and repeat the link and test steps in a fresh build directory. These steps use the C++ linker and require no old headers.
