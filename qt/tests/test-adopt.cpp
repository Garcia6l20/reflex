#include <doctest/doctest.h>

#include <reflex/qt.hpp>
#include <reflex/qt/debug.hpp>

#include <QtCore/QMetaMethod>
#include <QtCore/QMetaProperty>
#include <QtCore/QMetaType>
#include <QtCore/QVariant>

#include <string>
#include <type_traits>

namespace qt  = reflex::qt;
namespace qtd = reflex::qt::detail;

namespace adopt_test
{
struct point
{
  [[= qt::prop{}]] int x = 0;
  [[= qt::prop{}]] int y = 0;

  [[= qt::invocable]] int norm2() const
  {
    return x * x + y * y;
  }

  [[= qt::slot]] void scale(int by)
  {
    x *= by;
    y *= by;
  }
};

struct twin : qt::gadget<twin>
{
  [[= qt::prop{}]] int x = 0;
  [[= qt::prop{}]] int y = 0;

  [[= qt::invocable]] int norm2() const
  {
    return x * x + y * y;
  }

  [[= qt::slot]] void scale(int by)
  {
    x *= by;
    y *= by;
  }
};

struct plain
{
  int x = 0;
};

template <typename A, typename B> struct duo
{
  [[= qt::prop{}]] A first{};
  [[= qt::prop{}]] B second{};
};

struct [[= qt::publish]] annotated
{
  [[= qt::prop{}]] int x = 0;
  [[= qt::prop{}]] int y = 0;

  [[= qt::invocable]] int norm2() const
  {
    return x * x + y * y;
  }

  [[= qt::slot]] void scale(int by)
  {
    x *= by;
    y *= by;
  }
};

struct inheriting : annotated
{
};

template <typename T> struct [[= qt::publish]] box
{
  [[= qt::prop{}]] T value{};

  [[= qt::invocable]] T doubled() const
  {
    return value + value;
  }
};

struct [[= qt::publish]] both_ways
{
  [[= qt::prop{}]] int x = 0;
};

struct [[= qt::publish]] redundant : qt::gadget<redundant>
{
};

struct [[= qt::publish]] redundant_object : qt::object<redundant_object>
{
};

struct inherited_object : qt::object<inherited_object>
{
  [[= qt::prop{}]] int a = 0;
};

struct [[= qt::publish]] over_object : inherited_object
{
  [[= qt::prop{}]] int b = 0;
};

struct [[= qt::publish]] over_gadget : twin
{
  [[= qt::prop{}]] int b = 0;
};

struct unmarked_over_gadget : twin
{
};

struct [[= qt::publish]] over_wrapper : qt::gadget<twin>
{
};

struct [[= qt::publish]] over_object_wrapper : qt::object<inherited_object>
{
};

struct [[= qt::publish]] over_qobject : QObject
{
  [[= qt::prop{}]] int b = 0;
};

struct signalling
{
  qtd::signal_decl<signalling, int> beeped{nullptr};
};
}

consteval
{
  qt::make_gadget(^^adopt_test::point);
  qt::make_gadget(^^adopt_test::duo<int, unsigned>);
  qt::make_gadget(^^adopt_test::both_ways);
}

using namespace adopt_test;

namespace adopt_test
{
struct marked_late
{
  int x = 0;
};
}

static_assert(not qt::adopted<marked_late>);

consteval
{
  qt::make_gadget(^^adopt_test::marked_late);
}

static_assert(not qt::adopted<marked_late>, "a mark after the first query is lost");
static_assert(qt::adopted<point>);

TEST_CASE("an adopted struct and a CRTP twin publish the same tables")
{
  const QMetaObject& adopted = qt::meta_object_of<point>();
  const QMetaObject& crtp    = twin::staticMetaObject;

  REQUIRE(adopted.propertyCount() == crtp.propertyCount());
  for(int i = 0; i < adopted.propertyCount(); ++i)
  {
    CHECK(std::string{adopted.property(i).name()} == std::string{crtp.property(i).name()});
    CHECK(std::string{adopted.property(i).typeName()} == std::string{crtp.property(i).typeName()});
  }

  REQUIRE(adopted.methodCount() == crtp.methodCount());
  for(int i = 0; i < adopted.methodCount(); ++i)
  {
    CHECK(adopted.method(i).methodSignature() == crtp.method(i).methodSignature());
    CHECK(adopted.method(i).methodType() == crtp.method(i).methodType());
  }

  CHECK(std::string{adopted.className()} == "adopt_test::point");
  CHECK(std::string{crtp.className()} == "adopt_test::twin");
}

