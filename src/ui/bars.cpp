#include "ui/bars.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdio>

#include "ui/theme.hpp"

namespace anchor::ui {
namespace {

constexpr int kControlsRight = 469;
constexpr int kSimControlsRight = 720;

void draw_button(Rectangle rect, const char* label, bool enabled,
                 const Font& font) {
  const bool hovered =
      enabled && CheckCollisionPointRec(GetMousePosition(), rect);
  DrawRectangleRec(rect, enabled ? (hovered ? kButtonHover : kButtonFill)
                                 : Color{30, 32, 38, 255});
  DrawRectangleLinesEx(rect, 1.0f, hovered ? RAYWHITE : kButtonBorder);
  const float width = MeasureTextEx(font, label, kUiFontSize, 0).x;
  DrawTextEx(font, label,
             Vector2{rect.x + (rect.width - width) / 2,
                     rect.y + (rect.height - kUiFontSize) / 2},
             kUiFontSize, 0, enabled ? RAYWHITE : GRAY);
}

void draw_speed_group(Rectangle group, Rectangle slower, Rectangle faster,
                      const UiState& ui, const Font& font) {
  const bool hovered = CheckCollisionPointRec(GetMousePosition(), group);
  DrawRectangleRec(group, Color{26, 28, 34, 255});
  DrawRectangleLinesEx(group, 1.0f, hovered ? RAYWHITE : kButtonBorder);

  const float text_y = group.y + (group.height - kUiFontSize) / 2;
  DrawTextEx(font, "Speed", Vector2{group.x + 8, text_y}, kUiFontSize, 0,
             LIGHTGRAY);

  char rate[16];
  std::snprintf(rate, sizeof rate, "%d/s", ui.ticks_per_second);
  const float label_width = MeasureTextEx(font, "Speed", kUiFontSize, 0).x;
  DrawTextEx(font, rate, Vector2{group.x + 8 + label_width + 8, text_y},
             kUiFontSize, 0, RAYWHITE);

  draw_button(slower, "-", true, font);
  draw_button(faster, "+", true, font);
}

void draw_status(const AnchorSimulation& simulation, const UiState& ui,
                 const Font& font) {
  const char* label =
      status_label(simulation.complete(), ui.playback == Playback::Paused);

  char status[256];
  std::snprintf(status, sizeof status, "tick %d  units %zu  finished %zu%s%s",
                simulation.ticks(), simulation.world().units.size(),
                simulation.finished(), label[0] ? "  " : "", label);

  const int x = std::max(
      kControlsRight + 10,
      GetScreenWidth() -
          static_cast<int>(MeasureTextEx(font, status, kUiFontSize, 0).x) - 10);
  const int y = GetScreenHeight() - (kBarHeight + kUiFontSize) / 2;
  DrawTextEx(font, status,
             Vector2{static_cast<float>(x), static_cast<float>(y)}, kUiFontSize,
             0, RAYWHITE);
}

void draw_search_status(const SearchSimulation& simulation, int selected,
                        const Font& font) {
  const SearchSnapshot& search = simulation.view(selected);
  const GridAlgorithmPresentation presentation =
      grid_algorithm_presentation(search.algorithm);
  const int last_cost = search.closed.empty() ? -1 : search.closed.back().cost;

  char status[256];
  if (presentation.show_cost) {
    std::snprintf(status, sizeof status,
                  "tick %d  expand %zu  open %zu  node (%d,%d)  g %d  %s",
                  simulation.ticks(), search.closed.size(), search.open.size(),
                  search.expanded.first, search.expanded.second, last_cost,
                  search_state_label(search.state));
  } else {
    std::snprintf(status, sizeof status,
                  "tick %d  expand %zu  open %zu  node (%d,%d)  %s",
                  simulation.ticks(), search.closed.size(), search.open.size(),
                  search.expanded.first, search.expanded.second,
                  search_state_label(search.state));
  }

  const int x = std::max(
      kSimControlsRight + 10,
      GetScreenWidth() -
          static_cast<int>(MeasureTextEx(font, status, kUiFontSize, 0).x) - 10);
  const int y = GetScreenHeight() - (kBarHeight + kUiFontSize) / 2;
  DrawTextEx(font, status,
             Vector2{static_cast<float>(x), static_cast<float>(y)}, kUiFontSize,
             0, RAYWHITE);
}

}  // namespace

ControlsLayout controls_layout() {
  const float y = GetScreenHeight() - kBarHeight + 8;
  const float height = kBarHeight - 16;
  Rectangle pause{10, y, 100, height};
  Rectangle step{pause.x + pause.width + 8, y, 70, height};
  Rectangle speed{step.x + step.width + 8, y, 195, height};
  Rectangle faster{speed.x + speed.width - 8 - 30, speed.y + 3, 30,
                   speed.height - 6};
  Rectangle slower{faster.x - 4 - 30, speed.y + 3, 30, speed.height - 6};
  Rectangle quit{speed.x + speed.width + 8, y, 70, height};
  return {pause, step, speed, slower, faster, quit};
}

SimulateLayout simulate_layout() {
  const float y = GetScreenHeight() - kBarHeight + 8;
  const float height = kBarHeight - 16;
  Rectangle pause{10, y, 100, height};
  Rectangle step{pause.x + pause.width + 8, y, 70, height};
  Rectangle reset{step.x + step.width + 8, y, 70, height};
  Rectangle speed{reset.x + reset.width + 8, y, 195, height};
  Rectangle faster{speed.x + speed.width - 8 - 30, speed.y + 3, 30,
                   speed.height - 6};
  Rectangle slower{faster.x - 4 - 30, speed.y + 3, 30, speed.height - 6};
  Rectangle skip{speed.x + speed.width + 8, y, 165, height};
  Rectangle quit{skip.x + skip.width + 8, y, 70, height};
  return {skip, pause, step, reset, speed, slower, faster, quit};
}

bool clicked(Rectangle rect, bool enabled) {
  return enabled && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
         CheckCollisionPointRec(GetMousePosition(), rect);
}

void draw_controls(const AnchorSimulation& simulation, const UiState& ui,
                   const Font& font) {
  const bool complete = simulation.complete();
  const ControlsLayout layout = controls_layout();

  DrawRectangle(0, GetScreenHeight() - kBarHeight, GetScreenWidth(), kBarHeight,
                Color{0, 0, 0, 170});
  draw_button(layout.pause, ui.playback == Playback::Running ? "Pause" : "Run",
              !complete, font);
  draw_button(layout.step, "Step", !complete, font);
  draw_speed_group(layout.speed, layout.slower, layout.faster, ui, font);
  draw_button(layout.quit, "Quit", true, font);
  draw_status(simulation, ui, font);
}

void draw_simulate_controls(const SearchSimulation& simulation, int selected,
                            const UiState& ui, const Font& font) {
  const bool complete = simulation.search_complete();
  const SimulateLayout layout = simulate_layout();

  DrawRectangle(0, GetScreenHeight() - kBarHeight, GetScreenWidth(), kBarHeight,
                Color{0, 0, 0, 170});
  draw_button(layout.pause, ui.playback == Playback::Running ? "Pause" : "Run",
              !complete, font);
  draw_button(layout.step, "Step", !complete, font);
  draw_button(layout.reset, "Reset", true, font);
  draw_speed_group(layout.speed, layout.slower, layout.faster, ui, font);
  draw_button(layout.skip, "Skip to playback", true, font);
  draw_button(layout.quit, "Quit", true, font);
  draw_search_status(simulation, selected, font);
}

}  // namespace anchor::ui
