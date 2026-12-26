#pragma once

#include <reflex/qt/qml.hpp>

#include <QtCore/qabstractitemmodel.h>
#include <QtCore/qpointer.h>

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

namespace qt = reflex::qt;

namespace outpost
{
/** @brief a list of objects it owns, one row each, under one role
 *
 * The model is the parent of the objects as well: QML takes ownership of a
 * parentless object an invocable returns, and its collector would delete it.
 */
template <typename Item>
class ObjectModel : public qt::object<ObjectModel<Item>, QAbstractListModel>
{
public:
  static constexpr int object_role = Qt::UserRole + 1;

  ObjectModel(QByteArray role, QObject* parent)
      : qt::object<ObjectModel, QAbstractListModel>(parent), role_{std::move(role)}
  {}

  [[= qt::prop{.write = false}]] int count = 0;

  int rowCount(QModelIndex const& parent = {}) const override
  {
    return parent.isValid() ? 0 : int(items_.size());
  }

  QVariant data(QModelIndex const& index, int role) const override
  {
    using enum QAbstractItemModel::CheckIndexOption;
    if(not this->checkIndex(index, IndexIsValid) or role != object_role)
    {
      return {};
    }
    return QVariant::fromValue(items_[index.row()].get());
  }

  QHash<int, QByteArray> roleNames() const override
  {
    return {
        {object_role, role_}
    };
  }

  /** @brief the object at @p row, or null */
  [[= qt::invocable]] Item* at(int row) const
  {
    return row >= 0 and row < rowCount() ? items_[row].get() : nullptr;
  }

  /** @brief the objects of now, for a walk that may delete some of them */
  auto all() const -> std::vector<QPointer<Item>>
  {
    std::vector<QPointer<Item>> found;
    found.reserve(items_.size());
    for(auto const& item : items_)
    {
      found.emplace_back(item.get());
    }
    return found;
  }

  /** @brief Appends @p item. */
  void add(std::unique_ptr<Item> item)
  {
    if(clearing_ > 0)
    {
      items_.push_back(std::move(item));
      count = rowCount();
      return;
    }
    const QPointer self = this;
    const int      row  = rowCount();
    this->beginInsertRows({}, row, row);
    items_.push_back(std::move(item));
    count = rowCount();
    this->endInsertRows();
    if(self)
    {
      this->announce(count);
    }
  }

  auto contains(Item const* item) const -> bool
  {
    return std::ranges::contains(items_, item, &std::unique_ptr<Item>::get);
  }

  /** @brief whether @p item has a row, for an object known to be alive or null
   *
   * One that was removed may live on, until every view has let go of it.
   */
  static auto held(Item const* item) -> bool
  {
    return item != nullptr and item->parent() != nullptr;
  }

  /** @brief Tells the views that every row is about to go.
   *
   * Until @ref end_clear the model changes in silence, and keeps what it removes.
   * The two may be nested, and the views hear of the outer ones alone.
   */
  void begin_clear()
  {
    if(clearing_++ == 0)
    {
      told_ = count;
      this->beginResetModel();
    }
  }

  /** @brief Removes every object, between @ref begin_clear and @ref end_clear */
  void remove_all()
  {
    for(auto& item : items_)
    {
      item->setParent(nullptr);
      gone_.push_back(std::move(item));
    }
    items_.clear();
    count = 0;
  }

  /** @brief Lets the views read the model again, then deletes what was removed. */
  void end_clear()
  {
    if(--clearing_ > 0)
    {
      return;
    }
    const QPointer self = this;
    const int      told = told_;
    const auto     gone = std::exchange(gone_, {});
    this->endResetModel();
    if(self and count != told)
    {
      this->announce(count);
    }
  }

  /** @brief Removes @p item, which dies once every view has let go of it.
   *
   * @return whether it was there
   */
  bool remove(Item const* item)
  {
    const auto found = std::ranges::find(items_, item, &std::unique_ptr<Item>::get);
    if(found == items_.end())
    {
      return false;
    }
    const auto take = [&] {
      auto gone = std::move(*found);
      gone->setParent(nullptr);
      items_.erase(found);
      count = rowCount();
      return gone;
    };
    if(clearing_ > 0)
    {
      gone_.push_back(take());
      return true;
    }
    const QPointer self = this;
    const int      row  = int(found - items_.begin());
    this->beginRemoveRows({}, row, row);
    const auto gone = take();
    this->endRemoveRows();
    if(self)
    {
      this->announce(count);
    }
    return true;
  }

private:
  QByteArray                         role_;
  std::vector<std::unique_ptr<Item>> items_;
  std::vector<std::unique_ptr<Item>> gone_;
  int                                clearing_ = 0;
  int                                told_     = 0;
};
} // namespace outpost
