#pragma once

#include <algorithm>
#include <iterator>

#include "anchor-simulation.hpp"

enum class Playback { Paused, Running };

inline constexpr int kDefaultTicksPerSecond = 8;
inline constexpr int kMaxCatchUpTicks = 8;

inline int next_speed(int speed, int direction) {
  static constexpr int kSpeeds[] = {1, 2, 4, 8, 16, 32, 60};
  int index = 0;
  for (int i = 0; i < static_cast<int>(std::size(kSpeeds)); ++i) {
    if (kSpeeds[i] == speed) {
      index = i;
      break;
    }
  }
  index = std::clamp(index + direction, 0,
                     static_cast<int>(std::size(kSpeeds)) - 1);
  return kSpeeds[index];
}

struct UiState {
  Playback playback = Playback::Paused;
  int ticks_per_second = kDefaultTicksPerSecond;
  double accumulator = 0.0;

  void change_speed(int direction) {
    ticks_per_second = next_speed(ticks_per_second, direction);
    accumulator = 0.0;
  }
};

inline const char* status_label(bool complete, bool paused) {
  if (complete) {
    return "DONE";
  }
  return paused ? "PAUSED" : "";
}

inline void advance_playback(AnchorSimulation& simulation, UiState& ui,
                             double frame_seconds) {
  if (ui.playback != Playback::Running || simulation.complete()) {
    return;
  }

  ui.accumulator += frame_seconds;
  const double period = 1.0 / ui.ticks_per_second;
  int stepped = 0;
  while (!simulation.complete() && ui.accumulator >= period &&
         stepped < kMaxCatchUpTicks) {
    simulation.step();
    ui.accumulator -= period;
    ++stepped;
  }
  if (stepped == kMaxCatchUpTicks) {
    ui.accumulator = 0.0;  // drop backlog after a stall
  }
}
