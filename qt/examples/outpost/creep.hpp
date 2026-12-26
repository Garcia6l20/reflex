#pragma once

#include <outpost/values.hpp>

#include <QtCore/qabstractitemmodel.h>
#include <QtCore/qobject.h>
#include <QtCore/qpointer.h>

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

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

  /** @brief what is left of the health, from 1 to 0 */
  [[= qt::prop{}, = qt::depends<^^health>]] double healthRatio() const
  {
    return double(health) / spec.health;
  }

  /** @brief whether the creep walks at half its speed */
  [[= qt::prop{}, = qt::depends<^^slowTicks>]] bool slowed() const
  {
    return slowTicks > 0;
  }

  /** @brief emitted once, when @ref health runs out. A slot may delete the creep. */
  signal<> died{this};

  /** @brief Takes @p damage off the health. */
  [[= qt::invocable]] void hit(int damage)
  {
    if(health == 0)
    {
      return;
    }
    const QPointer alive = this;
    const int      left  = std::max(0, health - damage);
    change(health, left);
    if(alive and left == 0)
    {
      died();
    }
  }

  /** @brief Slows the creep for the next @p ticks. */
  [[= qt::invocable]] void slow(int ticks)
  {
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

    travelled_ = std::min(end, travelled_ + (slowed() ? spec.speed / 2 : spec.speed));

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
  int travelled_ = 0;
};

/** @brief the creeps alive, one row each, under the role `creep` */
class[[= qt::qml{.uncreatable = "the game owns the creeps"}]] CreepModel
    : public qt::object<CreepModel, QAbstractListModel>
{
public:
  using object::object;

  static constexpr int creep_role = Qt::UserRole + 1;

  [[= qt::prop{.write = false}]] int count = 0;

  int rowCount(QModelIndex const& parent = {}) const override
  {
    return parent.isValid() ? 0 : int(creeps_.size());
  }

  QVariant data(QModelIndex const& index, int role) const override
  {
    if(not checkIndex(index, CheckIndexOption::IndexIsValid) or role != creep_role)
    {
      return {};
    }
    return QVariant::fromValue(creeps_[index.row()].get());
  }

  QHash<int, QByteArray> roleNames() const override
  {
    return {
        {creep_role, "creep"}
    };
  }

  /** @brief the creep at @p row, or null */
  [[= qt::invocable]] Creep* at(int row) const
  {
    return row >= 0 and row < rowCount() ? creeps_[row].get() : nullptr;
  }

  /** @brief the creeps of now, for a walk that may delete some of them */
  auto all() const -> std::vector<QPointer<Creep>>
  {
    std::vector<QPointer<Creep>> found;
    found.reserve(creeps_.size());
    for(auto const& creep : creeps_)
    {
      found.emplace_back(creep.get());
    }
    return found;
  }

  /** @brief Appends @p creep. */
  void add(std::unique_ptr<Creep> creep)
  {
    const QPointer self = this;
    const int      row  = rowCount();
    beginInsertRows({}, row, row);
    creeps_.push_back(std::move(creep));
    count = rowCount();
    endInsertRows();
    if(self)
    {
      announce(count);
    }
  }

  /** @brief Removes @p creep, which dies once every view has let go of it. */
  void remove(Creep const* creep)
  {
    const auto found = std::ranges::find(creeps_, creep, &std::unique_ptr<Creep>::get);
    if(found == creeps_.end())
    {
      return;
    }
    const QPointer self = this;
    const int      row  = int(found - creeps_.begin());
    beginRemoveRows({}, row, row);
    const auto gone = std::move(*found);
    gone->setParent(nullptr);
    creeps_.erase(found);
    count = rowCount();
    endRemoveRows();
    if(self)
    {
      announce(count);
    }
  }

private:
  std::vector<std::unique_ptr<Creep>> creeps_;
};
} // namespace outpost
