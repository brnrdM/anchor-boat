#pragma once

// A battle unit spawned on the terrain start tile, heading for its target.
class BattleUnit {
 public:
  BattleUnit(int pos_x, int pos_y, int target_x, int target_y)
      : pos_x(pos_x), pos_y(pos_y), target_x(target_x), target_y(target_y) {}

 protected:
  int pos_x;
  int pos_y;
  int target_x;
  int target_y;
};
