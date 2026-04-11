cmake_minimum_required(VERSION 3.16)
project(MasterChess VERSION 1.0.0 LANGUAGES CXX)

# ─── Build options ────────────────────────────────────────────────────────────
option(USE_SYZYGY "Enable Syzygy endgame tablebase probing via fathom" OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Release by default
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# ─── Compiler flags ───────────────────────────────────────────────────────────
if(MSVC)
  add_compile_options(/W4 /O2 /arch:AVX2)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
  add_compile_options("$<$<CONFIG:Release>:-O3;-march=native;-DNDEBUG>")
  add_compile_options("$<$<CONFIG:Debug>:-O0;-g;-fsanitize=address>")
  if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_link_options(-fsanitize=address)
  endif()
endif()

# ─── Engine sources ───────────────────────────────────────────────────────────
set(ENGINE_SOURCES
    src/engine/bitboard.cpp
    src/engine/board.cpp
    src/engine/movegen.cpp
    src/engine/transposition.cpp
    src/engine/search.cpp
    src/engine/uci.cpp
    src/engine/main.cpp
)

add_executable(master-chess ${ENGINE_SOURCES})
target_include_directories(master-chess PRIVATE src/engine)

# ─── Syzygy / fathom integration (optional) ──────────────────────────────────
if(USE_SYZYGY)
    find_path(FATHOM_INCLUDE_DIR tbprobe.h
              HINTS "${CMAKE_SOURCE_DIR}/thirdparty/fathom/src")
    find_library(FATHOM_LIBRARY NAMES fathom
                 HINTS "${CMAKE_SOURCE_DIR}/thirdparty/fathom")
    if(FATHOM_INCLUDE_DIR AND FATHOM_LIBRARY)
        target_compile_definitions(master-chess PRIVATE USE_SYZYGY)
        target_include_directories(master-chess PRIVATE "${FATHOM_INCLUDE_DIR}")
        target_link_libraries(master-chess PRIVATE "${FATHOM_LIBRARY}")
        message(STATUS "Syzygy/fathom enabled: ${FATHOM_LIBRARY}")
    else()
        message(WARNING "USE_SYZYGY=ON but fathom not found; Syzygy support disabled")
    endif()
endif()

# ─── Tests ────────────────────────────────────────────────────────────────────
enable_testing()

set(TEST_SOURCES
    tests/test_bitboard.cpp
    tests/test_board.cpp
    tests/test_search.cpp
)

add_executable(master-chess-tests
    ${TEST_SOURCES}
    src/engine/bitboard.cpp
    src/engine/board.cpp
    src/engine/movegen.cpp
    src/engine/transposition.cpp
    src/engine/search.cpp
)
target_include_directories(master-chess-tests PRIVATE src/engine)

add_test(NAME unit_tests COMMAND master-chess-tests)

# ─── Install ──────────────────────────────────────────────────────────────────
install(TARGETS master-chess DESTINATION bin)
