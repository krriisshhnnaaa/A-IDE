cmake_minimum_required(VERSION 3.20)
project(ced LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(editor_core STATIC
    src/Buffer.cpp
    src/UndoStack.cpp
    src/Syntax.cpp
    src/Input.cpp
    src/Renderer.cpp
    src/Editor.cpp
)
target_include_directories(editor_core PUBLIC include)
target_compile_options(editor_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(ced
    src/main.cpp
    src/PosixTerminal.cpp
)
target_link_libraries(ced PRIVATE editor_core)
target_compile_options(ced PRIVATE -Wall -Wextra -Wpedantic)

enable_testing()
find_package(GTest REQUIRED)
add_executable(editor_tests
    tests/BufferTest.cpp
    tests/SyntaxTest.cpp
    tests/EditorTest.cpp
)
target_link_libraries(editor_tests PRIVATE editor_core GTest::gtest_main)
target_compile_options(editor_tests PRIVATE -Wall -Wextra -Wpedantic)
include(GoogleTest)
gtest_discover_tests(editor_tests)
