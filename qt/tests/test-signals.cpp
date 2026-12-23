#include "moc-shapes.hpp"

#include <doctest/doctest.h>

#include <reflex/const_check.hpp>
#include <reflex/qt.hpp>

#include <QtCore/QCoreApplication>
#include <QtCore/QMetaMethod>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QThread>
#include <QtCore/QTimer>

#include <memory>
#include <type_traits>

using namespace reflex::qt;

struct payload
{
  int value = 0;

  bool operator==(payload const&) const = default;
};

struct emitter : reflex::qt::object<emitter>
{
  signal<>                    ping{this};
  signal<int, defaulted<int>> pair{this, 42};
  signal<payload>             boxed{this};

  [[= slot]] void onPing()
  {
    ++pings;
  }

  [[= slot]] void onPair(int a = -1, int b = -1)
  {
    ++pairs;
    last_a = a;
    last_b = b;
  }

  [[= slot]] void onBoxed(payload const& p)
  {
    ++boxes;
    last_payload = p;
  }

  [[= slot]] void onName(QString const& name)
  {
    last_name = name;
  }

  [[= prop{}]] int level = 0;
  [[= prop{}]] int depth = 0;

  int     pings  = 0;
  int     pairs  = 0;
  int     boxes  = 0;
  int     last_a = -1;
  int     last_b = -1;
  payload last_payload;
  QString last_name;
};

struct speller : reflex::qt::object<speller>
{
  signal<const char*, QList<unsigned int>> spoke{this};
  signal<int&>                             lent{this};
  signal<shape_box<unsigned int>::bits>    flagged{this};
  signal<shape_box<unsigned int>::mode>    moded{this};

  [[= slot]] void hear(const char* text, QList<unsigned int> const& numbers)
  {
    heard = QString::fromUtf8(text);
    count = numbers.size();
  }

  [[= slot]] void onModed(shape_box<unsigned int>::mode mode)
  {
    fast = mode == shape_box<unsigned int>::mode::fast;
  }

  [[= slot]] void bump(int& value)
  {
    seen = ++value;
  }

  [[= invocable]] const QObject* self() const
  {
    return this;
  }

  [[= prop{}]] QString title;

  QString   heard;
  qsizetype count = 0;
  int       seen  = 0;
  bool      fast  = false;
};

struct rvalue_slot : reflex::qt::object<rvalue_slot>
{
  [[= slot]] void take(int&&)
  {
  }
};

struct rvalue_invocable : reflex::qt::object<rvalue_invocable>
{
  [[= invocable]] void take(QString, QString&&)
  {
  }
};

struct rvalue_signal : reflex::qt::object<rvalue_signal>
{
  signal<int&&> taken{this};
};

struct converting_emitter : reflex::qt::object<converting_emitter>
{
  signal<const QString&>                 said{this};
  signal<int, defaulted<const QString&>> noted{this, QStringLiteral("a default on the heap")};
  signal<double>                         measured{this};
};

struct no_signal : reflex::qt::object<no_signal>
{
};

struct one_signal : reflex::qt::object<one_signal>
{
  signal<> only{this};
};

struct two_signals : reflex::qt::object<two_signals>
{
  signal<> left{this};
  signal<> right{this};
};

static_assert(sizeof(one_signal) == sizeof(no_signal) + sizeof(void*),
              "a signal costs one pointer");
static_assert(sizeof(two_signals) == sizeof(no_signal) + 2 * sizeof(void*));
static_assert(not std::is_default_constructible_v<decltype(one_signal::only)>);
static_assert(not std::is_copy_constructible_v<decltype(one_signal::only)>);

struct spread : reflex::qt::object<spread>
{
  signal<int, defaulted<int>, defaulted<int>> three{this, 20, 30};

  [[= slot]] void onThree(int a, int b, int c)
  {
    last = {a, b, c};
  }

  std::array<int, 3> last{};
};

