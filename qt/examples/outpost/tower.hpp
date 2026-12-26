#pragma once

#include <outpost/creep.hpp>

#include <reflex/enum.hpp>

#include <QtCore/qstring.h>

#include <algorithm>
#include <array>
#include <cstdint>

namespace outpost
{
class Game;

/** @brief a tower on its cell, which shoots at one creep at a time */
class[[= qt::qml{.uncreatable = "the game builds the towers"}]] Tower : public qt::object<Tower>
{
  friend qt::access<Tower>;

public:
  enum class Kind
  {
    gun,
    frost,
    mortar
  };

  enum class TargetMode
  {
    first,
    last,
    strongest
  };

  static constexpr int last_level = 3;

  Tower(Game& game, Kind kind, cell place, shot_stats const& shot);

  [[= qt::prop{}]] const Kind    kind;
  [[= qt::prop{}]] const cell    place;
  [[= qt::prop{}]] const QString name;

  [[= qt::prop{}]] TargetMode mode = TargetMode::first;

  [[= qt::prop{.write = false}]] int level = 1;

  [[= qt::prop{.write = false}]] shot_stats stats;

  /** @brief the creep the tower shoots at, or null */
  [[= qt::prop{.write = false}]] Creep* target = nullptr;

  /** @brief the damage to one creep in a second at normal speed */
  [[= qt::prop{}, = qt::depends<^^stats>]] int damagePerSecond() const
  {
    return stats.damage * 25 / stats.period;
  }

  [[= qt::notifier<^^stats>, = qt::notifier<^^damagePerSecond>]] signal<> statsChanged{this};

  /** @brief how far the tower reaches, in units of a cell */
  [[= qt::prop{}, = qt::depends<^^level>]] virtual int range() const
  {
    return stats.range + (level - 1) * cell_units / 2;
  }

  /** @brief the range in cells, for drawing */
  [[= qt::prop{}, = qt::depends<^^range>]] double reach() const
  {
    return double(range()) / cell_units;
  }

  /** @brief what the next level costs, 0 at the last one */
  [[= qt::prop{}, = qt::depends<^^level>]] virtual int upgradeCost() const
  {
    return level == last_level ? 0 : 20 * level;
  }

  [[= qt::prop{}, = qt::depends<^^level>]] int sellValue() const;

  /** @brief whether there is a next level and the gold for it, in a game that goes on */
  [[= qt::prop{}, = qt::depends<^^level>]] bool canUpgrade() const;

  /** @brief emitted at each shot, with the creep it is aimed at */
  signal<Creep*> fired{this};

  /** @brief Goes up one level. */
  void improve()
  {
    const QPointer self = this;
    ++level;
    strengthen();
    if(self)
    {
      announce(level, stats);
    }
  }

  /** @brief Aims and shoots for one tick. A slot may delete the tower. */
  void act();

protected:
  /** @brief Changes the stats for the level just reached, which @ref improve announces. */
  virtual void strengthen()
  {
    stats.damage += (stats.damage + 1) / 2;
  }

  /** @brief whether a shot does anything to @p creep */
  virtual auto affects(Creep const& creep) const -> bool
  {
    return creep.health > 0;
  }

  /** @brief Shoots at @p creep, the last thing the tower does in a tick. */
  virtual void shoot(Creep& creep)
  {
    creep.hit(stats.damage);
  }

  static auto reaches(Creep const& creep, int from_x, int from_y, int distance) -> bool
  {
    const std::int64_t dx = creep.x - from_x;
    const std::int64_t dy = creep.y - from_y;
    return dx * dx + dy * dy <= std::int64_t{distance} * distance;
  }

  Game& game_;

private:
  [[= qt::listener<^^mode>]] void forget()
  {
    aim(nullptr);
  }

  void aim(Creep* creep)
  {
    disconnect(lost_);
    if(creep != nullptr)
    {
      lost_ = connect(creep, &QObject::destroyed, this, [this] { change(target, nullptr); });
    }
    change(target, creep);
  }

  auto in_range(Creep const& creep) const -> bool
  {
    return reaches(creep, place.column * cell_units, place.row * cell_units, range());
  }

  auto choose() const -> Creep*;

  QMetaObject::Connection lost_;
  int                     wait_ = 0;
};

/** @brief hits one creep */
class[[= qt::qml{.uncreatable = "the game builds the towers"}]] Gun : public qt::object<Gun, Tower>
{
public:
  static constexpr shot_stats shot{{}, 5, 10, 2500};

