#documentation #build #cmake

# Build Locally Guide

This guide explains how to build Card Collection Manager 3 on Windows and Linux, how dependencies are resolved, and how to run tests locally. For architecture orientation, see [Intro For New Developers](intro-to-new-developers.md).

**Quick Setup:** run CMake configure, build, launch `ccm3`, then run `ctest` from the same build directory.

## Build Model

The project uses CMake and builds one desktop executable:

- executable target: `ccm` (output binary: `ccm3` / `ccm3.exe`)
- language standard: C++20
- layered targets: `ccm_core` (logic), `ccm_ui` (Qt Widgets), `ccm` (composition root)

## Dependency Model

Dependencies are managed with CMake `FetchContent` in `cmake/Dependencies.cmake`.

Pinned versions:

- `nlohmann/json` `v3.11.3`
- `libcpr/cpr` `1.10.5`
- `doctest` `v2.4.11` (only when tests are enabled)
- Qt Widgets and Svg `6.5+` (not fetched; `find_package` when `CCM_BUILD_APP=ON`, linked dynamically)

On first configure, CMake downloads sources. On first full build, curl builds locally. Later builds reuse cached dependencies under `build/_deps`. Qt must already be installed (MSYS2 UCRT64: `mingw-w64-ucrt-x86_64-qt6-base` and `mingw-w64-ucrt-x86_64-qt6-svg`).

## Desktop app vs tests only

`CCM_BUILD_APP` defaults to `ON` and requires Qt 6.5+. Pass `-DCCM_BUILD_APP=OFF` to configure and test `ccm_core` on a machine without Qt.

## Prerequisites

### Windows

Recommended: Clang + Ninja

- LLVM/Clang 14+ on `PATH`
- CMake 3.22+
- Ninja on `PATH`

Verified fallback: MSYS2 UCRT64 + MinGW-w64 GCC

- MSYS2 UCRT64 toolchain (`gcc`, `cmake`, `make` or `ninja`)
- CMake 3.22+

MSVC is intentionally not supported.

### Linux

- CMake 3.22+
- Clang or GCC with C++20 support
- Ninja recommended
- Qt 6.5+ Widgets and Svg development packages (Ubuntu 24.04 apt is too old; CI installs Qt 6.8 with `scripts/ci_install_qt_linux.sh`)

## Build Commands

Run from repository root.

### Windows (Clang + Ninja)

```powershell
cmake -S . -B build -G Ninja
cmake --build build --parallel
.\build\bin\ccm3.exe
```

### Windows (MinGW Makefiles)

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
.\build\bin\ccm3.exe
```

### Linux (Ninja)

```bash
cmake -S . -B build -G Ninja
cmake --build build --parallel
./build/bin/ccm3
```

## Build Options

- `CCM_BUILD_APP` (default `ON`): build the Qt desktop app. `OFF` builds the library and tests only.
- `CCM_BUILD_TESTS` (default `ON`): build `ccm_core_tests`.
- `CMAKE_BUILD_TYPE` (commonly `Release`): standard CMake build type.
- `CCM_APP_VERSION` (default `${PROJECT_VERSION} (localbuild)`): app version string shown in About dialog.

Example for faster local iteration:
```bash
cmake -S . -B build -DCCM_BUILD_APP=OFF -DCCM_BUILD_TESTS=ON
cmake --build build
```

## Run Tests Locally

From repository root:
```bash
cmake -S . -B build -DCCM_BUILD_TESTS=ON
cmake --build build --target ccm_core_tests
ctest --test-dir build --output-on-failure
```

Automated tests primarily cover `core/` and infrastructure adapters. UI testing is currently manual.

## Runtime Notes

### Windows Runtime DLLs

`cpr` builds as shared, so `build/bin` contains runtime DLLs (for example `libcpr.dll`, `libcurl.dll`, `libzlib.dll`) next to `ccm3.exe`.

For MinGW/MSYS2 builds, the `ccm` POST_BUILD step also copies `libstdc++-6.dll`, `libgcc_s_seh-1.dll`, and `libwinpthread-1.dll` from the compiler’s `bin/` next to `ccm3.exe`. That keeps Explorer / IDE launches on the same UCRT runtime used to build (avoids “Entry Point Not Found” / `__emutls_v._ZSt11__once_call` against `libcpr.dll` when a different `libstdc++` is on `PATH`).

## Troubleshooting

- **First build is slow:** expected on a cold curl fetch/build. Qt itself is not compiled from source.
- **`Permission denied` while linking `ccm3.exe`:** the app is still running; close it and rebuild.
- **Generator mismatch:** reuse the same generator for a build directory or create a new build directory.
- **Windows CI/local shell mismatch:** in CI jobs using `shell: msys2 {0}`, ensure MSYS2 setup runs before shell commands.

## Related Docs

- [CI/CD Guide](ci-cd-guide.md)
- [Versioning Guide](versioning.md)
- [Adding a new game to Card Collection Manager](adding-a-new-game.md)
