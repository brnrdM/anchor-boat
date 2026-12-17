cmake_minimum_required(VERSION 3.24)
project(anchor-boat LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)
FetchContent_Declare(
  json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
)
FetchContent_MakeAvailable(json)

FetchContent_Declare(
  raylib
  URL https://github.com/raysan5/raylib/archive/refs/tags/6.2.tar.gz
  URL_HASH SHA256=df7a13129b1bec9e73a6962efff170beba310ee6eab8f94cd000b7316b4db5ee
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(raylib)

set(ANCHOR_BOAT_CORE
  src/core/world.cpp
  src/core/battle-units.cpp
  src/core/grid-search-unit.cpp
  src/core/astar-unit.cpp
  src/core/dijkstra-unit.cpp
  src/core/bfs-unit.cpp
  src/core/dfs-unit.cpp)
set(ANCHOR_BOAT_SIMULATION src/frontend/anchor-simulation.cpp)
set(ANCHOR_BOAT_SEARCH src/frontend/search-simulation.cpp)
set(ANCHOR_UI
  src/ui/app.cpp
  src/ui/bars.cpp
  src/ui/scene.cpp
  src/ui/sidebar.cpp
  src/ui/theme.cpp
  src/ui/view.cpp
  src/ui/window.cpp)

add_executable(anchor src/anchor.cpp ${ANCHOR_UI} ${ANCHOR_BOAT_SIMULATION}
                             ${ANCHOR_BOAT_SEARCH} ${ANCHOR_BOAT_CORE})
target_include_directories(anchor PRIVATE src)
target_link_libraries(anchor PRIVATE raylib nlohmann_json::nlohmann_json)

# Web build: emcmake cmake -S . -B build-web && cmake --build build-web
if (EMSCRIPTEN)
  set_target_properties(anchor PROPERTIES SUFFIX ".html" OUTPUT_NAME "index")
  target_compile_definitions(anchor PRIVATE
    ANCHOR_WEB_MAP="/map.json"
    ANCHOR_FONT_PATH="/font.ttf")
  set_property(TARGET anchor APPEND PROPERTY LINK_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/NotoSans-Regular.ttf")
  target_link_options(anchor PRIVATE
    -sASYNCIFY
    -sFORCE_FILESYSTEM=1
    --preload-file
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/NotoSans-Regular.ttf@font.ttf"
    --shell-file "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html")
  # Appended after raylib so its EXPORTED_RUNTIME_METHODS does not override ours.
  add_library(anchor-web-runtime INTERFACE)
  target_link_options(anchor-web-runtime INTERFACE
    -sEXPORTED_RUNTIME_METHODS=ccall,callMain,FS)
  target_link_libraries(anchor PRIVATE anchor-web-runtime)

  add_executable(anchor-editor src/editor/main.cpp
                              src/editor/terrain-draft.cpp
                              src/editor/generation/generation-dialog.cpp
                              src/editor/generation/terrain-generation.cpp
                              src/ui/theme.cpp)
  target_include_directories(anchor-editor PRIVATE src)
  target_compile_definitions(anchor-editor PRIVATE
    ANCHOR_EDITOR_WEB
    ANCHOR_FONT_PATH="/font.ttf")
  target_link_libraries(anchor-editor PRIVATE raylib
    nlohmann_json::nlohmann_json anchor-web-runtime)
  set_target_properties(anchor-editor PROPERTIES
    SUFFIX ".html"
    OUTPUT_NAME "editor")
  target_link_options(anchor-editor PRIVATE
    -sASYNCIFY
    -sFORCE_FILESYSTEM=1
    --preload-file
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/NotoSans-Regular.ttf@font.ttf"
    --shell-file
    "${CMAKE_CURRENT_SOURCE_DIR}/web/editor-shell.html")
  set_property(TARGET anchor-editor APPEND PROPERTY LINK_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/web/editor-shell.html"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/NotoSans-Regular.ttf")
  add_custom_target(anchor-help ALL
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_CURRENT_SOURCE_DIR}/web/help.html"
      "${CMAKE_CURRENT_BINARY_DIR}/help.html"
    DEPENDS anchor "${CMAKE_CURRENT_SOURCE_DIR}/web/help.html")
else()
  target_compile_definitions(anchor PRIVATE
    ANCHOR_FONT_PATH="assets/NotoSans-Regular.ttf")

  add_executable(anchor-boat src/main.cpp ${ANCHOR_BOAT_CORE})
  target_include_directories(anchor-boat PRIVATE src)
  target_link_libraries(anchor-boat PRIVATE nlohmann_json::nlohmann_json)

  enable_testing()

  add_executable(anchor-boat-tests tests/edge-cases-test.cpp
                                  ${ANCHOR_BOAT_CORE})
  target_include_directories(anchor-boat-tests PRIVATE src)
  target_compile_definitions(
    anchor-boat-tests PRIVATE
    ANCHOR_BOAT_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests")
  target_link_libraries(anchor-boat-tests PRIVATE nlohmann_json::nlohmann_json)
  add_test(NAME anchor-boat-edge-cases COMMAND anchor-boat-tests)

  add_executable(anchor-simulation-tests
    tests/anchor-simulation-test.cpp ${ANCHOR_BOAT_SIMULATION}
    ${ANCHOR_BOAT_CORE})
  target_include_directories(anchor-simulation-tests PRIVATE src)
  target_compile_definitions(anchor-simulation-tests PRIVATE
    ANCHOR_BOAT_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests")
  target_link_libraries(anchor-simulation-tests PRIVATE
    nlohmann_json::nlohmann_json)
  add_test(NAME anchor-simulation COMMAND anchor-simulation-tests)

  add_executable(anchor-search-simulation-tests
    tests/search-simulation-test.cpp ${ANCHOR_BOAT_SEARCH}
    ${ANCHOR_BOAT_SIMULATION} ${ANCHOR_BOAT_CORE})
  target_include_directories(anchor-search-simulation-tests PRIVATE src)
  target_link_libraries(anchor-search-simulation-tests PRIVATE
    nlohmann_json::nlohmann_json)
  add_test(NAME anchor-search-simulation
           COMMAND anchor-search-simulation-tests)

  add_executable(terrain-draft-tests tests/terrain-draft-test.cpp
                                  src/editor/terrain-draft.cpp
                                  src/editor/generation/terrain-generation.cpp
                                  ${ANCHOR_BOAT_CORE})
  target_include_directories(terrain-draft-tests PRIVATE src)
  target_compile_definitions(terrain-draft-tests PRIVATE
    ANCHOR_BOAT_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests")
  target_link_libraries(terrain-draft-tests PRIVATE
    nlohmann_json::nlohmann_json)
  add_test(NAME terrain-draft COMMAND terrain-draft-tests)

  add_executable(anchor-boat-editor src/editor/main.cpp
                                  src/editor/terrain-draft.cpp
                                  src/editor/generation/generation-dialog.cpp
                                  src/editor/generation/terrain-generation.cpp
                                  src/ui/theme.cpp)
  target_include_directories(anchor-boat-editor PRIVATE src)
  target_compile_definitions(anchor-boat-editor PRIVATE
    ANCHOR_FONT_PATH="assets/NotoSans-Regular.ttf")
  target_link_libraries(anchor-boat-editor PRIVATE raylib
    nlohmann_json::nlohmann_json)

  set(ANCHOR_CLI_TEST_MAP
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/take_home_project_corrected.json")
  add_test(NAME anchor-boat-cli-default
    COMMAND anchor-boat --json "${ANCHOR_CLI_TEST_MAP}"
            --output "${CMAKE_CURRENT_BINARY_DIR}/cli-default.json")
  set_tests_properties(anchor-boat-cli-default PROPERTIES
    PASS_REGULAR_EXPRESSION "loaded")
  foreach(algorithm astar dijkstra bfs dfs)
    add_test(NAME "anchor-boat-cli-${algorithm}"
      COMMAND anchor-boat --json "${ANCHOR_CLI_TEST_MAP}"
              --output "${CMAKE_CURRENT_BINARY_DIR}/cli-${algorithm}.json"
              --algorithm "${algorithm}")
    set_tests_properties("anchor-boat-cli-${algorithm}" PROPERTIES
      PASS_REGULAR_EXPRESSION "loaded")
  endforeach()
  add_test(NAME anchor-boat-cli-invalid-algorithm
    COMMAND anchor-boat --json "${ANCHOR_CLI_TEST_MAP}" --algorithm nope)
  set_tests_properties(anchor-boat-cli-invalid-algorithm PROPERTIES
    WILL_FAIL TRUE)
  add_test(NAME anchor-cli-invalid-algorithm
    COMMAND anchor --algorithm nope)
  set_tests_properties(anchor-cli-invalid-algorithm PROPERTIES
    WILL_FAIL TRUE)

endif()