namespace
{
QCoreApplication& application()
{
  static int              argc   = 1;
  static char             arg0[] = "reflex-test-qt-signals";
  static char*            argv[] = {arg0, nullptr};
  static QCoreApplication instance(argc, argv);
  return instance;
}
}

TEST_CASE("new-style connect, reflex signal to reflex slot")
{
  emitter sender;
  emitter receiver;

  QObject::connect(&sender, &emitter::ping, &receiver, &emitter::onPing);
  sender.ping();
  CHECK(receiver.pings == 1);

  QObject::connect(&sender, &emitter::pair, &receiver, &emitter::onPair);
  sender.pair(7, 8);
  CHECK(receiver.pairs == 1);
  CHECK(receiver.last_a == 7);
  CHECK(receiver.last_b == 8);

  sender.pair(9);
  CHECK(receiver.pairs == 2);
  CHECK(receiver.last_a == 9);
  CHECK(receiver.last_b == 42);
}

TEST_CASE("an emission converts its arguments as a call does")
{
  converting_emitter e;
  QStringList        heard;
  double             measured = 0;
  QObject::connect(&e, &converting_emitter::said, [&heard](QString const& s) { heard << s; });
  QObject::connect(
      &e, &converting_emitter::noted, [&heard](int, QString const& s) { heard << s; });
  QObject::connect(&e, &converting_emitter::measured, [&measured](double v) { measured = v; });

  e.said("a literal longer than any small buffer");
  const QString named = QStringLiteral("named");
  e.said(named);
  e.noted(1);
  e.noted(2, "given");
  e.measured(3);

  CHECK(heard
        == QStringList{"a literal longer than any small buffer",
                       "named",
                       "a default on the heap",
                       "given"});
  CHECK(measured == 3.0);
}

TEST_CASE("an omitted default outlives a slot that deletes the sender")
{
  auto*     doomed = new converting_emitter;
  qsizetype length = 0;
  QObject::connect(doomed,
                   &converting_emitter::noted,
                   [&length, doomed](int, QString const& s)
                   {
                     delete doomed;
                     length = s.size();
                   });
  doomed->noted(1);
  CHECK(length == QStringLiteral("a default on the heap").size());
}

TEST_CASE("two empty signals next to each other emit separately")
{
  two_signals s;
  int         left  = 0;
  int         right = 0;
  QObject::connect(&s, &two_signals::left, [&left] { ++left; });
  QObject::connect(&s, &two_signals::right, [&right] { ++right; });

  s.left();
  CHECK(left == 1);
  CHECK(right == 0);

  s.right();
  CHECK(left == 1);
  CHECK(right == 1);
}

TEST_CASE("a signal with two defaults fills them from the right end")
{
  spread sender;
  spread receiver;

  QObject::connect(&sender, &spread::three, &receiver, &spread::onThree);

  sender.three(1, 2, 3);
  CHECK(receiver.last == std::array{1, 2, 3});

  sender.three(1, 2);
  CHECK(receiver.last == std::array{1, 2, 30});

  sender.three(1);
  CHECK(receiver.last == std::array{1, 20, 30});
}

TEST_CASE("new-style connect across the moc boundary")
{
  application();

  emitter reflex_side;
  QTimer  real_side;
  real_side.setInterval(100000);

  QObject::connect(&reflex_side, &emitter::ping, &real_side, qOverload<>(&QTimer::start));
  CHECK(not real_side.isActive());
  reflex_side.ping();
  CHECK(real_side.isActive());
  real_side.stop();

  QObject real_sender;
  QObject::connect(&real_sender, &QObject::objectNameChanged, &reflex_side, &emitter::onName);
  real_sender.setObjectName(QStringLiteral("hello"));
  CHECK(reflex_side.last_name == QStringLiteral("hello"));
}

