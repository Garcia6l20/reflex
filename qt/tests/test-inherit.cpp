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
