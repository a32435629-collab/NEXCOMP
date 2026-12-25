cmake_minimum_required(VERSION 3.24)
project(NEXCOMP VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SQLite3 REQUIRED)

add_executable(nexcomp
    src/main.cpp
    src/core/cli.cpp
    src/core/knowledge_base.cpp
    src/core/reasoning.cpp
    src/net/http_client.cpp
    src/research/html_extractor.cpp
    src/research/msvc_research.cpp
    src/msvc/compatibility.cpp
    src/msvc/toolchain_scanner.cpp
)
target_include_directories(nexcomp PRIVATE include)
target_link_libraries(nexcomp PRIVATE SQLite::SQLite3)

if(WIN32)
    target_link_libraries(nexcomp PRIVATE winhttp version)
    target_compile_definitions(nexcomp PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

if(MSVC)
    target_compile_options(nexcomp PRIVATE /W4 /permissive- /EHsc /utf-8)
else()
    target_compile_options(nexcomp PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()
add_test(NAME nexcomp_version COMMAND nexcomp --version)

add_executable(nexcomp_msvc_tests
    tests/cpp/test_msvc_compatibility.cpp
    src/msvc/compatibility.cpp
)
target_include_directories(nexcomp_msvc_tests PRIVATE include)
add_test(NAME nexcomp_msvc_compatibility COMMAND nexcomp_msvc_tests)

add_executable(nexcomp_reasoning_tests
    tests/cpp/test_reasoning.cpp
    src/core/reasoning.cpp
    src/core/knowledge_base.cpp
)
target_include_directories(nexcomp_reasoning_tests PRIVATE include)
target_link_libraries(nexcomp_reasoning_tests PRIVATE SQLite::SQLite3)
add_test(NAME nexcomp_reasoning COMMAND nexcomp_reasoning_tests)

add_executable(nexcomp_toolchain_tests
    tests/cpp/test_toolchain_scanner.cpp
    src/msvc/toolchain_scanner.cpp
)
target_include_directories(nexcomp_toolchain_tests PRIVATE include)
if(WIN32)
    target_link_libraries(nexcomp_toolchain_tests PRIVATE version)
endif()
add_test(NAME nexcomp_toolchain_scanner COMMAND nexcomp_toolchain_tests)

install(TARGETS nexcomp RUNTIME DESTINATION bin)
