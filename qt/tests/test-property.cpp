#include <doctest/doctest.h>

#include <reflex/const_check.hpp>
#include <reflex/qt.hpp>

#include <QtCore/QMetaMethod>
#include <QtCore/QMetaProperty>
#include <QtCore/QString>
#include <QtCore/QVariant>

#include <memory>
#include <string_view>

using namespace reflex::qt;

struct accessed : reflex::qt::object<accessed>
{
  [[= prop{}]] int p1    = 0;
  [[= prop{}]] int plain = 0;

  [[= getter<^^p1>]] int getP1() const
  {
    return p1 * 2;
  }

  [[= setter<^^p1>]] void setP1(int value)
  {
    p1 = value / 2;
  }

  [[= listener<^^p1>]] void onP1Changed()
  {
    ++listener_calls;
    listener_saw_notification = notifications;
  }

  int listener_calls            = 0;
  int listener_saw_notification = -1;
  int notifications             = 0;
};

struct[[= reflex::qt::naming::qt_style]] conventional : reflex::qt::object<conventional>
{
  [[= prop{}]] int p1 = 0;

  int getP1() const
  {
    return p1 * 3;
  }

  void setP1(int value)
  {
    p1 = value / 3;
  }

  void onP1Changed()
  {
    ++listener_calls;
  }

  int listener_calls = 0;
};

struct[[= reflex::qt::naming::qt_style]] annotation_wins : reflex::qt::object<annotation_wins>
{
  [[= prop{}]] int p1 = 0;

  int getP1() const
  {
    return -1;
  }

  [[= getter<^^p1>]] int readP1() const
  {
    return p1 * 10;
  }
};

struct renamed_setter : reflex::qt::object<renamed_setter>
{
  [[= prop{}]] int p1 = 0;

  [[= setter<^^p1>]] void assignP1(int value)
  {
    p1 = value;
  }
};

struct locked : reflex::qt::object<locked>
{
  [[= prop{.write = false}]] int frozen = 7;
  [[= prop{}]] int               open   = 0;
};

struct flagged : reflex::qt::gadget<flagged>
{
  [[= prop{.write = false, .constant = true}]] int fixed = 3;
  [[= prop{.final = true, .required = true}]] int  both  = 0;
};

struct constant_alone : reflex::qt::object<constant_alone>
{
  [[= prop{.constant = true}]] int fixed = 3;
  [[= prop{}]] int                 open  = 0;
};

struct immutable : reflex::qt::object<immutable>
{
  [[= prop{}]] const int                 bare    = 3;
  [[= prop{.constant = true}]] const int spelled = 4;
  [[= prop{}]] const QString             name    = QStringLiteral("fixed");
  [[= prop{}]] int                       open    = 0;
};

struct[[= reflex::qt::naming::qt_style]] styled_const : reflex::qt::object<styled_const>
{
  [[= prop{}]] const int p1 = 3;

  int getP1() const
  {
    return p1 * 2;
  }

  void setP1(int)
  {}
};

struct owning : reflex::qt::object<owning>
{
  [[= prop{}]] std::unique_ptr<int>               both;
  [[= prop{.write = false}]] std::unique_ptr<int> read_only = std::make_unique<int>(5);
  [[= prop{.read = false}]] std::unique_ptr<int>  write_only;
  [[= prop{}]] std::shared_ptr<int>               shared;

  static std::unique_ptr<int> clone(std::unique_ptr<int> const& from)
  {
    return from ? std::make_unique<int>(*from) : nullptr;
  }

  [[= getter<^^both>]] std::unique_ptr<int> getBoth() const
  {
    return clone(both);
  }

  [[= setter<^^both>]] void setBoth(std::unique_ptr<int> const& value)
  {
    both = clone(value);
  }

  [[= getter<^^read_only>]] std::unique_ptr<int> getReadOnly() const
  {
    return clone(read_only);
  }

  [[= setter<^^write_only>]] void setWriteOnly(std::unique_ptr<int> const& value)
  {
    write_only = clone(value);
  }
};

