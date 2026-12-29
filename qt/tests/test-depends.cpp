#include <doctest/doctest.h>

#include <reflex/const_check.hpp>
#include <reflex/qt.hpp>

#include <QtCore/QString>
#include <QtCore/QVariant>

#include <functional>
#include <string>
#include <string_view>

namespace qt  = reflex::qt;
namespace qtd = reflex::qt::detail;

namespace depending
{
std::string               trace;
std::function<void(char)> on_step = [](char) {};

/** @brief a lower case letter for a listener, an upper case one for a slot */
void note(char what, int value)
{
  trace += what + std::to_string(value) + ' ';
  on_step(what);
}

void reset_trace()
{
  trace.clear();
  on_step = [](char) {};
}

struct box : qt::object<box>
{
  [[= qt::prop{}]] int                width  = 1;
  [[= qt::prop{}]] int                height = 2;
  [[= qt::prop{.write = false}]] int  pad    = 0;
  [[= qt::prop{.notify = false}]] int quiet  = 0;

  [[= qt::prop{}, = qt::depends<^^width, ^^height, ^^pad, ^^quiet>]] int area() const
  {
    return width * height + pad + quiet;
  }
  [[= qt::prop{.notify = false}, = qt::depends<^^area>]] int silent() const
  {
    return area() + 1;
  }
  [[= qt::prop{}, = qt::depends<^^silent, ^^width>]] int volume() const
  {
    return silent() * 10;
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

  [[= qt::listener<^^width>]] void onWidth(int value)
  {
    note('w', value);
  }
  [[= qt::listener<^^area>]] void onArea(int value)
  {
    note('a', value);
  }
  [[= qt::listener<^^silent>]] void onSilent(int value)
  {
    note('s', value);
  }
};

struct crate : qt::object<crate, box>
{
  [[= qt::prop{}]] int depth = 1;
  [[= qt::prop{}, = qt::depends<^^depth>]] int twice() const
  {
    return 2 * depth;
  }
};

struct sharing : qt::object<sharing>
{
  [[= qt::prop{}]] int x = 1;
  [[= qt::prop{}]] int y = 1;

  [[= qt::prop{}, = qt::depends<^^x, ^^y>]] int sum() const
  {
    return x + y;
  }
  [[= qt::notifier<^^x>, = qt::notifier<^^sum>]] signal<> changed{this};

  [[= qt::listener<^^sum>]] void onSum(int value)
  {
    note('l', value);
  }
};

struct sharing_value : qt::object<sharing_value>
{
  [[= qt::prop{}]] int x = 1;

  [[= qt::prop{}, = qt::depends<^^x>]] int twice() const
  {
    return 2 * x;
  }
  [[= qt::notifier<^^x>, = qt::notifier<^^twice>]] signal<int> any{this};
};

struct sharing_inputs : qt::object<sharing_inputs>
{
  [[= qt::prop{}]] int    x = 1;
  [[= qt::prop{}]] double y = 1;
  [[= qt::prop{}]] int    z = 1;

  [[= qt::prop{}, = qt::depends<^^x, ^^z>]] int sum() const
  {
    return x + z;
  }
  [[= qt::notifier<^^x>, = qt::notifier<^^y>, = qt::notifier<^^sum>]] signal<> changed{this};

  [[= qt::listener<^^x>]] void onX(int value)
  {
    note('x', value);
  }
  [[= qt::listener<^^y>]] void onY(double value)
  {
    note('y', int(value));
  }
  [[= qt::listener<^^sum>]] void onSum(int value)
  {
    note('l', value);
  }
};

struct sharing_dependents : qt::object<sharing_dependents>
{
  [[= qt::prop{}]] int width  = 1;
  [[= qt::prop{}]] int height = 1;

  [[= qt::prop{}, = qt::depends<^^width, ^^height>]] int area() const
  {
    return width * height;
  }
  [[= qt::prop{}, = qt::depends<^^width, ^^height>]] int half() const
  {
    return width + height;
  }
  [[= qt::notifier<^^area>, = qt::notifier<^^half>]] signal<> resized{this};
};

struct sharing_default : qt::object<sharing_default>
{
  [[= qt::prop{}]] int    x = 1;
  [[= qt::prop{}]] double y = 2;
  [[= qt::prop{}]] int    z = 3;
  [[= qt::notifier<^^x>, = qt::notifier<^^y>]] signal<qt::defaulted<int>> any{this, 42};

  [[= qt::listener<^^x>, = qt::listener<^^y>]] void both()
  {
    note('b', 0);
  }
};

template <typename T> struct pair_of : qt::object<pair_of<T>>
{
  [[= qt::prop{}]] T first{};
  [[= qt::prop{.name = "second"}]] T m_second{};

  [[= qt::prop{.name = "both"}, = qt::depends<^^first>, = qt::depends<^^m_second>]] T getBoth() const
  {
    return first + m_second;
  }
};

template <typename T> void observe(T& object)
{
  QObject::connect(&object, &box::width, [](int value) { note('W', value); });
  QObject::connect(&object, &box::height, [](int value) { note('H', value); });
  QObject::connect(
      &object, &box::propertyChanged<"area">, [](int value) { note('A', value); });
  QObject::connect(
      &object, &box::propertyChanged<"volume">, [](int value) { note('V', value); });
}

namespace bad
{
struct inherits : qt::object<inherits, box>
{
  [[= qt::prop{}, = qt::depends<^^box::width>]] int half() const
  {
    return width / 2;
  }
};
struct [[= qt::publish]] outsider
{
  [[= qt::prop{}]] int outside = 1;
};
struct many : qt::object<many>
{
  friend qt::access<many>;

  [[= qt::prop{}]] int                    plain  = 1;
  [[= qt::prop{.name = "renamed"}]] int   m_name = 1;
  [[= qt::prop{.read = false}]] int       hidden = 1;
  [[= qt::prop{.notify = false}]] int     silent = 1;
  [[= qt::prop{}]] int                    shared = 1;
  [[= qt::notifier<^^shared>]] signal<>   moved{this};

