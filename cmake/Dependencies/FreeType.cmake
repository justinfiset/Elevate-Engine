set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

add_subdirectory(
    "${VENDOR_DIR}/FreeType"
    "${CMAKE_BINARY_DIR}/Vendor/FreeType"
    EXCLUDE_FROM_ALL
)

if(NOT TARGET Freetype::Freetype)
    add_library(Freetype::Freetype ALIAS freetype)
endif()

if(EMSCRIPTEN)
    if(TARGET freetype)
        target_compile_options(freetype PRIVATE
            -pthread
            -matomics
            -mbulk-memory
        )
    endif()
endif()