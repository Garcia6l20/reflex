#include <doctest/doctest.h>

#include <reflex/qt.hpp>
#include <reflex/qt/debug.hpp>
#include <reflex/qt/moc/export.hpp>
#include <reflex/qt/serde.hpp>
#include <reflex/serde/json.hpp>

#include <QtCore/QAbstractListModel>
#include <QtCore/QCoreApplication>
#include <QtCore/QDeadlineTimer>
#include <QtCore/QFlags>
#include <QtCore/QMetaObject>
#include <QtCore/QMetaProperty>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QVariant>

#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <source_location>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace qt = reflex::qt;

using namespace std::chrono_literals;

struct counter : qt::object<counter>
{
  [[= qt::prop{}]] int value = 0;

  [[= qt::slot]] void bump()
  {
    set(value, value + 1);
  }
};

struct canvas : qt::object<canvas>
{
  friend qt::access<canvas>;

  [[= qt::prop{}]] int width  = 0;
  [[= qt::prop{}]] int height = 0;

  [[= qt::notifier<^^width>, = qt::notifier<^^height>]] signal<> resized{this};

private:
  [[= qt::prop{}]] int zoom = 1;

public:
  [[= qt::notifier<^^zoom>]] signal<int> zoomed{this};
};

struct dial : qt::object<dial>
{
  [[= qt::prop{}]] int angle = 0;

  [[= qt::setter<^^angle>]] void setAngle(int value)
  {
    angle = value % 360;
  }
};

struct motor : qt::object<motor>
{
  [[= qt::prop{}]] int speed = 0;

  [[= qt::setter<^^speed>]] void setSpeed(int value)
  {
    requested = value;
  }

  void applied()
  {
    change(speed, requested);
  }

  int requested = 0;
};

struct heater : qt::object<heater>
{
  [[= qt::prop{}]] int target = 20;

  [[= qt::resetter<^^target>]] void resetTarget()
  {
    change(target, 20);
  }
};

struct own_set : qt::object<own_set>
{
  [[= qt::prop{}]] int value = 0;

  void set(int next)
  {
    this->object::set(value, next);
  }
};

template <typename T> struct stack : qt::object<stack<T>>
{
  using base                               = qt::object<stack<T>>;
  template <typename... Args> using signal = typename base::template signal<Args...>;

  signal<T> pushed{this};

  [[= qt::slot]] void push(T v)
  {
    items.push_back(v);
    this->set(depth, int(items.size()));
    pushed(v);
  }

  [[= qt::prop{}]] int depth = 0;

  std::vector<T> items;
};

template <typename T> struct tank : qt::object<tank<T>>
{
  using number = std::conditional_t<true, int, T>;

  [[= qt::prop{}]] number level = 0;

  [[= qt::setter<^^level>]] void setLevel(int to)
  {
    level = std::min(to, 10);
  }

  [[= qt::prop{}, = qt::depends<^^level>]] int percent() const
  {
    return 10 * level;
  }

  std::vector<T> drops;
};

struct [[= qt::publish]] vec2
{
  [[= qt::prop{}]] int x = 0;
  [[= qt::prop{}]] int y = 0;

  [[= qt::invocable]] int norm2() const
  {
    return x * x + y * y;
  }
};

struct generated
{
  int id = 0;
};

consteval
{
  reflex::qt::make_gadget(^^generated);
}
static_assert(qt::adopted<generated>);

struct ported : qt::object<ported>
{
  friend qt::access<ported>;

  [[= qt::prop{.notify = false}]] int                 quiet = 0;
  [[= qt::prop{.constant = true, .final = true}]] int fixed = 1;

  signal<int> moved{this};

  [[= qt::slot]] void go()
  {
    moved(3);
  }

  [[= qt::slot]] void hear(int value)
  {
    heard = value;
  }

  int heard = 0;

private:
  enum class [[= qt::publish]] state
  {
    idle,
    busy
  };

  [[= qt::prop{}]] int x = 0;
};

namespace app
{
struct [[= qt::qml{}]] controller : qt::object<controller>
{
  [[= qt::prop{}]] int count = 0;
};

struct settings : qt::object<settings>
{
  [[= qt::prop{}]] int level = 0;
};
} // namespace app

REFLEX_QT_MODULE(app_types, m)
{
  m.expose<^^app>();
}

struct base_widget : qt::object<base_widget>
{
  [[= qt::prop{}]] int level = 0;
};

struct derived_widget : qt::object<derived_widget, base_widget>
{
  [[= qt::prop{}]] int depth = 0;
};

struct child : qt::object<child>
{
  using object::object;

  [[= qt::prop{}]] int value = 0;
};

struct own_constructor : qt::object<own_constructor>
{
  explicit own_constructor(QObject* parent) : object(parent) {}
};

struct meter : qt::object<meter>
{
  [[= qt::prop{}]] int               volume = 0;
  [[= qt::prop{.write = false}]] int peak   = 0;

  void measure(int level)
  {
    peak = level;
    announce(peak);
  }
};

struct [[= qt::publish]] thermostat
{
  [[= qt::prop{}]] int target = 0;

  [[= qt::listener<^^target>]] void onTarget()
  {
    ++changes;
  }

  int changes = 0;
};

struct emitter : qt::object<emitter>
{
  signal<>                        ping{this};
  signal<int, qt::defaulted<int>> pair{this, 42};

  [[= qt::slot]] void onPair(int a, int b)
  {
    sum = a + b;
  }

  int sum = 0;
};

struct service : qt::object<service>
{
  [[= qt::slot]] void reset()
  {
    calls = 0;
  }

  [[= qt::invocable]] int twice(int n) const
  {
    return 2 * n;
  }

  int calls = 0;
};

struct settings : qt::object<settings>
{
  [[= qt::prop{}]] int                                volume = 0;
  [[= qt::prop{.write = false}]] int                  peak   = 0;
  [[= qt::prop{.notify = false}]] int                 cursor = 0;
  [[= qt::prop{.constant = true}]] int                limit  = 100;
  [[= qt::prop{.final = true, .required = true}]] int rate   = 44100;
  [[= qt::prop{}]] const int                          floor  = 1;
};

struct scaled : qt::object<scaled>
{
  [[= qt::prop{}]] int raw = 0;

  [[= qt::getter<^^raw>]] int getRaw() const
  {
    return raw * 2;
  }

  [[= qt::setter<^^raw>]] void setRaw(int value)
  {
    change(raw, value / 2);
  }

