add_executable(ProjectLightTests
    ${PROJECT_SOURCE_DIR}/editor/src/Camera/EditorCamera.cpp
    ${PROJECT_SOURCE_DIR}/editor/src/Camera/EditorCameraPersistence.cpp
    ${PROJECT_SOURCE_DIR}/editor/src/History/TransformHistory.cpp
    Core/CameraTests.cpp
    Core/EnTTIntegrationTests.cpp
    Core/EngineTests.cpp
    Core/SmokeTest.cpp
    Core/FrameTimerTests.cpp
    Core/InputTests.cpp
    Core/MeshTests.cpp
    Core/ModelMatrixTests.cpp
    Core/PrimitiveGeometryTests.cpp
    Core/RayTests.cpp
    Core/SceneTests.cpp
    Core/ShaderFileTests.cpp
    Core/TimestepTests.cpp
    Core/UUIDTests.cpp
    Editor/EditorCameraTests.cpp
    Editor/EditorCameraPersistenceTests.cpp
    Editor/TransformHistoryTests.cpp
)

target_include_directories(ProjectLightTests
    PRIVATE
        ${PROJECT_SOURCE_DIR}/editor/include
)

target_link_libraries(ProjectLightTests
    PRIVATE
        ProjectLightEngine
        GTest::gtest_main
)

include(GoogleTest)

gtest_discover_tests(ProjectLightTests)
