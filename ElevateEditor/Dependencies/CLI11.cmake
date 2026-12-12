include(FetchContent)

FetchContent_Declare(
    CLI11
    GIT_REPOSITORY https://github.com/CLIUtils/CLI11.git
    GIT_TAG        v2.5.0
)

FetchContent_MakeAvailable(CLI11)

if(TARGET CLI11)
    set_target_properties(CLI11 PROPERTIES
        FOLDER "Dependencies"
    )
endif()