#include <doctest/doctest.h>

#include <reflex/const_check.hpp>
#include <reflex/qt.hpp>

#include <QtCore/QString>

#include <cmath>
#include <cstddef>
#include <functional>
#include <latch>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <utility>

namespace qt  = reflex::qt;
namespace qtd = reflex::qt::detail;

namespace changing
{
static std::string               trace;
static std::function<void(char)> on_step;

static void note(char step, int value)
{
  trace += step + std::to_string(value) + ' ';
  if(on_step)
  {
    on_step(step);
  }
}

struct opaque
{
  int value = 0;
};

struct walker : qt::object<walker>
{
  [[= qt::prop{.write = false}]] int                   x     = 0;
  [[= qt::prop{.write = false}]] int                   y     = 0;
  [[= qt::prop{}]] int                               speed = 1;
  [[= qt::prop{.write = false}]] QString               name;
  [[= qt::prop{.write = false}]] opaque                mark;
  [[= qt::prop{.write = false, .notify = false}]] long quiet  = 0;
  [[= qt::prop{.constant = true}]] int                 serial = 7;

  [[= qt::prop{}, = qt::depends<^^x, ^^y>]] int distance() const
  {
    return x + y;
  }

  [[= qt::listener<^^x>]] void onX(int value)
  {
    note('x', value);
  }
  [[= qt::setter<^^speed>]] void setSpeed(int value)
  {
    ++setters;
    change(speed, value > 10 ? 10 : value);
  }

  void moveTo(int to_x, int to_y)
  {
    change(x, to_x, y, to_y);
  }
  void swap()
  {
    change(x, y, y, x);
  }
  void there_and_back(int to_x)
  {
    change(x, to_x, y, y, x, x);
  }
  void twice(int first, int second)
  {
    change(x, first, x, second);
  }
  void hush_both(int value)
  {
    change(quiet, value, quiet, value + 1);
  }
  void moveInLambda(int to_x)
  {
    [this, to_x] { change(x, to_x); }();
  }
  void rename(char const* to)
  {
    change(name, to);
  }
  void clearName()
  {
    change(name, {});
  }
  void remark(int value)
  {
    change(mark, opaque{value});
  }
  void hush(int value)
  {
    change(quiet, value);
    change(quiet, value + 1, x, value);
  }
  void jumpByName(short to)
  {
    change<"x">(to);
  }
  int setters = 0;
};

struct runner : qt::object<runner, walker>
{
  [[= qt::prop{.write = false}]] int laps = 0;

  void run()
  {
    change(laps, laps + 1, x, 9);
    change<"y">(8);
  }
};

template <typename T> struct cell : qt::object<cell<T>>
{
  [[= qt::prop{.write = false}]] T value{};
  [[= qt::prop{.write = false}]] T last{};

  void put(T to)
  {
    this->change(value, to, last, value);
    this->change(value, to);
  }
};

struct owner : qt::object<owner>
{
  [[= qt::prop{.write = false}]] std::shared_ptr<int> shared;
  [[= qt::prop{.write = false}]] std::unique_ptr<int> owned;
  [[= qt::prop{.write = false}]] int                  count = 0;

  [[= qt::getter<^^owned>]] std::unique_ptr<int> getOwned() const
  {
    return owned ? std::make_unique<int>(*owned) : nullptr;
  }

  void take(std::unique_ptr<int> value)
  {
    change(owned, std::move(value));
  }
  void takeBoth(std::unique_ptr<int> value, int to)
  {
    change(owned, std::move(value), count, to);
  }
};

struct reading : qt::gadget<reading>
{
  [[= qt::prop{.write = false}]] int value  = 0;
  [[= qt::prop{.write = false}]] int silent = 0;

  [[= qt::listener<^^value>]] void onValue(int to)
  {
    note('v', to);
  }

  void read(int to)
  {
    change(value, to, silent, to);
    change(silent, to + 1);
  }
};
static_assert(std::is_aggregate_v<reading>);

struct [[= qt::publish]] extended : reading
{
  [[= qt::prop{.write = false}]] int depth = 0;

  [[= qt::listener<^^depth>]] void onDepth(int to)
  {
    note('d', to);
  }

  void dive(int to)
  {
    change(depth, to, value, to);
  }
};

struct virtual_reading : qt::gadget<virtual_reading>
{
  virtual ~virtual_reading() = default;
};
struct over_virtual : qt::gadget<over_virtual, virtual_reading>
{
  [[= qt::prop{.write = false}]] int value = 0;

