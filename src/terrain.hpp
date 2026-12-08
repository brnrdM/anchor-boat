#pragma once

#include <string>
#include <utility>
#include <vector>

// Loaded RiskyLab tilemap. A tile is walkable unless it is elevated terrain.
class TerrainGrid {
 public:
  // Minimum map size, in tiles.
  static constexpr int tile_min_width = 32;
  static constexpr int tile_min_height = 32;

  /**
   * @brief Create a terrain grid.
   * @param name Map name.
   * @param tile_width Width in tiles.
   * @param tile_height Height in tiles.
   * @param data Tile values, indexed [y][x].
   * @param start_x Start column.
   * @param start_y Start row.
   * @param target_x Target column.
   * @param target_y Target row.
   */
  TerrainGrid(std::string name, int tile_width, int tile_height,
              std::vector<std::vector<float>> data, int start_x, int start_y,
              int target_x, int target_y)
      : name(std::move(name)),
        tile_width(tile_width),
        tile_height(tile_height),
        data(std::move(data)),
        _start_x(start_x),
        _start_y(start_y),
        _target_x(target_x),
        _target_y(target_y) {}

  int start_x() const { return _start_x; }
  int start_y() const { return _start_y; }
  int target_x() const { return _target_x; }
  int target_y() const { return _target_y; }

  std::string name;
  const int tile_width;
  const int tile_height;
  std::vector<std::vector<float>> data;

 private:
  int _start_x;
  int _start_y;
  int _target_x;
  int _target_y;
};