  [[= qt::prop{}, = qt::depends<^^plain>]] int computed() const
  {
    return plain;
  }
  [[= qt::prop{}, = qt::depends<^^plain>]] virtual int overridable() const
  {
    return plain;
  }

protected:
  [[= qt::prop{}]] int kept = 1;
};
template <int N> struct follows : qt::object<follows<N>, many>, outsider
{
  static consteval auto input() -> std::meta::info
  {
    constexpr std::meta::info inputs[] = {^^many::plain,
                                          ^^many::m_name,
                                          ^^many::hidden,
                                          ^^many::silent,
                                          ^^many::shared,
                                          ^^many::computed,
                                          ^^many::overridable,
                                          ^^outsider::outside};
    return inputs[N];
  }

  [[= qt::prop{}, = qt::depends<input()>]] int half() const
  {
    return 0;
  }
};
struct follows_kept : qt::object<follows_kept, many>
{
  [[= qt::prop{}, = qt::depends<^^kept>]] int half() const
  {
    return 0;
  }
};

struct out_of_order : qt::object<out_of_order>
{
  [[= qt::prop{}]] int width = 2;
  [[= qt::prop{}]] int area() const;
  [[= qt::prop{}]] int late() const;
};
struct itself : qt::object<itself>
{
  [[= qt::prop{}]] int area() const;
};
struct unpublished : qt::object<unpublished>
{
  int x = 0;
  [[= qt::prop{}, = qt::depends<^^x>]] int twice() const
  {
    return 2 * x;
  }
};
struct foreign : qt::object<foreign>
{
  [[= qt::prop{}, = qt::depends<^^box::width>]] int twice() const
  {
    return 2;
  }
};
struct constant_input : qt::object<constant_input>
{
  [[= qt::prop{.constant = true}]] int x = 0;
  [[= qt::prop{}, = qt::depends<^^x>]] int twice() const
  {
    return 2 * x;
  }
};
struct on_member : qt::object<on_member>
{
  [[= qt::prop{}]] int                     x = 0;
  [[= qt::prop{}, = qt::depends<^^x>]] int y = 0;
};
struct no_property : qt::object<no_property>
{
  [[= qt::prop{}]] int x = 0;
  [[= qt::depends<^^x>]] int twice() const
  {
    return 2 * x;
  }
};
struct on_gadget : qt::gadget<on_gadget>
{
  [[= qt::prop{}]] int x = 0;
  [[= qt::prop{}, = qt::depends<^^x>]] int twice() const
  {
    return 2 * x;
  }
};
struct constant : qt::object<constant>
{
  [[= qt::prop{}]] int x = 0;
  [[= qt::prop{.constant = true}, = qt::depends<^^x>]] int twice() const
  {
    return 2 * x;
  }
};
struct ranged : qt::object<ranged>
{
  [[= qt::prop{}]] int level = 1;
  [[= qt::prop{}, = qt::depends<^^level>]] virtual int range() const
  {
    return level;
  }
};
struct widened : qt::object<widened, ranged>
{
  [[= qt::prop{}]] int radius = 1;
  [[= qt::prop{}, = qt::depends<^^radius>]] int range() const override
  {
    return level * radius;
  }
};
struct same_input : qt::object<same_input, ranged>
{
  [[= qt::prop{}, = qt::depends<^^ranged::level>]] int range() const override
  {
    return 2 * level;
  }
};
struct between : qt::object<between, ranged>
{
  [[= qt::prop{.notify = false}]] int range() const override
  {
    return 0;
  }
};
struct below : qt::object<below, between>
{
  [[= qt::prop{}]] int radius = 1;
  [[= qt::prop{}, = qt::depends<^^radius>]] int range() const override
  {
    return radius;
  }
};
struct member_between : qt::object<member_between, ranged>
{
  [[= qt::prop{.name = "range"}]] int m_range = 4;
};
struct below_member : qt::object<below_member, member_between>
{
  [[= qt::prop{}]] int radius = 1;
  [[= qt::prop{}, = qt::depends<^^radius>]] int range() const override
  {
    return radius;
  }
};
struct nothing : qt::object<nothing>
{
  [[= qt::prop{}, = qt::depends<>]] int two() const
  {
    return 2;
  }
};
}
}

namespace depending
{
struct siege : qt::object<siege>
{
  [[= qt::prop{}]] int lives   = 2;
  [[= qt::prop{}]] int spawned = 0;
  [[= qt::prop{}]] int gold    = 0;

  int reads = 0;

  [[= qt::prop{.compare = true}, = qt::depends<^^lives, ^^spawned>]] bool cleared()
  {
    ++reads;
    return lives > 0 and spawned > 2;
  }
  [[= qt::prop{}, = qt::depends<^^cleared>]] int after()
  {
    return cleared() ? 1 : 0;
  }
  [[= qt::prop{}, = qt::depends<^^cleared, ^^gold>]] int both()
  {
    return after() * 10 + gold;
  }
  [[= qt::prop{.compare = true}, = qt::depends<^^lives>]] int half() const
  {
    return lives / 2;
  }
  [[= qt::notifier<^^gold>, = qt::notifier<^^half>]] signal<> shared{this};

  [[= qt::listener<^^cleared>]] void onCleared(bool value)
  {
    note('l', value);
  }
  [[= qt::setter<^^lives>]] void setLives(int value)
  {
    if(body)
    {
      return body(*this, value);
    }
    lives = value;
  }
  [[= qt::resetter<^^spawned>]] void clearSpawned()
  {
    spawned = 0;
  }

  void spawn(int count)
  {
    change(spawned, count);
  }
  void settle(int to_lives, int to_spawned, int to_gold)
  {
    change(lives, to_lives, spawned, to_spawned, gold, to_gold);
  }

