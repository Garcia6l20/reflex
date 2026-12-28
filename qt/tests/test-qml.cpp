#include "moc-qml-mirror.hpp"

#include <doctest/doctest.h>

#include <reflex/const_check.hpp>
#include <reflex/qt/moc/export.hpp>
#include <reflex/qt/qml.hpp>

#include <QtCore/QMetaClassInfo>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QTypeRevision>

#include <string>
#include <string_view>
#include <vector>

namespace qt  = reflex::qt;
namespace moc = reflex::qt::moc;

struct [[= qt::qml{}]] plain : qt::object<plain>
{
  [[= qt::prop{}]] int value = 0;
};

struct [[= qt::qml{.name = "Gauge"}]] named : qt::object<named>
{
};

struct [[= qt::qml{.singleton = true}]] lone : qt::object<lone>
{
};

struct [[= qt::qml{.uncreatable = "ask the factory"}]] sealed : qt::object<sealed>
{
};

struct [[= qt::qml{.name = "span", .added_in = {2, 3}, .removed_in = {3, 0}}]] versioned
    : qt::gadget<versioned>
{
};

struct [[= qt::qml{}]] [[= qt::classinfo{"author", "reflex"}]] mixed : qt::object<mixed>
{
};

struct bare : qt::object<bare>
{
};

struct [[= qt::qml{}]] [[= qt::qml{.singleton = true}]] twice : qt::object<twice>
{
};

struct [[= qt::qml{.name = ""}]] nameless : qt::object<nameless>
{
};

namespace values
{
struct [[= qt::publish, = qt::qml{.name = "adopted"}]] adopted
{
  [[= qt::prop{}]] int x = 0;
};
struct [[= qt::qml{.name = "off", .structured = false}]] off : qt::gadget<off>
{
};
struct [[= qt::qml{.name = "off", .uncreatable = "no"}]] uncreatable : qt::gadget<uncreatable>
{
};
struct [[= qt::qml{.name = "started"}]] started : qt::gadget<started>
{
  explicit started(int)
  {}
};
struct [[= qt::qml{.name = "off", .structured = false}]] off_over_on : qt::gadget<off_over_on, adopted>
{
};
struct [[= qt::qml{.name = "both"}, = qt::classinfo{"QML.Creatable", "true"},
         = qt::classinfo{"QML.CreationMethod", "structured"}]] both_by_hand
    : qt::gadget<both_by_hand>
{
};
struct [[= qt::qml{.name = "built"}, = qt::classinfo{"QML.CreationMethod", "construct"}]] built
    : qt::gadget<built>
{
};
struct [[= qt::qml{.name = "closed"}, = qt::classinfo{"QML.Creatable", "false"}]] closed
    : qt::gadget<closed>
{
};
struct [[= qt::qml{.name = "blank"}, = qt::classinfo{"QML.Creatable", ""}]] blank_creatable
    : qt::gadget<blank_creatable>
{
};
struct [[= qt::qml{.name = "blank"}, = qt::classinfo{"QML.CreationMethod", ""}]] blank_method
    : qt::gadget<blank_method>
{
};
struct [[= qt::qml{.name = "single", .singleton = true}]] single : qt::gadget<single>
{
};
struct [[= qt::publish]] unnamed
{
  [[= qt::prop{}]] int x = 0;
};
struct [[= qt::qml{.structured = false}]] element : qt::object<element>
{
};

struct [[= qt::qml{.structured = true}]] bad_element : qt::object<bad_element>
{
};
struct [[= qt::qml{.uncreatable = "no", .structured = true}]] bad_uncreatable
    : qt::gadget<bad_uncreatable>
{
};
struct [[= qt::qml{.singleton = true, .structured = true}]] bad_single : qt::gadget<bad_single>
{
};
struct [[= qt::qml{.structured = true}]] bad_started : qt::gadget<bad_started>
{
  explicit bad_started(int)
  {}
};
}

REFLEX_QT_MODULE(qml_types, m)
{
  m.expose<plain>();
  m.expose<lone>();
}

static auto class_infos_of(QMetaObject const& meta) -> std::vector<std::pair<std::string, std::string>>
{
  std::vector<std::pair<std::string, std::string>> found;
  for(int i = meta.classInfoOffset(); i < meta.classInfoCount(); ++i)
  {
    found.emplace_back(meta.classInfo(i).name(), meta.classInfo(i).value());
  }
  return found;
}

