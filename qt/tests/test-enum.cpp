#include <doctest/doctest.h>

#include <reflex/const_check.hpp>
#include <reflex/qt.hpp>

#include <QtCore/QFlags>
#include <QtCore/QJsonValue>
#include <QtCore/QMetaEnum>
#include <QtCore/QMetaMethod>
#include <QtCore/QMetaProperty>
#include <QtCore/QVariant>

#include <optional>
#include <string_view>

using namespace reflex::qt;

struct palette : reflex::qt::gadget<palette>
{
  enum Color
  {
    Red,
    Green = 5,
    Blue
  };

  enum class Mode
  {
    Fast,
    Slow = 9
  };

  enum Option
  {
    NoOption = 0x0,
    First    = 0x1,
    Second   = 0x2
  };

  using Options = QFlags<Option>;

  enum class Wide : long long
  {
    Small = 1,
    Huge  = 1LL << 40
  };

  [[= prop{}]] Color   color = Red;
  [[= prop{}]] Mode    mode  = Mode::Fast;
  [[= prop{}]] Options opts;
};

struct styled : reflex::qt::object<styled>
{
  enum Color
  {
    Red,
    Green = 5,
    Blue
  };

  enum class Mode
  {
    Fast,
    Slow = 9
  };

  enum Option
  {
    NoOption = 0x0,
    First    = 0x1,
    Second   = 0x2
  };

  using Options = QFlags<Option>;

  [[= prop{}]] Color   color = Red;
  [[= prop{}]] Mode    mode  = Mode::Fast;
  [[= prop{}]] Options opts;
  [[= prop{}]] int     plain = 0;
};

struct signal_free : reflex::qt::gadget<signal_free>
{
  struct nested
  {
    int v = 0;
  };

  using alias   = int;
  using shorter = nested;

  [[= prop{}]] int x = 0;
};

struct unnamed : reflex::qt::object<unnamed>
{
  enum
  {
    buffer_size = 16
  };

  [[= prop{}]] int x = 0;

private:
  enum
  {
    scratch_size = 8
  };
};

struct selective : reflex::qt::object<selective>
{
  friend reflex::qt::access<selective>;

  enum class [[= skip]] cache_state
  {
    cold,
    warm
  };

  enum option
  {
    none  = 0,
    first = 1
  };

  using options [[= skip]] = QFlags<option>;

  enum [[= skip]] raw_bit
  {
    zero = 0,
    one  = 1
  };

  using raw_bits = QFlags<raw_bit>;

private:
  enum class state
  {
    idle,
    busy
  };

  enum class [[= publish]] mode
  {
    fast,
    slow
  };

  enum hidden_bit
  {
    off = 0,
    on  = 1
  };

  using hidden_bits [[= publish]] = QFlags<hidden_bit>;
  using alignment                = QFlags<Qt::AlignmentFlag>;

  [[= prop{}]] state   current = state::idle;
  [[= prop{}]] mode    speed   = mode::fast;
  [[= prop{}]] options opts;

  [[= slot]] void take(state, cache_state, mode, options, hidden_bits)
  {
  }

protected:
  enum class guarded
  {
    a,
    b
  };
};

struct incomplete;

struct aliasing : reflex::qt::object<aliasing>
{
  using maybe       = std::optional<incomplete>;
  using const_maybe = const std::optional<incomplete>;
  using maybes      = std::optional<incomplete>[2];

  [[= prop{}]] int z = 0;
};

struct unreachable_enum : reflex::qt::object<unreachable_enum>
{
private:
  enum class [[= publish]] state
  {
    idle
  };
};

struct skipped_property : reflex::qt::object<skipped_property>
{
  [[= skip, = prop{}]] int hidden = 0;
};

struct published_method : reflex::qt::object<published_method>
{
  [[= publish]] void run()
  {
  }
};

struct skipped_static : reflex::qt::object<skipped_static>
{
  [[= skip]] static inline int counter = 0;
};

struct misannotated
{
  enum class [[= skip, = publish]] both
  {
    a
  };

  enum [[= publish]]
  {
    nameless
  };

  using foreign [[= publish]] = QFlags<Qt::AlignmentFlag>;
};

