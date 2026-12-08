# AI Usage

This file contains the step-by-step prompts used to create this project using pi.dev.

After initializing the raw skeleton directories of the project and placeholder files, the following prompts were used iteratively.

## 1 - Project build dependency initializiation
 
- Initialize CMake, build dependencies for json

## 2 - CLI argument parsing draft

- Using getopt long, parse_args(), from src/main.cpp, create a '--json,-j' flag that takes in a json file and stores it in a local variable string input_file. Do not process the     file yet. Also write a '--help' and a '--output' target json file, default 'output.json'

## 3 - Creating terrain load factory

Fill out src/terrain.cpp by implementing src/terrain.hpp (also fix). which uses json library to create a TerrainGrid object using a factory class. In the input JSON file,
- -1 represents an un-occupied ground terrain tile
- 3 represents elevated terrain (cannot be traversed by the battle unit)
- 8.3 represents the battle unit starting position ( only 1 )
- 0.5 represents the target position ( only 1 )


```cpp file:src/terrain.hpp
#include <nlohmann/json.hpp>


class TerrainGrid {
    public:
// constructor (args tile_with, name, height) const
        const int tile_min_width = 32;
        const int tile_min_width = 32;
        string name;
        const int tile_width;
        const int tile_height;
        vector<vector<float>> data;

        static TerrainGrid createTerrain(const string file_name);
    private:
        /* check that input contains '8.3' unique battle-unit position '0.5' unique target position */
        _checkPositions();
}
```

Prefer stringstream error_msg over std throw or try/except.
An example file is in `tests/take_home_project.json'.

...

Import terrain.hpp into main.cpp so that we can load JSON objects from the command line interface.


## 4 - Creating unit objects and World

I've refactored terrain.hpp, and added world.hpp and unit.hpp draft files. I want the terrain to be initialized when the world object is created. I also moved the factories to the .hpp file I want to reuse the existing code we already have when creating terrain to create BattleUnit and TerrainGrid within the world constructor. World will contain 1 terrain object, and n number of BattleUnits.

## 5

