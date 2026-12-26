#pragma once

#include <reflex/qt/qml.hpp>

#include <QtCore/qabstractitemmodel.h>
#include <QtCore/qobject.h>
#include <QtCore/qpointer.h>

#include <memory>
#include <utility>
#include <vector>

namespace qt = reflex::qt;

namespace outpost
{
/** @brief one enemy on the board, owned by its @ref CreepModel
 *
 * Positions are integers, in thousandths of a cell. The model is the parent as
 * well: QML takes ownership of a parentless object an invocable returns, and its
 * collector would delete the creep.
 */
class[[= qt::qml{.uncreatable = "CreepModel makes the creeps"}]] Creep : public qt::object<Creep>
{
public:
  using object::object;

  [[= qt::prop{.write = false}]] int x      = 0;
  [[= qt::prop{.write = false}]] int y      = 0;
  [[= qt::prop{.write = false}]] int health = 0;

  /** @brief emitted when @ref health runs out */
  signal<> died{this};

  /** @brief Puts the creep at @p to_x, @p to_y. */
  [[= qt::invocable]] void moveTo(int to_x, int to_y)
  {
    change(x, to_x, y, to_y);
  }
};

/** @brief the creeps alive, one row each, under the role `creep` */
class[[= qt::qml{}]] CreepModel : public qt::object<CreepModel, QAbstractListModel>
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

  /** @brief Appends a creep at @p x, @p y.
   *
   * @return the creep, or null when a slot told of it removed it already
   */
  [[= qt::invocable]] Creep* spawn(int x, int y, int health)
  {
    auto creep    = std::make_unique<Creep>(this);
    creep->x      = x;
    creep->y      = y;
    creep->health = health;

    const QPointer added = creep.get();
    const int      row   = rowCount();
    beginInsertRows({}, row, row);
    creeps_.push_back(std::move(creep));
    count = rowCount();
    endInsertRows();
    announce(count);
    return added;
  }

  /** @brief Removes the creep at @p row, which dies once every view has let go of it. */
  [[= qt::invocable]] void remove(int row)
  {
    if(row < 0 or row >= rowCount())
    {
      return;
    }
    beginRemoveRows({}, row, row);
    const auto gone = std::move(creeps_[row]);
    creeps_.erase(creeps_.begin() + row);
    count = rowCount();
    endRemoveRows();
    announce(count);
  }

private:
  std::vector<std::unique_ptr<Creep>> creeps_;
};
} // namespace outpost
