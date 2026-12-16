#include "search-simulation.hpp"

#include <cassert>
#include <sstream>
#include <utility>

#include "core/terrain.hpp"

SearchSimulation::SearchSimulation(std::unique_ptr<World> world,
                                   std::string map_path)
    : world_(std::move(world)), map_path_(std::move(map_path)) {
  assert(world_ != nullptr);
  algorithm_ = world_->algorithm();
  reset_views();
}

void SearchSimulation::step() {
  if (world_ == nullptr) {
    return;
  }

  for (auto& [id, unit] : world_->units) {
    if (unit->state() != AbstractUnit::State::Ready &&
        unit->state() != AbstractUnit::State::Searching) {
      continue;
    }
    unit->step_algorithm(*world_->terrain());
  }
  ++ticks_;
  refresh_views();
}

bool SearchSimulation::search_complete() const {
  for (const auto& [id, unit] : world_->units) {
    if (unit->state() == AbstractUnit::State::Ready ||
        unit->state() == AbstractUnit::State::Searching) {
      return false;
    }
  }
  return true;
}

std::size_t SearchSimulation::found() const {
  std::size_t count = 0;
  for (const auto& [id, unit] : world_->units) {
    if (unit->state() == AbstractUnit::State::Finished ||
        unit->state() == AbstractUnit::State::Moving) {
      ++count;
    }
  }
  return count;
}

std::size_t SearchSimulation::failed() const {
  std::size_t count = 0;
  for (const auto& [id, unit] : world_->units) {
    if (unit->state() == AbstractUnit::State::Failed) {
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
        if (unit->state() == AbstractUnit::State::Ready ||
            unit->state() == AbstractUnit::State::Searching) {
          unit->step_algorithm(*terrain);
        }
      }
    }
  }
  return std::move(world_);
}

bool SearchSimulation::reset() {
  std::stringstream error;
  std::unique_ptr<World> world(
      WorldFactory::createWorld(map_path_, algorithm_, error));
  if (!world) {
    return false;
  }
  world_ = std::move(world);
  ticks_ = 0;
  reset_views();
  return true;
}

const SearchSnapshot& SearchSimulation::view(int unit_id) const {
  static const SearchSnapshot empty;
  const auto found_view = views_.find(unit_id);
  return found_view == views_.end() ? empty : found_view->second;
}

void SearchSimulation::reset_views() {
  views_.clear();
  for (const auto& [id, unit] : world_->units) {
    SearchSnapshot view;
    view.state = unit->state();
    view.algorithm = unit->algorithm();
    views_.insert_or_assign(id, std::move(view));
  }
}

void SearchSimulation::refresh_views() {
  for (const auto& [id, unit] : world_->units) {
    views_[id] = unit->snapshot();
  }
}
