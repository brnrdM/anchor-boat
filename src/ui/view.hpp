#pragma once

#include <raylib.h>

class TerrainGrid;

namespace anchor::ui {

struct View {
  int tile;
  int left;
  int top;
};

View compute_view(const TerrainGrid& terrain, int right_inset);
Rectangle tile_rect(const View& view, int x, int y);
Vector2 tile_center(const View& view, int x, int y);

}  // namespace anchor::ui
