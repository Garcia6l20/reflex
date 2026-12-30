#include <engine/types.hpp>

#include <doctest/doctest.h>

#include <QtCore/QCoreApplication>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QUrl>
#include <QtQml/QJSValue>
#include <QtQml/QQmlApplicationEngine>
#include <QtQml/QQmlComponent>

#include <memory>
#include <string>
#include <tuple>
#include <utility>

/** @file
 *
 * What a real `QQmlApplicationEngine` accepts, which is neither what
 * `qmltyperegistrar` writes nor what `qmllint` reads: the engine builds a
 * property cache of its own and rejects shapes both tools call clean, without
 * printing anything. `rootObjects()` coming back empty is the whole diagnosis
 * it offers, so every case here reads `QQmlComponent::errors()` first and
 * carries the text into the failure.
 */
namespace
{
QCoreApplication& application()
{
  static int              argc   = 1;
  static char             arg0[] = "reflex-test-qt-engine";
  static char*            argv[] = {arg0, nullptr};
  static QCoreApplication instance(argc, argv);
  return instance;
}

std::string load_errors(QQmlEngine& engine)
{
  QQmlComponent component(&engine);
  component.loadFromModule("Reflex.EngineTest", "Main");

  QString joined;
  for(auto const& error : component.errors())
  {
    joined += error.toString() + u'\n';
  }
  return joined.toStdString();
}
}

TEST_CASE("the engine builds a root object out of a reflex QML module")
{
  application();

  QQmlApplicationEngine engine;
  const auto            errors = load_errors(engine);
  INFO("QQmlComponent::errors(): " << errors);
  CHECK(errors.empty());

  engine.loadFromModule("Reflex.EngineTest", "Main");
  REQUIRE_FALSE(engine.rootObjects().isEmpty());
}

TEST_CASE("a private signal binds its QML handler")
{
  application();

  QQmlApplicationEngine engine;
  const auto            errors = load_errors(engine);
  INFO("QQmlComponent::errors(): " << errors);

  engine.loadFromModule("Reflex.EngineTest", "Main");
  REQUIRE_FALSE(engine.rootObjects().isEmpty());

  CHECK(engine.rootObjects().constFirst()->property("heard").toInt() == 42);
}

TEST_CASE("the engine calls a method taking a reference")
{
  application();

  QQmlApplicationEngine engine;
  engine.loadFromModule("Reflex.EngineTest", "Main");
  REQUIRE_FALSE(engine.rootObjects().isEmpty());
  CHECK(engine.rootObjects().constFirst()->property("following").toInt() == 6);
}

TEST_CASE("the engine follows a property written from C++ and from QML")
{
  application();

  QQmlApplicationEngine engine;
  engine.loadFromModule("Reflex.EngineTest", "Main");
  REQUIRE_FALSE(engine.rootObjects().isEmpty());

  auto* const root = engine.rootObjects().constFirst();
  CHECK(root->property("levels").value<QJSValue>().toVariant().toList()
        == QVariantList{42, 50});
  CHECK(root->property("boundLevel").toInt() == 50);

  CHECK(root->property("gauges").value<QJSValue>().toVariant().toList() == QVariantList{1, 9});
  CHECK(root->property("boundGauge").toInt() == 9);
  CHECK(root->property("limits").value<QJSValue>().toVariant().toList() == QVariantList{10, 3});
  CHECK(root->property("boundLimit").toInt() == 3);
}

TEST_CASE("the engine knows a property by its published name")
{
  application();

  QQmlApplicationEngine engine;
  const auto            errors = load_errors(engine);
  INFO("QQmlComponent::errors(): " << errors);
  CHECK(errors.empty());

  engine.loadFromModule("Reflex.EngineTest", "Main");
  REQUIRE_FALSE(engine.rootObjects().isEmpty());

  auto* const root = engine.rootObjects().constFirst();
  CHECK(root->property("boundSpeed").toInt() == 15);
  CHECK(root->property("speeds").value<QJSValue>().toVariant().toList() == QVariantList{12, 15});
  CHECK(root->property("boundDouble").toInt() == 30);
  CHECK(root->property("boundReachable").toInt() == 1550);
}

