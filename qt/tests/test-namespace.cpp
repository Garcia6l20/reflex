#include <namespace/aliases.hpp>
#include <namespace/annotated-kinds.hpp>
#include <namespace/more-kinds.hpp>

#include <reflex/const_check.hpp>
#include <reflex/qt/moc/export.hpp>

#include <doctest/doctest.h>

#include <QtCore/QMetaEnum>
#include <QtCore/QMetaMethod>
#include <QtCore/QMetaProperty>
#include <QtCore/QObject>
#include <QtCore/QVariant>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace moc = reflex::qt::moc;
namespace qtd = reflex::qt::detail;

const QMetaObject* carrier_seen_elsewhere();
const QMetaObject* kind_scope_seen_elsewhere();
const QMetaObject* painter_seen_elsewhere();

namespace
{
auto property_of(QMetaObject const& mo, char const* name) -> QMetaProperty
{
  return mo.property(mo.indexOfProperty(name));
}

auto enumerators_in(QMetaObject const& mo) -> std::vector<std::string>
{
  std::vector<std::string> names;
  for(int i = 0; i < mo.enumeratorCount(); ++i)
  {
    names.emplace_back(mo.enumerator(i).name());
  }
  return names;
}

auto related_to(QMetaObject const& mo) -> std::vector<const QMetaObject*>
{
  std::vector<const QMetaObject*> found;
  for(const auto* r = mo.d.relatedMetaObjects; r != nullptr and *r != nullptr; ++r)
  {
    found.push_back(*r);
  }
  return found;
}
} // namespace

struct[[= qt::publish]] crate
{
  [[= qt::prop{}]] yard::kind   what = yard::kind::frost;
  [[= qt::prop{}]] yard::season when = yard::season::wet;

  [[= qt::invocable]] bool holds(yard::kind value) const
  {
    return value == what;
  }
};

struct onlooker : qt::object<onlooker>
{
  [[= qt::prop{}]] yard::unmarked plain = yard::unmarked::one;
  [[= qt::prop{}]] int            count = 0;
};

struct specialist : qt::object<specialist, yard::carrier>
{
  [[= qt::prop{}]] yard::phase when = yard::phase::night;
};

TEST_CASE("a property over an enumeration of a published namespace is an enumeration for Qt")
{
  const QMetaObject& mo = yard::carrier::staticMetaObject;

  const auto what = property_of(mo, "what");
  CHECK(what.isEnumType());
  CHECK(std::string_view{what.typeName()} == "yard::kind");
  CHECK(std::string_view{what.enumerator().scope()} == "yard");
  CHECK(what.enumerator().isScoped());
  CHECK(what.enumerator().keyToValue("frost") == 5);
  CHECK(property_of(mo, "next").isEnumType());

  const auto load = property_of(mo, "load");
  CHECK(load.isEnumType());
  CHECK(not load.enumerator().isScoped());

  const auto does = property_of(mo, "does");
  CHECK(does.isEnumType());
  CHECK(does.isFlagType());
  CHECK(std::string_view{does.enumerator().name()} == "traits");
  CHECK(std::string_view{does.enumerator().enumName()} == "trait");
}

TEST_CASE("a skipped enumeration, and one of a nested namespace, stay silent")
{
  const QMetaObject& mo = yard::carrier::staticMetaObject;
  CHECK(not property_of(mo, "unseen").isEnumType());
  CHECK(not property_of(mo, "deeper").isEnumType());
  CHECK(std::string_view{property_of(mo, "deeper").typeName()} == "yard::inner::silent");
}

TEST_CASE("an enumeration of a file that does not annotate the namespace stays silent")
{
  CHECK(not property_of(onlooker::staticMetaObject, "plain").isEnumType());
  CHECK(onlooker::staticMetaObject.d.relatedMetaObjects == nullptr);
  CHECK(QMetaType::fromType<yard::unmarked>().metaObject() == nullptr);
}

TEST_CASE("a class of another namespace, a gadget and a derived class name the enumeration too")
{
  const QMetaObject& mo = qt::meta_object_of<crate>();
  crate              box;

  CHECK(property_of(mo, "what").isEnumType());
  CHECK(property_of(mo, "when").isEnumType());
  CHECK(related_to(mo).size() == 1);

  bool held = false;
  CHECK(mo.method(mo.indexOfMethod("holds(yard::kind)"))
            .invokeOnGadget(&box, qReturnArg(held), yard::kind::frost));
  CHECK(held);

  CHECK(property_of(specialist::staticMetaObject, "when").isEnumType());
  CHECK(property_of(specialist::staticMetaObject, "what").isEnumType());
}