  [[= qt::listener<^^raw>]] void onRawChanged()
  {
    ++changes;
  }

  int changes = 0;
};

struct[[= qt::naming::qt_style]] conventional : qt::object<conventional>
{
  [[= qt::prop{}]] int p1 = 0;

  int getP1() const
  {
    return p1 * 3;
  }

  void setP1(int value)
  {
    p1 = value / 3;
  }

  void onP1Changed()
  {
    ++changes;
  }

  int changes = 0;
};

struct poller : qt::object<poller>
{
  void tick()
  {
    ++ticks;
  }

  qt::timer<^^tick> poll{this};

  int ticks = 0;
};

struct point : qt::gadget<point>
{
  [[= qt::prop{}]] int x = 0;
  [[= qt::prop{}]] int y = 0;

  [[= qt::invocable]] int manhattan() const
  {
    return x + y;
  }
};

struct styled : qt::object<styled>
{
  enum Color
  {
    Red,
    Green = 5,
    Blue
  };

  enum class Mode
  {
    Fast,
    Slow = 9
  };

  enum Option
  {
    NoOption = 0x0,
    First    = 0x1,
    Second   = 0x2
  };

  using Options = QFlags<Option>;

  [[= qt::prop{}]] Color   color = Red;
  [[= qt::prop{}]] Mode    mode  = Mode::Fast;
  [[= qt::prop{}]] Options options;
};

struct cache : qt::object<cache>
{
  friend qt::access<cache>;

  enum class [[= qt::skip]] tier
  {
    cold,
    warm
  };

private:
  enum class state
  {
    idle,
    busy
  };

  enum class [[= qt::publish]] mode
  {
    fast,
    slow
  };

  enum bit
  {
    none = 0,
    one  = 1
  };

  using bits [[= qt::publish]] = QFlags<bit>;

  [[= qt::prop{}]] state current = state::idle;
  [[= qt::prop{}]] mode  speed   = mode::fast;
};

struct controller : qt::object<controller>
{
  friend qt::access<controller>;

  int seen = 0;

private:
  [[= qt::slot]] void onThing(int n)
  {
    seen += n;
  }

  [[= qt::prop{}]] int count = 0;
};

struct [[= qt::classinfo{"author", "reflex"}]] described : qt::object<described>
{
  [[= qt::prop{}]] int value = 0;
};

