#pragma once

#include <outpost/creep.hpp>

#include <reflex/enum.hpp>

#include <QtCore/qstring.h>

#include <algorithm>
#include <chrono>
#include <format>
#include <memory>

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

  [[= qt::prop{.write = false}]] Phase phase = Phase::building;
  [[= qt::prop{.write = false}]] int   gold  = 100;
  [[= qt::prop{.write = false}]] int   lives = 20;
  [[= qt::prop{.write = false}]] int   wave  = 0;

  /** @brief the creeps of the current wave that entered, were killed and got through */
  [[= qt::prop{.write = false}]] int spawned = 0;
  [[= qt::prop{.write = false}]] int killed  = 0;
  [[= qt::prop{.write = false}]] int leaked  = 0;

  /** @brief the creeps killed in the whole game */
  [[= qt::prop{.write = false}]] int kills = 0;

  /** @brief 0 to 4 times the normal speed, 0 stops the loop */
  [[= qt::prop{}]] int speed = 1;

  [[= qt::prop{}]] const QList<cell> path = board_path();

  [[= qt::prop{}, = qt::depends<^^phase>]] bool playing() const
  {
    return phase == Phase::running;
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
  [[= qt::prop{}, = qt::depends<^^alive, ^^remaining>]] bool cleared() const
  {
    return alive() == 0 and remaining() == 0;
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

  [[= qt::prop{}, = qt::depends<^^score>]] Rating rating() const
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

  /** @brief Plays @p ticks of the wave, whatever the speed. A slot may delete the game. */
  [[= qt::invocable]] void advance(int ticks)
  {
    const QPointer self = this;
    for(int i = 0; i < ticks and self and playing(); ++i)
    {
      step();
    }
  }

  /** @brief whether the loop plays by itself */
  [[= qt::invocable]] bool ticking() const
  {
    return loop.isActive();
  }

  [[= qt::prop{.constant = true}]] CreepModel* creeps() const
  {
    return &creeps_;
  }

private:
  auto size_of_wave() const -> int
  {
    return wave == 0 ? 0 : waves[wave - 1].count;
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
    if(cleared() and playing())
    {
      finish(wave == int(waves.size()) ? Phase::won : Phase::building);
    }
  }

  void finish(Phase next)
  {
    loop.stop();
    change(phase, next);
  }

  void tick()
  {
    advance(1);
  }

  void step()
  {
    const QPointer self = this;
    const int      now  = tick_++;
    if(remaining() > 0 and now % waves[wave - 1].spacing == 0)
    {
      spawn(waves[wave - 1].creep);
    }
    if(not self)
    {
      return;
    }
    for(auto const& creep : creeps_.all())
    {
      if(creep and creep->walk() and creep and playing())
      {
        leak(creep);
      }
    }
  }

  void spawn(creep_spec const& kind)
  {
    auto        creep = std::make_unique<Creep>(kind, &creeps_);
    auto* const added = creep.get();
    connect(added, &Creep::died, this, [this, added] { kill(added); });

    const QPointer self = this;
    creeps_.add(std::move(creep));
    if(self)
    {
      change(spawned, spawned + 1);
    }
  }

  /** @brief Takes @p creep off the board, and pays for it unless the game is over. */
  void kill(Creep* creep)
  {
    const QPointer self   = this;
    const int      bounty = creep->spec.bounty;
    creeps_.remove(creep);
    if(self and playing())
    {
      change(killed, killed + 1, kills, kills + 1, gold, gold + bounty);
    }
  }

  void leak(Creep* creep)
  {
    const QPointer self = this;
    creeps_.remove(creep);
    if(self and playing())
    {
      change(leaked, leaked + 1, lives, lives - 1);
    }
  }

  mutable CreepModel creeps_{this};
  qt::timer<^^tick>  loop{this};
  int                tick_          = 0;
  int                resumed_speed_ = 1;
};
} // namespace outpost
