#pragma once

#include <outpost/model.hpp>
#include <outpost/values.hpp>

#include <QtCore/qobject.h>
#include <QtCore/qpointer.h>

#include <algorithm>
#include <cstdint>

namespace outpost
{
/** @brief one enemy on the board, owned by its @ref CreepModel
 *
 * Positions are integers, in units of a cell. The model is the parent as well:
 * QML takes ownership of a parentless object an invocable returns, and its
 * collector would delete the creep.
 */
class[[= qt::qml{.uncreatable = "the game makes the creeps"}]] Creep : public qt::object<Creep>
{
public:
  Creep(creep_spec const& kind, QObject* parent) : object(parent), spec{kind}, health{kind.health}
  {
    x = board_path().front().column * cell_units;
    y = board_path().front().row * cell_units;
  }

  [[= qt::prop{}]] const creep_spec spec;

  [[= qt::prop{.write = false}]] int x         = 0;
  [[= qt::prop{.write = false}]] int y         = 0;
  [[= qt::prop{.write = false}]] int health    = 0;
  [[= qt::prop{.write = false}]] int slowTicks = 0;

  /** @brief the position in cells, for drawing */
  [[= qt::prop{}, = qt::depends<^^x>]] double column() const
  {
    return double(x) / cell_units;
  }
  [[= qt::prop{}, = qt::depends<^^y>]] double row() const
  {
    return double(y) / cell_units;
  }

  /** @brief what is left of the health, from 1 to 0 */
  [[= qt::prop{}, = qt::depends<^^health>]] double healthRatio() const
  {
    return double(health) / spec.health;
  }

  /** @brief whether the creep walks slower and takes half as much damage again */
  [[= qt::prop{}, = qt::depends<^^slowTicks>]] bool slowed() const
  {
    return slowTicks > 0;
  }

  /** @brief how far along the path the creep is */
  auto travelled() const -> int
  {
    return travelled_;
  }

  /** @brief whether the creep is at most @p distance away from a point */
  auto within(int distance, int from_x, int from_y) const -> bool
  {
    const std::int64_t dx = x - from_x;
    const std::int64_t dy = y - from_y;
    return dx * dx + dy * dy <= std::int64_t{distance} * distance;
  }

  /** @brief emitted once, when @ref health runs out. A slot may delete the creep. */
  signal<> died{this};

  /** @brief Takes a shot of @p damage.
   *
   * A slowed creep takes half as much again, rounded up. Then the armour comes off,
   * and at least 1 goes through.
   */
  [[= qt::invocable]] void hit(int damage)
  {
    if(health == 0)
    {
      return;
    }
    const QPointer alive = this;
    const int      raw   = slowed() ? damage + (damage + 1) / 2 : damage;
    const int      left  = std::max(0, health - std::max(1, raw - spec.armour));
    change(health, left);
    if(alive and left == 0)
    {
      died();
    }
  }

  /** @brief Slows the creep for the next @p ticks, unless it is a boss. */
  [[= qt::invocable]] void slow(int ticks)
  {
    if(spec.traits.testFlag(creep_spec::boss))
    {
      return;
    }
    change(slowTicks, std::max(slowTicks, ticks));
  }

  /** @brief Walks for one tick.
   *
   * @return whether the creep reached the end of the path. A slot may have deleted it.
   */
  bool walk()
  {
    auto const& path = board_path();
    const int   end  = int(path.size() - 1) * cell_units;

    travelled_ = std::min(end, travelled_ + pace());

    const bool  arrived = travelled_ == end;
    const int   within  = travelled_ % cell_units;
    cell const& from    = path[travelled_ / cell_units];
    cell const& to      = path[std::min(travelled_ / cell_units + 1, int(path.size()) - 1)];

    const int to_x = from.column * cell_units + (to.column - from.column) * within;
    const int to_y = from.row * cell_units + (to.row - from.row) * within;
    change(x, to_x, y, to_y, slowTicks, std::max(0, slowTicks - 1));
    return arrived;
  }

private:
  auto pace() const -> int
  {
    if(not slowed())
    {
      return spec.speed;
    }
    return spec.traits.testFlag(creep_spec::heavy) ? spec.speed * 3 / 4 : spec.speed / 2;
  }

  int travelled_ = 0;
};

/** @brief the creeps alive, one row each, under the role `creep` */
class[[= qt::qml{.uncreatable = "the game owns the creeps"}]] CreepModel
    : public qt::object<CreepModel, ObjectModel<Creep>>
{
public:
  explicit CreepModel(QObject* parent) : object("creep", parent)
  {}
};
} // namespace outpost