struct mixed : reflex::qt::object<mixed>
{
  signal<int> sig{this};

  [[= prop{}]] int                before = 0;
  [[= prop{.notify = false}]] int quiet  = 0;
  [[= prop{}]] int                after  = 0;

  [[= slot]] void tick()
  {
    ++ticks;
  }

  int ticks = 0;
};

namespace bad
{
struct unknown_property : reflex::qt::object<unknown_property>
{
  [[= prop{}]] int p1            = 0;
  int              not_annotated = 0;

  [[= getter<^^not_annotated>]] int getP1() const
  {
    return p1;
  }
};

struct foreign_property : reflex::qt::object<foreign_property>
{
  [[= prop{}]] int p1 = 0;

  [[= getter<^^unknown_property::p1>]] int getP1() const
  {
    return p1;
  }
};

struct duplicate_getter : reflex::qt::object<duplicate_getter>
{
  [[= prop{}]] int p1 = 0;

  [[= getter<^^p1>]] int getP1() const
  {
    return p1;
  }

  [[= getter<^^p1>]] int readP1() const
  {
    return p1;
  }
};

struct mismatched_setter : reflex::qt::object<mismatched_setter>
{
  [[= prop{}]] int p1 = 0;

  [[= setter<^^p1>]] void setP1(QString const&)
  {}
};

struct mismatched_getter : reflex::qt::object<mismatched_getter>
{
  [[= prop{}]] int p1 = 0;

  [[= getter<^^p1>]] QString getP1() const
  {
    return {};
  }
};

struct listening_to_nothing : reflex::qt::object<listening_to_nothing>
{
  [[= prop{.notify = false}]] int p1 = 0;

  [[= listener<^^p1>]] void onP1Changed()
  {}
};

struct neither_readable_nor_writable : reflex::qt::object<neither_readable_nor_writable>
{
  [[= prop{.read = false, .write = false}]] int p1 = 0;
};

struct setter_on_const : reflex::qt::object<setter_on_const>
{
  [[= prop{}]] const int p1 = 0;

  [[= setter<^^p1>]] void setP1(int)
  {}
};

struct listener_on_const : reflex::qt::object<listener_on_const>
{
  [[= prop{}]] const int p1 = 0;

  [[= listener<^^p1>]] void onP1Changed()
  {}
};

struct unreadable_const : reflex::qt::object<unreadable_const>
{
  [[= prop{.read = false}]] const int p1 = 0;
};

struct move_only : reflex::qt::object<move_only>
{
  [[= prop{}]] std::unique_ptr<int> p1;
};

struct const_move_only : reflex::qt::object<const_move_only>
{
  [[= prop{}]] const std::unique_ptr<int> p1;
};

struct move_only_without_setter : reflex::qt::object<move_only_without_setter>
{
  [[= prop{}]] std::unique_ptr<int> p1;

  [[= getter<^^p1>]] std::unique_ptr<int> getP1() const
  {
    return nullptr;
  }
};

struct move_only_write_only : reflex::qt::object<move_only_write_only>
{
  [[= prop{.read = false}]] std::unique_ptr<int> p1;
};
} // namespace bad

namespace qtd = reflex::qt::detail;

