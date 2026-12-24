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

inline int outside = 0;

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

  [[= qt::resetter<^^x>]] void clear()
  {
    x = -1;
  }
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

struct virtual_built : qt::gadget<virtual_built>
{
  explicit virtual_built(int value) : side(value)
  {}
  virtual ~virtual_built() = default;

  [[= qt::prop{}]] int side;
};

struct virtual_rebuilt : qt::gadget<virtual_rebuilt, virtual_built>
{
  virtual_rebuilt() : gadget{virtual_built(7)}
  {}
  explicit virtual_rebuilt(int value) : gadget{value}
  {}

  [[= qt::prop{}]] int extra = 1;

  [[= qt::resetter<^^extra>]] void clearExtra()
  {
    extra = 0;
  }
};

/** @brief declares nothing for Qt, so @ref shape speaks for it */
struct unannotated : shape
{
  int hidden = 9;
};
struct unannotated_twice : unannotated
{};
struct over_unannotated : qt::gadget<over_unannotated, unannotated_twice>
{
  [[= qt::prop{}]] int own = 4;
};
struct over_const : qt::gadget<over_const, const shape>
{
  [[= qt::prop{}]] int own = 4;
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

/** @brief the same over a `QObject` class, and beside a struct nothing publishes */
struct beside_both : qt::object<beside_both, level_one>, plain
{
  [[= qt::prop{}]] int own = 0;
};
struct annotated_only
{
  [[= qt::prop{}]] int lost = 7;
};
struct beside_annotated : qt::object<beside_annotated>, annotated_only
{
  [[= qt::prop{}]] int own = 0;
};

struct unseen
{
  int payload = 4;
};
struct private_second : qt::gadget<private_second, plain>, private annotated_only, unseen
{
  [[= qt::prop{}]] int own = 3;
};
struct private_only : qt::gadget<private_only>, private plain
{
  [[= qt::prop{}]] int own = 3;
};

/** @brief two copies of @ref plain, which no conversion can choose between */
struct plain_one : plain
{};
struct plain_two : plain
{};
struct object_over_twice : qt::object<object_over_twice>, plain_one, plain_two
{
  [[= qt::prop{}]] int own = 3;

  [[= qt::resetter<^^own>]] void clearOwn()
  {
    own = 0;
  }
};
struct gadget_over_twice : qt::gadget<gadget_over_twice, plain_one>, plain_two
{
  [[= qt::prop{}]] int own = 3;

  [[= qt::resetter<^^own>]] void clearOwn()
  {
    own = 0;
  }
};
struct object_private : qt::object<object_private>, private plain
{
  [[= qt::prop{}]] int own = 3;

  [[= qt::resetter<^^own>]] void clearOwn()
  {
    own = 0;
  }
};
struct gadget_private : qt::gadget<gadget_private>, private plain
{
  [[= qt::prop{}]] int own = 3;

  [[= qt::resetter<^^own>]] void clearOwn()
  {
    own = 0;
  }
};
struct [[= qt::publish]] other_plain
{
  [[= qt::prop{}]] int other = 0;
};
struct gadget_second_private : qt::gadget<gadget_second_private, plain>, private other_plain
{
  [[= qt::prop{}]] int own = 3;

