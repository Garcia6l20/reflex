#pragma once

#include <outpost/creep.hpp>

namespace outpost
{
/** @brief one shot of a mortar in the air, owned by its @ref ShellModel
 *
 * It lands where its target was when it was fired, whatever became of the target
 * and of the mortar.
 */
class[[= qt::qml{.uncreatable = "the mortars fire the shells"}]] Shell : public qt::object<Shell>
{
public:
  /** @brief how many ticks a shell flies */
  static constexpr int flight = 8;

  Shell(cell from, Creep const& target, int damage, int radius, QObject* parent)
      : object(parent), x{from.column * cell_units}, y{from.row * cell_units}, damage{damage},
        radius{radius}, from_x_{x}, from_y_{y}, to_x_{target.x}, to_y_{target.y}
  {}

  [[= qt::prop{.write = false}]] int x;
  [[= qt::prop{.write = false}]] int y;

  /** @brief the position in cells, for drawing */
  [[= qt::prop{}, = qt::depends<^^x>]] double column() const
  {
    return double(x) / cell_units;
  }
  [[= qt::prop{}, = qt::depends<^^y>]] double row() const
  {
    return double(y) / cell_units;
  }

  const int damage;
  const int radius;

  /** @brief Flies for one tick.
   *
   * @return whether the shell came down. A slot may have deleted it.
   */
  bool fly()
  {
    ++flown_;
    const bool landed = flown_ == flight;
    const int  now_x  = from_x_ + (to_x_ - from_x_) * flown_ / flight;
    const int  now_y  = from_y_ + (to_y_ - from_y_) * flown_ / flight;
    change(x, now_x, y, now_y);
    return landed;
  }

private:
  int from_x_;
  int from_y_;
  int to_x_;
  int to_y_;
  int flown_ = 0;
};

/** @brief the shells in the air, one row each, under the role `shell` */
class[[= qt::qml{.uncreatable = "the game owns the shells"}]] ShellModel
    : public qt::object<ShellModel, ObjectModel<Shell>>
{
public:
  explicit ShellModel(QObject* parent) : object("shell", parent)
  {}
};
} // namespace outpost
