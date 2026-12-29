#include <doctest/doctest.h>

#include <reflex/const_check.hpp>
#include <reflex/qt.hpp>

#include <QtCore/QString>

#include <vector>

namespace qt  = reflex::qt;
namespace qtd = reflex::qt::detail;

namespace announced
{
struct meter : qt::object<meter>
{
  [[= qt::prop{.write = false}]] int peak  = 1;
  [[= qt::prop{}]] int               level = 2;
  [[= qt::prop{.read = false}]] int  gain  = 3;
  [[= qt::prop{}]] int               zoom  = 4;
  [[= qt::notifier<^^zoom>]] signal<> zoomed{this};
  [[= qt::prop{.notify = false}]] int quiet = 5;
  [[= qt::prop{.notify = false}]] double mute = 6;
  [[= qt::prop{.constant = true}]] int serial = 7;

  [[= qt::listener<^^peak>]] void onPeak(int value)
  {
    heard.push_back(value);
  }
  [[= qt::listener<^^quiet>]] void onQuiet()
  {
    heard.push_back(-1);
  }

  [[= qt::prop{}]] int twice() const
  {
    return 2 * level;
  }
  [[= qt::notifier<^^twice>]] signal<int> twiceChanged{this};

  void sample(int value)
  {
    peak = value;
    announce(peak);
    announce<"peak">();
  }

  std::vector<int> heard;
};

struct station : qt::object<station, meter>
{
  [[= qt::prop{}]] int count = 8;
};

struct sealed final : qt::object<sealed>
{
  [[= qt::prop{.notify = false}]] double mute = 6;
};

/** @brief a base that assigns a property without a signal, and says so */
struct magazine : qt::object<magazine>
{
  [[= qt::prop{.notify = false}]] int              quiet = 0;
  [[= qt::prop{}]] int                             loud  = 0;
  [[= qt::prop{.notify = false}]] std::vector<int> rounds;

  void load(int round)
  {
    rounds.push_back(round);
    announce(rounds);
  }
};
struct rack : qt::object<rack, magazine>
{
  [[= qt::prop{}, = qt::depends<^^magazine::quiet, ^^magazine::rounds>]] int total() const
  {
    return quiet + int(rounds.size());
  }
};

struct loud_setter : qt::object<loud_setter>
{
  [[= qt::prop{}]] int level = 0;
  [[= qt::setter<^^level>]] void setLevel(int value)
  {
    level = value;
    announce(level);
  }
};

struct doomed : qt::object<doomed>
{
  [[= qt::prop{}]] int level = 0;

  [[= qt::listener<^^level>]] void onLevel()
  {
    ++deleted;
    delete this;
  }

  static inline int deleted = 0;
};

struct forwarding : qt::object<forwarding>
{
  [[= qt::prop{}]] int inner = 1;

  [[= qt::prop{}]] int outer = 1;
  [[= qt::setter<^^outer>]] void setOuter(int value)
  {
    outer = value;
    set(inner, value);
  }
  [[= qt::resetter<^^outer>]] void resetOuter()
  {
    outer = 0;
    set(inner, 0);
  }

  [[= qt::prop{}]] QStringView view;
  [[= qt::setter<^^view>]] void setView(QStringView value)
  {
    view = value;
    set(inner, int(value.size()));
  }
};

struct sensor : qt::gadget<sensor>
{
  [[= qt::prop{.write = false}]] int value = 1;
  [[= qt::prop{}]] int               silent = 2;

  [[= qt::listener<^^value>]] void onValue()
  {
    ++heard;
  }

  int heard = 0;
};
struct [[= qt::publish]] probe : sensor
{
  [[= qt::prop{}]] int depth = 3;

  [[= qt::listener<^^depth>]] void onDepth()
  {
    heard += 10;
  }
};
struct [[= qt::publish]] bare
{
  [[= qt::prop{.write = false}]] int value = 1;

  [[= qt::listener<^^value>]] void onValue()
  {
    ++heard;
  }

  int heard = 0;
};
struct over_bare : qt::gadget<over_bare, bare>
{};
struct virtual_sensor : qt::gadget<virtual_sensor>
{
  virtual ~virtual_sensor() = default;

  [[= qt::prop{}]] int value = 1;

  [[= qt::listener<^^value>]] void onValue()
  {
    ++heard;
  }

  int heard = 0;
};
struct over_virtual : qt::gadget<over_virtual, virtual_sensor>
{};

struct[[= qt::naming::qt_style]] styled : qt::object<styled>
{
  [[= qt::prop{.write = false}]] int peak = 0;

