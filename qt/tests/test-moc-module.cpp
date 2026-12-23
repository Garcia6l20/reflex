#include <reflex/const_check.hpp>
#include <reflex/qt.hpp>
#include <reflex/qt/moc/export.hpp>
#include <reflex/qt/moc/module.hpp>

#include <doctest/doctest.h>

namespace moc = reflex::qt::moc;
namespace qt  = reflex::qt;

namespace shapes
{
struct dot : qt::gadget<dot>
{
  [[= qt::prop{}]] int x = 0;
};

struct line : qt::object<line>
{
  [[= qt::prop{}]] int length = 0;
};

struct [[= qt::publish]] annotated
{
  [[= qt::prop{}]] int w = 0;
};

struct helper
{
  int unrelated = 0;
};

using alias = dot;

struct box;

namespace inner
{
struct deep : qt::gadget<deep>
{
  [[= qt::prop{}]] int z = 0;
};
} // namespace inner
} // namespace shapes

struct hidden_property : qt::object<hidden_property>
{
private:
  [[= qt::prop{}]] int secret = 0;
};

namespace templated
{
template <typename T, int N> struct [[= qt::publish]] box
{
  [[= qt::prop{}]] T value{};
};

template <typename T> struct holder : qt::object<holder<T>>
{
  [[= qt::prop{}]] T held{};
};
} // namespace templated

REFLEX_QT_MODULE(template_types, m)
{
  m.expose<templated::box<unsigned, 4>>();
  m.expose<templated::holder<int>>();
}

struct unpublished_enums : qt::object<unpublished_enums>
{
  enum
  {
    buffer_size = 16
  };

  [[= qt::prop{}]] int shown = 0;

private:
  enum class state
  {
    idle,
    busy
  };

  using alignment = QFlags<Qt::AlignmentFlag>;
};

struct locked_enum : qt::object<locked_enum>
{
private:
  enum class [[= qt::publish]] state
  {
    idle,
    busy
  };
};

REFLEX_QT_MODULE(shape_types, m)
{
  m.expose<^^shapes>();
}

REFLEX_QT_MODULE(deep_types, m)
{
  m.expose<^^shapes::inner>();
  m.expose<shapes::line>();
}

REFLEX_QT_MODULE(nothing_types, m)
{
  (void)m;
}

TEST_CASE("a module body over a namespace exposes exactly its own reflex.qt classes")
{
  static constexpr auto exposed = moc::exposed_types<shape_types>;

  static_assert(exposed.size() == 3);
  static_assert(exposed[0] == ^^shapes::dot);
  static_assert(exposed[1] == ^^shapes::line);
  static_assert(exposed[2] == ^^shapes::annotated);
}

TEST_CASE("a nested namespace is reached by naming it, and the order is the body's")
{
  static constexpr auto exposed = moc::exposed_types<deep_types>;

  static_assert(exposed.size() == 2);
  static_assert(exposed[0] == ^^shapes::inner::deep);
  static_assert(exposed[1] == ^^shapes::line);
}

TEST_CASE("a class template instance enters the document under its own name")
{
  const auto document = moc::metatypes_of<template_types>();

  REQUIRE(document.size() == 1);
  REQUIRE(document.front().classes.size() == 2);

  auto const& box = document.front().classes.front();
  CHECK(box.className == "box<unsigned int, 4>");
  CHECK(box.qualifiedClassName == "templated::box<unsigned int, 4>");
  CHECK(box.gadget);
  REQUIRE(box.properties.size() == 1);
  CHECK(box.properties.front().type == "uint");

  CHECK(document.front().classes.back().className == "holder<int>");
}

TEST_CASE("an empty module body exposes nothing")
{
  static_assert(moc::exposed_types<nothing_types>.size() == 0);
}

TEST_CASE("exposing anything but a reachable reflex.qt class is rejected at compile time")
{
  consteval
  {
    moc::module_ m;
    REFLEX_CONSTEVAL_THROWS_WITH("int is not a reflex.qt class; a metatypes entry needs a type "
                                 "deriving reflex::qt::gadget<T> or reflex::qt::object<T>, or one "
                                 "published with reflex::qt::publish or "
                                 "reflex::qt::make_gadget",
                                 m.expose<int>());
    REFLEX_CONSTEVAL_THROWS_WITH("QObject is not a reflex.qt class; a metatypes entry needs a "
                                 "type deriving reflex::qt::gadget<T> or reflex::qt::object<T>, "
                                 "or one published with reflex::qt::publish or "
                                 "reflex::qt::make_gadget",
                                 m.expose<QObject>());
    REFLEX_CONSTEVAL_THROWS_WITH("shapes::helper is not a reflex.qt class; a metatypes entry "
                                 "needs a type deriving reflex::qt::gadget<T> or "
                                 "reflex::qt::object<T>, or one published with "
                                 "reflex::qt::publish or reflex::qt::make_gadget",
                                 m.expose<shapes::helper>());
    REFLEX_CONSTEVAL_THROWS_WITH("reflex.qt cannot reach hidden_property::secret: add 'friend "
                                 "reflex::qt::access<hidden_property>;' to hidden_property",
                                 m.expose<hidden_property>());
    REFLEX_CONSTEVAL_THROWS_WITH("reflex.qt cannot reach locked_enum::state: add 'friend "
                                 "reflex::qt::access<locked_enum>;' to locked_enum",
                                 m.expose<locked_enum>());
    REFLEX_CONSTEVAL_NOTHROW(m.expose<shapes::dot>());
    REFLEX_CONSTEVAL_NOTHROW(m.expose<unpublished_enums>());
  }
}

TEST_CASE("a module body drops a class it names twice")
{
  consteval
  {
    moc::module_ m;
    m.expose<shapes::dot>();
    m.expose<^^shapes>();
    REFLEX_META_CHECK(m.types.size() == 3, "expose should have deduplicated", ^^shapes);
  }
}
