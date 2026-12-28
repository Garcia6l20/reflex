#include <doctest/doctest.h>

#include <reflex/const_check.hpp>
#include <reflex/qt.hpp>

#include <QtCore/QMetaMethod>
#include <QtCore/QMetaProperty>
#include <QtCore/QString>
#include <QtCore/QVariant>

#include <memory>
#include <string_view>

namespace qt  = reflex::qt;
namespace qtd = reflex::qt::detail;

namespace computed
{
struct box : qt::object<box>
{
  [[= qt::prop{}]] int width  = 2;
  [[= qt::prop{}]] int height = 3;

  [[= qt::prop{}]] int area() const
  {
    return width * height;
  }
  [[= qt::setter<^^area>]] void setArea(int value)
  {
    set(width, value);
    set(height, 1);
  }
  [[= qt::resetter<^^area>]] void clearArea()
  {
    set(width, 0);
  }
  [[= qt::listener<^^area>]] void onArea(int value)
  {
    last = value;
  }

  [[= qt::prop{.name = "ratio"}]] double getRatio() const
  {
    return double(width) / height;
  }
  [[= qt::notifier<^^getRatio>]] signal<double> ratioChanged{this};

  [[= qt::prop{.constant = true}]] int sides() const
  {
    return 4;
  }
  [[= qt::prop{.notify = false}]] QString const& label() const
  {
    return text;
  }

  int area_inside()
  {
    return property<^^area>();
  }

  int     last = 0;
  QString text = "box";
};

struct crate : qt::object<crate, box>
{
  [[= qt::prop{}]] int depth = 4;
};

class hidden : public qt::object<hidden>
{
  friend qt::access<hidden>;

  [[= qt::prop{.constant = true}]] int secret() const
  {
    return 9;
  }
};

struct shape : qt::object<shape>
{
  [[= qt::prop{.constant = true}]] virtual int corners() const
  {
    return 0;
  }
};
struct growing : qt::object<growing>
{
  [[= qt::prop{}]] virtual int size() const
  {
    return 0;
  }
  [[= qt::notifier<^^size>]] signal<int> sizeChanged{this};
};
struct square : qt::object<square, shape>
{
  int corners() const override
  {
    return 4;
  }
};

struct[[= qt::naming::qt_style]] styled : qt::object<styled>
{
  [[= qt::prop{}]] int size() const
  {
    return stored;
  }
  void setSize(int value)
  {
    stored = value;
  }
  [[= qt::prop{.name = "weight"}]] int getWeight() const
  {
    return 2 * stored;
  }
  signal<int> weightChanged{this};

  int stored = 1;
};

struct tile : qt::gadget<tile>
{
  [[= qt::prop{}]] int side = 3;

  [[= qt::prop{}]] int area() const
  {
    return side * side;
  }
  [[= qt::prop{}]] int perimeter(int scale = 1) const
  {
    return 4 * side * scale;
  }
  [[= qt::setter<^^perimeter>]] void setPerimeter(int value)
  {
    side = value / 4;
  }
};
struct [[= qt::publish]] slab : tile
{
  [[= qt::prop{}]] int thickness = 2;

  [[= qt::prop{}]] int volume() const
  {
    return thickness * area();
  }
};

template <typename T> struct doubled : qt::object<doubled<T>>
{
  [[= qt::prop{}]] T value{};

  [[= qt::prop{}]] T twice() const
  {
    return value + value;
  }
  [[= qt::setter<^^twice>]] void setTwice(T const& all)
  {
    value = all;
  }
};

struct only_resets : qt::object<only_resets>
{
  [[= qt::prop{}]] int area() const
  {
    return stored;
  }
  [[= qt::resetter<^^area>]] void clear()
  {
    stored = 0;
  }

  int stored = 5;
};

struct tray : qt::object<tray>
{
  using object::object;