namespace
{
QCoreApplication& application()
{
  static int              argc   = 1;
  static char             arg0[] = "reflex-test-qt-readme";
  static char*            argv[] = {arg0, nullptr};
  static QCoreApplication instance(argc, argv);
  return instance;
}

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

TEST_CASE("README: quick start")
{
  counter c;
  int     seen = 0;

  QObject::connect(&c, &counter::value, [&seen](int value) { seen = value; });
  QMetaObject::invokeMethod(&c, "bump");

  CHECK(c.value == 1);
  CHECK(seen == 1);

  c.value = 3;
  CHECK(seen == 1);
}

TEST_CASE("README: coming from moc")
{
  const QMetaObject& mo = ported::staticMetaObject;
  CHECK(not mo.property(mo.indexOfProperty("quiet")).hasNotifySignal());
  CHECK(mo.property(mo.indexOfProperty("fixed")).isConstant());
  CHECK(mo.property(mo.indexOfProperty("fixed")).isFinal());
  CHECK(mo.indexOfEnumerator("state") >= 0);

  ported p;
  REQUIRE(QObject::connect(&p, SIGNAL(xChanged(int)), &p, SLOT(hear(int))));
  CHECK(p.setProperty("x", 4));
  CHECK(p.heard == 4);

  REQUIRE(QObject::connect(&p, &ported::moved, &p, &ported::hear));
  CHECK(QMetaObject::invokeMethod(&p, "go"));
  CHECK(p.heard == 3);
}

TEST_CASE("README: a reflex class derives from another reflex class")
{
  const QMetaObject& child = derived_widget::staticMetaObject;

  CHECK(child.superClass() == &base_widget::staticMetaObject);
  CHECK(base_widget::staticMetaObject.superClass() == &QObject::staticMetaObject);

  derived_widget w;
  int            level = 0;
  REQUIRE(QObject::connect(
      &w, &derived_widget::propertyChanged<"level">, [&level](int value) { level = value; }));
  CHECK(w.setProperty("level", 3));
  CHECK(w.level == 3);
  CHECK(level == 3);
  CHECK(w.depth == 0);
}

TEST_CASE("README: an object takes a parent")
{
  QObject               parent;
  const child           c{&parent};
  const own_constructor o{&parent};
  CHECK(c.parent() == &parent);
  CHECK(o.parent() == &parent);
}

TEST_CASE("README: the class changes a read-only property and notifies")
{
  meter m;
  int   peak = 0;
  QObject::connect(&m, &meter::peak, [&peak](int value) { peak = value; });
  m.measure(7);
  CHECK(peak == 7);
  CHECK_FALSE(m.setProperty("peak", 8));
}

TEST_CASE("README: a write through Qt runs the listener of a published struct")
{
  thermostat         t;
  const QMetaObject& mo = qt::meta_object_of<thermostat>();
  t.target              = 1;
  CHECK(t.changes == 0);
  CHECK(mo.property(mo.indexOfProperty("target")).writeOnGadget(&t, 2));
  CHECK(t.changes == 1);
}

TEST_CASE("README: signals")
{
  emitter e;
  QObject::connect(&e, &emitter::pair, &e, &emitter::onPair);

  e.pair(1, 2);
  CHECK(e.sum == 3);

  e.pair(1);
  CHECK(e.sum == 43);

  CHECK(emitter::staticMetaObject.indexOfSignal("pair(int,int)") >= 0);
  CHECK(emitter::staticMetaObject.indexOfSignal("pair(int)") >= 0);
}

TEST_CASE("README: slots and invocables")
{
  service s;
  int     doubled = 0;

  QMetaObject::invokeMethod(&s, "twice", Q_RETURN_ARG(int, doubled), Q_ARG(int, 21));
  CHECK(doubled == 42);

  CHECK(QMetaObject::invokeMethod(&s, "reset"));
  CHECK(s.calls == 0);
}

TEST_CASE("README: properties")
{
  settings s;

  s.set(s.volume, 5);
  CHECK(s.volume == 5);

  s.setProperty<"volume">(7);
  const int typed = s.property<"volume">();

  s.setProperty("volume", 9);
  const QVariant boxed = s.property("volume");

  CHECK(typed == 7);
  CHECK(boxed.toInt() == 9);
}

TEST_CASE("README: the property flag table says what it does")
{
  const QMetaObject& mo     = settings::staticMetaObject;
  const int          offset = mo.propertyOffset();

  const QMetaProperty volume = mo.property(offset + 0);
  CHECK(volume.isReadable());
  CHECK(volume.isWritable());
  CHECK(volume.hasNotifySignal());

  CHECK(not mo.property(offset + 1).isWritable());
  CHECK(not mo.property(offset + 2).hasNotifySignal());

  const QMetaProperty limit = mo.property(offset + 3);
  CHECK(limit.isConstant());
  CHECK(not limit.isWritable());
  CHECK(not limit.hasNotifySignal());

  const QMetaProperty rate = mo.property(offset + 4);
  CHECK(rate.isFinal());
  CHECK(rate.isRequired());

  const QMetaProperty floor = mo.property(offset + 5);
  CHECK(floor.isConstant());
  CHECK(not floor.isWritable());
}

TEST_CASE("README: accessors")
{
  scaled s;

  s.setProperty<"raw">(10);
  CHECK(s.raw == 5);
  CHECK(s.property<"raw">() == 10);
  CHECK(s.changes == 1);
  s.setRaw(20);
  CHECK(s.changes == 2);
}

TEST_CASE("README: naming conventions")
{
  conventional c;

  c.setProperty<"p1">(9);
  CHECK(c.p1 == 3);
  CHECK(c.property<"p1">() == 9);
  CHECK(c.changes == 1);
}

TEST_CASE("README: notify signals")
{
  counter c;
  int     seen          = 0;
  int     notifications = 0;

  QObject::connect(&c, &counter::value, [&seen](int value) { seen = value; });
  QObject::connect(&c, &counter::value, [&notifications] { ++notifications; });
  c.set(c.value, 3);

  CHECK(seen == 3);
  CHECK(notifications == 1);

  int named = 0;
  QObject::connect(&c, &counter::propertyChanged<"value">, [&named](int value) { named = value; });
  c.set(c.value, 4);
  CHECK(named == 4);
}

TEST_CASE("README: a declared signal is a property's notifier")
{
  canvas c;
  int    resized = 0;
  int    zoom    = 0;
  QObject::connect(&c, &canvas::resized, [&resized] { ++resized; });
  QObject::connect(&c, &canvas::zoomed, [&zoom](int value) { zoom = value; });

  c.set(c.width, 10);
  c.set(c.height, 20);
  CHECK(resized == 2);

  CHECK(c.setProperty("zoom", 3));
  CHECK(zoom == 3);
}

TEST_CASE("README: a property stands as the slot")
{
  counter a;
  counter b;
  QObject::connect(&a, &counter::value, &b, &counter::value);
  a.set(a.value, 3);
  CHECK(b.value == 3);
}

TEST_CASE("README: two properties with setters are bound both ways")
{
  dial a;
  dial b;
  QObject::connect(&a, &dial::angle, &b, &dial::angle);
  QObject::connect(&b, &dial::angle, &a, &dial::angle);

  a.set(a.angle, 370);
  CHECK(b.angle == 10);
  b.set(b.angle, 20);
  CHECK(a.angle == 20);
}

TEST_CASE("README: a setter that applies later notifies by itself")
{
  motor m;
  int   speed = 0;
  QObject::connect(&m, &motor::speed, [&speed](int value) { speed = value; });

  m.set(m.speed, 5);
  CHECK(speed == 0);
  m.applied();
  CHECK(speed == 5);
}

TEST_CASE("README: a property resets")
{
  heater h;
  int    seen = 0;
  QObject::connect(&h, &heater::target, [&seen](int value) { seen = value; });

  h.set(h.target, 25);
  h.reset(h.target);
  CHECK(h.target == 20);
  CHECK(seen == 20);

  h.set(h.target, 25);
  h.resetProperty<"target">();
  CHECK(seen == 20);

  h.set(h.target, 25);
  h.resetTarget();
  CHECK(seen == 20);

  const QMetaObject& mo = heater::staticMetaObject;
  CHECK(mo.property(mo.indexOfProperty("target")).isResettable());
}

TEST_CASE("README: a class with its own set reaches the one of the base")
{
  own_set o;
  int     seen = 0;
  QObject::connect(&o, &own_set::value, [&seen](int value) { seen = value; });

  o.set(6);
  CHECK(seen == 6);
}

TEST_CASE("README: class templates")
{
  stack<int> s;
  int        pushed = 0;
  int        depth  = 0;
  QObject::connect(&s, &stack<int>::pushed, [&pushed](int v) { pushed = v; });
  QObject::connect(&s, &stack<int>::depth, [&depth](int v) { depth = v; });

  CHECK(QMetaObject::invokeMethod(&s, "push", Q_ARG(int, 7)));
  CHECK(pushed == 7);
  CHECK(depth == 1);
  CHECK(std::string_view{s.metaObject()->className()} == "stack<int>");

  tank<double> t;
  int          percent = 0;
  QObject::connect(
      &t, &tank<double>::propertyChanged<"percent">, [&percent](int v) { percent = v; });
  t.set(t.level, 50);
  CHECK(t.level == 10);
  CHECK(percent == 100);
}

TEST_CASE("README: timers")
{
  application();

  poller p;
  CHECK(p.poll.start(1s));
  CHECK(p.poll.start(1ms));
  CHECK(p.poll.isActive());

  REQUIRE(spin_until([&p] { return p.ticks > 0; }, 2s));

  CHECK(p.poll.stop());
  CHECK_FALSE(p.poll.stop());
}

TEST_CASE("README: gadgets")
{
  point p;
  CHECK(point::staticMetaObject.property(0).writeOnGadget(&p, 3));
  CHECK(p.x == 3);

  const QVariant boxed = QVariant::fromValue(p);
  CHECK(boxed.metaType().flags().testFlag(QMetaType::IsGadget));

  CHECK(std::string_view{QMetaType::fromType<point>().name()} == "point");
  CHECK(QMetaType::fromType<point*>().flags().testFlag(QMetaType::PointerToGadget));
}

struct point3 : qt::gadget<point3, point>
{
  [[= qt::prop{}]] int z = 0;
};

struct size : qt::gadget<size>
{
  explicit size(int v) : value(v)
  {}

