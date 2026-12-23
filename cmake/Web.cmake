function(ee_web_link_settings target projectDir isEditorCapable)
  target_compile_options(${target} PRIVATE
    "--use-port=contrib.glfw3"
  )

  # Wwise's AudioWorklet shares the Wasm memory with the audio thread. Growing
  # that memory invalidates the worklet's views and makes Wwise report
  # "Hardware audio subsystem stopped responding", followed by stale audio
  # context handle assertions. Keep a fixed heap for Wwise Web builds.
  if(ee_wwise_enabled)
    set(webAllowMemoryGrowth 0)
  else()
    set(webAllowMemoryGrowth 1)
  endif()

  target_link_options(${target} PRIVATE
    "SHELL:-pthread -matomics -mbulk-memory"
    "SHELL:-s STACK_SIZE=5MB"
    "SHELL:-s PTHREAD_POOL_SIZE=24"
    "SHELL:--use-port=contrib.glfw3"
    "SHELL:-s FULL_ES3=1"
    "SHELL:-s ASSERTIONS=1"
    # "SHELL:-s EMULATE_FUNCTION_POINTER_CASTS=1"
    "SHELL:-s NO_EXIT_RUNTIME=1"
    "SHELL:-s DISABLE_DEPRECATED_FIND_EVENT_TARGET_BEHAVIOR=1"
    "SHELL:-s EXPORTED_RUNTIME_METHODS=['FS','wasmTable','ccall','cwrap']"
    "SHELL:-s ALLOW_MEMORY_GROWTH=${webAllowMemoryGrowth}"
    "SHELL:-s GROWABLE_ARRAYBUFFERS=0"
    "SHELL:-s INITIAL_MEMORY=512MB"
    "SHELL:-s FORCE_FILESYSTEM=1"
    "SHELL:-s ERROR_ON_UNDEFINED_SYMBOLS=1"
    "SHELL:-qext"
    "SHELL:-s AUDIO_WORKLET=1"
    "SHELL:-s WASM_WORKERS=1"
    "SHELL:-Wl,--export-dynamic"
  )

  set(engineResources "${CMAKE_SOURCE_DIR}/ElevateEngine/Resources/Engine")
  set(engineWebResources "${CMAKE_SOURCE_DIR}/ElevateEngine/Resources/Web")
  set(editorResources "${CMAKE_SOURCE_DIR}/ElevateEngine/Resources/Editor")
  set(projectContent "${projectDir}/Content")
  set(projectConfig "${projectDir}/app.config")

  # The Web layout must be committed. A project may provide its own
  # imgui.web.ini; otherwise the engine default is used. The native
  # user-specific imgui.ini is intentionally not used by Web builds.
  set(projectWebIni "${projectDir}/imgui.web.ini")
  set(defaultWebIni "${engineWebResources}/imgui.ini")
  if(EXISTS "${projectWebIni}")
    set(webIni "${projectWebIni}")
  elseif(EXISTS "${defaultWebIni}")
    set(webIni "${defaultWebIni}")
  else()
    set(webIni "")
  endif()

  set(preloadPairs "${engineResources}|/Engine")

  # A project can ship web.preload.txt to list only the Content files needed
  # by the Web build. Paths are relative to Content/. Without that file the
  # entire Content directory is preloaded, which is convenient but expensive.
  set(projectWebPreloadList "${projectDir}/web.preload.txt")
  if(EXISTS "${projectWebPreloadList}")
    file(STRINGS "${projectWebPreloadList}" webPreloadEntries ENCODING UTF-8)
    foreach(entry IN LISTS webPreloadEntries)
      string(STRIP "${entry}" entry)
      string(REPLACE "\\" "/" entry "${entry}")
      if(entry STREQUAL "" OR entry MATCHES "^[;#]")
        continue()
      endif()
      if(IS_ABSOLUTE "${entry}" OR entry MATCHES "^\\.\\.")
        message(WARNING "Ignoring invalid Web preload entry '${entry}' in ${projectWebPreloadList}")
        continue()
      endif()
      string(REGEX REPLACE "/+$" "" mountEntry "${entry}")
      set(sourcePath "${projectContent}/${entry}")
      if(EXISTS "${sourcePath}")
        list(APPEND preloadPairs "${sourcePath}|/Content/${mountEntry}")
      else()
        message(WARNING "Web preload entry not found: ${sourcePath}")
      endif()
    endforeach()
  elseif(EXISTS "${projectContent}")
    list(APPEND preloadPairs "${projectContent}|/Content")
  endif()

  list(APPEND preloadPairs
    "${projectConfig}|/app.config"
    "${webIni}|/imgui.ini"
  )

  # Each preload must stay in a single SHELL: group. CMake deduplicates
  # repeated bare "--preload-file" entries, which turns later paths into
  # linker inputs instead of Emscripten preload arguments.
  foreach(pair IN LISTS preloadPairs)
    string(REPLACE "|" ";" pair "${pair}")
    list(GET pair 0 sourcePath)
    list(GET pair 1 mountPath)
    if(EXISTS "${sourcePath}")
      target_link_options(${target} PRIVATE "SHELL:--preload-file ${sourcePath}@${mountPath}")
    endif()
  endforeach()

  if(isEditorCapable AND EXISTS "${editorResources}")
    foreach(cfg Editor_Debug Editor_Release)
      target_link_options(${target} PRIVATE
        "SHELL:$<$<CONFIG:${cfg}>:--preload-file ${editorResources}@/Editor>"
      )
    endforeach()
  endif()
endfunction()

function(ee_web_generate_html projectName safeName)
  set(template "${CMAKE_SOURCE_DIR}/ElevateEngine/Web/Templates/index.template.html")
  set(assets "${CMAKE_SOURCE_DIR}/ElevateEngine/Web/Assets")
  file(READ "${template}" content)
  string(REPLACE "\${PROJECT_NAME}" "${projectName}" content "${content}")
  string(REPLACE "\${PROJECT_SAFE_NAME}" "${safeName}" content "${content}")

  foreach(cfg IN LISTS ELEVATE_CONFIGS)
    set(outputDir "${CMAKE_SOURCE_DIR}/Build/bin/${cfg}-${EE_PLATFORM_TAG}-${EE_ARCH_TAG}/${safeName}")
    file(MAKE_DIRECTORY "${outputDir}")
    file(WRITE "${outputDir}/index.html" "${content}")
    if(IS_DIRECTORY "${assets}")
      file(COPY "${assets}/" DESTINATION "${outputDir}")
    endif()
  endforeach()
endfunction()
