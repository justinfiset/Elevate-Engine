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

  add_executable(${target} ${projectSources})
  ee_common_settings(${target})

  if(isTests)
      set(eeTargetFolder "Elevate/Tests")
  else()
      set(eeTargetFolder "User Projects/${projectName}")
  endif()

  set_target_properties(${target} PROPERTIES
    WIN32_EXECUTABLE "$<$<CONFIG:Dist>:ON>"
    VS_DEBUGGER_WORKING_DIRECTORY "${projectDir}"
    DEBUGGER_WORKING_DIRECTORY "${projectDir}"
    FOLDER "${eeTargetFolder}"
  )

  target_compile_definitions(${target} PRIVATE EE_NO_SOUNDENGINE)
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