  [[= qt::listener<^^value>]] void onValue(int to)
  {
    note('v', to);
  }

  void read(int to)
  {
    change(value, to);
  }
};

struct with_change : qt::object<with_change>
{
  [[= qt::slot]] void change()
  {
    ++calls;
  }

  int calls = 0;
};
struct under_change : qt::object<under_change, with_change>
{
  [[= qt::prop{.write = false}]] int level = 0;

  void raise()
  {
    change(level, 1);
    with_change::change();
  }
};

struct geared : qt::object<geared>
{
  [[= qt::prop{}]] int speed = 0;
  [[= qt::prop{}]] int gear  = 0;
  [[= qt::prop{}]] int load  = 0;

  [[= qt::prop{}, = qt::depends<^^speed>]] int twice() const
  {
    return 2 * speed;
  }

  [[= qt::listener<^^speed>]] void onSpeed(int value)
  {
    note('l', value);
  }

  [[= qt::setter<^^speed>]] void setSpeed(int value)
  {
    body(*this, value > 10 ? 10 : value);
  }
  [[= qt::resetter<^^speed>]] void clearSpeed()
  {
    setSpeed(0);
  }

  [[= qt::prop{}, = qt::depends<^^speed, ^^gear>]] int both() const
  {
    return 100 * speed + gear;
  }

  void shift(int value)
  {
    change(gear, value);
  }

  [[= qt::setter<^^gear>]] void setGear(int value)
  {
    change(speed, value * 2);
    change(gear, value);
  }
  [[= qt::resetter<^^load>]] void clearLoad()
  {
    change(load, 0);
  }

  void plain(int value)
  {
    speed = value;
  }
  void told(int value)
  {
    speed = value;
    announce(speed);
  }
  void changed(int value)
  {
    change(speed, value);
  }
  void changed_by_name(int value)
  {
    change<"speed">(value);
  }
  void changed_pair(int value)
  {
    change(speed, value, gear, value / 2);
  }
  void changed_with_load(int value, int to)
  {
    change(speed, value, load, to);
  }
  void changed_twice(int value)
  {
    change(speed, value);
    change(speed, value + 1);
  }
  void changed_in_a_helper(int value)
  {
    [this, value] { changed(value); }();
  }

  std::function<void(geared&, int)> body = &geared::changed;
};

struct geared_reading : qt::gadget<geared_reading>
{
  [[= qt::prop{}]] int value = 0;

  [[= qt::setter<^^value>]] void setValue(int to)
  {
    change(value, to);
  }
  [[= qt::listener<^^value>]] void onValue(int to)
  {
    note('v', to);
  }
};

struct damage_stats : qt::gadget<damage_stats>
{
  [[= qt::prop{}]] int damage = 0;

  [[= qt::setter<^^damage>]] void setDamage(int value)
  {
    change(damage, value);
  }
  [[= qt::listener<^^damage>]] void onDamage(int value)
  {
    note('d', value);
  }

  bool operator==(damage_stats const& other) const
  {
    return damage == other.damage;
  }
};
struct armed : qt::object<armed>
{
  [[= qt::prop{}]] damage_stats stats;

  [[= qt::setter<^^stats>]] void setStats(damage_stats const& value)
  {
    stats.setDamage(value.damage);
  }
  [[= qt::listener<^^stats>]] void onStats()
  {
    note('s', stats.damage);
  }
};

struct rounded : qt::object<rounded>
{
  [[= qt::prop{}]] int raw = 0;

  [[= qt::getter<^^raw>]] int getRaw() const
  {
    return raw / 10;
  }
  [[= qt::setter<^^raw>]] void setRaw(int value)
  {
    change(raw, value);
  }
  [[= qt::prop{}, = qt::depends<^^raw>]] int exact() const
  {
    return raw;
  }

  [[= qt::prop{}]] opaque           blob;
  [[= qt::prop{.read = false}]] int sink = 0;
  [[= qt::prop{}]] std::string_view view;

  std::function<void(rounded&)> blob_body;

  [[= qt::setter<^^blob>]] void setBlob(opaque value)
  {
    if(blob_body)
    {
      return blob_body(*this);
    }
    change(blob, value);
  }
  [[= qt::prop{}]] double ratio = 0;
  [[= qt::setter<^^ratio>]] void setRatio(double value)
  {
    change(ratio, value);
  }
  [[= qt::setter<^^sink>]] void setSink(int value)
  {
    change(sink, value);
  }
  void blob_told_after()
  {
    change(blob, opaque{1});
    announce(blob);
  }
  void blob_told_before()
  {
    blob = opaque{1};
    announce(blob);
  }
  void blob_assigned_after()
  {
    change(blob, opaque{1});
    blob = opaque{2};
  }