TEST_CASE("string-based connect across the moc boundary")
{
  application();

  emitter reflex_side;
  QTimer  real_side;
  real_side.setInterval(100000);

  QObject::connect(&reflex_side, SIGNAL(ping()), &real_side, SLOT(start()));
  reflex_side.ping();
  CHECK(real_side.isActive());
  real_side.stop();

  QObject real_sender;
  QObject::connect(&real_sender, SIGNAL(objectNameChanged(QString)), &reflex_side, SLOT(onName(QString)));
  real_sender.setObjectName(QStringLiteral("world"));
  CHECK(reflex_side.last_name == QStringLiteral("world"));
}

TEST_CASE("a method signature reads the way Qt normalizes it")
{
  const QMetaObject& mo = speller::staticMetaObject;
  const int          at = mo.methodOffset();

  CHECK(mo.method(at + 0).methodSignature()
        == QMetaObject::normalizedSignature("spoke(const char*, QList<unsigned int>)"));
  CHECK(mo.method(at + 0).methodSignature() == "spoke(const char*,QList<uint>)");
  CHECK(mo.method(at + 0).parameterTypeName(0) == "const char*");
  CHECK(mo.method(at + 0).parameterTypeName(1) == "QList<uint>");

  const int self = mo.indexOfMethod("self()");
  REQUIRE(self >= 0);
  CHECK(std::string_view{mo.method(self).typeName()} == "const QObject*");
}

TEST_CASE("string-based connect finds a const pointer and a normalized list")
{
  speller s;

  REQUIRE(QObject::connect(&s,
                           SIGNAL(spoke(const char*, QList<unsigned int>)),
                           &s,
                           SLOT(hear(const char*, QList<unsigned int>))));
  s.spoke("hello", QList<unsigned int>{1, 2});
  CHECK(s.heard == "hello");
  CHECK(s.count == 2);
}

TEST_CASE("string-based lookup finds an enum and a flags alias of a template instance")
{
  const QMetaObject& mo = speller::staticMetaObject;
  CHECK(mo.indexOfSignal(QMetaObject::normalizedSignature("flagged(shape_box<unsigned int>::bits)"))
        >= 0);

  speller s;
  REQUIRE(QObject::connect(&s,
                           SIGNAL(moded( shape_box<unsigned int>::mode )),
                           &s,
                           SLOT(onModed(shape_box<unsigned int>::mode))));
  s.moded(shape_box<unsigned int>::mode::fast);
  CHECK(s.fast);
}

TEST_CASE("a reference parameter is published as a value")
{
  application();

  speller            s;
  const QMetaObject& mo = speller::staticMetaObject;
  CHECK(mo.indexOfSlot("bump(int)") >= 0);
  CHECK(mo.indexOfSignal("lent(int)") >= 0);

  int x = 4;
  REQUIRE(QMetaObject::invokeMethod(&s, "bump", Q_ARG(int, x)));
  CHECK(s.seen == 5);
  CHECK(x == 5);

  REQUIRE(QObject::connect(&s, SIGNAL(lent(int)), &s, SLOT(bump(int)), Qt::QueuedConnection));
  s.lent(x);
  QCoreApplication::processEvents();
  CHECK(s.seen == 6);
  CHECK(x == 5);
}

TEST_CASE("an rvalue reference parameter is rejected by name")
{
  namespace qtd = reflex::qt::detail;

  consteval
  {
    const auto of = [](std::meta::info owner, std::string_view name)
    {
      return reflex::meta::member_named(owner, name, reflex::meta::access_context::unchecked());
    };

    REFLEX_CONSTEVAL_NOTHROW(qtd::check_method_parameters(of(^^speller, "bump")));
    REFLEX_CONSTEVAL_NOTHROW(qtd::check_method_parameters(of(^^speller, "lent")));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "rvalue_slot::take takes int&&, and a metacall only has an lvalue to pass; take int "
        "by value or by const reference instead",
        qtd::check_method_parameters(of(^^rvalue_slot, "take")));
    REFLEX_CONSTEVAL_THROWS_WITH("rvalue_invocable::take takes QString&&",
                                 qtd::check_method_parameters(of(^^rvalue_invocable, "take")));
    REFLEX_CONSTEVAL_THROWS_WITH("rvalue_signal::taken takes int&&",
                                 qtd::check_method_parameters(of(^^rvalue_signal, "taken")));
  }
}

