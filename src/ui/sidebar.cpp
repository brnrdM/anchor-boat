#include "ui/sidebar.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <utility>
#include <vector>

#include "ui/theme.hpp"

namespace anchor::ui {
namespace {

Rectangle panel_rect() {
  return {static_cast<float>(GetScreenWidth() - kPanelWidth), 0,
          static_cast<float>(kPanelWidth),
          static_cast<float>(GetScreenHeight() - kBarHeight)};
}

int hovered_row(Rectangle list, int scroll, std::size_t count) {
  if (!CheckCollisionPointRec(GetMousePosition(), list)) {
    return -1;
  }
  const int row =
      static_cast<int>((GetMousePosition().y - list.y) / kRowHeight) + scroll;
  return row >= 0 && static_cast<std::size_t>(row) < count ? row : -1;
}

void draw_unit_chips(const World& world, int selected, const Font& font) {
  for (const auto& [id, rect] : unit_chip_rects(world)) {
    const auto unit = world.units.find(id);
    if (unit == world.units.end()) {
      continue;
    }
    const Color color = unit_color(id, unit->second->state());
    const bool is_selected = id == selected;
    DrawRectangleRec(rect,
                     is_selected ? Fade(color, 0.9f) : Color{30, 32, 38, 255});
    DrawRectangleLinesEx(rect, 1.0f,
                         is_selected ? RAYWHITE : Fade(color, 0.6f));
    char label[8];
    std::snprintf(label, sizeof label, "%d", id);
    const float width = MeasureTextEx(font, label, kTableFontSize, 0).x;
    DrawTextEx(font, label,
               Vector2{rect.x + (rect.width - width) / 2,
                       rect.y + (rect.height - kTableFontSize) / 2},
               kTableFontSize, 0, RAYWHITE);
  }
}

}  // namespace

// Chips wrap six per row, so the sections below them move with unit count.
PanelLayout panel_layout(std::size_t unit_count) {
  const int chip_rows = std::max(1, static_cast<int>((unit_count + 5) / 6));
  PanelLayout layout{};
  layout.metrics_y = 42.0f + chip_rows * 32.0f + 8.0f;
  layout.divider1_y = layout.metrics_y + 66.0f;
  layout.open_header_y = layout.divider1_y + 8.0f;
  layout.open_top = layout.open_header_y + 22.0f;
  layout.open_rows = 11;
  layout.divider2_y = layout.open_top + layout.open_rows * kRowHeight + 10.0f;
  layout.closed_header_y = layout.divider2_y + 6.0f;
  layout.closed_top = layout.closed_header_y + 22.0f;
  const float legend_y =
      static_cast<float>(GetScreenHeight() - kBarHeight) - 24.0f;
  layout.closed_rows = std::max(
      1, static_cast<int>((legend_y - 8.0f - layout.closed_top) / kRowHeight));
  return layout;
}

Rectangle open_list_rect(const PanelLayout& layout) {
  const Rectangle panel = panel_rect();
  return {panel.x + kPanelPadding, layout.open_top,
          panel.width - 2 * kPanelPadding,
          layout.open_rows * static_cast<float>(kRowHeight)};
}

Rectangle closed_list_rect(const PanelLayout& layout) {
  const Rectangle panel = panel_rect();
  return {panel.x + kPanelPadding, layout.closed_top,
          panel.width - 2 * kPanelPadding,
          layout.closed_rows * static_cast<float>(kRowHeight)};
}

std::vector<std::pair<int, Rectangle>> unit_chip_rects(const World& world) {
  std::vector<std::pair<int, Rectangle>> chips;
  const Rectangle panel = panel_rect();
  int index = 0;
  for (const auto& entry : world.units) {
    const float x =
        panel.x + kPanelPadding + static_cast<float>((index % 6) * 40);
    const float y = 42.0f + static_cast<float>((index / 6) * 32);
    chips.emplace_back(entry.first, Rectangle{x, y, 34, 26});
    ++index;
  }
  return chips;
}

std::pair<int, int> hovered_search_tile(const SearchSnapshot& search,
                                        const PanelLayout& layout,
                                        int open_scroll, int closed_scroll) {
  const int open_row =
      hovered_row(open_list_rect(layout), open_scroll, search.open.size());
  if (open_row >= 0) {
    return {search.open[static_cast<std::size_t>(open_row)].x,
            search.open[static_cast<std::size_t>(open_row)].y};
  }

  const int closed_row = hovered_row(closed_list_rect(layout), closed_scroll,
                                     search.closed.size());
  if (closed_row >= 0) {
    const std::size_t index =
        search.closed.size() - 1 -
        static_cast<std::size_t>(closed_scroll + closed_row);
    return {search.closed[index].x, search.closed[index].y};
  }
  return {-1, -1};
}

void draw_sidebar(const SearchSimulation& simulation, int selected,
                  int open_scroll, int closed_scroll, const Font& font) {
  const Rectangle panel = panel_rect();
  DrawRectangleRec(panel, kPanelBackground);
  DrawRectangleLinesEx(panel, 1.0f, kPanelBorder);

  const float left = panel.x + kPanelPadding;
  const SearchSnapshot& search = simulation.view(selected);
  const GridAlgorithmPresentation presentation =
      grid_algorithm_presentation(search.algorithm);
  char title[64];
  std::snprintf(title, sizeof title, "Simulate - %s", presentation.name);
  DrawTextEx(font, title, Vector2{left, 10.0f}, kUiFontSize, 0, RAYWHITE);
  draw_unit_chips(simulation.world(), selected, font);

  const PanelLayout layout = panel_layout(simulation.world().units.size());
  char line[160];

  std::snprintf(line, sizeof line, "tick %d  %s", simulation.ticks(),
                search_state_label(search.state));
  DrawTextEx(font, line, Vector2{left, layout.metrics_y}, kTableFontSize, 0,
             LIGHTGRAY);

  std::snprintf(line, sizeof line, "open %zu  visited %zu", search.open.size(),
                search.closed.size());
  DrawTextEx(font, line, Vector2{left, layout.metrics_y + 20.0f},
             kTableFontSize, 0, LIGHTGRAY);

  const bool has_path = search.state == AbstractUnit::State::Moving ||
                        search.state == AbstractUnit::State::Finished;
  if (has_path) {
    std::snprintf(line, sizeof line, "path %zu",
                  simulation.world().units.at(selected)->history().size());
  } else {
    std::snprintf(line, sizeof line, "path -");
  }
  DrawTextEx(font, line, Vector2{left, layout.metrics_y + 40.0f},
             kTableFontSize, 0, LIGHTGRAY);

  DrawLineEx(Vector2{left, layout.divider1_y},
             Vector2{panel.x + panel.width - kPanelPadding, layout.divider1_y},
             1.0f, kPanelBorder);

  std::snprintf(line, sizeof line, "Open (%zu)", search.open.size());
  DrawTextEx(font, line, Vector2{left, layout.open_header_y},
             kTableFontSize + 2, 0, RAYWHITE);
  if (!search.open.empty() && presentation.show_next_priority) {
    std::snprintf(line, sizeof line, "%s %d", presentation.next_label,
                  search.open.front().priority);
    const float width = MeasureTextEx(font, line, kTableFontSize, 0).x;
    DrawTextEx(font, line,
               Vector2{panel.x + panel.width - kPanelPadding - width,
                       layout.open_header_y + 2.0f},
               kTableFontSize, 0, LIGHTGRAY);
  }

  const Rectangle open_list = open_list_rect(layout);
  BeginScissorMode(static_cast<int>(open_list.x), static_cast<int>(open_list.y),
                   static_cast<int>(open_list.width),
                   static_cast<int>(open_list.height));
  const int open_visible =
      std::min(layout.open_rows, static_cast<int>(search.open.size()));
  const int open_hover =
      hovered_row(open_list, open_scroll, search.open.size());
  for (int row = 0; row < open_visible; ++row) {
    const int index = open_scroll + row;
    if (index >= static_cast<int>(search.open.size())) {
      break;
    }
    const SearchFrontierEntry& entry =
        search.open[static_cast<std::size_t>(index)];
    Rectangle rect{open_list.x, open_list.y + row * kRowHeight, open_list.width,
                   static_cast<float>(kRowHeight)};
    if (index == 0) {
      DrawRectangleRec(rect, Fade(RAYWHITE, 0.08f));
    } else if (index == open_hover) {
      DrawRectangleRec(rect, Fade(RAYWHITE, 0.05f));
    }
    if (presentation.show_estimate && presentation.show_priority) {
      std::snprintf(line, sizeof line, "%d,%d  %s %d  h %d  f %d", entry.x,
                    entry.y, presentation.cost_label, entry.cost,
                    entry.estimate, entry.priority);
    } else {
      std::snprintf(line, sizeof line, "%d,%d  %s %d", entry.x, entry.y,
                    presentation.cost_label, entry.cost);
    }
    DrawTextEx(font, line, Vector2{rect.x + 4, rect.y + 3.0f}, kTableFontSize,
               0, index == 0 ? RAYWHITE : LIGHTGRAY);
  }
  EndScissorMode();

  DrawLineEx(Vector2{left, layout.divider2_y},
             Vector2{panel.x + panel.width - kPanelPadding, layout.divider2_y},
             1.0f, kPanelBorder);

  std::snprintf(line, sizeof line, "Closed (%zu)", search.closed.size());
  DrawTextEx(font, line, Vector2{left, layout.closed_header_y},
             kTableFontSize + 2, 0, RAYWHITE);

  const Rectangle closed_list = closed_list_rect(layout);
  BeginScissorMode(static_cast<int>(closed_list.x),
                   static_cast<int>(closed_list.y),
                   static_cast<int>(closed_list.width),
                   static_cast<int>(closed_list.height));
  const int closed_visible =
      std::min(layout.closed_rows, static_cast<int>(search.closed.size()));
  const int closed_hover =
      hovered_row(closed_list, closed_scroll, search.closed.size());
  for (int row = 0; row < closed_visible; ++row) {
    const int display = closed_scroll + row;
    if (display >= static_cast<int>(search.closed.size())) {
      break;
    }
    const std::size_t index =
        search.closed.size() - 1 - static_cast<std::size_t>(display);
    const SearchClosedEntry& entry = search.closed[index];
    Rectangle rect{closed_list.x, closed_list.y + row * kRowHeight,
                   closed_list.width, static_cast<float>(kRowHeight)};
    if (display == closed_hover) {
      DrawRectangleRec(rect, Fade(RAYWHITE, 0.05f));
    }
    if (entry.parent_x >= 0) {
      std::snprintf(line, sizeof line, "%d,%d  %s %d  from %d,%d", entry.x,
                    entry.y, presentation.cost_label, entry.cost,
                    entry.parent_x, entry.parent_y);
    } else {
      std::snprintf(line, sizeof line, "%d,%d  %s %d  start", entry.x, entry.y,
                    presentation.cost_label, entry.cost);
    }
    DrawTextEx(font, line, Vector2{rect.x + 4, rect.y + 3.0f}, kTableFontSize,
               0, display == 0 ? RAYWHITE : LIGHTGRAY);
  }
  EndScissorMode();

  const auto unit = simulation.world().units.find(selected);
  const Color legend_color = unit == simulation.world().units.end()
                                 ? RAYWHITE
                                 : unit_color(selected, unit->second->state());
  const float legend_y = panel.y + panel.height - 24.0f;
  float x = left;
  DrawRectangleRec(Rectangle{x, legend_y + 3.0f, 10.0f, 10.0f},
                   Fade(legend_color, 0.3f));
  x += 14.0f;
  DrawTextEx(font, "visited", Vector2{x, legend_y}, kTableFontSize, 0,
             LIGHTGRAY);
  x += MeasureTextEx(font, "visited", kTableFontSize, 0).x + 10.0f;

  DrawRectangleLinesEx(Rectangle{x, legend_y + 2.0f, 10.0f, 10.0f}, 1.0f,
                       Fade(legend_color, 0.95f));
  x += 14.0f;
  DrawTextEx(font, "frontier", Vector2{x, legend_y}, kTableFontSize, 0,
             LIGHTGRAY);
  x += MeasureTextEx(font, "frontier", kTableFontSize, 0).x + 10.0f;

  DrawCircleV(Vector2{x + 5.0f, legend_y + 7.0f}, 4.0f, legend_color);
  x += 12.0f;
  DrawTextEx(font, "expanded", Vector2{x, legend_y}, kTableFontSize, 0,
             LIGHTGRAY);
}

}  // namespace anchor::ui