TEST_CASE("a handler of a generated signal reads the property, or takes the value")
{
  application();

  static QStringList warnings;
  warnings.clear();
  const auto previous = qInstallMessageHandler(
      [](QtMsgType, QMessageLogContext const&, QString const& text) { warnings.push_back(text); });

  QQmlEngine    engine;
  QQmlComponent component(&engine);
  component.setData(R"(
import QtQml
import Reflex.EngineTest

Probe {
    property var seen: []

    onLevelChanged: seen.push("read " + level)
    onSpeedChanged: v => seen.push("arrow " + v)
    onGaugeChanged: function(v) { seen.push("function " + v) }
    onReachableChanged: seen.push("computed " + reachable)
}
)",
                    QUrl{QStringLiteral("qrc:/handlers.qml")});
  const std::unique_ptr<QObject> root{component.create()};
  if(root)
  {
    root->setProperty("speed", 5);
    root->setProperty("level", 7);
    root->setProperty("gauge", 9);
  }
  qInstallMessageHandler(previous);

  INFO(component.errorString().toStdString());
  REQUIRE(root != nullptr);
  CHECK(warnings.join(u'\n').toStdString() == "");
  CHECK(root->property("seen").value<QJSValue>().toVariant().toStringList().join(u',').toStdString()
        == "arrow 5,computed 500,read 7,computed 507,function 9");
}

TEST_CASE("the engine reads adopted gadgets as QML value types")
{
  application();

  QQmlApplicationEngine engine;
  const auto            errors = load_errors(engine);
  INFO("QQmlComponent::errors(): " << errors);
  CHECK(errors.empty());

  engine.loadFromModule("Reflex.EngineTest", "Main");
  REQUIRE_FALSE(engine.rootObjects().isEmpty());

  auto* const root = engine.rootObjects().constFirst();
  CHECK(root->property("reach").toInt() == 7);
  CHECK(root->property("offsetNorm2").toInt() == 25);
  CHECK(root->property("sizeArea").toInt() == 42);
  CHECK(root->property("boxVolume").toInt() == 8 * 8 * 9 + 8);
  CHECK(root->property("coverSum").toInt() == 5 * 5 + 5 + 6);
  CHECK(root->property("trunkSum").toInt() == 7 * 7 + 8 * 10 + 9);
}

TEST_CASE("QML names an enumeration through its published namespace")
{
  application();

  QQmlApplicationEngine engine;
  const auto            errors = load_errors(engine);
  INFO("QQmlComponent::errors(): " << errors);
  CHECK(errors.empty());

  engine.loadFromModule("Reflex.EngineTest", "Main");
  REQUIRE_FALSE(engine.rootObjects().isEmpty());

  auto* const root = engine.rootObjects().constFirst();
  CHECK(root->property("shifted").toBool());
  CHECK(root->property("inGear").toBool());
  CHECK(root->property("paint").toInt() == 2);
}

TEST_CASE("QML writes a value type as a whole, unless it is declared .structured = false")
{
  application();

  const auto errors_of = [](char const* line)
  {
    static QStringList warnings;
    warnings.clear();
    const auto previous = qInstallMessageHandler(
        [](QtMsgType, QMessageLogContext const&, QString const& text) { warnings.push_back(text); });
    QQmlEngine    engine;
    QQmlComponent component(&engine);
    component.setData("import QtQml\nimport Reflex.EngineTest\n"
                      "Probe { property int told: 0; property var read\n"
                      "onOffsetChanged: ++told\n"
                      "Component.onCompleted: { "
                          + QByteArray{line} + " } }",
                      QUrl{QStringLiteral("qrc:/whole.qml")});
    const std::unique_ptr<QObject> root{component.create()};
    qInstallMessageHandler(previous);
    REQUIRE(root != nullptr);
    return std::pair{warnings.join(u'\n').toStdString(),
                     root->property("read").toString().toStdString()};
  };

  auto [warnings, read] = errors_of(
      "offset = { dx: 5, dy: 6 }; read = [offset.dx, offset.dy, told].join(' ')");
  CHECK(warnings == "");
  CHECK(read == "5 6 1");

  std::tie(warnings, read) = errors_of(
      "box = { width: 2, depth: 9 }; read = [box.width, box.depth].join(' ')");
  CHECK(warnings == "");
  CHECK(read == "2 9");

  std::tie(warnings, read) = errors_of(
      "trunk = { width: 2, depth: 3, height: 4 }; "
      "read = [trunk.width, trunk.depth, trunk.height].join(' ')");
  CHECK(warnings == "");
  CHECK(read == "2 3 4");

  std::tie(warnings, read) = errors_of("offset = { dx: 5 }; read = [offset.dx, offset.dy].join(' ')");
  CHECK(warnings == "");
  CHECK(read == "5 0");

  std::tie(warnings, read) = errors_of("read = norm2_of({ dx: 3, dy: 4 })");
  CHECK(warnings == "");
  CHECK(read == "25");

  std::tie(warnings, read) =
      errors_of("offset = { dx: 5, dz: 1 }; read = [offset.dx, offset.dy].join(' ')");
  CHECK(warnings == "");
  CHECK(read == "5 0");

  std::tie(warnings, read) = errors_of("offset = null; read = [offset.dx, offset.dy].join(' ')");
  CHECK(warnings == "");
  CHECK(read == "0 0");

  std::tie(warnings, read) = errors_of("size = { width: 2 }");
  CHECK(warnings.contains("Cannot assign QJSValue to engine_test::extent"));

  std::tie(warnings, read) = errors_of("size = { widht: 2 }");
  CHECK(warnings.contains("Cannot assign QJSValue to engine_test::extent"));

  std::tie(warnings, read) = errors_of("size = null");
  CHECK(warnings.contains("Cannot assign std::nullptr_t to engine_test::extent"));

  std::tie(warnings, read) = errors_of("mark = { dx: 1, color: 2 }");
  CHECK(warnings.contains("Cannot assign QJSValue to engine_test::marker"));
}