  std::function<void(siege&, int)> body;
};

struct compared_chain : qt::object<compared_chain>
{
  [[= qt::prop{.write = false}]] int x = 0;
  [[= qt::prop{.write = false}]] int y = 0;

  [[= qt::prop{.compare = true}, = qt::depends<^^x, ^^y>]] int sum() const
  {
    return x + y;
  }
  [[= qt::prop{.compare = true}, = qt::depends<^^sum>]] int third() const
  {
    return sum() / 3;
  }

  void toX(int value)
  {
    change(x, value);
  }
  void toY(int value)
  {
    change(y, value);
  }
};

struct mixed_sharing : qt::object<mixed_sharing>
{
  [[= qt::prop{}]] int x = 4;
  [[= qt::prop{}]] int y = 4;

  [[= qt::prop{.compare = true}, = qt::depends<^^y>]] int half() const
  {
    return y / 2;
  }
  [[= qt::prop{.compare = true}, = qt::depends<^^y>]] int third() const
  {
    return y / 3;
  }
  [[= qt::notifier<^^x>, = qt::notifier<^^y>, = qt::notifier<^^half>, = qt::notifier<^^third>]]
  signal<> any{this};

  void both(int to_x, int to_y)
  {
    change(x, to_x, y, to_y);
  }
};

struct valued_sharing : qt::object<valued_sharing>
{
  [[= qt::prop{.write = false}]] int    x = 1;
  [[= qt::prop{.write = false}]] double y = 1;

  [[= qt::prop{.compare = true}, = qt::depends<^^y>]] double floor() const
  {
    return int(y);
  }
  [[= qt::notifier<^^x>, = qt::notifier<^^y>, = qt::notifier<^^floor>]]
  signal<qt::defaulted<int>> any{this, 42};

  void both(double to_y, int to_x)
  {
    change(y, to_y, x, to_x);
  }
};

namespace bad
{
struct compared_member : qt::object<compared_member>
{
  [[= qt::prop{.compare = true}]] int x = 0;
};
struct compared_alone : qt::object<compared_alone>
{
  [[= qt::prop{.notify = false, .compare = true}]] int x() const
  {
    return 0;
  }
};
struct uncomparable
{
};
struct compared_opaque : qt::object<compared_opaque>
{
  [[= qt::prop{}]] int x = 0;
  [[= qt::prop{.compare = true}, = qt::depends<^^x>]] uncomparable y() const
  {
    return {};
  }
};
struct compared_view : qt::object<compared_view>
{
  [[= qt::prop{}]] int x = 0;
  [[= qt::prop{.compare = true}, = qt::depends<^^x>]] QStringView y() const
  {
    return {};
  }
};
struct compared_pointer : qt::object<compared_pointer>
{
  [[= qt::prop{}]] int x = 0;
  [[= qt::prop{.compare = true}, = qt::depends<^^x>]] QObject* y() const
  {
    return {};
  }
};
template <typename T> struct compared_text : qt::object<compared_text<T>>
{
  [[= qt::prop{}]] int x = 0;
  [[= qt::prop{.compare = true}, = qt::depends<^^x>]] T y() const
  {
    return {};
  }
};
}
}

namespace depending::bad
{
[[= qt::depends<^^out_of_order::late>]] int out_of_order::area() const
{
  return width;
}
[[= qt::depends<^^out_of_order::width>]] int out_of_order::late() const
{
  return width;
}
[[= qt::depends<^^itself::area>]] int itself::area() const
{
  return 1;
}
}

namespace depending
{
struct two_ranges : qt::object<two_ranges>
{
  [[= qt::prop{}]] int level = 1;
  [[= qt::prop{}, = qt::depends<^^level>]] virtual int range() const
  {
    return level;
  }
  virtual int range()
  {
    return 0;
  }
};
struct other_range : qt::object<other_range, two_ranges>
{
  using two_ranges::range;

  [[= qt::prop{}]] int radius = 1;
  [[= qt::prop{}, = qt::depends<^^radius>]] int range() override
  {
    return radius;
  }
};
struct ranged_value : qt::gadget<ranged_value>
{
  virtual ~ranged_value() = default;

  [[= qt::prop{}]] virtual int range() const
  {
    return 1;
  }
};
struct beside_value
    : qt::object<beside_value>
    , ranged_value
{
  [[= qt::prop{.constant = true}]] int range() const override
  {
    return 2;
  }
};
struct unread : qt::object<unread>
{
  [[= qt::prop{.read = false}]] int level = 1;
  [[= qt::getter<^^level>]] virtual int getLevel() const
  {
    return level;
  }
};
struct constant_range : qt::object<constant_range, bad::ranged>
{
  [[= qt::prop{.constant = true}]] int range() const override
  {
    return 7;
  }
};
struct named_range : qt::object<named_range, bad::ranged>
{
  [[= qt::prop{}]] int radius = 1;
  [[= qt::prop{.name = "reach"}, = qt::depends<^^radius>]] int range() const override
  {
    return radius;
  }
};
struct own_input : qt::object<own_input, bad::ranged>
{
  [[= qt::prop{}]] int radius = 1;

  [[= qt::listener<^^radius>]] void widen()
  {
    announce<"range">();
  }

  int range() const override
  {
    return level * radius;
  }
};

/** @brief annotated in the class and defined outside, as a header and its source are */
struct split : qt::object<split>
{
  [[= qt::prop{}]] int                         width = 2;
  [[= qt::prop{}, = qt::depends<^^width>]] int area() const;
  [[= qt::prop{}, = qt::depends<^^area>]] int  cost() const;
};
int split::area() const
{
  return width * width;
}
int split::cost() const
{
  return 10 * area();
}
template <typename T> struct split_of : qt::object<split_of<T>>
{
  [[= qt::prop{}]] T                         width{};
  [[= qt::prop{}, = qt::depends<^^width>]] T area() const;
  [[= qt::prop{}, = qt::depends<^^area>]] T  cost() const;
};
template <typename T> T split_of<T>::area() const
{
  return width * width;
}
template <typename T> T split_of<T>::cost() const
{
  return 10 * area();
}

/** @brief what the message for each kind of inherited input tells to write */
struct followed : qt::object<followed, bad::many>, bad::outsider
{
  using many = bad::many;

