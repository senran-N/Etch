# Experimental WebGPU renderer

Etch's built-in drawing pipelines use WGSL when compiled for Emscripten. This is a renderer integration, not a complete browser app host or an Inlay Web packaging target.

**Prerequisites.** Supply a wasm32 SDL3 build with its WebGPU driver and Emdawn WebGPU port, a matching wasm32 HarfBuzz installation, and an Emscripten toolchain. The working configuration used Emscripten 7.0.3. The host browser must provide WebGPU and JSPI; serve local tests from localhost, not file URLs. WGSL generation tools are not needed for ordinary SDK builds or by the browser.

Build the SDK with your existing dependency prefix:

~~~sh
emcmake cmake -S . -B build-wasm -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel -DETCH_BUILD_TESTS=OFF -DETCH_BUILD_EXAMPLES=OFF -DETCH_INSTALL=ON -DETCH_COMPILE_SHADERS=OFF -DSDL3_DIR=/prefix/lib/cmake/SDL3 -Dharfbuzz_DIR=/prefix/lib/cmake/harfbuzz
cmake --build build-wasm --target etch
cmake --install build-wasm --prefix /out/etch-wasm
~~~

An Emscripten host can find the installed package and link its normal C99 or C++ API. With a browser-capable SDL3, add `-sJSPI=1` and `-sALLOW_MEMORY_GROWTH=1` to the *application's* linker options. Provide a local font in the Wasm filesystem and point the context's font path to it. Create an SDL window, build a frame, and call `etch_render_window`; yield to the browser rather than spinning a blocking native event loop. A successful render return alone is insufficient: fail on WebGPU validation errors, wait for completed work on the canvas and check the rendered pixels.

**Generated shader sources.** Ordinary builds use the WGSL shipped in `shaders/wgsl`. The build rejects HLSL changes that leave a stale WGSL file behind. To regenerate the built-in pairs, use a SPIR-V-capable DXC and Naga with SPIR-V input/WGSL output:

~~~sh
python tools/generate_wgsl.py --dxc /path/to/dxc --naga /path/to/naga
~~~

This path does **not** add a public WGSL custom shader-surface descriptor or port the native showcase event loop. A built-in first frame is not evidence of full showcase support, color parity, accessibility, or browser performance.
### Verify a first frame from the installed SDK

Configure the standalone consumer in `tests/web_first_frame` with `emcmake cmake -S tests/web_first_frame -B build-check -G Ninja`. Pass the installed `Etch_DIR`, wasm `SDL3_DIR`, `harfbuzz_DIR`, a readable licensed `-DFONT=/path/to/font.ttf`, and `-DCMAKE_BUILD_TYPE=MinSizeRel`. Build with `cmake --build build-check`, then run:

~~~sh
node tests/web_first_frame/verify.mjs build-check /path/to/chrome report.json
~~~

This test requires Node 22+ and a WebGPU-capable headless Chromium browser. It records the actual adapter, fails on GPU validation errors, waits for a completed canvas submission, and compares all 24,000 displayed pixels against the expected SDK-drawn tile and background. It is intentionally opt-in; native test runs do not require a browser.

### Check the Web half-decoding change (no GPU)

Run python tests/check_half_decode.py --cxx c++ (or --cxx cl in an MSVC developer shell) to exercise every half-bit pattern on the native and Web shader helper branches. The CPU stand-in deliberately canonicalizes NaNs; this tests our payload restoration, not a driver. With DXC and Naga available, python tools/generate_wgsl.py --check --dxc PATH --naga PATH compares all twelve generated modules without rewriting the checkout. Browser numeric, visual and timing checks remain separate.
