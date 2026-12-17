# Architecture decisions

This project loads a RiskyLab JSON map, builds a terrain grid and battle units, then runs grid search while a World object coordinates movement. Map data, unit state, parsing, coordination, and CLI output stay in separate layers.

## Layers

The dependency direction is terrain, then battle units, then World, then the headless simulation and playback layer, then the two entry points. `core/terrain.hpp` holds the map as a plain value object. It has no JSON or pathfinding code. `core/battle-units.hpp` holds the unit interface, `GridAlgorithm`, the factory, and algorithm-neutral snapshots; `core/grid-search-unit.*` holds shared grid search state, and each algorithm has its own concrete unit file. These headers only forward-declare `TerrainGrid`. `core/world.hpp` includes terrain and battle units because World owns both. `main.cpp` handles CLI input, polling, and output for the command-line front end. `anchor.cpp` handles startup and map loading; `src/ui/` holds the raylib front end.

`src` is the single include root. Domain sources live in `src/core/`, headless playback in `src/frontend/`, and the two entry points at the root of `src/`. The directory split mirrors the dependency layers, so a raylib include or a CLI include in `core/` is visible in review.

This keeps the low-level types independent of the application boundary. JSON parsing stays in `core/world.cpp`, except for output serialization in `main.cpp`.

## Ownership

World owns the `TerrainGrid` pointer and destroys it in its destructor. `AbstractUnit` does not store a terrain pointer; `step_algorithm` receives a const `TerrainGrid` reference. Terrain lifetime therefore stays with World, and units cannot hold a dangling pointer.

Units live in `UnitMap`, a `std::map<int, std::unique_ptr<AbstractUnit>>`, keyed by IDs that start at 1. The selected algorithm varies per world, so virtual dispatch and one heap allocation per unit are justified. The map also gives a stable iteration order for collision checks and output.

The terrain and world factories return raw pointers and use `nullptr` for failure. This follows the requested no-exception API. It means callers must respect the documented ownership. `BattleUnitFactory::createUnit` returns a `unique_ptr` because the owning `UnitMap` stores units that way.

## Construction and errors

`TerrainGridFactory` parses and validates the map. `BattleUnitFactory::createUnit` switches on `GridAlgorithm` and creates the concrete search class; `createUnits` makes one unit per `8.3` start and pairs targets. `parse_grid_algorithm` and `grid_algorithm_name` own the CLI token and display-name mapping in core. `WorldFactory` returns a valid World or `nullptr`.

Terrain parsing and world construction stay in `world.cpp`; unit construction sits in `battle-units.cpp` so the unit hierarchy owns its own factory.

Errors go through a `std::stringstream` reference. There are no throw, try, or catch blocks. Callers check for `nullptr` and print the stream.

## Grid search and movement

`AbstractUnit` owns position, target, state, and the planned history path. A unit moves through `Ready`, `Searching`, `Moving`, `Finished`, and `Failed`. `GridSearchUnit` adds the shared grid width, cost/depth per tile, parent links, closed set, expansion trace, endpoint validation, and path reconstruction. Each concrete unit owns only its frontier and pop rule.

Searching and moving are separate because finding a path does not place the unit at its target. World polls one `step_algorithm` iteration per searching unit, then asks moving units for their next tile.

All four algorithms use four orthogonal moves and reject tiles marked `3.0`. Each edge costs 1. A* adds Manhattan distance and pop order `f`, then row, then column. Dijkstra pops lowest `g` with the same tie-break and no heuristic. BFS uses a FIFO queue; DFS uses a LIFO stack. BFS and DFS mark tiles discovered when enqueued or pushed, so every frontier tile has one parent and cycles cannot enter the tree. History stores the full planned path from start to target; DFS paths may be longer than shortest.