TEST_CASE("a property or accessor that cannot be honoured is rejected at compile time")
{
  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^accessed));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^conventional));

    REFLEX_CONSTEVAL_THROWS_WITH("the getter getP1 names bad::unknown_property::not_annotated, "
                                 "which is not a data member of unknown_property annotated with "
                                 "prop{}",
                                 qtd::validate_properties(^^bad::unknown_property));
    REFLEX_CONSTEVAL_THROWS_WITH("the getter getP1 names bad::unknown_property::p1, which is not "
                                 "a data member of foreign_property annotated with prop{}",
                                 qtd::validate_properties(^^bad::foreign_property));
    REFLEX_CONSTEVAL_THROWS_WITH("the property p1 already has a getter; keep one",
                                 qtd::validate_properties(^^bad::duplicate_getter));
    REFLEX_CONSTEVAL_THROWS_WITH("the setter setP1 must take int, the type of p1",
                                 qtd::validate_properties(^^bad::mismatched_setter));
    REFLEX_CONSTEVAL_THROWS_WITH("the getter getP1 must return int, the type of p1",
                                 qtd::validate_properties(^^bad::mismatched_getter));
    REFLEX_CONSTEVAL_THROWS_WITH("the listener onP1Changed needs p1 to notify; drop its "
                                 ".notify = false",
                                 qtd::validate_properties(^^bad::listening_to_nothing));
    REFLEX_CONSTEVAL_THROWS_WITH("the property p1 is neither readable nor writable; set .read or "
                                 ".write",
                                 qtd::validate_properties(^^bad::neither_readable_nor_writable));
    REFLEX_CONSTEVAL_THROWS_WITH("the setter setP1 names p1, which is a const member and never "
                                 "changes; drop the setter or the const",
                                 qtd::validate_properties(^^bad::setter_on_const));
    REFLEX_CONSTEVAL_THROWS_WITH("the listener onP1Changed names p1, which is a const member and "
                                 "never changes; drop the listener or the const",
                                 qtd::validate_properties(^^bad::listener_on_const));
    REFLEX_CONSTEVAL_THROWS_WITH("the property p1 is a const member declared .read = false, so it "
                                 "is neither readable nor writable; drop one of the two",
                                 qtd::validate_properties(^^bad::unreadable_const));

    REFLEX_CONSTEVAL_THROWS_WITH(
        "the property p1 already has a getter, getP1; keep one",
        qtd::accessor_for<^^getter_t>(
            ^^bad::duplicate_getter, qtd::property_named(^^bad::duplicate_getter, "p1")));
  }
}

TEST_CASE("a move-only property without the accessor it needs is rejected by name")
{
  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^owning));

    REFLEX_CONSTEVAL_THROWS_WITH(
        "cannot be copied out of the member p1 of bad::move_only; give it a getter, or hold a "
        "std::shared_ptr",
        qtd::validate_properties(^^bad::move_only));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "cannot be copied out of the member p1 of bad::const_move_only; give it a getter",
        qtd::validate_properties(^^bad::const_move_only));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "cannot be copied into the member p1 of bad::move_only_without_setter; give it a setter, "
        "declare it .write = false, or hold a std::shared_ptr",
        qtd::validate_properties(^^bad::move_only_without_setter));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "cannot be copied into the member p1 of bad::move_only_write_only; give it a setter",
        qtd::validate_properties(^^bad::move_only_write_only));
  }
}

TEST_CASE("a property query the class cannot answer is rejected at compile time")
{
  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(qtd::check_readable(^^accessed, ^^accessed::p1));
    REFLEX_CONSTEVAL_NOTHROW(qtd::check_writable(^^accessed, ^^accessed::p1));
    REFLEX_CONSTEVAL_NOTHROW(qtd::check_notifying(^^accessed::p1));
    REFLEX_CONSTEVAL_NOTHROW(qtd::required_property_named(^^accessed, "p1"));
    REFLEX_CONSTEVAL_NOTHROW(qtd::required_member_named(^^accessed, "p1"));

    REFLEX_CONSTEVAL_THROWS_WITH("accessed::listener_calls is not a property of accessed; "
                                 "annotate it with prop{}",
                                 qtd::check_readable(^^accessed, ^^accessed::listener_calls));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the property p1 is declared .read = false and cannot be read",
        qtd::check_readable(^^bad::neither_readable_nor_writable,
                            ^^bad::neither_readable_nor_writable::p1));
    REFLEX_CONSTEVAL_THROWS_WITH("the property frozen is declared .write = false or "
                                 ".constant = true and cannot be written",
                                 qtd::check_writable(^^locked, ^^locked::frozen));
    REFLEX_CONSTEVAL_THROWS_WITH("the property fixed is declared .write = false or "
                                 ".constant = true and cannot be written",
                                 qtd::check_writable(^^constant_alone, ^^constant_alone::fixed));
    REFLEX_CONSTEVAL_THROWS_WITH("the property quiet publishes no notify signal; drop its "
                                 ".notify = false or .constant = true",
                                 qtd::check_notifying(^^mixed::quiet));
    REFLEX_CONSTEVAL_THROWS_WITH("the property bare is a const member and cannot be written",
                                 qtd::check_writable(^^immutable, ^^immutable::bare));
    REFLEX_CONSTEVAL_THROWS_WITH("the property bare is a const member and publishes no notify "
                                 "signal",
                                 qtd::check_notifying(^^immutable::bare));
    REFLEX_CONSTEVAL_THROWS_WITH("accessed declares no property named nope",
                                 qtd::required_property_named(^^accessed, "nope"));
    REFLEX_CONSTEVAL_THROWS_WITH("accessed and its bases declare no member named nope",
                                 qtd::required_member_named(^^accessed, "nope"));
  }
}

