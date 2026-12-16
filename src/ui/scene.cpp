#include "ui/scene.hpp"

#include <algorithm>
#include <cstddef>
#include <map>
#include <utility>
#include <vector>

#include "ui/theme.hpp"
#include "ui/view.hpp"

namespace anchor::ui {
namespace {

Color tile_color(float value) {
  return value == TerrainGrid::kElevated ? kElevatedColor : kGroundColor;
}

}  // namespace

void draw_terrain(const TerrainGrid& terrain, const View& view) {
  for (int y = 0; y < terrain.tile_height; ++y) {
    for (int x = 0; x < terrain.tile_width; ++x) {
      DrawRectangleRec(tile_rect(view, x, y), tile_color(terrain.data[y][x]));
      DrawRectangleLinesEx(tile_rect(view, x, y), 1.0f, kGridColor);
    }
  }

  const float inset = std::max(1.0f, view.tile * 0.2f);
  for (const auto& [x, y] : terrain.starts()) {
    Rectangle start = tile_rect(view, x, y);
    start.x += inset;
    start.y += inset;
    start.width -= 2 * inset;
    start.height -= 2 * inset;
    DrawRectangleLinesEx(start, std::max(1.0f, view.tile * 0.1f), kStartColor);
  }
  for (const auto& [x, y] : terrain.targets()) {
    const Vector2 center = tile_center(view, x, y);
    DrawCircleV(center, view.tile * 0.36f, Fade(kTargetColor, 0.3f));
    DrawCircleLinesV(center, view.tile * 0.36f, kTargetColor);
  }
}

void draw_units(const World& world, const View& view) {
  const float line_width = std::max(1.0f, view.tile * 0.06f);
  for (const auto& [id, unit] : world.units) {
    const Color color = unit_color(id, unit->state());
    const auto& path = unit->history();
    for (std::size_t i = 1; i < path.size(); ++i) {
      DrawLineEx(tile_center(view, path[i - 1].first, path[i - 1].second),
                 tile_center(view, path[i].first, path[i].second), line_width,
                 Fade(color, 0.35f));
    }
  }

  for (const auto& [id, unit] : world.units) {
    const Color color = unit_color(id, unit->state());
    const Vector2 position =
        tile_center(view, unit->position().first, unit->position().second);
    const float radius = view.tile * 0.3f;
    DrawCircleV(position, radius, color);
    DrawCircleLinesV(position, radius, kBackground);
    if (unit->state() == AbstractUnit::State::Finished) {
      DrawCircleLinesV(position, radius + 2.0f, RAYWHITE);
    }
  }
}

void draw_search_overlay(const SearchSnapshot& search, int unit_id,
                         const View& view, std::pair<int, int> hovered) {
  const Color color = unit_color(unit_id, search.state);

  for (const SearchClosedEntry& entry : search.closed) {
    DrawRectangleRec(tile_rect(view, entry.x, entry.y), Fade(color, 0.22f));
  }
  const float parent_width = std::max(1.0f, view.tile * 0.05f);
  for (const SearchClosedEntry& entry : search.closed) {
    if (entry.parent_x < 0 || entry.parent_y < 0) {
      continue;
    }
    DrawLineEx(tile_center(view, entry.x, entry.y),
               tile_center(view, entry.parent_x, entry.parent_y), parent_width,
               Fade(color, 0.5f));
  }

  const float inset = std::max(2.0f, view.tile * 0.1f);
  for (const SearchFrontierEntry& entry : search.open) {
    Rectangle rect = tile_rect(view, entry.x, entry.y);
    rect.x += inset;
    rect.y += inset;
    rect.width -= 2 * inset;
    rect.height -= 2 * inset;
    DrawRectangleLinesEx(rect, 2.0f, Fade(color, 0.95f));
  }

  if (search.expanded.first >= 0) {
    std::map<std::pair<int, int>, std::pair<int, int>> parents;
    for (const SearchClosedEntry& entry : search.closed) {
      if (entry.parent_x >= 0 && entry.parent_y >= 0) {
        parents.emplace(std::pair<int, int>{entry.x, entry.y},
                        std::pair<int, int>{entry.parent_x, entry.parent_y});
      }
    }

    std::vector<std::pair<int, int>> path;
    std::pair<int, int> current = search.expanded;
    std::size_t guard = 0;
    while (current.first >= 0 && guard++ < search.closed.size() + 1) {
      path.push_back(current);
      const auto parent = parents.find(current);
      if (parent == parents.end()) {
        break;
      }
      current = parent->second;
    }
    const float path_width = std::max(2.0f, view.tile * 0.08f);
    for (std::size_t i = 1; i < path.size(); ++i) {
      DrawLineEx(tile_center(view, path[i - 1].first, path[i - 1].second),
                 tile_center(view, path[i].first, path[i].second), path_width,
                 Fade(color, 0.95f));
    }
    const Vector2 center =
        tile_center(view, search.expanded.first, search.expanded.second);
    DrawCircleV(center, view.tile * 0.16f, RAYWHITE);
    DrawCircleLinesV(center, view.tile * 0.24f, color);
  }

  if (hovered.first >= 0 && hovered.second >= 0) {
    DrawRectangleLinesEx(tile_rect(view, hovered.first, hovered.second), 2.0f,
                         RAYWHITE);
  }
}

}  // namespace anchor::ui