  [[= qt::prop{}]] int value;
};

struct large : qt::gadget<large, size>
{
  large() : gadget{size(7)}
  {}
};

template <typename T> struct large_of : qt::gadget<large_of<T>, size>
{
  large_of() : large_of::gadget{size(8)}
  {}
};

struct abstract_size : qt::gadget<abstract_size>
{
  explicit abstract_size(int v) : value(v)
  {}
  abstract_size(abstract_size const&) = delete;
  virtual ~abstract_size()            = default;

  virtual int area() const = 0;

  [[= qt::prop{}]] int value;
};

struct square : qt::gadget<square, abstract_size>
{
  square() : gadget{9}
  {}

  int area() const override
  {
    return value * value;
  }
};

TEST_CASE("README: building the base of a gadget")
{
  CHECK(large_of<int>().value == 8);
  CHECK(square().area() == 81);
  CHECK(square::staticMetaObject.superClass() == &abstract_size::staticMetaObject);
}

struct car : qt::object<car>
{
  [[= qt::prop{.name = "speed"}]] int m_speed = 0;
};

struct sheet : qt::object<sheet>
{
  [[= qt::prop{}]] int width  = 2;
  [[= qt::prop{}]] int height = 3;

  [[= qt::prop{}]] int area() const
  {
    return width * height;
  }

  [[= qt::setter<^^area>]] void setArea(int value)
  {
    set(width, value);
    set(height, 1);
  }

  [[= qt::prop{.name = "ratio"}]] double getRatio() const
  {
    return double(width) / height;
  }

  [[= qt::notifier<^^getRatio>]] signal<double> ratioChanged{this};
};

TEST_CASE("README: computed properties")
{
  sheet s;
  int   area  = 0;
  int   count = 0;
  REQUIRE(QObject::connect(&s, &sheet::propertyChanged<"area">, [&](int value) {
    area = value;
    ++count;
  }));
  CHECK(s.property<"area">() == 6);
  s.setProperty<"area">(12);
  CHECK(area == 12);
  s.set(s.width, 5);
  CHECK(count == 1);

  double ratio = 0;
  REQUIRE(QObject::connect(&s, &sheet::ratioChanged, [&](double value) { ratio = value; }));
  s.ratioChanged(s.property<"ratio">());
  CHECK(ratio == 5);
}

struct engine : qt::object<engine>
{
  using object::object;

  [[= qt::prop{}]] int power = 90;
};

struct truck : qt::object<truck>
{
  [[= qt::prop{.constant = true}]] engine* motor()
  {
    return &motor_;
  }
  engine const* motor() const
  {
    return &motor_;
  }

private:
  engine motor_{this};
};

TEST_CASE("README: a computed property hands out a member")
{
  truck t;
  CHECK(t.property<"motor">()->power == 90);
  CHECK(t.QObject::property("motor").value<engine*>() == t.property<"motor">());
  CHECK(std::as_const(t).motor()->power == 90);
}

struct recorder : qt::object<recorder>
{
  [[= qt::prop{.write = false}]] int peak = 0;

  [[= qt::prop{}]] int margin() const
  {
    return 100 - peak;
  }
  [[= qt::notifier<^^margin>]] signal<int> marginChanged{this};

  void sample(int value)
  {
    if(value > peak)
    {
      peak = value;
      announce(peak);
      announce<"margin">();
    }
  }
};

struct marker : qt::object<marker>
{
  [[= qt::prop{.write = false}]] int x = 0;
  [[= qt::prop{.write = false}]] int y = 0;

  [[= qt::prop{}, = qt::depends<^^x, ^^y>]] int distance() const
  {
    return x + y;
  }

  void moveTo(int to_x, int to_y)
  {
    x = to_x;
    y = to_y;
    announce(x, y);
  }
};

struct cursor : qt::object<cursor>
{
  [[= qt::prop{.write = false}]] int x = 0;
  [[= qt::prop{.write = false}]] int y = 0;

  [[= qt::prop{}, = qt::depends<^^x, ^^y>]] int distance() const
  {
    return x + y;
  }

  void moveTo(int to_x, int to_y)
  {
    change(x, to_x, y, to_y);
  }

  void home()
  {
    change(x, 0);
    change<"y">(0);
  }
};

TEST_CASE("README: changing a read-only property")
{
  cursor           c;
  std::vector<int> heard;
  const auto       hear = [&](int value) { heard.push_back(value); };
  QObject::connect(&c, &cursor::x, hear);
  QObject::connect(&c, &cursor::y, hear);
  QObject::connect(&c, &cursor::propertyChanged<"distance">, hear);
  c.moveTo(3, 4);
  CHECK(heard == std::vector{3, 4, 7});
  c.moveTo(3, 4);
  CHECK(heard.size() == 3);
  c.home();
  CHECK(heard == std::vector{3, 4, 7, 0, 4, 0, 0});
}

struct board : qt::object<board>
{
  [[= qt::prop{}]] int                 map   = 1;
  [[= qt::prop{.write = false}]] int   phase = 3;
  [[= qt::prop{}, = qt::depends<^^map>]] int roads() const
  {
    return map * 100;
  }

  [[= qt::setter<^^map>]] void setMap(int to)
  {
    change(map, to, phase, 0);
  }
};

struct battery : qt::object<battery>
{
  [[= qt::prop{}]] int charge = 100;

  [[= qt::prop{.compare = true}, = qt::depends<^^charge>]] bool low() const
  {
    return charge < 20;
  }

