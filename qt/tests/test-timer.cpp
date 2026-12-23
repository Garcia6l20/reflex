#include <doctest/doctest.h>

#include <reflex/const_check.hpp>
#include <reflex/qt.hpp>

#include <QtCore/QCoreApplication>
#include <QtCore/QDeadlineTimer>
#include <QtCore/QObject>
#include <QtCore/QThread>

#include <chrono>
#include <thread>
#include <type_traits>

using namespace reflex::qt;

using namespace std::chrono_literals;

struct baseline : QObject
{
  int value = 0;
};

struct timerless : reflex::qt::object<timerless>
{
  [[= prop{}]] int value = 0;
};

static_assert(
    sizeof(timerless) == sizeof(baseline),
    "an object with no timer event costs no more than a plain QObject");

struct ticker : reflex::qt::object<ticker>
{
  void tick()
  {
    ++ticks;
  }

  void tock()
  {
    ++tocks;
  }

  timer<^^tick> tick_timer{this};
  timer<^^tock> tock_timer{this};

  int ticks = 0;
  int tocks = 0;
};

static_assert(sizeof(decltype(ticker::tick_timer)) == 2 * sizeof(void*));
static_assert(not std::is_default_constructible_v<decltype(ticker::tick_timer)>);
static_assert(not std::is_copy_constructible_v<decltype(ticker::tick_timer)>);
static_assert(not std::is_move_constructible_v<decltype(ticker::tick_timer)>);

struct base_ticker : reflex::qt::object<base_ticker>
{
  void beat()
  {
    ++beats;
  }

  timer<^^beat> beat_timer{this};

  int beats = 0;
};

struct derived_ticker : reflex::qt::object<derived_ticker, base_ticker>
{};

struct self_driven : reflex::qt::object<self_driven>
{
  void once()
  {
    ++fired;
    once_timer.stop();
  }

  void slower()
  {
    ++rounds;
    if(rounds == 1)
    {
      slower_timer.start(2ms);
      return;
    }
    slower_timer.stop();
  }

  void stepped(int by = 3)
  {
    steps += by;
  }

  timer<^^once>    once_timer{this};
  timer<^^slower>  slower_timer{this};
  timer<^^stepped> stepped_timer{this};

  int fired  = 0;
  int rounds = 0;
  int steps  = 0;
};

struct wants_an_argument
{
  void tick(int) {}
};

struct elsewhere
{
  void ping() {}
};

struct foreign_handler
{
  reflex::qt::timer<^^elsewhere::ping> t{this};
};

struct duplicate_handlers
{
  void beep() {}

  reflex::qt::timer<^^beep> a{this};
  reflex::qt::timer<^^beep> b{this};
};

namespace timer_meta = reflex::qt::detail;

static_assert(
    timer_meta::timer_handler_of(
        reflex::meta::member_named(^^ticker, "tick_timer", reflex::meta::access_context::unchecked()))
        == ^^ticker::tick,
    "a handler written in the class body is the same entity as one written outside");

TEST_CASE("a timer a class cannot dispatch is rejected at compile time")
{
  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(timer_meta::check_timer_handler(^^ticker::tick));
    REFLEX_CONSTEVAL_NOTHROW(timer_meta::validate_timers(^^ticker));
    REFLEX_CONSTEVAL_NOTHROW(timer_meta::validate_timers(^^derived_ticker));
    REFLEX_CONSTEVAL_NOTHROW(timer_meta::check_timer_handler(^^self_driven::stepped));
    REFLEX_CONSTEVAL_NOTHROW(
        timer_meta::check_timer_owner(^^derived_ticker, ^^base_ticker::beat));

    REFLEX_CONSTEVAL_THROWS_WITH("a timer names a non-static member function, but int is not one",
                                 timer_meta::check_timer_handler(^^int));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "a timer names a non-static member function, but elsewhere is not one",
        timer_meta::check_timer_handler(^^elsewhere));
    REFLEX_CONSTEVAL_THROWS_WITH("the timer t names void elsewhere::ping(), a member function of "
                                 "neither its own class nor a base",
                                 timer_meta::validate_timers(^^foreign_handler));
    REFLEX_CONSTEVAL_THROWS_WITH("the timers a and b both name void duplicate_handlers::beep(); "
                                 "declare one timer per handler",
                                 timer_meta::validate_timers(^^duplicate_handlers));
    REFLEX_CONSTEVAL_THROWS_WITH("a timer calls its handler with no argument, and void "
                                 "wants_an_argument::tick(int) requires one",
                                 timer_meta::check_timer_handler(^^wants_an_argument::tick));
    REFLEX_CONSTEVAL_THROWS_WITH("a timer for void ticker::tick() is owned by a base_ticker, which "
                                 "declares no such timer and would never fire it; write {this}",
                                 timer_meta::check_timer_owner(^^base_ticker, ^^ticker::tick));
  }
}