  [[= qt::prop{}]] int count = 3;
};
struct drawer : qt::object<drawer>
{
  [[= qt::prop{}]] int width = 2;

  [[= qt::prop{.constant = true}]] tray* contents()
  {
    return &tray_;
  }
  [[= qt::prop{}, = qt::depends<^^width>]] int counted()
  {
    ++reads;
    return width * tray_.count;
  }

  int reads = 0;

private:
  tray tray_{this};
};

namespace bad
{
struct silent : qt::object<silent>
{
  [[= qt::prop{}]] int area() const
  {
    return 0;
  }
};
struct silent_named : qt::object<silent_named>
{
  [[= qt::prop{.name = "area"}]] int getArea() const
  {
    return 0;
  }
};
struct needs_argument : qt::gadget<needs_argument>
{
  [[= qt::prop{}]] int area(int scale) const
  {
    return scale;
  }
};
struct returns_nothing : qt::gadget<returns_nothing>
{
  [[= qt::prop{}]] void area() const
  {}
};
struct not_const : qt::gadget<not_const>
{
  [[= qt::prop{}]] int area()
  {
    return 0;
  }
};
struct is_static : qt::gadget<is_static>
{
  [[= qt::prop{}]] static int area()
  {
    return 0;
  }
};
struct on_rvalue : qt::gadget<on_rvalue>
{
  [[= qt::prop{}]] int area() const&&
  {
    return 0;
  }
};
struct returns_array : qt::gadget<returns_array>
{
  [[= qt::prop{}]] const int (&area() const)[3]
  {
    return stored;
  }

  int stored[3] = {};
};
struct returns_unique : qt::gadget<returns_unique>
{
  [[= qt::prop{}]] std::unique_ptr<int> area() const
  {
    return {};
  }
};
struct explicit_object : qt::gadget<explicit_object>
{
  [[= qt::prop{}]] int area(this explicit_object const&)
  {
    return 0;
  }
};
struct constant_setter : qt::gadget<constant_setter>
{
  [[= qt::prop{.constant = true}]] int area() const
  {
    return 0;
  }
  [[= qt::setter<^^area>]] void setArea(int) {}
};
struct constant_member_setter : qt::gadget<constant_member_setter>
{
  [[= qt::prop{.constant = true}]] int area = 0;
  [[= qt::setter<^^area>]] void setArea(int) {}
};
struct also_slot : qt::gadget<also_slot>
{
  [[= qt::prop{}, = qt::slot]] int area() const
  {
    return 0;
  }
};
struct also_invocable : qt::gadget<also_invocable>
{
  [[= qt::prop{}, = qt::invocable]] int area() const
  {
    return 0;
  }
};
struct unreadable : qt::gadget<unreadable>
{
  [[= qt::prop{.read = false}]] int area() const
  {
    return 0;
  }
};
struct unnamed : qt::gadget<unnamed>
{
  [[= qt::prop{}]] operator int() const
  {
    return 0;
  }
};
struct own_getter : qt::gadget<own_getter>
{
  [[= qt::prop{}]] int area() const
  {
    return 0;
  }
  [[= qt::getter<^^area>]] int getArea() const
  {
    return 1;
  }
};
struct same_name : qt::gadget<same_name>
{
  [[= qt::prop{}]] int area = 0;
  [[= qt::prop{.name = "area"}]] int getArea() const
  {
    return 1;
  }
};
}
}

