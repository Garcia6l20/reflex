#pragma once

#include <reflex/enum.hpp>
#include <reflex/qt/qml.hpp>

#include <QtCore/qflags.h>
#include <QtCore/qlist.h>
#include <QtCore/qstring.h>
#include <QtCore/qstringlist.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace qt = reflex::qt;

namespace [[= qt::publish, = qt::qml{.name = "Outpost"}]] outpost
{
/** @brief how finely a cell is divided, for positions, distances and speeds */
inline constexpr int cell_units = 1000;

inline constexpr int board_columns = 12;
inline constexpr int board_rows    = 8;

/** @brief a place on the board, in cells, which QML writes as `{ column: 1, row: 2 }` */
struct[[= qt::publish, = qt::qml{.name = "cell"}]] cell
{
  [[= qt::prop{}]] int column = 0;
  [[= qt::prop{}]] int row    = 0;

  bool operator==(cell const&) const = default;
};

constexpr auto on_board(cell place) -> bool
{
  return place.column
      >= 0
     and place.column
       < board_columns
     and place.row
      >= 0
     and place.row
       < board_rows;
}

/** @brief what makes one kind of creep, speed in units of a cell per tick */
struct[[= qt::publish, = qt::qml{.name = "creepSpec"}]] creep_spec
{
  std::string_view title;

  [[= qt::prop{}]] int health = 0;
  [[= qt::prop{}]] int speed  = 0;
  [[= qt::prop{}]] int bounty = 0;

  /** @brief the lives it takes when it gets through */
  [[= qt::prop{}]] int toll = 1;

  /** @brief how wide it is drawn, in cells */
  [[= qt::prop{}]] double size = 0.42;

  /** @brief what each hit loses, down to a damage of 1 */
  [[= qt::prop{}]] int armour = 0;

  /** @brief how little a frost tower slows the creep: `heavy` by a quarter, `boss` by nothing */
  enum Trait
  {
    ordinary = 0,
    heavy    = 1,
    boss     = 2
  };
  using Traits = QFlags<Trait>;

  [[= qt::prop{}]] Traits traits = ordinary;

  [[= qt::prop{}]] QString name() const
  {
    return QString::fromUtf8(title.data(), qsizetype(title.size()));
  }

  /** @brief what the player should know before it comes, empty for a creep like most */
  [[= qt::prop{}]] QString notes() const
  {
    QStringList said;
    if(armour > 0)
    {
      said.push_back(QStringLiteral("armour %1").arg(armour));
    }
    if(speed >= 150)
    {
      said.push_back(QStringLiteral("fast"));
    }
    if(traits.testFlag(heavy))
    {
      said.push_back(QStringLiteral("heavy"));
    }
    if(traits.testFlag(boss))
    {
      said.push_back(QStringLiteral("never slowed"));
    }
    return said.join(QStringLiteral(", "));
  }

  bool operator==(creep_spec const&) const = default;
};

inline constexpr creep_spec grunt{.title = "grunt", .health = 20, .speed = 100, .bounty = 3};
inline constexpr creep_spec runner{.title = "runner", .health = 12, .speed = 200, .bounty = 3};
inline constexpr creep_spec brute{
    .title  = "brute",
    .health = 180,
    .speed  = 50,
    .bounty = 5,
    .toll   = 2,
    .size   = 0.6,
    .armour = 7,
    .traits = creep_spec::heavy};
inline constexpr creep_spec armoured{
    .title  = "armoured brute",
    .health = 250,
    .speed  = 50,
    .bounty = 6,
    .toll   = 2,
    .size   = 0.66,
    .armour = 12,
    .traits = creep_spec::heavy};
inline constexpr creep_spec boss{
    .title  = "boss",
    .health = 400,
    .speed  = 40,
    .bounty = 60,
    .toll   = 10,
    .size   = 0.8,
    .armour = 3,
    .traits = creep_spec::boss};

/** @brief what a tower does, period in ticks and range in units of a cell */
struct[[= qt::qml{.name = "shotStats"}]] shot_stats : qt::gadget<shot_stats>
{
  [[= qt::prop{}]] int damage = 0;
  [[= qt::prop{}]] int period = 1;
  [[= qt::prop{}]] int range  = 0;