namespace
{
namespace qtd = reflex::qt::detail;

consteval auto type_member(std::meta::info owner, std::string_view name) -> std::meta::info
{
  for(auto m : members_of(owner, std::meta::access_context::unchecked()))
  {
    if(is_type(m) and (has_identifier(m) ? identifier_of(m) == name : name.empty()))
    {
      return m;
    }
  }
  throw std::meta::exception(u8"no such type member", owner);
}

static_assert(qtd::static_meta_type_id_of(^^palette::Color) == qtd::custom_type);
static_assert(qtd::static_meta_type_id_of(^^palette::Mode) == qtd::custom_type);
static_assert(qtd::static_meta_type_id_of(^^palette::Options) == qtd::custom_type);
static_assert(qtd::static_meta_type_id_of(^^palette::Wide) == qtd::custom_type);

int index_of_enum(const QMetaObject& mo, const char* name)
{
  return mo.indexOfEnumerator(name);
}
}

TEST_CASE("every nested enumeration reaches the meta object")
{
  const QMetaObject& mo = palette::staticMetaObject;

  REQUIRE(mo.enumeratorCount() == 5);
  CHECK(std::string_view{mo.enumerator(0).name()} == "Color");
  CHECK(std::string_view{mo.enumerator(1).name()} == "Mode");
  CHECK(std::string_view{mo.enumerator(2).name()} == "Option");
  CHECK(std::string_view{mo.enumerator(3).name()} == "Options");
  CHECK(std::string_view{mo.enumerator(4).name()} == "Wide");
}

TEST_CASE("an unscoped enumeration is described as moc would describe it")
{
  const QMetaObject& mo = palette::staticMetaObject;
  const QMetaEnum    e  = mo.enumerator(index_of_enum(mo, "Color"));

  REQUIRE(e.isValid());
  CHECK(std::string_view{e.name()} == "Color");
  CHECK(std::string_view{e.scope()} == "palette");
  CHECK(not e.isScoped());
  CHECK(not e.isFlag());
  CHECK(e.metaType() == QMetaType::fromType<palette::Color>());

  REQUIRE(e.keyCount() == 3);
  CHECK(std::string_view{e.key(0)} == "Red");
  CHECK(e.value(0) == 0);
  CHECK(std::string_view{e.key(1)} == "Green");
  CHECK(e.value(1) == 5);
  CHECK(std::string_view{e.key(2)} == "Blue");
  CHECK(e.value(2) == 6);
}

TEST_CASE("a scoped enumeration keeps its scoped flag")
{
  const QMetaObject& mo = palette::staticMetaObject;
  const QMetaEnum    e  = mo.enumerator(index_of_enum(mo, "Mode"));

  REQUIRE(e.isValid());
  CHECK(e.isScoped());
  CHECK(not e.isFlag());
  CHECK(e.metaType() == QMetaType::fromType<palette::Mode>());

  REQUIRE(e.keyCount() == 2);
  CHECK(std::string_view{e.key(0)} == "Fast");
  CHECK(e.value(0) == 0);
  CHECK(std::string_view{e.key(1)} == "Slow");
  CHECK(e.value(1) == 9);
}

TEST_CASE("a QFlags alias is published as a flag enumeration over its argument")
{
  const QMetaObject& mo = palette::staticMetaObject;
  const QMetaEnum    e  = mo.enumerator(index_of_enum(mo, "Options"));

  REQUIRE(e.isValid());
  CHECK(std::string_view{e.name()} == "Options");
  CHECK(std::string_view{e.enumName()} == "Option");
  CHECK(e.isFlag());
  CHECK(not e.isScoped());
  CHECK(e.metaType() == QMetaType::fromType<palette::Options>());

  REQUIRE(e.keyCount() == 3);
  CHECK(std::string_view{e.key(0)} == "NoOption");
  CHECK(std::string_view{e.key(1)} == "First");
  CHECK(std::string_view{e.key(2)} == "Second");
  CHECK(e.value(2) == 2);
}

TEST_CASE("a 64-bit enumeration keeps its full values")
{
  const QMetaObject& mo = palette::staticMetaObject;
  const QMetaEnum    e  = mo.enumerator(index_of_enum(mo, "Wide"));

  REQUIRE(e.isValid());
  CHECK(e.isScoped());
  REQUIRE(e.keyCount() == 2);
  CHECK(e.value64(0) == 1);
  CHECK(e.value64(1) == (1LL << 40));
}

