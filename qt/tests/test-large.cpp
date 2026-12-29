#include <doctest/doctest.h>

#include <reflex/qt.hpp>

#include <QtCore/QMetaProperty>
#include <QtCore/QObject>

#include <vector>

namespace qt = reflex::qt;

/** @file
 *
 * Classes the size an ordinary application has. The build script lowers
 * `-fconstexpr-ops-limit` to half of GCC's default for this file, so a query
 * that grows with the class again stops the build here first.
 */

#define ONE_ANNOTATED(n)                                                                           \
  [[= qt::prop{}]] int p##n = 0;                                                                   \
  [[= qt::getter<^^p##n>]] int getP##n() const                                                     \
  {                                                                                                \
    return p##n;                                                                                   \
  }                                                                                                \
  [[= qt::setter<^^p##n>]] void setP##n(int value)                                                 \
  {                                                                                                \
    p##n = value;                                                                                  \
  }                                                                                                \
  void other##n(int) {}

#define ONE_STYLED(n)                                                                              \
  [[= qt::prop{}]] int p##n = 0;                                                                   \
  signal<int>          p##n##Changed{this};                                                        \
  int                  getP##n() const                                                             \
  {                                                                                                \
    return p##n;                                                                                   \
  }                                                                                                \
  void setP##n(int value)                                                                          \
  {                                                                                                \
    p##n = value;                                                                                  \
  }                                                                                                \
  void other##n(int) {}

#define ONE_PLAIN(n) [[= qt::prop{}]] int p##n = 0;

#define ONE_COMPUTED(n)                                                                            \
  [[= qt::prop{}]] int p##n() const                                                                \
  {                                                                                                \
    return m##n;                                                                                   \
  }                                                                                                \
  [[= qt::setter<^^p##n>]] void setP##n(int value)                                                 \
  {                                                                                                \
    m##n = value;                                                                                  \
  }                                                                                                \
  int m##n = 0;

#define ONE_CHAINED(n)                                                                             \
  [[= qt::prop{}]] int p##n = 0;                                                                   \
  [[= qt::prop{}, = qt::depends<^^p##n>]] int c##n() const                                         \
  {                                                                                                \
    return 2 * p##n;                                                                               \
  }

#define TEN(one, t)                                                                                \
  one(t##0) one(t##1) one(t##2) one(t##3) one(t##4) one(t##5) one(t##6) one(t##7) one(t##8)        \
      one(t##9)

struct annotated : qt::object<annotated>
{
  TEN(ONE_ANNOTATED, 1) TEN(ONE_ANNOTATED, 2) TEN(ONE_ANNOTATED, 3) TEN(ONE_ANNOTATED, 4)
};

struct[[= qt::naming::qt_style]] styled : qt::object<styled>
{
  TEN(ONE_STYLED, 1) TEN(ONE_STYLED, 2) TEN(ONE_STYLED, 3) TEN(ONE_STYLED, 4)
};

struct plain : qt::object<plain>
{
  TEN(ONE_PLAIN, 1) TEN(ONE_PLAIN, 2) TEN(ONE_PLAIN, 3) TEN(ONE_PLAIN, 4) TEN(ONE_PLAIN, 5)
  TEN(ONE_PLAIN, 6)
};

struct computed : qt::object<computed>
{
  TEN(ONE_COMPUTED, 1) TEN(ONE_COMPUTED, 2) TEN(ONE_COMPUTED, 3) TEN(ONE_COMPUTED, 4)
};

struct chained : qt::object<chained>
{
  TEN(ONE_CHAINED, 1) TEN(ONE_CHAINED, 2)

  [[= qt::prop{}, = qt::depends<^^c10, ^^c29>]] int l0() const
  {
    return c10() + c29();
  }
#define ONE_LINK(n, before)                                                                        \
  [[= qt::prop{}, = qt::depends<^^l##before>]] int l##n() const                                    \
  {                                                                                                \
    return l##before() + 1;                                                                        \
  }
  ONE_LINK(1, 0) ONE_LINK(2, 1) ONE_LINK(3, 2) ONE_LINK(4, 3) ONE_LINK(5, 4) ONE_LINK(6, 5)
  ONE_LINK(7, 6) ONE_LINK(8, 7) ONE_LINK(9, 8) ONE_LINK(10, 9)
};

struct wide : qt::object<wide>
{
  TEN(ONE_PLAIN, 1) TEN(ONE_PLAIN, 2) TEN(ONE_PLAIN, 3) TEN(ONE_PLAIN, 4) TEN(ONE_PLAIN, 5)
  TEN(ONE_PLAIN, 6) TEN(ONE_PLAIN, 7) TEN(ONE_PLAIN, 8) TEN(ONE_PLAIN, 9) TEN(ONE_PLAIN, 10)
  TEN(ONE_PLAIN, 11) TEN(ONE_PLAIN, 12) TEN(ONE_PLAIN, 13) TEN(ONE_PLAIN, 14) TEN(ONE_PLAIN, 15)
  TEN(ONE_PLAIN, 16)

  [[= qt::prop{}, = qt::depends<^^p10, ^^p169>]] int total() const
  {
    return p10 + p169;
  }
  [[= qt::prop{}, = qt::depends<^^total>]] int twice() const
  {
    return 2 * total();
  }

  void both(int first, int last)
  {
    change(p169, last, p10, first);
  }
};

template <typename T> static void check_last(int count, int T::*member)
{
  const QMetaObject& mo = T::staticMetaObject;
  CHECK(mo.propertyCount() - mo.propertyOffset() == count);
  CHECK(mo.methodCount() - mo.methodOffset() == count);

  T   object;
  int seen = 0;
  REQUIRE(QObject::connect(&object, member, [&seen](int value) { seen = value; }));
  object.set(object.*member, 7);
  CHECK(seen == 7);
}

TEST_CASE("forty properties with annotated accessors, next to forty other functions")
{
  check_last(40, &annotated::p49);
}

TEST_CASE("forty properties with accessors and signals found by name")
{
  check_last(40, &styled::p49);
}

TEST_CASE("sixty plain properties")
{
  check_last(60, &plain::p69);
}

TEST_CASE("a change among a hundred and sixty properties")
{
  wide             w;
  std::vector<int> told;
  const auto       hear = [&told](int value) { told.push_back(value); };
  QObject::connect(&w, &wide::propertyChanged<"twice">, hear);
  QObject::connect(&w, &wide::propertyChanged<"total">, hear);
  QObject::connect(&w, &wide::p10, hear);
  QObject::connect(&w, &wide::p11, hear);
  QObject::connect(&w, &wide::p169, hear);
  w.both(1, 2);
  CHECK(told == std::vector{2, 1, 3, 6});
  w.both(1, 3);
  CHECK(told == std::vector{2, 1, 3, 6, 3, 4, 8});
}

TEST_CASE("forty computed properties with setters")
{
  const QMetaObject& mo = computed::staticMetaObject;
  CHECK(mo.propertyCount() - mo.propertyOffset() == 40);
  CHECK(mo.methodCount() - mo.methodOffset() == 40);

  computed object;
  int      seen = 0;
  REQUIRE(QObject::connect(
      &object, &computed::propertyChanged<"p49">, [&seen](int value) { seen = value; }));
  object.setProperty<"p49">(7);
  CHECK(seen == 7);
}

TEST_CASE("forty properties and a chain of eleven through them")
{
  chained object;
  int     seen  = 0;
  int     count = 0;
  REQUIRE(QObject::connect(&object,
                           &chained::propertyChanged<"l10">,
                           [&](int value)
                           {
                             seen = value;
                             ++count;
                           }));
  object.set(object.p10, 3);
  CHECK(seen == 16);
  object.set(object.p29, 1);
  CHECK(seen == 18);
  CHECK(count == 2);
}
