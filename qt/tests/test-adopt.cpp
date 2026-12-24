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

namespace adopt_inherit
{
struct [[= qt::publish]] base
{
  enum class Fill
  {
    Empty,
    Full
  };

  [[= qt::prop{}]] int  x    = 1;
  [[= qt::prop{}]] Fill fill = Fill::Empty;

  [[= qt::resetter<^^x>]] void clear()
  {
    x = 0;
  }
  [[= qt::listener<^^x>]] void onX()
  {
    ++heard;
  }
  [[= qt::invocable]] int twice() const
  {
    return 2 * x;
  }

  int heard = 0;
};

struct [[= qt::publish]] middle : base
{
  [[= qt::prop{}]] int y = 2;
};
struct [[= qt::publish]] top : middle
{
  [[= qt::prop{}]] int z = 3;
};

struct shape : qt::gadget<shape>
{
  [[= qt::prop{}]] int x = 1;
};
struct [[= qt::publish]] over_gadget : shape
{
  [[= qt::prop{}]] int radius = 2;
};
struct over_over_gadget : qt::gadget<over_over_gadget, over_gadget>
{
  [[= qt::prop{}]] int z = 3;
};

struct [[= qt::publish]] settable : shape
{
  [[= qt::prop{}]] int own = 2;

  [[= qt::resetter<^^own>]] void clear()
  {
    own = -1;
  }
  [[= qt::listener<^^own>]] void onOwn()
  {
    ++heard;
  }

  void write_inside(int value)
  {
    set(own, value);
    set(x, value + 1);
  }

  int heard = 0;
};
/** @brief declares nothing for Qt, so @ref settable speaks for it */
struct over_settable : settable
{};
struct gadget_over_settable : qt::gadget<gadget_over_settable, settable>
{
  [[= qt::prop{}]] int z = 3;
};

template <typename T> struct [[= qt::publish]] cell : shape
{
  [[= qt::prop{}]] T held{};
};

struct made_base
{
  [[= qt::prop{}]] int x = 1;
};
struct made : made_base
{
  [[= qt::prop{}]] int own = 2;
};

struct unannotated : base
{};
struct unannotated_too : base
{};
struct [[= qt::publish]] over_unannotated : unannotated
{
  [[= qt::prop{}]] int own = 2;
};

struct [[= qt::publish]] over_twice : unannotated, unannotated_too
{
  [[= qt::prop{}]] int own = 2;
};

struct nothing
{
  int payload = 5;
};
struct [[= qt::publish]] over_nothing : nothing
{
  [[= qt::prop{}]] int own = 2;
};
struct [[= qt::publish]] beside_nothing : base, nothing
{
  [[= qt::prop{}]] int own = 2;
};

struct [[= qt::publish]] over_private_struct : private base
{
  [[= qt::prop{}]] int own = 2;
};
struct [[= qt::publish]] over_private_gadget : private shape
{
  [[= qt::prop{}]] int own = 2;
};
struct [[= qt::publish]] over_protected_gadget : protected shape
{
  [[= qt::prop{}]] int own = 2;
};
struct [[= qt::publish]] one_private : base, private shape
{
  [[= qt::prop{}]] int own = 2;
};

struct [[= qt::publish]] polymorphic
{
  virtual ~polymorphic() = default;

  [[= qt::prop{}]] int x = 1;
};
struct [[= qt::publish]] over_polymorphic : polymorphic
{
  [[= qt::prop{}]] int own = 2;

  virtual int area() const
  {
    return own;
  }
};

namespace bad
{
struct [[= qt::publish]] two : base, shape
{};
struct [[= qt::publish]] two_below : unannotated, shape
{};
struct unpublished
{
  [[= qt::prop{}]] int lost = 0;
};
struct [[= qt::publish]] over_unpublished : unpublished
{};
struct with_slot
{
  [[= qt::slot]] void run()
  {}
};
struct [[= qt::publish]] over_slot : with_slot
{};
struct [[= qt::classinfo{"k", "v"}]] with_info
{};
struct [[= qt::publish]] over_info : with_info
{};
struct [[= qt::publish]] beside_slot : base, with_slot
{};
struct with_enum
{
  enum class [[= qt::publish]] Mode
  {
    Fast
  };
};
struct [[= qt::publish]] over_enum : with_enum
{};
struct hides : unpublished
{};
struct [[= qt::publish]] over_hidden : hides
{};
struct unpublished_over_base : base
{
  [[= qt::prop{}]] int lost = 0;
};
struct [[= qt::publish]] over_unpublished_over_base : unpublished_over_base
{};

struct [[= qt::publish]] with_virtual final : base
{
  virtual int area() const
  {
    return 0;
  }
};
struct [[= qt::publish]] virtual_base : virtual base
{};
struct [[= qt::publish]] second : nothing, base
{};
}
}

