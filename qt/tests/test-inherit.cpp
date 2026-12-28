#include <doctest/doctest.h>

#include <reflex/const_check.hpp>
#include <reflex/qt.hpp>

#include <QtCore/QMetaMethod>
#include <QtCore/QMetaProperty>
#include <QtCore/QString>
#include <QtCore/QTimer>
#include <QtCore/QVariant>

#include <string_view>

using namespace reflex::qt;

namespace bad_parent
{
struct counter : reflex::qt::object<counter>
{
  [[= prop{}]] int value = 1;
};
struct over_timer : reflex::qt::object<over_timer, QTimer>
{};
struct wrapped : reflex::qt::object<wrapped, reflex::qt::object<counter>>
{
  [[= prop{}]] int own = 42;
};
struct wrapped_timer : reflex::qt::object<wrapped_timer, reflex::qt::object<over_timer, QTimer>>
{};
}

struct base_object : reflex::qt::object<base_object>
{
  signal<int> baseSig{this};

  [[= slot]] void baseSlot(int a)
  {
    ++base_slot_calls;
    last_base_arg = a;
  }

  [[= invocable]] int baseCalc(int a) const
  {
    return a + level;
  }

  [[= prop{}]] int level = 0;

  int base_slot_calls = 0;
  int last_base_arg   = -1;
};

struct derived_object : reflex::qt::object<derived_object, base_object>
{
  signal<QString> derivedSig{this};

  [[= slot]] void derivedSlot(QString const& s)
  {
    ++derived_slot_calls;
    name = s;
  }

  [[= invocable]] QString tag() const
  {
    return name;
  }

  [[= prop{}]] int depth = 0;

  QString name;
  int     derived_slot_calls = 0;
};

struct deep_object : reflex::qt::object<deep_object, derived_object>
{
  [[= prop{}]] double weight = 0;
};

struct driving_object : reflex::qt::object<driving_object, base_object>
{
  [[= slot]] void raise()
  {
    set(level, level + 1);
    set(height, level * 10);
  }

  [[= prop{}]] int height = 0;
};

struct shadow_base : reflex::qt::object<shadow_base>
{
  [[= prop{}]] int value = 0;
};

struct shadow_derived : reflex::qt::object<shadow_derived, shadow_base>
{
  [[= prop{}]] int value = 0;
};

struct void_sink : reflex::qt::object<void_sink>
{
  [[= slot]] void ping()
  {
    ++calls;
  }

  int calls = 0;
};

struct int_sink : reflex::qt::object<int_sink>
{
  [[= slot]] void onInt(int a)
  {
    ++calls;
    last = a;
  }

  int calls = 0;
  int last  = -1;
};

namespace
{
QList<QByteArray> local_signatures(const QMetaObject& mo)
{
  QList<QByteArray> out;
  for(int i = mo.methodOffset(); i < mo.methodCount(); ++i)
  {
    out.push_back(mo.method(i).methodSignature());
  }
  return out;
}
}

TEST_CASE("a reflex superclass produces the offsets moc would produce")
{
  const QMetaObject& parent = base_object::staticMetaObject;
  const QMetaObject& child  = derived_object::staticMetaObject;

  CHECK(std::string_view{parent.className()} == "base_object");
  CHECK(std::string_view{child.className()} == "derived_object");

  CHECK(parent.superClass() == &QObject::staticMetaObject);
  CHECK(child.superClass() == &parent);

  CHECK(parent.methodOffset() == QObject::staticMetaObject.methodCount());
  CHECK(parent.methodCount() == parent.methodOffset() + 4);
  CHECK(child.methodOffset() == parent.methodCount());
  CHECK(child.methodCount() == child.methodOffset() + 4);

  CHECK(parent.propertyOffset() == QObject::staticMetaObject.propertyCount());
  CHECK(parent.propertyCount() == parent.propertyOffset() + 1);
  CHECK(child.propertyOffset() == parent.propertyCount());
  CHECK(child.propertyCount() == child.propertyOffset() + 1);

  const QList<QByteArray> parent_expected{
      "baseSig(int)", "levelChanged(int)", "baseSlot(int)", "baseCalc(int)"};
  CHECK(local_signatures(parent) == parent_expected);

  const QList<QByteArray> child_expected{
      "derivedSig(QString)", "depthChanged(int)", "derivedSlot(QString)", "tag()"};
  CHECK(local_signatures(child) == child_expected);
}

