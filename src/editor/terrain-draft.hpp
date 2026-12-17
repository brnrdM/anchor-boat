#pragma once

#include <optional>
#include <string>
#include <vector>

#include "core/terrain.hpp"

/**
 * @brief Editable terrain in progress, before it is a valid TerrainGrid.
 *
 * Holds the same tile values as TerrainGrid, but does not enforce the gameplay
 * rules (minimum size, at least one start and target). Those are checked when
 * the saved file is loaded by TerrainGridFactory.
 */
class TerrainDraft {
 public:
  /**
   * @brief Load a draft from a JSON map file.
   * @param path Input JSON path.
   * @param error Receives a message on failure.
   * @return Draft, or nullopt on error.
   */
  static std::optional<TerrainDraft> load(const std::string& path,
                                          std::string& error);

  /**
   * @brief Create an all-ground square draft.
   * @param side Grid side in tiles; values below 2 are clamped to 2.
   * @param name Map name.
   * @return New draft.
   */
  static TerrainDraft make_new(int side, std::string name);

  /**
   * @brief Write the draft as a JSON map file, without validation.
   * @param path Output JSON path.
   * @param error Receives a message on failure.
   * @return True on success.
   */
  bool save(const std::string& path, std::string& error) const;

  /**
   * @brief Check whether the draft would load as a TerrainGrid.
   * @return Nullopt when loadable, else a short reason.
   */
  std::optional<std::string> validation_error() const;

  /**
   * @brief Grid width in tiles. @return Width.
   */
  int width() const { return _width; }

  /**
   * @brief Grid height in tiles. @return Height.
   */
  int height() const { return _height; }

  /**
   * @brief Read a tile. @param x Column. @param y Row.
   * @return Tile value, or kGround outside the grid.
   */
  float at(int x, int y) const;

  /**
   * @brief Write a tile. The only mutator; future undo records edits here.
   * @param x Column. @param y Row. @param value Tile value.
   */
  void paint(int x, int y, float value);

  /**
   * @brief Map name. @return Name.
   */
  const std::string& name() const { return _name; }

 private:
  TerrainDraft() = default;

  std::string _name;
  std::string _tileset;
  int _width = 0;
  int _height = 0;
  std::vector<float> _cells;  // Row-major, y * _width + x.
};
