# Architecture decisions

This project loads a RiskyLab JSON map, builds a terrain grid and battle units, then runs A* while a World object coordinates movement. Map data, unit state, parsing, coordination, and CLI output stay in separate layers.

## Layers

The dependency direction is terrain, then battle units, then World, then main. `terrain.hpp` holds the map as a plain value object. It has no JSON or pathfinding code. `battle-units.hpp` holds A* state and movement state, and only forward-declares `TerrainGrid`. `world.hpp` includes terrain and battle units because World owns both. `main.cpp` includes only `world.hpp` and handles CLI input, polling, and output.

This keeps the low-level types independent of the application boundary. JSON parsing stays in `world.cpp`, except for output serialization in `main.cpp`.

## Ownership

World owns the `TerrainGrid` pointer and destroys it in its destructor. `BattleUnit` does not store a terrain pointer; `step_algorithm` receives a const `TerrainGrid` reference. Terrain lifetime therefore stays with World, and units cannot hold a dangling pointer.

Units live by value in `std::map<int, BattleUnit>`, keyed by IDs that start at 1. Units are not polymorphic, so heap allocation per unit adds no value. The map also gives a stable iteration order for collision checks and output.

The factories return raw pointers and use `nullptr` for failure. This follows the requested no-exception API. It means callers must respect the documented ownership. `unique_ptr` would remove that burden, but it would change the factory interface.

## Construction and errors

`TerrainGridFactory` parses and validates the map. `BattleUnitFactory` makes one unit per `8.3` start and pairs targets. `WorldFactory` returns a valid World or `nullptr`.

The factories sit in `world.hpp` and `world.cpp` because World is the composition point. That puts all JSON parsing in one translation unit. The cost is a wider `world.hpp`, since it declares factories for adjacent types.

Errors go through a `std::stringstream` reference. There are no throw, try, or catch blocks. Callers check for `nullptr` and print the stream.

## A* state and movement

Each `BattleUnit` owns its A* data: open queue, g scores, parent links, closed set, and the planned history path. A unit moves through `Ready`, `Searching`, `Moving`, `Finished`, and `Failed`.

Searching and moving are separate because finding a path does not place the unit at its target. World polls one A* iteration per searching unit, then asks moving units for their next tile.

A* uses four orthogonal moves, Manhattan distance, and rejects tiles marked `3.0`. Each edge costs 1. The open list is a priority queue, and stale entries are skipped through the closed set. History stores the full planned path from start to target.

## World mediation

World handles unit-to-unit occupancy because it can see every unit. A unit only knows its own path.

In each tick, World collects the proposed next tile from every moving unit. It commits the moves only when all final positions are unique and no mover enters a tile held by a stationary unit. This permits following and swaps while preserving the one-unit-per-tile rule. If no search is pending and nobody can move, the remaining movers fail.

Paths are planned independently. World does not run joint planning or replan around new blockers. That is the main simplification. A common target can hold only one unit, so later units may wait and end as not reached.

## Input and output

`TerrainGrid` stores vectors of starts and targets. Multiple `8.3` tiles become multiple units. One `0.5` tile is a common target. Multiple `0.5` tiles are distinct targets, paired with starts in row-major order.

`main.cpp` handles the CLI, calls `WorldFactory`, polls until all units finish or fail, prints paths to stdout, and writes the same result to JSON. Domain classes stay free of CLI code.

## Tradeoffs

The public terrain tile array keeps unit walkability checks simple, but the walkability rule lives in `BattleUnit` rather than `TerrainGrid`. The raw pointer API is explicit and exception-free but less safe than RAII. Independent A* paths are simple and predictable, but dense traffic can block units that a joint planner could route around. The project builds as one executable because its size does not justify a library split or a formal test framework. JSON fixtures cover the main runs.
