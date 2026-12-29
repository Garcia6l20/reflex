#include <doctest/doctest.h>

#include <reflex/const_check.hpp>
#include <reflex/qt.hpp>

#include <QtCore/QMetaProperty>
#include <QtCore/QString>
#include <QtCore/QTimer>
#include <QtCore/QVariant>

#include <algorithm>
#include <functional>
#include <string>
#include <string_view>
#include <utility>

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
struct has_constant : qt::object<has_constant>
{
  [[= qt::prop{.constant = true}]] int fixed = 1;
};
struct follows_constant : qt::object<follows_constant, has_constant>
{
  [[= qt::prop{}, = qt::depends<^^has_constant::fixed>]] int half() const
  {
    return fixed / 2;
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
struct ranged_first : qt::object<ranged_first>
{
  [[= qt::prop{}]] int level = 1;
  [[= qt::prop{}, = qt::depends<^^level>]] virtual int range() const
  {
    return level;
  }
};
struct plain_override : qt::object<plain_override, ranged_first>
{
  int range() const override
  {
    return 1;
  }
};
struct follows_override : qt::object<follows_override, plain_override>
{
  [[= qt::prop{}, = qt::depends<^^plain_override::range>]] int twice() const
  {
    return 2 * range();
  }
};
struct from_moc : QTimer
{};
struct follows_moc : qt::object<follows_moc, from_moc>
{
  [[= qt::prop{}, = qt::depends<^^QTimer::interval>]] int twice() const
  {
    return 2 * interval();
  }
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
template <typename T> struct uninstantiated : qt::object<uninstantiated<T>>
{
  [[= qt::prop{}]] int port = 80;
  [[= qt::prop{}, = qt::depends<^^port>]] int twice() const
  {
    return 2 * port;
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

/** @brief a class that depends on every kind of property a base can have */
struct followed : qt::object<followed, bad::many>
{
  using many = bad::many;

  [[= qt::prop{}, = qt::depends<^^many::plain, ^^many::m_name, ^^many::hidden, ^^many::silent>]]
  int half() const
  {
    return (plain + m_name + hidden + silent) / 2;
  }
  [[= qt::prop{}, = qt::depends<^^many::shared, ^^kept>]] int rest() const
  {
    return shared + kept;
  }
  [[= qt::prop{}, = qt::depends<^^many::computed, ^^many::overridable>]] int twice() const
  {
    return computed() + overridable();
  }
};

/** @brief a base that also tells while it is constructed and destroyed */
struct turret : qt::object<turret>
{
  turret()
  {
    improve(1, 0);
  }
  ~turret() override
  {
    improve(9, 9);
  }

  [[= qt::prop{}]] int                  level = 0;
  [[= qt::prop{}]] int                  gold  = 5;
  [[= qt::prop{.notify = false}]] int   ammo  = 0;
  [[= qt::prop{}]] int                  power = 0;

  [[= qt::prop{}, = qt::depends<^^level>]] int range() const
  {
    return level * 10;
  }

  [[= qt::getter<^^ammo>]] int getAmmo() const
  {
    ++reads;
    return ammo;
  }
  [[= qt::setter<^^ammo>]] void setAmmo(int value)
  {
    ammo = std::min(value, 6);
  }
  [[= qt::setter<^^power>]] void setPower(int value)
  {
    power = value;
    if(value > 6)
    {
      change(power, 6);
    }
  }
  [[= qt::resetter<^^level>]] void clearLevel()
  {
    level = 0;
  }

  void improve(int to_level, int to_gold)
  {
    change(level, to_level, gold, to_gold);
  }
  void raise(int to_level)
  {
    change(level, to_level);
  }
  void stock(int to_ammo, int to_gold)
  {
    change(ammo, to_ammo, gold, to_gold);
  }

  mutable int reads = 0;

  [[= qt::prop{.notify = false, .compare = true}, = qt::depends<^^gold>]] int purses() const
  {
    return gold / 10;
  }
};

struct mortar : qt::object<mortar, turret>
{
  [[= qt::prop{}]] int radius = 1;

  [[= qt::prop{}, = qt::depends<^^radius, ^^turret::level, ^^turret::range>]] int splash() const
  {
    return radius * range() + level;
  }

  void grow(int to_radius, int to_level)
  {
    change(radius, to_radius, level, to_level);
  }
};

/** @brief nothing of its own depends on a base */
struct plain_mortar : qt::object<plain_mortar, mortar>
{
  [[= qt::prop{}]] int extra = 1;
  [[= qt::prop{}, = qt::depends<^^extra>]] int more() const
  {
    return extra + 1;
  }
};

struct howitzer : qt::object<howitzer, plain_mortar>
{
  [[= qt::prop{}, = qt::depends<^^mortar::splash, ^^extra, ^^turret::gold>]] int blast() const
  {
    return splash() + extra + gold;
  }
  [[= qt::prop{.compare = true}, = qt::depends<^^turret::level, ^^turret::power>]]
  bool strong() const
  {
    return level > 2 or power > 5;
  }
  [[= qt::prop{}, = qt::depends<^^strong>]] int strength() const
  {
    return strong() ? 7 : 3;
  }
  [[= qt::prop{}, = qt::depends<^^turret::purses>]] int tax() const
  {
    return purses() * 2;
  }
  [[= qt::prop{}, = qt::depends<^^turret::ammo>]] int load() const
  {
    return ammo * 2;
  }
};

/** @brief spells its inputs `^^raw`, where @ref respelled spells them `^^doubling::raw` */
struct doubling : qt::object<doubling>
{
  [[= qt::prop{}]] int other = 3;
  [[= qt::prop{}]] int raw   = 2;
  [[= qt::prop{.compare = true}, = qt::depends<^^raw>]] int half() const
  {
    return raw / 2;
  }
};
struct respelled : qt::object<respelled, doubling>
{
  [[= qt::prop{.notify = false}]] int more = 2;
  [[= qt::prop{}, = qt::depends<^^doubling::raw, ^^doubling::half>]] int sum() const
  {
    return raw + half();
  }
};

struct last_word final : qt::object<last_word, turret>
{
  [[= qt::prop{}]] int own = 1;
  [[= qt::prop{}, = qt::depends<^^own, ^^level>]] int sum() const
  {
    return own + level;
  }
};

struct nothing_declared : qt::object<nothing_declared>
{
};

/** @brief a member that writes a property of the base before the members after it exist */
struct early : qt::object<early, turret>
{
  struct writer
  {
    explicit writer(turret& base)
    {
      base.raise(4);
    }
  };

  writer first{*this};

  [[= qt::prop{}, = qt::depends<^^level>]] int doubled() const
  {
    note('d', level);
    return 2 * level;
  }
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

TEST_CASE("a property may depend on any kind of property of a base")
{
  followed f;
  const auto told = [&](auto&& write)
  {
    reset_trace();
    write();
    return trace;
  };
  QObject::connect(&f, &followed::propertyChanged<"half">, [](int value) { note('H', value); });
  QObject::connect(&f, &followed::propertyChanged<"rest">, [](int value) { note('R', value); });
  QObject::connect(&f, &followed::propertyChanged<"twice">, [](int value) { note('T', value); });
  CHECK(told([&] { f.set(f.plain, 5); }) == "H4 T10 ");
  CHECK(told([&] { f.set(f.m_name, 3); }) == "H5 ");
  CHECK(told([&] { f.set(f.hidden, 5); }) == "H7 ");
  CHECK(told([&] { f.set(f.silent, 3); }) == "H8 ");
  CHECK(told([&] { f.set(f.silent, 3); }) == "");
  CHECK(told([&] { f.set(f.shared, 2); }) == "R3 ");
  CHECK(told([&] { f.setProperty<"kept">(4); }) == "R6 ");
  CHECK(told([&] { CHECK(f.QObject::setProperty("plain", 7)); }) == "H9 T14 ");
  CHECK(told([&] { f.announce<"computed">(); }) == "T14 ");
  CHECK(told([&] { f.propertyChanged<"plain">(7); }) == "H9 T14 ");
  CHECK(told([&] { f.propertyChanged<"overridable">(7); }) == "T14 ");
  CHECK(told([&] { f.announce<"computed", "shared">(); }) == "R6 T14 ");
}

static void observe(turret& t)
{
  QObject::connect(&t, &turret::level, [](int value) { note('L', value); });
  QObject::connect(&t, &turret::gold, [](int value) { note('G', value); });
  QObject::connect(&t, &turret::power, [](int value) { note('P', value); });
  QObject::connect(&t, &turret::propertyChanged<"range">, [](int value) { note('R', value); });
}

static void observe(mortar& m)
{
  observe(static_cast<turret&>(m));
  QObject::connect(&m, &mortar::radius, [](int value) { note('A', value); });
  QObject::connect(&m, &mortar::propertyChanged<"splash">, [](int value) { note('S', value); });
}

static void observe(howitzer& h)
{
  observe(static_cast<mortar&>(h));
  QObject::connect(&h, &howitzer::propertyChanged<"more">, [](int value) { note('M', value); });
  QObject::connect(&h, &howitzer::propertyChanged<"blast">, [](int value) { note('B', value); });
  QObject::connect(&h, &howitzer::propertyChanged<"strong">, [](bool value) { note('T', value); });
  QObject::connect(&h, &howitzer::propertyChanged<"strength">, [](int value) { note('U', value); });
  QObject::connect(&h, &howitzer::propertyChanged<"load">, [](int value) { note('O', value); });
}

TEST_CASE("what depends on a property of a base is told after the base, once")
{
  mortar m;
  observe(m);
  const auto told = [&](auto&& write)
  {
    reset_trace();
    write(m);
    return trace;
  };
  CHECK(told([](mortar& m) { m.set(m.level, 5); }) == "L5 R50 S55 ");
  CHECK(told([](mortar& m) { m.raise(6); }) == "L6 R60 S66 ");
  CHECK(told([](mortar& m) { m.improve(7, 1); }) == "L7 G1 R70 S77 ");
  CHECK(told([](mortar& m) { m.grow(2, 8); }) == "A2 L8 R80 S168 ");
  CHECK(told([](mortar& m) { m.reset(m.level); }) == "L0 R0 S0 ");
  CHECK(told([](mortar& m) { m.announce(m.level); }) == "L0 R0 S0 ");
  CHECK(told([](mortar& m) { m.announce(m.level, m.gold); }) == "L0 G1 R0 S0 ");
  CHECK(told([](turret& m) { m.announce(m.level, m.gold); }) == "L0 G1 R0 S0 ");
  CHECK(told([](mortar& m) { m.announce<"range">(); }) == "R0 S0 ");
  CHECK(told([](mortar& m) { m.propertyChanged<"level">(3); }) == "L3 R0 S0 ");
  CHECK(told([](mortar& m) { m.set(m.gold, 3); }) == "G3 ");
  CHECK(told([](mortar& m) { m.set(m.level, 0); }) == "");
}

TEST_CASE("an input may be several classes up, and a class in between may add none")
{
  plain_mortar p;
  observe(static_cast<mortar&>(p));
  reset_trace();
  p.raise(2);
  CHECK(trace == "L2 R20 S22 ");

  howitzer   h;
  auto&      base = static_cast<turret&>(h);
  const auto told = [&](auto&& write)
  {
    reset_trace();
    write();
    return trace;
  };
  observe(h);
  CHECK(told([&] { base.raise(2); }) == "L2 R20 S22 B23 ");
  CHECK(told([&] { base.improve(3, 4); }) == "L3 G4 R30 S33 B38 T1 U7 ");
  CHECK(told([&] { base.set(base.gold, 5); }) == "G5 B39 ");
  CHECK(told([&] { h.set(h.radius, 2); }) == "A2 S63 B69 ");
  CHECK(told([&] { h.set(h.extra, 2); }) == "M3 B70 ");
  CHECK(told([&] { h.grow(1, 1); }) == "A1 L1 R10 S11 B18 T0 U3 ");
}

TEST_CASE("a compared property is told only when its value differs, also for an input of a base")
{
  howitzer h;
  auto&    base = static_cast<turret&>(h);
  int      last = -1;
  QObject::connect(&h, &howitzer::propertyChanged<"strong">, [&](bool value) { last = value; });
  QObject::connect(&h, &howitzer::propertyChanged<"strong">, [](bool value) { note('T', value); });
  QObject::connect(&h, &howitzer::propertyChanged<"strength">, [](int value) { note('U', value); });
  QObject::connect(&h, &turret::power, [](int value) { note('P', value); });
  reset_trace();

  base.raise(2);
  CHECK(trace == "");
  base.raise(3);
  CHECK(trace == "T1 U7 ");
  trace.clear();
  base.raise(1);
  CHECK(trace == "T0 U3 ");
  trace.clear();

  SUBCASE("the setter assigns, then clamps with change")
  {
    base.set(base.power, 9);
    CHECK(trace == "P6 T1 U7 ");
  }
  SUBCASE("a slot of the base writes the input back")
  {
    QObject::connect(&h,
                     &turret::level,
                     [&](int value)
                     {
                       if(value == 5)
                       {
                         base.raise(1);
                       }
                     });
    base.raise(5);
    CHECK(trace == "T0 U3 ");
    CHECK(not h.strong());
  }
  SUBCASE("a slot of the base writes another input")
  {
    const auto link = QObject::connect(&h, &turret::level, [&] { base.set(base.power, 6); });
    base.raise(2);
    CHECK(trace == "P6 T1 U7 ");
    CHECK(last == h.strong());
    QObject::disconnect(link);
    trace.clear();
    base.raise(5);
    CHECK(trace == "");
  }
  SUBCASE("several properties of the base change at once")
  {
    base.improve(2, 7);
    CHECK(trace == "");
    base.improve(4, 8);
    CHECK(trace == "T1 U7 ");
  }
  SUBCASE("a silent property that only a derived class hears")
  {
    QObject::connect(&h, &howitzer::propertyChanged<"tax">, [](int value) { note('X', value); });
    base.set(base.gold, 9);
    CHECK(trace == "");
    base.set(base.gold, 25);
    CHECK(trace == "X4 ");
  }
  SUBCASE("an announcement compares nothing")
  {
    base.announce(base.level);
    CHECK(trace == "T0 U3 ");
  }
}

TEST_CASE("an input of a base may be spelled with the name of its class")
{
  using depending::respelled;
  respelled t;
  QObject::connect(&t, &respelled::propertyChanged<"half">, [](int value) { note('H', value); });
  QObject::connect(&t, &respelled::propertyChanged<"sum">, [](int value) { note('S', value); });
  reset_trace();
  t.set(t.other, 1);
  CHECK(trace == "");
  t.set(t.raw, 5);
  CHECK(trace == "H2 S7 ");
  trace.clear();
  t.set(t.raw, 4);
  CHECK(trace == "S6 ");
}

TEST_CASE("an input of a base without a notify signal is read only for a class that depends on it")
{
  turret alone;
  alone.set(alone.ammo, 3);
  CHECK(alone.ammo == 3);
  CHECK(alone.reads == 0);

  mortar other;
  other.set(other.ammo, 3);
  CHECK(other.reads == 0);

  howitzer h;
  observe(h);
  reset_trace();
  h.set(h.ammo, 3);
  CHECK(h.reads > 0);
  CHECK(trace == "O6 ");
  h.set(h.ammo, 9);
  h.set(h.ammo, 9);
  CHECK(trace == "O6 O12 ");
  trace.clear();
  h.stock(4, 0);
  CHECK(trace == "O8 ");
  trace.clear();
  h.stock(5, 6);
  CHECK(trace == "G6 B18 O10 ");
}

TEST_CASE("a base that announces from its constructor and destructor tells no derived class")
{
  reset_trace();
  int told = 0;
  {
    howitzer h;
    observe(h);
    CHECK(h.level == 1);
    QObject::connect(&h, &mortar::propertyChanged<"splash">, [&] { ++told; });
    QObject::connect(&h, &howitzer::propertyChanged<"blast">, [&] { ++told; });
    h.raise(2);
    CHECK(told == 2);
    trace.clear();
  }
  CHECK(told == 2);
  CHECK(trace == "L9 G9 R90 ");
}

TEST_CASE("a member that writes a base while it is constructed is heard by the class around it")
{
  reset_trace();
  const early e;
  CHECK(trace == "d4 ");
}

TEST_CASE("the object may be deleted at any step of a change that a derived class follows")
{
  const auto deleted_at = [](char at, auto&& write)
  {
    auto* const h       = new howitzer;
    bool        deleted = false;
    observe(*h);
    reset_trace();
    on_step = [&, at](char step)
    {
      if(step == at)
      {
        deleted = true;
        QObject::disconnect(h, nullptr, nullptr, nullptr);
        delete h;
      }
    };
    write(*h);
    CAPTURE(at);
    CHECK(deleted);
    CHECK(trace.find(at) == trace.find_last_of("LGPRASMBTUO"));
    reset_trace();
  };
  for(char at : std::string_view{"LGRSBTU"})
  {
    deleted_at(at, [](turret& t) { t.improve(4, 6); });
    deleted_at(at, [](turret& t) { t.announce(t.level, t.gold); });
  }
  for(char at : std::string_view{"LRSBTU"})
  {
    deleted_at(at, [](turret& t) { t.raise(4); });
    deleted_at(at, [](turret& t) { t.set(t.level, 4); });
    deleted_at(at, [](turret& t) { t.announce(t.level); });
    deleted_at(at, [](turret& t) { t.propertyChanged<"level">(4); });
  }
  for(char at : std::string_view{"ALRSBTU"})
  {
    deleted_at(at, [](howitzer& h) { h.grow(3, 4); });
  }
  for(char at : std::string_view{"PTU"})
  {
    deleted_at(at, [](turret& t) { t.set(t.power, 9); });
  }
  deleted_at('G', [](turret& t) { t.set(t.gold, 9); });
  deleted_at('O', [](turret& t) { t.set(t.ammo, 9); });
}

TEST_CASE("a final class follows its base, and a class with nothing to follow stays as it was")
{
  last_word w;
  QObject::connect(&w, &last_word::propertyChanged<"sum">, [](int value) { note('S', value); });
  reset_trace();
  w.raise(3);
  w.set(w.own, 2);
  CHECK(trace == "S4 S5 ");

  static_assert(sizeof(nothing_declared) == sizeof(QObject));
  static_assert(sizeof(howitzer) == sizeof(plain_mortar));
}

TEST_CASE("an input of a base that announces nothing is rejected by name")
{
  namespace bad = depending::bad;
  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^bad::follows<0>));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^bad::follows<3>));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^bad::follows_kept));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "depends on outside, a property of its base depending::bad::outsider, which is no "
        "qt::object and announces nothing; leave it out, and call announce<\"half\">() after each "
        "write of outside",
        qtd::validate_properties(^^bad::follows<7>));
    REFLEX_CONSTEVAL_THROWS_WITH("depends on fixed, which is constant and never changes",
                                 qtd::validate_properties(^^bad::follows_constant));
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

