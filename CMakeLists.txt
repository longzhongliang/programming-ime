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

add_library(code_first_pinyin_tsf_guard STATIC
    src/tsf/edit_session.cpp
)

target_include_directories(code_first_pinyin_tsf_guard
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(code_first_pinyin_tsf_guard PUBLIC ole32)

target_compile_options(code_first_pinyin_tsf_guard
    PRIVATE
        $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive->
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>
)

add_library(code_first_pinyin_tsf_ui STATIC
    src/tsf/candidate_ui.cpp
    src/tsf/settings.cpp
)

target_include_directories(code_first_pinyin_tsf_ui
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(code_first_pinyin_tsf_ui PUBLIC ole32 oleaut32 shell32)

target_compile_options(code_first_pinyin_tsf_ui
    PRIVATE
        $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive->
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>
)

add_library(code_first_pinyin_tsf SHARED
    src/tsf/text_service.cpp
    src/tsf/class_factory.cpp
)

target_link_libraries(code_first_pinyin_tsf
    PRIVATE
        code_first_pinyin_core
        code_first_pinyin_tsf_guard
        code_first_pinyin_tsf_ui
        ole32
)

target_include_directories(code_first_pinyin_tsf PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_compile_definitions(code_first_pinyin_tsf PRIVATE UNICODE _UNICODE)

target_compile_options(code_first_pinyin_tsf
    PRIVATE
        $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive->
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>
)

set_target_properties(code_first_pinyin_tsf PROPERTIES OUTPUT_NAME "CodeFirstPinyinIme")

if(MSVC)
    target_link_options(code_first_pinyin_tsf PRIVATE
        "/EXPORT:DllGetClassObject"
        "/EXPORT:DllCanUnloadNow"
    )
endif()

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

add_executable(guarded_replacement_tests
    tests/tsf/guarded_replacement_tests.cpp
)

target_link_libraries(guarded_replacement_tests PRIVATE code_first_pinyin_tsf_guard)

add_test(NAME guarded_replacement_tests COMMAND guarded_replacement_tests)

add_executable(candidate_ui_tests
    tests/tsf/candidate_ui_tests.cpp
)

target_link_libraries(candidate_ui_tests PRIVATE code_first_pinyin_tsf_ui)

add_test(NAME candidate_ui_tests COMMAND candidate_ui_tests)
