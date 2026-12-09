# Embed WGSL as bytes in a build-local header. Native compilers have a 64 KiB
# translation limit for individual string literals.
function(etch_embed_wgsl target name)
    set(file "${CMAKE_CURRENT_SOURCE_DIR}/shaders/wgsl/${name}.wgsl")
    string(REGEX REPLACE "_(vs|ps)$" "" stem "${name}")
    set(hlsl "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${stem}.hlsl")
    set(common "${CMAKE_CURRENT_SOURCE_DIR}/shaders/etch_common.hlsli")
    set(header "${CMAKE_CURRENT_BINARY_DIR}/wgsl/${name}_wgsl.h")
    add_custom_command(OUTPUT "${header}"
        COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${file}" "-DOUTPUT=${header}" "-DNAME=g_${name}_wgsl"
            "-DHLSL=${hlsl}" "-DCOMMON=${common}"
            -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/embed_wgsl.cmake"
        DEPENDS "${file}" "${hlsl}" "${common}" "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/embed_wgsl.cmake"
        VERBATIM)
    target_sources(${target} PRIVATE "${header}")
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/wgsl")
endfunction()