namespace
{
struct board : reflex::qt::object<board>
{
  [[= reflex::qt::prop{}]] int               map   = 1;
  [[= reflex::qt::prop{.write = false}]] int phase = 3;

  [[= reflex::qt::setter<^^map>]] void setMap(int to)
  {
    change(map, to, phase, 0);
  }
};
}

TEST_CASE("a write from QML tells what its setter changes in the order of the setter")
{
  application();

  QJSEngine   engine;
  board       b;
  QStringList told;
  QObject::connect(&b, &board::phase, [&](int value) { told << QString("phase %1").arg(value); });
  QObject::connect(&b, &board::map, [&](int value) { told << QString("map %1").arg(value); });
  QJSEngine::setObjectOwnership(&b, QJSEngine::CppOwnership);
  engine.globalObject().setProperty("board", engine.newQObject(&b));

  CHECK_FALSE(engine.evaluate("board.map = 2").isError());
  CHECK(told.join(u' ').toStdString() == "map 2 phase 0");
}

TEST_CASE("the engine drives a class template through a named subclass")
{
  application();

  QQmlApplicationEngine engine;
  const auto            errors = load_errors(engine);
  INFO("QQmlComponent::errors(): " << errors);
  CHECK(errors.empty());

  engine.loadFromModule("Reflex.EngineTest", "Main");
  REQUIRE_FALSE(engine.rootObjects().isEmpty());

  auto* const root = engine.rootObjects().constFirst();
  CHECK(root->property("held").toInt() == 40);

  auto* const holder = root->property("holder").value<QObject*>();
  REQUIRE(holder != nullptr);
  CHECK(std::string{holder->metaObject()->superClass()->className()} == "engine_test::holder<int>");
  CHECK(holder->property("value").toInt() == 20);
}

namespace
{
/** @brief its setter writes another property, whose slot may delete the object */
struct doomed : qt::object<doomed>
{
  [[= qt::prop{}]] int inner = 1;

  [[= qt::prop{}]] int outer = 1;
  [[= qt::setter<^^outer>]] void setOuter(int value)
  {
    outer = value;
    set(inner, value);
  }
  [[= qt::resetter<^^outer>]] void resetOuter()
  {
    outer = 0;
    set(inner, 0);
  }

  [[= qt::prop{}, = qt::depends<^^outer>]] int twice() const
  {
    return 2 * outer;
  }
};
}

TEST_CASE("a write and a reset from QML survive a slot deleting the object")
{
  application();

  for(const char* script : {"target.outer = 5", "target.outer = undefined", "target.inner = 5"})
  {
    CAPTURE(script);
    QQmlEngine      engine;
    QPointer<doomed> object = new doomed;
    int             later  = 0;
    QObject::connect(object, &doomed::inner, [&](int) { delete object.data(); });
    QObject::connect(object, &doomed::propertyChanged<"outer">, [&](int) { ++later; });
    QObject::connect(object, &doomed::propertyChanged<"twice">, [&](int) { ++later; });

    QQmlEngine::setObjectOwnership(object, QQmlEngine::CppOwnership);
    engine.globalObject().setProperty("target", engine.newQObject(object));
    const QJSValue result = engine.evaluate(script);
    CHECK_FALSE(result.isError());
    CHECK(object.isNull());
    CHECK(later == 0);
  }
}