  [[= qt::prop{}, = qt::depends<^^low>]] QString icon() const
  {
    return low() ? "red" : "green";
  }
};

TEST_CASE("README: telling only a difference")
{
  battery     b;
  QStringList told;
  QObject::connect(&b, &battery::charge, [&](int value) { told << QString::number(value); });
  QObject::connect(&b,
                   &battery::propertyChanged<"low">,
                   [&](bool value) { told << (value ? "low" : "high"); });
  QObject::connect(
      &b, &battery::propertyChanged<"icon">, [&](QString const& value) { told << value; });
  b.set(b.charge, 60);
  CHECK(told == QStringList{"60"});
  b.set(b.charge, 10);
  CHECK(told == QStringList{"60", "10", "low", "red"});
  b.announce(b.charge);
  CHECK(told == QStringList{"60", "10", "low", "red", "10", "low", "red"});
}

TEST_CASE("README: change in a setter")
{
  const auto heard = [](auto&& write)
  {
    board            b;
    std::vector<int> told;
    const auto       hear = [&](int value) { told.push_back(value); };
    QObject::connect(&b, &board::propertyChanged<"roads">, hear);
    QObject::connect(&b, &board::phase, hear);
    QObject::connect(&b, &board::map, hear);
    write(b);
    return told;
  };
  const std::vector expected{2, 0, 200};
  CHECK(heard([](board& b) { b.setMap(2); }) == expected);
  CHECK(heard([](board& b) { b.set(b.map, 2); }) == expected);
  CHECK(heard([](board& b) { b.QObject::setProperty("map", 2); }) == expected);
}

TEST_CASE("README: dependents come after every member")
{
  board b;
  int   bound = b.roads();
  int   read  = 0;
  int   shown = 0;
  QObject::connect(&b, &board::propertyChanged<"roads">, [&](int value) { bound = value; });
  QObject::connect(&b,
                   &board::phase,
                   [&]
                   {
                     read  = b.roads();
                     shown = bound;
                   });
  b.set(b.map, 2);
  CHECK(read == 200);
  CHECK(shown == 100);
  CHECK(bound == 200);
}

struct announcing_parent : QObject
{
  void announce()
  {
    ++calls;
  }

  int calls = 0;
};
struct under_announcing : qt::object<under_announcing, announcing_parent>
{
  void both()
  {
    this->announcing_parent::announce();
    announce(value);
  }

  [[= qt::prop{}]] int value = 0;
};

class ported_class : public qt::object<ported_class>
{
  friend qt::access<ported_class>;

public:
  [[= qt::prop{}]] int x() const
  {
    return m_x;
  }
  [[= qt::setter<^^x>]] void setX(int value)
  {
    m_x = value;
  }

private:
  int m_x = 0;
};

TEST_CASE("README: a slot over a computed property, a parent's own announce, a ported class")
{
  sheet a;
  sheet b;
  QObject::connect(&a, &sheet::width, &b, [&b](int v) { b.setProperty<"area">(v); });
  a.set(a.width, 7);
  CHECK(b.property<"area">() == 7);

  under_announcing u;
  u.both();
  CHECK(u.calls == 1);

  ported_class p;
  int    seen  = 0;
  int    count = 0;
  REQUIRE(QObject::connect(&p, &ported_class::x, [&] { ++count; }));
  REQUIRE(QObject::connect(&p, &ported_class::propertyChanged<"x">, [&](int value) { seen = value; }));
  p.setProperty<"x">(4);
  CHECK(seen == 4);
  CHECK(count == 1);
}

TEST_CASE("README: announcing a change")
{
  recorder m;
  int   peak   = 0;
  int   margin = 0;
  REQUIRE(QObject::connect(&m, &recorder::peak, [&](int value) { peak = value; }));
  REQUIRE(QObject::connect(&m, &recorder::marginChanged, [&](int value) { margin = value; }));
  m.sample(30);
  m.sample(20);
  CHECK(peak == 30);
  CHECK(margin == 70);
  m.qt::gadget<recorder>::announce(m.peak);

  marker           k;
  std::vector<int> heard;
  const auto       hear = [&](int value) { heard.push_back(value); };
  QObject::connect(&k, &marker::x, hear);
  QObject::connect(&k, &marker::y, hear);
  QObject::connect(&k, &marker::propertyChanged<"distance">, hear);
  k.moveTo(3, 4);
  CHECK(heard == std::vector{3, 4, 7});
  k.announce<"x", "y">();
  CHECK(heard == std::vector{3, 4, 7, 3, 4, 7});
}

struct panel : qt::object<panel>
{
  [[= qt::prop{}]] int width  = 2;
  [[= qt::prop{}]] int height = 3;

  [[= qt::prop{}, = qt::depends<^^width, ^^height>]] int area() const
  {
    return width * height;
  }

  [[= qt::prop{}, = qt::depends<^^area>]] int cost() const
  {
    return 10 * area();
  }
};
class market;

struct shopper : qt::object<shopper>
{
  [[= qt::prop{}]] market* at = nullptr;
  qt::follow<^^at>         at_link{this};
  [[= qt::prop{}]] int     money = 10;

  [[= qt::prop{}, = qt::depends<^^money, qt::through<^^at, "price">>]] bool canBuy() const;
};

class market : public qt::object<market>
{
public:
  [[= qt::prop{}]] int price = 12;
};

inline bool shopper::canBuy() const
{
  return at != nullptr and money >= at->price;
}

class stall : public qt::object<stall>
{
  friend qt::access<stall>;

  QPointer<market>  at_;
  qt::follow<^^at_> at_link_{this};

public:
  [[= qt::prop{}]] market* at() const
  {
    return at_;
  }

  [[= qt::prop{}, = qt::depends<^^at, qt::through<^^at_, "price">>]] int price() const
  {
    return at_ ? at_->price : 0;
  }

private:
  [[= qt::setter<^^at>]] void setAt(market* next)
  {
    at_ = next;
  }
};

struct deep_panel : qt::object<deep_panel, panel>
{
  [[= qt::prop{}]] int depth = 4;

  [[= qt::prop{}, = qt::depends<^^depth, ^^panel::area>]] int volume() const
  {
    return depth * area();
  }