TEST_CASE("an annotated struct and a CRTP twin publish the same tables")
{
  const QMetaObject& marked = qt::meta_object_of<annotated>();
  const QMetaObject& crtp   = twin::staticMetaObject;

  CHECK(std::string{marked.className()} == "adopt_test::annotated");

  REQUIRE(marked.propertyCount() == crtp.propertyCount());
  for(int i = 0; i < marked.propertyCount(); ++i)
  {
    CHECK(std::string{marked.property(i).name()} == std::string{crtp.property(i).name()});
    CHECK(std::string{marked.property(i).typeName()} == std::string{crtp.property(i).typeName()});
  }

  REQUIRE(marked.methodCount() == crtp.methodCount());
  for(int i = 0; i < marked.methodCount(); ++i)
  {
    CHECK(marked.method(i).methodSignature() == crtp.method(i).methodSignature());
    CHECK(marked.method(i).methodType() == crtp.method(i).methodType());
  }
}

TEST_CASE("an annotated struct and an annotated template are gadgets to Qt")
{
  const QMetaType type = QMetaType::fromType<annotated>();
  CHECK(type.flags().testFlag(QMetaType::IsGadget));
  CHECK(type.metaObject() == &qt::meta_object_of<annotated>());
  const int type_id = type.id();
  CHECK(QMetaType::fromName("adopt_test::annotated").id() == type_id);

  const QMetaType boxed = QMetaType::fromType<box<unsigned>>();
  CHECK(boxed.flags().testFlag(QMetaType::IsGadget));
  CHECK(std::string{boxed.name()} == "adopt_test::box<uint>");
  const int boxed_id = boxed.id();
  CHECK(QMetaType::fromName(boxed.name()).id() == boxed_id);

  const QMetaObject& mo = qt::meta_object_of<box<int>>();
  box<int>           b{4};
  int                doubled = 0;
  REQUIRE(mo.method(mo.indexOfMethod("doubled()")).invokeOnGadget(&b, qReturnArg(doubled)));
  CHECK(doubled == 8);
  REQUIRE(mo.property(mo.indexOfProperty("value")).writeOnGadget(&b, 9));
  CHECK(b.value == 9);
}

TEST_CASE("the annotation publishes the class it is written on and no other")
{
  static_assert(qt::adopted<annotated>);
  static_assert(qt::adopted<box<int>>);
  static_assert(qt::adopted<both_ways>);
  static_assert(not qt::adopted<inheriting>);
  static_assert(not qt::adopted<const annotated>);
  static_assert(qt::is_adopted(^^annotated));
  static_assert(not qt::is_adopted(^^inheriting));

  CHECK(QMetaType::fromType<both_ways>().flags().testFlag(QMetaType::IsGadget));
  CHECK(not QMetaType::fromType<inheriting>().flags().testFlag(QMetaType::IsGadget));
}

TEST_CASE("the annotation on a class a base already decides for is rejected")
{
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH(
        "adopt_test::redundant derives reflex::qt::gadget or reflex::qt::object and is published "
        "already; drop qt::publish",
        qtd::is_annotated_gadget(^^redundant));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "adopt_test::redundant_object derives reflex::qt::gadget or reflex::qt::object and is "
        "published already; drop qt::publish",
        qtd::published_enums<redundant_object>());
    REFLEX_CONSTEVAL_THROWS_WITH(
        "derive reflex::qt::object<adopt_test::over_object, adopt_test::inherited_object> instead",
        qtd::published_enums<over_object>());
    REFLEX_CONSTEVAL_THROWS_WITH(
        "adopt_test::over_gadget derives the gadget adopt_test::twin, which qt::publish cannot "
        "publish it over; derive reflex::qt::gadget<adopt_test::over_gadget, adopt_test::twin> "
        "instead",
        qtd::is_annotated_gadget(^^over_gadget));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "derive reflex::qt::gadget<adopt_test::over_wrapper, adopt_test::twin> instead",
        qtd::is_annotated_gadget(^^over_wrapper));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "derive reflex::qt::object<adopt_test::over_object_wrapper, "
        "adopt_test::inherited_object> instead",
        qtd::is_annotated_gadget(^^over_object_wrapper));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "adopt_test::over_qobject derives the QObject class QObject, which qt::publish cannot "
        "publish it over; derive reflex::qt::object<adopt_test::over_qobject, QObject> instead",
        qtd::is_annotated_gadget(^^over_qobject));
  }
}