TEST_CASE("text converts to an enumeration of a published namespace and back")
{
  yard::carrier c;
  CHECK(c.property("what").toString() == QStringLiteral("frost"));
  CHECK(c.setProperty("what", QStringLiteral("gun")));
  CHECK(c.what == yard::kind::gun);
  CHECK(QVariant::fromValue(yard::traits{yard::slow}).toString() == QStringLiteral("slow"));
}

TEST_CASE("an enumeration of a published namespace crosses a signal, a slot and an invocable")
{
  yard::carrier source;
  yard::carrier target;
  yard::kind    heard = yard::kind::gun;

  QObject::connect(
      &source, &yard::carrier::built, &target, [&](yard::kind k, yard::traits) { heard = k; });
  REQUIRE(
      QObject::connect(
          &source, SIGNAL(built(yard::kind, yard::traits)), &target, SLOT(take(yard::kind))));

  target.what = yard::kind::gun;
  source.built(yard::kind::frost, yard::slow);
  CHECK(heard == yard::kind::frost);
  CHECK(target.what == yard::kind::frost);

  auto before = yard::kind::gun;
  CHECK(QMetaObject::invokeMethod(&target, "swap", qReturnArg(before), yard::kind::gun));
  CHECK(before == yard::kind::frost);
  CHECK(target.what == yard::kind::gun);
}

TEST_CASE("the metaobject a class links holds the enumerations of its properties and no other")
{
  const auto related = related_to(yard::carrier::staticMetaObject);
  REQUIRE(related.size() == 1);
  CHECK(std::string_view{related.front()->className()} == "yard");
  CHECK(related.front()->classInfoCount() == 0);
  CHECK(enumerators_in(*related.front()) == std::vector<std::string>{"kind", "weight", "traits"});
  CHECK(onlooker::staticMetaObject.d.relatedMetaObjects == nullptr);
}

TEST_CASE("two translation units that see different enumerations of a namespace agree on a class")
{
  CHECK(carrier_seen_elsewhere() == &yard::carrier::staticMetaObject);
  CHECK(kind_scope_seen_elsewhere() == QMetaType::fromType<yard::kind>().metaObject());
  CHECK(property_of(*carrier_seen_elsewhere(), "what").isEnumType());
}

TEST_CASE("a QFlags alias in another file than its enumeration does not count")
{
  static_assert(not qtd::is_namespace_enum(^^QFlags<yard::tone>));
  static_assert(not qtd::in_published_namespace(^^yard::tones));
  static_assert(not qtd::in_published_namespace(^^yard::shades));

  CHECK(painter_seen_elsewhere() == &yard::painter::staticMetaObject);
  const auto uses = property_of(yard::painter::staticMetaObject, "uses");
  CHECK(not uses.isEnumType());
  CHECK(uses.notifySignal().methodSignature() == "usesChanged(QFlags<yard::tone>)");
  CHECK(related_to(yard::painter::staticMetaObject).empty());
}

namespace depot
{
enum class [[= qt::publish]] State
{
  open,
  closed
};
enum class Plain
{
  one
};
enum Trait
{
  Cheap = 1
};
using Traits [[= qt::publish]] = QFlags<Trait>;

struct counter : qt::object<counter>
{
  [[= qt::prop{}]] State         now = State::open;
  [[= qt::prop{}]] Plain         plain{};
  [[= qt::prop{}]] QFlags<Trait> has;
};
}

REFLEX_QT_MODULE(depot_types, m)
{
  m.expose<^^depot>();
}

TEST_CASE("qt::publish on an enumeration publishes it, whatever its namespace says")
{
  const QMetaObject& mo = depot::counter::staticMetaObject;
  CHECK(property_of(mo, "now").isEnumType());
  CHECK(not property_of(mo, "plain").isEnumType());
  CHECK(property_of(mo, "has").isFlagType());

  const auto files = moc::metatypes_of<depot_types>();
  REQUIRE(files.size() == 1);
  auto const& described = files.front().classes.back();
  CHECK(described.qualifiedClassName == "depot");
  CHECK(described.classInfos.empty());
  REQUIRE(described.enums.size() == 2);
  CHECK(described.enums.front().name == "State");
  CHECK(described.enums.back().name == "Traits");
}