namespace
{
QCoreApplication& application()
{
  static int              argc   = 1;
  static char             arg0[] = "reflex-test-qt-timer";
  static char*            argv[] = {arg0, nullptr};
  static QCoreApplication instance(argc, argv);
  return instance;
}

/** @brief spins the event loop until @p done or the deadline, without sleeping
 *
 * @return `false` when the deadline is what ended the wait, which every caller
 *         asserts against so that a silently never-firing timer fails loudly.
 */
template <typename Predicate> bool spin_until(Predicate done, std::chrono::milliseconds budget)
{
  QDeadlineTimer deadline(budget);
  while(not done())
  {
    if(deadline.hasExpired())
    {
      return false;
    }
    QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents, 10);
  }
  return true;
}
}

TEST_CASE("a timer fires and stops firing once stopped")
{
  application();

  ticker t;
  CHECK_FALSE(t.tick_timer.isActive());
  CHECK_FALSE(t.tick_timer.stop());

  REQUIRE(t.tick_timer.start(1ms));
  CHECK(t.tick_timer.isActive());

  REQUIRE(spin_until([&t] { return t.ticks > 0; }, 2s));
  CHECK(t.tocks == 0);

  CHECK(t.tick_timer.stop());
  CHECK_FALSE(t.tick_timer.isActive());
  CHECK_FALSE(t.tick_timer.stop());

  const int seen = t.ticks;
  CHECK_FALSE(spin_until([&t, seen] { return t.ticks > seen; }, 100ms));
  CHECK(t.ticks == seen);
}

TEST_CASE("two timers on one class fire independently")
{
  application();

  ticker t;
  REQUIRE(t.tick_timer.start(1));
  REQUIRE(t.tock_timer.start(1));
  REQUIRE(spin_until([&t] { return t.ticks > 0 and t.tocks > 0; }, 2s));

  CHECK(t.tick_timer.stop());
  const int ticks = t.ticks;
  const int tocks = t.tocks;

  REQUIRE(spin_until([&t, tocks] { return t.tocks > tocks; }, 2s));
  CHECK(t.ticks == ticks);
}

TEST_CASE("starting a running timer replaces its interval")
{
  application();

  ticker t;
  REQUIRE(t.tick_timer.start(1h));
  REQUIRE(t.tick_timer.start(1ms));
  CHECK(spin_until([&t] { return t.ticks > 0; }, 2s));

  REQUIRE(t.tick_timer.start(1h));
  const int seen = t.ticks;
  CHECK_FALSE(spin_until([&t, seen] { return t.ticks > seen; }, 50ms));
  CHECK(t.tick_timer.isActive());
}

TEST_CASE("a handler stops and restarts its own timer")
{
  application();

  self_driven d;
  REQUIRE(d.once_timer.start(1ms));
  REQUIRE(d.slower_timer.start(1ms));
  REQUIRE(d.stepped_timer.start(1ms));

  REQUIRE(spin_until([&d] { return d.fired > 0 and d.rounds > 1 and d.steps > 0; }, 2s));
  CHECK_FALSE(d.once_timer.isActive());
  CHECK_FALSE(d.slower_timer.isActive());
  CHECK(d.steps % 3 == 0);

  CHECK_FALSE(spin_until([&d] { return d.fired > 1 or d.rounds > 2; }, 50ms));
}

TEST_CASE("a derived object drives a timer its base declares")
{
  application();

  derived_ticker t;
  REQUIRE(t.beat_timer.start(1ms));
  REQUIRE(spin_until([&t] { return t.beats > 0; }, 2s));
  CHECK(t.beat_timer.stop());
}

TEST_CASE("a timer Qt refuses to start is inactive")
{
  bool        started = true;
  bool        active  = true;
  std::thread bare(
      [&]
      {
        ticker t;
        started = t.tick_timer.start(1ms);
        active  = t.tick_timer.isActive();
      });
  bare.join();
  CHECK_FALSE(started);
  CHECK_FALSE(active);
}

TEST_CASE("a call from another thread leaves the timer alone")
{
  application();

  ticker t;
  REQUIRE(t.tick_timer.start(1ms));

  bool        stopped   = true;
  bool        restarted = true;
  std::thread other(
      [&]
      {
        stopped   = t.tick_timer.stop();
        restarted = t.tick_timer.start(1h);
      });
  other.join();
  CHECK_FALSE(stopped);
  CHECK_FALSE(restarted);
  CHECK(t.tick_timer.isActive());

  CHECK(spin_until([&t] { return t.ticks > 0; }, 2s));
  CHECK(t.tick_timer.stop());
}

TEST_CASE("QObject's own startTimer and killTimer stay reachable")
{
  application();

  ticker    t;
  const int id = t.startTimer(1000);
  CHECK(id != 0);
  REQUIRE(t.tick_timer.start(1h));
  t.killTimer(id);
  CHECK(t.tick_timer.isActive());
}
