#pragma once

#include <raylib.h>

#include "core/battle-units.hpp"

namespace anchor::ui {

inline constexpr int kWindowWidth = 1280;
inline constexpr int kWindowHeight = 960;
inline constexpr int kBarHeight = 48;
inline constexpr int kPanelWidth = 340;
inline constexpr int kPanelPadding = 12;
inline constexpr int kTableFontSize = 13;
inline constexpr int kRowHeight = 20;
inline constexpr int kUiFontSize = 19;

inline constexpr Color kBackground{14, 16, 20, 255};
inline constexpr Color kPanelBackground{18, 20, 25, 255};
inline constexpr Color kPanelBorder{40, 44, 52, 255};
inline constexpr Color kGroundColor{28, 31, 38, 255};
inline constexpr Color kElevatedColor{78, 82, 94, 255};
inline constexpr Color kGridColor{18, 20, 24, 255};
inline constexpr Color kStartColor{80, 210, 110, 255};
inline constexpr Color kTargetColor{230, 80, 70, 255};
inline constexpr Color kFailedColor{130, 130, 130, 255};
inline constexpr Color kButtonFill{44, 48, 56, 255};
inline constexpr Color kButtonHover{70, 74, 84, 255};
inline constexpr Color kButtonBorder{90, 94, 104, 255};
struct GridAlgorithmPresentation {
  const char* name;
  bool show_cost;
  bool show_estimate;
  bool show_priority;
  bool show_next_priority;
  const char* cost_label;
  const char* next_label;
};

constexpr GridAlgorithmPresentation grid_algorithm_presentation(
    GridAlgorithm algorithm) {
  switch (algorithm) {
    case GridAlgorithm::AStar:
      return {grid_algorithm_name(GridAlgorithm::AStar),
              true,
              true,
              true,
              true,
              "g",
              "next f"};
    case GridAlgorithm::Dijkstra:
      return {grid_algorithm_name(GridAlgorithm::Dijkstra),
              true,
              false,
              false,
              true,
              "g",
              "next g"};
    case GridAlgorithm::Bfs:
      return {grid_algorithm_name(GridAlgorithm::Bfs),
              false,
              false,
              false,
              true,
              "depth",
              "front"};
    case GridAlgorithm::Dfs:
      return {grid_algorithm_name(GridAlgorithm::Dfs),
              false,
              false,
              false,
              true,
              "depth",
              "top"};
  }
  return {"unknown", false, false, false, false, "cost", ""};
}

Color unit_color(int id, AbstractUnit::State state);
const char* search_state_label(AbstractUnit::State state);
Font load_ui_font();

}  // namespace anchor::ui