static auto class_infos_of(moc::class_meta const& described)
    -> std::vector<std::pair<std::string, std::string>>
{
  std::vector<std::pair<std::string, std::string>> found;
  for(auto const& entry : described.classInfos)
  {
    found.emplace_back(entry.name, entry.value);
  }
  return found;
}

using infos = std::vector<std::pair<std::string, std::string>>;

TEST_CASE("a bare qml annotation publishes QML.Element auto")
{
  const auto expected = class_infos_of(qml_plain::staticMetaObject);

  CHECK(expected == infos{{"QML.Element", "auto"}});
  CHECK(class_infos_of(plain::staticMetaObject) == expected);
  CHECK(class_infos_of(moc::describe<plain>()) == expected);
}

TEST_CASE("a named qml annotation publishes the name")
{
  const auto expected = class_infos_of(qml_named::staticMetaObject);

  CHECK(expected == infos{{"QML.Element", "Gauge"}});
  CHECK(class_infos_of(named::staticMetaObject) == expected);
  CHECK(class_infos_of(moc::describe<named>()) == expected);
}

TEST_CASE("a singleton publishes QML.Singleton after its element")
{
  const auto expected = class_infos_of(qml_lone::staticMetaObject);

  CHECK(expected == infos{{"QML.Element", "auto"}, {"QML.Singleton", "true"}});
  CHECK(class_infos_of(lone::staticMetaObject) == expected);
  CHECK(class_infos_of(moc::describe<lone>()) == expected);
}

TEST_CASE("an uncreatable type publishes its reason next to QML.Creatable")
{
  const auto expected = class_infos_of(qml_sealed::staticMetaObject);

  CHECK(expected
        == infos{{"QML.Element", "auto"},
                 {"QML.Creatable", "false"},
                 {"QML.UncreatableReason", "ask the factory"}});
  CHECK(class_infos_of(sealed::staticMetaObject) == expected);
  CHECK(class_infos_of(moc::describe<sealed>()) == expected);
}

TEST_CASE("a version is encoded the way moc encodes one")
{
  const auto expected = class_infos_of(qml_versioned::staticMetaObject);

  CHECK(expected
        == infos{{"QML.Element", "span"},
                 {"QML.Creatable", "true"},
                 {"QML.CreationMethod", "structured"},
                 {"QML.AddedInVersion",
                  std::to_string(QTypeRevision::fromVersion(2, 3).toEncodedVersion<quint16>())},
                 {"QML.RemovedInVersion",
                  std::to_string(QTypeRevision::fromVersion(3, 0).toEncodedVersion<quint16>())}});
  CHECK(class_infos_of(versioned::staticMetaObject) == expected);
  CHECK(class_infos_of(moc::describe<versioned>()) == expected);
}

TEST_CASE("qml class infos come before the classinfo annotations")
{
  const auto expected = class_infos_of(qml_mixed::staticMetaObject);

  CHECK(expected == infos{{"QML.Element", "auto"}, {"author", "reflex"}});
  CHECK(class_infos_of(mixed::staticMetaObject) == expected);
  CHECK(class_infos_of(moc::describe<mixed>()) == expected);
}

TEST_CASE("a gadget QML can start from is structured, unless something says no")
{
  using namespace values;
  const auto with = [](char const* name, infos rest)
  {
    rest.insert(rest.begin(), {"QML.Element", name});
    return rest;
  };
  const infos on{{"QML.Creatable", "true"}, {"QML.CreationMethod", "structured"}};

  CHECK(class_infos_of(qt::meta_object_of<adopted>()) == with("adopted", on));
  CHECK(class_infos_of(moc::describe<adopted>()) == with("adopted", on));
  CHECK(class_infos_of(both_by_hand::staticMetaObject) == with("both", on));
  CHECK(class_infos_of(off::staticMetaObject) == with("off", {}));
  CHECK(class_infos_of(off_over_on::staticMetaObject) == with("off", {}));
  CHECK(class_infos_of(started::staticMetaObject) == with("started", {}));
  CHECK(class_infos_of(uncreatable::staticMetaObject)
        == with("off", {{"QML.Creatable", "false"}, {"QML.UncreatableReason", "no"}}));
  CHECK(class_infos_of(built::staticMetaObject)
        == with("built", {{"QML.Creatable", "true"}, {"QML.CreationMethod", "construct"}}));
  CHECK(class_infos_of(closed::staticMetaObject) == with("closed", {{"QML.Creatable", "false"}}));
  CHECK(class_infos_of(blank_creatable::staticMetaObject)
        == with("blank", {{"QML.Creatable", ""}}));
  CHECK(class_infos_of(blank_method::staticMetaObject)
        == with("blank", {{"QML.Creatable", "true"}, {"QML.CreationMethod", ""}}));
  CHECK(class_infos_of(single::staticMetaObject) == with("single", {{"QML.Singleton", "true"}}));
  CHECK(class_infos_of(qt::meta_object_of<unnamed>()).empty());
  CHECK(class_infos_of(element::staticMetaObject) == with("auto", {}));
}