  [[= qt::resetter<^^own>]] void clearOwn()
  {
    own = 0;
  }
};

namespace bad
{
struct [[= qt::publish]] second_plain
{
  [[= qt::prop{}]] int y = 0;
};
struct two_plain : qt::gadget<two_plain, plain>, second_plain
{};
struct beside_gadget : qt::gadget<beside_gadget>, plain
{};
struct behind_gadget : qt::gadget<behind_gadget, plain>, unseen
{};
struct with_annotated : qt::gadget<with_annotated>, annotated_only
{};
struct plain_and_annotated : qt::gadget<plain_and_annotated, plain>, annotated_only
{};
struct through_plain : plain
{};
struct beside_through : qt::gadget<beside_through>, through_plain
{};
struct plain_and_lost : plain, annotated_only
{};
struct over_plain_and_lost : qt::gadget<over_plain_and_lost, plain_and_lost>
{};
struct with_beep
{
  qtd::signal_decl<with_beep, int> beeped{nullptr};
};
struct over_beep : qt::gadget<over_beep>, with_beep
{};
struct over_shape_too : qt::gadget<over_shape_too, plain>, shape
{};
struct beside_qobject : qt::gadget<beside_qobject>, QObject
{};
struct beside_object : qt::gadget<beside_object>, level_one
{};
struct with_enum
{
  enum class [[= qt::publish]] Mode
  {
    Fast
  };
};
struct over_enum : qt::gadget<over_enum>, with_enum
{};
template <typename D> struct common : qt::gadget<D, shape>
{
  [[= qt::prop{}]] int shared = 0;
};
struct leaf : common<leaf>
{};
struct unpublished
{
  int x = 0;
};
struct over_unpublished : qt::gadget<over_unpublished, unpublished>
{};

struct unnamed : shape
{
  [[= qt::prop{}]] int lost = 0;
};
struct over_unnamed : qt::gadget<over_unnamed, unnamed>
{};
struct under_unnamed : unnamed
{};
struct over_under_unnamed : qt::gadget<over_under_unnamed, under_unnamed>
{};
struct unnamed_named : qt::gadget<unnamed_named, shape>
{
  [[= qt::prop{}]] int lost = 0;
};
struct over_unnamed_named : qt::gadget<over_unnamed_named, unnamed_named>
{};

struct with_slot : shape
{
  [[= qt::slot]] void run()
  {}
};
struct over_slot : qt::gadget<over_slot, with_slot>
{};
struct [[= qt::classinfo{"k", "v"}]] with_info : shape
{};
struct over_info : qt::gadget<over_info, with_info>
{};
struct with_signal : shape
{
  qtd::signal_decl<with_signal, int> beeped{nullptr};
};
struct over_signal : qt::gadget<over_signal, with_signal>
{};

struct two_published : shape, plain
{};
struct over_two : qt::gadget<over_two, two_published>
{};
struct hides_base : private shape
{};
struct over_hidden : qt::gadget<over_hidden, hides_base>
{};

struct wrapped : qt::gadget<wrapped, qt::gadget<shape>>
{};
struct wrapped_self : qt::gadget<wrapped_self, qt::gadget<wrapped_self>>
{};
struct wrapped_object : qt::gadget<wrapped_object, qt::object<level_one>>
{};
struct only_wraps : qt::gadget<shape>
{};
struct over_wrapper : qt::gadget<over_wrapper, only_wraps>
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
struct only_virtual : qt::gadget<only_virtual>
{
  virtual ~only_virtual() = default;
};
struct virtual_at_zero : virtual qt::gadget<virtual_at_zero, only_virtual>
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
  o.resetProperty<"x">();
  CHECK(o.x == -1);
  CHECK(QMetaType::fromType<over_plain>().metaObject() == &mo);
  CHECK(QMetaType::fromType<over_plain*>().metaObject() == &mo);
}

TEST_CASE("a base without a default constructor is built by the derived one")
{
  const rebuilt r;
  CHECK(r.side == 7);
  CHECK(rebuilt::staticMetaObject.property(0).readOnGadget(&r).toInt() == 7);
}

TEST_CASE("a base with a virtual function and no default constructor is built the same way")
{
  virtual_rebuilt r;
  CHECK(r.side == 7);
  CHECK(virtual_rebuilt(8).side == 8);
  CHECK(virtual_rebuilt::staticMetaObject.superClass() == &virtual_built::staticMetaObject);
  CHECK(virtual_rebuilt::staticMetaObject.property(0).readOnGadget(&r).toInt() == 7);

  r.set(r.side, 9);
  r.set(r.extra, 10);
  r.setProperty<"side">(r.property<"side">() + 1);
  CHECK(r.side == 10);
  CHECK(r.extra == 10);
  CHECK(QMetaType::fromType<virtual_rebuilt>().metaObject() == &virtual_rebuilt::staticMetaObject);
  CHECK(QMetaType::fromType<virtual_rebuilt*>().metaObject() == &virtual_rebuilt::staticMetaObject);
  CHECK(QVariant::fromValue(r).value<virtual_rebuilt>().extra == 10);
  r.reset(r.extra);
  CHECK(r.extra == 0);
  r.set(r.extra, 1);
  r.resetProperty(r.extra);
  CHECK(r.extra == 0);
  static_assert(sizeof(virtual_rebuilt) == sizeof(void*) + 2 * sizeof(int));
}

TEST_CASE("a base declaring nothing for Qt passes on the metaobject it inherits")
{
  const QMetaObject& mo = over_unannotated::staticMetaObject;
  CHECK(mo.superClass() == &shape::staticMetaObject);
  CHECK(mo.propertyOffset() == 2);

  over_unannotated o;
  o.set(o.x, 6);
  o.setProperty<"x">(o.property<"x">() + 1);
  CHECK(mo.property(0).readOnGadget(&o).toInt() == 7);
  CHECK(mo.property(2).readOnGadget(&o).toInt() == 4);
  CHECK(o.hidden == 9);
}

TEST_CASE("a const on the base is ignored")
{
  CHECK(over_const::staticMetaObject.superClass() == &shape::staticMetaObject);
  over_const o;
  o.set(o.x, 6);
  CHECK(over_const::staticMetaObject.property(0).readOnGadget(&o).toInt() == 6);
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

TEST_CASE("Qt does not see the struct beside an object, C++ does")
{
  beside_both both;
  CHECK(beside_both::staticMetaObject.superClass() == &level_one::staticMetaObject);
  CHECK(beside_both::staticMetaObject.indexOfProperty("x") == -1);
  both.x = 8;
  CHECK(both.x == 8);

  beside_annotated annotated;
  CHECK(beside_annotated::staticMetaObject.indexOfProperty("own") >= 0);
  CHECK(beside_annotated::staticMetaObject.indexOfProperty("lost") == -1);
  CHECK(annotated.lost == 7);
}

TEST_CASE("a private base and a base with nothing for Qt stay out of a gadget")
{
  private_second s;
  CHECK(private_second::staticMetaObject.superClass() == &qt::meta_object_of<plain>());
  CHECK(private_second::staticMetaObject.propertyCount() == 2);
  CHECK(private_second::staticMetaObject.property(1).readOnGadget(&s).toInt() == 3);
  CHECK(s.payload == 4);

  private_only o;
  CHECK(private_only::staticMetaObject.superClass() == nullptr);
  CHECK(private_only::staticMetaObject.property(0).readOnGadget(&o).toInt() == 3);
  o.set(o.own, 5);
  CHECK(o.own == 5);
}

TEST_CASE_TEMPLATE("a private base or one held twice leaves a class's own property usable",
                   T,
                   object_over_twice,
                   gadget_over_twice,
                   object_private,
                   gadget_private,
                   gadget_second_private)
{
  T v;
  v.set(v.own, 4);
  CHECK(v.own == 4);
  v.template setProperty<"own">(v.template property<"own">() + 1);
  CHECK(v.own == 5);
  CHECK(v.template property<^^T::own>() == 5);
  v.reset(v.own);
  CHECK(v.own == 0);
  v.set(v.own, 6);
  v.template resetProperty<"own">();
  CHECK(v.own == 0);
  v.set(v.own, 7);
  v.resetProperty(v.own);
  CHECK(v.own == 0);

  const QMetaObject& mo = T::staticMetaObject;
  CHECK(mo.indexOfProperty("own") >= 0);
}

TEST_CASE("a member of a base held twice or privately is refused by name")
{
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH(
        "object_over_twice inherits plain more than once, so its member x is ambiguous",
        qtd::required_member_named(^^object_over_twice, "x"));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the member x of gadget_private belongs to plain, a private or protected base, which Qt "
        "and access by name leave out",
        qtd::required_member_named(^^gadget_private, "x"));
  }
}

