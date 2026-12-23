#include "moc-shapes.hpp"

#include <doctest/doctest.h>

#include <reflex/const_check.hpp>
#include <reflex/qt.hpp>

#include <QtCore/QMetaType>
#include <QtCore/QVariant>

#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

/// Nothing in this file may name `staticMetaObject` before the metatype cases
/// below: the cycle they guard against only fires when the metatype entry point
/// is the first thing in the translation unit to instantiate it.

namespace qt = reflex::qt;

namespace metatype_test
{
struct boxed : qt::gadget<boxed>
{
  [[= qt::prop{}]] int x = 0;
};

struct registered : qt::gadget<registered>
{
  [[= qt::prop{}]] int x = 0;
};

struct typed : qt::gadget<typed>
{
  [[= qt::prop{}]] int x = 0;
};

namespace inner
{
struct deep : qt::gadget<deep>
{
  [[= qt::prop{}]] int x = 0;
};
}

struct host
{
  struct nested : qt::gadget<nested>
  {
    [[= qt::prop{}]] int x = 0;
  };
};

struct base : qt::gadget<base>
{
  [[= qt::prop{}]] int x = 0;
};

struct derived : base
{
  [[= qt::prop{}]] int y = 0;
};

template <typename T, typename U = int> struct defaulted_args
{
};

template <typename T, int N> struct sized
{
  template <typename U> struct part
  {
  };
};

template <typename T> struct boxes
{
};

template <char C> struct lettered
{
};

enum class shade
{
  dark,
  light
};

struct painted : qt::gadget<painted>
{
  [[= qt::prop{}]] int x = 0;
};
}

namespace qtd = reflex::qt::detail;

static_assert(qtd::normalized_type_name(^^const char*) == "const char*");
static_assert(qtd::normalized_type_name(^^const char* const*) == "const char*const*");
static_assert(qtd::normalized_type_name(^^const QString&) == "QString");
static_assert(qtd::normalized_type_name(^^long double) == "long double");
static_assert(qtd::normalized_type_name(^^QList<unsigned long long>) == "QList<qulonglong>");
static_assert(qtd::normalized_type_name(^^QHash<QString, QVariant>) == "QVariantHash");
static_assert(qtd::normalized_type_name(^^QList<Qt::Alignment>) == "QList<Qt::Alignment>");
static_assert(qtd::normalized_type_name(^^std::map<int, unsigned>) == "std::map<int,uint>");
static_assert(qtd::normalized_type_name(^^std::function<void(unsigned, const QString&)>)
              == "std::function<void(uint,const QString&)>");
static_assert(qtd::normalized_type_name(^^metatype_test::defaulted_args<unsigned>)
              == "metatype_test::defaulted_args<uint>");
static_assert(qtd::normalized_type_name(^^metatype_test::defaulted_args<int, char>)
              == "metatype_test::defaulted_args<int,char>");
static_assert(qtd::normalized_type_name(^^metatype_test::sized<unsigned, 5>::part<const char*>)
              == "metatype_test::sized<uint,5>::part<const char*>");
static_assert(qtd::normalized_type_name(^^shape_box<unsigned>::part) == "shape_box<uint>::part");
static_assert(qtd::normalized_type_name(^^shape_box<unsigned>::mode) == "shape_box<uint>::mode");
static_assert(qtd::normalized_type_name(^^shape_box<unsigned>::bits) == "shape_box<uint>::bits");
static_assert(qtd::normalized_type_name(^^QList<shape_box<unsigned>::mode>)
              == "QList<shape_box<uint>::mode>");
static_assert(qtd::normalized_type_name(^^shape_of<QList>) == "shape_of<QList>");
static_assert(qtd::normalized_type_name(^^shape_of<metatype_test::boxes>)
              == "shape_of<metatype_test::boxes>");
static_assert(qtd::normalized_type_name(^^metatype_test::lettered<' '>)
              == "metatype_test::lettered<' '>");
static_assert(qtd::normalized_type_name(^^std::function<int(unsigned)>)
              == "std::function<int(uint)>");
static_assert(qtd::normalized_type_name(^^QList<metatype_test::shade>)
              == "QList<metatype_test::shade>");

TEST_CASE("a gadget boxes into a QVariant with no metaobject warm-up")
{
  metatype_test::boxed value;
  value.x = 7;

  const QVariant boxed = QVariant::fromValue(value);

  REQUIRE(boxed.isValid());
  CHECK(std::string_view{boxed.metaType().name()} == "metatype_test::boxed");
  CHECK(boxed.metaType().flags().testFlag(QMetaType::IsGadget));
  CHECK(boxed.value<metatype_test::boxed>().x == 7);
}

TEST_CASE("a gadget registers with no metaobject warm-up")
{
  const int id = qRegisterMetaType<metatype_test::registered>();

  CHECK(id != QMetaType::UnknownType);
  CHECK(QMetaType::fromName("metatype_test::registered").id() == id);
  CHECK(QMetaType{id}.flags().testFlag(QMetaType::IsGadget));
}

TEST_CASE("QMetaType::fromType answers with no metaobject warm-up")
{
  const QMetaType type = QMetaType::fromType<metatype_test::typed>();

  CHECK(std::string_view{type.name()} == "metatype_test::typed");
  CHECK(type.flags().testFlag(QMetaType::IsGadget));
}

TEST_CASE("the registered name is the qualified type name")
{
  const int deep_id   = qRegisterMetaType<metatype_test::inner::deep>();
  const int nested_id = qRegisterMetaType<metatype_test::host::nested>();

  CHECK(std::string_view{QMetaType{deep_id}.name()} == "metatype_test::inner::deep");
  CHECK(std::string_view{QMetaType{nested_id}.name()} == "metatype_test::host::nested");
  CHECK(QMetaType::fromName("metatype_test::inner::deep").id() == deep_id);
  CHECK(QMetaType::fromName("metatype_test::host::nested").id() == nested_id);
}

TEST_CASE("a gadget inheriting a gadget keeps its own metatype")
{
  const int derived_id = qRegisterMetaType<metatype_test::derived>();
  const int base_id    = qRegisterMetaType<metatype_test::base>();

  CHECK(derived_id != base_id);
  CHECK(std::string_view{QMetaType{derived_id}.name()} == "metatype_test::derived");
  CHECK(std::string_view{QMetaType{base_id}.name()} == "metatype_test::base");
  CHECK(QMetaType::fromName("metatype_test::base").id() == base_id);
}

TEST_CASE("a string the table does not hold is an error and not an index past its end")
{
  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(qtd::gadget_impl<metatype_test::painted>::strings::index_of("x"));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the string table of metatype_test::painted does not hold \"nope\"",
        qtd::gadget_impl<metatype_test::painted>::strings::index_of("nope"));
  }
}