  void onPeakChanged(int value)
  {
    heard = value;
  }

  int heard = 0;
};
struct[[= qt::naming::qt_style]] styled_badly : qt::object<styled_badly>
{
  [[= qt::prop{.write = false}]] int peak = 0;

  void onPeakChanged(QString const&) {}
};
struct mute_gadget : qt::gadget<mute_gadget>
{
  [[= qt::prop{}]] int value = 1;
};
}

TEST_CASE("announce by member runs the listener and emits the signal")
{
  announced::meter m;
  std::vector<int> seen;
  REQUIRE(QObject::connect(&m, &announced::meter::peak, [&](int value) { seen.push_back(value); }));

  m.peak = 9;
  m.announce(m.peak);
  CHECK(seen == std::vector{9});
  CHECK(m.heard == std::vector{9});

  m.announce(m.peak);
  CHECK(seen == std::vector{9, 9});

  m.sample(10);
  CHECK(seen == std::vector{9, 9, 10, 10});

  int level = 0;
  REQUIRE(QObject::connect(&m, &announced::meter::level, [&](int value) { level = value; }));
  m.level = 11;
  m.announce(m.level);
  CHECK(level == 11);
}

TEST_CASE("announce reaches a declared, a silent and a write-only property")
{
  announced::meter m;
  int              zoomed = 0;
  int              gained = 0;
  int              twice  = 0;
  REQUIRE(QObject::connect(&m, &announced::meter::zoomed, [&] { ++zoomed; }));
  REQUIRE(QObject::connect(&m, &announced::meter::propertyChanged<"gain">, [&] { ++gained; }));
  REQUIRE(QObject::connect(&m, &announced::meter::twiceChanged, [&](int value) { twice = value; }));

  m.announce(m.zoom);
  m.announce<"zoom">();
  CHECK(zoomed == 2);
  m.announce(m.gain);
  CHECK(gained == 1);
  m.announce(m.quiet);
  CHECK(m.heard == std::vector{-1});
  m.announce<"twice">();
  CHECK(twice == 4);
}

TEST_CASE("announce reaches an inherited property")
{
  announced::station s;
  int                peak = 0;
  REQUIRE(QObject::connect(&s, &announced::station::peak, [&](int value) { peak = value; }));
  s.peak = 12;
  s.announce(s.peak);
  CHECK(peak == 12);
  s.peak = 13;
  s.announce<"peak">();
  CHECK(peak == 13);
  s.announce(s.count);
}

template <typename T>
concept announces_nothing = requires(T& object) { object.announce(); };

static_assert(not announces_nothing<announced::meter>);

TEST_CASE("announce takes several members of different types, silent ones included")
{
  announced::station s;
  int                peaks  = 0;
  int                counts = 0;
  QObject::connect(&s, &announced::meter::peak, [&](int) { ++peaks; });
  QObject::connect(&s, &announced::station::count, [&](int) { ++counts; });
  s.announce(s.quiet, s.peak, s.count);
  CHECK(s.heard == std::vector{-1, 1});
  s.announce<"count", "peak">();
  CHECK(s.heard == std::vector{-1, 1, 1});
  CHECK(peaks == 2);
  CHECK(counts == 2);
}

TEST_CASE("a listener deleting the object stops the notification")
{
  int  seen = 0;
  auto make = [&]
  {
    auto* const object = new announced::doomed;
    QObject::connect(object, &announced::doomed::level, [&](int) { ++seen; });
    return object;
  };

  auto* object = make();
  object->set(object->level, 3);
  object = make();
  object->announce(object->level);
  object = make();
  object->announce<"level">();
  object = make();
  object->QObject::setProperty("level", 4);
  CHECK(announced::doomed::deleted == 4);
  CHECK(seen == 0);
}

TEST_CASE("a slot deleting the object inside a setter or a resetter ends the write")
{
  int  inner = 0;
  int  outer = 0;
  auto make  = [&]
  {
    auto* const object = new announced::forwarding;
    QObject::connect(object,
                     &announced::forwarding::inner,
                     [&, object](int)
                     {
                       ++inner;
                       delete object;
                     });
    QObject::connect(object, &announced::forwarding::outer, [&](int) { ++outer; });
    QObject::connect(
        object, &announced::forwarding::propertyChanged<"view">, [&](QStringView) { ++outer; });
    return object;
  };

  auto* object = make();
  object->set(object->outer, 5);
  object = make();
  object->reset(object->outer);
  object = make();
  object->setProperty<"view">(QStringView{u"text"});
  object = make();
  object->QObject::setProperty("outer", 6);
  CHECK(inner == 4);
  CHECK(outer == 0);
}