TEST_CASE("a getter alone makes a property")
{
  using namespace computed;
  const QMetaObject& mo   = box::staticMetaObject;
  const auto         area = mo.property(mo.indexOfProperty("area"));
  CHECK(std::string_view{area.typeName()} == "int");
  CHECK(area.isWritable());
  CHECK(area.isResettable());
  CHECK(area.hasNotifySignal());

  const auto ratio = mo.property(mo.indexOfProperty("ratio"));
  CHECK(not ratio.isWritable());
  CHECK(ratio.notifySignal().name() == "ratioChanged");

  const auto sides = mo.property(mo.indexOfProperty("sides"));
  CHECK(sides.isConstant());
  CHECK(not sides.hasNotifySignal());

  const auto label = mo.property(mo.indexOfProperty("label"));
  CHECK(label.metaType() == QMetaType::fromType<QString>());
  CHECK(not label.hasNotifySignal());

  box b;
  CHECK(area.read(&b).toInt() == 6);
  CHECK(ratio.read(&b).toDouble() == doctest::Approx(2.0 / 3));
  CHECK(label.read(&b).toString() == "box");
}

TEST_CASE("a computed property is one symbol however it is spelled")
{
  using computed::box;
  box b;
  CHECK(b.area_inside() == 6);
  CHECK(b.property<^^box::area>() == 6);
  CHECK(b.property<"area">() == 6);
}

TEST_CASE("a write goes through the setter and announces a difference")
{
  computed::box b;
  int           seen  = 0;
  int           count = 0;
  REQUIRE(QObject::connect(&b, &computed::box::propertyChanged<"area">, [&](int value) {
    seen = value;
    ++count;
  }));

  b.setProperty<"area">(12);
  CHECK(b.width == 12);
  CHECK(b.height == 1);
  CHECK(seen == 12);
  CHECK(b.last == 12);
  CHECK(count == 1);

  b.setProperty<^^computed::box::area>(12);
  CHECK(count == 1);
  CHECK(b.QObject::setProperty("area", 20));
  CHECK(seen == 20);

  b.resetProperty<"area">();
  CHECK(seen == 0);
  CHECK(count == 3);
  CHECK(b.last == 0);

  double ratio = 0;
  REQUIRE(QObject::connect(&b, &computed::box::ratioChanged, [&](double value) { ratio = value; }));
  b.ratioChanged(b.property<"ratio">() + 1);
  CHECK(ratio == doctest::Approx(1));
}

TEST_CASE("a resetter alone announces a computed property")
{
  computed::only_resets r;
  int                   seen = -1;
  REQUIRE(QObject::connect(&r, &computed::only_resets::propertyChanged<"area">, [&](int value) {
    seen = value;
  }));
  r.resetProperty<"area">();
  CHECK(seen == 0);
}

TEST_CASE("connect on a getter observes the property, without its value")
{
  computed::box b;
  int           areas  = 0;
  int           ratios = 0;
  REQUIRE(QObject::connect(&b, &computed::box::area, [&] { ++areas; }));
  REQUIRE(QObject::connect(&b, &computed::box::getRatio, &b, [&] { ++ratios; }));
  b.setProperty<"area">(12);
  CHECK(areas == 1);
  b.ratioChanged(2);
  CHECK(ratios == 1);

  computed::crate c;
  REQUIRE(QObject::connect(&c, &computed::crate::area, [&] { ++areas; }));
  c.setProperty<"area">(12);
  CHECK(areas == 2);
}

TEST_CASE("connect on a virtual getter, or on one that never notifies, finds no signal")
{
  const auto index_of = [](QMetaObject const& mo, auto getter)
  {
    int   index  = -1;
    void* args[] = {&index, &getter};
    mo.static_metacall(QMetaObject::IndexOfMethod, 0, args);
    return index;
  };
  using namespace computed;
  CHECK(index_of(box::staticMetaObject, &box::area) >= 0);
  CHECK(index_of(box::staticMetaObject, &box::sides) == -1);
  CHECK(index_of(growing::staticMetaObject, &growing::size) == -1);
}

TEST_CASE("a computed property is inherited, private, virtual and templated")
{
  using namespace computed;
  crate c;
  CHECK(c.property<"area">() == 6);
  c.setProperty<"area">(8);
  CHECK(c.width == 8);
  CHECK(c.QObject::property("area").toInt() == 8);

  CHECK(hidden().QObject::property("secret").toInt() == 9);
  square s;
  CHECK(s.QObject::property("corners").toInt() == 4);
  CHECK(s.property<"corners">() == 4);

  doubled<QString> d;
  d.setProperty<"twice">(QString{"ab"});
  CHECK(d.property<"twice">() == "abab");
}

