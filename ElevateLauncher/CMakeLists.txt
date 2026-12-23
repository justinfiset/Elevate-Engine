file(GLOB_RECURSE launcherSources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.inl"
)

add_executable(ElevateLauncher ${launcherSources})

ee_add_application(ElevateLauncher "${CMAKE_CURRENT_SOURCE_DIR}")