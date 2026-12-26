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

  /** @brief Tells the views that every row is about to go.
   *
   * Until @ref end_clear the model changes in silence. The two may be nested, and
   * the views hear of the outer ones alone.
   */
  void begin_clear()
  {
    if(clearing_++ == 0)
    {
      this->beginResetModel();
    }
  }

  /** @brief Takes every object out, between @ref begin_clear and @ref end_clear */
  [[nodiscard]] auto take_all() -> std::vector<std::unique_ptr<Item>>
  {
    for(auto const& item : items_)
    {
      item->setParent(nullptr);
    }
    count = 0;
    return std::exchange(items_, {});
  }

  void end_clear()
  {
    if(--clearing_ > 0)
    {
      return;
    }
    const QPointer self = this;
    this->endResetModel();
    if(self)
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
      (void)take();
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
  int                                clearing_ = 0;
};
} // namespace outpost
