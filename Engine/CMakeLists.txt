set(ENGINE_CORE_SOURCES
    Src/Core/Log.cpp
    Src/Core/Application.cpp
    Src/Platform/Win32/Win32Window.cpp
    Src/Platform/Win32/Win32Input.cpp
    Src/RHI/RHIFactory.cpp
    Src/Scene/Scene.cpp
    Src/Scene/Entity.cpp
    Src/Scripting/LuaScriptEngine.cpp
    Src/Renderer/Mesh.cpp
)

if(WIREFRAME_ENABLE_D3D12)
    file(GLOB ENGINE_D3D12_SOURCES Src/RHI/D3D12/*.cpp)
    list(APPEND ENGINE_CORE_SOURCES ${ENGINE_D3D12_SOURCES})
endif()

if(WIREFRAME_ENABLE_VULKAN)
    file(GLOB ENGINE_VULKAN_SOURCES Src/RHI/Vulkan/*.cpp)
    list(APPEND ENGINE_CORE_SOURCES ${ENGINE_VULKAN_SOURCES})
endif()

add_library(WireFrameEngine SHARED ${ENGINE_CORE_SOURCES})
add_library(WireFrame::Engine ALIAS WireFrameEngine)

target_include_directories(WireFrameEngine
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/Include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Src
)

target_compile_definitions(WireFrameEngine
    PRIVATE
        WF_ENGINE_EXPORTS
    PUBLIC
        $<$<CONFIG:Debug>:WF_DEBUG>
        # D3D12/Vulkan both expect NDC depth in [0,1]; GLM defaults to OpenGL's [-1,1] otherwise.
        GLM_FORCE_DEPTH_ZERO_TO_ONE
)

if(WIREFRAME_ENABLE_D3D12)
    target_compile_definitions(WireFrameEngine PUBLIC WIREFRAME_ENABLE_D3D12)
    target_link_libraries(WireFrameEngine PRIVATE d3d12.lib dxgi.lib d3dcompiler.lib dxguid.lib)
endif()

if(WIREFRAME_ENABLE_VULKAN)
    find_package(Vulkan REQUIRED)
    target_compile_definitions(WireFrameEngine PUBLIC WIREFRAME_ENABLE_VULKAN)
    target_link_libraries(WireFrameEngine PRIVATE Vulkan::Vulkan)

    # Offline-compile the Vulkan (GLSL) shaders to SPIR-V at build time via glslc from the Vulkan SDK.
    # Compiled into a fixed (non-per-config) intermediate dir, then copied next to the actual
    # executable below - CMAKE_RUNTIME_OUTPUT_DIRECTORY isn't per-config-aware under multi-config
    # generators (Visual Studio), but $<TARGET_FILE_DIR:...} is.
    include(${CMAKE_SOURCE_DIR}/cmake/CompileShaders.cmake)
    wireframe_compile_glsl_shaders(
        SOURCE_DIR ${CMAKE_SOURCE_DIR}/Assets/Shaders/GLSL
        OUTPUT_DIR ${CMAKE_BINARY_DIR}/GeneratedShaders/GLSL
        TARGET_NAME WireFrameShaders
    )
    add_dependencies(WireFrameEngine WireFrameShaders)

    add_custom_command(TARGET WireFrameEngine POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_BINARY_DIR}/GeneratedShaders/GLSL
            $<TARGET_FILE_DIR:WireFrameEngine>/Assets/Shaders/GLSL
    )
endif()

target_link_libraries(WireFrameEngine
    PUBLIC
        glm::glm
        EnTT::EnTT
        spdlog::spdlog
        sol2::sol2
        lua
    PRIVATE
        imgui
        tinyobjloader
)

target_link_libraries(WireFrameEngine PRIVATE user32.lib gdi32.lib)

set_target_properties(WireFrameEngine PROPERTIES
    RUNTIME_OUTPUT_NAME "WireFrameEngine"
)

# Copy the engine's default HLSL shaders next to the executables so runtime D3DCompileFromFile
# can find them without embedding absolute source-tree paths.
add_custom_command(TARGET WireFrameEngine POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/Assets/Shaders/HLSL
        $<TARGET_FILE_DIR:WireFrameEngine>/Assets/Shaders/HLSL
)

# Copy sample mesh assets (OBJ files loaded via Mesh::LoadFromFile) next to the executables.
add_custom_command(TARGET WireFrameEngine POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/Assets/Models
        $<TARGET_FILE_DIR:WireFrameEngine>/Assets/Models
)