  [[= qt::setter<^^view>]] void setView(std::string_view value)
  {
    change(view, value);
  }
};

struct board : qt::object<board>
{
  [[= qt::prop{}]] int                 map   = 1;
  [[= qt::prop{.write = false}]] int   phase = 3;
  [[= qt::prop{}, = qt::depends<^^map>]] int path() const
  {
    return map * 100;
  }
  [[= qt::setter<^^map>]] void setMap(int to)
  {
    if(to <= 3)
    {
      change(map, to, phase, 0);
    }
  }
};

template <bool Object>
struct remote
    : std::conditional_t<Object, qt::object<remote<Object>>, qt::gadget<remote<Object>>>
{
  std::function<void(remote&, int)> body;

  [[= qt::prop{}]] int value() const
  {
    return far_;
  }
  [[= qt::setter<^^value>]] void setValue(int to)
  {
    far_ = to;
    run(to);
  }
  [[= qt::resetter<^^value>]] void clearValue()
  {
    far_ = 7;
    run(7);
  }
  [[= qt::listener<^^value>]] void onValue(int to)
  {
    note('v', to);
  }

private:
  void run(int to)
  {
    if(const auto once = std::exchange(body, nullptr))
    {
      once(*this, to);
    }
  }

  int far_ = 0;
};

static void observe(geared& g)
{
  QObject::connect(&g, &geared::speed, [](int value) { note('S', value); });
  QObject::connect(&g, &geared::gear, [](int value) { note('G', value); });
  QObject::connect(&g, &geared::load, [](int value) { note('L', value); });
  QObject::connect(&g, &geared::propertyChanged<"twice">, [](int value) { note('T', value); });
}

static void observe(walker& w)
{
  QObject::connect(&w, &walker::x, [](int value) { note('X', value); });
  QObject::connect(&w, &walker::y, [](int value) { note('Y', value); });
  QObject::connect(&w, &walker::speed, [](int value) { note('S', value); });
  QObject::connect(&w, &walker::propertyChanged<"distance">, [](int value) { note('D', value); });
}

static void reset_trace()
{
  trace.clear();
  on_step = nullptr;
}
}

using namespace changing;

TEST_CASE("change writes a read-only member and announces it when it differs")
{
  reset_trace();
  walker w;
  observe(w);
  w.moveInLambda(3);
  CHECK(trace == "x3 X3 D3 ");
  w.moveInLambda(3);
  CHECK(trace == "x3 X3 D3 ");
  w.jumpByName(4);
  w.jumpByName(4);
  CHECK(trace == "x3 X3 D3 x4 X4 D4 ");

  int renamed = 0;
  QObject::connect(&w, &walker::name, [&] { ++renamed; });
  w.rename("a");
  w.rename("a");
  CHECK(w.name == QStringLiteral("a"));
  w.clearName();
  CHECK(w.name.isEmpty());
  CHECK(renamed == 2);
}

TEST_CASE("change of pairs announces only what changed, as one change")
{
  reset_trace();
  walker w;
  observe(w);
  w.moveTo(1, 2);
  CHECK(trace == "x1 X1 Y2 D3 ");
  trace.clear();
  w.moveTo(1, 5);
  CHECK(trace == "Y5 D6 ");
  trace.clear();
  w.moveTo(1, 5);
  CHECK(trace.empty());
  w.swap();
  CHECK(trace == "x5 X5 Y1 D6 ");
  CHECK(w.x == 5);
  CHECK(w.y == 1);
}

TEST_CASE("a member given twice to change takes its last value and is compared with the first")
{
  reset_trace();
  walker w;
  observe(w);
  w.there_and_back(4);
  CHECK(w.x == 0);
  CHECK(trace.empty());
  w.twice(4, 5);
  CHECK(w.x == 5);
  CHECK(trace == "x5 X5 D5 ");
  w.twice(5, 6);
  CHECK(trace == "x5 X5 D5 x6 X6 D6 ");
}

TEST_CASE("change notifies every write of a type that does not compare")
{
  walker w;
  int    marks = 0;
  QObject::connect(&w, &walker::mark, [&] { ++marks; });
  w.remark(1);
  w.remark(1);
  CHECK(marks == 2);
  CHECK(w.mark.value == 1);
}