TEST_CASE("qt_style finds the setter and the notifier of a computed property")
{
  computed::styled s;
  int              seen = 0;
  REQUIRE(QObject::connect(&s, &computed::styled::propertyChanged<"size">, [&](int value) {
    seen = value;
  }));
  s.setProperty<"size">(5);
  CHECK(seen == 5);

  const QMetaObject& mo = computed::styled::staticMetaObject;
  CHECK(mo.property(mo.indexOfProperty("weight")).notifySignal().name() == "weightChanged");
  CHECK(not mo.property(mo.indexOfProperty("weight")).isWritable());
}

TEST_CASE("a gadget and a published struct compute properties")
{
  using namespace computed;
  tile               t;
  const QMetaObject& mo = tile::staticMetaObject;
  CHECK(mo.property(mo.indexOfProperty("area")).readOnGadget(&t).toInt() == 9);
  CHECK(not mo.property(mo.indexOfProperty("area")).isWritable());
  CHECK(mo.property(mo.indexOfProperty("perimeter")).writeOnGadget(&t, 20));
  CHECK(t.side == 5);

  slab               s;
  const QMetaObject& published = qt::meta_object_of<slab>();
  CHECK(published.property(published.indexOfProperty("volume")).readOnGadget(&s).toInt() == 18);
  CHECK(s.property<"volume">() == 18);
  CHECK(s.property<"area">() == 9);
}

TEST_CASE("a getter of an object may hand out a member or change one")
{
  using namespace computed;
  drawer d;
  tray*  inside = d.findChild<tray*>();
  REQUIRE(inside != nullptr);
  CHECK(d.QObject::property("contents").value<tray*>() == inside);
  CHECK(d.property<"contents">() == inside);
  CHECK(d.property<^^drawer::contents>() == inside);

  int told   = 0;
  int silent = 0;
  REQUIRE(QObject::connect(
      &d, &drawer::propertyChanged<"counted">, [&told](int value) { told = value; }));
  REQUIRE(QObject::connect(&d, &drawer::counted, [&silent] { ++silent; }));
  d.set(d.width, 5);
  CHECK(told == 15);
  CHECK(silent == 1);
  CHECK(d.QObject::property("counted").toInt() == 15);
  CHECK(d.reads > 0);

  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH("the property contents is read from a const object, and its "
                                 "getter contents is not const; add const to it",
                                 qtd::check_const_read(^^drawer::contents, ^^drawer::contents));
  }
}

TEST_CASE("a computed property nothing announces is rejected on an object alone")
{
  using namespace computed;
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the property area of silent is computed and nothing announces a change; name what it is "
        "computed from in qt::depends<...>, annotate a signal with qt::notifier<^^area>, give it a qt::setter<^^area> or a qt::resetter<^^area>, or "
        "declare it .constant = true or .notify = false",
        qtd::validate_properties(^^computed::bad::silent));
    REFLEX_CONSTEVAL_THROWS_WITH("annotate a signal with qt::notifier<^^getArea>",
                                 qtd::validate_properties(^^computed::bad::silent_named));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^tile));
  }
}