TEST_CASE("connecting the one-argument form of a defaulted signal delivers once")
{
  emitter sender;
  emitter receiver;

  REQUIRE(QObject::connect(&sender, SIGNAL(pair(int)), &receiver, SLOT(onPair(int))));

  sender.pair(5, 6);
  CHECK(receiver.pairs == 1);
  CHECK(receiver.last_a == 5);
  CHECK(receiver.last_b == -1);

  sender.pair(11);
  CHECK(receiver.pairs == 2);
  CHECK(receiver.last_a == 11);
}

TEST_CASE("connect to a lambda, and disconnect it again")
{
  emitter sender;
  int     seen = 0;

  const auto connection = QObject::connect(&sender, &emitter::ping, [&seen] { ++seen; });
  REQUIRE(connection);
  sender.ping();
  CHECK(seen == 1);

  CHECK(QObject::disconnect(connection));
  sender.ping();
  CHECK(seen == 1);
}

TEST_CASE("a property notifies through its generated signal")
{
  emitter sender;
  int     notified = 0;

  QObject::connect(&sender, &emitter::propertyChanged<"level">, &sender, [&notified] { ++notified; });

  sender.setProperty<"level">(3);
  CHECK(sender.level == 3);
  CHECK(notified == 1);

  sender.setProperty<"level">(3);
  CHECK(notified == 1);

  sender.setProperty("level", 4);
  CHECK(notified == 2);
}

TEST_CASE("a queued connection marshals a custom argument")
{
#if QT_VERSION < QT_VERSION_CHECK(6, 12, 0)
  static_assert(not QtPrivate::TypesAreDeclaredMetaType<QtPrivate::List<payload>>::Value,
                "the fallback below is only interesting while payload is not a declared metatype");
#endif

  application();

  emitter sender;
  emitter receiver;

  QObject::connect(&sender, &emitter::boxed, &receiver, &emitter::onBoxed, Qt::QueuedConnection);
  sender.boxed(payload{7});
  CHECK(receiver.boxes == 0);

  QCoreApplication::processEvents();
  CHECK(receiver.boxes == 1);
  CHECK(receiver.last_payload == payload{7});
}

TEST_CASE("a cross-thread connection marshals a custom argument")
{
  application();

  emitter  sender;
  QThread  worker;
  auto*    receiver = new emitter;
  receiver->moveToThread(&worker);

  QObject::connect(&sender, &emitter::boxed, receiver, &emitter::onBoxed);

  worker.start();
  sender.boxed(payload{11});
  QMetaObject::invokeMethod(receiver, [&worker] { worker.quit(); }, Qt::QueuedConnection);
  REQUIRE(worker.wait());

  CHECK(receiver->boxes == 1);
  CHECK(receiver->last_payload == payload{11});
  delete receiver;
}

TEST_CASE("a signal chains into another signal")
{
  emitter sender;
  emitter receiver;

  QObject::connect(&sender, &emitter::pair, &receiver, &emitter::pair);
  QObject::connect(&receiver, &emitter::pair, &receiver, &emitter::onPair);

  sender.pair(7, 8);

  CHECK(receiver.pairs == 1);
  CHECK(receiver.last_a == 7);
  CHECK(receiver.last_b == 8);

  sender.pair(9);

  CHECK(receiver.pairs == 2);
  CHECK(receiver.last_a == 9);
  CHECK(receiver.last_b == 42);
}

TEST_CASE("a chained signal disconnects through its connection, not its pointer")
{
  emitter sender;
  emitter receiver;

  const auto chain = QObject::connect(&sender, &emitter::pair, &receiver, &emitter::pair);
  QObject::connect(&receiver, &emitter::pair, &receiver, &emitter::onPair);

  CHECK(not QObject::disconnect(&sender, &emitter::pair, &receiver, &emitter::pair));

  sender.pair(1, 2);
  CHECK(receiver.pairs == 1);

  CHECK(QObject::disconnect(chain));

  sender.pair(3, 4);
  CHECK(receiver.pairs == 1);
}

