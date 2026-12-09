cmake_minimum_required(VERSION 3.28)

project(GameEngine
    VERSION 0.1.0
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(PROJECTLIGHT_ENABLE_ASAN "Enable AddressSanitizer" OFF)

if(PROJECTLIGHT_ENABLE_ASAN)
    if(MSVC)
        add_compile_options(/fsanitize=address)
    else()
        add_compile_options(
            -fsanitize=address
            -fno-omit-frame-pointer
        )

        add_link_options(
            -fsanitize=address
        )
    endif()
endif()

# GLFW configuration
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

# Third-party dependencies
add_subdirectory(third_party/glfw)
target_compile_definitions(glfw INTERFACE GLFW_INCLUDE_NONE)

add_subdirectory(third_party/glm)
add_subdirectory(third_party/glad)
add_subdirectory(third_party)
add_subdirectory(third_party/entt)
add_subdirectory(third_party/nlohmann_json)

# Project targets
add_subdirectory(engine)
add_subdirectory(sandbox)
add_subdirectory(editor)

option(PROJECTLIGHT_BUILD_TESTS "Build ProjectLight tests" ON)

if(PROJECTLIGHT_BUILD_TESTS)
    enable_testing()

    add_subdirectory(third_party/googletest)
    add_subdirectory(tests)
endif()
