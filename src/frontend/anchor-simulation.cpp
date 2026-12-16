#include "anchor-simulation.hpp"

#include <cassert>
#include <utility>

#include "core/terrain.hpp"

AnchorSimulation::AnchorSimulation(std::unique_ptr<World> world)
    : world_(std::move(world)) {
  assert(world_ != nullptr);
  solve_all();
}

void AnchorSimulation::solve_all() {
  TerrainGrid* terrain = world_->terrain();

  for (auto& [id, unit] : world_->units) {
    while (unit->state() == AbstractUnit::State::Ready ||
           unit->state() == AbstractUnit::State::Searching) {
      unit->step_algorithm(*terrain);
    }
    if (unit->state() == AbstractUnit::State::Finished ||
        unit->state() == AbstractUnit::State::Failed) {
      finished_unit_ids_.push_back(id);
    }
  }
}

void AnchorSimulation::step() {
  if (complete()) {
    return;
  }

  world_->poll(finished_unit_ids_);
  ++ticks_;
}

bool AnchorSimulation::complete() const {
  return finished_unit_ids_.size() >= world_->units.size();
}

int AnchorSimulation::ticks() const {
  return ticks_;
}

std::size_t AnchorSimulation::finished() const {
  return finished_unit_ids_.size();
}

const World& AnchorSimulation::world() const {
  return *world_;
}