namespace depending
{
/** @brief a setter that tries a port, reports a failure through @ref refused and puts the port back
 *
 * @tparam Compared whether a dependent is compared, so a write takes the other path. The type of
 *         @ref port depends on it, as `qt::setter` asks for in a class template.
 */
template <bool Compared> struct service_of : qt::object<service_of<Compared>>
{
  [[= qt::prop{}]] std::conditional_t<Compared, int, int> port = 80;

  [[= qt::prop{}]] int refused = 0;
  [[= qt::prop{}]] int spare   = 0;

  mutable int reads = 0;

  [[= qt::prop{}, = qt::depends<^^port, ^^refused>]] int plain() const
  {
    ++reads;
    return port + refused;
  }
  [[= qt::prop{}, = qt::depends<^^plain>]] int next() const
  {
    return port + refused + 1;
  }
  [[= qt::prop{.compare = Compared}, = qt::depends<^^port, ^^spare>]] int whole() const
  {
    return port + spare;
  }

  [[= qt::setter<^^port>]] void setPort(int value)
  {
    body ? body(*this, value) : refuse(value);
  }
  [[= qt::resetter<^^port>]] void resetPort()
  {
    setPort(90000);
  }

  void refuse(int value)
  {
    const int before = port;
    port             = value;
    if(port > 65535)
    {
      this->change(refused, refused + 1);
      port = before;
    }
  }
  void refuse_all(int value)
  {
    const int before = port;
    port             = value;
    this->change(refused, refused + 1, spare, 5);
    port = before;
  }

  void fail(int count)
  {
    this->change(refused, count);
  }
  void move(int value)
  {
    this->change(port, value);
  }

  std::function<void(service_of&, int)> body;
};
using service          = service_of<false>;
using compared_service = service_of<true>;

struct service_above : qt::object<service_above, service>
{
  [[= qt::prop{}, = qt::depends<^^service::port, ^^service::refused>]] int above() const
  {
    return port + refused;
  }
  [[= qt::prop{.compare = true}, = qt::depends<^^service::plain, ^^service::refused>]]
  int top() const
  {
    return port + refused;
  }
};

/** @brief @ref far follows @ref a straight and through @ref mean, and the setter moves them apart */
struct sampled : qt::object<sampled>
{
  [[= qt::prop{}]] int a = 0;
  [[= qt::prop{}]] int b = 1;

