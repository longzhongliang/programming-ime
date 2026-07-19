cmake_minimum_required(VERSION 3.24)

project(CodeFirstPinyinIme LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(code_first_pinyin_core STATIC
    src/core/candidate_paging.cpp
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
    src/tsf/candidate_window.cpp
    src/tsf/settings.cpp
)

target_include_directories(code_first_pinyin_tsf_ui
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(code_first_pinyin_tsf_ui PUBLIC ole32 oleaut32 shell32 user32 gdi32)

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

add_custom_command(TARGET code_first_pinyin_tsf POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E rm -f
        $<TARGET_FILE_DIR:code_first_pinyin_tsf>/pinyin_mvp.tsv
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_CURRENT_SOURCE_DIR}/assets/pinyin_open_source.tsv
        $<TARGET_FILE_DIR:code_first_pinyin_tsf>/pinyin_open_source.tsv
    COMMAND ${CMAKE_COMMAND} -E make_directory
        $<TARGET_FILE_DIR:code_first_pinyin_tsf>/third_party/rime-ice
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/rime-ice/LICENSE
        $<TARGET_FILE_DIR:code_first_pinyin_tsf>/third_party/rime-ice/LICENSE
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/rime-ice/SOURCE.md
        $<TARGET_FILE_DIR:code_first_pinyin_tsf>/third_party/rime-ice/SOURCE.md
    COMMAND ${CMAKE_COMMAND} -E make_directory
        $<TARGET_FILE_DIR:code_first_pinyin_tsf>/third_party/microsoft-sample-ime
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/microsoft-sample-ime/LICENSE
        $<TARGET_FILE_DIR:code_first_pinyin_tsf>/third_party/microsoft-sample-ime/LICENSE
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/microsoft-sample-ime/SOURCE.md
        $<TARGET_FILE_DIR:code_first_pinyin_tsf>/third_party/microsoft-sample-ime/SOURCE.md
)

add_executable(code_first_pinyin_register
    src/tools/profile_registration.cpp
)

target_include_directories(code_first_pinyin_register PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_link_libraries(code_first_pinyin_register PRIVATE ole32 advapi32)

target_compile_options(code_first_pinyin_register
    PRIVATE
        $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive->
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>
)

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

add_executable(candidate_paging_tests
    tests/core/candidate_paging_tests.cpp
)

target_link_libraries(candidate_paging_tests PRIVATE code_first_pinyin_core)

add_test(NAME candidate_paging_tests COMMAND candidate_paging_tests)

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

add_executable(candidate_window_tests
    tests/tsf/candidate_window_tests.cpp
)

target_link_libraries(candidate_window_tests PRIVATE code_first_pinyin_tsf_ui)

add_test(NAME candidate_window_tests COMMAND candidate_window_tests)

add_executable(candidate_window_demo WIN32
    tools/candidate_window_demo.cpp
)

target_link_libraries(candidate_window_demo PRIVATE code_first_pinyin_tsf_ui)

add_executable(tsf_com_activation_tests
    tests/tsf/com_activation_tests.cpp
)

target_include_directories(tsf_com_activation_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(tsf_com_activation_tests PRIVATE ole32)

add_test(NAME tsf_com_activation_tests
    COMMAND tsf_com_activation_tests $<TARGET_FILE:code_first_pinyin_tsf>
)