  bool operator==(shot_stats const& other) const
  {
    return damage == other.damage and period == other.period and range == other.range;
  }
};

enum class TowerKind
{
  gun,
  frost,
  mortar
};

/** @brief the price of a new tower of @p kind */
constexpr auto price_of(TowerKind kind) -> int
{
  constexpr std::array prices{25, 30, 45};
  return prices[int(kind)];
}

inline auto name_of(TowerKind kind) -> QString
{
  const auto name = reflex::enum_value_name(kind);
  return QString::fromUtf8(name.data(), qsizetype(name.size()));
}

/** @brief a shot that reaches every creep around the place where it lands */
struct[[= qt::qml{.name = "splashStats"}]] splash_stats : qt::gadget<splash_stats, shot_stats>
{
  [[= qt::prop{}]] int radius = 0;
};

/** @brief creeps of one kind: @p count of them, one every @p spacing ticks, the first after @p
 * delay, along the @p road */
struct[[= qt::publish, = qt::qml{.name = "creepGroup"}]] creep_group
{
  [[= qt::prop{}]] creep_spec creep;
  [[= qt::prop{}]] int        count   = 0;
  int                         spacing = 1;
  int                         delay   = 0;

  /** @brief which road of the map it takes */
  int road = 0;

  constexpr auto enters(int tick) const -> bool
  {
    const int since = tick - delay;
    return since >= 0 and since % spacing == 0 and since / spacing < count;
  }

  bool operator==(creep_group const&) const = default;
};

/** @brief one wave: groups that enter side by side, those without a creep left out */
using wave_spec = std::array<creep_group, 3>;

constexpr auto size_of(wave_spec const& wave) -> int
{
  return std::ranges::fold_left(
      wave, 0, [](int sum, creep_group const& group) { return sum + group.count; });
}

/** @brief a board to play on: the ways in, what the player starts with and the waves
 *
 * A road is given by its corners. A group of creeps enters by the road it names.
 */
struct[[= qt::publish, = qt::qml{.name = "mapSpec"}]] map_spec
{
  std::string_view title;

  /** @brief the version of the balance of this map, since games of two versions do not compare */
  int rules = 1;

  [[= qt::prop{}]] int gold  = 100;
  [[= qt::prop{}]] int lives = 20;

  std::span<std::span<cell const> const> roads;
  std::span<wave_spec const>             waves;

