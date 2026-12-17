#pragma once

#include <array>
#include <cstdint>
#include <vector>

class TerrainDraft;

/**
 * @brief Per-pattern-class weights for WFC generation.
 *
 * The index is the number of wall cells in a 2x2 pattern. A non-positive
 * weight removes that pattern class; the default keeps the tight pattern set.
 */
struct WfcSettings {
  std::array<double, 5> wall_weights{0.0, 0.0, 3.0, 4.0, 0.8};
};

/**
 * @brief Allowed 2x2 pattern masks with the given wall count.
 *
 * Bit y*2+x is set for a wall cell. Two-wall checkerboard diagonals are
 * omitted because they tile into a checkerboard instead of a maze.
 *
 * @param wall_count Wall cells in the pattern, from 0 to 4.
 * @return Masks in ascending numeric order; empty for an invalid count.
 */
std::vector<std::uint8_t> wfc_pattern_masks(int wall_count);

/**
 * @brief Replace the draft's terrain with generated ground and walls.
 *
 * Uses a seeded Wave Function Collapse pass over binary 2x2 patterns, then
 * carves the ground components into one connected region. Any Start or Target
 * tiles are overwritten; the caller should ask the user to place them again.
 *
 * @param draft Draft to replace.
 * @param seed Random seed; the same seed, size, and weights produce the same
 * map.
 * @param settings Pattern-class weights.
 */
void generate_wfc(TerrainDraft& draft, std::uint32_t seed,
                  const WfcSettings& settings = WfcSettings{});