  followed()
  {
    connect(this, &many::plain, this, [this] { announce<"half">(); });
    connect(this, &many::m_name, this, [this] { announce<"half">(); });
    connect(this, &many::propertyChanged<"hidden">, this, [this] { announce<"half">(); });
    connect(this, &many::moved, this, [this] { announce<"half">(); });
    connect(this, &many::propertyChanged<"kept">, this, [this] { announce<"half">(); });
  }

  void write_silent(int value)
  {
    set(silent, value);
    announce<"half">();
  }
  void write_outside(int value)
  {
    outside = value;
    announce<"half">();
  }

  [[= qt::prop{}]] int half() const
  {
    return (plain + m_name + hidden + silent + shared + kept + outside) / 2;
  }
  [[= qt::notifier<^^half>]] signal<int> halfChanged{this};
};
struct followed_getters : qt::object<followed_getters, bad::many>
{
  followed_getters()
  {
    using many = bad::many;
    connect(this, &many::propertyChanged<"computed">, this, [this] { announce<"twice">(); });
    connect(this, &many::propertyChanged<"overridable">, this, [this] { announce<"twice">(); });
  }

  [[= qt::prop{}]] int twice() const
  {
    return computed() + overridable();
  }
  [[= qt::notifier<^^twice>]] signal<int> twiceChanged{this};
};
}

using namespace depending;

TEST_CASE("a write announces what depends on the property, once each and in order")
{
  reset_trace();
  box b;
  observe(b);

  b.set(b.width, 3);
  CHECK(trace == "w3 W3 a6 A6 s7 V70 ");
  trace.clear();
  b.set(b.width, 3);
  CHECK(trace.empty());
  b.setProperty<"height">(3);
  CHECK(trace == "H3 a9 A9 s10 V100 ");
  trace.clear();
  CHECK(b.QObject::setProperty("width", 4));
  CHECK(trace == "w4 W4 a12 A12 s13 V130 ");
}

TEST_CASE("a setter and a resetter of a dependent property announce through its inputs")
{
  reset_trace();
  box b;
  observe(b);

  b.setProperty<"area">(5);
  CHECK(trace == "w5 W5 a10 A10 s11 V110 H1 a5 A5 s6 V60 ");
  trace.clear();
  b.resetProperty<"area">();
  CHECK(trace == "w0 W0 a0 A0 s1 V10 ");
}

TEST_CASE("announce and propertyChanged reach the dependents")
{
  reset_trace();
  box b;
  observe(b);

  b.pad = 4;
  b.announce(b.pad);
  CHECK(trace == "a6 A6 s7 V70 ");
  trace.clear();
  b.propertyChanged<"pad">(4);
  CHECK(trace == "a6 A6 s7 V70 ");
  trace.clear();
  b.announce<"area">();
  CHECK(trace == "a6 A6 s7 V70 ");
  trace.clear();

  b.quiet = 1;
  b.announce(b.quiet);
  CHECK(trace == "a7 A7 s8 V80 ");
  trace.clear();
  b.set(b.quiet, 2);
  CHECK(trace == "a8 A8 s9 V90 ");
}

TEST_CASE("several properties announced together are one change")
{
  reset_trace();
  box b;
  observe(b);
  b.width  = 3;
  b.height = 5;

  SUBCASE("by member, in argument order, what depends on them once")
  {
    b.announce(b.width, b.height);
    CHECK(trace == "w3 W3 H5 a15 A15 s16 V160 ");
    trace.clear();
    b.announce(b.height, b.width);
    CHECK(trace == "H5 w3 W3 a15 A15 s16 V160 ");
  }
  SUBCASE("by name")
  {
    b.announce<"height", "width">();
    CHECK(trace == "H5 w3 W3 a15 A15 s16 V160 ");
  }
  SUBCASE("a named property that depends on another is not announced again")
  {
    b.announce<"width", "area">();
    CHECK(trace == "w3 W3 a15 A15 s16 V160 ");
    trace.clear();
    b.announce<"volume", "area", "width">();
    CHECK(trace == "V160 a15 A15 w3 W3 s16 ");
  }
  SUBCASE("the same property twice is announced once")
  {
    b.announce(b.height, b.height);
    CHECK(trace == "H5 a15 A15 s16 V160 ");
    trace.clear();
    b.announce<"height", "width", "height">();
    CHECK(trace == "H5 w3 W3 a15 A15 s16 V160 ");
  }
  SUBCASE("three, one of them without a signal")
  {
    b.quiet = 1;
    b.announce(b.quiet, b.pad, b.height);
    CHECK(trace == "H5 a16 A16 s17 V170 ");
  }
}

TEST_CASE("properties of a base and of the derived class are announced together")
{
  reset_trace();
  crate c;
  observe(c);
  QObject::connect(&c, &crate::depth, [](int value) { note('D', value); });
  QObject::connect(&c, &crate::propertyChanged<"twice">, [](int value) { note('T', value); });
  c.depth = 4;
  c.width = 3;
  c.announce(c.depth, c.width);
  CHECK(trace == "D4 w3 W3 a6 A6 s7 V70 T8 ");
  trace.clear();
  c.announce<"width", "depth", "height">();
  CHECK(trace == "w3 W3 D4 H2 a6 A6 s7 V70 T8 ");
}

TEST_CASE("a signal without a value shared in one change is emitted once, after the listeners")
{
  reset_trace();
  sharing_inputs s;
  QObject::connect(&s, &sharing_inputs::changed, [] { note('C', 0); });
  QObject::connect(&s, &sharing_inputs::z, [](int value) { note('Z', value); });
  s.announce(s.x, s.y);
  CHECK(trace == "x1 y1 l2 C0 ");
  trace.clear();
  s.announce(s.y, s.z);
  CHECK(trace == "y1 Z1 l2 C0 ");
  trace.clear();
  s.announce<"sum", "x", "y">();
  CHECK(trace == "l2 x1 y1 C0 ");

  reset_trace();
  sharing_value v;
  QObject::connect(&v, &sharing_value::any, [](int value) { note('N', value); });
  v.announce<"twice", "x">();
  CHECK(trace == "N2 N1 ");
}

TEST_CASE("a signal that two dependents share is emitted once, after the last of them")
{
  reset_trace();
  sharing_dependents s;
  QObject::connect(&s, &sharing_dependents::resized, [] { note('R', 0); });
  s.announce(s.width, s.height);
  CHECK(trace == "R0 ");
}

TEST_CASE("a shared signal that carries the value of one property is emitted for that one")
{
  reset_trace();
  sharing_default s;
  QObject::connect(&s, &sharing_default::any, [](int value) { note('A', value); });
  s.announce(s.x, s.y);
  CHECK(trace == "b0 A1 b0 A42 ");
  trace.clear();
  s.announce(s.y, s.x);
  CHECK(trace == "b0 b0 A1 ");
  trace.clear();
  s.announce(s.y, s.z);
  CHECK(trace == "b0 A42 ");
}

TEST_CASE("a slot may announce again, and the outer change goes on after")
{
  reset_trace();
  box b;
  observe(b);
  bool nested = false;
  on_step     = [&](char step)
  {
    if(step == 'W' and not nested)
    {
      nested = true;
      b.announce(b.width, b.height);
    }
  };
  b.announce(b.width, b.height);
  CHECK(trace == "w1 W1 w1 W1 H2 a2 A2 s3 V30 H2 a2 A2 s3 V30 ");
  reset_trace();
}

TEST_CASE("a derived class announces the dependents of its base and its own")
{
  reset_trace();
  crate c;
  observe(c);
  int twice = 0;
  QObject::connect(&c, &crate::propertyChanged<"twice">, [&](int value) { twice = value; });

  c.set(c.width, 3);
  CHECK(trace == "w3 W3 a6 A6 s7 V70 ");
  CHECK(twice == 0);
  c.set(c.depth, 5);
  CHECK(twice == 10);
}

TEST_CASE("a shared signal without a value is emitted once, one with a value for each")
{
  reset_trace();
  sharing s;
  QObject::connect(&s, &sharing::changed, [] { note('C', 0); });
  s.set(s.x, 2);
  CHECK(trace == "l3 C0 ");
  trace.clear();
  s.set(s.y, 2);
  CHECK(trace == "l4 C0 ");

  reset_trace();
  sharing_value v;
  QObject::connect(&v, &sharing_value::any, [](int value) { note('N', value); });
  v.set(v.x, 2);
  CHECK(trace == "N2 N4 ");
}

TEST_CASE("a property used as a slot announces the dependents")
{
  reset_trace();
  box source;
  box target;
  observe(target);
  QObject::connect(&source, &box::pad, &target, &box::width);
  source.propertyChanged<"pad">(4);
  CHECK(trace.contains("w4 W4 a8 A8 s9 V90 "));
}

TEST_CASE("two objects connected both ways settle")
{
  reset_trace();
  box a;
  box b;
  QObject::connect(&a, &box::width, &b, &box::width);
  QObject::connect(&b, &box::width, &a, &box::width);
  int from_a = 0;
  int from_b = 0;
  QObject::connect(&a, &box::propertyChanged<"area">, [&](int) { ++from_a; });
  QObject::connect(&b, &box::propertyChanged<"area">, [&](int) { ++from_b; });
  a.set(a.width, 7);
  CHECK(b.width == 7);
  CHECK(from_a == 1);
  CHECK(from_b == 1);
  b.setProperty<"area">(9);
  CHECK(a.width == 9);
  CHECK(from_a == 2);
  CHECK(from_b == 3);
}

TEST_CASE("a slot writing an input again announces the latest value twice")
{
  reset_trace();
  box b;
  observe(b);
  on_step = [&b, once = false](char step) mutable
  {
    if(step == 'W' and not once)
    {
      once = true;
      b.set(b.width, 9);
    }
  };
  b.set(b.width, 3);
  CHECK(trace == "w3 W3 w9 W9 a18 A18 s19 V190 a18 A18 s19 V190 ");
}

TEST_CASE("a slot of an input may write the dependent property back")
{
  reset_trace();
  box b;
  int areas = 0;
  QObject::connect(&b, &box::width, [&b](int value) { b.setProperty<"area">(value * 2 > 20 ? 20 : value * 2); });
  QObject::connect(&b, &box::propertyChanged<"area">, [&](int) { ++areas; });
  b.set(b.width, 3);
  CHECK(b.width == 20);
  CHECK(b.height == 1);
  CHECK(b.property<"area">() == 20);
  CHECK(areas > 0);
}

TEST_CASE("the object may be deleted at any step")
{
  using start = void (*)(box&);
  constexpr start starts[] = {
      [](box& b) { b.set(b.width, 3); },
      [](box& b) { b.setProperty<"width">(3); },
      [](box& b) { b.QObject::setProperty("width", 3); },
      [](box& b) { b.width = 3; b.announce(b.width); },
      [](box& b) { b.width = 3; b.announce<"width">(); },
  };
  constexpr start by_hand = [](box& b) { b.width = 3; b.propertyChanged<"width">(3); };

  const auto run = [](start from, std::string_view steps)
  {
    for(char at : steps)
    {
      reset_trace();
      auto* const object  = new box;
      bool        deleted = false;
      observe(*object);
      on_step = [&, at](char step)
      {
        if(step == at)
        {
          deleted = true;
          delete object;
        }
      };
      from(*object);
      CAPTURE(at);
      CHECK(deleted);
      CHECK(trace.find(at) == trace.find_last_of("wWHaAsV"));
    }
  };
  for(auto from : starts)
  {
    run(from, "wWaAsV");
  }
  run(by_hand, "WaAsV");
  run([](box& b) { b.announce(b.width, b.height); }, "wWHaAsV");
  run([](box& b) { b.announce<"width", "height">(); }, "wWHaAsV");
  reset_trace();
}

TEST_CASE("a class template names its inputs, and Qt knows both by their published names")
{
  pair_of<QString> p;
  QString          both;
  QObject::connect(&p,
                   &pair_of<QString>::template propertyChanged<"both">,
                   [&](QString const& value) { both = value; });
  p.set(p.first, QString{"a"});
  p.set(p.m_second, QString{"b"});
  CHECK(both == "ab");
  CHECK(p.QObject::property("both").toString() == "ab");
}

TEST_CASE("a getter annotated in the class may be defined outside it")
{
  const auto check = [](auto& object, auto observe_cost)
  {
    int cost = 0;
    observe_cost([&](int value) { cost = value; });
    object.set(object.width, 3);
    CHECK(cost == 90);
  };
  split s;
  check(s, [&](auto slot) { QObject::connect(&s, &split::propertyChanged<"cost">, slot); });
  split_of<int> t;
  check(t,
        [&](auto slot)
        { QObject::connect(&t, &split_of<int>::template propertyChanged<"cost">, slot); });
}

TEST_CASE("the advice for each kind of inherited input works when followed")
{
  followed f;
  int      count = 0;
  int      half  = 0;
  REQUIRE(QObject::connect(&f,
                           &followed::halfChanged,
                           [&](int value)
                           {
                             half = value;
                             ++count;
                           }));
  f.set(f.plain, 11);
  CHECK(half == 8);
  f.set(f.m_name, 11);
  f.set(f.hidden, 11);
  f.set(f.shared, 11);
  f.setProperty<"kept">(11);
  CHECK(count == 5);
  f.write_silent(11);
  f.write_outside(11);
  CHECK(count == 7);
  CHECK(half == 38);

  followed_getters g;
  count = 0;
  REQUIRE(QObject::connect(&g, &followed_getters::twiceChanged, [&](int value) { half = value; ++count; }));
  g.set(g.plain, 4);
  CHECK(count == 2);
  CHECK(half == 8);
}

TEST_CASE("the message for an inherited input fits the input")
{
  namespace bad = depending::bad;
  consteval
  {
    const auto advice = [](std::meta::info input)
    { return qtd::follow_advice(parent_of(input), input, "half"); };
    const std::string call = ", this, [this] { announce<\"half\">(); })";
    const std::string from = "connect(this, &depending::bad::many::";

    if(advice(^^bad::many::plain) != from + "plain" + call
       or advice(^^bad::many::m_name) != from + "m_name" + call
       or advice(^^bad::many::hidden) != from + "propertyChanged<\"hidden\">" + call
       or advice(^^bad::many::shared) != from + "moved" + call
       or advice(^^bad::many::computed) != from + "propertyChanged<\"computed\">" + call
       or advice(^^bad::many::overridable) != from + "propertyChanged<\"overridable\">" + call
       or advice(^^bad::many::silent)
              != "call announce<\"half\">() after each write of silent, which has no signal to "
                 "connect to"
       or advice(^^bad::outsider::outside)
              != "call announce<\"half\">() after each write of outside, which has no signal to "
                 "connect to")
    {
      throw "an advice changed";
    }

    REFLEX_CONSTEVAL_THROWS_WITH(
        "in place of qt::depends, and connect(this, &depending::bad::many::plain, this",
        qtd::validate_properties(^^bad::follows<0>));
    REFLEX_CONSTEVAL_THROWS_WITH("in place of qt::depends, and call announce<\"half\">() after each "
                                 "write of silent",
                                 qtd::validate_properties(^^bad::follows<3>));
    REFLEX_CONSTEVAL_THROWS_WITH("connect(this, &depending::bad::many::propertyChanged<\"overridable"
                                 "\">, this",
                                 qtd::validate_properties(^^bad::follows<6>));
    REFLEX_CONSTEVAL_THROWS_WITH("a property of its base depending::bad::outsider",
                                 qtd::validate_properties(^^bad::follows<7>));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "connect(this, &depending::bad::many::propertyChanged<\"kept\">, this",
        qtd::validate_properties(^^bad::follows_kept));
  }
}

