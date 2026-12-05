<p align="center">
  <img src="./Assets/Logo/logo-png.png" width="100%" alt="Elevate Logo" />
  <br/>
  <img src="./Assets/Preview/elevate.gif" width="100%" alt="Elevate Demo" />
</p>

# Web Build Demo

Editor and Runtime emscripten builds are automatically deployed on the gh-pages branch. Here is a list of deployed projects :

| Project  | Configuration  | Link                                                                               |
| :------- | :------------- | :--------------------------------------------------------------------------------- |
| Launcher | Release        | [Launcher](https://justinfiset.github.io/Elevate-Engine/runtime/Elevate-Launcher/) |
| Sandbox  | Release        | [Sandbox](https://justinfiset.github.io/Elevate-Engine/runtime/Sandbox/)           |
| Sandbox  | Editor_Release | [Sandbox Editor](https://justinfiset.github.io/Elevate-Engine/editor/Sandbox/)     |

# Project Setup and Usage Guide

## Requirements

- CMake 3.28 or newer
- Ninja 1.11 or newer
- A C++20 compiler with native module scanning:
  - Clang 16 or newer
  - GCC 15 or newer
  - MSVC 14.34 or newer
  - Emscripten with `emscan-deps`

## Download the Project

```cmd
git clone --recurse-submodules https://github.com/justinfiset/Elevate-Engine
cd Elevate-Engine
```

If the repository was cloned without submodules:

```cmd
git submodule update --init --recursive
```

## Configure and Build

CMake Presets configure Ninja Multi-Config builds for every supported platform.

### Windows / MSVC

```cmd
cmake --preset windows-msvc -DEE_ENABLE_WWISE=OFF
cmake --build Build/windows-msvc --config Editor_Debug
ctest --test-dir Build/windows-msvc -C Editor_Debug --output-on-failure
```

### Visual Studio 2022

The Visual Studio 2022 generator is a supported local development path:

```cmd
cmake --preset visual-studio-2022 -DEE_ENABLE_WWISE=OFF
```

Open `Build/visual-studio-2022/ElevateEngine.sln` and build the `Sandbox` startup project.

`visual-studio-2026` is also available when Visual Studio 2026 is installed. That preset requires CMake 4.2 or newer:

```cmd
cmake --preset visual-studio-2026 -DEE_ENABLE_WWISE=OFF
```

Both Visual Studio presets also create a `Web` subfolder inside each user project's solution folder (for example, `User Projects/Sandbox/Web`) with one-click `<Project>_WebRun` targets, such as `Sandbox_WebRun`. Building that target runs the existing Ninja `web` preset and starts `emrun` in its own console window from `Build/bin/<Configuration>-emscripten-wasm32/<Project>/` on `http://localhost:6931/`. Close that console or press Ctrl+C in it to stop the server. The configuration selected in the Visual Studio toolbar is forwarded to the web build; `EE_WEB_CONFIG` is only a fallback and defaults to `Editor_Debug`. Set the `EMSDK` environment variable before configuring the solution, or pass `-DEE_EMSDK_ROOT=<emsdk root>`. If Ninja is not on `PATH`, pass `-DEE_NINJA_EXECUTABLE=<path to ninja.exe>`. Build the target explicitly from Solution Explorer; it is not checked in Configuration Manager by default. These targets are wrappers because the Visual Studio generator cannot use the Emscripten toolchain directly.

CI uses the Ninja Multi-Config presets and explicitly selects `cl.exe` for the Windows jobs.

### VS Code

For VS Code with CMake Tools and the Microsoft C/C++ extension, use the Ninja preset:

```cmd
cmake --preset windows-msvc -DEE_ENABLE_WWISE=OFF
```

CMake writes `Build/windows-msvc/compile_commands.json` during configure. CMake Tools can feed its IntelliSense configuration directly from the CMake project, so a compilation database is not strictly required for that setup.

If you use clangd, point it at the generated database:

```json
{
  "clangd.arguments": [
    "--compile-commands-dir=${workspaceFolder}/Build/windows-msvc"
  ]
}
```

The Visual Studio generator does not emit `compile_commands.json`; CMake only supports that with Makefile and Ninja generators.

### Linux / Clang

```bash
cmake --preset linux-clang -DEE_ENABLE_WWISE=OFF
cmake --build Build/linux-clang --config Editor_Debug -j"$(nproc)"
ctest --test-dir Build/linux-clang -C Editor_Debug --output-on-failure
```

### Linux / GCC

```bash
cmake --preset linux-gcc -DEE_ENABLE_WWISE=OFF
cmake --build Build/linux-gcc --config Editor_Debug -j"$(nproc)"
ctest --test-dir Build/linux-gcc -C Editor_Debug --output-on-failure
```

### Web / Emscripten

Set up the [emsdk](https://emscripten.org/docs/getting_started/downloads.html) first, then:

```bash
cmake --preset web -DEE_ENABLE_WWISE=OFF
cmake --build Build/web --config Release
```

The preset uses the Emscripten toolchain directly, so `emcmake` is not required and can override the generated build system.

## Code Formatting

First-party C/C++ sources are formatted with `clang-format` using the rules in `.clang-format`. Vendored libraries and generated files are ignored through `.clang-format-ignore` and the formatter script.

Installing `clang-format` 19 is recommended; CI uses exactly `clang-format==19.1.5`:

```bash
python -m pip install clang-format==19.1.5
```

Formatting runs automatically before every build target. To format the whole tree manually, or to check it without changing files, use the CMake targets:

```bash
cmake --build Build/windows-msvc --target format
cmake --build Build/windows-msvc --target format-check
```

Automatic formatting during builds can be disabled with `-DEE_FORMAT_ON_BUILD=OFF`. If `clang-format` is not on `PATH` (the Visual Studio LLVM toolchain is also detected), pass its location with `-DEE_FORMAT_EXECUTABLE=<path to clang-format>`.

CI runs the same check, so run `format` before pushing if you built with automatic formatting disabled.

## Configurations

The available configurations are:

- `Editor_Debug`
- `Editor_Release`
- `Debug`
- `Release`
- `Dist`

Only `Editor_Debug` and `Editor_Release` compile the engine's `Editor/` sources. Runtime configurations exclude them; shared UI code such as `Elevate.Theme` stays available to runtime targets like the launcher.

Executables and libraries are written to:

```text
Build/bin/<Configuration>-<Platform>-<Architecture>/<Target>
```

For example:

```text
Build/bin/Editor_Debug-windows-x86_64/ElevateEngine-Tests/ElevateEngine-Tests.exe
```

## Wwise

Wwise integration is optional. It is enabled automatically when `WWISESDK` points to a valid SDK, or explicitly with:

```bash
cmake --preset linux-clang -DEE_ENABLE_WWISE=ON
```

Disable it with `-DEE_ENABLE_WWISE=OFF`. The validation commands above force it off so local builds match CI.

## Resources

Embedded resource modules are generated during CMake configuration. Run the `resourcegen` target to force regeneration:

```bash
cmake --build Build/linux-clang --target resourcegen
```

## Build Status

CI builds and tests every supported compiler: Clang and GCC on Linux, MSVC on Windows, and Emscripten for WebAssembly. The Windows CI job uses the MSVC toolchain with Ninja Multi-Config; the Visual Studio 2022 generator is supported for local development.

| Platform                                                                                                    | OS                          | Compiler              | Status                                                                                                                                                                                         |
| :---------------------------------------------------------------------------------------------------------- | :-------------------------- | :-------------------- | :--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| ![Windows](https://img.shields.io/badge/Windows-0078D4?style=flat&logo=windows&logoColor=white)             | `windows-2022`              | MSVC 14.44 / cl.exe (Ninja) | [![Windows Build](https://img.shields.io/github/actions/workflow/status/justinfiset/Elevate-Engine/build.yml?job=build-windows&label=)](https://github.com/justinfiset/Elevate-Engine/actions)   |
| ![Linux](https://img.shields.io/badge/Linux-FCC624?style=flat&logo=linux&logoColor=black)                   | `ubuntu-24.04`              | Clang 18 (Ninja)      | [![Linux Clang Build](https://github.com/justinfiset/Elevate-Engine/actions/workflows/build.yml/badge.svg?branch=main&job=build-linux&label=)](https://github.com/justinfiset/Elevate-Engine/actions) |
| ![Linux](https://img.shields.io/badge/Linux-FCC624?style=flat&logo=linux&logoColor=black)                   | `ubuntu-24.04`              | GCC 15 (Ninja)        | [![Linux GCC Build](https://github.com/justinfiset/Elevate-Engine/actions/workflows/build.yml/badge.svg?branch=main&job=build-linux&label=)](https://github.com/justinfiset/Elevate-Engine/actions) |
| ![WebAssembly](https://img.shields.io/badge/WebAssembly-654FF0?style=flat&logo=webassembly&logoColor=white) | `emscripten` (Windows Host) | Emscripten (Ninja)    | [![Web Build](https://img.shields.io/github/actions/workflow/status/justinfiset/Elevate-Engine/build.yml?job=build-web&label=)](https://github.com/justinfiset/Elevate-Engine/actions)             |

## Tests Report

[![Tests Report](https://img.shields.io/badge/Allure_Report-Tests-green?style=flat&logo=allure)](https://justinfiset.github.io/Elevate-Engine/tests/)