TEST_CASE("an adopted struct stays an aggregate the caller braces flat")
{
  const point p{3, 4};
  const twin  t{{}, 3, 4};

  CHECK(p.norm2() == t.norm2());
  CHECK(std::is_aggregate_v<point>);
  CHECK(sizeof(point) == 2 * sizeof(int));
}

TEST_CASE("a property of an adopted struct is read and written through its metaobject")
{
  const QMetaObject& mo = qt::meta_object_of<point>();
  point              p{3, 4};

  const int index = mo.indexOfProperty("x");
  REQUIRE(index >= 0);
  CHECK(mo.property(index).readOnGadget(&p).toInt() == 3);
  REQUIRE(mo.property(index).writeOnGadget(&p, 7));
  CHECK(p.x == 7);
}

TEST_CASE("a method of an adopted struct is invoked through its metaobject")
{
  const QMetaObject& mo = qt::meta_object_of<point>();
  point              p{3, 4};

  int result = 0;
  REQUIRE(mo.method(mo.indexOfMethod("norm2()")).invokeOnGadget(&p, qReturnArg(result)));
  CHECK(result == 25);

  REQUIRE(mo.method(mo.indexOfMethod("scale(int)")).invokeOnGadget(&p, Q_ARG(int, 2)));
  CHECK(p.x == 6);
  CHECK(p.y == 8);
}

TEST_CASE("Qt sees an adopted struct as a gadget carrying its metaobject")
{
  const QMetaType type = QMetaType::fromType<point>();

  CHECK(type.flags().testFlag(QMetaType::IsGadget));
  CHECK(type.metaObject() == &qt::meta_object_of<point>());
  CHECK(std::string{type.name()} == "adopt_test::point");

  CHECK(QMetaType::fromType<twin>().flags().testFlag(QMetaType::IsGadget));
  CHECK(not QMetaType::fromType<plain>().flags().testFlag(QMetaType::IsGadget));
}

TEST_CASE("an adopted type registers under the name Qt looks it up by")
{
  const QMetaType pair = QMetaType::fromType<duo<int, unsigned>>();
  CHECK(std::string{pair.name()} == "adopt_test::duo<int,uint>");
  const int pair_id = pair.id();
  CHECK(pair_id >= QMetaType::User);
  CHECK(QMetaType::fromName(pair.name()).id() == pair_id);

  const QMetaType plain_name = QMetaType::fromType<point>();
  const int       point_id   = plain_name.id();
  CHECK(QMetaType::fromName("adopt_test::point").id() == point_id);
}

TEST_CASE("an adopted struct crosses a QVariant unchanged")
{
  const QVariant v = QVariant::fromValue(point{3, 4});

  REQUIRE(v.metaType() == QMetaType::fromType<point>());
  CHECK(std::string{v.metaType().name()} == "adopt_test::point");
  CHECK(v.value<point>().norm2() == 25);
}

TEST_CASE("the mark answers both the type query and the reflection query")
{
  CHECK(qt::adopted<point>);
  CHECK(not qt::adopted<twin>);
  CHECK(not qt::adopted<plain>);

  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(qt::is_adopted(^^point));
  }

  static_assert(qt::is_adopted(^^point));
  static_assert(not qt::is_adopted(^^twin));
  static_assert(not qt::is_adopted(^^plain));
  static_assert(not qt::is_adopted(^^int));
}

TEST_CASE("adopting something that is already a reflex.qt class is rejected")
{
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH("is published already; drop make_gadget",
                                 qt::make_gadget(^^twin));
    REFLEX_CONSTEVAL_THROWS_WITH("derives the gadget adopt_test::twin, which make_gadget cannot",
                                 qt::make_gadget(^^unmarked_over_gadget));
    REFLEX_CONSTEVAL_THROWS_WITH("is not a complete class type", qt::make_gadget(^^int));
  }
}

TEST_CASE("a signal on an adopted struct hits the gadget diagnostic")
{
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH("has no QMetaObject::activate to emit it",
                                 qtd::validate_gadget_members(^^adopt_test::signalling));
  }
}

TEST_CASE("describe reads an adopted struct the way it reads a gadget")
{
  const std::string text = qt::describe(qt::meta_object_of<point>());

  CHECK(text.contains("class adopt_test::point"));
  CHECK(text.contains("property    x : int"));
  CHECK(text.contains("method      norm2()"));
  CHECK(text.contains("slot        scale(int)"));
}