TEST_CASE("a function that cannot be read as a property is rejected by name")
{
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the property area of needs_argument is computed and has a required parameter",
        qtd::validate_properties(^^computed::bad::needs_argument));
    REFLEX_CONSTEVAL_THROWS_WITH("computed and returns void",
                                 qtd::validate_properties(^^computed::bad::returns_nothing));
    REFLEX_CONSTEVAL_THROWS_WITH("computed and returns an array, which Qt has no value for",
                                 qtd::validate_properties(^^computed::bad::returns_array));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the result of area of returns_unique, cannot be copied, and Qt reads a property into a "
        "copy; return a std::shared_ptr",
        qtd::validate_properties(^^computed::bad::returns_unique));
    REFLEX_CONSTEVAL_THROWS_WITH("takes an explicit object parameter, which is not supported",
                                 qtd::validate_properties(^^computed::bad::explicit_object));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the setter setArea can never run: area is declared .constant = true; drop one of the two",
        qtd::validate_properties(^^computed::bad::constant_setter));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the setter setArea can never run",
        qtd::validate_properties(^^computed::bad::constant_member_setter));
    REFLEX_CONSTEVAL_THROWS_WITH("has no property of type int to connect; annotate the member",
                                 qtd::check_connectable(^^computed::hidden, ^^int));
    REFLEX_CONSTEVAL_THROWS_WITH("the property area of not_const is computed and not const, and Qt "
                                 "reads a property from a const gadget; add const",
                                 qtd::validate_properties(^^computed::bad::not_const));
    REFLEX_CONSTEVAL_THROWS_WITH("computed and static",
                                 qtd::validate_properties(^^computed::bad::is_static));
    REFLEX_CONSTEVAL_THROWS_WITH("computed and &&-qualified",
                                 qtd::validate_properties(^^computed::bad::on_rvalue));
    REFLEX_CONSTEVAL_THROWS_WITH("computed and a slot or an invocable as well",
                                 qtd::validate_properties(^^computed::bad::also_slot));
    REFLEX_CONSTEVAL_THROWS_WITH("computed and a slot or an invocable as well",
                                 qtd::validate_properties(^^computed::bad::also_invocable));
    REFLEX_CONSTEVAL_THROWS_WITH("computed and declared .read = false",
                                 qtd::validate_properties(^^computed::bad::unreadable));
    REFLEX_CONSTEVAL_THROWS_WITH("computed and has no name",
                                 qtd::validate_properties(^^computed::bad::unnamed));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the getter getArea names area, which is computed and its own getter; drop the annotation",
        qtd::validate_properties(^^computed::bad::own_getter));
    REFLEX_CONSTEVAL_THROWS_WITH("area and getArea of same_name are both published as area",
                                 qtd::validate_properties(^^computed::bad::same_name));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the property ratio is computed and has no setter; annotate a member function with "
        "qt::setter<^^getRatio>",
        qtd::check_writable(^^computed::box, ^^computed::box::getRatio));
  }
}

namespace by_reference
{
struct titled : qt::object<titled>
{
  [[= qt::prop{}]] QString text;

  [[= qt::prop{}, = qt::depends<^^text>]] QString const& title() const
  {
    return text;
  }
  [[= qt::prop{}, = qt::depends<^^text>]] int length() const
  {
    return int(text.size());
  }
};
struct listening : qt::object<listening>
{
  [[= qt::slot]] void hear()
  {
    ++heard;
  }

  int heard = 0;
};
static_assert(not QtPrivate::AreArgumentsCompatible<int, QString const&>::value);
static_assert(QtPrivate::AreArgumentsCompatible<QString&, QString&>::value);
static_assert(QtPrivate::AreArgumentsCompatible<void, QString>::value);
}

TEST_CASE("a getter returning a reference is observed like any other")
{
  using namespace by_reference;
  titled    t;
  listening l;
  int       count = 0;
  REQUIRE(QObject::connect(&t, &titled::title, [&] { ++count; }));
  REQUIRE(QObject::connect(&t, &titled::title, &l, &listening::hear));
  REQUIRE(QObject::connect(&t, &titled::length, &l, &listening::hear));
  t.set(t.text, QString{"a"});
  CHECK(count == 1);
  CHECK(l.heard == 2);
}

namespace const_read
{
struct [[= qt::publish]] ground
{
  [[= qt::prop{}]] int depth = 1;
};
struct source : qt::object<source>
{
  [[= qt::prop{}]] int raw = 2;
  [[= qt::getter<^^raw>]] int getRaw() const
  {
    return raw + 1;
  }

