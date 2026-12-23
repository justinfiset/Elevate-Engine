file(GLOB_RECURSE editorSources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.inl"
)

add_executable(ElevateEditor ${editorSources})

ee_add_application(ElevateEditor "${CMAKE_CURRENT_SOURCE_DIR}")

include("${CMAKE_CURRENT_SOURCE_DIR}/Dependencies/CLI11.cmake")

target_link_libraries(ElevateEditor PRIVATE
    CLI11::CLI11
)

ee_link_whole_archive(ElevateEditor ElevateEngine)