  [[= qt::prop{}, = qt::depends<^^a>]] int copy() const
  {
    return a;
  }
  [[= qt::prop{.compare = true}, = qt::depends<^^a, ^^b>]] int mean() const
  {
    return (a + b) / 2;
  }
  [[= qt::prop{}, = qt::depends<^^copy, ^^mean>]] int far() const
  {
    return 100 * a + mean();
  }

  [[= qt::setter<^^a>]] void setA(int value)
  {
    a = value;
    change(b, 2);
    a = 0;
    announce<"copy">();
    a = 1;
    change(b, 1);
    a = 0;
  }
};

/** @brief the setter of @ref a writes @ref b while it tries a value, and that one tells @ref behind */
struct crossed : qt::object<crossed>
{
  [[= qt::prop{}]] int a = 1;
  [[= qt::prop{}]] int b = 1;
  [[= qt::prop{}]] int n = 0;

  [[= qt::prop{.compare = true}, = qt::depends<^^a, ^^b>]] int sum() const
  {
    return a + b;
  }
  [[= qt::prop{}, = qt::depends<^^sum, ^^n>]] int behind() const
  {
    return 100 * sum() + n;
  }

  [[= qt::setter<^^a>]] void setA(int value)
  {
    a = value;
    set(b, 5);
    a = 1;
  }
  [[= qt::setter<^^b>]] void setB(int)
  {
    change(n, 1);
  }
};

/** @brief refuses every value of a property that only a derived class follows */
struct refusing : qt::object<refusing>
{
  [[= qt::prop{}]] int port    = 80;
  [[= qt::prop{}]] int refused = 0;