TEST_CASE("each enumeration that Qt or QML will not find gets a line, unless it is skipped")
{
  constexpr auto lines = std::define_static_array(qtd::unseen_enums_of(^^yard));

  const auto has = [lines](std::string_view line) { return std::ranges::contains(lines, line); };
  CHECK(has("yard::kind starts with no uppercase letter: QML does not find Yard.kind, only its "
            "values that start with one, as Yard.<value>"));
  CHECK(has("yard::_kept starts with no uppercase letter: QML does not find Yard._kept, only its "
            "values that start with one, as Yard.<value>"));
  CHECK(has("yard::unmarked is not published, its file does not annotate the namespace with "
            "qt::publish"));
  CHECK(has("yard::shades is not published, yard::tone is declared in another file"));
  CHECK(not std::ranges::any_of(
      lines, [](std::string_view line) { return line.contains("hidden"); }));
  static_assert(qtd::unseen_enums_of(^^depot).empty());
}

REFLEX_QT_MODULE(yard_types, m)
{
  m.expose<^^yard>();
  m.expose<^^yard>();
}

TEST_CASE("a module describes a published namespace once, with every enumeration it publishes")
{
  const auto files = moc::metatypes_of<yard_types>();
  REQUIRE(files.size() == 1);
  REQUIRE(files.front().classes.size() == 3);

  auto const& described = files.front().classes.back();
  CHECK(described.className == "yard");
  CHECK(described.qualifiedClassName == "yard");
  CHECK(described.namespace_ == true);
  CHECK(not described.gadget.has_value());
  REQUIRE(described.classInfos.size() == 1);
  CHECK(described.classInfos.front().name == "QML.Element");
  CHECK(described.classInfos.front().value == "Yard");

  std::vector<std::string> names;
  for(auto const& e : described.enums)
  {
    names.push_back(e.name);
  }
  CHECK(names
        == std::vector<std::string>{
            "kind", "weight", "trait", "traits", "tone", "phase", "season", "_kept"});
}

TEST_CASE("the generated header declares what the registration takes the address of")
{
  const auto text = moc::format_namespaces<yard_types>();
  CHECK(text.contains("/namespace/kinds.hpp>\n"));
  CHECK(text.contains("/namespace/annotated-kinds.hpp>\n"));
  CHECK(not text.contains("more-kinds.hpp"));
  CHECK(text.contains(
      "\nnamespace yard\n{\nstatic constexpr const QMetaObject& staticMetaObject =\n"));
  CHECK(
      text.contains("class_info_list<\"QML.Element\", \"Yard\">, ::yard::kind, ::yard::weight, "));

  const auto files = moc::metatypes_of<yard_types>({.namespace_header = "/nowhere/generated.hpp"});
  REQUIRE(files.size() == 2);
  CHECK(files.back().inputFile == "/nowhere/generated.hpp");
}

namespace bad
{
namespace[[= qt::publish, = qt::qml{.name = "First"}]] torn
{
enum class e
{
  x
};
} // namespace torn
namespace[[= qt::publish, = qt::qml{.name = "Second"}]] torn
{}
namespace[[= qt::publish, = qt::qml{}]] lowercase
{
enum class e
{
  x
};
} // namespace lowercase
namespace[[= qt::publish, = qt::qml{.name = "Made", .singleton = true}]] created
{
enum class e
{
  x
};
} // namespace created
namespace[[= qt::publish, = qt::qml{.name = "Empty"}]] empty
{}
namespace[[= qt::qml{.name = "Unpublished"}]] unpublished
{
enum class e
{
  x
};
} // namespace unpublished
namespace[[= qt::publish]] twice
{
Q_NAMESPACE
enum class e
{
  x
};
} // namespace twice
namespace[[= qt::publish]] quiet
{}
namespace[[= qt::publish]] opaque
{
enum class e : int;
}
} // namespace bad

TEST_CASE("a namespace annotation that cannot be honoured is rejected by name")
{
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the namespace bad::torn gives QML.Element as First and as Second in two blocks; keep one",
        qtd::namespace_scope_of(^^bad::torn));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the namespace bad::lowercase is named \"lowercase\" in QML, where the name has to start "
        "with an uppercase letter",
        qtd::namespace_scope_of(^^bad::lowercase));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the namespace bad::created carries .singleton, .uncreatable or .structured",
        qtd::namespace_scope_of(^^bad::created));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the namespace bad::empty is named in QML and publishes no enumeration",
        qtd::namespace_scope_of(^^bad::empty));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the namespace bad::unpublished is named in QML and publishes no enumeration; annotate one "
        "with qt::publish",
        qtd::namespace_scope_of(^^bad::unpublished));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the namespace bad::twice has a qt::publish and is a Q_NAMESPACE, which moc publishes",
        qtd::namespace_scope_of(^^bad::twice));
  }
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH(
        "bad::opaque::e is published and only declared here; include its definition",
        qtd::is_namespace_enum(^^bad::opaque::e));
  }
  static_assert(qtd::namespace_scope_of(^^bad::quiet) == reflex::meta::null);
}