TEST_CASE("accessor resolution picks the annotation, then the convention, then nothing")
{
  static_assert(
      qtd::accessor_for<^^getter_t>(^^conventional, qtd::property_named(^^conventional, "p1"))
      != reflex::meta::null);
  static_assert(
      qtd::accessor_for<^^getter_t>(^^accessed, qtd::property_named(^^accessed, "plain"))
      == reflex::meta::null);
  static_assert(
      identifier_of(
          qtd::accessor_for<^^getter_t>(
              ^^annotation_wins, qtd::property_named(^^annotation_wins, "p1")))
      == "readP1");
}

TEST_CASE("a custom getter answers every read path")
{
  accessed a;
  a.p1 = 5;

  CHECK(a.property<"p1">() == 10);
  CHECK(a.property<^^accessed::p1>() == 10);
  CHECK(a.property("p1").toInt() == 10);
}

TEST_CASE("a property without a getter reads its member")
{
  accessed a;
  a.plain = 4;

  CHECK(a.property<"plain">() == 4);
  CHECK(a.property<^^accessed::plain>() == 4);
  CHECK(a.property("plain").toInt() == 4);
}

TEST_CASE("a custom setter answers every write path")
{
  accessed a;

  a.setProperty<"p1">(10);
  CHECK(a.p1 == 5);

  a.setProperty<^^accessed::p1>(20);
  CHECK(a.p1 == 10);

  REQUIRE(a.setProperty("p1", 30));
  CHECK(a.p1 == 15);
}

TEST_CASE("a write that changes nothing notifies nothing")
{
  accessed a;
  int      notified = 0;

  QObject::connect(&a, &accessed::propertyChanged<"plain">, [&notified] { ++notified; });

  a.setProperty<"plain">(3);
  CHECK(notified == 1);

  a.setProperty<"plain">(3);
  CHECK(notified == 1);

  a.setProperty<"plain">(4);
  CHECK(notified == 2);
}

TEST_CASE("the listener runs after the write and before the notify signal")
{
  accessed a;

  QObject::connect(&a, &accessed::propertyChanged<"p1">, [&a] { ++a.notifications; });

  a.setProperty<"p1">(10);

  CHECK(a.p1 == 5);
  CHECK(a.listener_calls == 1);
  CHECK(a.listener_saw_notification == 0);
  CHECK(a.notifications == 1);
}

TEST_CASE("a read-only property is described and enforced as read-only")
{
  const QMetaObject& mo     = locked::staticMetaObject;
  const int          offset = mo.propertyOffset();

  const auto frozen = mo.property(offset + 0);
  CHECK(std::string_view{frozen.name()} == "frozen");
  CHECK(frozen.isReadable());
  CHECK(not frozen.isWritable());

  CHECK(mo.property(offset + 1).isWritable());

  locked l;
  CHECK(not l.setProperty("frozen", 9));
  CHECK(l.frozen == 7);
  CHECK(l.property("frozen").toInt() == 7);
  CHECK(l.property<"frozen">() == 7);
}