  void resize(int to_depth, int to_width)
  {
    change(depth, to_depth, width, to_width);
  }
};

TEST_CASE("README: following the inputs")
{
  panel p;
  int   area = 0;
  int   cost = 0;
  REQUIRE(QObject::connect(&p, &panel::propertyChanged<"area">, [&](int value) { area = value; }));
  REQUIRE(QObject::connect(&p, &panel::propertyChanged<"cost">, [&](int value) { cost = value; }));
  p.set(p.width, 5);
  CHECK(area == 15);
  CHECK(cost == 150);

  deep_panel       d;
  std::vector<int> heard;
  const auto       hear = [&](int value) { heard.push_back(value); };
  QObject::connect(&d, &deep_panel::depth, hear);
  QObject::connect(&d, &panel::width, hear);
  QObject::connect(&d, &panel::propertyChanged<"area">, hear);
  QObject::connect(&d, &panel::propertyChanged<"cost">, hear);
  QObject::connect(&d, &deep_panel::propertyChanged<"volume">, hear);
  d.set(d.width, 5);
  CHECK(heard == std::vector{5, 15, 150, 60});
  heard.clear();
  d.resize(2, 6);
  CHECK(heard == std::vector{2, 6, 18, 180, 36});
}

TEST_CASE("README: following an input of another object")
{
  market      near;
  market      far;
  shopper     s;
  std::string heard;
  QObject::connect(&s, &shopper::at, [&] { heard += "at "; });
  QObject::connect(
      &s, &shopper::propertyChanged<"canBuy">, [&](bool can) { heard += can ? "yes " : "no "; });
  s.set(s.at, &near);
  CHECK(heard == "at no ");
  near.set(near.price, 8);
  CHECK(heard == "at no yes ");
  far.set(far.price, 20);
  CHECK(heard == "at no yes ");
  s.set(s.at, &far);
  CHECK(heard == "at no yes at no ");
  near.set(near.price, 5);
  CHECK(heard == "at no yes at no ");
}

TEST_CASE("README: a holder that QML can assign and that dies first")
{
  stall       s;
  std::string heard;
  QObject::connect(&s, &stall::propertyChanged<"at">, [&] { heard += "at "; });
  QObject::connect(&s, &stall::propertyChanged<"price">,
                   [&](int price) { heard += std::to_string(price) + ' '; });
  auto* m = new market;
  s.setProperty<"at">(m);
  CHECK(heard == "at 12 ");
  m->set(m->price, 8);
  CHECK(heard == "at 12 8 ");
  delete m;
  CHECK(heard == "at 12 8 0 ");
  CHECK(s.at() == nullptr);
  market other;
  CHECK(s.QObject::setProperty("at", QVariant::fromValue(&other)));
  CHECK(heard == "at 12 8 0 at 12 ");
}

struct chained_recorder : qt::object<chained_recorder>
{
  [[= qt::prop{.write = false}]] int peak = 0;

  [[= qt::prop{}, = qt::depends<^^peak>]] int margin() const
  {
    return 100 - peak;
  }

  void sample(int value)
  {
    peak = value;
    this->object::announce(peak);
  }
};
template <typename T> struct templated_recorder : qt::object<templated_recorder<T>>
{
  [[= qt::prop{.write = false}]] T peak{};

  void sample(T value)
  {
    peak = value;
    this->announce(peak);
    this->template announce<"peak">();
  }
};
struct derived_recorder : qt::object<derived_recorder, recorder>
{
  void emit_alone()
  {
    propertyChanged<"peak">(peak);
  }
};
struct prefixed : qt::object<prefixed>
{
  [[= qt::prop{.write = false, .name = "speed"}]] int m_speed = 0;
};

TEST_CASE("README: announce with dependents, in a template and in a derived class")
{
  chained_recorder c;
  int              margin = 0;
  REQUIRE(QObject::connect(
      &c, &chained_recorder::propertyChanged<"margin">, [&](int value) { margin = value; }));
  c.sample(30);
  CHECK(margin == 70);

  templated_recorder<int> t;
  int                     count = 0;
  REQUIRE(QObject::connect(&t, &templated_recorder<int>::peak, [&](int) { ++count; }));
  t.sample(3);
  CHECK(count == 2);

  derived_recorder d;
  REQUIRE(QObject::connect(&d, &derived_recorder::peak, [&](int) { ++count; }));
  d.emit_alone();
  CHECK(count == 3);

  CHECK(prefixed::staticMetaObject.indexOfProperty("speed") >= 0);
}

TEST_CASE("README: a published name")
{
  car c;
  int seen = 0;
  REQUIRE(QObject::connect(&c, &car::propertyChanged<"speed">, [&](int value) { seen = value; }));
  c.set(c.m_speed, 3);
  CHECK(seen == 3);
  c.setProperty<"speed">(4);
  CHECK(c.m_speed == 4);
}

class roster : public qt::object<roster, QAbstractListModel>
{
public:
  using object::object;

  [[= qt::prop{.write = false}]] int count = 0;
  [[= qt::prop{.write = false}]] int round = 1;

  int rowCount(QModelIndex const& = {}) const override
  {
    return int(names_.size());
  }
  QVariant data(QModelIndex const& at, int role) const override
  {
    return role == Qt::DisplayRole ? names_.value(at.row()) : QVariant{};
  }

  void add(QString const& name)
  {
    beginInsertRows({}, rowCount(), rowCount());
    names_.push_back(name);
    count = rowCount();
    endInsertRows();
    announce(count);
  }

  void startOver()
  {
    beginResetModel();
    names_.clear();
    change(count, 0, round, 1);
    endResetModel();
  }

  void nextRound()
  {
    change(round, round + 1);
  }

private:
  QStringList names_;
};

TEST_CASE("README: announcing next to a model")
{
  roster      r;
  QStringList told;
  const auto  note = [&](QString const& what)
  { told << QString("%1 %2 of %3").arg(what).arg(r.count).arg(r.rowCount()); };
  QObject::connect(&r, &QAbstractItemModel::rowsInserted, [&] { note("rows"); });
  QObject::connect(&r, &QAbstractItemModel::modelAboutToBeReset, [&] { note("begin"); });
  QObject::connect(&r, &QAbstractItemModel::modelReset, [&] { note("end"); });
  QObject::connect(&r, &roster::count, [&] { note("count"); });
  QObject::connect(&r, &roster::round, [&] { note("round"); });

  r.add("Ada");
  CHECK(told == QStringList{"rows 1 of 1", "count 1 of 1"});
  r.nextRound();
  told.clear();
  r.startOver();
  CHECK(told == QStringList{"begin 1 of 1", "count 0 of 0", "round 0 of 0", "end 0 of 0"});
}

struct watcher : qt::object<watcher>
{
  explicit watcher(counter& source)
      : news_{QObject::connect(&source, &counter::value, this, [this] { ++heard; })}
  {}

