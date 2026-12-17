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

The home page chooses **A\*** (default), **Dijkstra**, **BFS**, or **DFS**, then **Start** loads a local JSON map into the Simulate page. **Editor** opens `editor.html`, a browser map editor with **New map** and **Open map**; **File > Save** downloads the map JSON instead of writing a path; **File > Simulate** in the editor asks for A*, Dijkstra, BFS, or DFS, saves the draft, and opens it in `anchor.html` with that algorithm. A new map gets the default download name `map-<month>-<day>-<hour>-<minute>-<second>.json`. **Quit** returns to the home page.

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
maps. The web editor's **File > Simulate** item asks for an algorithm, saves the
draft, and hands it to `anchor.html`; the native editor has no such item.

The **Help** link on the web home page covers the Simulate, Playback, and
Editor pages, their controls, and map/multi-unit rules.

## Layout

```text
.
├── CMakeLists.txt              Build configuration
├── README.md
├── AI-USAGE.md                 AI interaction log for the assessment
├── assets/
│   ├── NotoSans-Regular.ttf    UI font for the raylib canvas (OFL 1.1)
│   └── NotoSans-OFL.txt        Font license
├── src/
│   ├── main.cpp                CLI entry; loads World, polls units, prints paths
│   ├── anchor.cpp              Startup, CLI args, map load, web hooks
│   ├── core/                   Domain: no raylib, no CLI
│   │   ├── world.hpp/.cpp          JSON factories, World ownership, unit polling
│   │   ├── battle-units.hpp/.cpp   AbstractUnit, algorithm enum, factory, snapshots
│   │   ├── grid-search-unit.hpp/.cpp  Shared grid search state and path plumbing
│   │   ├── astar-unit.hpp/.cpp     A* search
│   │   ├── dijkstra-unit.hpp/.cpp  Cheapest-first search
│   │   ├── bfs-unit.hpp/.cpp       Breadth-first search
│   │   ├── dfs-unit.hpp/.cpp       Depth-first search
│   │   └── terrain.hpp             TerrainGrid tile data (header-only)
│   ├── frontend/               Headless playback, no raylib
│   │   ├── anchor-simulation.hpp/.cpp  Headless playback; owns World; pre-solves
│   │   ├── search-simulation.hpp/.cpp  Per-tick search stepper and views
│   │   └── anchor-playback.hpp     Playback state, fixed-step timing, HUD status
│   ├── editor/                 Native map editor, raylib plus the draft
│   │   ├── main.cpp                Window, palette, paint, File menu
│   │   └── terrain-draft.hpp/.cpp  Editable draft; load/save, memento seam
│   └── ui/                     raylib UI
│       ├── app.hpp/.cpp            AnchorApp controller and frame loop
│       ├── bars.hpp/.cpp           Bottom controls and status lines
│       ├── scene.hpp/.cpp          Terrain, units, search overlays
│       ├── sidebar.hpp/.cpp        Right panel tables, chips, hover
│       ├── theme.hpp/.cpp          Sizes, colors, font, algorithm labels
│       ├── view.hpp/.cpp           Screen-to-grid geometry
│       └── window.hpp/.cpp         Raylib window lifetime
├── notes/
│   ├── architecture-decisions.md   Architecture and tradeoffs
│   └── algorithms.md               Pathfinding algorithm notes
├── web/
│   ├── shell.html              Web home page (Start, Editor)
│   ├── editor-shell.html       Web editor home page (New, Open)
│   └── help.html               Web user guide (pages, controls, maps)
└── tests/
    ├── take_home_project.json            Original sample (invalid markers)
    ├── take_home_project_corrected.json  Valid single-unit demo map
    ├── multi_units_distinct.json         3 units, 3 targets
    ├── multi_units_common.json           3 units, 1 shared target
    ├── edge-cases-test.cpp               Domain and grid-search CTest suite
    ├── anchor-simulation-test.cpp         Front-end simulation/playback tests
    ├── search-simulation-test.cpp        Search stepper, snapshots, handoff tests
    └── terrain-draft-test.cpp            Editor draft load/save round trip
```

`World` owns the single `TerrainGrid`; units live in `World::units` keyed by ID.
`World` also stores the selected `GridAlgorithm`. `GridSearchUnit` owns shared
grid indexing, parent links, closed bookkeeping, and path reconstruction; each
concrete unit owns its frontier and pop rule. `SearchSnapshot` gives the front
end an algorithm-neutral view.
Sources sit under `src/core/`, `src/frontend/`, and `src/ui/`; entry points
and the editor live in `src/`.
The `src` directory is the single include root, so includes read
`core/world.hpp` or `frontend/anchor-playback.hpp`.
`World::poll()` mediates simultaneous moves and occupancy conflicts.

## Unit-Tests

The tests are four C++ executables plus CLI checks registered with CTest:
`anchor-boat-tests` covers domain and grid-search edge cases,
`anchor-simulation-tests` covers the front-end simulation and playback,
`anchor-search-simulation-tests` covers per-algorithm snapshots, reset, and
handoff, and `terrain-draft-tests` covers the editor draft load/save round
trip. CLI tests run `anchor-boat` with every algorithm token, then check
that both executables reject an invalid token. The C++ tests generate temporary
map fixtures at runtime, so no extra large JSON files are committed. Run them
from the build directory after building:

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