namespace followed
{
struct marked
{
  [[= qt::prop{}]] int lost = 7;
};
}

consteval
{
  qt::make_gadget(^^followed::marked);
}

namespace followed
{
struct over_marked : qt::gadget<over_marked, marked>
{};
struct two_plain : qt::gadget<two_plain, plain>, private bad::second_plain
{};
struct two_plain_kept : qt::gadget<two_plain_kept, plain>
{};
struct beside_gadget : qt::gadget<beside_gadget, plain>
{};
struct beside_through : qt::gadget<beside_through, bad::through_plain>
{};
struct [[= qt::publish]] annotated
{
  [[= qt::prop{}]] int lost = 7;
};
struct derived : qt::gadget<derived>
{
  [[= qt::prop{}]] int lost = 7;
};
struct over_annotated : qt::gadget<over_annotated, annotated>
{};
struct over_derived : qt::gadget<over_derived, derived>
{};
struct plain_and_annotated : qt::gadget<plain_and_annotated, plain>, private annotated_only
{};
struct plain_and_lost : plain, private annotated_only
{};
struct over_plain_and_lost : qt::gadget<over_plain_and_lost, plain_and_lost>
{};
struct silent
{};
struct over_silent : qt::gadget<over_silent, plain>, silent
{};
struct holds_shape : qt::gadget<holds_shape, plain>
{
  shape held;
};
struct unnamed : qt::gadget<unnamed, shape>
{
  [[= qt::prop{}]] int lost = 0;
};
struct over_unnamed : qt::gadget<over_unnamed, unnamed>
{};
struct [[= qt::publish]] unnamed_published : shape
{
  [[= qt::prop{}]] int lost = 0;
};
struct over_unnamed_published : qt::gadget<over_unnamed_published, unnamed_published>
{};
template <typename D> struct common : qt::gadget<D, shape>
{};
struct leaf : common<leaf>
{
  [[= qt::prop{}]] int shared = 0;
};
struct beside_object : qt::object<beside_object, level_one>
{};
struct beside_qobject : qt::object<beside_qobject>
{};
}

