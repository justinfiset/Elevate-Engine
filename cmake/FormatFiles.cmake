# Formats or checks every first-party C/C++ source file in the repository.
#
# This script is used by the "format" and "format-check" CMake targets and can
# also be run directly from CI:
#
#   cmake -DEE_FORMAT_CHECK=ON -P cmake/FormatFiles.cmake
#
# clang-format is looked up on PATH (and in the Visual Studio LLVM toolchain on
# Windows) unless EE_FORMAT_EXECUTABLE is provided.

cmake_minimum_required(VERSION 3.28)

get_filename_component(_ee_format_default_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

set(EE_FORMAT_SOURCE_ROOT "${_ee_format_default_root}" CACHE PATH "Root of the source tree to format")
set(EE_FORMAT_EXECUTABLE "" CACHE FILEPATH "Path to clang-format; discovered automatically when empty")
set(EE_FORMAT_STYLE "" CACHE FILEPATH "Path to the .clang-format file")
set(EE_FORMAT_CHECK OFF CACHE BOOL "Only check formatting and fail when files need changes")
set(EE_FORMAT_CACHE "" CACHE FILEPATH "Cache file used to skip files that have not changed")

if(NOT EE_FORMAT_STYLE)
  set(EE_FORMAT_STYLE "${EE_FORMAT_SOURCE_ROOT}/.clang-format")
endif()

get_filename_component(EE_FORMAT_SOURCE_ROOT "${EE_FORMAT_SOURCE_ROOT}" ABSOLUTE)
get_filename_component(EE_FORMAT_STYLE "${EE_FORMAT_STYLE}" ABSOLUTE)

if(NOT EXISTS "${EE_FORMAT_STYLE}")
  message(FATAL_ERROR "clang-format style file not found: ${EE_FORMAT_STYLE}")
endif()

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

if(NOT EE_FORMAT_EXECUTABLE OR NOT EXISTS "${EE_FORMAT_EXECUTABLE}")
  message(FATAL_ERROR
    "clang-format was not found. Install clang-format 19 (for example "
    "'python -m pip install clang-format==19.1.5') or pass "
    "-DEE_FORMAT_EXECUTABLE=<path to clang-format>.")
endif()

file(TO_CMAKE_PATH "${EE_FORMAT_STYLE}" _ee_format_style_cmake)

set(_ee_format_extensions c cc cpp cxx h hh hpp hxx inl ipp ixx m mm)
set(_ee_format_files "")

foreach(_ee_source_dir IN ITEMS
    "${EE_FORMAT_SOURCE_ROOT}/ElevateEngine/Source"
    "${EE_FORMAT_SOURCE_ROOT}/ElevateTests/Source")
  if(IS_DIRECTORY "${_ee_source_dir}")
    set(_ee_patterns "")
    foreach(_ee_extension IN LISTS _ee_format_extensions)
      list(APPEND _ee_patterns "${_ee_source_dir}/*.${_ee_extension}")
    endforeach()
    file(GLOB_RECURSE _ee_found LIST_DIRECTORIES false ${_ee_patterns})
    list(APPEND _ee_format_files ${_ee_found})
  endif()
endforeach()

file(GLOB _ee_project_dirs LIST_DIRECTORIES true "${EE_FORMAT_SOURCE_ROOT}/Projects/*")
foreach(_ee_project_dir IN LISTS _ee_project_dirs)
  set(_ee_source_dir "${_ee_project_dir}/Source")
  if(IS_DIRECTORY "${_ee_source_dir}")
    set(_ee_patterns "")
    foreach(_ee_extension IN LISTS _ee_format_extensions)
      list(APPEND _ee_patterns "${_ee_source_dir}/*.${_ee_extension}")
    endforeach()
    file(GLOB_RECURSE _ee_found LIST_DIRECTORIES false ${_ee_patterns})
    list(APPEND _ee_format_files ${_ee_found})
  endif()
endforeach()

# Keep vendored, generated and build output out even if it lives below a source
# root in the future. Match only the path below the source root so cloning the
# repository into a directory such as "C:/build/Elevate-Engine" does not exclude
# everything.
set(_ee_matching_files "")
foreach(_ee_file IN LISTS _ee_format_files)
  file(RELATIVE_PATH _ee_relative_file "${EE_FORMAT_SOURCE_ROOT}" "${_ee_file}")
  if(NOT _ee_relative_file MATCHES "(^|/)(Vendor|vendor|ThirdParty|third_party|External|external|Build|build|Docs|docs|Generated|generated|Ak)(/|$)")
    list(APPEND _ee_matching_files "${_ee_file}")
  endif()
endforeach()
set(_ee_format_files "${_ee_matching_files}")
list(REMOVE_DUPLICATES _ee_format_files)
list(SORT _ee_format_files)

list(LENGTH _ee_format_files _ee_format_file_count)
if(_ee_format_file_count EQUAL 0)
  message(STATUS "No first-party C/C++ files found under ${EE_FORMAT_SOURCE_ROOT}")
  return()
endif()

execute_process(
  COMMAND "${EE_FORMAT_EXECUTABLE}" --version
  OUTPUT_VARIABLE _ee_format_version
  ERROR_VARIABLE _ee_format_version_error
  RESULT_VARIABLE _ee_format_version_result
  OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT _ee_format_version_result EQUAL 0)
  message(FATAL_ERROR "Failed to run ${EE_FORMAT_EXECUTABLE}: ${_ee_format_version_error}")
endif()

file(SHA256 "${EE_FORMAT_STYLE}" _ee_format_style_hash)
string(SHA256 _ee_format_signature "${_ee_format_version}|${_ee_format_style_hash}|1")

set(_ee_previous_signature "")
set(_ee_previous_hashes "")
if(NOT EE_FORMAT_CHECK AND EE_FORMAT_CACHE AND EXISTS "${EE_FORMAT_CACHE}")
  file(STRINGS "${EE_FORMAT_CACHE}" _ee_cache_lines)
  if(_ee_cache_lines)
    list(GET _ee_cache_lines 0 _ee_previous_signature)
    list(REMOVE_AT _ee_cache_lines 0)
    set(_ee_previous_hashes ${_ee_cache_lines})
  endif()
endif()

set(_ee_signature_matches TRUE)
if(NOT _ee_previous_signature STREQUAL _ee_format_signature)
  set(_ee_signature_matches FALSE)
endif()

list(LENGTH _ee_previous_hashes _ee_previous_hash_count)
if(NOT _ee_format_file_count EQUAL _ee_previous_hash_count)
  set(_ee_signature_matches FALSE)
endif()

set(_ee_new_hashes "")
set(_ee_check_failures "")
set(_ee_written_files "")
set(_ee_index 0)

foreach(_ee_file IN LISTS _ee_format_files)
  file(SHA256 "${_ee_file}" _ee_content_hash)
  string(SHA256 _ee_file_hash "${_ee_file}|${_ee_content_hash}")
  list(APPEND _ee_new_hashes "${_ee_file_hash}")

  set(_ee_needs_check TRUE)
  if(_ee_signature_matches AND NOT EE_FORMAT_CHECK)
    list(GET _ee_previous_hashes ${_ee_index} _ee_previous_hash)
    if(_ee_file_hash STREQUAL _ee_previous_hash)
      set(_ee_needs_check FALSE)
    endif()
  endif()

  if(_ee_needs_check)
    execute_process(
      COMMAND "${EE_FORMAT_EXECUTABLE}" "--style=file:${_ee_format_style_cmake}" --dry-run --Werror "${_ee_file}"
      OUTPUT_VARIABLE _ee_dry_run_output
      ERROR_VARIABLE _ee_dry_run_error
      RESULT_VARIABLE _ee_dry_run_result)

    if(NOT _ee_dry_run_result EQUAL 0)
      if(EE_FORMAT_CHECK)
        list(APPEND _ee_check_failures "${_ee_file}")
      else()
        execute_process(
          COMMAND "${EE_FORMAT_EXECUTABLE}" "--style=file:${_ee_format_style_cmake}" -i "${_ee_file}"
          OUTPUT_VARIABLE _ee_format_output
          ERROR_VARIABLE _ee_format_error
          RESULT_VARIABLE _ee_format_result)
        if(NOT _ee_format_result EQUAL 0)
          message(FATAL_ERROR "clang-format failed for ${_ee_file}:\n${_ee_format_error}")
        endif()

        # --dry-run also fails for parse errors, so make sure the file is
        # actually clean after writing it.
        execute_process(
          COMMAND "${EE_FORMAT_EXECUTABLE}" "--style=file:${_ee_format_style_cmake}" --dry-run --Werror "${_ee_file}"
          OUTPUT_VARIABLE _ee_recheck_output
          ERROR_VARIABLE _ee_recheck_error
          RESULT_VARIABLE _ee_recheck_result)
        if(NOT _ee_recheck_result EQUAL 0)
          message(FATAL_ERROR "clang-format could not format ${_ee_file}:\n${_ee_recheck_error}")
        endif()

        list(APPEND _ee_written_files "${_ee_file}")

        file(SHA256 "${_ee_file}" _ee_content_hash)
        string(SHA256 _ee_file_hash "${_ee_file}|${_ee_content_hash}")
        list(POP_BACK _ee_new_hashes)
        list(APPEND _ee_new_hashes "${_ee_file_hash}")
      endif()
    endif()
  endif()

  math(EXPR _ee_index "${_ee_index} + 1")
endforeach()

if(EE_FORMAT_CHECK)
  if(_ee_check_failures)
    list(LENGTH _ee_check_failures _ee_failure_count)
    string(REPLACE ";" "\n  " _ee_failure_list "${_ee_check_failures}")
    message(FATAL_ERROR
      "${_ee_failure_count} of ${_ee_format_file_count} first-party C/C++ files are not formatted.\n"
      "Run the 'format' target (or the command below) and commit the result:\n"
      "  clang-format -i --style=file:${_ee_format_style_cmake} <file>\n\n"
      "Files:\n  ${_ee_failure_list}")
  endif()
  message(STATUS "All ${_ee_format_file_count} first-party C/C++ files are formatted.")
  return()
endif()

list(LENGTH _ee_written_files _ee_written_count)
if(_ee_written_count GREATER 0)
  message(STATUS "Formatted ${_ee_written_count} of ${_ee_format_file_count} first-party C/C++ files.")
else()
  message(STATUS "All ${_ee_format_file_count} first-party C/C++ files are already formatted.")
endif()

if(EE_FORMAT_CACHE)
  get_filename_component(_ee_cache_dir "${EE_FORMAT_CACHE}" DIRECTORY)
  file(MAKE_DIRECTORY "${_ee_cache_dir}")

  set(_ee_cache_content "${_ee_format_signature}\n")
  foreach(_ee_hash IN LISTS _ee_new_hashes)
    string(APPEND _ee_cache_content "${_ee_hash}\n")
  endforeach()
  file(WRITE "${EE_FORMAT_CACHE}" "${_ee_cache_content}")
endif()
