#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include "core/world.hpp"

class AnchorSimulation {
 public:
  explicit AnchorSimulation(std::unique_ptr<World> world);

  void step();
  bool complete() const;
  int ticks() const;
  std::size_t finished() const;
  const World& world() const;

 private:
  void solve_all();

  std::unique_ptr<World> world_;
  std::vector<int> finished_unit_ids_;
  int ticks_ = 0;
};