TEST_CASE("the advice of each message compiles when followed")
{
  using namespace followed;
  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(qtd::published_signals<two_plain>());
    REFLEX_CONSTEVAL_NOTHROW(qtd::published_signals<two_plain_kept>());
    REFLEX_CONSTEVAL_NOTHROW(qtd::published_signals<beside_gadget>());
    REFLEX_CONSTEVAL_NOTHROW(qtd::published_signals<beside_object>());
    REFLEX_CONSTEVAL_NOTHROW(qtd::published_signals<beside_qobject>());
  }
  CHECK(two_plain::staticMetaObject.superClass() == &qt::meta_object_of<plain>());
  CHECK(beside_through::staticMetaObject.superClass() == &qt::meta_object_of<plain>());
  CHECK(over_annotated::staticMetaObject.superClass() == &qt::meta_object_of<annotated>());
  CHECK(over_derived::staticMetaObject.superClass() == &derived::staticMetaObject);
  CHECK(over_marked::staticMetaObject.superClass() == &qt::meta_object_of<marked>());
  CHECK(plain_and_annotated::staticMetaObject.superClass() == &qt::meta_object_of<plain>());
  CHECK(over_plain_and_lost::staticMetaObject.superClass() == &qt::meta_object_of<plain>());
  CHECK(over_silent::staticMetaObject.superClass() == &qt::meta_object_of<plain>());
  CHECK(holds_shape::staticMetaObject.superClass() == &qt::meta_object_of<plain>());
  CHECK(over_unnamed::staticMetaObject.superClass() == &unnamed::staticMetaObject);
  CHECK(over_unnamed_published::staticMetaObject.superClass()
        == &qt::meta_object_of<unnamed_published>());
  CHECK(leaf::staticMetaObject.superClass() == &shape::staticMetaObject);
}