TEST_CASE("both levels keep moc's method kinds and property notify indices")
{
  const QMetaObject& parent = base_object::staticMetaObject;
  const QMetaObject& child  = derived_object::staticMetaObject;

  CHECK(parent.method(parent.methodOffset() + 0).methodType() == QMetaMethod::Signal);
  CHECK(parent.method(parent.methodOffset() + 1).methodType() == QMetaMethod::Signal);
  CHECK(parent.method(parent.methodOffset() + 2).methodType() == QMetaMethod::Slot);
  CHECK(parent.method(parent.methodOffset() + 3).methodType() == QMetaMethod::Method);
  CHECK(parent.method(parent.methodOffset() + 3).isConst());

  CHECK(child.method(child.methodOffset() + 0).methodType() == QMetaMethod::Signal);
  CHECK(child.method(child.methodOffset() + 1).methodType() == QMetaMethod::Signal);
  CHECK(child.method(child.methodOffset() + 2).methodType() == QMetaMethod::Slot);
  CHECK(child.method(child.methodOffset() + 3).methodType() == QMetaMethod::Method);
  CHECK(child.method(child.methodOffset() + 3).isConst());

  const auto level = parent.property(parent.propertyOffset());
  CHECK(std::string_view{level.name()} == "level");
  CHECK(level.notifySignalIndex() == parent.methodOffset() + 1);
  CHECK(level.notifySignal().methodSignature() == QByteArrayLiteral("levelChanged(int)"));

  const auto depth = child.property(child.propertyOffset());
  CHECK(std::string_view{depth.name()} == "depth");
  CHECK(depth.notifySignalIndex() == child.methodOffset() + 1);
  CHECK(depth.notifySignal().methodSignature() == QByteArrayLiteral("depthChanged(int)"));
}

TEST_CASE("a derived instance reports the derived metaobject")
{
  derived_object d;
  base_object    b;

  CHECK(d.metaObject() == &derived_object::staticMetaObject);
  CHECK(b.metaObject() == &base_object::staticMetaObject);
  CHECK(d.inherits("base_object"));
  CHECK(d.inherits("QObject"));
}

TEST_CASE("a signal declared in the base fires once from a derived instance")
{
  derived_object d;
  int            seen = 0;
  int            got  = -1;

  QObject::connect(&d, &derived_object::baseSig, [&seen, &got](int a) {
    ++seen;
    got = a;
  });

  d.baseSig(7);
  CHECK(seen == 1);
  CHECK(got == 7);

  int_sink sink;
  REQUIRE(QObject::connect(&d, SIGNAL(baseSig(int)), &sink, SLOT(onInt(int))));

  d.baseSig(9);
  CHECK(seen == 2);
  CHECK(got == 9);
  CHECK(sink.calls == 1);
  CHECK(sink.last == 9);
}

TEST_CASE("a signal declared in the derived fires from a derived instance")
{
  derived_object sender;
  derived_object receiver;

  QObject::connect(&sender, &derived_object::derivedSig, &receiver, &derived_object::derivedSlot);

  sender.derivedSig(QStringLiteral("hello"));
  CHECK(receiver.derived_slot_calls == 1);
  CHECK(receiver.name == QStringLiteral("hello"));
}

TEST_CASE("a base-declared slot and invocable answer by name on a derived instance")
{
  derived_object d;

  REQUIRE(QMetaObject::invokeMethod(&d, "baseSlot", Q_ARG(int, 11)));
  CHECK(d.base_slot_calls == 1);
  CHECK(d.last_base_arg == 11);

  REQUIRE(QMetaObject::invokeMethod(&d, "derivedSlot", Q_ARG(QString, QStringLiteral("x"))));
  CHECK(d.derived_slot_calls == 1);
  CHECK(d.name == QStringLiteral("x"));

  d.level      = 5;
  int computed = 0;
  REQUIRE(QMetaObject::invokeMethod(&d, "baseCalc", Q_RETURN_ARG(int, computed), Q_ARG(int, 1)));
  CHECK(computed == 6);

  QString tag;
  REQUIRE(QMetaObject::invokeMethod(&d, "tag", Q_RETURN_ARG(QString, tag)));
  CHECK(tag == QStringLiteral("x"));
}