  [[= qt::setter<^^port>]] void setPort(int value)
  {
    const int before = port;
    port             = value;
    change(refused, refused + 1);
    port = before;
  }
};
struct refusing_above : qt::object<refusing_above, refusing>
{
  [[= qt::prop{}, = qt::depends<^^refusing::port, ^^refusing::refused>]] int above() const
  {
    return port + refused;
  }
};

/** @brief two dependents with one signal, and only the first depends on what the setter tells */
struct shared_service : qt::object<shared_service>
{
  [[= qt::prop{}]] int port    = 80;
  [[= qt::prop{}]] int refused = 0;

  [[= qt::prop{}, = qt::depends<^^port, ^^refused>]] int first() const
  {
    return port + refused;
  }
  [[= qt::prop{}, = qt::depends<^^port>]] int second() const
  {
    return port;
  }
  [[= qt::prop{}, = qt::depends<^^port, ^^refused>]] int third() const
  {
    return port - refused;
  }
  [[= qt::notifier<^^first>, = qt::notifier<^^second>]] signal<> one{this};
  [[= qt::listener<^^first>]] void onFirst(int value)
  {
    note('f', value);
  }
  [[= qt::listener<^^second>]] void onSecond(int value)
  {
    note('s', value);
  }

  [[= qt::setter<^^port>]] void setPort(int value)
  {
    port = value;
    change(refused, refused + 1);
    if(value == 443)
    {
      announce<"second">();
    }
    port = 80;
  }
};

struct opaque_port
{
  int number = 80;
};
struct opaque_service : qt::object<opaque_service>
{
  [[= qt::prop{}]] opaque_port port;
  [[= qt::prop{}]] int         refused = 0;