static void observe(depending::siege& s)
{
  using depending::siege;
  QObject::connect(&s, &siege::lives, [](int value) { note('L', value); });
  QObject::connect(&s, &siege::spawned, [](int value) { note('S', value); });
  QObject::connect(&s, &siege::propertyChanged<"cleared">, [](bool value) { note('C', value); });
  QObject::connect(&s, &siege::propertyChanged<"after">, [](int value) { note('A', value); });
  QObject::connect(&s, &siege::propertyChanged<"both">, [](int value) { note('B', value); });
  QObject::connect(&s, &siege::shared, [] { note('R', 0); });
}

TEST_CASE("a compared dependent is told when it differs, and so is what depends on it")
{
  depending::siege s;
  observe(s);
  reset_trace();
  s.set(s.spawned, 1);
  CHECK(trace == "S1 ");
  trace.clear();
  s.set(s.spawned, 3);
  CHECK(trace == "S3 l1 C1 A1 B10 ");
  trace.clear();
  s.spawn(4);
  CHECK(trace == "S4 ");
  trace.clear();
  s.settle(2, 5, 7);
  CHECK(trace == "S5 R0 B17 ");
  trace.clear();
  s.reset(s.spawned);
  CHECK(trace == "S0 l0 C0 A0 B7 ");
  trace.clear();
  s.setProperty<"lives">(4);
  CHECK(trace == "L4 R0 ");
  trace.clear();
  s.announce(s.spawned);
  CHECK(trace == "S0 l0 C0 A0 B7 ");
  trace.clear();
  s.announce(s.spawned, s.lives);
  CHECK(trace == "S0 L4 l0 C0 A0 B7 R0 ");
  trace.clear();
  s.announce<"cleared">();
  CHECK(trace == "l0 C0 A0 B7 ");
}

