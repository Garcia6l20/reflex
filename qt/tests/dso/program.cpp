#include <dso/shared.hpp>

#include <doctest/doctest.h>

#include <QtCore/QMetaObject>
#include <QtCore/QMetaProperty>
#include <QtCore/QObject>
#include <QtCore/QVariant>

#include <memory>

using dso_test::counter;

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
