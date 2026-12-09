# brodmabuf

[![CI](https://github.com/wlejon/brodmabuf/actions/workflows/ci.yml/badge.svg)](https://github.com/wlejon/brodmabuf/actions/workflows/ci.yml)
[![CodeQL](https://github.com/wlejon/brodmabuf/actions/workflows/codeql.yml/badge.svg)](https://github.com/wlejon/brodmabuf/actions/workflows/codeql.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

Standalone C++20 library for sharing GPU buffers between processes and graphics
APIs on Linux: DMA-BUF layouts, GBM allocation, Vulkan import/export, explicit
and implicit sync (`drm_syncobj`, `sync_file`), and KMS direct scanout. Every
handle is RAII and every fallible call returns `Result<T>`.

Part of the **[bro ecosystem](https://github.com/wlejon/bro/blob/main/docs/ecosystem.md)**,
alongside [brodisplays](https://github.com/wlejon/brodisplays) and
[brocompositor](https://github.com/wlejon/brocompositor).

## Platform Support & Modules

| Module | Linux | Windows & macOS |
| :--- | :--- | :--- |
| **Portable core (`types.h`, `formats.h`, `buffer.h`)** | Full support (`<drm_fourcc.h>`) | Full support (`drm_fourcc_compat.h`) |
| **Allocator (`allocator.h`)** | GBM-backed DMA-BUF allocation | Reports `StatusCode::Unsupported` honestly |
| **GPU & Kernel (`gbm.h`, `vulkan.h`, `sync.h`, `kms.h`)** | GBM, Vulkan `VkImage`, `drm_syncobj`/`sync_file`, KMS atomic scanout | Linux-only headers (`#error`) |

## Quick Start

```cpp
#include <brodmabuf/gbm.h>
#include <brodmabuf/vulkan.h>

auto gbm = brodmabuf::GbmDevice::open();          // /dev/dri/renderD128
if (!gbm.ok()) return fail(gbm.error_message());

auto bo = gbm.value()->create_buffer_with_modifiers(
    1920, 1080, DRM_FORMAT_ARGB8888, {DRM_FORMAT_MOD_LINEAR});
auto attrs = bo.value()->export_dmabuf();         // fds, strides, offsets, modifier

auto vk = brodmabuf::VulkanContext::create_headless();
auto image = vk.value()->import_dmabuf(attrs.value(), VK_IMAGE_USAGE_SAMPLED_BIT);
```

## Building

Requires CMake 3.24+ and a C++20 compiler. Windows and macOS need no external
Linux packages.

```bash
# Linux (Debian/Ubuntu; Arch: libdrm mesa vulkan-headers vulkan-icd-loader)
sudo apt install cmake ninja-build pkg-config libdrm-dev libgbm-dev libvulkan-dev \
    mesa-vulkan-drivers libgl1-mesa-dri
cmake -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --parallel 4
ctest --test-dir build-release --output-on-failure
```

```powershell
# Windows (MSVC 2022)
cmake -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

```bash
# macOS (Apple Clang 15+)
brew install cmake ninja
cmake -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --parallel 4
ctest --test-dir build-release --output-on-failure
```

### Consuming in CMake

```cmake
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/bro_deps.cmake)
bro_dependency(brodmabuf GITHUB wlejon/brodmabuf)
target_link_libraries(my_app PRIVATE brodmabuf::brodmabuf)
```

Options: `BRODMABUF_BUILD_TESTS` (default `ON` when top-level),
`BRODMABUF_COVERAGE` (default `OFF`).

Test device overrides: `BRODMABUF_DRM_DEVICE` (defaults to first accessible `/dev/dri/renderD*`, else `/dev/dri/card*`) and `BRODMABUF_KMS_DEVICE` (falls back to `BRODMABUF_DRM_DEVICE`, else first accessible `/dev/dri/card*`).

## Documentation

- [Architecture & Linux GPU Pipeline](docs/architecture.md) — platform matrix,
  full header tree, GBM/Vulkan/sync/KMS code examples, CMake discovery, test
  suite, environment variables, and CI emulation notes.

## License

[MIT](LICENSE)