TEST_CASE("change assigns a property nobody hears and announces nothing")
{
  reset_trace();
  walker w;
  observe(w);
  w.hush(6);
  CHECK(w.quiet == 7);
  CHECK(trace == "x6 X6 D6 ");
  w.hush_both(8);
  CHECK(w.quiet == 9);
  CHECK(trace == "x6 X6 D6 ");
}

TEST_CASE("a setter announces what it writes, in one order whoever calls it")
{
  struct row
  {
    std::function<void(geared&, int)> body;
    std::string_view                  written;
    std::string_view                  unchanged;
    std::string_view                  direct;
  };
  const row rows[] = {
      {&geared::plain, "l10 S10 T20 ", "", ""},
      {&geared::told, "l10 S10 T20 ", "l10 S10 T20 ", "l4 S4 T8 "},
      {&geared::changed, "l10 S10 T20 ", "", "l4 S4 T8 "},
      {&geared::changed_by_name, "l10 S10 T20 ", "", "l4 S4 T8 "},
      {&geared::changed_in_a_helper, "l10 S10 T20 ", "", "l4 S4 T8 "},
      {&geared::changed_pair, "l10 S10 G5 T20 ", "", "l4 S4 G2 T8 "},
      {&geared::changed_twice,
       "l10 S10 T20 l11 S11 T22 ",
       "l10 S10 T20 l11 S11 T22 ",
       "l4 S4 T8 l5 S5 T10 "},
  };
  for(auto const& [body, written, unchanged, direct] : rows)
  {
    CAPTURE(written);
    geared g;
    g.body = body;
    observe(g);
    reset_trace();
    g.set(g.speed, 20);
    CHECK(trace == written);
    trace.clear();
    g.set(g.speed, 30);
    CHECK(trace == unchanged);
    trace.clear();
    g.setSpeed(4);
    CHECK(trace == direct);
  }
}

TEST_CASE("a setter that ends where it began still tells what change did")
{
  geared g;
  observe(g);
  int told = 0;
  QObject::connect(&g, &geared::propertyChanged<"both">, [&](int value) { told = value; });

  g.body = [](geared& self, int value)
  {
    self.changed(value + 5);
    self.shift(1);
    self.changed(value);
  };
  g.set(g.speed, 0);
  CHECK(g.speed == 0);
  CHECK(g.both() == 1);
  CHECK(told == g.both());
}

TEST_CASE("a setter that ends where it began tells what pairs did")
{
  geared g;
  int    told = 0;
  QObject::connect(&g, &geared::propertyChanged<"both">, [&](int value) { told = value; });

  g.body = [](geared& self, int value)
  {
    self.changed_pair(value + 5);
    self.changed_with_load(value, 1);
  };
  g.set(g.speed, 0);
  CHECK(g.speed == 0);
  CHECK(g.both() == 2);
  CHECK(told == g.both());
}

TEST_CASE("a slot that writes the property back is not the last one told")
{
  geared g;
  int    told   = 0;
  bool   nested = false;
  QObject::connect(&g, &geared::speed, [&](int value) { told = value; });
  QObject::connect(&g,
                   &geared::gear,
                   [&]
                   {
                     if(not std::exchange(nested, true))
                     {
                       g.set(g.speed, 3);
                     }
                   });
  g.body = [](geared& self, int value)
  {
    self.shift(value + 1);
    self.changed(value);
  };
  g.set(g.speed, 0);
  CHECK(g.speed == 0);
  CHECK(told == g.speed);
}

TEST_CASE("a setter tells the dependents of a change its getter hides")
{
  rounded r;
  int     told = 0;
  QObject::connect(&r, &rounded::propertyChanged<"exact">, [&](int value) { told = value; });
  r.set(r.raw, 11);
  CHECK(told == 11);
  r.set(r.raw, 12);
  CHECK(told == r.exact());
}

TEST_CASE("a setter that throws after change tells what it changed, then throws")
{
  geared g;
  observe(g);
  g.body = [](geared& self, int value)
  {
    self.changed(value);
    throw 1;
  };
  reset_trace();
  CHECK_THROWS_AS(g.set(g.speed, 5), int);
  CHECK(trace == "l5 S5 T10 ");
  trace.clear();
  CHECK_THROWS_AS(g.set(g.speed, 5), int);
  CHECK(trace.empty());

  auto* const gone = new geared;
  gone->body       = g.body;
  QObject::connect(gone, &geared::speed, [gone] { delete gone; });
  CHECK_THROWS_AS(gone->set(gone->speed, 5), int);

  auto* const deleted = new geared;
  deleted->body       = [](geared& self, int value)
  {
    self.changed(value);
    delete &self;
    throw 1;
  };
  CHECK_THROWS_AS(deleted->set(deleted->speed, 5), int);

  geared h;
  h.body = g.body;
  QObject::connect(&h, &geared::speed, [] { throw 2.5; });
  CHECK_THROWS_AS(h.set(h.speed, 5), double);
  h.body = &geared::changed;
  CHECK_THROWS_AS(h.setSpeed(6), double);
}

