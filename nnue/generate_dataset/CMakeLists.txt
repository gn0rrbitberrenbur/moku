add_executable(nnue_gen
    src/main.cpp
    src/nnue.cpp
    src/quality.cpp
)
target_include_directories(nnue_gen PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_SOURCE_DIR}/engine/moku"
    "${CMAKE_SOURCE_DIR}/engine/moku/game"
)

target_link_libraries(nnue_gen PRIVATE moku::core)
moku_enable_warnings(nnue_gen)