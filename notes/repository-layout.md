# Repository layout

```text
.
├── CMakeLists.txt              Build configuration
├── README.md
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
│   │   ├── main.cpp                Window, palette, paint, File/Edit menus
│   │   ├── terrain-draft.hpp/.cpp  Editable draft; load/save, memento seam
│   │   └── generation/             Binary WFC terrain generation and weight dialog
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
│   ├── algorithms.md               Pathfinding algorithm notes
│   └── repository-layout.md        This file map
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
    └── terrain-draft-test.cpp            Editor draft and generation tests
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