TEST_CASE("a setter that replaces a whole board tells it in the order of its list")
{
  const auto heard = [](auto&& write)
  {
    board b;
    QObject::connect(&b, &board::phase, [&b](int value) { note('p', value * 1000 + b.map); });
    QObject::connect(&b, &board::map, [](int value) { note('m', value); });
    QObject::connect(&b, &board::propertyChanged<"path">, [](int value) { note('r', value); });
    reset_trace();
    write(b);
    return trace;
  };
  CHECK(heard([](board& b) { b.setMap(2); }) == "m2 p2 r200 ");
  CHECK(heard([](board& b) { b.set(b.map, 2); }) == "m2 p2 r200 ");
  CHECK(heard([](board& b) { b.setProperty<"map">(2); }) == "m2 p2 r200 ");
  CHECK(heard([](board& b) { b.QObject::setProperty("map", 2); }) == "m2 p2 r200 ");
  CHECK(heard([](board& b) { b.set(b.map, 4); }) == "");
}

TEST_CASE("the last value told in a setter is the one it leaves")
{
  struct row
  {
    char const*                       name;
    std::function<void(geared&, int)> body;
    std::string_view                  written;
  };
  const row rows[] = {
      {"assigned after change",
       [](geared& self, int value)
       {
         self.changed(value);
         self.plain(value + 1);
       }, "l4 S4 T8 l5 S5 T10 "},
      {"back to the value before the write",
       [](geared& self, int value)
       {
         self.changed(value);
         self.plain(0);
       }, "l4 S4 T8 l0 S0 T0 "},
      {"another value announced in between",
       [](geared& self, int value)
       {
         self.changed(value);
         self.told(9);
         self.plain(value);
       }, "l4 S4 T8 l9 S9 T18 l4 S4 T8 "},
      {"change after announce",
       [](geared& self, int value)
       {
         self.told(9);
         self.changed(value);
       }, "l9 S9 T18 l4 S4 T8 "},
  };
  for(auto const& [name, body, written] : rows)
  {
    CAPTURE(name);
    geared g;
    g.body = body;
    observe(g);
    reset_trace();
    g.set(g.speed, 4);
    CHECK(trace == written);
  }
}

TEST_CASE("a listener that corrects the value a setter told is told once")
{
  geared g;
  observe(g);
  reset_trace();
  on_step = [&g](char step)
  {
    if(step == 'l')
    {
      g.plain(3);
    }
  };
  g.set(g.speed, 8);
  CHECK(g.speed == 3);
  CHECK(trace == "l8 S3 T6 ");
  reset_trace();
}

TEST_CASE("a slot that sets the property leaves its last value as the last one told")
{
  for(const bool returns : {false, true})
  {
    CAPTURE(returns);
    geared g;
    bool   nested = false;
    observe(g);
    QObject::connect(&g,
                     &geared::speed,
                     [&]
                     {
                       if(not std::exchange(nested, true))
                       {
                         g.set(g.speed, 3);
                       }
                     });
    g.body = [&nested, returns](geared& self, int value)
    {
      if(nested)
      {
        return self.plain(value);
      }
      self.changed(value);
      if(returns)
      {
        self.plain(value);
      }
    };
    reset_trace();
    g.set(g.speed, 8);
    CHECK(g.speed == (returns ? 8 : 3));
    CHECK(trace == (returns ? "l8 S8 l3 S3 T6 T6 l8 S8 T16 " : "l8 S8 l3 S3 T6 T6 "));
  }
}

TEST_CASE("the write of a property without a member adds nothing to what its setter told")
{
  const auto check = []<bool Object>(std::bool_constant<Object>)
  {
    using far        = remote<Object>;
    const auto heard = [](auto body, bool resets = false)
    {
      far r;
      r.body = body;
      reset_trace();
      if(resets)
      {
        r.template resetProperty<"value">();
      }
      else
      {
        r.template setProperty<"value">(5);
      }
      return trace;
    };
    CHECK(heard([](far&, int) {}) == "v5 ");
    CHECK(heard([](far& self, int) { self.template announce<"value">(); }) == "v5 ");
    CHECK(heard([](far& self, int to) { self.template setProperty<"value">(to + 1); }) == "v6 ");
    CHECK(heard([](far& self, int) { self.template resetProperty<"value">(); }) == "v7 ");
    CHECK(heard([](far& self, int) { self.template announce<"value">(); }, true) == "v7 ");
    CHECK(heard([](far& self, int to)
                {
                  self.template setProperty<"value">(to + 1);
                  self.setValue(to);
                })
          == "v6 v5 ");
  };
  check(std::true_type{});
  check(std::false_type{});
}

