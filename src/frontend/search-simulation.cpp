#include "search-simulation.hpp"

#include <cassert>
#include <sstream>
#include <utility>

#include "core/terrain.hpp"

SearchSimulation::SearchSimulation(std::unique_ptr<World> world,
                                   std::string map_path)
    : world_(std::move(world)), map_path_(std::move(map_path)) {
  assert(world_ != nullptr);
  reset_views();
}

void SearchSimulation::step() {
  if (world_ == nullptr) {
    return;
  }

  for (auto& [id, unit] : world_->units) {
    if (unit.state() != BattleUnit::State::Ready &&
        unit.state() != BattleUnit::State::Searching) {
      continue;
    }
    unit.step_algorithm(*world_->terrain());
  }
  ++ticks_;
  refresh_views();
}

bool SearchSimulation::search_complete() const {
  for (const auto& [id, unit] : world_->units) {
    if (unit.state() == BattleUnit::State::Ready ||
        unit.state() == BattleUnit::State::Searching) {
      return false;
    }
  }
  return true;
}

std::size_t SearchSimulation::found() const {
  std::size_t count = 0;
  for (const auto& [id, unit] : world_->units) {
    if (unit.state() == BattleUnit::State::Finished ||
        unit.state() == BattleUnit::State::Moving) {
      ++count;
    }
  }
  return count;
}

std::size_t SearchSimulation::failed() const {
  std::size_t count = 0;
  for (const auto& [id, unit] : world_->units) {
    if (unit.state() == BattleUnit::State::Failed) {
      ++count;
    }
  }
  return count;
}

std::unique_ptr<World> SearchSimulation::release_world() {
  if (world_ != nullptr) {
    TerrainGrid* terrain = world_->terrain();
    while (!search_complete()) {
      for (auto& [id, unit] : world_->units) {
        if (unit.state() == BattleUnit::State::Ready ||
            unit.state() == BattleUnit::State::Searching) {
          unit.step_algorithm(*terrain);
        }
      }
    }
  }
  return std::move(world_);
}

bool SearchSimulation::reset() {
  std::stringstream error;
  std::unique_ptr<World> world(WorldFactory::createWorld(map_path_, error));
  if (!world) {
    return false;
  }
  world_ = std::move(world);
  ticks_ = 0;
  reset_views();
  return true;
}

const UnitSearchView& SearchSimulation::view(int unit_id) const {
  static const UnitSearchView empty;
  const auto found_view = views_.find(unit_id);
  return found_view == views_.end() ? empty : found_view->second;
}

void SearchSimulation::reset_views() {
  views_.clear();
  for (const auto& [id, unit] : world_->units) {
    UnitSearchView view;
    view.state = unit.state();
    views_.insert_or_assign(id, std::move(view));
  }
}

void SearchSimulation::refresh_views() {
  for (auto& [id, unit] : world_->units) {
    UnitSearchView& view = views_[id];
    view.state = unit.state();
    view.expanded = unit.last_expanded();

    const std::pair<int, int> expanded = view.expanded;
    const bool recorded = !view.closed.empty() &&
                          view.closed.back().x == expanded.first &&
                          view.closed.back().y == expanded.second;
    if (expanded.first >= 0 && !recorded) {
      const std::pair<int, int> parent =
          unit.parent_at(expanded.first, expanded.second);
      view.closed.push_back({expanded.first, expanded.second,
                             unit.g_at(expanded.first, expanded.second),
                             parent.first, parent.second});
    }

    view.open.clear();
    for (const BattleUnit::OpenEntry& entry : unit.frontier()) {
      view.open.push_back({entry.x, entry.y, entry.g, entry.h, entry.f});
    }
  }
}
