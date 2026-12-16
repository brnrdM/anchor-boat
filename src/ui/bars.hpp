#pragma once

#include <raylib.h>

#include "frontend/anchor-playback.hpp"
#include "frontend/anchor-simulation.hpp"
#include "frontend/search-simulation.hpp"

namespace anchor::ui {

struct ControlsLayout {
  Rectangle pause;
  Rectangle step;
  Rectangle speed;
  Rectangle slower;
  Rectangle faster;
  Rectangle quit;
};

struct SimulateLayout {
  Rectangle skip;
  Rectangle pause;
  Rectangle step;
  Rectangle reset;
  Rectangle speed;
  Rectangle slower;
  Rectangle faster;
  Rectangle quit;
};

ControlsLayout controls_layout();
SimulateLayout simulate_layout();
bool clicked(Rectangle rect, bool enabled);

void draw_controls(const AnchorSimulation& simulation, const UiState& ui,
                   const Font& font);
void draw_simulate_controls(const SearchSimulation& simulation, int selected,
                            const UiState& ui, const Font& font);

}  // namespace anchor::ui
