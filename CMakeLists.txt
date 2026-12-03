cmake_minimum_required(VERSION 3.16)

project(safepkg VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

FetchContent_Declare(
    cpr
    GIT_REPOSITORY https://github.com/libcpr/cpr.git
    GIT_TAG 1.11.2
)

FetchContent_MakeAvailable(cpr)

add_executable(safepkg
    src/main.cpp
    src/cli/CommandParser.cpp
    src/installer/PackageInstaller.cpp
    src/utils/HttpClient.cpp
)

target_include_directories(safepkg PRIVATE
    src
    src/cli
    src/installer
    src/utils
)

target_link_libraries(safepkg PRIVATE cpr::cpr)