  [[= qt::prop{}, = qt::depends<^^port, ^^refused>]] int plain() const
  {
    return port.number + refused;
  }

  [[= qt::setter<^^port>]] void setPort(opaque_port value)
  {
    const auto before = port;
    port              = value;
    change(refused, refused + 1);
    port = before;
  }
};
}

static void observe_service(auto& s)
{
  using observed = std::remove_reference_t<decltype(s)>;
  QObject::connect(&s, &observed::port, [](int value) { note('O', value); });
  QObject::connect(&s, &observed::refused, [](int value) { note('R', value); });
  QObject::connect(&s, &observed::spare, [](int value) { note('S', value); });
  QObject::connect(
      &s, &observed::template propertyChanged<"plain">, [](int value) { note('P', value); });
  QObject::connect(
      &s, &observed::template propertyChanged<"next">, [](int value) { note('N', value); });
  QObject::connect(
      &s, &observed::template propertyChanged<"whole">, [](int value) { note('W', value); });
}

TEST_CASE_TEMPLATE("a dependent told while a setter tries a value is told again when it goes back",
                   service,
                   depending::service,
                   depending::compared_service)
{
  struct row
  {
    char const*                        name;
    std::function<void(service&, int)> body;
    std::string                        told;
  };
  const row rows[] = {
      {"put back", {},
       "R1 P90001 N90002 P81 N82 "},
      {"several changed at once", [](service& self, int value) { self.refuse_all(value); },
       "R1 S5 P90001 N90002 W90005 P81 N82 W85 "},
      {"another property set",
       [](service& self, int value)
       {
         self.port = value;
         self.set(self.refused, 1);
         self.port = 80;
       }, "R1 P90001 N90002 P81 N82 "},
      {"the dependent announced",
       [](service& self, int value)
       {
         self.port = value;
         self.template announce<"next">();
         self.port = 80;
       }, "N90001 N81 "},
      {"told right already, by the setter",
       [](service& self, int value)
       {
         self.refuse(value);
         self.fail(2);
       }, "R1 P90001 N90002 R2 P82 N83 "},
      {"told right only",
       [](service& self, int value)
       {
         self.port = value;
         self.port = 80;
         self.fail(1);
       }, "R1 P81 N82 "},
      {"another value in the end",
       [](service& self, int value)
       {
         self.port = value;
         self.fail(1);
         self.port = 443;
       }, "R1 P90001 N90002 O443 P444 N445 W443 "},
      {"kept",
       [](service& self, int value)
       {
         self.port = value;
         self.fail(1);
       }, "R1 P90001 N90002 O90000 P90001 N90002 W90000 "},
      {"told by the property itself, then put back with change",
       [](service& self, int value)
       {
         self.move(value);
         self.move(80);
       }, "O90000 P90000 N90001 W90000 O80 P80 N81 W80 "},
      {"a nested write of the value tried",
       [](service& self, int value)
       {
         self.port = value;
         self.body = [](service& inner, int to)
         {
           inner.port = to;
           inner.fail(1);
         };
         self.set(self.port, value);
         self.port = 80;
       }, "R1 P90001 N90002 P81 N82 "},
      {"a nested write that is refused as well",
       [](service& self, int value)
       {
         self.port = 443;
         self.body = [](service& inner, int to) { inner.refuse(to); };
         self.set(self.port, value);
         self.port = 80;
       }, "R1 P90001 N90002 P444 N445 P81 N82 "},
  };
  for(auto const& [name, body, told] : rows)
  {
    CAPTURE(name);
    const auto check = [&](auto&& write)
    {
      service s;
      s.body = body;
      observe_service(s);
      reset_trace();
      write(s);
      CHECK(trace == told);
    };
    check([](service& s) { s.set(s.port, 90000); });
    check([](service& s) { s.template setProperty<"port">(90000); });
    check([](service& s) { s.QObject::setProperty("port", 90000); });
    check([](service& s) { s.reset(s.port); });
    check([](service& s) { s.metaObject()->property(s.metaObject()->indexOfProperty("port")).reset(&s); });
  }
}