TEST_CASE("every enumerator round-trips through keyToValue and valueToKey")
{
  const QMetaObject& mo = palette::staticMetaObject;

  for(int i = 0; i < mo.enumeratorCount(); ++i)
  {
    const QMetaEnum e = mo.enumerator(i);
    for(int k = 0; k < e.keyCount(); ++k)
    {
      const std::optional<quint64> value = e.value64(k);
      REQUIRE(value.has_value());
      CHECK(e.keyToValue64(e.key(k)) == value);
      CHECK(std::string_view{e.valueToKey(*value)} == std::string_view{e.key(k)});
    }
  }

  const QMetaEnum color = mo.enumerator(index_of_enum(mo, "Color"));
  bool            ok    = false;
  CHECK(color.keyToValue("Green", &ok) == 5);
  CHECK(ok);
  CHECK(std::string_view{color.valueToKey(6)} == "Blue");
  CHECK(color.keyToValue("Purple", &ok) == -1);
  CHECK(not ok);

  const QMetaEnum options = mo.enumerator(index_of_enum(mo, "Options"));
  CHECK(options.keysToValue("First|Second") == 3);
  CHECK(options.valueToKeys(3) == QByteArray{"First|Second"});
}

TEST_CASE("an unnamed enumeration is left out rather than rejected")
{
  CHECK(unnamed::staticMetaObject.enumeratorCount() == 0);
}

TEST_CASE("a member alias to a template that cannot be instantiated is left alone")
{
  CHECK(aliasing::staticMetaObject.enumeratorCount() == 0);
  CHECK(aliasing::staticMetaObject.indexOfProperty("z") >= 0);
}

TEST_CASE("building the enumeration list checks reach and misplaced annotations")
{
  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(qtd::published_enums<selective>());
    REFLEX_CONSTEVAL_THROWS_WITH(
        "reflex.qt cannot reach unreachable_enum::state: add 'friend "
        "reflex::qt::access<unreachable_enum>;' to unreachable_enum",
        qtd::published_enums<unreachable_enum>());
    REFLEX_CONSTEVAL_THROWS_WITH("skipped_property::hidden carries qt::skip or qt::publish",
                                 qtd::published_enums<skipped_property>());
    REFLEX_CONSTEVAL_THROWS_WITH("skipped_static::counter carries qt::skip or qt::publish",
                                 qtd::published_enums<skipped_static>());
    REFLEX_CONSTEVAL_THROWS_WITH("carries qt::skip or qt::publish, which decide on nested",
                                 qtd::published_enums<published_method>());
  }
}

TEST_CASE("access and annotations decide which enumerations are published")
{
  const QMetaObject& mo = selective::staticMetaObject;

  REQUIRE(mo.enumeratorCount() == 4);
  CHECK(std::string_view{mo.enumerator(0).name()} == "option");
  CHECK(std::string_view{mo.enumerator(1).name()} == "raw_bits");
  CHECK(std::string_view{mo.enumerator(1).enumName()} == "raw_bit");
  CHECK(std::string_view{mo.enumerator(2).name()} == "mode");
  CHECK(std::string_view{mo.enumerator(3).name()} == "hidden_bits");
}

TEST_CASE("an unpublished enumeration still types a property and a parameter")
{
  const QMetaObject& mo = selective::staticMetaObject;

  const int take = mo.indexOfSlot("take(state,cache_state,mode,options,hidden_bits)");
  CHECK(take >= 0);

  const auto current = mo.property(mo.indexOfProperty("current"));
  REQUIRE(current.isValid());
  CHECK(not current.enumerator().isValid());

  const auto speed = mo.property(mo.indexOfProperty("speed"));
  CHECK(speed.isEnumType());
  CHECK(std::string_view{speed.enumerator().name()} == "mode");

  selective s;
  CHECK(s.property("current").isValid());
  CHECK(s.setProperty("current", s.property("current")));
}

TEST_CASE("an enumeration annotation that cannot be honoured is rejected by name")
{
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH(
        "misannotated::both carries both qt::skip and qt::publish; keep one",
        qtd::is_published_enum(type_member(^^misannotated, "both")));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "an unnamed enumeration of misannotated carries qt::publish",
        qtd::is_published_enum(type_member(^^misannotated, "")));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "misannotated::foreign carries qt::publish and is not a QFlags alias over an enumeration "
        "of the same class",
        qtd::is_published_enum(type_member(^^misannotated, "foreign")));
  }
}

TEST_CASE("a nested class or type alias is not mistaken for an enumeration")
{
  CHECK(signal_free::staticMetaObject.enumeratorCount() == 0);
  CHECK(signal_free::staticMetaObject.propertyCount() == 1);
}