TEST_CASE("a class carrying no qml annotation publishes no class info")
{
  CHECK(class_infos_of(qml_none::staticMetaObject).empty());
  CHECK(class_infos_of(bare::staticMetaObject).empty());
  CHECK(class_infos_of(moc::describe<bare>()).empty());
}

consteval
{
  REFLEX_CONSTEVAL_NOTHROW(qt::detail::validate_qml(^^plain));
  REFLEX_CONSTEVAL_THROWS_WITH("twice carries more than one qml{} annotation; keep one",
                               qt::detail::validate_qml(^^twice));
  REFLEX_CONSTEVAL_THROWS_WITH("nameless carries an empty qml{} name; drop .name to publish it "
                               "as auto",
                               qt::detail::validate_qml(^^nameless));
  REFLEX_CONSTEVAL_THROWS_WITH("bad_element is declared .structured = true, and is an object, which "
                               "QML creates as an element; drop the flag",
                               qt::detail::validate_qml(^^values::bad_element));
  REFLEX_CONSTEVAL_THROWS_WITH("bad_uncreatable is declared .structured = true, and .uncreatable; "
                               "drop one of the two",
                               qt::detail::validate_qml(^^values::bad_uncreatable));
  REFLEX_CONSTEVAL_THROWS_WITH("bad_single is declared .structured = true, and .singleton, which the "
                               "engine creates; drop one of the two",
                               qt::detail::validate_qml(^^values::bad_single));
  REFLEX_CONSTEVAL_THROWS_WITH("bad_started is declared .structured = true, and has no default "
                               "constructor to start from; add one, or drop the flag",
                               qt::detail::validate_qml(^^values::bad_started));
}

static_assert(QQmlPrivate::QmlSingleton<lone>::Value);
static_assert(not QQmlPrivate::QmlSingleton<plain>::Value);
static_assert(not QQmlPrivate::QmlSingleton<QObject>::Value);

static_assert(QQmlPrivate::QmlUncreatable<sealed>::Value);
static_assert(not QQmlPrivate::QmlUncreatable<plain>::Value);
static_assert(not QQmlPrivate::QmlUncreatable<QObject>::Value);

TEST_CASE("a module body exposes a qml class like any other")
{
  const auto files = moc::metatypes_of<qml_types>();

  REQUIRE(files.size() == 1);
  REQUIRE(files.front().classes.size() == 2);
  CHECK(files.front().classes[0].className == "plain");
  CHECK(files.front().classes[1].className == "lone");
}

struct [[= qt::publish]] extent
{
  [[= qt::prop{}]] int width = 0;
};
struct [[= qt::publish]] over_published : extent
{
};
struct [[= qt::publish]] over_gadget : versioned
{
};
struct [[= qt::publish]] over_moc : qml_versioned
{
};

TEST_CASE("QML is handed the metaobject of a published struct and not its base's")
{
  CHECK(QQmlPrivate::StaticMetaObject<extent>::staticMetaObject() == &qt::meta_object_of<extent>());
  CHECK(QQmlPrivate::StaticMetaObject<over_published>::staticMetaObject()
        == &qt::meta_object_of<over_published>());
  CHECK(QQmlPrivate::StaticMetaObject<over_gadget>::staticMetaObject()
        == &qt::meta_object_of<over_gadget>());
  CHECK(QQmlPrivate::StaticMetaObject<over_moc>::staticMetaObject()
        == &qt::meta_object_of<over_moc>());
  CHECK(qt::meta_object_of<over_moc>().superClass() == &qml_versioned::staticMetaObject);
  CHECK(QQmlPrivate::StaticMetaObject<versioned>::staticMetaObject()
        == &versioned::staticMetaObject);
}