namespace overriding
{
struct tower : qt::object<tower>
{
  [[= qt::prop{}]] int level = 1;

  [[= qt::prop{}, = qt::depends<^^level>]] virtual int range() const
  {
    return level;
  }
};
struct silent : qt::object<silent, tower>
{
  int range() const override
  {
    return 10 * level;
  }
};
struct constant : qt::object<constant, tower>
{
  [[= qt::prop{.constant = true}]] int range() const override
  {
    return 7;
  }
};
struct under_constant : qt::object<under_constant, constant>
{
  [[= qt::prop{.constant = true}]] int range() const override
  {
    return 8;
  }
};
struct last : qt::object<last, tower>
{
  [[= qt::prop{.constant = true, .final = true}]] int range() const override
  {
    return 9;
  }
};
struct renamed : qt::object<renamed, tower>
{
  [[= qt::prop{.constant = true, .name = "reach"}]] int range() const override
  {
    return 6;
  }
};
struct repeated : qt::object<repeated, tower>
{
  [[= qt::prop{.name = "range"}]] int m_range = 5;
};
}

namespace
{
struct endpoint : qt::object<endpoint>
{
  [[= qt::prop{}]] int port    = 80;
  [[= qt::prop{}]] int refused = 0;

  [[= qt::prop{}, = qt::depends<^^port, ^^refused>]] int sum() const
  {
    return port + refused;
  }

  [[= qt::setter<^^port>]] void setPort(int value)
  {
    const int before = port;
    port             = value;
    if(port > 65535)
    {
      change(refused, refused + 1);
      port = before;
    }
  }
};
}

TEST_CASE("a binding shows the real value after a setter put back the one QML wrote")
{
  application();
  endpoint   target;
  QQmlEngine engine;
  QQmlEngine::setObjectOwnership(&target, QQmlEngine::CppOwnership);
  QQmlComponent component{&engine};
  component.setData("import QtQml\n"
                    "QtObject { required property var target; property int sum: target.sum\n"
                    "           function write(value) { target.port = value } }",
                    QUrl{});
  const std::unique_ptr<QObject> root{
      component.createWithInitialProperties({{"target", QVariant::fromValue<QObject*>(&target)}})};
  REQUIRE_MESSAGE(root, component.errorString().toStdString());
  CHECK(root->property("sum") == 80);
  REQUIRE(QMetaObject::invokeMethod(root.get(), "write", Q_ARG(QVariant, 90000)));
  CHECK(target.port == 80);
  CHECK(root->property("sum") == 81);
}

TEST_CASE("the engine warns of a repeated property, and not of an override")
{
  application();
  using namespace overriding;

  static QStringList warnings;
  const auto         read = [](QObject& object) -> int
  {
    warnings.clear();
    const auto previous = qInstallMessageHandler(
        [](QtMsgType, QMessageLogContext const&, QString const& text) { warnings.push_back(text); });
    int value = 0;
    {
      QQmlEngine engine;
      QQmlEngine::setObjectOwnership(&object, QQmlEngine::CppOwnership);
      value = engine.newQObject(&object).property("range").toInt();
    }
    qInstallMessageHandler(previous);
    return value;
  };

  silent         inherits;
  constant       overrides;
  under_constant twice;
  last           ends;
  renamed        beside;
  CHECK(read(inherits) == 10);
  CHECK(warnings.join(u'\n').toStdString() == "");
  CHECK(read(overrides) == 7);
  CHECK(warnings.join(u'\n').toStdString() == "");
  CHECK(read(twice) == 8);
  CHECK(warnings.join(u'\n').toStdString() == "");
  CHECK(read(ends) == 9);
  CHECK(warnings.join(u'\n').toStdString() == "");
  CHECK(read(beside) == 6);
  CHECK(warnings.join(u'\n').toStdString() == "");

  repeated hides;
  CHECK(read(hides) == 5);
#if QT_VERSION >= QT_VERSION_CHECK(6, 11, 0)
  CHECK(warnings.join(u'\n').toStdString().contains(
      "overrides a member of the base object. Consider renaming it or adding final or override"));
#endif
}