TEST_CASE("a setter announcing its own property announces it once")
{
  announced::loud_setter s;
  int                    count = 0;
  REQUIRE(QObject::connect(&s, &announced::loud_setter::level, [&](int) { ++count; }));
  s.set(s.level, 3);
  CHECK(count == 1);
}

TEST_CASE("announce runs the listener of a gadget and of a published struct")
{
  using namespace announced;
  sensor s;
  s.announce(s.value);
  s.announce<"value">();
  CHECK(s.heard == 2);

  probe p;
  p.announce(p.value);
  p.announce(p.depth);
  p.announce<"depth">();
  CHECK(p.heard == 21);

  over_bare o;
  o.announce(o.value);
  o.announce<"value">();
  CHECK(o.heard == 2);

  over_virtual v;
  v.announce(v.value);
  v.announce<"value">();
  CHECK(v.heard == 2);

  p.heard = 0;
  p.announce(p.value, p.depth);
  CHECK(p.heard == 11);
  p.announce<"depth", "value", "depth">();
  CHECK(p.heard == 22);
  v.announce<"value", "value">();
  CHECK(v.heard == 3);
}

TEST_CASE("qt_style finds the listener of a read-only property")
{
  announced::styled s;
  s.peak = 4;
  s.announce(s.peak);
  CHECK(s.heard == 4);

  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH("has no usable listener",
                                 qtd::validate_properties(^^announced::styled_badly));
  }
}

TEST_CASE("a property without a signal is announced to what a derived class computes from it")
{
  using announced::rack;
  rack             r;
  std::vector<int> totals;
  REQUIRE(QObject::connect(
      &r, &rack::propertyChanged<"total">, [&totals](int value) { totals.push_back(value); }));

  r.quiet = 3;
  r.announce(r.quiet);
  CHECK(totals == std::vector{3});
  r.quiet = 4;
  r.announce<"quiet">();
  CHECK(totals == std::vector{3, 4});
  r.quiet = 5;
  r.loud  = 1;
  r.announce(r.loud, r.quiet);
  CHECK(totals == std::vector{3, 4, 5});
  r.announce<"quiet", "loud">();
  CHECK(totals == std::vector{3, 4, 5, 5});
  r.load(7);
  CHECK(totals == std::vector{3, 4, 5, 5, 6});

  announced::magazine alone;
  alone.quiet = 3;
  alone.announce(alone.quiet);
  alone.announce(alone.loud, alone.quiet);
}

TEST_CASE("an announcement nobody would hear is rejected by name")
{
  using namespace announced;
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH("the property serial is constant, so it has no change to announce",
                                 qtd::check_announceable(^^meter, ^^meter::serial));
    REFLEX_CONSTEVAL_NOTHROW(qtd::check_announceable(^^meter, ^^meter::mute));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the property mute has neither a listener nor a notify signal to announce it with; give it "
        "a qt::listener<^^mute>, or drop its .notify = false",
        qtd::check_announceable(^^sealed, ^^sealed::mute));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the property silent has neither a listener nor a notify signal to announce it with; give "
        "it a qt::listener<^^silent>, since a gadget has no signals",
        qtd::check_announceable(^^sensor, ^^sensor::silent));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "mute_gadget has no announceable property of type int for announce(); the property needs a "
        "qt::listener or a notify signal, and cannot be constant",
        qtd::check_changeable(^^mute_gadget, ^^int, qtd::change::announce));
    REFLEX_CONSTEVAL_THROWS_WITH("meter has no announceable property of type QString for announce(); "
                                 "annotate the member with prop{}, and not as .constant",
                                 qtd::check_changeable(^^meter, ^^QString, qtd::change::announce));
    REFLEX_CONSTEVAL_THROWS_WITH("announce() was called on a const meter",
                                 qtd::check_mutable(^^meter, true, qtd::change::announce));
    REFLEX_CONSTEVAL_NOTHROW(qtd::check_changeable(^^meter, ^^int, qtd::change::announce));
    REFLEX_CONSTEVAL_THROWS_WITH("the property serial is constant, so it has no change to announce",
                                 qtd::required_announceable_named(^^station, "serial"));
    REFLEX_CONSTEVAL_THROWS_WITH("station and its public bases declare no member named nothing",
                                 qtd::required_announceable_named(^^station, "nothing"));
  }
}
