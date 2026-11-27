add_executable(ProjectLightEditor
    src/main.cpp
    src/EditorApplication.cpp
    src/Camera/EditorCamera.cpp
    src/Camera/EditorCameraPersistence.cpp
    src/Panels/InspectorPanel.cpp
    src/Panels/ViewportPanel.cpp
    src/Renderer/GridRenderer.cpp
    src/Widgets/CameraOrientationWidget.cpp
    src/Panels/PerformancePanel.cpp
    src/Panels/HierarchyPanel.cpp
    src/History/TransformHistory.cpp
)

target_include_directories(ProjectLightEditor
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(ProjectLightEditor
    PRIVATE
        ProjectLightEngine
        imgui
)

target_compile_definitions(ProjectLightEditor PRIVATE
    PROJECTLIGHT_EDITOR_SHADER_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/assets/shaders\"
)