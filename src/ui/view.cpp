#include "ui/view.hpp"

#include <algorithm>

#include "core/terrain.hpp"
#include "ui/theme.hpp"

namespace anchor::ui {

View compute_view(const TerrainGrid& terrain, int right_inset) {
  const int usable_width = GetScreenWidth() - right_inset;
  const int usable_height = GetScreenHeight() - kBarHeight;
  const int tile = std::max(1, std::min(usable_width / terrain.tile_width,
                                        usable_height / terrain.tile_height));
  return {tile, (usable_width - tile * terrain.tile_width) / 2,
          (usable_height - tile * terrain.tile_height) / 2};
}

Rectangle tile_rect(const View& view, int x, int y) {
  return {static_cast<float>(view.left + x * view.tile),
          static_cast<float>(view.top + y * view.tile),
          static_cast<float>(view.tile), static_cast<float>(view.tile)};
}

Vector2 tile_center(const View& view, int x, int y) {
  return {view.left + (x + 0.5f) * view.tile,
          view.top + (y + 0.5f) * view.tile};
}

}  // namespace anchor::ui