TEST_CASE("a write of the value a member has reads no compared dependent")
{
  depending::siege s;
  s.set(s.spawned, 0);
  s.spawn(0);
  s.settle(2, 0, 0);
  CHECK(s.reads == 0);
  s.set(s.spawned, 1);
  CHECK(s.reads == 2);
}

TEST_CASE("the last value told of a compared dependent is the one it has")
{
  using depending::siege;
  struct row
  {
    char const*                      name;
    std::function<void(siege&, int)> body;
    std::string_view                 told;
  };
  const row rows[] = {
      {"another input changed, then back",
       [](siege& self, int)
       {
         self.spawn(5);
         self.lives = 0;
       }, "S5 l1 C1 A1 B10 L0 l0 C0 A0 B0 R0 "},
      {"told by the setter, and it stands",
       [](siege& self, int)
       {
         self.spawn(5);
         self.lives = 1;
       }, "S5 l1 C1 A1 B10 L1 R0 "},
      {"assigned before change",
       [](siege& self, int)
       {
         self.lives = 0;
         self.spawn(5);
       }, "S5 L0 R0 "},
      {"announced by the setter",
       [](siege& self, int)
       {
         self.spawned = 5;
         self.announce<"cleared">();
         self.lives = 1;
       }, "l1 C1 A1 B10 L1 R0 "},
      {"assigned, then clamped with change",
       [](siege& self, int value)
       {
         self.lives = value;
         self.settle(8, 0, 0);
       }, "L8 R0 "},
      {"assigned, then clamped with set",
       [](siege& self, int value)
       {
         self.lives = value;
         if(value > 8)
         {
           self.set(self.lives, 8);
         }
       }, "L8 R0 "},
      {"assigned, another input changed, then put back",
       [](siege& self, int)
       {
         self.lives = 0;
         self.spawn(5);
         self.lives = 2;
       }, "S5 l1 C1 A1 B10 "},
  };
  for(auto const& [name, body, told] : rows)
  {
    CAPTURE(name);
    siege s;
    s.body = body;
    observe(s);
    reset_trace();
    s.set(s.lives, 9);
    CHECK(trace == told);
  }
}