  [[= qt::prop{}]] QString name() const
  {
    return QString::fromUtf8(title.data(), qsizetype(title.size()));
  }
};

namespace the_bend
{
inline constexpr cell road[] = {
    {0,  1},
    {9,  1},
    {9,  4},
    {2,  4},
    {2,  6},
    {11, 6}
};
inline constexpr std::span<cell const> roads[] = {road};
inline constexpr wave_spec             waves[] = {
    wave_spec{{{grunt, 3, 10}}},
    wave_spec{{{grunt, 6, 8}}},
    wave_spec{{{runner, 6, 8}}},
    wave_spec{{{grunt, 12, 7}, {runner, 5, 4, 20}, {brute, 1, 1, 40}}},
    wave_spec{{{brute, 2, 40}, {grunt, 14, 10, 20}}},
    wave_spec{{{runner, 3, 8}, {brute, 2, 26}, {armoured, 1, 1, 30}}},
    wave_spec{{{grunt, 32, 12, 10}, {brute, 4, 12}, {armoured, 1, 1, 40}}},
    wave_spec{{{grunt, 23, 5}, {brute, 6, 20}, {armoured, 1, 1, 10}}},
    wave_spec{{{runner, 13, 3, 20}, {brute, 2, 20, 10}, {armoured, 5, 22}}},
    wave_spec{{{boss, 1}, {armoured, 7, 40, 30}, {runner, 12, 9, 60}}},
};
} // namespace the_bend

namespace two_gates
{
inline constexpr cell upper[] = {
    {0,  1},
    {8,  1},
    {8,  3},
    {10, 3},
    {10, 6},
    {6,  6},
    {6,  7},
    {11, 7}
};
inline constexpr cell lower[] = {
    {0,  6},
    {4,  6},
    {4,  3},
    {10, 3},
    {10, 6},
    {6,  6},
    {6,  7},
    {11, 7}
};
inline constexpr std::span<cell const> roads[] = {upper, lower};
inline constexpr wave_spec             waves[] = {
    wave_spec{{{grunt, 3, 10}}},
    wave_spec{{{grunt, 3, 8}, {grunt, 3, 8, 10, 1}}},
    wave_spec{{{runner, 7, 3, 15}, {runner, 1, 1, 0, 1}}},
    wave_spec{{{grunt, 1}, {runner, 2, 7, 40, 1}, {brute, 1, 1, 35, 1}}},
    wave_spec{{{grunt, 11, 11, 15, 1}, {brute, 1, 1, 20}, {brute, 1, 1, 0, 1}}},
    wave_spec{{{runner, 1, 1, 35}, {brute, 1, 1, 0, 1}, {armoured, 2, 26, 35}}},
    wave_spec{{{grunt, 31, 4}, {brute, 3, 38, 5, 1}, {armoured, 1, 1, 35}}},
    wave_spec{{{grunt, 23, 8, 30, 1}, {brute, 4, 30}, {armoured, 1, 1, 25, 1}}},
    wave_spec{{{runner, 15, 7, 0, 1}, {brute, 7, 10, 10}, {armoured, 1, 1, 50, 1}}},
    wave_spec{{{boss, 1}, {armoured, 6, 24, 60, 1}, {runner, 16, 3}}},
};
} // namespace two_gates

namespace the_shortcut
{
inline constexpr cell road[] = {
    {0,  2},
    {6,  2},
    {6,  5},
    {11, 5}
};
inline constexpr std::span<cell const> roads[] = {road};
inline constexpr wave_spec             waves[] = {
    wave_spec{{{grunt, 3, 10}}},
    wave_spec{{{grunt, 6, 8}}},
    wave_spec{{{runner, 6, 4}}},
    wave_spec{{{grunt, 20, 6, 25}, {runner, 3, 7, 10}, {brute, 1}}},
    wave_spec{{{grunt, 17, 7}, {brute, 3, 35, 30}}},
    wave_spec{{{runner, 13, 6, 40}, {brute, 2, 40}, {armoured, 1, 1, 60}}},
    wave_spec{{{grunt, 23, 14}, {brute, 4, 20, 20}, {armoured, 1, 1, 60}}},
    wave_spec{{{grunt, 5, 7, 10}, {brute, 4, 34, 15}, {armoured, 1}}},
    wave_spec{{{runner, 5, 10, 10}, {brute, 1, 1, 5}, {armoured, 5, 28}}},
    wave_spec{{{boss, 1}, {armoured, 7, 24, 60}, {runner, 3, 7, 60}}},
};
} // namespace the_shortcut

/** @brief the maps, in the order in which they open */
inline constexpr std::array maps{
    map_spec{.title = "the bend", .rules = 5, .roads = the_bend::roads, .waves = the_bend::waves},
    map_spec{
             .title = "two gates",
             .rules = 2,
             .gold  = 140,
             .roads = two_gates::roads,
             .waves = two_gates::waves},
    map_spec{
             .title = "the shortcut",
             .rules = 2,
             .gold  = 235,
             .roads = the_shortcut::roads,
             .waves = the_shortcut::waves},
};

/** @brief one road of a map, every cell in the order in which the creeps walk */
struct[[= qt::publish, = qt::qml{.name = "road"}]] road
{
  [[= qt::prop{}]] QList<cell> cells;

  bool operator==(road const&) const = default;
};

/** @brief the roads of map number @p map, the first is 1 */
inline auto roads_of(int map) -> QList<road> const&
{
  static const auto all = [] {
    std::array<QList<road>, maps.size()> found;
    for(std::size_t i = 0; i < maps.size(); ++i)
    {
      for(const auto corners : maps[i].roads)
      {
        QList<cell> cells{corners.front()};
        for(cell const& corner : corners)
        {
          while(cells.back() != corner)
          {
            cell next = cells.back();
            next.column += std::clamp(corner.column - next.column, -1, 1);
            next.row += std::clamp(corner.row - next.row, -1, 1);
            cells.push_back(next);
          }
        }
        found[i].push_back({cells});
      }
    }
    return found;
  }();
  return all[map - 1];
}
} // namespace outpost
