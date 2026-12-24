#include <doctest/doctest.h>

#include <reflex/const_check.hpp>
#include <reflex/qt.hpp>

#include <QtCore/QMetaProperty>
#include <QtCore/QString>
#include <QtCore/QVariant>

#include <string_view>
#include <type_traits>

namespace qt  = reflex::qt;
namespace qtd = reflex::qt::detail;

namespace gadget_inherit
{
struct shape : qt::gadget<shape>
{
  enum class Fill
  {
    Empty,
    Full
  };

  [[= qt::prop{}]] int  x    = 1;
  [[= qt::prop{}]] Fill fill = Fill::Empty;

  [[= qt::invocable]] int twice() const
  {
    return 2 * x;
  }
};

struct circle : qt::gadget<circle, shape>
{
  [[= qt::prop{}]] int radius = 2;
};

struct ball : qt::gadget<ball, circle>
{
  [[= qt::prop{}]] int z = 3;
};

struct [[= qt::publish]] plain
{
  [[= qt::prop{}]] int x = 5;
};

struct over_plain : qt::gadget<over_plain, plain>
{
  [[= qt::prop{}]] int radius = 6;
};

/** @brief accessors, a listener and a private member the base opens to reflex alone */
class guarded : public qt::gadget<guarded>
{
  friend qt::access<guarded>;

  [[= qt::prop{}]] int level = 1;

  [[= qt::setter<^^level>]] void setLevel(int value)
  {
    level = value > 10 ? 10 : value;
  }
  [[= qt::resetter<^^level>]] void clear()
  {
    level = 0;
  }
  [[= qt::listener<^^level>]] void onLevel()
  {
    ++heard;
  }

public:
  int heard = 0;
};

struct over_guarded : qt::gadget<over_guarded, guarded>
{
  [[= qt::prop{}]] int own = 0;
};

struct built : qt::gadget<built>
{
  explicit built(int value) : side(value)
  {}

  [[= qt::prop{}]] int side;
};

struct rebuilt : qt::gadget<rebuilt, built>
{
  rebuilt() : gadget{built(7)}
  {}

  [[= qt::prop{}]] int extra = 0;
};

template <typename T> struct cell : qt::gadget<cell<T>, shape>
{
  [[= qt::prop{}]] T held{};
};

struct named_cell : qt::gadget<named_cell, cell<int>>
{
  [[= qt::prop{}]] int tag = 0;
};

struct virtual_shape : qt::gadget<virtual_shape>
{
  virtual ~virtual_shape() = default;

  [[= qt::prop{}]] int x = 1;
};

struct virtual_circle : qt::gadget<virtual_circle, virtual_shape>
{
  virtual int area() const
  {
    return radius * radius;
  }

  [[= qt::prop{}]] int radius = 2;
};

struct level_one : qt::object<level_one>
{
  [[= qt::prop{}]] int a = 0;
};
struct level_two : qt::object<level_two, level_one>
{
  [[= qt::prop{}]] int b = 0;
};
struct level_three : qt::object<level_three, level_two>
{
  [[= qt::prop{}]] int c = 0;
};
struct bare_object : QObject
{
  int a = 0;
  int b = 0;
  int c = 0;
};

/** @brief a published struct as a second base emits nothing, so its name is free */
struct beside_plain : qt::object<beside_plain>, plain
{
  signal<int> xChanged{this};
};

namespace bad
{
struct unpublished
{
  int x = 0;
};
struct over_unpublished : qt::gadget<over_unpublished, unpublished>
{};

struct unnamed : shape
{};
struct over_unnamed : qt::gadget<over_unnamed, unnamed>
{};

struct over_object : qt::gadget<over_object, level_one>
{};
struct over_qobject : qt::gadget<over_qobject, QObject>
{};

struct with_virtual final : qt::gadget<with_virtual, shape>
{
  virtual int area() const
  {
    return 0;
  }
};

struct extra
{
  int payload = 0;
};
struct with_virtual_base : qt::gadget<with_virtual_base, shape>, virtual extra
{};
struct through_virtual : virtual qt::gadget<through_virtual, shape>
{};
struct second_base : extra, qt::gadget<second_base, shape>
{};
}
}