TEST_CASE("NaN told in a setter is told again by the write")
{
  rounded r;
  int     heard = 0;
  QObject::connect(&r, &rounded::ratio, [&] { ++heard; });
  r.set(r.ratio, 2.0);
  CHECK(heard == 1);
  r.set(r.ratio, std::nan(""));
  CHECK(heard == 3);
}

TEST_CASE("the first member of a gadget is told apart from the gadget")
{
  reset_trace();
  armed a;
  a.set(a.stats, damage_stats{{}, 4});
  CHECK(trace == "d4 s4 ");
}

TEST_CASE("a write further out is found past a nested one, during it and after")
{
  geared g;
  observe(g);
  g.body = [](geared& self, int value)
  {
    self.set(self.gear, value + 1);
    self.changed(value);
  };
  reset_trace();
  g.set(g.speed, 4);
  CHECK(g.speed == 4);
  CHECK(trace == "l10 S10 T20 G5 l4 S4 T8 ");
}

TEST_CASE("announce of several properties in a setter tells at once")
{
  geared g;
  observe(g);
  g.body = [](geared& self, int value)
  {
    self.changed(value);
    self.announce(self.speed, self.gear);
  };
  reset_trace();
  g.set(g.speed, 4);
  CHECK(trace == "l4 S4 T8 l4 S4 G0 T8 ");
}

TEST_CASE("change in the setter of a type nothing can compare announces once")
{
  rounded r;
  int     heard = 0;
  QObject::connect(&r, &rounded::blob, [&] { ++heard; });
  QObject::connect(&r, &rounded::propertyChanged<"sink">, [&] { ++heard; });
  QObject::connect(&r, &rounded::view, [&] { ++heard; });
  r.set(r.blob, opaque{1});
  CHECK(heard == 1);
  r.set(r.sink, 1);
  CHECK(heard == 2);
  r.set(r.view, "a");
  CHECK(heard == 3);
}

TEST_CASE("a telling of a type nothing can compare stands until the end of the setter")
{
  rounded r;
  int     heard = 0;
  QObject::connect(&r, &rounded::blob, [&] { ++heard; });
  const auto count = [&](auto body)
  {
    heard       = 0;
    r.blob_body = body;
    r.set(r.blob, opaque{});
    return heard;
  };
  CHECK(count([](rounded&) {}) == 1);
  CHECK(count(&rounded::blob_told_after) == 2);
  CHECK(count(&rounded::blob_told_before) == 1);
  CHECK(count(&rounded::blob_assigned_after) == 1);
}

TEST_CASE("the object may be deleted at any step of a change in its setter")
{
  for(char at : std::string_view{"lSGT"})
  {
    CAPTURE(at);
    auto* const g       = new geared;
    bool        deleted = false;
    observe(*g);
    g->body = &geared::changed_pair;
    reset_trace();
    on_step = [&, at](char step)
    {
      if(step == at)
      {
        deleted = true;
        delete g;
      }
    };
    g->set(g->speed, 4);
    CHECK(deleted);
    CHECK(trace.find(at) == trace.find_last_of("lSGT"));
  }
  reset_trace();
}

TEST_CASE("every way to write a property announces a change in its setter once")
{
  geared g;
  observe(g);
  const auto heard = [&](auto&& write)
  {
    reset_trace();
    write();
    return trace;
  };
  CHECK(heard([&] { g.setProperty<"speed">(1); }) == "l1 S1 T2 ");
  CHECK(heard([&] { g.QObject::setProperty("speed", 2); }) == "l2 S2 T4 ");
  walker w;
  QObject::connect(&w, &walker::x, &g, &geared::speed);
  CHECK(heard([&] { w.moveInLambda(3); }) == "x3 l3 S3 T6 ");
  CHECK(heard([&] { g.reset(g.speed); }) == "l0 S0 T0 ");
  g.set(g.speed, 4);
  CHECK(heard([&] { g.resetProperty<"speed">(); }) == "l0 S0 T0 ");
  g.set(g.load, 4);
  CHECK(heard([&] { g.reset(g.load); }) == "L0 ");
  CHECK(heard([&] { g.set(g.gear, 3); }) == "l6 S6 T12 G3 ");

  geared_reading r;
  CHECK(heard([&] { r.set(r.value, 2); }) == "v2 ");
  CHECK(heard([&] { r.setValue(3); }) == "v3 ");
}

