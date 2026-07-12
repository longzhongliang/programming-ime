cmake_minimum_required(VERSION 3.24)

project(CodeFirstPinyinIme LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(code_first_pinyin_core STATIC
    src/core/input_state.cpp
    src/core/intent_classifier.cpp
    src/core/pinyin_engine.cpp
)

target_include_directories(code_first_pinyin_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_options(code_first_pinyin_core
    PRIVATE
        $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive->
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>
)

add_executable(input_state_tests
    tests/core/input_state_tests.cpp
)

target_link_libraries(input_state_tests PRIVATE code_first_pinyin_core)

enable_testing()
add_test(NAME input_state_tests COMMAND input_state_tests)

add_executable(pinyin_engine_tests
    tests/core/pinyin_engine_tests.cpp
)

target_link_libraries(pinyin_engine_tests PRIVATE code_first_pinyin_core)

add_test(NAME pinyin_engine_tests COMMAND pinyin_engine_tests)
set_tests_properties(pinyin_engine_tests PROPERTIES
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)
