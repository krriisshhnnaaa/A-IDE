cmake_minimum_required(VERSION 3.20)
project(ced LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(CURL REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(SDL2 REQUIRED)
find_package(OpenGL REQUIRED)

include(FetchContent)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.8
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(imgui)

add_library(context_core STATIC
    src/ConfigManager.cpp
    src/GeminiClient.cpp
    src/OutputParser.cpp
    src/ContextGenerator.cpp
)
target_include_directories(context_core PUBLIC include)
target_link_libraries(context_core PUBLIC CURL::libcurl nlohmann_json::nlohmann_json)
target_compile_options(context_core PRIVATE -Wall -Wextra -Wpedantic)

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

add_library(imgui_sdl2_gl3 STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl2.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../context/ImGuiColorTextEdit/TextEditor.cpp
)
target_include_directories(imgui_sdl2_gl3 PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
    ${CMAKE_CURRENT_SOURCE_DIR}/../context/ImGuiColorTextEdit
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(imgui_sdl2_gl3 PUBLIC ${SDL2_LIBRARIES} OpenGL::GL)

add_executable(ced
    src/main.cpp
    src/PosixTerminal.cpp
)
target_link_libraries(ced PRIVATE editor_core context_core)
target_compile_options(ced PRIVATE -Wall -Wextra -Wpedantic)

add_executable(ced_ide
    src/ide_main.cpp
    src/IdeApp.cpp
)
target_link_libraries(ced_ide PRIVATE context_core imgui_sdl2_gl3)
target_compile_options(ced_ide PRIVATE -Wall -Wextra -Wpedantic)

enable_testing()
find_package(GTest REQUIRED)
add_executable(editor_tests
    tests/BufferTest.cpp
    tests/SyntaxTest.cpp
    tests/EditorTest.cpp
    tests/ContextGenTest.cpp
)
target_link_libraries(editor_tests PRIVATE editor_core context_core GTest::gtest_main)
target_compile_options(editor_tests PRIVATE -Wall -Wextra -Wpedantic)
include(GoogleTest)
gtest_discover_tests(editor_tests)
