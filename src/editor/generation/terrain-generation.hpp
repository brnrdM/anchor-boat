#pragma once

#include <cstdint>

class TerrainDraft;

/**
 * @brief Replace the draft's terrain with generated ground and walls.
 *
 * Uses a seeded Wave Function Collapse pass over binary 2x2 patterns, then
 * carves the ground components into one connected region. Any Start or Target
 * tiles are overwritten; the caller should ask the user to place them again.
 *
 * @param draft Draft to replace.
 * @param seed Random seed; the same seed and draft size produce the same map.
 */
void generate_wfc(TerrainDraft& draft, std::uint32_t seed);
