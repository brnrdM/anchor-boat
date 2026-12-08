# AI Usage

This file contains the step-by-step prompts used to create this project using pi.dev and with an open-weight LLM.

After initializing the raw skeleton directories of the project and placeholder files, the following prompts were used iteratively. Please note that '...' are follow up prompts used.

## 1 - Project build dependency initializiation
 
Initialize CMake, build dependencies for json

## 2 - CLI argument parsing draft

Using getopt long, parse_args(), from src/main.cpp, create a '--json,-j' flag that takes in a json file and stores it in a local variable string input_file. Do not process the     file yet. Also write a '--help' and a '--output' target json file, default 'output.json'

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

## 5 - Adding the algorithm

We need to create a path-finding algorithm for battle units to reach their target.

Review the pseudocode algorithm below:
```
// A* Search Algorithm
1.  Initialize the open list
2.  Initialize the closed list
    put the starting node on the open 
    list (you can leave its f at zero)
3.  while the open list is not empty
    a) find the node with the least f on 
       the open list, call it "q"
    b) pop q off the open list
  
    c) generate q's 4 successors and set their 
       parents to q. (4 because movement allowed is only up/down, left/right)
   
    d) for each successor
        i) if successor is the goal, stop search
        
        ii) else, compute both g and h for successor
          successor.g = q.g + distance between 
                              successor and q
          successor.h = distance from goal to 
          successor (This can be done using many 
          ways, we will discuss three heuristics- 
          Manhattan, Diagonal and Euclidean 
          Heuristics)
          
          successor.f = successor.g + successor.h
        iii) if a node with the same position as 
            successor is in the OPEN list which has a 
           lower f than successor, skip this successor
        iV) if a node with the same position as 
            successor  is in the CLOSED list which has
            a lower f than successor, skip this successor
            otherwise, add  the node to the open list
     end (for loop)
  
    e) push q on the closed list
    end (while loop)

From: https://www.geeksforgeeks.org/dsa/a-search-algorithm/
```

Fill out the functions from the pseudocode in `src/battle-units.hpp` and create a new `src/battle-units.cpp` for the implementation. Keep the data state of the algorithm within BattleUnits so that the world can poll it from main.cpp (world.hpp was also modified). Make sure to use the if the move is valid (only up, down, left, right, avoids elevated terrain).

...

For now, focus on a single unit, but think of how it can be expanded later on. Also fill a history of positions within Battle-Units object, 'A list of positions that a battle unit must travel from its starting position to the target position.' a vector<pair<int,int>>, so we can print it at the end.

...

Add example usage to README.md

...

I've added doxygen comments. I want to review the files then clean them up to follow YAGNI Software Engineering principles.


### 6 - Unit Tests

Add more unit-tests to tests/ for build/anchor-boat that will test the edge cases: 31x31 grid, 64x64 grid, 32x32 grid with no elevation, can you think of more edge cases we should tests?

### 7 - Expanding to multiple units

Evaluate how to support multiple units using the World object as a 'mediator' for the different units. Extend your algorithm to handle multiple units moving simultaneously.
- Units may move towards a common target position or individual distinct target
positions.
- At any given time, each ground terrain can only be occupied by at most one unit.


