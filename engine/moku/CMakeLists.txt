find_package(Threads REQUIRED)

# Core library (board, evaluation, search, transposition table)
add_library(moku_core STATIC
    game/tools/algebraic_to_index.cpp
    game/board.cpp
    eval/evaluation.cpp
    search/minimax.cpp
    tt/transposition_table.cpp
)
add_library(moku::core ALIAS moku_core)

target_include_directories(moku_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

# The version from the VERSION file is passed as a compile definition, so config.hpp can use
# MOKU_VERSION directly. PUBLIC makes it available to every target that includes config.hpp.
target_compile_definitions(moku_core PUBLIC MOKU_VERSION="${MOKU_VERSION}")
target_compile_features(moku_core PUBLIC cxx_std_17)
target_link_libraries(moku_core PUBLIC Threads::Threads)

# PIC is required because the static library is linked into the pymoku shared module.
set_target_properties(moku_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

moku_enable_warnings(moku_core)

# Protocol engines (needed by executables and tests)
if(MOKU_BUILD_ENGINE OR MOKU_BUILD_TESTS)
    add_library(moku_gomocup_engine STATIC engine/gomocup_protocol/gomocup_engine.cpp)
    target_link_libraries(moku_gomocup_engine PUBLIC moku::core)
    moku_enable_warnings(moku_gomocup_engine)

    add_library(moku_extended_engine STATIC engine/extended_protocol/extended_protocol.cpp)
    target_link_libraries(moku_extended_engine PUBLIC moku::core)
    moku_enable_warnings(moku_extended_engine)
endif()

# Executables
if(MOKU_BUILD_ENGINE)
    add_executable(gomocup_moku main_gomocup.cpp)
    target_link_libraries(gomocup_moku PRIVATE moku_gomocup_engine)
    moku_enable_warnings(gomocup_moku)

    add_executable(extended_moku main_extended_protocol.cpp)
    target_link_libraries(extended_moku PRIVATE moku_extended_engine)
    moku_enable_warnings(extended_moku)
endif()

# WebAssembly engine
if(MOKU_BUILD_WASM)
    if(NOT EMSCRIPTEN)
        message(FATAL_ERROR
            "MOKU_BUILD_WASM requires Emscripten. Configure with emcmake."
        )
    endif()

    add_executable(extended_moku_wasm
        wasm_entry.cpp
        engine/extended_protocol/extended_protocol.cpp
    )
    target_link_libraries(extended_moku_wasm PRIVATE moku::core)
    moku_enable_warnings(extended_moku_wasm)

    target_link_options(extended_moku_wasm PRIVATE
        --bind
        --no-entry
        "-sMODULARIZE=1"
        "-sEXPORT_ES6=1"
        "-sALLOW_MEMORY_GROWTH=1"
    )
    set_target_properties(extended_moku_wasm PROPERTIES SUFFIX ".js")
endif()

# Tests
if(MOKU_BUILD_TESTS)
    include(GoogleTest)

    add_executable(engine_unit_tests
        tests/engine_unit_tests/tests_algebraic_conversion.cpp
        tests/engine_unit_tests/tests_board.cpp
        tests/engine_unit_tests/tests_evaluator.cpp
        tests/engine_unit_tests/tests_search_metrics.cpp
        tests/engine_unit_tests/tests_transposition_table.cpp
    )
    target_link_libraries(engine_unit_tests PRIVATE moku_gomocup_engine GTest::gtest_main)
    moku_enable_warnings(engine_unit_tests)
    gtest_discover_tests(engine_unit_tests DISCOVERY_TIMEOUT 30)

    add_executable(gomocup_protocol_tests tests/protocol_tests/gomocup_protocol_test.cpp)
    target_link_libraries(gomocup_protocol_tests PRIVATE moku_gomocup_engine GTest::gtest_main)
    moku_enable_warnings(gomocup_protocol_tests)
    gtest_discover_tests(gomocup_protocol_tests DISCOVERY_TIMEOUT 30)

    add_executable(extended_protocol_tests tests/protocol_tests/extended_protocol_test.cpp)
    target_link_libraries(extended_protocol_tests PRIVATE moku_extended_engine GTest::gtest_main)
    moku_enable_warnings(extended_protocol_tests)
    gtest_discover_tests(extended_protocol_tests DISCOVERY_TIMEOUT 30)
endif()