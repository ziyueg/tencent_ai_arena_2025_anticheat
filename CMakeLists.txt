cmake_minimum_required(VERSION 3.10)
project(go2_anticheat)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_BUILD_TYPE Debug)

# Unitree SDK2
set(UNITREE_SDK_PATH "/home/unitree/unitree_sdk2" CACHE PATH "Path to Unitree SDK2")
if(NOT EXISTS "${UNITREE_SDK_PATH}")
    message(FATAL_ERROR "Unitree SDK2 not found at ${UNITREE_SDK_PATH}")
endif()

# nlohmann/json dependency
include(FetchContent)
FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.11.2/json.tar.xz
)
FetchContent_MakeAvailable(nlohmann_json)

# Source files
set(SOURCES
    main.cpp
)

# Executable
add_executable(go2_anticheat ${SOURCES})

# Include directories
target_include_directories(go2_anticheat PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${UNITREE_SDK_PATH}/include
    /usr/local/include
    /usr/local/include/ddscxx
    /home/unitree/tencent_ai_arena_anticheat/go2_judge_core/include
)

# Link directories
target_link_directories(go2_anticheat PRIVATE 
    ${UNITREE_SDK_PATH}/lib
    /usr/local/lib
)

# Link libraries
target_link_libraries(go2_anticheat
    unitree_sdk2
    ddscxx
    ddsc
    pthread
    nlohmann_json::nlohmann_json
)

# Install target
install(TARGETS go2_anticheat DESTINATION bin)

# Print configuration
message(STATUS "Build configuration:")
message(STATUS "  Unitree SDK path: ${UNITREE_SDK_PATH}")
message(STATUS "  C++ standard: ${CMAKE_CXX_STANDARD}")
