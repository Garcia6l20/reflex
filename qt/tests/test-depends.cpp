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
struct nothing : qt::object<nothing>
{
  [[= qt::prop{}, = qt::depends<>]] int two() const
  {
    return 2;
  }
};
}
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
      CHECK(trace.find(at) == trace.find_last_of("wWaAsV"));
    }
  };
  for(auto from : starts)
  {
    run(from, "wWaAsV");
  }
  run(by_hand, "WaAsV");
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
