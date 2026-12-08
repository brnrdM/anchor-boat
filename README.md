# anchor-boat

## Objective

Design and implement a path-finding algorithm for battle units in a Real-Time Strategy (RTS) game. This project will test your ability to write clean, maintainable, and efficient code.

## Build

Requires CMake >= 3.24 and a C++20 compiler.

```sh
cmake -S . -B build
cmake --build build
```

## Run

```sh
./build/anchor-boat --json tests/take_home_project_corrected.json
```

It also writes each unit's state and path to `output.json`; override with
`--output <file>`.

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
├── src/
│   ├── main.cpp                CLI entry; loads World, polls units, prints paths
│   ├── world.hpp/.cpp          JSON factories, World ownership, unit polling
│   ├── battle-units.hpp/.cpp   BattleUnit and incremental A* state
│   └── terrain.hpp             TerrainGrid tile data (header-only)
└── tests/
    ├── take_home_project.json            Original sample (invalid markers)
    ├── take_home_project_corrected.json  Valid single-unit demo map
    ├── multi_units_distinct.json         3 units, 3 targets
    ├── multi_units_common.json           3 units, 1 shared target
    └── edge-cases-test.cpp               CTest suite (maps generated at runtime)
```

`World` owns the single `TerrainGrid`; units live in `World::units` keyed by ID.
Each `BattleUnit` owns its A* open/closed/parent state and final `history`.
`World::poll()` mediates simultaneous moves and occupancy conflicts.

## Unit-Tests

The test suite is a single C++ executable registered with CTest. It generates
its map fixtures at runtime, so no large JSON files are committed. Run it from
the build directory after building:

```sh
cd build
ctest --output-on-failure
```

## Dependencies

Below are these projects dependencies.

```
Description, Repository, Version
JSON Library, nlohmann/json, v3.11.3
```
