#pragma once

#include <cstddef>
#include <utility>
#include <vector>

#include <raylib.h>

#include "core/battle-units.hpp"
#include "core/world.hpp"
#include "frontend/search-simulation.hpp"

namespace anchor::ui {

struct PanelLayout {
  float metrics_y;
  float divider1_y;
  float open_header_y;
  float open_top;
  int open_rows;
  float divider2_y;
  float closed_header_y;
  float closed_top;
  int closed_rows;
};

PanelLayout panel_layout(std::size_t unit_count);
Rectangle open_list_rect(const PanelLayout& layout);
Rectangle closed_list_rect(const PanelLayout& layout);
std::vector<std::pair<int, Rectangle>> unit_chip_rects(const World& world);
std::pair<int, int> hovered_search_tile(const SearchSnapshot& search,
                                        const PanelLayout& layout,
                                        int open_scroll, int closed_scroll);
void draw_sidebar(const SearchSimulation& simulation, int selected,
                  int open_scroll, int closed_scroll, const Font& font);

}  // namespace anchor::ui
