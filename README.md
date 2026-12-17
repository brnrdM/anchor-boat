# anchor-boat

## Objective

Design and implement a path-finding algorithm for battle units in a Real-Time Strategy (RTS) game. This project will test your ability to write clean, maintainable, and efficient code.

## Approach

The design is object-oriented: `TerrainGrid` holds the map tiles, an `AbstractUnit` hierarchy owns unit movement and grid search (`AStarUnit`, `DijkstraUnit`, `BfsUnit`, and `DfsUnit`), and `World` owns both and mediates simultaneous moves; the `anchor-boat` CLI outputs each unit's path as JSON, and `anchor` is the interactive visual front end.

## Build

Requires CMake >= 3.24 and a C++20 compiler.

```sh
cmake -S . -B build
cmake --build build
```

For WebAssembly, install and activate
[emsdk](https://emscripten.org/docs/getting_started/downloads.html), then:

```sh
source ~/emsdk/emsdk_env.sh
emcmake cmake -S . -B build-web -DCMAKE_BUILD_TYPE=Release
cmake --build build-web
```

Serve `build-web/` and open `anchor.html`:

```sh
python3 -m http.server -d build-web/ 8000
```

The home page chooses **A\*** (default), **Dijkstra**, **BFS**, or **DFS**, then **Start** loads a local JSON map into the Simulate page. **Editor** opens `editor.html`, a browser map editor with **New map** and **Open map**; **File > Load** reloads the editor with a local JSON map; **File > Save** downloads the map JSON instead of writing a path; **File > Simulate** in the editor asks for A*, Dijkstra, BFS, or DFS, saves the draft, and opens it in `anchor.html` with that algorithm. **Edit > Generate via WFC** opens a dialog for adjusting pattern weights; **Generate** fills the draft with ground and walls; it clears Start and Target tiles, so place them afterward. A new map gets the default download name `map-<month>-<day>-<hour>-<minute>-<second>.json`. **Quit** returns to the home page.

## Run

```sh
./build/anchor-boat --json tests/take_home_project_corrected.json
```

It also writes each unit's state and path to `output.json`; override with
`--output <file>`. Select another search algorithm with `--algorithm`:

```sh
./build/anchor-boat --json tests/take_home_project_corrected.json --algorithm bfs
```

The tokens are `astar`, `dijkstra`, `bfs`, and `dfs`; the default is `astar`.

The raylib front end runs the same maps:

```sh
./build/anchor --json tests/take_home_project_corrected.json --algorithm dijkstra
```

The map editor is a separate binary:

```sh
./build/anchor-boat-editor tests/multi_units_distinct.json
./build/anchor-boat-editor --new 32
```

**File > Save** overwrites the loaded path, the `--output` path for a new
map, or the default `map-<month>-<day>-<hour>-<minute>-<second>.json`.
**File > Validate** reports whether the map would load and a short reason in
the status line. Save itself does not validate; the simulation reports invalid
maps. **Edit > Generate via WFC** opens a weight dialog; **Generate** replaces
the terrain with connected ground and walls; it clears the Start and Target
tiles, so place them afterward. The
web editor's **File > Simulate** item asks for an algorithm, saves the draft,
and hands it to `anchor.html`; the native editor has no such item.

The **Help** link on the web home page covers the Simulate, Playback, and
Editor pages, their controls, and map/multi-unit rules.

## Layout

The code is split into `src/core/` (domain), `src/frontend/` (headless playback
and search), `src/ui/` (raylib UI), and `src/editor/` (map editor). Entry points
sit in `src/`, web pages in `web/`, assets in `assets/`, and tests in `tests/`.
`src` is the single include root.

See [notes/repository-layout.md](notes/repository-layout.md) for the file map
and component responsibilities.

## Unit-Tests

The tests are four C++ executables plus CLI checks registered with CTest:
`anchor-boat-tests` covers domain and grid-search edge cases,
`anchor-simulation-tests` covers the front-end simulation and playback,
`anchor-search-simulation-tests` covers per-algorithm snapshots, reset, and
handoff, and `terrain-draft-tests` covers the editor draft round trip and
generated terrain. CLI tests run `anchor-boat` with every algorithm token,
then check that both executables reject an invalid token. The C++ tests
generate temporary map fixtures at runtime, so no extra large JSON files are
committed. Run them from the build directory after building:

```sh
cd build
ctest --output-on-failure
```

## Dependencies

Below are these projects dependencies.

```
Description, Repository, Version
JSON Library, nlohmann/json, v3.11.3
2D front end, raylib, v6.2
UI font, Noto Sans, OFL 1.1
```
