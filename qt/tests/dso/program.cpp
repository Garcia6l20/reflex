#include <dso/middle.hpp>
#include <dso/shared.hpp>

#include <doctest/doctest.h>

#include <QtCore/QMetaObject>
#include <QtCore/QMetaProperty>
#include <QtCore/QObject>
#include <QtCore/QVariant>

#include <memory>
#include <string>
#include <vector>

using dso_test::counter;

namespace
{
struct tally : qt::object<tally, counter>
{
  [[= qt::prop{}, = qt::depends<^^counter::value>]] int twice() const
  {
    return 2 * value;
  }
};
struct top : qt::object<top, dso_test::middle>
{
  using ground = dso_test::ground;

  [[= qt::prop{}]] int depth = 2;
  [[= qt::prop{}, = qt::depends<^^depth, ^^ground::range>]] int volume() const
  {
    return depth * range() * width();
  }
  [[= qt::prop{.compare = true}, = qt::depends<^^ground::level, ^^ground::quiet>]] bool high() const
  {
    return level + quiet > 5;
  }
  [[= qt::prop{}, = qt::depends<^^ground::gauge, ^^ground::refused>]] int filled() const
  {
    return gauge + refused;
  }
};
struct [[= qt::publish]] stamped : dso_test::reading
{
  [[= qt::prop{}]] int stamp = 2;
};
struct gadget_stamped : qt::gadget<gadget_stamped, dso_test::reading>
{
  [[= qt::prop{}]] int stamp = 2;
};
struct [[= qt::publish]] placed : dso_test::mark
{
  [[= qt::prop{}]] int stamp = 2;
};
struct gadget_placed : qt::gadget<gadget_placed, dso_test::mark>
{
  [[= qt::prop{}]] int stamp = 2;
};

template <typename T> void check_inherited(const QMetaObject* base, const char* name)
{
  const QMetaObject& mo = qt::meta_object_of<T>();
  CHECK(mo.superClass() == base);
  CHECK(QMetaType::fromType<T>().metaObject() == &mo);
  T value;
  CHECK(mo.property(mo.indexOfProperty(name)).writeOnGadget(&value, 9));
  CHECK(mo.property(mo.indexOfProperty(name)).readOnGadget(&value).toInt() == 9);
  CHECK(mo.property(mo.indexOfProperty("stamp")).readOnGadget(&value).toInt() == 2);
}
}

TEST_CASE("a published class of a shared library serves as a base in the program")
{
  check_inherited<stamped>(dso_test::reading_metaobject(), "level");
  check_inherited<gadget_stamped>(dso_test::reading_metaobject(), "level");
  check_inherited<placed>(dso_test::mark_metaobject(), "place");
  check_inherited<gadget_placed>(dso_test::mark_metaobject(), "place");

  placed p;
  p.place = 6;
  CHECK(dso_test::place_seen_by_library(QVariant::fromValue(p)) == 6);
}

TEST_CASE("an object crosses a shared library boundary and keeps its class")
{
  const std::unique_ptr<QObject> made{dso_test::make_counter()};

  CHECK(qobject_cast<counter*>(made.get()) != nullptr);
  CHECK(made->metaObject() == &counter::staticMetaObject);

  counter local;
  CHECK(dso_test::library_casts(&local));
}

TEST_CASE("signals emitted by a shared library reach the program")
{
  const std::unique_ptr<QObject> made{dso_test::make_counter()};
  auto* const                    shared = static_cast<counter*>(made.get());

  int bumped = 0;
  int value  = 0;
  int named  = 0;
  REQUIRE(QObject::connect(shared, &counter::bumped, [&bumped](int n) { bumped = n; }));
  REQUIRE(QObject::connect(shared, &counter::value, [&value](int n) { value = n; }));
  REQUIRE(QObject::connect(
      shared, &counter::propertyChanged<"value">, [&named](int n) { named = n; }));

  dso_test::bump_from_library(shared);
  CHECK(bumped == 10);
  CHECK(value == 1);
  CHECK(named == 1);

  REQUIRE(QMetaObject::invokeMethod(shared, "bump"));
  CHECK(value == 2);

  shared->set(shared->value, 7);
  CHECK(value == 7);
}