TEST_CASE("each notifier resolves to its own property")
{
  emitter sender;
  int     levels = 0;
  int     depths = 0;

  QObject::connect(&sender, &emitter::propertyChanged<"level">, &sender, [&levels] { ++levels; });
  QObject::connect(&sender, &emitter::propertyChanged<"depth">, &sender, [&depths] { ++depths; });

  sender.setProperty<"level">(1);
  CHECK(levels == 1);
  CHECK(depths == 0);

  sender.setProperty<"depth">(2);
  CHECK(levels == 1);
  CHECK(depths == 1);
}

struct sealed : reflex::qt::object<sealed>
{
  friend reflex::qt::access<sealed>;

  [[= invocable]] void fire()
  {
    hushed(1);
  }

  [[= slot]] void onHushed(int n)
  {
    heard += n;
  }

  int heard = 0;

private:
  signal<int> hushed{this};
};

TEST_CASE("a private signal is published public the way every moc signal is")
{
  const auto index = sealed::staticMetaObject.indexOfSignal("hushed(int)");
  REQUIRE(index >= 0);
  CHECK(sealed::staticMetaObject.method(index).access() == QMetaMethod::Public);

  sealed sender;
  sealed receiver;
  REQUIRE(QObject::connect(&sender, SIGNAL(hushed(int)), &receiver, SLOT(onHushed(int))));
  sender.fire();
  CHECK(receiver.heard == 1);
}

TEST_CASE("a queued connection to a property delivers the value it had")
{
  application();

  emitter   sender;
  QList<int> levels;
  REQUIRE(QObject::connect(
      &sender,
      &emitter::level,
      &sender,
      [&levels](int value) { levels.push_back(value); },
      Qt::QueuedConnection));

  sender.set(sender.level, 1);
  sender.set(sender.level, 2);
  CHECK(levels.isEmpty());

  QCoreApplication::processEvents();
  CHECK(levels == QList<int>{1, 2});
}

TEST_CASE("a signal chains into a property's notify signal")
{
  emitter source;
  emitter relay;
  int     level = 0;
  QObject::connect(&relay, &emitter::level, [&level](int value) { level = value; });
  REQUIRE(QObject::connect(
      &source, &emitter::level, &relay, &emitter::propertyChanged<"level">));

  source.set(source.level, 3);
  CHECK(level == 3);
}

TEST_CASE("a reflex signal and a moc signal write a property")
{
  emitter source;
  emitter target;
  REQUIRE(QObject::connect(&source, &emitter::pair, &target, &emitter::level));
  source.pair(6);
  CHECK(target.level == 6);

  speller named;
  QObject real;
  REQUIRE(QObject::connect(&real, &QObject::objectNameChanged, &named, &speller::title));
  real.setObjectName(QStringLiteral("moc"));
  CHECK(named.title == "moc");
}

TEST_CASE("a queued connection writes a property, and a dead receiver gets nothing")
{
  application();

  emitter source;
  emitter target;
  auto    gone = std::make_unique<emitter>();
  REQUIRE(QObject::connect(
      &source, &emitter::level, &target, &emitter::depth, Qt::QueuedConnection));
  REQUIRE(QObject::connect(
      &source, &emitter::level, gone.get(), &emitter::depth, Qt::QueuedConnection));

  source.set(source.level, 4);
  gone.reset();
  CHECK(target.depth == 0);

  QCoreApplication::processEvents();
  CHECK(target.depth == 4);
}

TEST_CASE("a connection to a property is undone through its handle")
{
  emitter source;
  emitter target;

  const auto bound = QObject::connect(&source, &emitter::level, &target, &emitter::level);
  CHECK(not QObject::disconnect(&source, &emitter::level, &target, &emitter::level));
  CHECK(QObject::disconnect(bound));

  source.set(source.level, 4);
  CHECK(target.level == 0);
}