TEST_CASE("a dependent of a derived class is told again when a setter of the base puts its value back")
{
  using depending::service_above;
  service_above s;
  observe_service(static_cast<depending::service&>(s));
  QObject::connect(&s, &service_above::propertyChanged<"above">, [](int value) { note('A', value); });
  QObject::connect(&s, &service_above::propertyChanged<"top">, [](int value) { note('T', value); });
  reset_trace();
  s.set(s.port, 90000);
  CHECK(trace == "R1 P90001 N90002 A90001 T90001 P81 N82 A81 T81 ");
  trace.clear();
  s.reset(s.port);
  CHECK(trace == "R2 P90002 N90003 A90002 T90002 P82 N83 A82 T82 ");
  trace.clear();
  s.set(s.port, 443);
  CHECK(trace == "O443 P445 N446 W443 A445 T445 ");

  depending::refusing_above alone;
  QObject::connect(&alone,
                   &depending::refusing_above::propertyChanged<"above">,
                   [](int value) { note('A', value); });
  reset_trace();
  alone.set(alone.port, 90);
  CHECK(trace == "A91 A81 ");
}

TEST_CASE("a dependent told again costs no read when nobody hears it, and none when it is right")
{
  depending::service s;
  s.set(s.port, 90000);
  CHECK(s.reads == 2);
  s.reads = 0;
  s.set(s.port, 443);
  CHECK(s.reads == 1);
  s.reads = 0;
  s.set(s.port, 443);
  CHECK(s.reads == 0);
}