TEST_CASE("a base property reads and writes through QObject::property on a derived instance")
{
  derived_object d;
  int            level_notified = 0;
  int            depth_notified = 0;

  QObject::connect(
      &d, &base_object::propertyChanged<"level">, [&level_notified] { ++level_notified; });
  QObject::connect(
      &d, &derived_object::propertyChanged<"depth">, [&depth_notified] { ++depth_notified; });

  REQUIRE(d.setProperty("level", 5));
  CHECK(d.level == 5);
  CHECK(d.property("level").toInt() == 5);
  CHECK(level_notified == 1);
  CHECK(depth_notified == 0);

  REQUIRE(d.setProperty("depth", 3));
  CHECK(d.depth == 3);
  CHECK(d.property("depth").toInt() == 3);
  CHECK(level_notified == 1);
  CHECK(depth_notified == 1);

  d.setProperty<"depth">(4);
  CHECK(d.property<"depth">() == 4);
  CHECK(depth_notified == 2);
}

TEST_CASE("qobject_cast reaches both levels of the hierarchy")
{
  derived_object d;
  base_object    b;
  QObject*       as_object = &d;

  CHECK(qobject_cast<derived_object*>(as_object) == &d);
  CHECK(qobject_cast<base_object*>(as_object) == static_cast<base_object*>(&d));
  CHECK(qobject_cast<QObject*>(as_object) == as_object);

  QObject* base_only = &b;
  CHECK(qobject_cast<derived_object*>(base_only) == nullptr);
  CHECK(qobject_cast<base_object*>(base_only) == &b);
}

TEST_CASE("typed property access reaches a property declared in the base")
{
  derived_object d;
  int            level_notified = 0;

  QObject::connect(
      &d, &base_object::propertyChanged<"level">, [&level_notified] { ++level_notified; });

  d.setProperty<"level">(5);
  CHECK(d.level == 5);
  CHECK(d.property<"level">() == 5);
  CHECK(d.property("level").toInt() == 5);
  CHECK(level_notified == 1);
}

TEST_CASE("writing an inherited property notifies through the declaring class")
{
  derived_object d;
  int            typed_notified  = 0;
  void_sink      sink;

  QObject::connect(
      &d, &base_object::propertyChanged<"level">, [&typed_notified] { ++typed_notified; });
  REQUIRE(QObject::connect(&d, SIGNAL(levelChanged(int)), &sink, SLOT(ping())));

  d.setProperty<"level">(3);
  CHECK(typed_notified == 1);
  CHECK(sink.calls == 1);

  d.setProperty<"level">(3);
  CHECK(typed_notified == 1);
  CHECK(sink.calls == 1);

  d.setProperty<"level">(4);
  CHECK(typed_notified == 2);
  CHECK(sink.calls == 2);
}

TEST_CASE("typed property access reaches three levels up")
{
  deep_object dd;
  int         level_notified  = 0;
  int         depth_notified  = 0;
  int         weight_notified = 0;

  QObject::connect(
      &dd, &base_object::propertyChanged<"level">, [&level_notified] { ++level_notified; });
  QObject::connect(
      &dd, &derived_object::propertyChanged<"depth">, [&depth_notified] { ++depth_notified; });
  QObject::connect(
      &dd, &deep_object::propertyChanged<"weight">, [&weight_notified] { ++weight_notified; });

  dd.setProperty<"level">(1);
  dd.setProperty<"depth">(2);
  dd.setProperty<"weight">(0.5);

  CHECK(dd.property<"level">() == 1);
  CHECK(dd.property<"depth">() == 2);
  CHECK(dd.property<"weight">() == doctest::Approx(0.5));

  CHECK(level_notified == 1);
  CHECK(depth_notified == 1);
  CHECK(weight_notified == 1);

  CHECK(dd.property("level").toInt() == 1);
  CHECK(dd.property("depth").toInt() == 2);
  CHECK(dd.property("weight").toDouble() == doctest::Approx(0.5));

  const QMetaObject& deep = deep_object::staticMetaObject;
  CHECK(deep.superClass() == &derived_object::staticMetaObject);
  CHECK(deep.methodOffset() == derived_object::staticMetaObject.methodCount());
  CHECK(deep.methodCount() == deep.methodOffset() + 1);
  CHECK(deep.propertyOffset() == derived_object::staticMetaObject.propertyCount());
  CHECK(deep.propertyCount() == deep.propertyOffset() + 1);
}