TEST_CASE("a write that comes back through the slot of another property ends")
{
  geared g;
  observe(g);
  bool nested = false;
  QObject::connect(&g,
                   &geared::gear,
                   [&]
                   {
                     if(not std::exchange(nested, true))
                     {
                       g.set(g.speed, 3);
                     }
                   });
  g.body = &geared::changed_pair;
  reset_trace();
  g.set(g.speed, 8);
  CHECK(g.speed == 3);
  CHECK(trace == "l8 S8 G4 l3 S3 G1 T6 T6 ");

  geared h;
  observe(h);
  QObject::connect(&h, &geared::gear, [&] { h.changed(3); });
  h.body = &geared::changed_pair;
  reset_trace();
  h.set(h.speed, 8);
  CHECK(h.speed == 3);
  CHECK(trace == "l8 S8 G4 l3 S3 T6 T6 ");
}

TEST_CASE("a listener told by a write may change the property")
{
  geared g;
  observe(g);
  QObject::connect(&g, &geared::speed, [&](int value) { if(value == 2) { g.changed(5); } });
  reset_trace();
  g.set(g.speed, 2);
  CHECK(trace == "l2 S2 l5 S5 T10 T10 ");
}

TEST_CASE("a setter that throws leaves no mark")
{
  geared g;
  observe(g);
  g.body = [](geared&, int) { throw 1; };
  CHECK_THROWS_AS(g.set(g.speed, 2), int);
  g.body = &geared::changed;
  reset_trace();
  g.setSpeed(3);
  CHECK(trace == "l3 S3 T6 ");
}

TEST_CASE("a setter may delete the object, and one made at its address announces")
{
  alignas(geared) std::byte place[sizeof(geared)];
  auto* const               first  = new(place) geared;
  geared*                   second = nullptr;
  std::string               heard;
  first->body = [&](geared& self, int value)
  {
    auto* const at = &self;
    std::destroy_at(&self);
    second = new(at) geared;
    observe(*second);
    reset_trace();
    second->changed(value);
    heard = trace;
  };
  const auto body = first->body;
  first->body     = [&body](geared& self, int value) { auto const run = body; run(self, value); };
  first->set(first->speed, 6);
  CHECK(heard == "l6 S6 T12 ");
  CHECK(trace == heard);
  std::destroy_at(second);
}

TEST_CASE("a write in one thread leaves change alone in another")
{
  geared        g;
  geared        h;
  int           heard = 0;
  std::latch    inside{1};
  std::latch    done{1};
  QObject::connect(&h, &geared::load, [&] { ++heard; });
  g.body = [&](geared& self, int value)
  {
    inside.count_down();
    done.wait();
    self.changed(value);
  };
  std::jthread writer{[&] { g.set(g.speed, 4); }};
  inside.wait();
  h.set(h.speed, 5);
  h.set(h.load, 5);
  h.reset(h.load);
  done.count_down();
  writer.join();
  CHECK(g.speed == 4);
  CHECK(heard == 2);
}

TEST_CASE("the setters of two threads may return in any order")
{
  geared        g;
  geared        h;
  int           heard = 0;
  std::latch    inside{1};
  std::latch    done{1};
  QObject::connect(&h, &geared::speed, [&] { ++heard; });
  g.body = [&](geared& self, int value)
  {
    inside.count_down();
    done.wait();
    self.changed(value);
  };
  std::jthread writer{[&] { g.set(g.speed, 4); }};
  inside.wait();
  h.body = [&](geared& self, int value)
  {
    done.count_down();
    writer.join();
    self.changed(value);
  };
  h.set(h.speed, 5);
  CHECK(heard == 1);
}

TEST_CASE("a change of another object says nothing to the write of this one")
{
  geared g;
  geared other;
  observe(g);
  g.body = [&other](geared& self, int value)
  {
    self.plain(value);
    other.changed(value);
  };
  reset_trace();
  g.set(g.speed, 4);
  CHECK(trace == "l4 l4 S4 T8 ");
}

TEST_CASE("change does not run the setter, so a setter may use it")
{
  reset_trace();
  walker w;
  observe(w);
  w.set(w.speed, 20);
  CHECK(w.speed == 10);
  CHECK(w.setters == 1);
  CHECK(trace == "S10 ");
}

