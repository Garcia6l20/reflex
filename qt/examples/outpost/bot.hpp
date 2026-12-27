#pragma once

#include <outpost/game.hpp>

#include <algorithm>
#include <compare>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace outpost
{
/** @brief Plays whole games by fixed rules, to show which ways to play win. */
class Bot
{
public:
  using Kind = Tower::Kind;

  /** @brief which tower goes up a level before the next one is built, with `mortars` the
   * highest mortar and no other kind */
  enum class Upgrades
  {
    none,
    lowest,
    highest,
    mortars
  };

  /** @brief what to buy
   *
   * The towers of @p kinds are built in turn. Once @p from of them stand, upgrades
   * come first: of the lowest tower the gold can improve, or of the highest one, for
   * which the bot saves. The guns and mortars shoot at what @p mode tells. With @p shift it leaves
   * the best cell free each time and takes the next one.
   */
  struct pattern
  {
    std::vector<Kind>   kinds;
    Upgrades            upgrades = Upgrades::none;
    int                 from     = 0;
    bool                shift    = false;
    Shooter::TargetMode mode     = Shooter::TargetMode::first;
    int                 map      = 1;
  };

  /** @brief how a game ended, a better one is greater */
  struct result
  {
    bool won   = false;
    int  wave  = 0;
    int  lives = 0;

    auto operator<=>(result const&) const = default;

    auto text() const -> std::string
    {
      return won ? std::format("won with {}", lives) : std::format("lost in {}", wave);
    }
  };

  /** @brief Plays one game. */
  static auto play(pattern const& how) -> result
  {
    Game game;
    open(game, how.map);
    std::size_t built = 0;
    while(not game.over())
    {
      while(buy(game, how, how.kinds[built % how.kinds.size()], built))
      {
      }
      game.startWave();
      game.advance(1);
    }
    return ending(game);
  }

  /** @brief Plays every mix of towers on @p map in every way to buy upgrades, then the build order.
   *
   * @return one line for each mix: its best game, then those of each way, on the best
   *         cells and on the shifted ones
   */
  static auto report(int map) -> std::string
  {
    struct way
    {
      std::string_view    name;
      Upgrades            upgrades;
      int                 from;
      Shooter::TargetMode mode = Shooter::TargetMode::first;
    };
    constexpr way ways[] = {
        {"no upgrades", Upgrades::none, 0},
        {"lowest from 2", Upgrades::lowest, 2},
        {"lowest from 4", Upgrades::lowest, 4},
        {"highest from 2", Upgrades::highest, 2},
        {"highest from 4", Upgrades::highest, 4},
        {"mortars only from 1", Upgrades::mortars, 1},
        {"mortars only from 3", Upgrades::mortars, 3},
        {"mortars only from 1, at the strongest", Upgrades::mortars, 1,
         Shooter::TargetMode::strongest},
        {"mortars only from 3, at the strongest", Upgrades::mortars, 3,
         Shooter::TargetMode::strongest},
    };
    const std::pair<std::string_view, std::vector<Kind>> mixes[] = {
        {"guns",                   {Kind::gun}                            },
        {"mortars",                {Kind::mortar}                         },
        {"frosts",                 {Kind::frost}                          },
        {"guns and mortars",       {Kind::gun, Kind::mortar}              },
        {"mortars and guns",       {Kind::mortar, Kind::gun}              },
        {"guns, mortars, guns",    {Kind::gun, Kind::mortar, Kind::gun}   },
        {"guns, mortars, mortars", {Kind::gun, Kind::mortar, Kind::mortar}},
        {"guns and frosts",        {Kind::gun, Kind::frost}               },
        {"mortars and frosts",     {Kind::mortar, Kind::frost}            },
        {"all three",              {Kind::gun, Kind::mortar, Kind::frost} },
    };
    std::string said;
    for(auto const& [name, kinds] : mixes)
    {
      result      best;
      std::string each;
      for(way const& one : ways)
      {
        const auto plain   = play({kinds, one.upgrades, one.from, false, one.mode, map});
        const auto shifted = play({kinds, one.upgrades, one.from, true, one.mode, map});
        best               = std::max({best, plain, shifted});
        each += std::format("; {}: {}, {}", one.name, plain.text(), shifted.text());
      }
      said += std::format("{}: best {}{}\n", name, best.text(), each);
    }
    Game game;
    open(game, map);
    game.playThrough();
    return said + "build order: " + ending(game).text();
  }

private:
  static void open(Game& game, int map)
  {
    game.set(game.speed, 0);
    game.allow(map);
    game.openMap(map);
  }

  static auto ending(Game const& game) -> result
  {
    return {.won = game.phase == Game::Phase::won, .wave = game.wave, .lives = game.lives};
  }

  /** @brief whether something was bought */
  static auto buy(Game& game, pattern const& how, Kind kind, std::size_t& built) -> bool
  {
    if(how.upgrades != Upgrades::none and game.towers()->count >= how.from)
    {
      if(auto* const tower = next_to_upgrade(game, how.upgrades); tower != nullptr)
      {
        const int level = tower->level;
        game.upgrade(tower);
        return tower->level > level;
      }
    }
    if(game.gold < price_of(kind))
    {
      return false;
    }
    const auto places = free_places(game, kind);
    const auto wanted = std::size_t(how.shift);
    if(places.size() <= wanted)
    {
      return false;
    }
    const cell  place = places[wanted];
    auto* const tower = game.build(kind, place.column, place.row);
    if(auto* const shooter = qobject_cast<Shooter*>(tower); shooter != nullptr)
    {
      shooter->set(shooter->mode, how.mode);
    }
    built += tower != nullptr;
    return true;
  }

  /** @brief the lowest tower the gold can improve, or the highest that has a next level, or null */
  static auto next_to_upgrade(Game const& game, Upgrades upgrades) -> Tower*
  {
    Tower* found = nullptr;
    for(auto const& tower : game.towers()->all())
    {
      if(upgrades == Upgrades::mortars and tower->kind != Kind::mortar)
      {
        continue;
      }
      if(upgrades == Upgrades::lowest)
      {
        if(tower->canUpgrade() and (found == nullptr or tower->level < found->level))
        {
          found = tower;
        }
      }
      else if(
          tower->level < Tower::last_level and (found == nullptr or tower->level > found->level))
      {
        found = tower;
      }
    }
    return found;
  }

  /** @brief the free cells, those that reach most of the path first */
  static auto free_places(Game const& game, Kind kind) -> std::vector<cell>
  {
    const auto        towers = game.towers()->all();
    std::vector<cell> found;
    for(int column = 0; column < board_columns; ++column)
    {
      for(int row = 0; row < board_rows; ++row)
      {
        const cell place{column, row};
        if(walked(game.map, place)
           == 0
           and not std::ranges::contains(
               towers, place, [](auto const& tower) { return tower->place; }))
        {
          found.push_back(place);
        }
      }
    }
    std::ranges::stable_sort(
        found, std::ranges::greater{}, [&](cell place) { return covered(game, place, kind); });
    return found;
  }

  /** @brief how many roads of @p map lead through @p place */
  static auto walked(int map, cell place) -> int
  {
    return int(std::ranges::count_if(
        roads_of(map), [&](road const& one) { return one.cells.contains(place); }));
  }

  /** @brief how many cells of the path a new tower of @p kind reaches from @p place */
  static auto covered(Game const& game, cell place, Kind kind) -> int
  {
    const int range = range_of(kind);
    int       sum   = 0;
    for(road const& one : roads_of(game.map))
    {
      sum += int(std::ranges::count_if(one.cells, [&](cell on) {
        const int dx = (on.column - place.column) * cell_units;
        const int dy = (on.row - place.row) * cell_units;
        return dx * dx + dy * dy <= range * range;
      }));
    }
    return sum;
  }

  static auto range_of(Kind kind) -> int
  {
    switch(kind)
    {
      case Kind::gun:
        return Gun::shot.range;
      case Kind::frost:
        return Frost::shot.range;
      case Kind::mortar:
        return Mortar::shot.range;
    }
    std::unreachable();
  }
};
} // namespace outpost
