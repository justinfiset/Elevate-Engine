set(VENDOR_DIR "${CMAKE_SOURCE_DIR}/ElevateEngine/Vendor")

include("${CMAKE_CURRENT_LIST_DIR}/Dependencies/VendorHeaders.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/Dependencies/GLFW.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/Dependencies/ImGui.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/Dependencies/Jolt.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/Dependencies/Assimp.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/Dependencies/FreeType.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/Dependencies/RmlUi.cmake")

foreach(target IN ITEMS GLFW ImGui Jolt assimp freetype rmlui_core)
  if(TARGET ${target})
    ee_target_folder(${target} "Dependencies")
  endif()
endforeach()

if(EE_CI_SCCACHE)
  # Only vendored C/C++ code is wrapped. Module interface units are excluded
  # because their BMIs are not safe to reuse through a compiler launcher.
  foreach(target IN ITEMS GLFW ImGui Jolt assimp freetype rmlui_core)
    if(TARGET ${target})
      set_target_properties(${target} PROPERTIES
        C_COMPILER_LAUNCHER sccache
        CXX_COMPILER_LAUNCHER sccache
      )
    endif()
  endforeach()
endif()

if(NOT TARGET Freetype::Freetype)
  message(FATAL_ERROR "FreeType target was not created")
endif()

if(NOT TARGET rmlui_core)
  message(FATAL_ERROR "RmlUi Core target was not created")
endif()