TEST_CASE("a slot that tells a stale dependent leaves nothing to tell of it")
{
  depending::service s;
  bool               once = true;
  observe_service(s);
  QObject::connect(&s,
                   &depending::service::propertyChanged<"plain">,
                   [&](int value)
                   {
                     if(value == 81 and std::exchange(once, false))
                     {
                       s.set(s.refused, 5);
                     }
                   });
  reset_trace();
  s.set(s.port, 90000);
  CHECK(trace == "R1 P90001 N90002 P81 R5 P85 N86 ");
}

TEST_CASE("a signal that stale dependents share is emitted once for them")
{
  depending::shared_service s;
  QObject::connect(&s, &depending::shared_service::one, [] { note('G', 0); });
  QObject::connect(
      &s, &depending::shared_service::propertyChanged<"third">, [](int value) { note('T', value); });
  reset_trace();
  s.set(s.port, 90);
  CHECK(trace == "f91 G0 T89 f81 G0 T79 ");
  trace.clear();
  s.set(s.port, 443);
  CHECK(trace == "f445 G0 T441 s443 G0 f82 s80 G0 T78 ");
}

TEST_CASE("what follows a compared property is told again when it was told ahead of that one")
{
  depending::siege s;
  s.spawned = 5;
  s.body    = [](depending::siege& self, int value)
  {
    self.lives = value;
    self.settle(value, 5, 1);
    self.lives = 2;
  };
  observe(s);
  reset_trace();
  s.set(s.lives, 0);
  CHECK(trace == "R0 B1 B11 ");
}

