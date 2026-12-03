add_executable(ProjectLightEditor
    src/main.cpp
    src/EditorApplication.cpp
    src/Camera/EditorCamera.cpp
    src/Camera/EditorCameraPersistence.cpp
    src/History/EditHistory.cpp
    src/Renderer/GridRenderer.cpp
    src/Panels/HierarchyPanel.cpp
    src/Panels/InspectorPanel.cpp
    src/Panels/PerformancePanel.cpp
    src/Panels/ViewportPanel.cpp
    src/Picking/EntityPickMap.cpp
    src/Widgets/CameraOrientationWidget.cpp
    src/Picking/ViewportCoords.cpp
    src/History/EntityTarget.cpp
)

target_include_directories(ProjectLightEditor
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(ProjectLightEditor
    PRIVATE
        ProjectLightEngine
        imgui
        imguizmo
)

target_compile_definitions(ProjectLightEditor PRIVATE
    PROJECTLIGHT_EDITOR_SHADER_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/assets/shaders\"
)