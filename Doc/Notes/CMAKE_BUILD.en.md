# MXPF Build System with CMake

This document explains how the project configures and builds the library across platforms using `CMakeLists.txt` and `CMakePresets.json`.

## Requirements

- CMake 3.21 or newer.
- C and C++ compilers supported by CMake; the project uses C++17.
- Ninja for the default Unix presets.
- Tooling for the target platform when cross-compiling:
  - Android: Android NDK and the `ANDROID_NDK_HOME` environment variable.
  - WebAssembly: Emscripten SDK and the `EMSDK` environment variable.
  - iOS/macOS: Xcode and Apple developer tools.
  - Windows: Visual Studio 2022 for the `windows-x64` preset.

List the available presets with:

```sh
cmake --list-presets
```

## What `CMakeLists.txt` does

1. **Initializes the project:** Defines the project as `MXPF`, version `0.1.0`, with C and C++ enabled. On Apple platforms, it also enables Objective-C and Objective-C++.
2. **Detects the target platform:** Selects an internal platform value:

   | System | Platform value |
   | --- | --- |
   | Emscripten | `website` |
   | Android | `android` |
   | Apple | `darwin` |
   | Windows | `windows` |
   | Unix/Linux | `unixlike` |

   This value selects platform sources from `src/<platform>/`, in addition to shared sources in `src/core/`.
3. **Defines build options:** `MXPF_BUILD_STATIC` and `MXPF_BUILD_SHARED` control the library types; `MXPF_BUILD_TESTS` controls tests; and `MXPF_BUILD_EXAMPLES` controls examples. At least one library type must be enabled. Tests default to ON when MXPF is the top-level project, while examples default to OFF.
4. **Configures compilation:** Requires C++17, disables compiler extensions, and enables position-independent code (PIC). It uses `/W4` with MSVC and `-Wall -Wextra -Wpedantic` with other compilers.
5. **Creates library targets:** Creates `MXPF_static` and/or `MXPF_shared` according to the options. The targets have aliases `MXPF::static` and `MXPF::shared`; `MXPF::MXPF` aliases the static target when enabled, otherwise the shared target.
6. **Adds tests and examples:** Adds `tests/` or `examples/` only when the corresponding option is enabled and that directory contains a `CMakeLists.txt`.
7. **Defines installation rules:** Installs the library targets and `include/` files when MXPF is configured as the top-level project.

If no source files are found, CMake creates an empty temporary placeholder and emits a warning. This lets configuration continue, but does not produce a functional library.

## `CMakePresets.json`

The presets define generators, build directories, and CMake options:

- `base` is a hidden shared preset using `Ninja Multi-Config`; build files go to `build/<preset-name>`. It enables tests and disables examples.
- `cross-base` inherits from `base` and disables tests; the iOS, Android, and WebAssembly presets inherit from it.
- `windows-x64` uses Visual Studio 2022 with the x64 architecture.
- `unix` targets Linux and BSD.
- `darwin-macos` builds a universal macOS binary for `arm64` and `x86_64`, with a `12.0` deployment target.
- `darwin-ios` uses Xcode and `arm64`, with an iOS `15.0` deployment target.
- The three Android presets target `arm64-v8a`, `armeabi-v7a`, or `x86_64`; they use Android API 24 and `c++_shared`.
- `web-wasm` uses the Emscripten toolchain file.
- Build presets select `Debug` or `Release` for their corresponding configure preset. Test presets are provided for Windows, Unix, and macOS.

Presets restricted to a host system (such as Windows, macOS, and Unix) are available only when their condition matches. Android or Web configuration may require the environment variable above to locate its toolchain file.

## Building with presets

Examples for the relevant host systems:

```sh
# Linux or BSD
cmake --preset unix
cmake --build --preset unix-debug
ctest --preset unix-test

# Windows
cmake --preset windows-x64
cmake --build --preset windows-x64-debug
ctest --preset windows-x64-test

# macOS
cmake --preset darwin-macos
cmake --build --preset darwin-macos-debug
ctest --preset darwin-macos-test
```

For a Release build, use the corresponding build preset ending in `release` instead of `debug`. Test presets show output for failed tests. `noTestsAction: ignore` means that having no registered tests is not treated as an error.

Example cross-compilation:

```sh
cmake --preset android-arm64
cmake --build --preset android-arm64-release
```

Additional options can be passed during configuration, for example to disable the shared library:

```sh
cmake --preset unix -DMXPF_BUILD_SHARED=OFF
```

## Building without presets

Configure manually with a CMake generator available on your machine:

```sh
cmake -S . -B build
cmake --build build
```

For a Release build with a multi-configuration generator:

```sh
cmake --build build --config Release
```

## Important notes

- Unix sources are selected from `src/unixlike/`, but the platform-library condition in `CMakeLists.txt` checks for the value `unix`. The platform value in this project is `unixlike`, so the current condition does not add `Threads::Threads` or `${CMAKE_DL_LIBS}` on Unix/Linux. Change the condition to `unixlike` if those libraries are required.
- `base` and `cross-base` select `Ninja Multi-Config`, while Windows and iOS override the generator with Visual Studio and Xcode, respectively.
- When MXPF is added to another project, the install rules in the final section are skipped because they are conditional on MXPF being the top-level project.