  int heard = 0;

private:
  qt::connection_guard news_;
};

struct unguarded : qt::object<unguarded>
{
  unguarded(counter& source, int& heard)
  {
    QObject::connect(&source, &counter::value, this, [&heard] { ++heard; });
  }
};

TEST_CASE("README: a connection to this ends with a guard, or after destroyed")
{
  counter source;
  {
    watcher w{source};
    source.set(source.value, 1);
    CHECK(w.heard == 1);
    QObject::connect(&w,
                     &QObject::destroyed,
                     [&source](QObject* gone)
                     { CHECK_FALSE(QObject::disconnect(&source, nullptr, gone, nullptr)); });
  }

  int late = 0;
  {
    unguarded u{source, late};
    QObject::connect(&u, &QObject::destroyed, [&source] { source.set(source.value, 2); });
  }
  CHECK(late == 1);
  source.set(source.value, 3);
  CHECK(late == 1);
}

TEST_CASE("README: extending a gadget")
{
  point3 p;
  p.set(p.x, 3);
  p.setProperty<"y">(4);
  CHECK(p.x == 3);
  CHECK(p.y == 4);
  CHECK(point3::staticMetaObject.superClass() == &point::staticMetaObject);

  const point3 braced{{{{}, 3, 4}}, 5};
  CHECK(braced.manhattan() == 7);
  CHECK(braced.z == 5);
  CHECK(QVariant::fromValue(braced).value<point>().y == 4);

  CHECK(large().value == 7);
}

struct [[= qt::publish]] vec3 : vec2
{
  [[= qt::prop{}]] int z = 0;
};

TEST_CASE("README: a published struct extends the one it derives")
{
  const QMetaObject& mo = qt::meta_object_of<vec3>();
  CHECK(mo.superClass() == &qt::meta_object_of<vec2>());

  vec3 v;
  CHECK(mo.property(mo.indexOfProperty("y")).writeOnGadget(&v, 4));
  CHECK(mo.property(mo.indexOfProperty("z")).writeOnGadget(&v, 5));
  CHECK(v.norm2() == 16);
  CHECK(v.z == 5);

  const vec3 braced{{3, 4}, 5};
  CHECK(braced.norm2() == 25);
  CHECK(braced.z == 5);
}

TEST_CASE("README: adopted gadgets")
{
  const QMetaObject& mo = qt::meta_object_of<vec2>();
  vec2               v{3, 4};

  CHECK(mo.property(mo.indexOfProperty("x")).writeOnGadget(&v, 5));
  CHECK(v.x == 5);

  int norm2 = 0;
  CHECK(mo.method(mo.indexOfMethod("norm2()")).invokeOnGadget(&v, qReturnArg(norm2)));
  CHECK(norm2 == 41);

  CHECK(QMetaType::fromType<vec2>().flags().testFlag(QMetaType::IsGadget));
  CHECK(qt::adopted<vec2>);
  static_assert(qt::is_adopted(^^vec2));

  CHECK(QMetaType::fromType<generated>().flags().testFlag(QMetaType::IsGadget));
  CHECK(std::string_view{qt::meta_object_of<generated>().className()} == "generated");
}

TEST_CASE("README: enums and flags")
{
  const QMetaObject& mo = styled::staticMetaObject;

  REQUIRE(mo.enumeratorCount() == 4);
  CHECK(std::string_view{mo.enumerator(0).name()} == "Color");
  CHECK(mo.enumerator(1).isScoped());
  CHECK(mo.enumerator(3).isFlag());

  const QMetaProperty color = mo.property(mo.propertyOffset() + 0);
  CHECK(color.isEnumType());
  CHECK(std::string_view{color.typeName()} == "styled::Color");
}

TEST_CASE("README: qt::skip and qt::publish on enums")
{
  const QMetaObject& mo = cache::staticMetaObject;

  REQUIRE(mo.enumeratorCount() == 2);
  CHECK(std::string_view{mo.enumerator(0).name()} == "mode");
  CHECK(std::string_view{mo.enumerator(1).name()} == "bits");

  cache c;
  CHECK(c.setProperty("current", c.property("current")));
  CHECK(not mo.property(mo.indexOfProperty("current")).enumerator().isValid());
  CHECK(mo.property(mo.indexOfProperty("speed")).enumerator().isValid());
}

namespace [[= qt::publish, = qt::qml{.name = "Shop"}]] shop
{
enum class State { open, closed };

enum Trait { Cheap = 1, Fast = 2 };
using Traits = QFlags<Trait>;

struct counter : qt::object<counter>
{
  [[= qt::prop{}]] State  now = State::open;
  [[= qt::prop{}]] Traits kind;
};
}

TEST_CASE("README: enumerations of a namespace")
{
  const QMetaObject& mo = shop::counter::staticMetaObject;
  CHECK(mo.property(mo.indexOfProperty("now")).isEnumType());
  CHECK(mo.property(mo.indexOfProperty("kind")).isFlagType());

  shop::counter c;
  CHECK(c.property("now").toString() == QStringLiteral("open"));
  CHECK(c.setProperty("now", QStringLiteral("closed")));
  CHECK(c.now == shop::State::closed);

  const QMetaObject* held = QMetaType::fromType<shop::State>().metaObject();
  REQUIRE(held != nullptr);
  CHECK(held->enumerator(0).keyToValue("closed") == 1);
}

namespace other_class
{
struct lamp : qt::object<lamp>
{
  enum class State { off, on };
  [[= qt::prop{}]] State state = State::on;
};

struct room : qt::object<room>
{
  [[= qt::prop{}]] lamp::State light = lamp::State::on;
};
}

TEST_CASE("README: enumerations of another class")
{
  using namespace other_class;
  room r;
  CHECK(r.property("light").toString() == QStringLiteral("on"));
  CHECK(r.setProperty("light", "off"));
  CHECK(r.light == lamp::State::off);
  CHECK(QVariant(QStringLiteral("on")).value<lamp::State>() == lamp::State::on);
}

TEST_CASE("README: private members")
{
  controller c;

  REQUIRE(QMetaObject::invokeMethod(&c, "onThing", Q_ARG(int, 4)));
  CHECK(c.seen == 4);
  CHECK(c.setProperty("count", 2));
  CHECK(c.property("count").toInt() == 2);
}

TEST_CASE("README: class infos")
{
  const QMetaObject& mo = described::staticMetaObject;

  REQUIRE(mo.classInfoCount() == 1);
  CHECK(std::string_view{mo.classInfo(0).name()} == "author");
  CHECK(std::string_view{mo.classInfo(0).value()} == "reflex");
}

TEST_CASE("README: connection_guard")
{
  emitter sender;
  int     calls = 0;

  {
    qt::connection_guard guard = QObject::connect(&sender, &emitter::ping, [&calls] { ++calls; });
    sender.ping();
  }
  sender.ping();

  CHECK(calls == 1);
}

TEST_CASE("README: QString formatting")
{
  CHECK(std::format("{}", QString{"hello"}) == "hello");
  CHECK(std::format("{:>7}", QString{"hi"}) == "     hi");
  CHECK(std::format("{:.2}", QString{"hello"}) == "he");
}

template <typename F> static auto on_stdout(F&& produce) -> std::string
{
  const auto path  = std::filesystem::temp_directory_path() / "reflex-qt-dump.txt";
  const int  saved = ::dup(::fileno(stdout));
  std::fflush(stdout);
  REQUIRE(std::freopen(path.string().c_str(), "w", stdout) != nullptr);
  produce();
  std::fflush(stdout);
  ::dup2(saved, ::fileno(stdout));
  ::close(saved);

  std::ifstream in{path};
  std::string   text{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
  in.close();
  std::filesystem::remove(path);
  return text;
}

TEST_CASE("README: describe and dump")
{
  const std::string text = qt::describe<counter>();

  CHECK(text.starts_with("class counter\n"));
  CHECK(text.contains("  signal      valueChanged(int)\n"));
  CHECK(text.contains("  slot        bump()\n"));
  CHECK(text.contains("  property    value : int\n"));

  counter instance;

  CHECK(on_stdout([] { qt::dump<counter>(); }) == text);
  CHECK(on_stdout([&instance] { qt::dump(instance); }) == text);
  CHECK(on_stdout([] { qt::dump(counter::staticMetaObject); }) == text);
}

TEST_CASE("README: a chained signal disconnects through its connection")
{
  emitter sender;
  emitter receiver;

  QObject::connect(&receiver, &emitter::pair, &receiver, &emitter::onPair);

  const auto chain = QObject::connect(&sender, &emitter::pair, &receiver, &emitter::pair);
  CHECK(not QObject::disconnect(&sender, &emitter::pair, &receiver, &emitter::pair));
  CHECK(QObject::disconnect(chain));

  sender.pair(1, 2);
  CHECK(receiver.sum == 0);
}

TEST_CASE("README: a module body publishes what the metatypes document describes")
{
  const auto document = reflex::qt::moc::metatypes_of<app_types>();

  REQUIRE(document.size() == 1);
  REQUIRE(document.front().classes.size() == 2);

  auto const& controller = document.front().classes.front();
  CHECK(controller.qualifiedClassName == "app::controller");
  REQUIRE(controller.classInfos.size() == 1);
  CHECK(controller.classInfos.front().name == "QML.Element");
  CHECK(controller.classInfos.front().value == "auto");

  CHECK(document.front().classes.back().qualifiedClassName == "app::settings");
}

TEST_CASE("README: include_roots shortens inputFile to an angled include")
{
  const auto here = std::filesystem::weakly_canonical(
      std::filesystem::path{std::source_location::current().file_name()});
  const auto full = reflex::qt::moc::metatypes_of<app_types>().front().inputFile;

  CHECK(full == here.generic_string());
  CHECK(reflex::qt::moc::metatypes_of<app_types>({{here.parent_path()}}).front().inputFile
        == "test-readme.cpp");
  CHECK(reflex::qt::moc::metatypes_of<app_types>({{here.parent_path().parent_path()}})
            .front()
            .inputFile
        == "tests/test-readme.cpp");
  CHECK(reflex::qt::moc::metatypes_of<app_types>(
            {{here.parent_path().parent_path().parent_path()}})
            .front()
            .inputFile
        == "qt/tests/test-readme.cpp");
}

namespace whole_value
{
struct [[= qt::qml{.name = "offset"}]] offset : qt::gadget<offset>
{
  [[= qt::prop{}]] int dx = 0;
  [[= qt::prop{}]] int dy = 0;
};
}

TEST_CASE("README: a value type QML writes as a whole")
{
  const QMetaObject& mo   = whole_value::offset::staticMetaObject;
  const auto         info = [&mo](char const* key)
  { return std::string_view{mo.classInfo(mo.indexOfClassInfo(key)).value()}; };
  CHECK(info("QML.Element") == "offset");
  CHECK(info("QML.Creatable") == "true");
  CHECK(info("QML.CreationMethod") == "structured");
}

namespace serialized
{
enum class effect
{
  slow   = 1,
  splash = 2
};

struct tower
{
  QString                name;
  QDateTime              built;
  QFlags<effect>         effects;
  QMap<QString, int>     hits;
  std::optional<QString> note;

  bool operator==(tower const&) const = default;
};
}

TEST_CASE("README: Qt types in reflex.serde")
{
  const serialized::tower some_tower{
      "Frost",
      QDateTime{QDate{2026, 12, 28}, QTime{7, 15}, QTimeZone::fromSecondsAheadOfUtc(3600)},
      QFlags{serialized::effect::slow} | serialized::effect::splash,
      {{"boss", 3}},
      std::nullopt};
  std::string text;
  reflex::serde::json::serializer{text}.dump(some_tower);
  CHECK(text
        == R"({"name":"Frost","built":"2026-12-28T07:15:00.000+01:00",)"
           R"("effects":["slow","splash"],"hits":{"boss":3},"note":null})");
  CHECK(reflex::serde::json::deserializer{text}.load<serialized::tower>() == some_tower);
}

namespace serialized
{
struct release
{
  QUrl          url;
  QDate         day;
  QTime         at;
  QUuid         id;
  QSet<QString> tags;

  bool operator==(release const&) const = default;
};
}

TEST_CASE("README: the smaller Qt types in reflex.serde")
{
  const serialized::release value{
      QUrl{"https://example.org/a b"},
      QDate{2026, 12, 28},
      QTime{7, 15},
      QUuid{"{67c8770b-44f1-410a-ab9a-f9b5446f13ee}"},
      {"qt", "beta"}};
  std::string text;
  reflex::serde::json::serializer{text}.dump(value);
  CHECK(text
        == R"({"url":"https://example.org/a%20b","day":"2026-12-28","at":"07:15:00.000",)"
           R"("id":"67c8770b-44f1-410a-ab9a-f9b5446f13ee","tags":["beta","qt"]})");
  CHECK(reflex::serde::json::deserializer{text}.load<serialized::release>() == value);
}

namespace own_overload
{
enum class effect
{
  slow   = 1,
  splash = 2
};

template <typename Out, reflex::serde::json::options Opts>
auto tag_invoke(
    reflex::tag_t<reflex::serde::serialize>,
    reflex::serde::json::serializer<Out, Opts>& to,
    QFlags<effect> const&                       value)
{
  return reflex::serde::serialize(to, value.toInt());
}
}

TEST_CASE("README: an overload of your own wins over the one for a Qt type")
{
  std::string text;
  reflex::serde::json::serializer{text}.dump(
      QFlags{own_overload::effect::slow} | own_overload::effect::splash);
  CHECK(text == "3");
}
