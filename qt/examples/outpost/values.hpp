#pragma once

#include <reflex/qt/qml.hpp>

#include <QtCore/qflags.h>
#include <QtCore/qlist.h>

#include <algorithm>
#include <array>

namespace qt = reflex::qt;

namespace outpost
{
/** @brief how finely a cell is divided, for positions, distances and speeds */
inline constexpr int cell_units = 1000;

inline constexpr int board_columns = 12;
inline constexpr int board_rows    = 8;

/** @brief a place on the board, in cells, which QML writes as `{ column: 1, row: 2 }` */
struct[[
  = qt::publish, = qt::qml{.name = "cell"}, = qt::classinfo{"QML.Creatable", "true"},
  = qt::classinfo{"QML.CreationMethod", "structured"}
]] cell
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
  [[= qt::prop{}]] int health = 0;
  [[= qt::prop{}]] int speed  = 0;
  [[= qt::prop{}]] int bounty = 0;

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

  bool operator==(creep_spec const&) const = default;
};

inline constexpr creep_spec grunt{.health = 20, .speed = 100, .bounty = 5};
inline constexpr creep_spec runner{.health = 12, .speed = 200, .bounty = 6};
inline constexpr creep_spec brute{
    .health = 90,
    .speed  = 50,
    .bounty = 15,
    .size   = 0.6,
    .armour = 4,
    .traits = creep_spec::heavy};
inline constexpr creep_spec boss{
    .health = 600,
    .speed  = 40,
    .bounty = 60,
    .size   = 0.8,
    .armour = 6,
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

/** @brief a shot that reaches every creep around the place where it lands */
struct[[= qt::qml{.name = "splashStats"}]] splash_stats : qt::gadget<splash_stats, shot_stats>
{
  [[= qt::prop{}]] int radius = 0;
};

/** @brief one wave: @p count creeps, one every @p spacing ticks */
struct wave_spec
{
  creep_spec creep;
  int        count   = 0;
  int        spacing = 1;
};

inline constexpr std::array waves{
    wave_spec{grunt,  3,  10},
    wave_spec{grunt,  6,  8 },
    wave_spec{runner, 6,  8 },
    wave_spec{grunt,  12, 6 },
    wave_spec{brute,  3,  20},
    wave_spec{runner, 14, 5 },
    wave_spec{brute,  6,  16},
    wave_spec{grunt,  30, 3 },
    wave_spec{runner, 30, 3 },
    wave_spec{brute,  14, 10},
};

/** @brief every cell the creeps walk through, in order */
inline auto board_path() -> QList<cell> const&
{
  static const QList<cell> path = [] {
    constexpr cell corners[] = {
        {0,  1},
        {9,  1},
        {9,  4},
        {2,  4},
        {2,  6},
        {11, 6}
    };

    QList<cell> cells{corners[0]};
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
    return cells;
  }();
  return path;
}
} // namespace outpost