TEST_CASE("a shadowing property resolves to the derived declaration")
{
  shadow_derived d;
  int            base_notified    = 0;
  int            derived_notified = 0;

  QObject::connect(
      &d, &shadow_base::propertyChanged<"value">, [&base_notified] { ++base_notified; });
  QObject::connect(
      &d, &shadow_derived::propertyChanged<"value">, [&derived_notified] { ++derived_notified; });

  d.setProperty<"value">(9);

  CHECK(d.shadow_derived::value == 9);
  CHECK(d.shadow_base::value == 0);
  CHECK(d.property<"value">() == 9);
  CHECK(derived_notified == 1);
  CHECK(base_notified == 0);
}

TEST_CASE("set and connect reach an inherited property through its member")
{
  driving_object d;
  int            level  = 0;
  int            height = 0;

  REQUIRE(QObject::connect(&d, &driving_object::level, [&level](int value) { level = value; }));
  REQUIRE(QObject::connect(&d, &driving_object::height, [&height](int value) { height = value; }));

  REQUIRE(QMetaObject::invokeMethod(&d, "raise"));
  CHECK(level == 1);
  CHECK(height == 10);

  d.set(d.level, 5);
  CHECK(level == 5);

  base_object& base = d;
  base.set(base.level, 6);
  CHECK(level == 6);
}

TEST_CASE("an inherited property is the target of a connection")
{
  base_object    source;
  driving_object target;

  REQUIRE(QObject::connect(&source, &base_object::level, &target, &driving_object::level));
  REQUIRE(QObject::connect(&source, &base_object::level, &target, &driving_object::height));
  source.set(source.level, 3);
  CHECK(target.level == 3);
  CHECK(target.height == 3);
}

namespace unnamed
{
namespace qt = reflex::qt;

struct base : qt::object<base>
{
  [[= qt::prop{}]] int level = 1;

  void raise()
  {
    set(level, level + 1);
  }
};
struct with_property : base
{
  [[= qt::prop{}]] int speed = 0;
};
class with_private_slot : public base
{
  [[= qt::slot]] void run()
  {}
};
struct with_invocable : base
{
  [[= qt::invocable]] int twice() const
  {
    return 2;
  }
};
struct with_signal : base
{
  signal<int> beeped{this};
};
struct [[= qt::classinfo{"author", "reflex"}]] with_info : base
{};
struct [[= qt::qml{}]] with_qml : base
{};
struct over_property : with_property
{};
struct with_computed : base
{
  [[= qt::prop{.constant = true}]] int area() const
  {
    return 0;
  }
};
struct with_enum : base
{
  enum class [[= qt::publish]] Mode
  {
    Fast
  };
};

struct quiet : base
{
  enum class Mode
  {
    Fast
  };
  int plain = 0;

  void raise_twice()
  {
    set(level, level + 2);
    setProperty<"level">(property<"level">() + 0);
  }
};
struct under_quiet : qt::object<under_quiet, quiet>
{
  [[= qt::prop{}]] int own = 5;

  void write_both(int value)
  {
    this->base::set(level, value);
    set(own, value);
  }
};
struct leaf final : qt::object<leaf, under_quiet>
{
  [[= qt::prop{}]] int last = 6;

  void write_all(int value)
  {
    this->under_quiet::set(own, value);
    this->base::set(level, value);
    this->base::setProperty<"level">(value);
    set(last, value);
  }
};
template <typename T> struct cell : qt::object<cell<T>, base>
{
  [[= qt::prop{}]] T held{};
};

struct lost_struct : qt::gadget<lost_struct>
{
  [[= qt::prop{}]] int x = 1;
};
struct unnamed_struct : lost_struct
{
  [[= qt::prop{}]] int y = 2;
};
struct beside : base, unnamed_struct
{};
struct [[= qt::publish]] published
{
  [[= qt::prop{}]] int x = 1;
};
struct over_published : published
{
  [[= qt::prop{}]] int y = 2;
};
struct after_struct : published, base
{
  [[= qt::prop{}]] int speed = 0;
};
struct over_two : published, lost_struct
{
  [[= qt::prop{}]] int speed = 0;
};
struct privately : private lost_struct
{
  [[= qt::prop{}]] int y = 2;
};

struct under_lost : qt::object<under_lost, with_property>
{};
template <typename D> struct common : qt::object<D, base>
{
  [[= qt::prop{}]] int shared = 0;
};
struct through_common : common<through_common>
{};
template <typename D> struct quiet_common : qt::object<D, base>
{
  void raise_level()
  {
    this->set(this->level, this->level + 1);
  }
};
struct through_quiet_common : quiet_common<through_quiet_common>
{
  [[= qt::prop{}]] int own = 0;
};
struct plain_over_qt : QTimer
{
  [[= qt::prop{}]] int speed = 0;
};
struct under_plain_over_qt : qt::object<under_plain_over_qt, plain_over_qt>
{};
struct quiet_over_qt : QTimer
{};
struct under_quiet_over_qt : qt::object<under_quiet_over_qt, quiet_over_qt>
{};
}

