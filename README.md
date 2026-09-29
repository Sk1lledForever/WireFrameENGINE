# WireFrame Engine

Custom C++20 game engine + in-engine editor, with Direct3D 12 and Vulkan render backends,
EnTT ECS, Lua scripting (sol2) and a Dear ImGui docking editor. Windowing/input go through
GLFW, so the same code runs on Windows and macOS (Vulkan via MoltenVK).

| Platform | Backends                    |
|----------|-----------------------------|
| Windows  | Direct3D 12 (default), Vulkan |
| macOS    | Vulkan (through MoltenVK)   |

All third-party libraries are fetched automatically by CMake (FetchContent) on first configure.

## Windows

Requirements: Visual Studio 2022+ (C++ workload), CMake 3.24+, and the
[Vulkan SDK](https://vulkan.lunarg.com/sdk/home) if you want the Vulkan backend.

```bash
cmake -S . -B build-d3d12 -DWIREFRAME_ENABLE_VULKAN=OFF
cmake --build build-d3d12 --config Debug
build-d3d12/bin/Debug/WireFrameEditor.exe
```

Vulkan build: `-DWIREFRAME_ENABLE_D3D12=OFF`, then run the editor with `--vulkan`.

## macOS

Requirements:

- Xcode Command Line Tools: `xcode-select --install`
- CMake 3.24+ and Ninja: `brew install cmake ninja`
- The [Vulkan SDK for macOS](https://vulkan.lunarg.com/sdk/home#mac) (includes MoltenVK and `glslc`).
  During install, tick **System Global Installation** so the Vulkan loader finds MoltenVK
  without any environment setup.

```bash
cmake -S . -B build-mac -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build-mac
./build-mac/bin/WireFrameEditor
```

D3D12 is switched off automatically on macOS and the editor defaults to Vulkan.

If CMake can't find Vulkan, or the editor reports that no Vulkan device was found, source the
SDK's environment script first (adjust the version folder):

```bash
source ~/VulkanSDK/<version>/setup-env.sh
```
