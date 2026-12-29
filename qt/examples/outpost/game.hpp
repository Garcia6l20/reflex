#pragma once

#include <outpost/creep.hpp>
#include <outpost/scores.hpp>
#include <outpost/shell.hpp>
#include <outpost/tower.hpp>

#include <reflex/enum.hpp>

#include <QtCore/qstring.h>

#include <algorithm>
#include <chrono>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace outpost
{
/** @brief one game: the waves, the economy and the loop */
class[[= qt::qml{}]] Game : public qt::object<Game>
{
  friend qt::access<Game>;

public:
  explicit Game(QObject* parent = nullptr) : object(parent)
  {
    connect(&creeps_, &CreepModel::count, this, [this] { announce<"empty">(); });
  }

  enum class Phase
  {
    building,
    running,
    won,
    lost
  };

  enum class Rating
  {
    bronze,
    silver,
    gold
  };

  /** @brief the number of the map on the board, the first is 1 */
  [[= qt::prop{.write = false}]] int map = 1;

  /** @brief how many maps @ref openMap opens, which @ref scores tells or else @ref allow */
  [[= qt::prop{.write = false}]] int mapsOpen = 1;

  [[= qt::prop{}]] Scores* scores = nullptr;

  [[= qt::prop{.write = false}]] Phase phase = Phase::building;
  [[= qt::prop{.write = false}]] int   gold  = outpost::maps.front().gold;
  [[= qt::prop{.write = false}]] int   lives = outpost::maps.front().lives;
  [[= qt::prop{.write = false}]] int   wave  = 0;

  /** @brief the creeps of the current wave that entered, were killed and got through */
  [[= qt::prop{.write = false}]] int spawned = 0;
  [[= qt::prop{.write = false}]] int killed  = 0;
  [[= qt::prop{.write = false}]] int leaked  = 0;

  /** @brief the creeps killed in the whole game */
  [[= qt::prop{.write = false}]] int kills = 0;

  /** @brief 0 to 4 times the normal speed, 0 stops the loop */
  [[= qt::prop{}]] int speed = 1;

  /** @brief the kind of tower the player is about to build */
  [[= qt::prop{}]] Tower::Kind kind = Tower::Kind::gun;

  /** @brief the cell under the pointer, off the board when there is none */
  [[= qt::prop{}]] cell hovered{-1, -1};

  /** @brief the tower the player looks at, one of @ref towers or null */
  [[= qt::prop{}]] Tower* selected = nullptr;

  [[= qt::prop{}]] const int columns = board_columns;
  [[= qt::prop{}]] const int rows    = board_rows;

  /** @brief every map, open or not */
  [[= qt::prop{.constant = true}]] QList<map_spec> maps() const
  {
    return {outpost::maps.begin(), outpost::maps.end()};
  }

  /** @brief the roads of the @ref map, which the creeps walk and where no tower stands */
  [[= qt::prop{}, = qt::depends<^^map>]] QList<road> roads() const
  {
    return roads_of(map);
  }

  [[= qt::prop{}, = qt::depends<^^map>]] int waveCount() const
  {
    return int(spec().waves.size());
  }

  [[= qt::prop{}, = qt::depends<^^kind>]] int price() const
  {
    return price_of(kind);
  }

  [[= qt::prop{}, = qt::depends<^^gold, ^^price>]] bool canAfford() const
  {
    return gold >= price();
  }

  /** @brief whether @ref build would accept the @ref kind in the @ref hovered cell
   *
   * A tower built or sold changes the gold, which announces this through @ref canAfford.
   */
  [[= qt::prop{}, = qt::depends<^^hovered, ^^canAfford, ^^phase, ^^map>]] bool canBuildHere() const
  {
    return canAfford() and not over() and is_free(hovered);
  }

  [[= qt::prop{}, = qt::depends<^^phase>]] bool canStart() const
  {
    return phase == Phase::building;
  }

  /** @brief whether the game is won or lost
   *
   * A slot on `modelAboutToBeReset` must not loop until this is true: the game can
   * neither go on nor end before the slot returns. A loop on @ref playing ends there.
   */
  [[= qt::prop{}, = qt::depends<^^phase>]] bool over() const
  {
    return phase == Phase::won or phase == Phase::lost;
  }

  /** @brief whether the board shows the range of every tower: between waves, or when asked to */
  [[= qt::prop{}, = qt::depends<^^phase>]] bool rangesShown() const
  {
    return ranges_wanted_ or phase == Phase::building;
  }

  [[= qt::prop{}, = qt::depends<^^spawned, ^^killed, ^^leaked>]] int alive() const
  {
    return spawned - killed - leaked;
  }

  /** @brief the creeps of the wave still to enter */
  [[= qt::prop{}, = qt::depends<^^wave, ^^spawned>]] int remaining() const
  {
    return size_of_wave() - spawned;
  }

  /** @brief whether nothing of the wave is left */
  [[= qt::prop{.compare = true}, = qt::depends<^^alive, ^^remaining>]] bool cleared() const
  {
    return alive() == 0 and remaining() == 0;
  }

  /** @brief whether a wave goes on, which it does not once it is cleared or out of lives, even
   * before the phase changes */
  [[= qt::prop{}, = qt::depends<^^phase, ^^lives, ^^cleared>]] bool playing() const
  {
    return phase == Phase::running and lives > 0 and not cleared();
  }

  /** @brief the groups of the wave to come, none after the last or when the game is over */
  [[= qt::prop{}, = qt::depends<^^map, ^^wave, ^^over>]] QList<creep_group> nextWave() const
  {
    QList<creep_group> found;
    if(not over() and wave < waveCount())
    {
      std::ranges::copy_if(
          spec().waves[wave], std::back_inserter(found),
          [](creep_group const& group) { return group.count > 0; });
    }
    return found;
  }

  /** @brief how much of the wave is over, from 0 to 1 */
  [[= qt::prop{}, = qt::depends<^^wave, ^^killed, ^^leaked>]] double progress() const
  {
    return wave == 0 ? 0 : double(killed + leaked) / size_of_wave();
  }

  [[= qt::prop{}, = qt::depends<^^gold, ^^lives, ^^kills>]] int score() const
  {
    return gold + 10 * lives + 5 * kills;
  }

  [[= qt::prop{.compare = true}, = qt::depends<^^score>]] Rating rating() const
  {
    return score() < 200 ? Rating::bronze : score() < 600 ? Rating::silver : Rating::gold;
  }

  [[= qt::prop{}, = qt::depends<^^phase, ^^wave, ^^rating>]] QString summary() const
  {
    return QString::fromStdString(
        std::format(
            "wave {} {}, {}", wave, reflex::enum_value_name(phase),
            reflex::enum_value_name(rating())));
  }

  /** @brief the milliseconds between two ticks, 0 when the game is paused */
  [[= qt::prop{}, = qt::depends<^^speed>]] int interval() const
  {
    return speed == 0 ? 0 : 40 / speed;
  }

  [[= qt::prop{}, = qt::depends<^^speed>]] bool paused() const
  {
    return speed == 0;
  }

  [[= qt::prop{}]] bool empty() const
  {
    return creeps_.count == 0;
  }
  [[= qt::notifier<^^empty>]] signal<bool> emptyChanged{this};

  [[= qt::prop{.constant = true}]] TowerModel* towers()
  {
    return &towers_;
  }
  TowerModel const* towers() const
  {
    return &towers_;
  }

  /** @brief one @ref Offer for each kind of tower */
  [[= qt::prop{.constant = true}]] QList<Offer*> shop()
  {
    return {&gun_, &frost_, &mortar_};
  }

  /** @brief Builds a tower of @p what, or answers null when the cell or the gold refuses it.
   *
   * The gold is taken before anybody hears of the tower, so a slot cannot spend it again.
   */
  [[= qt::invocable]] Tower* build(Tower::Kind what, int column, int row)
  {
    const cell place{column, row};
    if(over() or gold < price_of(what) or not is_free(place))
    {
      return nullptr;
    }
    auto           tower = make_tower(what, place);
    const QPointer added = tower.get();
    const QPointer self  = this;
    gold -= price_of(what);
    towers_.add(std::move(tower));
    if(self)
    {
      announce(gold);
    }
    return TowerModel::held(added) ? added.get() : nullptr;
  }

  /** @brief Takes @p tower up one level, when @ref Tower::canUpgrade allows it. */
  [[= qt::invocable]] void upgrade(Tower* tower)
  {
    if(over() or not towers_.contains(tower) or not tower->canUpgrade())
    {
      return;
    }
    const QPointer self = this;
    gold -= tower->upgradeCost();
    tower->improve();
    if(self)
    {
      announce(gold);
    }
  }

  /** @brief Takes @p tower off the board for its @ref Tower::sellValue. */
  [[= qt::invocable]] void sell(Tower* tower)
  {
    if(over() or not towers_.contains(tower))
    {
      return;
    }
    const QPointer self = this;
    if(selected == tower)
    {
      change(selected, nullptr);
    }
    if(not self or not towers_.contains(tower))
    {
      return;
    }
    gold += tower->sellValue();
    towers_.remove(tower);
    if(self)
    {
      announce(gold);
    }
  }

  /** @brief Starts the next wave, between two waves only. */
  [[= qt::invocable]] void startWave()
  {
    if(phase != Phase::building)
    {
      return;
    }
    tick_               = 0;
    const QPointer self = this;
    change(wave, wave + 1, spawned, 0, killed, 0, leaked, 0, phase, Phase::running);
    if(self)
    {
      restart();
    }
  }

  /** @brief Starts a new game, from any state of this one.
   *
   * A slot may call it, and may play on at once: everybody hears of the new game
   * when all of it is there. A slot on `modelAboutToBeReset` still acts in the old
   * game, and what it builds or starts there goes with it. Only
   * `rowsAboutToBeInserted` and `rowsAboutToBeRemoved` are no place for a call,
   * where Qt allows no change.
   * The speed and the kind of tower to build stay: they are what the player
   * prefers, not what happened in the game.
   */
  [[= qt::invocable]] void startOver()
  {
    renew({});
  }

  /** @brief Starts a new game on map number @p next, from any state as @ref startOver.
   *
   * A map that is not open, or that does not exist, changes nothing.
   */
  [[= qt::invocable]] void openMap(int next)
  {
    if(next >= 1 and next <= mapsOpen)
    {
      renew(next);
    }
  }

  /** @brief Opens the first @p count maps, for a game without @ref scores. */
  void allow(int count)
  {
    change(mapsOpen, std::clamp(count, 1, int(outpost::maps.size())));
  }

  /** @brief Plays @p ticks of the wave, whatever the speed.
   *
   * It does nothing unless the game is @ref playing.
   * A slot may delete the game. One that starts a new game and its first wave gets
   * the ticks that are left.
   */
  [[= qt::invocable]] void advance(int ticks)
  {
    const QPointer self = this;
    for(int i = 0; i < ticks and self and playing(); ++i)
    {
      step();
    }
  }

  /** @brief Plays a new game to its end, buying along the @ref build_order. */
  [[= qt::invocable]] void playThrough()
  {
    const QPointer self = this;
    startOver();
    const auto order = build_order_of(map);
    auto       next  = order.begin();
    while(self and not over())
    {
      while(next != order.end() and buy(*next))
      {
        ++next;
      }
      startWave();
      while(self and playing())
      {
        advance(1);
      }
    }
  }

  /** @brief whether the loop plays by itself */
  [[= qt::invocable]] bool ticking() const
  {
    return loop.isActive();
  }

  [[= qt::prop{.constant = true}]] CreepModel* creeps()
  {
    return &creeps_;
  }

  [[= qt::prop{.constant = true}]] ShellModel* shells()
  {
    return &shells_;
  }
  ShellModel const* shells() const
  {
    return &shells_;
  }

private:
  auto spec() const -> map_spec const&
  {
    return outpost::maps[map - 1];
  }

  /** @brief Learns from @ref scores which maps are open. */
  [[= qt::listener<^^scores>]] void follow()
  {
    disconnect(followed_);
    if(scores != nullptr)
    {
      followed_ = connect(scores, &Scores::mapsOpen, this, &Game::allow);
      allow(scores->mapsOpen);
    }
  }

  /** @brief Starts a new game on map number @p next, or on the present one. */
  void renew(std::optional<int> next)
  {
    const QPointer self = this;
    creeps_.begin_clear();
    if(self)
    {
      towers_.begin_clear();
    }
    if(self)
    {
      shells_.begin_clear();
    }
    if(not self)
    {
      return;
    }

    loop.stop();
    ++round_;
    tick_ = 0;
    creeps_.remove_all();
    towers_.remove_all();
    shells_.remove_all();
    const int to = next.value_or(map);
    change(
        map, to, phase, Phase::building, gold, outpost::maps[to - 1].gold, lives,
        outpost::maps[to - 1].lives, wave, 0, spawned, 0, killed, 0, leaked, 0, kills, 0, selected,
        nullptr);
    if(self)
    {
      creeps_.end_clear();
    }
    if(self)
    {
      towers_.end_clear();
    }
    if(self)
    {
      shells_.end_clear();
    }
  }

  auto size_of_wave() const -> int
  {
    return wave == 0 ? 0 : size_of(spec().waves[wave - 1]);
  }

  [[= qt::setter<^^selected>]] void select(Tower* tower)
  {
    change(selected, towers_.contains(tower) ? tower : nullptr);
  }

  [[= qt::setter<^^rangesShown>]] void setRangesShown(bool value)
  {
    ranges_wanted_ = value;
    announce<"rangesShown">();
  }

  [[= qt::setter<^^speed>]] void setSpeed(int value)
  {
    if(value > 0)
    {
      resumed_speed_ = std::min(value, 4);
    }
    change(speed, std::clamp(value, 0, 4));
  }

  [[= qt::setter<^^paused>]] void setPaused(bool value)
  {
    set(speed, value ? 0 : resumed_speed_);
  }

  [[= qt::listener<^^interval>]] void restart()
  {
    if(playing() and not paused())
    {
      loop.start(std::chrono::milliseconds{interval()});
    }
    else
    {
      loop.stop();
    }
  }

  [[= qt::listener<^^lives>]] void lose()
  {
    if(lives == 0)
    {
      finish(Phase::lost);
    }
  }

  [[= qt::listener<^^cleared>]] void clear()
  {
    if(cleared() and phase == Phase::running and lives > 0)
    {
      finish(wave == waveCount() ? Phase::won : Phase::building);
    }
  }

  /** @brief Ends the wave, and the shells in the air with it. */
  void finish(Phase next)
  {
    const QPointer self  = this;
    const int      round = round_;
    shells_.begin_clear();
    if(self and round == round_)
    {
      loop.stop();
      shells_.remove_all();
      change(phase, next);
    }
    if(self)
    {
      shells_.end_clear();
    }
  }

  void tick()
  {
    advance(1);
  }

  void step()
  {
    const QPointer self  = this;
    const int      now   = tick_++;
    const int      round = round_;
    for(creep_group const& group : spec().waves[wave - 1])
    {
      if(group.enters(now))
      {
        spawn(group);
      }
      if(not self or round != round_)
      {
        return;
      }
    }
    for(auto const& creep : creeps_.all())
    {
      if(creep and creep->walk() and CreepModel::held(creep) and playing())
      {
        leak(creep);
      }
    }
    if(not self)
    {
      return;
    }
    for(auto const& shell : shells_.all())
    {
      if(shell and shell->fly() and ShellModel::held(shell))
      {
        land(shell);
      }
    }
    if(not self)
    {
      return;
    }
    for(auto const& tower : towers_.all())
    {
      if(TowerModel::held(tower) and playing())
      {
        tower->act();
      }
    }
  }

  /** @brief whether the gold was enough for @p step */
  auto buy(build_step const& step) -> bool
  {
    for(auto const& tower : towers_.all())
    {
      if(tower->place == step.place)
      {
        const int level = tower->level;
        upgrade(tower);
        return tower and tower->level > level;
      }
    }
    return build(step.kind, step.place.column, step.place.row) != nullptr;
  }

  auto is_free(cell place) const -> bool
  {
    const auto towers = towers_.all();
    return on_board(place)
       and std::ranges::none_of(
               roads_of(map), [&](road const& one) { return one.cells.contains(place); })
       and not std::ranges::contains(towers, place, [](auto const& tower) { return tower->place; });
  }

  auto make_tower(Tower::Kind what, cell place) -> std::unique_ptr<Tower>
  {
    switch(what)
    {
      case Tower::Kind::gun:
        return std::make_unique<Gun>(*this, place);
      case Tower::Kind::frost:
        return std::make_unique<Frost>(*this, place);
      case Tower::Kind::mortar:
        return std::make_unique<Mortar>(*this, place);
    }
    std::unreachable();
  }

  void spawn(creep_group const& group)
  {
    auto        creep = std::make_unique<Creep>(group.creep, roads_of(map)[group.road], &creeps_);
    auto* const added = creep.get();
    connect(added, &Creep::died, this, [this, added] { kill(added); });

    const QPointer self  = this;
    const int      round = round_;
    creeps_.add(std::move(creep));
    if(self and round == round_)
    {
      change(spawned, spawned + 1);
    }
  }

  /** @brief Takes @p creep off the board, and pays for it unless the game is over. */
  void kill(Creep* creep)
  {
    const QPointer self   = this;
    const int      bounty = creep->spec.bounty;
    const int      round  = round_;
    if(creeps_.remove(creep) and self and round == round_ and playing())
    {
      change(killed, killed + 1, kills, kills + 1, gold, gold + bounty);
    }
  }

  void leak(Creep* creep)
  {
    const QPointer self  = this;
    const int      toll  = creep->spec.toll;
    const int      round = round_;
    creeps_.remove(creep);
    if(self and round == round_ and playing())
    {
      change(leaked, leaked + 1, lives, std::max(0, lives - toll));
    }
  }

  /** @brief Takes @p shell off the board and hits every creep around it. */
  void land(Shell* shell)
  {
    const int  x      = shell->x;
    const int  y      = shell->y;
    const int  damage = shell->damage;
    const int  radius = shell->radius;
    const auto creeps = creeps_.all();
    shells_.remove(shell);
    for(auto const& creep : creeps)
    {
      if(CreepModel::held(creep) and creep->within(radius, x, y))
      {
        creep->hit(damage);
      }
    }
  }

  CreepModel              creeps_{this};
  TowerModel              towers_{this};
  ShellModel              shells_{this};
  Offer                   gun_{*this, Tower::Kind::gun};
  Offer                   frost_{*this, Tower::Kind::frost};
  Offer                   mortar_{*this, Tower::Kind::mortar};
  qt::timer<^^tick>       loop{this};
  int                     round_ = 0;
  QMetaObject::Connection followed_;
  int                     tick_          = 0;
  int                     resumed_speed_ = 1;
  bool                    ranges_wanted_ = false;
};

inline Tower::Tower(Game& game, Kind kind, cell place, shot_stats const& shot)
    : object(game.towers()), kind{kind}, place{place}, name{name_of(kind)}, stats{shot}, game_{game}
{
  connect(&game, &Game::gold, this, [this] { announce<"canUpgrade">(); });
  connect(&game, &Game::phase, this, [this] { announce<"canUpgrade">(); });
}

inline Offer::Offer(Game& game, Tower::Kind kind)
    : object(&game), kind{kind}, name{name_of(kind)}, price{price_of(kind)}, game_{game}
{
  connect(&game, &Game::gold, this, [this] { announce<"affordable">(); });
}

inline bool Offer::affordable() const
{
  return game_.gold >= price;
}

inline int Tower::sellValue() const
{
  return price_of(kind) * (level + 1) / 4;
}

inline bool Tower::canUpgrade() const
{
  return level < last_level and not game_.over() and game_.gold >= upgradeCost();
}

inline auto Shooter::choose() const -> Creep*
{
  Creep* best = nullptr;
  for(auto const& creep : game_.creeps()->all())
  {
    if(creep->health == 0 or not in_range(*creep))
    {
      continue;
    }
    const auto better = [&] {
      switch(mode)
      {
        case TargetMode::first:
          return creep->distance_left() < best->distance_left();
        case TargetMode::last:
          return creep->distance_left() > best->distance_left();
        case TargetMode::strongest:
          return creep->health > best->health;
      }
      return false;
    };
    if(best == nullptr or better())
    {
      best = creep;
    }
  }
  return best;
}

inline void Shooter::act()
{
  const bool     loaded = load();
  const QPointer self   = this;
  if(not CreepModel::held(target) or not in_range(*target))
  {
    aim(choose());
  }
  if(not TowerModel::held(self) or not CreepModel::held(target) or not loaded)
  {
    return;
  }
  unload();
  fired(target);
  if(TowerModel::held(self) and CreepModel::held(target))
  {
    shoot(*target);
  }
}

inline void Mortar::shoot(Creep& creep)
{
  auto* const shells = game_.shells();
  shells->add(std::make_unique<Shell>(place, creep, stats.damage, radius, shells));
}

inline auto Frost::reached() const -> std::vector<QPointer<Creep>>
{
  auto creeps = game_.creeps()->all();
  std::erase_if(creeps, [this](auto const& creep) {
    return creep->spec.traits.testFlag(creep_spec::boss) or not in_range(*creep);
  });
  return creeps;
}

inline void Frost::act()
{
  if(not load())
  {
    return;
  }
  const auto creeps = reached();
  if(creeps.empty())
  {
    return;
  }
  unload();
  const QPointer self  = this;
  const int      ticks = hold();
  pulsed();
  if(not TowerModel::held(self))
  {
    return;
  }
  for(auto const& creep : creeps)
  {
    if(CreepModel::held(creep))
    {
      creep->slow(ticks);
    }
  }
}
} // namespace outpost