TEST_CASE("an enum-typed property is flagged as an enumeration")
{
  const QMetaObject& mo = styled::staticMetaObject;

  const auto color = mo.property(mo.indexOfProperty("color"));
  CHECK(color.isEnumType());
  CHECK(not color.isFlagType());
  CHECK(std::string_view{color.typeName()} == "styled::Color");
  CHECK(color.metaType() == QMetaType::fromType<styled::Color>());
  CHECK(std::string_view{color.enumerator().name()} == "Color");

  const auto mode = mo.property(mo.indexOfProperty("mode"));
  CHECK(mode.isEnumType());
  CHECK(std::string_view{mode.enumerator().name()} == "Mode");

  const auto opts = mo.property(mo.indexOfProperty("opts"));
  CHECK(opts.isEnumType());
  CHECK(opts.isFlagType());
  CHECK(std::string_view{opts.typeName()} == "QFlags<styled::Option>");
  CHECK(opts.metaType() == QMetaType::fromType<styled::Options>());
  CHECK(std::string_view{opts.enumerator().name()} == "Options");

  const auto plain = mo.property(mo.indexOfProperty("plain"));
  CHECK(not plain.isEnumType());
  CHECK(std::string_view{plain.typeName()} == "int");
}

TEST_CASE("an enum-typed property keeps its own type through QVariant")
{
  styled s;

  const QVariant color = s.property("color");
  CHECK(std::string_view{color.typeName()} == "styled::Color");
  CHECK(color.metaType() == QMetaType::fromType<styled::Color>());
  CHECK(color.value<styled::Color>() == styled::Red);

  CHECK(s.setProperty("color", QVariant::fromValue(styled::Blue)));
  CHECK(s.color == styled::Blue);
  CHECK(s.property("color").value<styled::Color>() == styled::Blue);

  const QVariant mode = s.property("mode");
  CHECK(std::string_view{mode.typeName()} == "styled::Mode");
  CHECK(s.setProperty("mode", QVariant::fromValue(styled::Mode::Slow)));
  CHECK(s.mode == styled::Mode::Slow);
  CHECK(s.property("mode").value<styled::Mode>() == styled::Mode::Slow);
}

TEST_CASE("a QFlags-typed property keeps its own type through QVariant")
{
  styled s;

  const QVariant opts = s.property("opts");
  CHECK(std::string_view{opts.typeName()} == "QFlags<styled::Option>");
  CHECK(opts.value<styled::Options>() == styled::Options{});

  CHECK(s.setProperty("opts", QVariant::fromValue(styled::Options{styled::First | styled::Second})));
  CHECK(s.opts == (styled::First | styled::Second));
  CHECK(s.property("opts").value<styled::Options>() == (styled::First | styled::Second));
}

TEST_CASE("an enum-typed property round-trips on a gadget too")
{
  palette            p;
  const QMetaObject& mo = palette::staticMetaObject;

  const auto color = mo.property(mo.indexOfProperty("color"));
  CHECK(color.isEnumType());
  CHECK(color.writeOnGadget(&p, QVariant::fromValue(palette::Green)));
  CHECK(p.color == palette::Green);

  const QVariant read = color.readOnGadget(&p);
  CHECK(std::string_view{read.typeName()} == "palette::Color");
  CHECK(read.value<palette::Color>() == palette::Green);
}

/** @brief publishes enumerations that other classes have properties of */
struct lamp : reflex::qt::object<lamp>
{
  enum class State
  {
    off,
    on = 4
  };
  enum Trait
  {
    Warm   = 1,
    Bright = 2
  };
  using Traits = QFlags<Trait>;

  enum class [[= skip]] Hidden
  {
    one
  };

  [[= prop{}]] State  shines = State::on;
  [[= prop{}]] Traits looks  = Bright;
};

/** @brief the same out of a class template */
template <typename T> struct shelf : reflex::qt::object<shelf<T>>
{
  enum class Side
  {
    left,
    right
  };
};

/** @brief the same out of a published struct */
struct [[= publish]] spot
{
  enum class Color
  {
    red,
    green
  };
};

struct room : reflex::qt::object<room>
{
  [[= prop{}]] lamp::State       state = lamp::State::on;
  [[= prop{}]] lamp::Traits      traits;
  [[= prop{}]] shelf<int>::Side  side  = shelf<int>::Side::left;
  [[= prop{}]] spot::Color       color = spot::Color::green;
  [[= prop{}]] lamp::Hidden      hidden{};
};

struct dimmer : reflex::qt::object<dimmer, lamp>
{
  [[= prop{}]] State state = State::off;
};

/** @brief a published struct Qt does not reach from @ref shed, which has it for C++ alone */
struct [[= publish]] tool
{
  enum class Use
  {
    dig,
    cut
  };
};
struct shed : reflex::qt::object<shed>, tool
{
  [[= prop{}]] Use use = Use::cut;
};

/** @brief gadgets, where the second extends the first */
struct spade : reflex::qt::gadget<spade, tool>
{
  [[= prop{}]] Use use = Use::dig;
};

