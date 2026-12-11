add_executable(ProjectLightTests
    ${PROJECT_SOURCE_DIR}/editor/src/Assets/AssetFileOperations.cpp
    ${PROJECT_SOURCE_DIR}/editor/src/Camera/EditorCamera.cpp
    ${PROJECT_SOURCE_DIR}/editor/src/Camera/EditorCameraPersistence.cpp
    ${PROJECT_SOURCE_DIR}/editor/src/History/EditHistory.cpp
    ${PROJECT_SOURCE_DIR}/editor/src/History/EntityTarget.cpp
    ${PROJECT_SOURCE_DIR}/editor/src/Panels/ContentBrowserPanel.cpp
    ${PROJECT_SOURCE_DIR}/editor/src/Panels/HierarchyPanel.cpp
    ${PROJECT_SOURCE_DIR}/editor/src/Picking/EntityPickMap.cpp
    ${PROJECT_SOURCE_DIR}/editor/src/Picking/ViewportCoords.cpp
    ${PROJECT_SOURCE_DIR}/editor/src/UI/EditorMenuActions/EditorFileActions.cpp
    Core/AssetFileTypeTests.cpp
    Core/AssetRegistryTests.cpp
    Core/CameraTests.cpp
    Core/EnTTIntegrationTests.cpp
    Core/EngineTests.cpp
    Core/SmokeTest.cpp
    Core/FrameTimerTests.cpp
    Core/ImageLoaderTests.cpp
    Core/InputTests.cpp
    Core/MeshTests.cpp
    Core/ModelMatrixTests.cpp
    Core/PrimitiveGeometryTests.cpp
    Core/RayTests.cpp
    Core/SceneTests.cpp
    Core/SceneSerializerTests.cpp
    Core/ShaderFileTests.cpp
    Core/TimestepTests.cpp
    Core/UUIDTests.cpp
    Editor/AssetFileOperationsTests.cpp
    Editor/EditorCameraTests.cpp
    Editor/EditorCameraPersistenceTests.cpp
    Editor/EditorFileActionsTests.cpp
    Editor/ContentBrowserPanelTests.cpp
    Editor/EditHistoryTests.cpp
    Editor/DuplicateEntityEditTests.cpp
    Editor/EntityPickMapTests.cpp
    Editor/EntityTargetTests.cpp
    Editor/HierarchyPanelTests.cpp
    Editor/ViewportCoordsTests.cpp
)

target_include_directories(ProjectLightTests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/editor/include
        ${PROJECT_SOURCE_DIR}/third_party/stb
)

target_link_libraries(ProjectLightTests
    PRIVATE
        ProjectLightEngine
        GTest::gtest_main
        imgui
        nlohmann_json::nlohmann_json
)

include(GoogleTest)

gtest_discover_tests(ProjectLightTests)

option(PROJECTLIGHT_BUILD_OPENGL_TESTS "Build integration tests requiring OpenGL 4.6" OFF)

if(PROJECTLIGHT_BUILD_OPENGL_TESTS)
    add_executable(ProjectLightOpenGLTests
        ${PROJECT_SOURCE_DIR}/editor/src/Picking/EntityPickMap.cpp
        Renderer/FramebufferTests.cpp
        Renderer/Texture2DTests.cpp
    )

    target_include_directories(ProjectLightOpenGLTests PRIVATE
        ${PROJECT_SOURCE_DIR}/editor/include
    )

    target_compile_definitions(ProjectLightOpenGLTests PRIVATE
        PROJECTLIGHT_TEST_MESH_SHADER_DIR=\"${PROJECT_SOURCE_DIR}/editor/assets/shaders\"
    )

    target_link_libraries(ProjectLightOpenGLTests
        PRIVATE
            ProjectLightEngine
            GTest::gtest_main
            glad
            glfw
    )

    gtest_discover_tests(ProjectLightOpenGLTests
        TEST_PREFIX "OpenGL."
        PROPERTIES LABELS "opengl"
    )
endif()