TEST_CASE("a public base Qt would lose is rejected by name")
{
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH(
        "gadget_inherit::bad::two_plain inherits both gadget_inherit::plain and "
        "gadget_inherit::bad::second_plain, and only one published base can be linked; keep one "
        "of them, or inherit one privately",
        qtd::published_signals<bad::two_plain>());
    REFLEX_CONSTEVAL_THROWS_WITH(
        "gadget_inherit::bad::beside_gadget inherits the published class gadget_inherit::plain "
        "beside its gadget, and Qt would not see it; derive "
        "reflex::qt::gadget<gadget_inherit::bad::beside_gadget, gadget_inherit::plain> instead",
        qtd::published_signals<bad::beside_gadget>());
    REFLEX_CONSTEVAL_NOTHROW(qtd::published_signals<bad::behind_gadget>());
    REFLEX_CONSTEVAL_THROWS_WITH(
        "gadget_inherit::bad::with_annotated inherits gadget_inherit::annotated_only, which "
        "declares something for Qt and is not published; derive gadget_inherit::annotated_only "
        "from reflex::qt::gadget<gadget_inherit::annotated_only>, annotate it with qt::publish, "
        "or mark it with make_gadget right under its definition; and derive "
        "reflex::qt::gadget<gadget_inherit::bad::with_annotated, gadget_inherit::annotated_only>; "
        "or drop its declarations",
        qtd::published_signals<bad::with_annotated>());
    REFLEX_CONSTEVAL_THROWS_WITH(
        "gadget_inherit::bad::plain_and_annotated extends gadget_inherit::plain already, so drop "
        "the declarations or inherit gadget_inherit::annotated_only privately",
        qtd::published_signals<bad::plain_and_annotated>());
    REFLEX_CONSTEVAL_THROWS_WITH(
        "derive reflex::qt::gadget<gadget_inherit::bad::beside_through, "
        "gadget_inherit::bad::through_plain> instead",
        qtd::published_signals<bad::beside_through>());
    REFLEX_CONSTEVAL_THROWS_WITH(
        "gadget_inherit::bad::over_plain_and_lost extends gadget_inherit::plain already, so drop "
        "the declarations or inherit gadget_inherit::annotated_only privately",
        qtd::published_signals<bad::over_plain_and_lost>());
    REFLEX_CONSTEVAL_THROWS_WITH(
        "drop its signals and timers, which a gadget cannot hold, then derive "
        "gadget_inherit::bad::with_beep from",
        qtd::published_signals<bad::over_beep>());
    REFLEX_CONSTEVAL_THROWS_WITH("keep one of them, or hold the other in a member",
                                 qtd::published_signals<bad::over_shape_too>());
    REFLEX_CONSTEVAL_THROWS_WITH(
        "gadget_inherit::bad::beside_qobject is a gadget and derives the QObject class QObject; "
        "derive reflex::qt::object<gadget_inherit::bad::beside_qobject> instead of both",
        qtd::validate_gadget_base(^^bad::beside_qobject));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "derive reflex::qt::object<gadget_inherit::bad::beside_object, "
        "gadget_inherit::level_one> instead of both",
        qtd::validate_gadget_base(^^bad::beside_object));
    REFLEX_CONSTEVAL_THROWS_WITH("inherits gadget_inherit::bad::with_enum, which declares",
                                 qtd::published_signals<bad::over_enum>());
    REFLEX_CONSTEVAL_THROWS_WITH("move its declarations to gadget_inherit::bad::leaf",
                                 qtd::published_signals<bad::leaf>());
  }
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
        "reflex::qt::gadget<gadget_inherit::bad::unpublished>, annotate it with qt::publish, or "
        "mark it with make_gadget right under its definition",
        qtd::validate_gadget_base(^^bad::over_unpublished));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "extends gadget_inherit::bad::unnamed, which is not published; derive "
        "gadget_inherit::bad::unnamed from "
        "reflex::qt::gadget<gadget_inherit::bad::unnamed, gadget_inherit::shape>",
        qtd::validate_gadget_base(^^bad::over_unnamed));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "extends gadget_inherit::bad::under_unnamed, whose base gadget_inherit::bad::unnamed is "
        "not published; derive gadget_inherit::bad::unnamed from "
        "reflex::qt::gadget<gadget_inherit::bad::unnamed, gadget_inherit::shape>",
        qtd::validate_gadget_base(^^bad::over_under_unnamed));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_gadget_base(^^bad::over_unnamed_named));
    REFLEX_CONSTEVAL_THROWS_WITH("extends gadget_inherit::bad::with_slot, which is not published",
                                 qtd::validate_gadget_base(^^bad::over_slot));
    REFLEX_CONSTEVAL_THROWS_WITH("extends gadget_inherit::bad::with_info, which is not published",
                                 qtd::validate_gadget_base(^^bad::over_info));
    REFLEX_CONSTEVAL_THROWS_WITH("extends gadget_inherit::bad::with_signal, which is not published",
                                 qtd::validate_gadget_base(^^bad::over_signal));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "gadget_inherit::bad::two_published inherits both gadget_inherit::shape and "
        "gadget_inherit::plain, and a metaobject has one superclass; keep one of them",
        qtd::validate_gadget_base(^^bad::over_two));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "derive gadget_inherit::bad::hides_base from "
        "reflex::qt::gadget<gadget_inherit::bad::hides_base, gadget_inherit::shape>",
        qtd::validate_gadget_base(^^bad::over_hidden));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "extends reflex::qt::gadget<gadget_inherit::shape>, which holds no member of "
        "gadget_inherit::shape; derive reflex::qt::gadget<gadget_inherit::bad::wrapped, "
        "gadget_inherit::shape> instead",
        qtd::validate_gadget_base(^^bad::wrapped));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "derive reflex::qt::gadget<gadget_inherit::bad::wrapped_self> instead",
        qtd::validate_gadget_base(^^bad::wrapped_self));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "derive reflex::qt::object<gadget_inherit::bad::wrapped_object, "
        "gadget_inherit::level_one> instead",
        qtd::validate_gadget_base(^^bad::wrapped_object));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "derive gadget_inherit::bad::only_wraps from "
        "reflex::qt::gadget<gadget_inherit::bad::only_wraps, gadget_inherit::shape>",
        qtd::validate_gadget_base(^^bad::over_wrapper));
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
    REFLEX_CONSTEVAL_THROWS_WITH("does not start with its base",
                                 qtd::validate_gadget_base(^^bad::virtual_at_zero));
  }
}

TEST_CASE("building the tables of a gadget checks its base")
{
  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(qtd::published_signals<ball>());
    REFLEX_CONSTEVAL_THROWS_WITH("does not start with its base",
                                 qtd::published_signals<bad::with_virtual>());
  }
}

TEST_CASE("the reflection of an inherited property is refused in favor of its name")
{
  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(qtd::check_declared(^^circle, ^^circle::radius));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "::x is a property circle inherits from shape; give its name, <\"x\">, instead of its "
        "reflection",
        qtd::check_declared(^^circle, ^^shape::x));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "gadget_inherit::outside is not a property of circle; annotate it with prop{}",
        qtd::check_declared(^^circle, ^^outside));
    REFLEX_CONSTEVAL_THROWS_WITH("is not a property of circle",
                                 qtd::check_declared(^^circle, ^^::));
  }
}