TEST_CASE("a class of the program follows a property that the library writes")
{
  tally t;
  int   twice = 0;
  int   told  = 0;
  REQUIRE(QObject::connect(&t,
                           &tally::propertyChanged<"twice">,
                           [&](int value)
                           {
                             twice = value;
                             ++told;
                           }));
  dso_test::bump_from_library(&t);
  CHECK(twice == 2);
  CHECK(told == 1);
  t.set(t.value, 4);
  CHECK(twice == 8);
  CHECK(told == 2);
}

TEST_CASE("a class above a moc class follows the library, and compares what the library writes")
{
  using dso_test::ground;
  top               t;
  dso_test::middle& m = t;
  std::string       trace;
  const auto        note = [&trace](char what)
  { return [&trace, what](int value) { trace += what + std::to_string(value) + ' '; }; };
  REQUIRE(QObject::connect(&t, &ground::level, note('L')));
  REQUIRE(QObject::connect(&t, &ground::propertyChanged<"range">, note('R')));
  REQUIRE(QObject::connect(&t, &dso_test::middle::widthChanged, note('W')));
  REQUIRE(QObject::connect(&t, &top::propertyChanged<"volume">, note('V')));
  REQUIRE(QObject::connect(&t, &top::propertyChanged<"high">, note('H')));
  const auto told = [&trace](auto&& write)
  {
    trace.clear();
    write();
    return trace;
  };

  CHECK(told([&] { m.raise(3); }) == "L3 R30 V60 ");
  CHECK(told([&] { m.both(4, 2); }) == "L4 R40 V80 H1 ");
  CHECK(told([&] { m.both(5, 2); }) == "L5 R50 V100 ");
  CHECK(told([&] { m.tell(); }) == "H1 ");
  CHECK(told([&] { m.setWidth(2); }) == "W2 ");
  CHECK(told([&] { t.set(t.level, 1); }) == "L1 R10 V40 H0 ");
  CHECK(told([&] { t.set(t.depth, 1); }) == "V20 ");
  CHECK(told([&] { m.QObject::setProperty("level", 9); }) == "L9 R90 V180 H1 ");
}

TEST_CASE("a class of the program is told again when a setter of the library puts its value back")
{
  top              t;
  std::vector<int> filled;
  REQUIRE(QObject::connect(
      &t, &top::propertyChanged<"filled">, [&filled](int value) { filled.push_back(value); }));
  t.fill(90);
  CHECK(filled == std::vector{91, 1});
  t.set(t.gauge, 90);
  CHECK(filled == std::vector{91, 1, 92, 2});
}

TEST_CASE("a write and a setter on two sides of the boundary know what the other told")
{
  using dso_test::ground;
  ground           g;
  std::vector<int> sum;
  std::vector<int> kept;
  REQUIRE(QObject::connect(
      &g, &ground::propertyChanged<"sum">, [&sum](int value) { sum.push_back(value); }));
  REQUIRE(QObject::connect(&g, &ground::kept, [&kept](int value) { kept.push_back(value); }));
  g.fill(90);
  CHECK(sum == std::vector{91, 1});
  g.set(g.gauge, 90);
  CHECK(sum == std::vector{91, 1, 92, 2});
  g.QObject::setProperty("gauge", 90);
  CHECK(sum == std::vector{91, 1, 92, 2, 93, 3});
  g.keep(5);
  CHECK(kept == std::vector{5});
  g.set(g.kept, 6);
  CHECK(kept == std::vector{5, 6});
  g.QObject::setProperty("kept", 7);
  CHECK(kept == std::vector{5, 6, 7});
}

TEST_CASE("an adopted struct crosses the boundary in a QVariant, both ways")
{
  const QVariant made = dso_test::make_reading(4);
  CHECK(made.metaType() == QMetaType::fromType<dso_test::reading>());
  CHECK(made.value<dso_test::reading>().level == 4);

  const QMetaObject* mo = made.metaType().metaObject();
  REQUIRE(mo != nullptr);
  CHECK(mo == &qt::meta_object_of<dso_test::reading>());
  CHECK(mo == dso_test::reading_metaobject());
  CHECK(mo->property(mo->indexOfProperty("level")).readOnGadget(made.constData()).toInt() == 4);

  const QVariant boxed = QVariant::fromValue(dso_test::reading{7});
  CHECK(dso_test::level_seen_by_library(boxed) == 7);
}
