# AI Usage

This file contains the step-by-step prompts used to create this project using pi.dev.

After initializing the raw skeleton directories of the project and placeholder files, the following prompts were used iteratively.

## 1 - Project build dependency initializiation
 
- Initialize CMake, build dependencies for json

## 2 - CLI argument parsing draft

- Using getopt long, parse_args(), from src/main.cpp, create a '--json,-j' flag that takes in a json file and stores it in a local variable string input_file. Do not process the     file yet. Also write a '--help' and a '--output' target json file, default 'output.json'

## 3 - Creating terrain load factory




1. Battlefield Map
A map of at least 32x32 fields, where each
field represents a position on the battlefield.
Each position is either ground terrain, or
elevated terrain. Battle units can only
occupy ground terrain.
2. Battle Unit Position
A user-defined or randomly selected position
for a single battle unit.
3. Target Position
A user-defined or randomly chosen target position for the battle unit.

In the JSON file ...
- -1 represents an un-occupied ground terrain tile
- 3 represents elevated terrain (cannot be traversed by the battle unit)
- 8.3 represents the battle unit starting position ( only 1 )
- 0.5 represents the target position ( only 1 )


