include_guard(GLOBAL)

option(EE_FORMAT_ON_BUILD "Format first-party C/C++ sources before every build" ON)
set(EE_FORMAT_EXECUTABLE "" CACHE FILEPATH "Path to clang-format; discovered automatically when empty")

set(_EE_FORMAT_FILES_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/FormatFiles.cmake")

if(NOT EE_FORMAT_EXECUTABLE)
  set(_ee_format_hints "")
  if(WIN32)
    file(GLOB _ee_vs_clang_formats
      "$ENV{ProgramFiles}/Microsoft Visual Studio/*/*/VC/Tools/Llvm/x64/bin/clang-format.exe"
      "$ENV{ProgramFiles}/Microsoft Visual Studio/*/*/VC/Tools/Llvm/bin/clang-format.exe"
      "$ENV{ProgramW6432}/Microsoft Visual Studio/*/*/VC/Tools/Llvm/x64/bin/clang-format.exe"
    )
    foreach(_ee_candidate IN LISTS _ee_vs_clang_formats)
      get_filename_component(_ee_candidate_dir "${_ee_candidate}" DIRECTORY)
      list(APPEND _ee_format_hints "${_ee_candidate_dir}")
    endforeach()
  endif()

  find_program(_ee_format_discovered
    NAMES clang-format-19 clang-format clang-format-20 clang-format-18 clang-format-17 clang-format-16 clang-format-15
    HINTS ${_ee_format_hints}
  )
  if(_ee_format_discovered)
    set(EE_FORMAT_EXECUTABLE "${_ee_format_discovered}" CACHE FILEPATH "Path to clang-format" FORCE)
  endif()
endif()

if(NOT EE_FORMAT_EXECUTABLE)
  message(WARNING
    "clang-format was not found, so the 'format' target is disabled. Install clang-format 19 "
    "(for example 'python -m pip install clang-format==19.1.5') or configure with "
    "-DEE_FORMAT_EXECUTABLE=<path to clang-format>.")
endif()

function(ee_add_format_targets)
  if(NOT EE_FORMAT_EXECUTABLE OR TARGET format)
    return()
  endif()

  add_custom_target(format
    COMMAND "${CMAKE_COMMAND}"
      "-DEE_FORMAT_EXECUTABLE=${EE_FORMAT_EXECUTABLE}"
      "-DEE_FORMAT_SOURCE_ROOT=${CMAKE_SOURCE_DIR}"
      "-DEE_FORMAT_STYLE=${CMAKE_SOURCE_DIR}/.clang-format"
      "-DEE_FORMAT_CACHE=${CMAKE_BINARY_DIR}/format-cache.txt"
      -P "${_EE_FORMAT_FILES_SCRIPT}"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    COMMENT "Formatting first-party C/C++ sources"
    VERBATIM)

  add_custom_target(format-check
    COMMAND "${CMAKE_COMMAND}"
      "-DEE_FORMAT_EXECUTABLE=${EE_FORMAT_EXECUTABLE}"
      "-DEE_FORMAT_SOURCE_ROOT=${CMAKE_SOURCE_DIR}"
      "-DEE_FORMAT_STYLE=${CMAKE_SOURCE_DIR}/.clang-format"
      "-DEE_FORMAT_CHECK=ON"
      -P "${_EE_FORMAT_FILES_SCRIPT}"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    COMMENT "Checking first-party C/C++ formatting"
    VERBATIM)

  set_target_properties(format format-check PROPERTIES FOLDER "CMakePredefinedTargets")
endfunction()