TEST_CASE("a const member is a constant property, spelled so or not")
{
  const QMetaObject& mo     = immutable::staticMetaObject;
  const int          offset = mo.propertyOffset();

  for(int i = 0; i < 3; ++i)
  {
    const auto p = mo.property(offset + i);
    CAPTURE(p.name());
    CHECK(p.isReadable());
    CHECK(p.isConstant());
    CHECK(not p.isWritable());
    CHECK(not p.hasNotifySignal());
  }
  CHECK(mo.property(offset + 0).metaType() == QMetaType::fromType<int>());
  CHECK(mo.property(offset + 2).metaType() == QMetaType::fromType<QString>());
  CHECK(mo.property(offset + 3).isWritable());
  CHECK(mo.methodCount() == mo.methodOffset() + 1);

  immutable c;
  CHECK(c.property("bare").toInt() == 3);
  CHECK(c.property("spelled").toInt() == 4);
  CHECK(c.property("name").toString() == "fixed");
  CHECK(c.property<"bare">() == 3);
  CHECK(not c.setProperty("bare", 9));
  CHECK(c.bare == 3);
}

TEST_CASE("a conventional setter on a const member is not published")
{
  const QMetaObject& mo = styled_const::staticMetaObject;
  const auto         p1 = mo.property(mo.propertyOffset());

  CHECK(p1.isConstant());
  CHECK(not p1.isWritable());
  CHECK(not p1.hasStdCppSet());

  styled_const c;
  CHECK(c.property("p1").toInt() == 6);
}

TEST_CASE("a move-only property reads and writes through its accessors")
{
  owning o;

  o.setProperty<"both">(std::make_unique<int>(7));
  REQUIRE(o.both);
  CHECK(*o.both == 7);
  CHECK(*o.property<"both">() == 7);
  CHECK(*o.property<"read_only">() == 5);
  CHECK(not o.property("read_only").isValid());

  std::unique_ptr<int> value = std::make_unique<int>(9);
  void*                args[]{&value};
  const int            offset = owning::staticMetaObject.propertyOffset();

  o.qt_metacall(QMetaObject::WriteProperty, offset + 0, args);
  CHECK(*o.both == 9);
  o.qt_metacall(QMetaObject::WriteProperty, offset + 2, args);
  REQUIRE(o.write_only);
  CHECK(*o.write_only == 9);

  value.reset();
  o.qt_metacall(QMetaObject::ReadProperty, offset + 1, args);
  REQUIRE(value);
  CHECK(*value == 5);

  const auto shared = std::make_shared<int>(3);
  REQUIRE(o.setProperty("shared", QVariant::fromValue(shared)));
  CHECK(o.property("shared").value<std::shared_ptr<int>>() == shared);
}

TEST_CASE("a setter named the way moc names one is marked as such in the blob")
{
  const QMetaObject& mo = accessed::staticMetaObject;
  CHECK(mo.property(mo.propertyOffset() + 0).hasStdCppSet());
  CHECK(not mo.property(mo.propertyOffset() + 1).hasStdCppSet());

  const QMetaObject& conv = conventional::staticMetaObject;
  CHECK(conv.property(conv.propertyOffset()).hasStdCppSet());

  const QMetaObject& renamed = renamed_setter::staticMetaObject;
  CHECK(not renamed.property(renamed.propertyOffset()).hasStdCppSet());
}

TEST_CASE("the Qt property flags follow the annotation")
{
  const QMetaObject& mo = flagged::staticMetaObject;

  const auto fixed = mo.property(0);
  CHECK(fixed.isConstant());
  CHECK(not fixed.isWritable());
  CHECK(not fixed.isFinal());

  const auto both = mo.property(1);
  CHECK(both.isFinal());
  CHECK(both.isRequired());
  CHECK(not both.isConstant());
}

TEST_CASE("convention mode finds the accessors with no annotation at all")
{
  conventional c;

  c.setProperty<"p1">(9);
  CHECK(c.p1 == 3);
  CHECK(c.property<"p1">() == 9);
  CHECK(c.property("p1").toInt() == 9);
  CHECK(c.listener_calls == 1);
}

