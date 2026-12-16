#pragma once

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

class TerrainGrid {
 public:
  // Minimum map size, in tiles.
  static constexpr int tile_min_width = 32;
  static constexpr int tile_min_height = 32;

  static constexpr float kGround = -1.0f;
  static constexpr float kElevated = 3.0f;
  static constexpr float kStart = 8.3f;
  static constexpr float kTarget = 0.5f;

  /**
   * @brief Check whether a tile can be entered.
   * @param x Column.
   * @param y Row.
   * @return False for out-of-bounds or elevated tiles.
   */
  bool is_walkable(int x, int y) const {
    if (x < 0 || y < 0 || x >= tile_width || y >= tile_height) {
      return false;
    }
    return data[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)] !=
           kElevated;
  }

  /**
   * @brief Create a terrain grid.
   * @param name Map name.
   * @param tile_width Width in tiles.
   * @param tile_height Height in tiles.
   * @param data Tile values, indexed [y][x].
   * @param starts Unit start positions.
   * @param targets One common target, or one target per start.
   */
  TerrainGrid(std::string name, int tile_width, int tile_height,
              std::vector<std::vector<float>> data,
              std::vector<std::pair<int, int>> starts,
              std::vector<std::pair<int, int>> targets)
      : name(std::move(name)),
        tile_width(tile_width),
        tile_height(tile_height),
        data(std::move(data)),
        _starts(std::move(starts)),
        _targets(std::move(targets)) {}

  /**
   * @brief Unit start positions. @return Start list.
   */
  const std::vector<std::pair<int, int>>& starts() const { return _starts; }

  /**
   * @brief Unit target positions. @return Target list.
   */
  const std::vector<std::pair<int, int>>& targets() const { return _targets; }

  std::string name;
  const int tile_width;
  const int tile_height;
  std::vector<std::vector<float>> data;

 private:
  std::vector<std::pair<int, int>> _starts;
  std::vector<std::pair<int, int>> _targets;
};