using namespace gadget_inherit;

static_assert(std::is_aggregate_v<shape> and std::is_aggregate_v<ball>);
static_assert(sizeof(shape) == 2 * sizeof(int));
static_assert(sizeof(circle) == 3 * sizeof(int));
static_assert(sizeof(ball) == 4 * sizeof(int));
static_assert(sizeof(level_three) == sizeof(bare_object));

TEST_CASE("a gadget extending a gadget links its metaobject")
{
  const QMetaObject& mo = ball::staticMetaObject;

  CHECK(std::string_view{mo.className()} == "gadget_inherit::ball");
  CHECK(mo.superClass() == &circle::staticMetaObject);
  CHECK(circle::staticMetaObject.superClass() == &shape::staticMetaObject);
  CHECK(shape::staticMetaObject.superClass() == nullptr);

  CHECK(mo.propertyOffset() == 3);
  CHECK(mo.propertyCount() == 4);
  CHECK(mo.indexOfProperty("x") == 0);
  CHECK(mo.indexOfProperty("radius") == 2);
  CHECK(mo.indexOfProperty("z") == 3);
  CHECK(mo.inherits(&shape::staticMetaObject));
}

TEST_CASE("a derived gadget stays an aggregate, two brace levels per base")
{
  ball b{{{{{{}, 10, shape::Fill::Full}}, 20}}, 30};
  CHECK(b.x == 10);
  CHECK(b.radius == 20);
  CHECK(b.z == 30);
}

TEST_CASE("an inherited property is read and written through the derived gadget")
{
  ball b;

  b.set(b.x, 11);
  b.set(b.radius, 12);
  b.set(b.z, 13);
  CHECK(b.x == 11);
  CHECK(b.radius == 12);
  CHECK(b.z == 13);

  b.setProperty<"x">(21);
  b.setProperty<"radius">(22);
  CHECK(b.property<"x">() == 21);
  CHECK(b.property<"radius">() == 22);

  const QMetaObject& mo = ball::staticMetaObject;
  CHECK(mo.property(mo.indexOfProperty("x")).writeOnGadget(&b, 31));
  CHECK(mo.property(mo.indexOfProperty("z")).writeOnGadget(&b, 33));
  CHECK(b.x == 31);
  CHECK(mo.property(mo.indexOfProperty("x")).readOnGadget(&b).toInt() == 31);
  CHECK(mo.property(mo.indexOfProperty("z")).readOnGadget(&b).toInt() == 33);

  const auto fill = mo.property(mo.indexOfProperty("fill"));
  CHECK(fill.isEnumType());
  CHECK(fill.writeOnGadget(&b, "Full"));
  CHECK(b.fill == shape::Fill::Full);

  int result = 0;
  CHECK(mo.method(mo.indexOfMethod("twice()"))
            .invokeOnGadget(&b, Q_RETURN_ARG(int, result)));
  CHECK(result == 62);
}

TEST_CASE("a private inherited property keeps its accessors")
{
  over_guarded g;

  g.setProperty<"level">(50);
  CHECK(g.property<"level">() == 10);
  CHECK(g.heard == 1);
  g.resetProperty<"level">();
  CHECK(g.property<"level">() == 0);
  CHECK(g.heard == 2);

  const QMetaObject& mo    = over_guarded::staticMetaObject;
  const auto         level = mo.property(mo.indexOfProperty("level"));
  CHECK(level.writeOnGadget(&g, 4));
  CHECK(level.readOnGadget(&g).toInt() == 4);
  CHECK(level.resetOnGadget(&g));
  CHECK(level.readOnGadget(&g).toInt() == 0);
}

TEST_CASE("a published struct serves as the base of a gadget")
{
  const QMetaObject& mo = over_plain::staticMetaObject;
  CHECK(mo.superClass() == &qt::meta_object_of<plain>());
  CHECK(mo.propertyCount() == 2);

  over_plain o;
  o.set(o.x, 50);
  CHECK(o.x == 50);
  CHECK(o.radius == 6);
  o.setProperty<"x">(51);
  CHECK(o.property<"x">() == 51);
  CHECK(mo.property(0).readOnGadget(&o).toInt() == 51);
  CHECK(QMetaType::fromType<over_plain>().metaObject() == &mo);
  CHECK(QMetaType::fromType<over_plain*>().metaObject() == &mo);
}