  [[= qt::prop{}, = qt::depends<^^raw>]] int next() const
  {
    return property<"raw">() + property<^^raw>();
  }
};
struct derived : qt::object<derived, source>
{
  [[= qt::prop{.constant = true}]] int all() const
  {
    return property<"raw">() + property<"next">();
  }
};

struct cell : qt::gadget<cell>
{
  [[= qt::prop{}]] int raw = 2;
  [[= qt::getter<^^raw>]] int getRaw() const
  {
    return raw + 1;
  }
  [[= qt::prop{}]] int next() const
  {
    return property<"raw">() + property<^^raw>();
  }
};
struct wide : qt::gadget<wide, cell>
{
  [[= qt::prop{}]] int all() const
  {
    return property<"raw">() + property<"next">();
  }
};
struct [[= qt::publish]] published : cell
{
  [[= qt::prop{}]] int own = 4;
  [[= qt::prop{}]] int all() const
  {
    return property<"raw">() + property<"own">() + property<^^own>() + property<^^cell::raw>();
  }
};
struct over_ground : qt::gadget<over_ground, ground>
{
  [[= qt::prop{}]] int all() const
  {
    return property<"depth">();
  }
};

struct explicit_getter : qt::object<explicit_getter>
{
  [[= qt::prop{}]] int raw = 2;
  [[= qt::getter<^^raw>]] int getRaw(this explicit_getter const& self)
  {
    return self.raw + 1;
  }

  [[= qt::prop{}]] int open = 0;
  [[= qt::getter<^^open>]] int getOpen(this explicit_getter& self)
  {
    return self.open;
  }
};
struct explicit_copy : qt::gadget<explicit_copy>
{
  [[= qt::prop{}]] int raw = 2;
  [[= qt::getter<^^raw>]] int getRaw(this explicit_copy self)
  {
    return self.raw + 1;
  }
};

struct loose_getter : qt::object<loose_getter>
{
  [[= qt::prop{}]] int raw = 0;
  [[= qt::getter<^^raw>]] int getRaw()
  {
    return raw;
  }
};
}

TEST_CASE("a const object reads its properties by name and by reflection")
{
  using namespace const_read;
  source const s;
  CHECK(s.property<"raw">() == 3);
  CHECK(s.property<^^source::raw>() == 3);
  CHECK(s.property<"next">() == 6);
  derived const d;
  CHECK(d.property<"raw">() == 3);
  CHECK(d.property<"all">() == 9);

  cell const c;
  CHECK(c.property<"next">() == 6);
  CHECK(c.property<^^cell::next>() == 6);
  wide const w;
  CHECK(w.property<"all">() == 9);
  CHECK(w.property<"raw">() == 3);
  published const p;
  CHECK(p.property<"all">() == 14);
  CHECK(p.property<^^published::own>() == 4);
  explicit_getter const e;
  CHECK(e.property<"raw">() == 3);
  CHECK(e.property<^^explicit_getter::raw>() == 3);
  explicit_copy const v;
  CHECK(v.property<"raw">() == 3);
  over_ground const o;
  CHECK(o.property<"all">() == 1);

  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(qtd::check_const_read(^^source::raw, ^^source::getRaw));
    REFLEX_CONSTEVAL_THROWS_WITH("the property raw is read from a const object, and its getter "
                                 "getRaw is not const; add const to it",
                                 qtd::check_const_read(^^loose_getter::raw, ^^loose_getter::getRaw));
    REFLEX_CONSTEVAL_THROWS_WITH("the property open is read from a const object, and its getter "
                                 "getOpen takes its object by non-const reference; take it by "
                                 "const reference",
                                 qtd::check_const_read(^^explicit_getter::open,
                                                       ^^explicit_getter::getOpen));
  }
}
