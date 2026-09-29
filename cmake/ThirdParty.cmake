include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

# ---------------------------------------------------------------------------
# glm - math library (header-only)
# ---------------------------------------------------------------------------
FetchContent_Declare(
    glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG        1.0.1
    GIT_SHALLOW    TRUE
)

# ---------------------------------------------------------------------------
# EnTT - ECS library (header-only)
# ---------------------------------------------------------------------------
FetchContent_Declare(
    EnTT
    GIT_REPOSITORY https://github.com/skypjack/entt.git
    GIT_TAG        v3.13.2
    GIT_SHALLOW    TRUE
)

# ---------------------------------------------------------------------------
# spdlog - logging
# ---------------------------------------------------------------------------
FetchContent_Declare(
    spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog.git
    GIT_TAG        v1.14.1
    GIT_SHALLOW    TRUE
)
set(SPDLOG_BUILD_EXAMPLE OFF CACHE BOOL "" FORCE)
set(SPDLOG_BUILD_TESTS OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(glm EnTT spdlog)

# ---------------------------------------------------------------------------
# GLFW - cross-platform window/input layer (Win32, Cocoa, X11/Wayland). Also creates the
# Vulkan surface for us on every platform, which is what lets the Vulkan backend run on macOS
# through MoltenVK.
# ---------------------------------------------------------------------------
FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG        3.4
    GIT_SHALLOW    TRUE
)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
# SHARED for the same reason as imgui below: both the engine and imgui's GLFW platform backend
# call into GLFW, and GLFW keeps its state (the _glfw struct) in a global - a static library
# would give each shared library its own uninitialized copy.
set(GLFW_LIBRARY_TYPE SHARED CACHE STRING "" FORCE)
FetchContent_MakeAvailable(glfw)

# ---------------------------------------------------------------------------
# Dear ImGui (docking branch) - no CMakeLists upstream, build our own target
# ---------------------------------------------------------------------------
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        docking
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(imgui)

# SHARED, not STATIC: both WireFrameEngine.dll and WireFrameEditor.exe call into ImGui, and
# ImGui keeps its context (GImGui) in a plain global/static variable. A static library would give
# each binary its own private copy of that global - CreateContext() in the engine DLL would leave
# the editor exe's copy null, crashing on the first ImGui call from editor code. One shared DLL
# means one instance of ImGui's globals for the whole process.
add_library(imgui SHARED
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
)
target_include_directories(imgui PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/misc/cpp
)
# IMGUI_API/IMGUI_IMPL_API control dllexport/dllimport: exported while compiling imgui's own
# sources (PRIVATE), imported for everyone linking against the imgui target (INTERFACE).
# Only needed on Windows - on macOS/Linux shared-library symbols are visible by default.
if(WIN32)
    target_compile_definitions(imgui PRIVATE "IMGUI_API=__declspec(dllexport)" "IMGUI_IMPL_API=__declspec(dllexport)")
    target_compile_definitions(imgui INTERFACE "IMGUI_API=__declspec(dllimport)" "IMGUI_IMPL_API=__declspec(dllimport)")
endif()

# GLFW platform backend on every OS (replaces the old imgui_impl_win32 backend).
target_sources(imgui PRIVATE ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui PUBLIC glfw)

if(WIREFRAME_ENABLE_D3D12)
    target_sources(imgui PRIVATE ${imgui_SOURCE_DIR}/backends/imgui_impl_dx12.cpp)
    # imgui is now a standalone DLL (see above), so it must resolve its own D3D12/DXGI symbols
    # rather than borrowing them from whichever binary links it.
    target_link_libraries(imgui PRIVATE d3d12.lib dxgi.lib)
endif()

if(WIREFRAME_ENABLE_VULKAN)
    find_package(Vulkan REQUIRED)
    target_sources(imgui PRIVATE ${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp)
    target_link_libraries(imgui PUBLIC Vulkan::Vulkan)
endif()

set(IMGUI_SOURCE_DIR ${imgui_SOURCE_DIR} CACHE PATH "" FORCE)

# ---------------------------------------------------------------------------
# Lua 5.4 - fetched as a plain source tarball (no upstream CMakeLists), we
# build the library target ourselves.
# ---------------------------------------------------------------------------
FetchContent_Declare(
    lua
    URL https://www.lua.org/ftp/lua-5.4.7.tar.gz
    GIT_SHALLOW TRUE
)
FetchContent_GetProperties(lua)
if(NOT lua_POPULATED)
    FetchContent_Populate(lua)
endif()

file(GLOB LUA_SOURCES ${lua_SOURCE_DIR}/src/*.c)
list(REMOVE_ITEM LUA_SOURCES ${lua_SOURCE_DIR}/src/lua.c ${lua_SOURCE_DIR}/src/luac.c)

add_library(lua STATIC ${LUA_SOURCES})
target_include_directories(lua PUBLIC ${lua_SOURCE_DIR}/src)
if(WIN32)
    target_compile_definitions(lua PRIVATE LUA_USE_WINDOWS)
elseif(APPLE)
    target_compile_definitions(lua PRIVATE LUA_USE_MACOSX)
endif()
set_target_properties(lua PROPERTIES LINKER_LANGUAGE C)

# ---------------------------------------------------------------------------
# sol2 - header-only C++/Lua binding
# ---------------------------------------------------------------------------
FetchContent_Declare(
    sol2
    GIT_REPOSITORY https://github.com/ThePhD/sol2.git
    GIT_TAG        v3.3.0
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(sol2)

# ---------------------------------------------------------------------------
# tinyobjloader - header-only OBJ mesh importer (single-header, stb-style
# TINYOBJLOADER_IMPLEMENTATION macro). Populated as source only, like Lua above,
# so we control the target ourselves instead of pulling in upstream's example targets.
# ---------------------------------------------------------------------------
FetchContent_Declare(
    tinyobjloader
    GIT_REPOSITORY https://github.com/tinyobjloader/tinyobjloader.git
    GIT_TAG        v2.0.0rc13
    GIT_SHALLOW    TRUE
)
FetchContent_GetProperties(tinyobjloader)
if(NOT tinyobjloader_POPULATED)
    FetchContent_Populate(tinyobjloader)
endif()

add_library(tinyobjloader INTERFACE)
target_include_directories(tinyobjloader INTERFACE ${tinyobjloader_SOURCE_DIR})
