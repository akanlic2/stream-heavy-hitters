cmake_minimum_required(VERSION 3.20)
project(stream_heavy_hitters LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(stream_hh STATIC
    src/universal_hash.cpp
    src/count_min_sketch.cpp
    src/heavy_hitters.cpp
)
target_include_directories(stream_hh PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(stream_hh PUBLIC cxx_std_20)

add_executable(stream_hh_demo app/main.cpp)
target_link_libraries(stream_hh_demo PRIVATE stream_hh)
set(project_targets stream_hh stream_hh_demo)

include(CTest)
if(BUILD_TESTING)
    add_test(NAME demo_smoke COMMAND stream_hh_demo)
    set_tests_properties(demo_smoke PROPERTIES
        PASS_REGULAR_EXPRESSION "stream-heavy-hitters: interaktivni Top-K"
    )
    add_executable(stream_hh_tests tests/test_universal_hash.cpp)
    target_link_libraries(stream_hh_tests PRIVATE stream_hh)
    add_test(NAME universal_hash COMMAND stream_hh_tests)
    add_executable(stream_hh_cms_tests tests/test_count_min_sketch.cpp)
    target_link_libraries(stream_hh_cms_tests PRIVATE stream_hh)
    add_test(NAME count_min_sketch COMMAND stream_hh_cms_tests)
    add_executable(stream_hh_heavy_hitters_tests tests/test_heavy_hitters.cpp)
    target_link_libraries(stream_hh_heavy_hitters_tests PRIVATE stream_hh)
    add_test(NAME heavy_hitters COMMAND stream_hh_heavy_hitters_tests)
    list(APPEND project_targets stream_hh_tests stream_hh_cms_tests
         stream_hh_heavy_hitters_tests)
endif()

foreach(target IN LISTS project_targets)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
