# brodmabuf — Agent Guide

## Role & API Surface
- **Role**: Standalone C++20 library for Linux DMA-BUF layouts, GBM allocation, Vulkan import/export, DRM sync (`drm_syncobj` / `sync_file` / implicit sync), and KMS atomic scanout. Compiles portable format/plane models and honest `Status::Unsupported` allocator stubs on Windows and macOS with zero Linux packages.
- **Namespace**: `brodmabuf` (headers under `include/brodmabuf/`).
- **JS API status**: C++-only — no `<name>_api` target or Bronze bindings.
- **Consumers**: `brovideo`, `bro`, and Linux graphics/compositor components.

## Build & Test
```bash
# Linux / macOS (Ninja)
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure

# Windows (MSVC / Visual Studio 2022)
cmake -B build
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```
- Linux device tests (`test_gbm`, `test_sync`, `test_vulkan`, `test_kms`) share ctest `RESOURCE_LOCK drm_device` and exit `77` (skipped) when hardware/kernel features (`vkms`, `udmabuf`, `drm_syncobj`) are unavailable.
- Device overrides: `BRODMABUF_DRM_DEVICE` (default `/dev/dri/renderD128`) and `BRODMABUF_KMS_DEVICE` (default `/dev/dri/card0`).

## CMake Targets & Options
- **Targets**: `brodmabuf` (alias `brodmabuf::brodmabuf`, static library).
- **Options**:
  - `BRODMABUF_BUILD_TESTS` (`ON` top-level / `OFF` embedded) — build ctest suite.
  - `BRODMABUF_COVERAGE` (`OFF`) — atomic gcov instrumentation (GCC/Clang, top-level only).

## Dependencies
- Zero sibling dependencies. Downstream repos resolve `brodmabuf` via `bro_dependency(brodmabuf GITHUB wlejon/brodmabuf)` (no git submodules).
- System (Linux only): `libdrm`, `gbm`, `Vulkan::Vulkan`, `Threads::Threads` (`PUBLIC`).
- Windows / macOS: zero external dependencies.

## Directory Map
- `include/brodmabuf/` — portable headers (`types.h`, `drm_fourcc_compat.h`, `formats.h`, `buffer.h`, `allocator.h`) and Linux-only headers (`gbm.h`, `vulkan.h`, `sync.h`, `kms.h`).
- `src/` — portable implementations, Linux backends (`gbm.cpp`, `sync.cpp`, `vulkan.cpp`, `kms.cpp`, `allocator.cpp`), and `src/unavailable/allocator.cpp` for non-Linux.
- `tests/` — portable tests, `test_fourcc_compat`, Linux DRM/GBM/Vulkan/sync/KMS tests, and `test_unavailable`.
- `docs/architecture.md` — platform matrix, usage examples, and CI/hardware notes.

## Invariants
- Keep every source and documentation file strictly under 1,000 lines; decompose oversized files.
- Edit any downstream consumers in their standalone sibling checkouts (`../brovideo`, `../bro`), never inside `_deps/<name>-src`.
- Keep `drm_fourcc_compat.h` strictly in sync with Linux `<drm_fourcc.h>` (verified by `test_fourcc_compat`).
- Every fallible call returns `Result<T>` and every handle is RAII (`UniqueFd`, etc.); non-Linux builds must report `Status::Unsupported` honestly with no mocks.