TEST_CASE("a class declaring something for Qt without naming itself is rejected by name")
{
  using namespace unnamed;
  namespace detail = reflex::qt::detail;
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH(
        "unnamed::with_property declares the property speed and Qt will not see it; derive "
        "reflex::qt::object<unnamed::with_property, unnamed::base>",
        detail::check_own_name(^^with_property));
    REFLEX_CONSTEVAL_THROWS_WITH("declares the property area and",
                                 detail::check_own_name(^^with_computed));
    REFLEX_CONSTEVAL_THROWS_WITH("declares the method run and",
                                 detail::check_own_name(^^with_private_slot));
    REFLEX_CONSTEVAL_THROWS_WITH("declares the method twice and",
                                 detail::check_own_name(^^with_invocable));
    REFLEX_CONSTEVAL_THROWS_WITH("declares the signal beeped and",
                                 detail::check_own_name(^^with_signal));
    REFLEX_CONSTEVAL_THROWS_WITH("declares the enumeration Mode and",
                                 detail::check_own_name(^^with_enum));
    REFLEX_CONSTEVAL_THROWS_WITH("declares a qt::classinfo and",
                                 detail::check_own_name(^^with_info));
    REFLEX_CONSTEVAL_THROWS_WITH("declares a qt::qml annotation and",
                                 detail::check_own_name(^^with_qml));
    REFLEX_CONSTEVAL_THROWS_WITH("unnamed::with_property declares the property speed",
                                 detail::check_own_name(^^over_property));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "derive reflex::qt::gadget<unnamed::unnamed_struct, unnamed::lost_struct>",
        detail::check_own_name(^^unnamed_struct));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "derive reflex::qt::gadget<unnamed::over_published, unnamed::published>",
        detail::check_own_name(^^over_published));
    REFLEX_CONSTEVAL_THROWS_WITH("derive reflex::qt::object<unnamed::after_struct, unnamed::base>",
                                 detail::check_own_name(^^after_struct));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "derive reflex::qt::gadget<unnamed::over_two, unnamed::published>, and drop "
        "unnamed::lost_struct, since a metaobject has one superclass",
        detail::check_own_name(^^over_two));
  }
  static_assert(detail::loses_declarations<with_property>);
  static_assert(detail::loses_declarations<with_property*>);
  static_assert(detail::loses_declarations<unnamed_struct>);
  static_assert(detail::loses_declarations<over_published>);
}

namespace followed
{
namespace qt = reflex::qt;

struct with_property : qt::object<with_property, unnamed::base>
{
  [[= qt::prop{}]] int speed = 0;
};
struct under_property : qt::object<under_property, with_property>
{};
struct over_quiet : qt::object<over_quiet, unnamed::quiet>
{
  [[= qt::prop{}]] int speed = 0;
};
struct over_struct : qt::gadget<over_struct, unnamed::lost_struct>
{
  [[= qt::prop{}]] int y = 2;
};
struct over_published : qt::gadget<over_published, unnamed::published>
{
  [[= qt::prop{}]] int y = 2;
};
struct before_struct : qt::object<before_struct, unnamed::base>, unnamed::published
{
  [[= qt::prop{}]] int speed = 0;
};
struct over_one : qt::gadget<over_one, unnamed::published>
{
  [[= qt::prop{}]] int speed = 0;
};
struct through_common : unnamed::quiet_common<through_common>
{
  [[= qt::prop{}]] int shared = 0;
};
struct over_qt : qt::object<over_qt, QTimer>
{
  [[= qt::prop{}]] int speed = 0;
};
struct under_over_qt : qt::object<under_over_qt, over_qt>
{};
struct over_counter : qt::object<over_counter, bad_parent::counter>
{};
}