/** @brief declares an enumeration that another file defines */
struct forward : reflex::qt::object<forward>
{
  enum class Kind : int;
};

struct unpublished
{
  enum class Kind
  {
    a
  };
};

/** @brief a class and one nested in it, each with a property over an enumeration of the other */
struct machine : reflex::qt::object<machine>
{
  enum class Kind
  {
    pump
  };

  struct valve : reflex::qt::gadget<valve>
  {
    enum class Flow
    {
      in,
      out
    };
    [[= prop{}]] Kind              of = Kind::pump;
    [[= prop{}]] unpublished::Kind none{};
  };

  [[= prop{}]] valve::Flow       flow = valve::Flow::out;
  [[= prop{}]] unpublished::Kind none{};
};

TEST_CASE("a property over an enumeration of another class is an enumeration for Qt")
{
  const QMetaObject& mo       = room::staticMetaObject;
  const auto         property = [&mo](char const* name)
  { return mo.property(mo.indexOfProperty(name)); };

  CHECK(property("state").isEnumType());
  CHECK(std::string_view{property("state").enumerator().scope()} == "lamp");
  CHECK(property("traits").isFlagType());
  CHECK(property("side").isEnumType());
  CHECK(std::string_view{property("side").enumerator().scope()} == "shelf<int>");
  CHECK(property("color").isEnumType());
  CHECK(not property("hidden").isEnumType());

  CHECK(property("state").enumerator().keyCount() == 2);

  room r;
  CHECK(r.property("state").toInt() == 4);
  CHECK(r.setProperty("state", QStringLiteral("off")));
  CHECK(r.state == lamp::State::off);

  const QMetaObject& derived = dimmer::staticMetaObject;
  CHECK(derived.property(derived.indexOfProperty("state")).isEnumType());
}

TEST_CASE("two classes with properties over each other's enumerations do not send Qt in circles")
{
  const auto check = [](QMetaObject const& mo, char const* name)
  {
    CHECK(mo.property(mo.indexOfProperty(name)).isEnumType());
    CHECK(not mo.property(mo.indexOfProperty("none")).isEnumType());
  };
  check(machine::staticMetaObject, "flow");
  check(machine::valve::staticMetaObject, "of");
}

TEST_CASE("a class links nothing for its own enumeration, nor for one of a base that Qt reaches")
{
  CHECK(lamp::staticMetaObject.d.relatedMetaObjects == nullptr);
  CHECK(dimmer::staticMetaObject.d.relatedMetaObjects == nullptr);
  CHECK(spade::staticMetaObject.d.relatedMetaObjects == nullptr);

  const auto use = [](QMetaObject const& mo) { return mo.property(mo.indexOfProperty("use")); };
  CHECK(use(spade::staticMetaObject).isEnumType());
  CHECK(shed::staticMetaObject.d.relatedMetaObjects != nullptr);
  CHECK(use(shed::staticMetaObject).isEnumType());
}

TEST_CASE("an enumeration nested in a class converts to its name in a QVariant, and back")
{
  lamp l;
  room r;
  r.traits = lamp::Traits{lamp::Warm} | lamp::Bright;

  CHECK(l.property("shines").toString() == QStringLiteral("on"));
  CHECK(l.property("looks").toString() == QStringLiteral("Bright"));
  CHECK(r.property("state").toString() == QStringLiteral("on"));
  CHECK(r.property("traits").toString() == QStringLiteral("Warm|Bright"));
  CHECK(r.property("side").toString() == QStringLiteral("left"));
  CHECK(r.property("color").toString() == QStringLiteral("green"));
  CHECK(r.property("hidden").toString() == QStringLiteral("0"));

  CHECK(QVariant{QStringLiteral("on")}.value<lamp::State>() == lamp::State::on);
  CHECK(QVariant{QStringLiteral("Warm|Bright")}.value<lamp::Traits>() == r.traits);
  CHECK(QVariant{QStringLiteral("4")}.value<lamp::State>() == lamp::State::on);
  CHECK(l.property("shines").toInt() == 4);

  CHECK(QJsonValue::fromVariant(l.property("shines")) == QJsonValue{QStringLiteral("on")});
  CHECK(QJsonValue::fromVariant(r.property("traits")) == QJsonValue{QStringLiteral("Warm|Bright")});
}

TEST_CASE("an enumeration of a class without its enumerators in sight is rejected by name")
{
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH(
        "forward::Kind is published and only declared here; include its definition",
        qtd::is_class_enum(^^forward::Kind));
  }
}
