#pragma once

#include <outpost/game.hpp>

#include <QtCore/qeventloop.h>
#include <QtCore/qpointer.h>
#include <QtCore/qtimer.h>

#include <chrono>
#include <format>
#include <string>
#include <utility>

namespace outpost
{
/** @brief What a program may do to the game from its slots, for a run under a sanitizer.
 *
 * @return one line that says what happened, the same in every run
 */
inline auto stress() -> std::string
{
  using namespace std::chrono_literals;

  const auto armed = [] {
    auto* const game = new Game;
    game->set(game->speed, 0);
    (void)game->build(Tower::Kind::gun, 1, 2);
    (void)game->build(Tower::Kind::gun, 2, 2);
    (void)game->build(Tower::Kind::mortar, 3, 2);
    return QPointer{game};
  };
  std::string said;

  auto game = armed();
  QObject::connect(game, &Game::propertyChanged<"cleared">, [&](bool cleared) {
    if(cleared)
    {
      delete game;
    }
  });
  game->startWave();
  game->advance(10000);
  said += std::format("deleted when cleared {}", game.isNull());

  game = armed();
  QObject::connect(
      game->towers()->at(0), &Tower::propertyChanged<"canUpgrade">, [&] { delete game; });
  game->startWave();
  said += std::format(", by a tower {}", game.isNull());

  game = armed();
  QEventLoop loop;
  QObject::connect(game, &Game::spawned, [&] {
    delete game;
    loop.quit();
  });
  QTimer::singleShot(10s, &loop, &QEventLoop::quit);
  game->set(game->speed, 4);
  game->startWave();
  loop.exec();
  said += std::format(", by its timer {}", game.isNull());

  game     = armed();
  int sold = 0;
  QObject::connect(game, &Game::kills, [&] {
    ++sold;
    game->sell(game->towers()->at(0));
  });
  game->startWave();
  game->advance(10000);
  said += std::format(", sold on a kill {} left {}", sold, game->towers()->count);
  delete game;

  game = armed();
  game->sell(game->towers()->at(0));
  game->sell(game->towers()->at(0));
  QObject::connect(game, &Game::propertyChanged<"cleared">, [&](bool cleared) {
    if(cleared and game->wave == 1)
    {
      game->startWave();
    }
  });
  game->startWave();
  game->advance(25);
  while(game->towers()->at(0)->target == nullptr)
  {
    game->advance(1);
  }
  for(auto const& creep : game->creeps()->all())
  {
    creep->hit(creep->health - 1);
    creep->slow(1000);
  }
  game->advance(200);
  said += std::format(", a mortar ended wave {}", game->wave - 1);
  delete game;

  game = armed();
  game->startWave();
  game->advance(25);
  auto* const gun   = game->towers()->at(0);
  auto* const first = gun->target;
  gun->set(gun->mode, Tower::TargetMode::last);
  game->advance(1);
  auto* const last = gun->target;
  first->hit(1000);
  const bool held = last != nullptr and last != first and gun->target == last;
  last->hit(1000);
  said += std::format(", target held {} let go {}", held, gun->target == nullptr);
  delete game;

  game = new Game;
  game->set(game->speed, 0);
  game->startWave();
  game->advance(25);
  auto* const twice = game->creeps()->at(0);
  auto* const late  = game->creeps()->at(1);
  QObject::connect(twice, &Creep::health, twice, [twice] { twice->hit(1000); });
  QObject::connect(late, &Creep::x, late, [late](int x) {
    if(x == board_path().back().column * cell_units)
    {
      late->hit(1000);
    }
  });
  twice->hit(1);
  said += std::format(", paid {}", game->gold - 100);
  game->advance(1000);
  said += std::format(
      ", killed {} at the gate leaked {} board {}", game->killed, game->leaked,
      game->creeps()->count);
  delete game;

  game = new Game;
  game->set(game->speed, 0);
  game->lives = waves[0].count;
  game->startWave();
  game->advance(1);
  auto* const renewing = game->creeps()->at(0);
  QObject::connect(renewing, &Creep::health, game, [&](int) { game->startOver(); });
  renewing->hit(1000);
  said += std::format(", over by a hit gold {}", game->gold);

  game->lives = waves[0].count;
  game->startWave();
  game->advance(1000);
  said += std::format(", lost by the last creep {}", game->phase == Game::Phase::lost);
  delete game;

  game = armed();
  game->startWave();
  game->advance(5);
  bool once = false;
  QObject::connect(game->towers(), &QAbstractItemModel::modelAboutToBeReset, [&] {
    if(not std::exchange(once, true))
    {
      game->startOver();
      (void)game->build(Tower::Kind::gun, 1, 2);
      game->startWave();
      game->advance(1);
    }
  });
  game->startOver();
  said += std::format(", over twice {} alive {}", game->creeps()->count, game->alive());
  QObject::connect(game->creeps(), &QAbstractItemModel::modelAboutToBeReset, [&] { delete game; });
  game->startOver();
  said += std::format(", deleted when over {}", game.isNull());
  return said;
}
} // namespace outpost