TEST_CASE("an annotated accessor wins over a conventionally named one")
{
  annotation_wins a;
  a.p1 = 2;

  CHECK(a.property<"p1">() == 20);
  CHECK(a.property("p1").toInt() == 20);
}

TEST_CASE("a property that declines to notify perforates nothing")
{
  const QMetaObject& mo     = mixed::staticMetaObject;
  const int          offset = mo.methodOffset();

  QList<QByteArray> signatures;
  for(int i = offset; i < mo.methodCount(); ++i)
  {
    signatures.push_back(mo.method(i).methodSignature());
  }

  const QList<QByteArray> expected{"sig(int)", "beforeChanged()", "afterChanged()", "tick()"};
  CHECK(signatures == expected);
  CHECK(mo.methodCount() == offset + 4);

  CHECK(mo.method(offset + 0).methodType() == QMetaMethod::Signal);
  CHECK(mo.method(offset + 1).methodType() == QMetaMethod::Signal);
  CHECK(mo.method(offset + 2).methodType() == QMetaMethod::Signal);
  CHECK(mo.method(offset + 3).methodType() == QMetaMethod::Slot);

  const int poffset = mo.propertyOffset();
  REQUIRE(mo.propertyCount() == poffset + 3);

  const auto before = mo.property(poffset + 0);
  CHECK(std::string_view{before.name()} == "before");
  CHECK(before.hasNotifySignal());
  CHECK(before.notifySignalIndex() == offset + 1);

  const auto quiet = mo.property(poffset + 1);
  CHECK(std::string_view{quiet.name()} == "quiet");
  CHECK(not quiet.hasNotifySignal());
  CHECK(quiet.notifySignalIndex() == -1);

  const auto after = mo.property(poffset + 2);
  CHECK(std::string_view{after.name()} == "after");
  CHECK(after.hasNotifySignal());
  CHECK(after.notifySignalIndex() == offset + 2);
}

TEST_CASE("a property that declines to notify still reads, writes and dispatches")
{
  mixed m;
  int   before_notified = 0;
  int   after_notified  = 0;

  QObject::connect(
      &m, &mixed::propertyChanged<"before">, [&before_notified] { ++before_notified; });
  QObject::connect(&m, &mixed::propertyChanged<"after">, [&after_notified] { ++after_notified; });

  REQUIRE(m.setProperty("quiet", 5));
  CHECK(m.quiet == 5);
  CHECK(m.property("quiet").toInt() == 5);
  CHECK(before_notified == 0);
  CHECK(after_notified == 0);

  m.setProperty<"quiet">(6);
  CHECK(m.property<"quiet">() == 6);
  CHECK(before_notified == 0);
  CHECK(after_notified == 0);

  m.setProperty<"before">(1);
  m.setProperty<"after">(2);
  CHECK(before_notified == 1);
  CHECK(after_notified == 1);

  REQUIRE(QMetaObject::invokeMethod(&m, "tick"));
  CHECK(m.ticks == 1);

  int seen = 0;
  QObject::connect(&m, &mixed::sig, [&seen](int) { ++seen; });
  m.sig(3);
  CHECK(seen == 1);
}

TEST_CASE("constant implies neither writable nor notifying")
{
  static_assert(not reflex::qt::prop{.constant = true}.writable());
  static_assert(not reflex::qt::prop{.constant = true}.notifying());

  const QMetaObject& mo = constant_alone::staticMetaObject;

  const auto fixed = mo.property(mo.indexOfProperty("fixed"));
  CHECK(fixed.isReadable());
  CHECK(fixed.isConstant());
  CHECK(not fixed.isWritable());
  CHECK(not fixed.hasNotifySignal());

  const auto open = mo.property(mo.indexOfProperty("open"));
  CHECK(open.isWritable());
  CHECK(open.hasNotifySignal());

  REQUIRE(mo.methodCount() == mo.methodOffset() + 1);
  CHECK(mo.method(mo.methodOffset()).methodSignature() == QByteArrayLiteral("openChanged()"));

  constant_alone o;
  CHECK(not o.setProperty("fixed", 9));
  CHECK(o.fixed == 3);
}
