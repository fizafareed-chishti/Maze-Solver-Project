cmake_minimum_required(VERSION 3.16)
project(MazeSolver VERSION 1.0 LANGUAGES CXX)

# Use C++17 across the entire project
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Export compile_commands.json for VS Code IntelliSense
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Fetch raylib automatically on the first configure (no manual install needed)
include(FetchContent)
set(FETCHCONTENT_QUIET FALSE)

# Build raylib as a static library without its bundled examples/games
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 5.5
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(raylib)

# Project source files (keep GUI and algorithm code cleanly separated)
add_executable(MazeSolver
    src/main.cpp
    src/Maze.cpp
    src/Algorithms.cpp
    src/MazeGenerator.cpp
    src/Gui.cpp
)

target_include_directories(MazeSolver PRIVATE src)
target_link_libraries(MazeSolver PRIVATE raylib)

# Enable helpful compiler warnings
if (MSVC)
    target_compile_options(MazeSolver PRIVATE /W4)
else()
    target_compile_options(MazeSolver PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Platform-specific system libraries required by raylib
if (APPLE)
    target_link_libraries(MazeSolver PRIVATE
        "-framework IOKit"
        "-framework Cocoa"
        "-framework OpenGL"
    )
elseif (UNIX)
    target_link_libraries(MazeSolver PRIVATE m pthread dl rt X11)
endif()

# Copy mazes/ and fonts/ next to the built executable so runtime loading
# works cleanly regardless of how VS Code launches the app.
add_custom_command(TARGET MazeSolver POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/mazes"
        "$<TARGET_FILE_DIR:MazeSolver>/mazes"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/fonts"
        "$<TARGET_FILE_DIR:MazeSolver>/fonts"
    COMMENT "Copying mazes/ and fonts/ next to MazeSolver executable"
)
