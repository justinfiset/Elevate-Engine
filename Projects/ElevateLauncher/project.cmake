set(launcherDir "${CMAKE_CURRENT_LIST_DIR}")

if(WIN32)
  enable_language(RC)

  set(launcherTarget "Elevate-Launcher")
  if(DEFINED safeName)
    set(launcherTarget "${safeName}")
  endif()

  if(NOT TARGET "${launcherTarget}")
    message(FATAL_ERROR "ElevateLauncher project.cmake expected target '${launcherTarget}' to exist")
  endif()

  set(launcherIcon "${launcherDir}/launcher.ico")
  file(TO_CMAKE_PATH "${launcherIcon}" launcherIcon)

  set(LAUNCHER_ICON_PATH "${launcherIcon}")
  set(generatedLauncherRc "${CMAKE_CURRENT_BINARY_DIR}/ElevateLauncher.rc")
  configure_file("${launcherDir}/launcher.rc.in" "${generatedLauncherRc}" @ONLY)

  target_sources(${launcherTarget} PRIVATE
    "${generatedLauncherRc}"
    "${launcherDir}/launcher.rc.in"
    "${launcherDir}/launcher.ico"
  )

  set_source_files_properties(
    "${launcherDir}/launcher.rc.in"
    "${launcherDir}/launcher.ico"
    PROPERTIES HEADER_FILE_ONLY TRUE
  )

  source_group("Resources" FILES
    "${generatedLauncherRc}"
    "${launcherDir}/launcher.rc.in"
    "${launcherDir}/launcher.ico"
  )
endif()