TEST_CASE("a slot that writes another input leaves a compared dependent told right")
{
  depending::siege s;
  int              last = 0;
  QObject::connect(&s, &depending::siege::propertyChanged<"cleared">, [&](bool value) { last = value; });
  QObject::connect(&s,
                   &depending::siege::spawned,
                   [&](int value) { s.settle(value == 5 ? 0 : 1, value, 0); });
  observe(s);
  reset_trace();
  s.spawn(5);
  CHECK(last == s.cleared());
  CHECK(trace == "L0 l0 C0 A0 B0 R0 S5 ");
  trace.clear();
  s.settle(1, 6, 0);
  CHECK(last == s.cleared());
  CHECK(trace == "L1 S6 l1 C1 A1 B10 ");
}

TEST_CASE("a compared dependent is told although a slot told its input")
{
  using depending::compared_chain;
  compared_chain c;
  QObject::connect(&c, &compared_chain::x, [&] { c.toY(1); });
  QObject::connect(&c, &compared_chain::propertyChanged<"sum">, [](int value) { note('S', value); });
  QObject::connect(&c, &compared_chain::propertyChanged<"third">, [](int value) { note('T', value); });
  reset_trace();
  c.toX(3);
  CHECK(trace == "S4 T1 ");
}

TEST_CASE("a signal that a compared dependent shares is emitted when another sharer is told")
{
  depending::mixed_sharing m;
  QObject::connect(&m, &depending::mixed_sharing::any, [] { note('R', 0); });
  const auto told = [&](auto&& write)
  {
    reset_trace();
    write();
    return trace;
  };
  CHECK(told([&] { m.set(m.y, 5); }) == "R0 ");
  CHECK(told([&] { m.set(m.y, 6); }) == "R0 ");
  CHECK(told([&] { m.both(1, 7); }) == "R0 ");
  CHECK(told([&] { m.both(2, 9); }) == "R0 ");
  CHECK(told([&] { m.both(3, 9); }) == "R0 ");
  CHECK(told([&] { m.both(3, 9); }) == "");
  CHECK(told([&] { m.both(4, 8); }) == "R0 ");
  CHECK(told([&] { m.both(5, 9); }) == "R0 ");

  depending::valued_sharing v;
  QObject::connect(&v, &depending::valued_sharing::any, [](int value) { note('A', value); });
  CHECK(told([&] { v.both(1.5, 2); }) == "A2 ");
  CHECK(told([&] { v.both(1.7, 2); }) == "A42 ");
  CHECK(told([&] { v.both(2.5, 3); }) == "A3 A42 ");
}

TEST_CASE("the object may be deleted at any step of a change that compares")
{
  const auto deleted_at = [](char at, auto&& write)
  {
    auto* const s       = new depending::siege;
    bool        deleted = false;
    s->lives            = 0;
    s->spawned          = 5;
    observe(*s);
    reset_trace();
    on_step = [&, at](char step)
    {
      if(step == at)
      {
        deleted = true;
        delete s;
      }
    };
    write(*s);
    CAPTURE(at);
    CHECK(deleted);
    CHECK(trace.find(at) == trace.find_last_of("LSlCABR"));
    reset_trace();
  };
  for(char at : std::string_view{"LSlCABR"})
  {
    deleted_at(at, [](depending::siege& s) { s.settle(4, 6, 1); });
  }
  for(char at : std::string_view{"LlCABR"})
  {
    deleted_at(at, [](depending::siege& s) { s.set(s.lives, 4); });
  }
}