  Gun(Game& game, cell place) : object(game, Kind::gun, place, shot)
  {}
};

/** @brief slows one creep and does no damage */
class[[= qt::qml{.uncreatable = "the game builds the towers"}]] Frost
    : public qt::object<Frost, Tower>
{
public:
  static constexpr shot_stats shot{{}, 0, 20, 2000};

  Frost(Game& game, cell place) : object(game, Kind::frost, place, shot)
  {
    connect(this, &Tower::level, this, [this] { announce<"hold">(); });
  }

  /** @brief for how many ticks a shot slows */
  [[= qt::prop{}]] int hold() const
  {
    return 5 + 10 * level;
  }
  [[= qt::notifier<^^hold>]] signal<int> holdChanged{this};

protected:
  auto affects(Creep const& creep) const -> bool override
  {
    return not creep.spec.immune.testFlag(creep_spec::to_slow);
  }

  void shoot(Creep& creep) override
  {
    creep.slow(hold());
  }
};

/** @brief hits every creep around its target */
class[[= qt::qml{.uncreatable = "the game builds the towers"}]] Mortar
    : public qt::object<Mortar, Tower>
{
public:
  static constexpr splash_stats shot{{{{}, 8, 40, 3000}}, 1000};

  Mortar(Game& game, cell place) : object(game, Kind::mortar, place, shot), radius{shot.radius}
  {}

  [[= qt::prop{.write = false}]] int radius;

  /** @brief the damage in a second to all the creeps a shot covers, one per cell
   *
   * Every change of @ref stats comes with one of @ref radius, which announces this.
   */
  [[= qt::prop{}, = qt::depends<^^radius>]] int splashPerSecond() const
  {
    return damagePerSecond() * (cell_units + 2 * radius) / cell_units;
  }

  int range() const override
  {
    return stats.range + (level - 1) * cell_units;
  }

  int upgradeCost() const override
  {
    return 2 * object::upgradeCost();
  }

protected:
  void strengthen() override
  {
    Tower::strengthen();
    change(radius, radius + cell_units / 2);
  }

  void shoot(Creep& creep) override;
};

/** @brief the towers on the board, one row each, under the role `tower` */
class[[= qt::qml{.uncreatable = "the game owns the towers"}]] TowerModel
    : public qt::object<TowerModel, ObjectModel<Tower>>
{
public:
  explicit TowerModel(QObject* parent) : object("tower", parent)
  {}
};

/** @brief the price of a new tower of @p kind */
constexpr auto price_of(Tower::Kind kind) -> int
{
  constexpr std::array prices{30, 30, 40};
  return prices[int(kind)];
}

inline auto name_of(Tower::Kind kind) -> QString
{
  const auto name = reflex::enum_value_name(kind);
  return QString::fromUtf8(name.data(), qsizetype(name.size()));
}

/** @brief one purchase: a new tower, or the next level of the one that stands there */
struct build_step
{
  Tower::Kind kind;
  cell        place;
};

/** @brief what to buy, in order and as soon as the gold allows, to win without a leak */
inline constexpr std::array build_order{
    build_step{Tower::Kind::gun,    {7, 0} },
    build_step{Tower::Kind::mortar, {6, 0} },
    build_step{Tower::Kind::mortar, {8, 3} },
    build_step{Tower::Kind::gun,    {5, 0} },
    build_step{Tower::Kind::mortar, {5, 7} },
    build_step{Tower::Kind::frost,  {0, 4} },
    build_step{Tower::Kind::mortar, {8, 3} },
    build_step{Tower::Kind::gun,    {5, 0} },
    build_step{Tower::Kind::gun,    {7, 0} },
    build_step{Tower::Kind::gun,    {10, 3}},
    build_step{Tower::Kind::frost,  {0, 4} },
    build_step{Tower::Kind::gun,    {6, 2} },
    build_step{Tower::Kind::mortar, {8, 2} },
    build_step{Tower::Kind::gun,    {4, 7} },
    build_step{Tower::Kind::mortar, {11, 1}},
    build_step{Tower::Kind::gun,    {11, 4}},
    build_step{Tower::Kind::gun,    {11, 1}},
    build_step{Tower::Kind::mortar, {6, 3} },
    build_step{Tower::Kind::mortar, {5, 7} },
    build_step{Tower::Kind::frost,  {6, 7} },
};

/** @brief a kind of tower in the shop */
class[[= qt::qml{.uncreatable = "the game fills the shop"}]] Offer : public qt::object<Offer>
{
public:
  Offer(Game& game, Tower::Kind kind);

  [[= qt::prop{}]] const Tower::Kind kind;
  [[= qt::prop{}]] const QString     name;
  [[= qt::prop{}]] const int         price;

  /** @brief whether the game has the gold for it */
  [[= qt::prop{}]] bool                         affordable() const;
  [[= qt::notifier<^^affordable>]] signal<bool> affordableChanged{this};

private:
  Game& game_;
};
} // namespace outpost
