#pragma once

#include <utility>

#include <raylib.h>

#include "core/battle-units.hpp"
#include "core/world.hpp"
#include "ui/view.hpp"

namespace anchor::ui {

void draw_terrain(const TerrainGrid& terrain, const View& view);
void draw_units(const World& world, const View& view);
void draw_search_overlay(const SearchSnapshot& search, int unit_id,
                         const View& view, std::pair<int, int> hovered);

}  // namespace anchor::ui
