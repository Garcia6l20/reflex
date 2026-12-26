#pragma once

#include <outpost/game.hpp>

#include <QtCore/qeventloop.h>
#include <QtCore/qpointer.h>
#include <QtCore/qtimer.h>

#include <chrono>
#include <format>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace outpost
{
/** @brief Runs an action from a slot on each signal that a frost tower, a mortar and a shell cause.
 *
 * @return for each action, in how many games it ran and left everything in order
 */
inline auto stress_shots() -> std::string
{
  using action = std::function<void()>;
  using hook   = std::function<void(Game*, action const&)>;

  const auto shells = [](auto signal) {
    return hook{[signal](Game* game, action const& act) {
      QObject::connect(game->shells(), signal, game, [act] { act(); });
    }};
  };
  const hook hooks[] = {
      [](Game* game, action const& act) {
        QObject::connect(qobject_cast<Frost*>(game->towers()->at(0)), &Frost::pulsed, game, act);
      },
      [](Game* game, action const& act) {
        QObject::connect(
            qobject_cast<Shooter*>(game->towers()->at(1)), &Shooter::fired, game, [act] { act(); });
      },
      [](Game* game, action const& act) {
        QObject::connect(game->creeps(), &QAbstractItemModel::rowsInserted, game, [game, act] {
          auto* const creep = game->creeps()->at(game->creeps()->count - 1);
          QObject::connect(creep, &Creep::slowTicks, game, [creep, act] {
            if(creep->slowed())
            {
              act();
            }
          });
        });
      },
      [](Game* game, action const& act) {
        QObject::connect(game->shells(), &QAbstractItemModel::rowsInserted, game, [game, act] {
          auto* const shell = game->shells()->at(game->shells()->count - 1);
          QObject::connect(shell, &Shell::x, game, [act] { act(); });
        });
      },
      [](Game* game, action const& act) {
        QObject::connect(game->shells(), &QAbstractItemModel::rowsInserted, game, [game, act] {
          auto* const shell = game->shells()->at(game->shells()->count - 1);
          QObject::connect(shell, &Shell::y, game, [act](int y) {
            if(y == cell_units)
            {
              act();
            }
          });
        });
      },
      shells(&QAbstractItemModel::rowsInserted),
      shells(&QAbstractItemModel::rowsRemoved),
      shells(&QAbstractItemModel::modelAboutToBeReset),
      shells(&QAbstractItemModel::modelReset),
      shells(&ObjectModel<Shell>::propertyChanged<"count">),
  };

  const auto ready = [](Game* game) {
    game->set(game->speed, 0);
    (void)game->build(Tower::Kind::frost, 2, 2);
    (void)game->build(Tower::Kind::mortar, 1, 2);
  };
  const auto play_on = [ready](Game* game) {
    game->startOver();
    ready(game);
    game->startWave();
    game->advance(30);
  };

  int deleted = 0;
  int renewed = 0;
  int played  = 0;
  int sold    = 0;
  for(hook const& attach : hooks)
  {
    const auto run = [&](auto act, auto sound) {
      QPointer game  = new Game;
      bool     acted = false;
      auto     told  = game->phase;
      ready(game.data());
      QObject::connect(game, &Game::phase, game, [&](Game::Phase phase) { told = phase; });
      attach(game, [&, act] {
        if(not std::exchange(acted, true))
        {
          act(game.data());
        }
      });
      game->startWave();
      game->advance(10000);
      const bool passed = acted and sound(game.data()) and (not game or told == game->phase);
      delete game;
      return int(passed);
    };
    const auto whole = [](Game* game) {
      return game->cleared() and game->empty() and game->shells()->count == 0;
    };
    deleted += run([](Game* game) { delete game; }, [](Game* game) { return game == nullptr; });
    renewed +=
        run([](Game* game) { game->startOver(); },
            [&](Game* game) {
              return whole(game)
                 and game->wave
                  == 0
                 and game->towers()->count
                  == 0
                 and game->gold
                  == 100;
            });
    played += run(play_on, [&](Game* game) {
      return whole(game) and game->wave == 1 and game->towers()->count == 2;
    });
    sold += run(
        [](Game* game) {
          while(game->towers()->count > 0)
          {
            game->sell(game->towers()->at(0));
          }
        },
        [&](Game* game) { return whole(game) and game->towers()->count == 0; });
  }
  return std::format(
      "shots deleted {} renewed {} played on {} sold {} of {}", deleted, renewed, played, sold,
      std::size(hooks));
}

/** @brief What is left of an old game in a new one, whose slots keep what the models removed. */
inline auto stress_old() -> std::string
{
  const auto fresh = [](Game* game) {
    game->set(game->speed, 0);
    game->startWave();
    game->advance(1);
  };
  const auto renew = [fresh](Game* game) {
    game->startOver();
    fresh(game);
  };
  const auto untouched = [](Game* game) {
    return game->killed
        == 0
       and game->leaked
        == 0
       and game->gold
        == 100
       and game->alive()
        == 1
       and game->creeps()->count
        == 1
       and game->creeps()->at(0)->health
        == grunt.health
       and game->shells()->count
        == 0;
  };
  const auto shooter = [](Game* game, int row) {
    return qobject_cast<Shooter*>(game->towers()->at(row));
  };

  QPointer game = new Game;
  fresh(game);
  auto* const old = game->creeps()->at(0);
  QObject::connect(game, &Game::phase, game, [&](Game::Phase phase) {
    if(phase == Game::Phase::building)
    {
      fresh(game);
      old->hit(1000);
    }
  });
  game->startOver();
  std::string said = std::format("old creep hit {}", untouched(game));
  delete game;

  const auto silent = [&](std::string_view name, auto const& play) {
    game       = new Game;
    bool sound = false;
    QObject::connect(game->shells(), &QAbstractItemModel::modelAboutToBeReset, game, [&] {
      sound = play(game.data());
    });
    game->startOver();
    said += std::format(", {} {}", name, sound);
    delete game;
  };

  silent("old mortar", [&](Game* game) {
    (void)game->build(Tower::Kind::mortar, 1, 2);
    QObject::connect(shooter(game, 0), &Shooter::fired, game, [&, game] { renew(game); });
    fresh(game);
    return untouched(game);
  });
  silent("beside an old mortar", [&](Game* game) {
    (void)game->build(Tower::Kind::mortar, 1, 2);
    (void)game->build(Tower::Kind::frost, 0, 0);
    QObject::connect(shooter(game, 0), &Shooter::fired, game, [&, game] { renew(game); });
    fresh(game);
    return untouched(game) and not game->creeps()->at(0)->slowed();
  });
  for(const int landing : {0, 1})
  {
    silent(landing == 0 ? "old shell" : "beside an old shell", [&](Game* game) {
      (void)game->build(Tower::Kind::mortar, 1, 2);
      (void)game->build(Tower::Kind::mortar, 2, 2);
      fresh(game);
      QObject::connect(game->shells()->at(1 - landing), &Shell::y, game, [&, game](int y) {
        if(y == cell_units)
        {
          renew(game);
        }
      });
      game->advance(Shell::flight);
      return untouched(game);
    });
    silent(landing == 0 ? "old creep" : "beside an old creep", [&](Game* game) {
      fresh(game);
      game->creeps()->add(std::make_unique<Creep>(grunt, game->creeps()));
      (void)game->creeps()->at(1)->walk();
      QObject::connect(game->creeps()->at(1 - landing), &Creep::x, game, [&, game](int x) {
        if(x == board_path().back().column * cell_units)
        {
          renew(game);
        }
      });
      while(game->creeps()->count > 1)
      {
        game->advance(1);
      }
      return untouched(game);
    });
  }
  silent("dead target", [&](Game* game) {
    (void)game->build(Tower::Kind::gun, 1, 2);
    fresh(game);
    game->advance(11);
    shooter(game, 0)->target->hit(1000);
    game->advance(1);
    return shooter(game, 0)->target == game->creeps()->at(0);
  });
  silent("dead when fired at", [&](Game* game) {
    (void)game->build(Tower::Kind::mortar, 1, 2);
    QObject::connect(
        shooter(game, 0), &Shooter::fired, game, [](Creep* creep) { creep->hit(1000); });
    fresh(game);
    return game->killed == 1 and game->shells()->count == 0;
  });
  return said;
}

/** @brief What a program hears and may do while a wave ends. */
inline auto stress_end() -> std::string
{
  enum class ending
  {
    cleared,
    won,
    lost
  };
  std::string said;
  const auto  play = [&](ending end, auto signal, auto const& act) {
    Game game;
    game.set(game.speed, 0);
    game.wave  = end == ending::won ? int(waves.size()) - 1 : 0;
    game.lives = end == ending::lost ? 1 : 20;
    QObject::connect(&game, &Game::phase, [&](Game::Phase phase) {
      said += std::format(" {}", reflex::enum_value_name(phase));
    });
    game.startWave();
    bool once = false;
    QObject::connect(game.shells(), signal, [&] {
      if(not std::exchange(once, true))
      {
        act(game);
      }
    });
    while(not once)
    {
      game.advance(1);
      for(auto const& creep : game.creeps()->all())
      {
        if(end != ending::lost and creep)
        {
          creep->hit(100000);
        }
      }
    }
    said += std::format(" lives {} kills {} ticking {}", game.lives, game.kills, game.ticking());
  };

  said += "renewed at the end";
  for(const ending end : {ending::cleared, ending::won, ending::lost})
  {
    play(end, &QAbstractItemModel::modelReset, [](Game& game) { game.startOver(); });
  }
  said += ", played on at the end";
  play(ending::cleared, &QAbstractItemModel::modelReset, [](Game& game) { game.startWave(); });
  said += ", sped up at the end";
  for(const ending end : {ending::cleared, ending::lost})
  {
    play(
        end, &QAbstractItemModel::modelAboutToBeReset, [](Game& game) { game.set(game.speed, 1); });
  }
  said += ", advanced at the end";
  play(
      ending::lost, &QAbstractItemModel::modelAboutToBeReset, [](Game& game) { game.advance(30); });
  said += ", killed at the end";
  play(ending::lost, &QAbstractItemModel::modelAboutToBeReset, [](Game& game) {
    for(auto const& creep : game.creeps()->all())
    {
      creep->hit(1000);
    }
  });
  return said;
}

/** @brief What a frost tower and a shot do to a boss, which no wave of the game has yet. */
inline auto stress_boss() -> std::string
{
  Game game;
  game.set(game.speed, 0);
  game.startWave();
  game.advance(45);
  auto*       tower  = qobject_cast<Frost*>(game.build(Tower::Kind::frost, 0, 0));
  int         pulses = 0;
  auto* const creeps = game.creeps();
  QObject::connect(tower, &Frost::pulsed, [&] { ++pulses; });
  creeps->add(std::make_unique<Creep>(boss, creeps));
  auto* const giant = creeps->at(creeps->count - 1);
  game.advance(5);
  giant->slow(10);
  giant->hit(10);
  std::string said = std::format(
      "boss at {} slowed {} health {} pulses {}", giant->x, giant->slowed(), giant->health, pulses);

  creeps->add(std::make_unique<Creep>(grunt, creeps));
  auto* const small = creeps->at(creeps->count - 1);
  game.advance(1);
  said += std::format(", beside a grunt {} {} pulses {}", giant->slowed(), small->slowed(), pulses);
  return said;
}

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
  while(qobject_cast<Shooter*>(game->towers()->at(0))->target == nullptr)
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
  game->sell(game->towers()->at(1));
  game->sell(game->towers()->at(1));
  game->startWave();
  game->advance(12);
  auto* const gun   = qobject_cast<Shooter*>(game->towers()->at(0));
  auto* const first = gun->target;
  gun->set(gun->mode, Shooter::TargetMode::last);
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

  game = new Game;
  game->set(game->speed, 0);
  game->lives = 1;
  game->startWave();
  const int gate = int(board_path().size() - 1) * cell_units;
  while(game->creeps()->count == 0 or game->creeps()->at(0)->travelled() < gate - grunt.speed)
  {
    game->advance(1);
  }
  (void)game->build(Tower::Kind::mortar, 10, 5);
  game->advance(1);
  said += std::format(
      ", lost with {} alive and {} shells", game->creeps()->count, game->shells()->count);
  delete game;

  game = new Game;
  game->set(game->speed, 0);
  game->startWave();
  game->advance(21);
  QObject::connect(game->creeps()->at(0), &Creep::slowTicks, game, [&] { game->startOver(); });
  (void)game->build(Tower::Kind::frost, 1, 2);
  game->advance(1);
  said += std::format(", over in a pulse {}", game->creeps()->count);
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
  said += ", " + stress_shots() + ", " + stress_old() + ", " + stress_end() + ", " + stress_boss();
  return said;
}
} // namespace outpost
