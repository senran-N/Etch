cmake_minimum_required(VERSION 3.24)

# First build a C object from a released source tree. In a second build
# directory, link that same object without a C compiler or the old headers.
if (ETCH_RELEASED_OBJECT)
    project(EtchReleasedObjectLink LANGUAGES CXX)
    if (NOT IS_ABSOLUTE "${ETCH_RELEASED_OBJECT}" OR NOT EXISTS "${ETCH_RELEASED_OBJECT}")
        message(FATAL_ERROR "ETCH_RELEASED_OBJECT must point to the compiled .o/.obj")
    endif ()
    find_package(Etch CONFIG REQUIRED)
    add_executable(released_consumer "${ETCH_RELEASED_OBJECT}")
    set_target_properties(released_consumer PROPERTIES LINKER_LANGUAGE CXX)
    target_link_libraries(released_consumer PRIVATE Etch::etch)
    if (WIN32)
        add_custom_command(TARGET released_consumer POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E $<IF:$<BOOL:$<TARGET_RUNTIME_DLLS:released_consumer>>,copy_if_different,true>
                    $<TARGET_RUNTIME_DLLS:released_consumer> $<TARGET_FILE_DIR:released_consumer>
            COMMAND_EXPAND_LISTS VERBATIM)
    endif ()
    enable_testing()
    add_test(NAME released_c_object COMMAND released_consumer)
    set_tests_properties(released_c_object PROPERTIES ENVIRONMENT
        "SDL_GPU_DRIVER=etch_cpu_abi_check;SDL_VIDEODRIVER=dummy")
else ()
    project(EtchReleasedObjectCompile LANGUAGES C)
    if (NOT EXISTS "${ETCH_RELEASED_SOURCE_DIR}/include/etch/etch_c.h" OR
        NOT EXISTS "${ETCH_RELEASED_SOURCE_DIR}/tests/consumer_smoke/main_c.c")
        message(FATAL_ERROR "Provide ETCH_RELEASED_SOURCE_DIR with the old C header and consumer source")
    endif ()
    add_library(released_object OBJECT "${ETCH_RELEASED_SOURCE_DIR}/tests/consumer_smoke/main_c.c")
    target_include_directories(released_object PRIVATE "${ETCH_RELEASED_SOURCE_DIR}/include")
    set_target_properties(released_object PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    add_custom_target(snapshot ALL
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_OBJECTS:released_object>
                "${CMAKE_CURRENT_BINARY_DIR}/released_consumer${CMAKE_C_OUTPUT_EXTENSION}"
        DEPENDS released_object VERBATIM)
endif ()
