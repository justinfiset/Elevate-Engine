function(ee_parse_eeproj projectDir nameOut soundOut waapiOut)
  file(READ "${projectDir}/.eeproj" content)
  string(JSON name GET "${content}" Name)
  string(JSON usesSound ERROR_VARIABLE soundError GET "${content}" UsesSoundEngine)
  string(JSON usesWaapi ERROR_VARIABLE waapiError GET "${content}" UsesWaapi)
  if(soundError)
    set(usesSound FALSE)
  endif()
  if(waapiError)
    set(usesWaapi FALSE)
  endif()
  set(${nameOut} "${name}" PARENT_SCOPE)
  set(${soundOut} "${usesSound}" PARENT_SCOPE)
  set(${waapiOut} "${usesWaapi}" PARENT_SCOPE)
endfunction()

function(ee_add_project target projectDir useSoundEngine useWaapi isTests projectName safeName)
  file(GLOB_RECURSE projectSources CONFIGURE_DEPENDS
    "${projectDir}/Source/*.cpp"
    "${projectDir}/Source/*.h"
    "${projectDir}/Source/*.inl"
    "${projectDir}/Source/*.vert"
    "${projectDir}/Source/*.frag"
  )

  ee_source_group_tree("${projectDir}/Source" "Source" ${projectSources})

  if(isTests)
      set(eeTargetFolder "Elevate/Tests")
  else()
      set(eeTargetFolder "User Projects/${projectName}")
  endif()

  add_executable(${target} ${projectSources})
  ee_common_settings(${target})

  # Reflected project types (components, objects, enums) are registered through
  # static initializers in the project sources. The standalone editor is a
  # different executable, so those initializers would otherwise never run when
  # it loads a project scene. Build the project sources into a static library
  # that the editor whole-archives. The entry source (the one defining
  # CreateApplication) is excluded: linking it would add a second main() and a
  # duplicate CreateApplication to the editor.
  if(NOT isTests)
    set(projectGameSources "")
    set(projectEntrySource "")
    foreach(projectSource IN LISTS projectSources)
      if(projectSource MATCHES "\\.cpp$")
        file(READ "${projectSource}" projectSourceContents)
        if(projectSourceContents MATCHES "CreateApplication")
          set(projectEntrySource "${projectSource}")
        else()
          list(APPEND projectGameSources "${projectSource}")
        endif()
      endif()
    endforeach()

    list(LENGTH projectGameSources projectGameSourceCount)
    if(projectEntrySource AND projectGameSourceCount GREATER 0)
      set(projectGameTarget "${target}_Game")
      add_library(${projectGameTarget} STATIC ${projectGameSources})
      ee_common_settings(${projectGameTarget})
      target_link_libraries(${projectGameTarget} PUBLIC ElevateEngine)
      target_include_directories(${projectGameTarget} PUBLIC
        "${projectDir}/Source"
      )
      set_target_properties(${projectGameTarget} PROPERTIES
        FOLDER "${eeTargetFolder}"
      )

      if(useSoundEngine AND ee_wwise_enabled)
        target_compile_definitions(${projectGameTarget} PRIVATE EE_USES_WWISE)
      else()
        target_compile_definitions(${projectGameTarget} PRIVATE EE_NO_SOUNDENGINE)
      endif()

      set_property(GLOBAL APPEND PROPERTY EE_PROJECT_GAME_LIBRARIES ${projectGameTarget})
    endif()
  endif()

  set_target_properties(${target} PROPERTIES
    WIN32_EXECUTABLE "$<$<CONFIG:Dist>:ON>"
    VS_DEBUGGER_WORKING_DIRECTORY "${projectDir}"
    DEBUGGER_WORKING_DIRECTORY "${projectDir}"
    FOLDER "${eeTargetFolder}"
  )

  target_link_libraries(${target} PRIVATE ElevateEngine)
  target_include_directories(${target} PRIVATE
    "${CMAKE_SOURCE_DIR}/ElevateEngine/Source"
    "${CMAKE_SOURCE_DIR}/ElevateEngine/Vendor/entt/src"
    "${CMAKE_SOURCE_DIR}/ElevateEngine/Vendor/ImGui"
    "${CMAKE_SOURCE_DIR}/ElevateEngine/Vendor/glm"
    "${CMAKE_SOURCE_DIR}/ElevateEngine/Vendor/spdlog/include"
  )

  if(WIN32)
    target_link_libraries(${target} PRIVATE ws2_32)
  elseif(NOT EMSCRIPTEN)
    target_link_libraries(${target} PRIVATE Xrandr Xinerama Xcursor Xi m)
  endif()

  if(useSoundEngine)
    if(ee_wwise_enabled)
      target_compile_definitions(${target} PRIVATE EE_USES_WWISE)
    else()
      message(FATAL_ERROR
        "Project '${projectName}' requests usesSoundEngine, but Wwise is disabled. "
        "Set EE_ENABLE_WWISE=ON with a valid WWISESDK, or disable usesSoundEngine in the .eeproj."
      )
    endif()
  else()
    target_compile_definitions(${target} PRIVATE EE_NO_SOUNDENGINE)
  endif()

  if(isTests)
    target_include_directories(${target} PRIVATE
      "${CMAKE_SOURCE_DIR}/ElevateTests/Vendor/_config_headers"
      "${CMAKE_SOURCE_DIR}/ElevateTests/Vendor/Catch2/src"
    )
    target_link_libraries(${target} PRIVATE Catch2::Catch2WithMain)
  endif()

  if(EMSCRIPTEN AND NOT isTests)
    include(Web)
    ee_web_link_settings(${target} "${projectDir}" TRUE)
    ee_web_generate_html("${projectName}" "${safeName}")
  endif()

  if(NOT isTests)
    ee_add_web_launch_target("${target}" "${projectName}" "${eeTargetFolder}")
  endif()