`SearchSnapshot` is the single front-end view: state, algorithm, last expanded tile, live frontier entries in pop order, and closed entries with parent links. `estimate` is `-1` without a heuristic; `cost` is `g` for A*/Dijkstra and depth for BFS/DFS. The Simulate page does not inspect concrete units.

## World mediation

World handles unit-to-unit occupancy because it can see every unit. A unit only knows its own path.

In each tick, World collects the proposed next tile from every moving unit. It commits the moves only when all final positions are unique and no mover enters a tile held by a stationary unit. This permits following and swaps while preserving the one-unit-per-tile rule. If no search is pending and nobody can move, the remaining movers fail.

Paths are planned independently. World does not run joint planning or replan around new blockers. That is the main simplification. A common target can hold only one unit, so later units may wait and end as not reached.

## Input and output

`TerrainGrid` stores vectors of starts and targets. Multiple `8.3` tiles become multiple units. One `0.5` tile is a common target. Multiple `0.5` tiles are distinct targets, paired with starts in row-major order.

`main.cpp` handles the CLI, parses `--algorithm`, calls the algorithm-aware `WorldFactory`, polls until all units finish or fail, prints paths to stdout, and writes the same result to JSON. `anchor.cpp` parses the same flag for the raylib front end, and the web shell passes it to `callMain`. Domain classes stay free of CLI code. Algorithm selection happens before the world is built; reset recreates the world with the algorithm stored in `World`.

## Front end

`src/ui/app.cpp` is the raylib front end over the same World. `AnchorApp` owns the mode, one current simulation, the window, and the UI state. `AnchorSimulation` owns the world, pre-solves every path in its constructor, and exposes `step()`, ticks, finished IDs, and derived completion. There is no stored `Done` flag. Playback state and fixed-step timing live in `anchor-playback.hpp`, which has no raylib dependency and is covered by `anchor-simulation-tests`.

Web builds open the Simulate page. The home page selects A*, Dijkstra, BFS, or DFS before Start. `SearchSimulation` advances every searching unit once per tick and copies `AbstractUnit::snapshot()` into its views; reset recreates the world with the same algorithm. The page draws the visited set, frontier, parent links, and current path from those snapshots. The sidebar title and right-column table use one algorithm presentation descriptor to show `g`, `h`, `f`, `depth`, `next f`, `next g`, `front`, or `top` as appropriate. Skip to playback finishes any searches still in progress, then moves the world into `AnchorSimulation`; solved units animate, units with no path stay put. Native `anchor` opens the Playback page directly.

Drawing stays in free helpers under `ui/`: `scene` draws terrain, markers, trails, units, and search overlays; `sidebar` draws the search panel; `bars` draws the footer and status lines. `view` owns screen-to-grid geometry, `theme` owns sizes, colors, font loading, and algorithm labels, and `window` owns raylib lifetime. The window is a fixed 1280x960; the right panel takes 340 px on the Simulate page and the grid centers in the remainder. There is no renderer interface while only one renderer exists. The helpers read const data and never store a world or terrain reference. `World::terrain()` has a const overload so a `const World&` cannot leak a mutable terrain pointer.

`AnchorSimulation` pre-solves paths, unlike `anchor-boat`, which expands one search node per poll. The window is created after pre-solve because the title needs the map name. Every unit starts moving on the same tick, so multi-unit collision outcomes can differ from the CLI. This is deliberate and documented in the simulation.

Raylib keeps the `InitWindow` title pointer, so `RaylibWindow` owns the title string. The raylib 6.2 download is pinned by hash.

## Tradeoffs

The public terrain tile array keeps unit walkability checks simple. Tile values and the elevated-tile rule live in `TerrainGrid`, so parsing, planning, and drawing agree on `3.0`. The raw pointer API is explicit and exception-free but less safe than RAII. Independent paths are simple and predictable, but dense traffic can block units that a joint planner could route around. The project builds as small executables because its size does not justify a library split or a formal test framework. Runtime-generated map fixtures cover the edge cases; JSON fixtures cover the main runs.