TEST_CASE("a dependent of a property and of a compared one is told again when either was ahead")
{
  depending::sampled s;
  QObject::connect(&s, &depending::sampled::propertyChanged<"far">, [](int value) { note('F', value); });
  reset_trace();
  s.set(s.a, 7);
  CHECK(s.far() == 0);
  CHECK(trace == "F1 F0 ");
}

TEST_CASE("a nested write judges a dependent by what it told itself, not by the write around it")
{
  depending::crossed s;
  QObject::connect(
      &s, &depending::crossed::propertyChanged<"behind">, [](int value) { note('D', value); });
  reset_trace();
  s.set(s.a, 9);
  CHECK(trace == "D1001 D201 ");
}

TEST_CASE("a setter that throws tells nothing more, and leaves nothing for the next write")
{
  depending::service s;
  observe_service(s);
  s.body = [](depending::service& self, int value)
  {
    self.refuse(value);
    throw 1;
  };
  reset_trace();
  CHECK_THROWS_AS(s.set(s.port, 90000), int);
  CHECK(trace == "R1 P90001 N90002 ");
  trace.clear();
  s.body = [](depending::service& self, int) { self.fail(2); };
  s.set(s.port, 1);
  CHECK(trace == "R2 P82 N83 ");
}

TEST_CASE("the object may be deleted when a dependent is told again")
{
  const auto deleted_at = [](auto make, char at, int times)
  {
    auto* const s       = make();
    bool        deleted = false;
    observe_service(static_cast<depending::service&>(*s));
    reset_trace();
    on_step = [&, at](char step)
    {
      if(step == at and --times == 0)
      {
        deleted = true;
        delete s;
      }
    };
    s->set(s->port, 90000);
    CAPTURE(at);
    CHECK(deleted);
    CHECK(trace.substr(trace.rfind(' ', trace.size() - 2) + 1).front() == at);
    reset_trace();
  };
  const auto above = []
  {
    auto* const s = new depending::service_above;
    QObject::connect(s, &depending::service_above::propertyChanged<"above">, [](int) { note('A', 0); });
    QObject::connect(s, &depending::service_above::propertyChanged<"top">, [](int) { note('T', 0); });
    return s;
  };
  deleted_at([] { return new depending::service; }, 'P', 2);
  deleted_at([] { return new depending::service; }, 'N', 2);
  for(char at : std::string_view{"PNAT"})
  {
    deleted_at(above, at, 2);
  }
}

TEST_CASE("a setter of a property that does not compare tells its dependents by the old rule")
{
  depending::opaque_service s;
  QObject::connect(&s, &depending::opaque_service::propertyChanged<"plain">, [](int value) { note('P', value); });
  reset_trace();
  s.set(s.port, {90000});
  CHECK(trace == "P90001 P81 ");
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
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^bad::inherits));
    REFLEX_CONSTEVAL_THROWS_WITH("which is no property of unpublished; annotate it with prop{}",
                                 qtd::validate_properties(^^bad::unpublished));
    REFLEX_CONSTEVAL_THROWS_WITH("which is no property of foreign",
                                 qtd::validate_properties(^^bad::foreign));
    REFLEX_CONSTEVAL_THROWS_WITH("which is no property of follows_override; it overrides one, so name "
                                 "that, ^^depending::bad::ranged_first::range",
                                 qtd::validate_properties(^^bad::follows_override));
    REFLEX_CONSTEVAL_THROWS_WITH("which is no property of follows_moc; QTimer is no reflex.qt class; "
                                 "leave it out, and call announce<\"twice\">() when it changes, from "
                                 "its notify signal if it has one",
                                 qtd::validate_properties(^^bad::follows_moc));
    REFLEX_CONSTEVAL_THROWS_WITH("since its type depends on no template parameter; declare it with "
                                 "one that does, such as std::conditional_t<true, int, T>",
                                 qtd::validate_properties(^^bad::uninstantiated<int>));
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