TEST_CASE("a comparison that cannot be made is rejected by name")
{
  namespace bad = depending::bad;
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH("the property x is declared .compare = true, and is a data member, "
                                 "which set and change compare already; drop the flag",
                                 qtd::validate_properties(^^bad::compared_member));
    REFLEX_CONSTEVAL_THROWS_WITH("the property x is declared .compare = true, and carries no "
                                 "qt::depends, so no input announces it",
                                 qtd::validate_properties(^^bad::compared_alone));
    REFLEX_CONSTEVAL_THROWS_WITH("the property y is declared .compare = true, and its type "
                                 "depending::bad::uncomparable has no operator==",
                                 qtd::validate_properties(^^bad::compared_opaque));
    REFLEX_CONSTEVAL_THROWS_WITH("the property y is declared .compare = true, and its type "
                                 "QStringView is a view of what the write may free",
                                 qtd::validate_properties(^^bad::compared_view));
    REFLEX_CONSTEVAL_THROWS_WITH("is a view of what the write may free; return a value that owns it",
                                 qtd::validate_properties(^^bad::compared_text<char const*>));
    REFLEX_CONSTEVAL_THROWS_WITH("is a view of what the write may free",
                                 qtd::validate_properties(^^bad::compared_text<char16_t*>));
    REFLEX_CONSTEVAL_THROWS_WITH("is a view of what the write may free",
                                 qtd::validate_properties(^^bad::compared_text<QChar const*>));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^bad::compared_pointer));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^depending::siege));
  }
}

TEST_CASE("only a getter that Qt reads through makes a property overridable")
{
  using enum qtd::accessor_kind;
  using namespace depending;
  static_assert(qtd::accessor_kind_of(^^bad::ranged, ^^bad::ranged::range) == overridable);
  static_assert(qtd::accessor_kind_of(^^bad::below_member, ^^bad::below_member::range)
                == overriding);
  static_assert(qtd::accessor_kind_of(^^constant_range, ^^constant_range::range) == overriding);
  static_assert(qtd::accessor_kind_of(^^named_range, ^^named_range::range) == overridable);
  static_assert(qtd::accessor_kind_of(^^beside_value, ^^beside_value::range) == overridable);
  static_assert(qtd::accessor_kind_of(^^unread, ^^unread::level) == plain);
}

TEST_CASE("an override computed from other inputs than its base says so once")
{
  namespace bad = depending::bad;
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the property range of widened overrides the one of ranged, and both carry qt::depends; Qt "
        "shows the override alone, which hears nothing of the inputs of the base: drop prop{} and "
        "qt::depends from the override, and call announce<\"range\">() after a change of an input of "
        "its own",
        qtd::validate_properties(^^bad::widened));
    REFLEX_CONSTEVAL_THROWS_WITH("the property range of same_input overrides the one of ranged",
                                 qtd::validate_properties(^^bad::same_input));
    REFLEX_CONSTEVAL_THROWS_WITH("the property range of below overrides the one of ranged",
                                 qtd::validate_properties(^^bad::below));
    REFLEX_CONSTEVAL_THROWS_WITH("the property range of below_member overrides the one of ranged",
                                 qtd::validate_properties(^^bad::below_member));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^bad::between));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^depending::other_range));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^depending::constant_range));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^depending::named_range));
  }

  depending::own_input o;
  int                  told = 0;
  REQUIRE(QObject::connect(
      &o, &depending::own_input::propertyChanged<"range">, [&told](int value) { told = value; }));
  o.setProperty<"level">(3);
  CHECK(told == 3);
  o.setProperty<"radius">(5);
  CHECK(told == 15);
}

TEST_CASE("a depends annotation that cannot be honoured is rejected by name")
{
  namespace bad = depending::bad;
  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^box));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the property half of inherits depends on width, a property of its base depending::box, "
        "which announces nothing of a derived class; annotate a signal with qt::notifier<^^half> in "
        "place of qt::depends, and connect(this, &depending::box::width, this, [this] { "
        "announce<\"half\">(); })",
        qtd::validate_properties(^^bad::inherits));
    REFLEX_CONSTEVAL_THROWS_WITH("which is no property of unpublished; annotate it with prop{}",
                                 qtd::validate_properties(^^bad::unpublished));
    REFLEX_CONSTEVAL_THROWS_WITH("which is no property of foreign",
                                 qtd::validate_properties(^^bad::foreign));
    REFLEX_CONSTEVAL_THROWS_WITH("the property twice of constant_input depends on x, which is "
                                 "constant and never changes",
                                 qtd::validate_properties(^^bad::constant_input));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the property area of out_of_order depends on late, which is not declared above it; write "
        "qt::depends on the declaration in the class, below its inputs",
        qtd::validate_properties(^^bad::out_of_order));
    REFLEX_CONSTEVAL_THROWS_WITH("depends on area, which is not declared above it",
                                 qtd::validate_properties(^^bad::itself));
    REFLEX_CONSTEVAL_THROWS_WITH("the data member y of on_member carries qt::depends",
                                 qtd::validate_properties(^^bad::on_member));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the member function twice of no_property carries qt::depends and is no property",
        qtd::validate_properties(^^bad::no_property));
    REFLEX_CONSTEVAL_THROWS_WITH("a gadget has no signals to announce it with",
                                 qtd::validate_properties(^^bad::on_gadget));
    REFLEX_CONSTEVAL_THROWS_WITH("carries qt::depends and is declared .constant = true",
                                 qtd::validate_properties(^^bad::constant));
    REFLEX_CONSTEVAL_THROWS_WITH("the property two of nothing carries an empty qt::depends<>",
                                 qtd::validate_properties(^^bad::nothing));
  }
}
