set(appDir "${CMAKE_CURRENT_LIST_DIR}")

if(WIN32)
  get_filename_component(appTarget "${appDir}" NAME)
  if(DEFINED safeName)
    set(appTarget "${safeName}")
  endif()

  if(NOT TARGET "${appTarget}")
    message(FATAL_ERROR "project.cmake expected target '${appTarget}' to exist")
  endif()

  set(appIconCandidates
    "${appDir}/app.ico"
    "${appDir}/icon.ico"
    "${appDir}/logo.ico"
  )

  set(appIcon "")
  foreach(candidate IN LISTS appIconCandidates)
    if(EXISTS "${candidate}")
      set(appIcon "${candidate}")
      break()
    endif()
  endforeach()

  if(appIcon AND EXISTS "${appDir}/app.rc.in")
    enable_language(RC)

    file(TO_CMAKE_PATH "${appIcon}" appIcon)
    set(APP_ICON_PATH "${appIcon}")

    set(generatedAppRc "${CMAKE_CURRENT_BINARY_DIR}/${appTarget}.rc")
    configure_file("${appDir}/app.rc.in" "${generatedAppRc}" @ONLY)

    target_sources("${appTarget}" PRIVATE
      "${generatedAppRc}"
      "${appDir}/app.rc.in"
      "${appIcon}"
    )

    set_source_files_properties(
      "${appDir}/app.rc.in"
      "${appIcon}"
      PROPERTIES HEADER_FILE_ONLY TRUE
    )

    source_group("Resources" FILES
      "${generatedAppRc}"
      "${appDir}/app.rc.in"
      "${appIcon}"
    )
  endif()
endif()