consteval
{
  qt::make_gadget(^^adopt_inherit::made_base);
  qt::make_gadget(^^adopt_inherit::made);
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

namespace adopt_test
{
struct boxed_first
{
  int x = 0;
};
constexpr QMetaType boxed_pointer = QMetaType::fromType<boxed_first*>();
}

consteval
{
  qt::make_gadget(^^adopt_test::boxed_first);
}

static_assert(qt::adopted<boxed_first>, "a pointer boxed before the mark does not settle it");

static_assert(not qt::adopted<marked_late>);

consteval
{
  REFLEX_CONSTEVAL_THROWS_WITH(
      "adopt_test::marked_late was looked at before make_gadget, which then has no effect",
      qt::make_gadget(^^adopt_test::marked_late));
}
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
        "adopt_test::over_wrapper derives reflex::qt::gadget<adopt_test::twin>, which holds no "
        "member of adopt_test::twin; derive adopt_test::twin instead",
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
    REFLEX_CONSTEVAL_THROWS_WITH("which make_gadget cannot publish it over",
                                 qt::make_gadget(^^over_qobject));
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

namespace
{
template <typename T, typename Base> void check_linked()
{
  const QMetaObject& mo = qt::meta_object_of<T>();
  CHECK(mo.superClass() == &qt::meta_object_of<Base>());
  CHECK(mo.propertyOffset() == qt::meta_object_of<Base>().propertyCount());

  const QMetaType type = QMetaType::fromType<T>();
  CHECK(type.metaObject() == &mo);
  CHECK(type.flags().testFlag(QMetaType::IsGadget));
  CHECK(QVariant::fromValue(T{}).metaType().metaObject() == &mo);
}

template <typename T> void check_unlinked()
{
  const QMetaObject& mo = qt::meta_object_of<T>();
  CHECK(mo.superClass() == nullptr);
  CHECK(mo.propertyCount() == 1);
  CHECK(QMetaType::fromType<T>().metaObject() == &mo);

  T value;
  CHECK(mo.property(0).writeOnGadget(&value, 8));
  CHECK(value.own == 8);
}
}

TEST_CASE("a published struct extends the published struct it inherits")
{
  using namespace adopt_inherit;
  check_linked<middle, base>();
  check_linked<top, middle>();
  static_assert(sizeof(top) == sizeof(base) + 2 * sizeof(int));
  static_assert(std::is_aggregate_v<top>);

  const QMetaObject& mo = qt::meta_object_of<top>();
  CHECK(mo.indexOfProperty("x") == 0);
  CHECK(mo.indexOfProperty("y") == 2);
  CHECK(mo.indexOfProperty("z") == 3);
  CHECK(mo.inherits(&qt::meta_object_of<base>()));

  top        t;
  const auto x = mo.property(0);
  CHECK(x.writeOnGadget(&t, 11));
  CHECK(t.x == 11);
  CHECK(t.heard == 1);
  CHECK(x.readOnGadget(&t).toInt() == 11);
  CHECK(mo.property(1).isEnumType());
  CHECK(mo.property(1).writeOnGadget(&t, "Full"));
  CHECK(t.fill == base::Fill::Full);
  CHECK(mo.property(3).writeOnGadget(&t, 13));
  CHECK(t.z == 13);

  int result = 0;
  CHECK(mo.method(mo.indexOfMethod("twice()")).invokeOnGadget(&t, qReturnArg(result)));
  CHECK(result == 22);
  CHECK(x.resetOnGadget(&t));
  CHECK(t.x == 0);

  t.y              = 6;
  const QVariant v = QVariant::fromValue(t);
  REQUIRE(v.canConvert<middle>());
  CHECK(v.value<middle>().y == 6);
  CHECK(v.value<base>().fill == base::Fill::Full);

  CHECK(QMetaType::fromType<top*>().metaObject() == nullptr);
}

TEST_CASE("a published struct extends a gadget, and Qt sees the struct")
{
  using namespace adopt_inherit;
  check_linked<over_gadget, shape>();
  check_linked<over_over_gadget, over_gadget>();
  check_linked<cell<int>, shape>();

  const QMetaObject& mo = qt::meta_object_of<over_gadget>();
  CHECK(QMetaType::fromType<over_gadget*>().metaObject() == &mo);
  CHECK(QMetaType::fromType<over_gadget const*>().metaObject() == &mo);
  CHECK(std::string{QMetaType::fromType<over_gadget*>().name()} == "adopt_inherit::over_gadget*");
  CHECK(QMetaType::fromType<shape*>().metaObject() == &shape::staticMetaObject);

  over_gadget o;
  CHECK(mo.property(0).writeOnGadget(&o, 4));
  CHECK(mo.property(1).writeOnGadget(&o, 5));
  CHECK(o.x == 4);
  CHECK(o.radius == 5);
  o.set(o.x, 6);
  CHECK(mo.property(0).readOnGadget(&o).toInt() == 6);
}

TEST_CASE("a published struct over a gadget writes its own properties too")
{
  using namespace adopt_inherit;
  settable s;
  s.set(s.x, 5);
  s.set(s.own, 6);
  CHECK(s.x == 5);
  CHECK(s.own == 6);
  CHECK(s.heard == 1);
  s.set(s.own, 6);
  CHECK(s.heard == 1);

  s.setProperty<"own">(7);
  s.setProperty<"x">(s.property<"own">() + 1);
  CHECK(s.x == 8);
  CHECK(s.property<"x">() == 8);
  s.setProperty<^^settable::own>(9);
  s.setProperty<^^shape::x>(10);
  CHECK(s.property<^^settable::own>() == 9);
  CHECK(s.property<^^shape::x>() == 10);

  s.reset(s.own);
  CHECK(s.own == -1);
  s.setProperty<"own">(1);
  s.resetProperty<"own">();
  CHECK(s.own == -1);
  s.setProperty<"own">(1);
  s.resetProperty<^^settable::own>();
  CHECK(s.own == -1);
  s.setProperty<"own">(1);
  s.resetProperty(s.own);
  CHECK(s.own == -1);

  s.write_inside(12);
  CHECK(s.own == 12);
  CHECK(s.x == 13);

  over_settable o;
  o.set(o.own, 3);
  o.set(o.x, 4);
  CHECK(o.own == 3);
  CHECK(o.x == 4);
  o.setProperty<"own">(5);
  CHECK(o.property<"own">() == 5);

  settable const fixed;
  CHECK(fixed.property<^^settable::own>() == 2);

  gadget_over_settable g;
  g.set(g.own, 3);
  g.set(g.z, 4);
  g.set(g.x, 5);
  g.settable::set(g.own, 6);
  CHECK(g.own == 6);
  CHECK(g.z == 4);
  CHECK(g.x == 5);
}

TEST_CASE("make_gadget links a base the way the annotation does")
{
  check_linked<adopt_inherit::made, adopt_inherit::made_base>();
}

TEST_CASE("a base Qt has nothing to learn from is looked through or left out")
{
  using namespace adopt_inherit;
  check_linked<over_unannotated, base>();
  check_linked<beside_nothing, base>();
  check_linked<over_twice, base>();
  check_linked<one_private, base>();
  check_linked<over_polymorphic, polymorphic>();
  check_unlinked<over_nothing>();
  check_unlinked<over_private_struct>();
  check_unlinked<over_private_gadget>();
  check_unlinked<over_protected_gadget>();

  over_polymorphic p;
  CHECK(qt::meta_object_of<over_polymorphic>().property(0).readOnGadget(&p).toInt() == 1);
}

TEST_CASE("a published struct that cannot extend its base is rejected by name")
{
  using namespace adopt_inherit;
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH(
        "adopt_inherit::bad::two inherits both adopt_inherit::base and adopt_inherit::shape, and "
        "only one published base can be linked",
        qtd::is_annotated_gadget(^^bad::two));
    REFLEX_CONSTEVAL_THROWS_WITH("inherits both adopt_inherit::base and adopt_inherit::shape",
                                 qtd::is_annotated_gadget(^^bad::two_below));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "adopt_inherit::bad::over_unpublished inherits adopt_inherit::bad::unpublished, which "
        "declares something for Qt and is not published; derive adopt_inherit::bad::unpublished "
        "from reflex::qt::gadget<adopt_inherit::bad::unpublished>, annotate it with qt::publish, "
        "or mark it with make_gadget right under its definition; or drop its declarations",
        qtd::is_annotated_gadget(^^bad::over_unpublished));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "over_hidden inherits adopt_inherit::bad::unpublished, which declares something for Qt",
        qtd::is_annotated_gadget(^^bad::over_hidden));
    REFLEX_CONSTEVAL_THROWS_WITH("inherits adopt_inherit::bad::with_slot, which declares",
                                 qtd::is_annotated_gadget(^^bad::over_slot));
    REFLEX_CONSTEVAL_THROWS_WITH("inherits adopt_inherit::bad::with_enum, which declares",
                                 qtd::is_annotated_gadget(^^bad::over_enum));
    REFLEX_CONSTEVAL_THROWS_WITH("inherits adopt_inherit::bad::with_info, which declares",
                                 qtd::is_annotated_gadget(^^bad::over_info));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "adopt_inherit::bad::beside_slot extends adopt_inherit::base already, so drop the "
        "declarations or inherit adopt_inherit::bad::with_slot privately",
        qtd::is_annotated_gadget(^^bad::beside_slot));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "from reflex::qt::gadget<adopt_inherit::bad::unpublished_over_base, adopt_inherit::base>",
        qtd::is_annotated_gadget(^^bad::over_unpublished_over_base));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "bad::with_virtual does not start with its base adopt_inherit::base",
        qtd::published_signals<bad::with_virtual>());
    REFLEX_CONSTEVAL_THROWS_WITH("does not start with its base",
                                 qtd::published_signals<bad::virtual_base>());
    REFLEX_CONSTEVAL_THROWS_WITH("does not start with its base",
                                 qtd::published_signals<bad::second>());
  }
}
