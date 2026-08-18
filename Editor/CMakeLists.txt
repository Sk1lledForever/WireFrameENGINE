file(GLOB EDITOR_PANEL_SOURCES Src/Panels/*.cpp)

add_executable(WireFrameEditor
    Src/main.cpp
    Src/EditorApp.cpp
    Src/EditorCamera.cpp
    ${EDITOR_PANEL_SOURCES}
)

target_include_directories(WireFrameEditor PRIVATE Src)

target_link_libraries(WireFrameEditor
    PRIVATE
        WireFrame::Engine
        imgui
)

if(WIREFRAME_ENABLE_D3D12)
    target_compile_definitions(WireFrameEditor PRIVATE WIREFRAME_ENABLE_D3D12)
endif()
if(WIREFRAME_ENABLE_VULKAN)
    target_compile_definitions(WireFrameEditor PRIVATE WIREFRAME_ENABLE_VULKAN)
endif()

# Ship the engine's default assets/scripts next to the editor exe.
add_custom_command(TARGET WireFrameEditor POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/Editor/Assets
        $<TARGET_FILE_DIR:WireFrameEditor>/Assets
)
