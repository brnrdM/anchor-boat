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
    └── take_home_project_corrected.json  Valid demo map
```

`World` owns the single `TerrainGrid`; units live in `World::units` keyed by ID.
Each `BattleUnit` owns its A* open/closed/parent state and final `history`.

## Dependencies

Below are these projects dependencies.

```
Description, Repository, Version
JSON Library, nlohmann/json, v3.11.3
```