TEST_CASE("a base without a default constructor is built by the derived one")
{
  const rebuilt r;
  CHECK(r.side == 7);
  CHECK(rebuilt::staticMetaObject.property(0).readOnGadget(&r).toInt() == 7);
}

TEST_CASE("a class template extends a gadget and is extended")
{
  CHECK(cell<int>::staticMetaObject.superClass() == &shape::staticMetaObject);
  CHECK(named_cell::staticMetaObject.superClass() == &cell<int>::staticMetaObject);

  named_cell c;
  c.set(c.held, 4);
  c.set(c.x, 5);
  c.setProperty<"held">(c.property<"held">() + 1);
  CHECK(c.held == 5);
  CHECK(c.x == 5);
  CHECK(named_cell::staticMetaObject.propertyCount() == 4);
}

TEST_CASE("a base with a virtual function shares its address with the derived gadget")
{
  virtual_circle     c;
  const QMetaObject& mo = virtual_circle::staticMetaObject;
  CHECK(mo.property(0).readOnGadget(&c).toInt() == 1);
  CHECK(mo.property(1).readOnGadget(&c).toInt() == 2);
}

TEST_CASE("a QVariant converts a derived gadget to its base by slicing")
{
  ball b;
  b.x      = 8;
  b.radius = 9;

  const QVariant v = QVariant::fromValue(b);
  CHECK(v.metaType().metaObject() == &ball::staticMetaObject);
  CHECK(v.metaType().flags().testFlag(QMetaType::IsGadget));
  CHECK(QMetaType::fromType<ball*>().metaObject() == &ball::staticMetaObject);
  REQUIRE(v.canConvert<shape>());
  CHECK(v.value<shape>().x == 8);
  CHECK(v.value<circle>().radius == 9);
}

TEST_CASE("a published struct beside an object leaves the name of its signal free")
{
  beside_plain w;
  int          seen = 0;
  QObject::connect(&w, &beside_plain::xChanged, [&seen](int value) { seen = value; });
  w.xChanged(3);
  CHECK(seen == 3);
}

TEST_CASE("a gadget that cannot extend its base is rejected by name")
{
  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_gadget_base(^^shape));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_gadget_base(^^ball));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_gadget_base(^^over_plain));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_gadget_base(^^virtual_circle));

    REFLEX_CONSTEVAL_THROWS_WITH(
        "extends gadget_inherit::bad::unpublished, which is not published; derive "
        "gadget_inherit::bad::unpublished from "
        "reflex::qt::gadget<gadget_inherit::bad::unpublished>, or annotate it with qt::publish",
        qtd::validate_gadget_base(^^bad::over_unpublished));
    REFLEX_CONSTEVAL_THROWS_WITH("extends gadget_inherit::bad::unnamed, which is not published",
                                 qtd::validate_gadget_base(^^bad::over_unnamed));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "extends the QObject class gadget_inherit::level_one; derive "
        "reflex::qt::object<gadget_inherit::bad::over_object, gadget_inherit::level_one> instead",
        qtd::validate_gadget_base(^^bad::over_object));
    REFLEX_CONSTEVAL_THROWS_WITH("extends the QObject class QObject",
                                 qtd::validate_gadget_base(^^bad::over_qobject));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the gadget gadget_inherit::bad::with_virtual does not start with its base "
        "gadget_inherit::shape",
        qtd::validate_gadget_base(^^bad::with_virtual));
    REFLEX_CONSTEVAL_THROWS_WITH("does not start with its base",
                                 qtd::validate_gadget_base(^^bad::with_virtual_base));
    REFLEX_CONSTEVAL_THROWS_WITH("does not start with its base",
                                 qtd::validate_gadget_base(^^bad::through_virtual));
    REFLEX_CONSTEVAL_THROWS_WITH("does not start with its base",
                                 qtd::validate_gadget_base(^^bad::second_base));
  }
}