TEST_CASE("the class each message tells to write compiles")
{
  using namespace followed;
  CHECK(with_property::staticMetaObject.superClass() == &unnamed::base::staticMetaObject);
  CHECK(under_property().metaObject()->indexOfProperty("speed") >= 0);
  CHECK(over_quiet().metaObject()->superClass() == &unnamed::base::staticMetaObject);
  CHECK(over_struct::staticMetaObject.superClass() == &unnamed::lost_struct::staticMetaObject);
  CHECK(over_published::staticMetaObject.propertyCount() == 2);
  CHECK(over_one::staticMetaObject.propertyCount() == 2);
  CHECK(before_struct().metaObject()->superClass() == &unnamed::base::staticMetaObject);
  CHECK(through_common().metaObject()->indexOfProperty("shared") >= 0);
  CHECK(under_over_qt().metaObject()->indexOfProperty("speed") >= 0);
  CHECK(over_counter().QObject::property("value").toInt() == 1);

  over_struct s;
  s.set(s.y, 5);
  s.set(s.x, 6);
  CHECK(s.y == 5);
  CHECK(s.x == 6);
}

TEST_CASE("a class in the middle whose declarations Qt would not see is rejected by name")
{
  using namespace unnamed;
  namespace detail = reflex::qt::detail;
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH(
        "unnamed::with_property declares the property speed and Qt will not see it; derive "
        "reflex::qt::object<unnamed::with_property, unnamed::base>",
        detail::published_signals<under_lost>());
    REFLEX_CONSTEVAL_THROWS_WITH(
        "declares the property shared and Qt will not see it; move it to unnamed::through_common",
        detail::published_signals<through_common>());
    REFLEX_CONSTEVAL_THROWS_WITH("move it to unnamed::through_common",
                                 detail::check_own_name(^^common<through_common>));
    REFLEX_CONSTEVAL_THROWS_WITH("derive reflex::qt::object<unnamed::plain_over_qt, QTimer>",
                                 detail::published_signals<under_plain_over_qt>());
    REFLEX_CONSTEVAL_NOTHROW(detail::published_signals<under_quiet_over_qt>());
  }
}

TEST_CASE("a class that names itself or declares nothing for Qt is left alone")
{
  using namespace unnamed;
  namespace detail = reflex::qt::detail;
  static_assert(not detail::loses_declarations<beside>);
  static_assert(not detail::loses_declarations<privately>);
  static_assert(not detail::loses_declarations<cell<int>>);
  static_assert(not detail::loses_declarations<QTimer>);
  static_assert(not detail::loses_declarations<int>);

  quiet q;
  q.raise();
  q.raise_twice();
  q.set(q.level, q.level + 1);
  CHECK(q.level == 5);
  static_assert(not QtPrivate::HasQ_OBJECT_Macro<quiet>::Value);
  static_assert(QtPrivate::HasQ_OBJECT_Macro<under_quiet>::Value);
  static_assert(QtPrivate::HasQ_OBJECT_Macro<cell<int>>::Value);
  static_assert(QtPrivate::HasQ_OBJECT_Macro<reflex::qt::object<base>>::Value);
  CHECK(qobject_cast<base*>(static_cast<QObject*>(&q)) == &q);
  CHECK(QVariant::fromValue(&q).metaType().metaObject() == &base::staticMetaObject);

  under_quiet u;
  u.write_both(7);
  CHECK(u.level == 7);
  CHECK(u.own == 7);

  leaf l;
  l.write_all(8);
  CHECK(l.level == 8);
  CHECK(l.own == 8);
  CHECK(l.last == 8);

  cell<int> c;
  c.set(c.held, 9);
  c.set(c.level, 9);
  CHECK(c.held == 9);

  beside b;
  b.base::set(b.level, 3);
  CHECK(b.level == 3);

  through_quiet_common t;
  t.raise_level();
  t.set(t.own, 2);
  CHECK(t.level == 2);
  CHECK(t.own == 2);
}

