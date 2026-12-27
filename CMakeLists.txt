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
add_executable(stream_hh_eval evaluation/main.cpp evaluation/eval_metrics.cpp)
target_link_libraries(stream_hh_eval PRIVATE stream_hh)
add_executable(stream_hh_generate evaluation/generate.cpp)
set(project_targets stream_hh stream_hh_demo stream_hh_eval stream_hh_generate)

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
    add_executable(stream_hh_eval_tests tests/test_eval_metrics.cpp evaluation/eval_metrics.cpp)
    target_include_directories(stream_hh_eval_tests PRIVATE evaluation)
    add_test(NAME eval_metrics COMMAND stream_hh_eval_tests)
    add_test(NAME eval_smoke COMMAND stream_hh_eval --mode accuracy
        --input "${CMAKE_CURRENT_SOURCE_DIR}/examples/eval_tiny.txt"
        --output "${CMAKE_CURRENT_BINARY_DIR}/eval_smoke.csv" --k 2)
    set_tests_properties(eval_smoke PROPERTIES
        PASS_REGULAR_EXPRESSION "pogodaka 2 od 2.*CSV: red dopisan"
    )
    add_test(NAME eval_speed_smoke COMMAND stream_hh_eval --mode speed
        --input "${CMAKE_CURRENT_SOURCE_DIR}/examples/eval_tiny.txt"
        --output "${CMAKE_CURRENT_BINARY_DIR}/eval_speed_smoke.csv" --k 2 --repeats 3)
    set_tests_properties(eval_speed_smoke PROPERTIES
        PASS_REGULAR_EXPRESSION "ponavljanja=3.*CSV: red dopisan"
    )
    add_test(NAME generate_smoke COMMAND stream_hh_generate
        --output "${CMAKE_CURRENT_BINARY_DIR}/generate_smoke.txt"
        --length 1000 --keys 5 --order heavy_first)
    set_tests_properties(generate_smoke PROPERTIES
        PASS_REGULAR_EXPRESSION "najcescih kljuceva: 100\\.00 %.*Tok upisan"
    )
    list(APPEND project_targets stream_hh_tests stream_hh_cms_tests
         stream_hh_heavy_hitters_tests stream_hh_eval_tests)
endif()

foreach(target IN LISTS project_targets)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
