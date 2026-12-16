# anchor-boat

## Objective

Design and implement a path-finding algorithm for battle units in a Real-Time Strategy (RTS) game. This project will test your ability to write clean, maintainable, and efficient code.

## Approach

The design is object-oriented: `TerrainGrid` holds the map tiles, `BattleUnit` holds one unit and its A* search, and `World` owns both and mediates simultaneous moves; the `anchor-boat` CLI outputs each unit's path as JSON, and `anchor` is the interactive visual front end.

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

It opens a home page: **Start** loads a local JSON map, and **Editor** is disabled for now. **Quit** returns to the home page.

## Run

```sh
./build/anchor-boat --json tests/take_home_project_corrected.json
```

It also writes each unit's state and path to `output.json`; override with
`--output <file>`.

## Front end

`anchor` is a raylib 2D visualizer. It loads the same JSON maps through
`WorldFactory` and animates `World::poll()` ticks. `AnchorSimulation` owns the
world, and `anchor-playback.hpp` owns playback state and fixed-step timing;
both are raylib-free. The draw helpers and window wrapper stay in
`anchor.cpp`. It does not write `output.json`. CMake fetches raylib 6.2 and its
bundled GLFW; no system raylib is needed.

```sh
./build/anchor --json tests/take_home_project_corrected.json
```

Units are drawn as colored circles with a faint planned path. Start tiles are
green, targets are red, and blocked (`3.0`) tiles are lighter. It starts
paused. Bottom-left controls run/pause, step one tick, show and change the
speed (1-60/s), and quit; the status line sits bottom-right.

Unlike `anchor-boat`, which expands one A* node per poll, the front end solves
every path before the first tick. Search is invisible in this UI,
so the first tick already moves the units.

## Multiple units

Repeat `8.3` for each unit start. Use one `0.5` tile for a common target, or
one `0.5` tile per start for distinct targets (paired in row-major order).

`World::poll()` is the mediator. Each unit searches independently with A*.
Each tick, moving units propose their next tile, and all moves are committed
only when the resulting positions are unique. Conflicting units wait. If no
search is pending and no unit can move, remaining movers are marked failed.

Paths are planned independently, so different units' path lists can overlap in
space at different times. There is no joint replanning; a blocked unit waits
and may finish as not reached. With a common target, only one unit can occupy
the tile; the rest wait and may end as not reached.

```sh
./build/anchor-boat --json tests/multi_units_distinct.json
./build/anchor-boat --json tests/multi_units_common.json
```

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
│   ├── anchor.cpp              Front end controller, window wrapper, draw helpers
│   ├── core/                   Domain: no raylib, no CLI
│   │   ├── world.hpp/.cpp          JSON factories, World ownership, unit polling
│   │   ├── battle-units.hpp/.cpp   BattleUnit and incremental A* state
│   │   └── terrain.hpp             TerrainGrid tile data (header-only)
│   └── frontend/               Headless playback, no raylib
│       ├── anchor-simulation.hpp/.cpp  Headless playback; owns World; pre-solves
│       └── anchor-playback.hpp     Playback state, fixed-step timing, HUD status
├── notes/
│   ├── architecture-decisions.md   Architecture and tradeoffs
│   └── algorithms.md               Pathfinding algorithm notes
├── web/
│   └── shell.html              Web home page (Start, Editor stub)
└── tests/
    ├── take_home_project.json            Original sample (invalid markers)
    ├── take_home_project_corrected.json  Valid single-unit demo map
    ├── multi_units_distinct.json         3 units, 3 targets
    ├── multi_units_common.json           3 units, 1 shared target
    ├── edge-cases-test.cpp               Domain and A* CTest suite
    └── anchor-simulation-test.cpp         Front-end simulation/playback tests
```

`World` owns the single `TerrainGrid`; units live in `World::units` keyed by ID.
Each `BattleUnit` owns its A* open/closed/parent state and final `history`.
Sources sit under `src/core/` and `src/frontend/`; entry points stay in `src/`.
The `src` directory is the single include root, so includes read
`core/world.hpp` or `frontend/anchor-playback.hpp`.
`World::poll()` mediates simultaneous moves and occupancy conflicts.

## Unit-Tests

The tests are two C++ executables registered with CTest:
`anchor-boat-tests` covers domain and A* edge cases, and
`anchor-simulation-tests` covers the front-end simulation and playback. They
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