TEST_CASE("a parent that is itself an object base is rejected by name")
{
  consteval
  {
    namespace detail = reflex::qt::detail;
    REFLEX_CONSTEVAL_NOTHROW(detail::published_signals<bad_parent::over_timer>());
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the object bad_parent::wrapped extends reflex::qt::object<bad_parent::counter>, which "
        "holds no member of bad_parent::counter; derive reflex::qt::object<bad_parent::wrapped, "
        "bad_parent::counter> instead",
        detail::published_signals<bad_parent::wrapped>());
    REFLEX_CONSTEVAL_THROWS_WITH(
        "derive reflex::qt::object<bad_parent::wrapped_timer, bad_parent::over_timer> instead",
        detail::published_signals<bad_parent::wrapped_timer>());
  }
}

namespace inherited_signal
{
namespace qt  = reflex::qt;
namespace qtd = reflex::qt::detail;

struct engine : qt::object<engine>
{
  [[= qt::prop{}]] int                power = 0;
  [[= qt::prop{}]] int                heat  = 0;
  [[= qt::prop{}]] int                load  = 0;
  [[= qt::prop{.read = false}]] int   sink  = 0;
  [[= qt::prop{.notify = false}]] int mute  = 0;

  [[= qt::prop{}, = qt::depends<^^power>]] int twice() const
  {
    return 2 * power;
  }

  [[= qt::notifier<^^load>]] signal<int> loadMoved{this};
};
struct motor : qt::object<motor, engine>
{
  signal<int> spun{this};

  [[= qt::prop{}]] int speed = 0;
};
struct turbo : qt::object<turbo, motor>
{
  [[= qt::prop{}]] double heat = 0;
};
template <typename T> struct counted : qt::object<counted<T>>
{
  [[= qt::prop{}]] T count{};
};
struct tally : qt::object<tally, counted<int>>
{
};
struct [[= qt::publish]] label
{
  [[= qt::prop{}]] int size = 0;
};
struct tagged : qt::object<tagged>, label
{
};
}

TEST_CASE("a derived class names the notify signal of a property it inherits")
{
  using namespace inherited_signal;
  turbo      t;
  int        power = 0;
  int        twice = 0;
  int        speed = 0;
  int        sinks = 0;
  double     heat  = 0;
  int        below = 0;
  const auto store = [](auto& to) { return [&to](auto value) { to = value; }; };
  REQUIRE(QObject::connect(&t, &turbo::propertyChanged<"power">, store(power)));
  REQUIRE(QObject::connect(&t, &turbo::propertyChanged<"twice">, store(twice)));
  REQUIRE(QObject::connect(&t, &turbo::propertyChanged<"speed">, store(speed)));
  REQUIRE(QObject::connect(&t, &turbo::propertyChanged<"sink">, [&sinks] { ++sinks; }));
  REQUIRE(QObject::connect(&t, &turbo::propertyChanged<"heat">, store(heat)));
  REQUIRE(QObject::connect(&t, &motor::propertyChanged<"heat">, store(below)));

  t.setProperty<"power">(3);
  t.setProperty<"speed">(4);
  t.setProperty<"sink">(1);
  t.setProperty<"heat">(1.5);
  CHECK(power == 3);
  CHECK(twice == 6);
  CHECK(speed == 4);
  CHECK(sinks == 1);
  CHECK(heat == 1.5);
  CHECK(below == 0);
  t.engine::setProperty<"heat">(7);
  CHECK(below == 7);
  CHECK(heat == 1.5);

  t.propertyChanged<"power">(9);
  CHECK(power == 9);
  CHECK(QMetaMethod::fromSignal(&turbo::propertyChanged<"power">)
        == QMetaMethod::fromSignal(&engine::propertyChanged<"power">));
  CHECK(QObject::disconnect(&t, &turbo::propertyChanged<"power">, nullptr, nullptr));
  t.setProperty<"power">(5);
  CHECK(power == 9);
  CHECK(twice == 10);

  tally c;
  int   count = 0;
  REQUIRE(QObject::connect(&c, &tally::propertyChanged<"count">, store(count)));
  c.setProperty<"count">(2);
  CHECK(count == 2);

  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH("turbo declares no property named pwoer",
                                 qtd::required_property_named(^^turbo, "pwoer"));
    REFLEX_CONSTEVAL_THROWS_WITH("the property size of tagged is declared by label, which is a "
                                 "gadget and has no signals",
                                 qtd::required_property_named(^^tagged, "size"));
  }
}
