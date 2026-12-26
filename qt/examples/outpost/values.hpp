#pragma once

#include <reflex/qt/qml.hpp>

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

/** @brief a place on the board, in cells */
struct[[= qt::publish, = qt::qml{.name = "cell"}]] cell
{
  [[= qt::prop{}]] int column = 0;
  [[= qt::prop{}]] int row    = 0;

  bool operator==(cell const&) const = default;
};

/** @brief what makes one kind of creep, speed in units of a cell per tick */
struct[[= qt::publish, = qt::qml{.name = "creepSpec"}]] creep_spec
{
  [[= qt::prop{}]] int health = 0;
  [[= qt::prop{}]] int speed  = 0;
  [[= qt::prop{}]] int bounty = 0;

  bool operator==(creep_spec const&) const = default;
};

inline constexpr creep_spec grunt{.health = 20, .speed = 100, .bounty = 5};
inline constexpr creep_spec runner{.health = 12, .speed = 200, .bounty = 6};
inline constexpr creep_spec brute{.health = 90, .speed = 50, .bounty = 15};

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
