cmake_minimum_required(VERSION 3.20)
project(stream_heavy_hitters LANGUAGES CXX)

add_executable(stream_hh_demo app/main.cpp)
set_target_properties(stream_hh_demo PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS OFF
)

if(MSVC)
    target_compile_options(stream_hh_demo PRIVATE /W4 /permissive-)
else()
    target_compile_options(stream_hh_demo PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(CTest)
if(BUILD_TESTING)
    add_test(NAME demo_smoke COMMAND stream_hh_demo)
    set_tests_properties(demo_smoke PROPERTIES
        PASS_REGULAR_EXPRESSION "stream-heavy-hitters: build OK"
    )
endif()