TEST_CASE("change reaches a base property, a template and move-only members")
{
  reset_trace();
  runner r;
  observe(r);
  int laps = 0;
  QObject::connect(&r, &runner::laps, [&](int value) { laps = value; });
  r.run();
  CHECK(laps == 1);
  CHECK(trace == "x9 X9 D9 Y8 D17 ");

  cell<int> c;
  int       values = 0;
  QObject::connect(&c, &cell<int>::value, [&] { ++values; });
  c.put(4);
  c.put(5);
  CHECK(c.value == 5);
  CHECK(c.last == 4);
  CHECK(values == 2);

  owner o;
  int   owned = 0;
  QObject::connect(&o, &owner::owned, [&] { ++owned; });
  o.take(std::make_unique<int>(3));
  o.takeBoth(std::make_unique<int>(4), 2);
  CHECK(*o.owned == 4);
  CHECK(o.count == 2);
  CHECK(owned == 2);
}

TEST_CASE("a function named change in a base is called with the class name")
{
  under_change u;
  u.raise();
  u.with_change::change();
  walker w;
  QObject::connect(&w, &walker::x, &u, &with_change::change);
  w.moveInLambda(2);
  CHECK(u.level == 1);
  CHECK(u.calls == 3);
}

TEST_CASE("change runs the listeners of a gadget and of a published struct")
{
  reset_trace();
  reading r;
  r.read(2);
  r.read(2);
  CHECK(r.silent == 3);
  CHECK(trace == "v2 ");
  trace.clear();

  extended e;
  e.dive(3);
  CHECK(trace == "d3 v3 ");
  trace.clear();

  over_virtual v;
  v.read(4);
  CHECK(trace == "v4 ");
}

TEST_CASE("the object may be deleted at any step of a change")
{
  for(char at : std::string_view{"xXYD"})
  {
    reset_trace();
    auto* const object  = new walker;
    bool        deleted = false;
    observe(*object);
    on_step = [&, at](char step)
    {
      if(step == at)
      {
        deleted = true;
        delete object;
      }
    };
    object->moveTo(1, 2);
    CAPTURE(at);
    CHECK(deleted);
    CHECK(trace.find(at) == trace.find_last_of("xXYD"));
  }
  reset_trace();
}

template <typename T>
concept changes_from_outside = requires(T& object) { object.change(object.x, 3); };
template <typename T>
concept changes_pairs_from_outside = requires(T& object) { object.change(object.x, 3, object.y, 4); };
template <typename T>
concept changes_by_name_from_outside = requires(T& object) { object.template change<"x">(3); };

static_assert(not changes_from_outside<walker>);
static_assert(not changes_pairs_from_outside<walker>);
static_assert(not changes_by_name_from_outside<walker>);

TEST_CASE("a change that cannot be honoured is rejected by name")
{
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH("the property distance is computed, so it has no member to change",
                                 qtd::required_assignable_named(^^walker, "distance"));
    REFLEX_CONSTEVAL_THROWS_WITH("the property serial is constant and cannot be changed",
                                 qtd::required_assignable_named(^^walker, "serial"));
    REFLEX_CONSTEVAL_THROWS_WITH("walker has no changeable property of type double for change()",
                                 qtd::check_changeable(^^walker, ^^double, qtd::change::assign));
    REFLEX_CONSTEVAL_THROWS_WITH("change() was called on a const walker",
                                 qtd::check_mutable(^^walker, true, qtd::change::assign));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "walker has no writable property of type QString for set(); one is declared .write = false, "
        "which the class writes with change(member, value)",
        qtd::check_changeable(^^walker, ^^QString, qtd::change::write));
  }
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH("change takes members, each followed by a value that converts to "
                                 "its type: change(x, to_x, y, to_y); pair 2 is int& and QString",
                                 qtd::check_changes({^^int&, ^^int, ^^int&, ^^QString}));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "change<\"x\">() takes a value that converts to int, and not QString",
        qtd::check_changeable_to(^^walker::x, ^^QString));
  }
  static_assert(qtd::are_changes({^^int&, ^^long, ^^QString&, ^^char const (&)[2]}));
  static_assert(not qtd::are_changes({^^int&}));
  static_assert(not qtd::are_changes({^^int&, ^^int, ^^int&}));
  static_assert(not qtd::are_changes({^^int&, ^^QString}));
  static_assert(not qtd::are_changes({^^int, ^^int}));
}