endfunction()

get_filename_component(
    EE_ROOT_DIR
    "${CMAKE_CURRENT_LIST_DIR}/.."
    ABSOLUTE
)

function(ee_add_engine_resources target)
    if(WIN32)
        set(APP_ICON_PATH
            "${EE_ROOT_DIR}/ElevateEngine/Resources/Engine/Elevate.ico"
        )

        configure_file(
            "${EE_ROOT_DIR}/ElevateEngine/Resources/Engine/Elevate.rc.in"
            "${CMAKE_CURRENT_BINARY_DIR}/Resources/${target}/Elevate.rc"
            @ONLY
        )

        target_sources(${target} PRIVATE
            "${CMAKE_CURRENT_BINARY_DIR}/Resources/${target}/Elevate.rc"
        )
    endif()
endfunction()

# Forces every object file of a static library into the link, so the static
# initializers that register reflected types are not discarded.
function(ee_link_whole_archive target library)
  if(MSVC)
    target_link_options(${target} PRIVATE "/WHOLEARCHIVE:$<TARGET_FILE:${library}>")
  elseif(APPLE)
    target_link_options(${target} PRIVATE "-Wl,-force_load,$<TARGET_FILE:${library}>")
  else()
    target_link_options(${target} PRIVATE
      "-Wl,--whole-archive" "$<TARGET_FILE:${library}>" "-Wl,--no-whole-archive"
    )
  endif()
endfunction()

function(ee_add_application target applicationDir)
    get_target_property(applicationSources ${target} SOURCES)

    ee_source_group_tree(
        "${applicationDir}/Source"
        "Source"
        ${applicationSources}
    )

    ee_common_settings(${target})
    target_link_libraries(${target} PRIVATE ElevateEngine)

    set_target_properties(${target} PROPERTIES
        FOLDER "Elevate/${target}"
        VS_DEBUGGER_WORKING_DIRECTORY "${applicationDir}"
    )

    if(EMSCRIPTEN)
        include(Web)
        ee_web_link_settings(${target} "${applicationDir}" TRUE)
        ee_web_generate_html("${target}" "${target}")
    endif()

    ee_add_web_launch_target(
        "${target}"
        "${target}"
        "Elevate/${target}"
    )

    ee_add_engine_resources(${target})
endfunction()