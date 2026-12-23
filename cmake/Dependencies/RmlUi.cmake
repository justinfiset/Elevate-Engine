set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(RMLUI_SAMPLES OFF CACHE BOOL "" FORCE)

add_subdirectory(
    "${VENDOR_DIR}/RmlUi"
    "${CMAKE_BINARY_DIR}/Vendor/RmlUi"
    EXCLUDE_FROM_ALL
)

if(EMSCRIPTEN)
    if(TARGET rmlui_core)
        target_compile_options(rmlui_core PRIVATE
            -pthread
            -matomics
            -mbulk-memory
        )
    endif()

    if(TARGET rmlui_debugger)
        target_compile_options(rmlui_debugger PRIVATE
            -pthread
            -matomics
            -mbulk-memory
        )
    endif()
endif()