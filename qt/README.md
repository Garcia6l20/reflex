# reflex.qt

> **Qt metaobjects from C++26 reflection.** No `Q_OBJECT`, no `Q_GADGET`, no moc.

`reflex.qt` builds a class's `QMetaObject` at compile time from its members. Derive from
`reflex::qt::object<T>`, annotate what Qt should see, and stock Qt treats the class as if
moc had processed it: `connect`, `qobject_cast`, `QMetaObject::invokeMethod`, `QVariant`,
`QMetaProperty`, queued connections and QML all work.

Header-only. `#include <reflex/qt.hpp>` and link `Qt6Core`.

- [Quick start](#quick-start)
- [Coming from moc](#coming-from-moc), macro by macro
- [Objects](#objects): signals, slots, [properties](#properties), [accessors](#accessors),
  [computed properties](#computed-properties), [timers](#timers)
- [Gadgets](#gadgets), [enums and flags](#enums-and-flags), [class
  templates](#class-templates), [private members](#private-members)
- [QML](#qml)
- [Utilities](#utilities), [Qt types in `reflex.serde`](#qt-types-in-reflexserde),
  [building](#building), [shared libraries](#shared-libraries)
- [Differences from moc](#differences-from-moc), [not supported](#not-supported),
  [versions](#versions)

---

## Quick start

```cpp
#include <reflex/qt.hpp>

#include <QtCore/QMetaObject>
#include <QtCore/QObject>

namespace qt = reflex::qt;

struct counter : qt::object<counter>
{
  [[= qt::prop{}]] int value = 0;

  [[= qt::slot]] void bump()
  {
    set(value, value + 1);
  }
};
```

```cpp
counter c;
int     seen = 0;

QObject::connect(&c, &counter::value, [&seen](int value) { seen = value; });
QMetaObject::invokeMethod(&c, "bump");
// c.value == 1, seen == 1
```

`value` is a plain `int` and a Qt property. `set` writes it and notifies, `connect` on the
member observes it, and Qt and QML see `value` with its signal `valueChanged(int)`. A plain
`value = 3` compiles too and **notifies nobody**.

Every annotation lives in namespace `reflex::qt`, and the snippets here assume
`namespace qt = reflex::qt;`. `signal` alone comes from the base class, because a signal has
to know the class that emits it.

---

## Coming from moc

| moc | reflex.qt |
|---|---|
| `class C : public QObject { Q_OBJECT` | `struct C : qt::object<C>` |
| `class C : public QWidget { Q_OBJECT` | `struct C : qt::object<C, QWidget>` |
| `class D : public C { Q_OBJECT` | `struct D : qt::object<D, C>` |
| `Q_GADGET` | `struct G : qt::gadget<G>`, or [`[[= qt::publish]]`](#without-a-base) on a plain struct |
| `class D : public G { Q_GADGET` | [`struct D : qt::gadget<D, G>`](#extending-a-gadget) |
| `Q_PROPERTY(int x MEMBER x NOTIFY xChanged)` and the signal | `[[= qt::prop{}]] int x = 0;` |
| `Q_PROPERTY(int x MEMBER x)` | `[[= qt::prop{.notify = false}]] int x = 0;` |
| `Q_PROPERTY(int x MEMBER m_x NOTIFY xChanged)` | [`[[= qt::prop{.name = "x"}]] int m_x = 0;`](#a-name-of-its-own) |
| `Q_PROPERTY(int area READ area NOTIFY areaChanged)` and no member | `[[= qt::prop{}, = qt::depends<^^width>]] int area() const`, see [computed properties](#computed-properties) |
| `Q_PROPERTY(int x READ x WRITE setX NOTIFY xChanged)` over a private `m_x` | `[[= qt::prop{}]]` on `x()`, `[[= qt::setter<^^x>]]` on `setX`, and no signal. `connect(&c, &C::x, ...)` then passes no value, `&C::propertyChanged<"x">` does |
| `READ getX` | `[[= qt::getter<^^x>]]` on `getX` |
| `WRITE setX` | `[[= qt::setter<^^x>]]` on `setX` |
| `RESET resetX` | `[[= qt::resetter<^^x>]]` on `resetX` |
| `NOTIFY changed` | nothing, or `[[= qt::notifier<^^x>]]` on [a signal of your own](#a-signal-of-your-own) |
| `CONSTANT`, `FINAL`, `REQUIRED` | `prop{.constant = true}`, `.final`, `.required` |
| `Q_SIGNALS: void moved(int);` | `signal<int> moved{this};` |
| `emit moved(3);` | `moved(3);` |
| `emit xChanged(x);` | nothing after `set` or [`change`](#changing-a-read-only-property), [`announce(x)`](#announcing-a-change) after a plain assignment |
| `public Q_SLOTS: void go();` | `[[= qt::slot]] void go();` |
| `Q_INVOKABLE int f() const;` | `[[= qt::invocable]] int f() const;` |
| `Q_ENUM(E)`, `Q_FLAG(F)` | nothing for a public one, `[[= qt::publish]]` for a private one |
| `Q_NAMESPACE`, `Q_ENUM_NS(E)`, `Q_FLAG_NS(F)` | `namespace [[= qt::publish]] app {`, see [enumerations of a namespace](#enumerations-of-a-namespace) |
| `Q_CLASSINFO("k", "v")` | `[[= qt::classinfo{"k", "v"}]]` on the class |
| `QML_ELEMENT`, `QML_SINGLETON` and others | `[[= qt::qml{...}]]`, see [QML types](#qml-types) |
| `startTimer`, `timerEvent` and an id | [`qt::timer<^^tick> poll{this};`](#timers) |
| `Q_DECLARE_METATYPE(G)` for a gadget | nothing |
| a private slot or property | the same, plus [one `friend` line](#private-members) |
| `STORED`, `DESIGNABLE`, `SCRIPTABLE`, `USER`, `REVISION`, `BINDABLE` | [not supported](#not-supported) |
| `Q_REVISION`, `Q_INTERFACES`, `Q_PLUGIN_METADATA`, an invokable constructor | [not supported](#not-supported) |

Under `[[= qt::naming::qt_style]]` on the class, `getX`, `setX`, `resetX` and a signal
`xChanged` are found by name and need no annotation. See [Naming](#naming-conventions).

Five habits change:

- Write a property with `set(x, 3)` and not with `x = 3`.
- A property is published under the name of its member, so rename `m_value` to `value`, or keep it
  and write `prop{.name = "value"}`.
- Do not emit the notify signal in a setter or a resetter. It follows by itself, once, when
  the value changed.
- `SIGNAL(xChanged())` does not match a generated notify signal, which carries the value:
  `SIGNAL(xChanged(int))`, or connect to `&C::x`.
- Every class names itself in its base, a derived one too. `struct D : C` alone publishes nothing
  of `D`, and [the build says so](#not-supported) where it can.

---

## Objects

`qt::object<Super, ParentT = QObject>` is a CRTP base. `Super` is the class being declared
and `ParentT` its Qt base: any `QObject` class, a moc'ed one or another reflex class
included.

```cpp
struct base_widget : qt::object<base_widget>
{
  [[= qt::prop{}]] int level = 0;
};

struct derived_widget : qt::object<derived_widget, base_widget>
{
  [[= qt::prop{}]] int depth = 0;
};
```

An inherited property is written like one of the class, and
`&derived_widget::propertyChanged<"level">` names its notify signal.

An object can derive a published struct as a second base,
`struct w : qt::object<w>, vec2`. The properties of `vec2` stay in C++, and Qt does not see
them.

Constructors are not inherited, so take those of the Qt base to give an object its parent:

```cpp
struct child : qt::object<child>
{
  using object::object;

  [[= qt::prop{}]] int value = 0;
};
```

```cpp
QObject parent;
child   c{&parent};
```

A constructor of your own passes the parent on:

```cpp
explicit own_constructor(QObject* parent) : object(parent) {}
```

### Signals

A signal is a data member of type `signal<Args...>`, constructed with `this`. Calling it
emits.

```cpp
struct emitter : qt::object<emitter>
{
  signal<>                        ping{this};
  signal<int, qt::defaulted<int>> pair{this, 42};

  [[= qt::slot]] void onPair(int a, int b)
  {
    sum = a + b;
  }

  int sum = 0;
};
```

```cpp
emitter e;
QObject::connect(&e, &emitter::pair, &e, &emitter::onPair);

e.pair(1, 2);   // e.sum == 3
e.pair(1);      // e.sum == 43, the default fills the missing argument
```

`qt::defaulted<T>` marks an argument that may be omitted, and its value is given at
construction. Such arguments come last, as C++ default arguments do. Qt sees one signature
per arity, `pair(int,int)` and `pair(int)` here.

### Slots and invocables

`[[= qt::slot]]` publishes a member function as a slot, `[[= qt::invocable]]` as a
`Q_INVOKABLE` method. Both accept default arguments and keep their parameter names.

```cpp
struct service : qt::object<service>
{
  [[= qt::slot]] void reset()
  {
    calls = 0;
  }

  [[= qt::invocable]] int twice(int n) const
  {
    return 2 * n;
  }

  int calls = 0;
};
```

```cpp
service s;
int     doubled = 0;

QMetaObject::invokeMethod(&s, "twice", Q_RETURN_ARG(int, doubled), Q_ARG(int, 21));
// doubled == 42
```

### Properties

`[[= qt::prop{}]]` publishes a data member as a property: readable, writable, and notifying
through a generated `<name>Changed` signal that carries the value.

```cpp
struct settings : qt::object<settings>
{
  [[= qt::prop{}]] int                                volume = 0;
  [[= qt::prop{.write = false}]] int                  peak   = 0;
  [[= qt::prop{.notify = false}]] int                 cursor = 0;
  [[= qt::prop{.constant = true}]] int                limit  = 100;
  [[= qt::prop{.final = true, .required = true}]] int rate   = 44100;
  [[= qt::prop{}]] const int                          floor  = 1;
};
```

| Field | Default | Effect when cleared or set |
|---|---|---|
| `.read` | `true` | clearing it makes the property write-only |
| `.write` | `true` | clearing it makes the property read-only for Qt |
| `.notify` | `true` | clearing it drops the `<name>Changed` signal |
| `.constant` | `false` | setting it implies neither writable nor notifying |
| `.final` | `false` | setting it adds `FINAL` |
| `.required` | `false` | setting it adds `REQUIRED` |
| `.name` | the C++ name | the name Qt, QML and `setProperty<"x">` know the property by |
| `.compare` | `false` | setting it announces a [dependent](#telling-only-a-difference) only when its value differs |

A `const` member is always `.constant`, spelled or not.

`set` writes a property through its member, from inside the class and from outside,
inherited properties included:

```cpp
settings s;

s.set(s.volume, 7);                             // setter, listener and signal run
```

The value converts to the property's type at the call, as for any function argument. In a
class template, write `this->set(...)`.

The same by name, and `QObject`'s own `QVariant` form:

```cpp
s.setProperty<"volume">(7);
const int typed = s.property<"volume">();       // 7, an int

s.setProperty("volume", 9);                     // QObject's, through QVariant
const QVariant boxed = s.property("volume");    // QVariant(int, 9)
```

`s.property<"volume">()` runs the getter where `s.volume` reads the member.

A `.write = false` property is read-only for `set` too. The class writes it with
[`change`](#changing-a-read-only-property).

#### Changing a read-only property

`change` is the write a class does on its own state. It is protected, so nobody outside the class
can call it:

```cpp
struct cursor : qt::object<cursor>
{
  [[= qt::prop{.write = false}]] int x = 0;
  [[= qt::prop{.write = false}]] int y = 0;

  [[= qt::prop{}, = qt::depends<^^x, ^^y>]] int distance() const
  {
    return x + y;
  }

  void moveTo(int to_x, int to_y)
  {
    change(x, to_x, y, to_y);    // xChanged, yChanged, then distanceChanged once
  }

  void home()
  {
    change(x, 0);
    change<"y">(0);
  }
};
```

- It takes any property held in a data member, writable or not, and refuses a constant one.
- It assigns the member and runs no [setter](#accessors), where `set` runs it. The listener and the
  signal follow [when the value differs](#what-counts-as-a-change).
- With several members, every value is converted, then all are assigned, then those that changed are
  announced as by one [`announce`](#announcing-a-change). `change(x, y, y, x)` swaps them, and a
  member given twice takes its last value, at its last place.
- A property with no listener, no signal and nothing that depends on it is assigned, and nobody is
  told.
- In the setter or the resetter of the property it announces [at once as well](#change-in-a-setter),
  and the write that runs them does not repeat it.
- The setter and `set` have to be compiled into the same library when the build hides its symbols.
  A setter in another [shared library](#shared-libraries) announces a second time.
- In a class template, write `this->change(...)`.

#### `change` in a setter

A setter often changes more than its own property. `change` announces them in the order of its list,
whether C++ calls the setter by its name, `set` runs it or QML writes the property:

```cpp
struct board : qt::object<board>
{
  [[= qt::prop{}]] int                 map   = 1;
  [[= qt::prop{.write = false}]] int   phase = 3;
  [[= qt::prop{}, = qt::depends<^^map>]] int roads() const
  {
    return map * 100;
  }

  [[= qt::setter<^^map>]] void setMap(int to)
  {
    change(map, to, phase, 0);    // mapChanged, phaseChanged, then roadsChanged
  }
};
```

- When the setter returns, the write compares the property with the last value told, whoever told it,
  and announces it only when it differs. A plain assignment after `change` is announced there.
- A setter may assign the member, tell another property and put the member back, as one that refuses
  a port and counts the refusal. The property is not announced then. What
  [depends](#following-the-inputs) on it and was told in between is announced once more, with the
  value it ends on. The same goes for a resetter.
- That covers what `change`, `set` and `announce` told. A shared signal without an argument that is
  emitted for another property in between, or a signal emitted by hand, is not repeated. Check the
  value before the assignment there.
- The property is compared as its getter returns it. When the getter hides the difference, as one
  that rounds does, nobody is told, and a dependent that reads the member goes stale. Such a setter
  writes its last value with `change`.
- Each `change` that alters the property announces it. A setter that calls `change` twice lets a slot
  hear the value in between. Work out the last value first, then call `change` once.
- The slots run in the middle of the setter, and one of them may delete the object. A setter that
  goes on after `change` takes a `QPointer` to the object first and asks it before it touches a
  member.
- When the setter throws, what `change` did is announced already. A plain assignment before the
  exception is not announced, and nothing is announced once more. When a listener or a slot throws
  inside `change`, the rest of the list is assigned and not announced.
- Where [nothing can be compared](#what-counts-as-a-change), a plain assignment after `change`,
  `announce` or a nested `set` is not announced, and neither is what depends on the property. Write
  the last value with `change`.

#### A name of its own

`.name` serves a code base whose members carry a prefix:

```cpp
struct car : qt::object<car>
{
  [[= qt::prop{.name = "speed"}]] int m_speed = 0;
};
```

```cpp
car c;
c.set(c.m_speed, 3);         // emits speedChanged
c.setProperty<"speed">(4);
```

- The generated signal is `speedChanged`, and [`qt_style`](#naming-conventions) looks for
  `setSpeed`.
- By name only `speed` works. `setProperty<"m_speed">` is a compile error naming it.
- A signal still called `m_speedChanged` is a compile error unless it carries `qt::notifier`,
  since nothing would emit it.
- The name has to be an identifier, and two properties of one class cannot share one. A C++
  keyword such as `union` is accepted, as in moc. One that QML reserves as well, such as
  `class`, can be read and assigned in a script, and `Car { class: 5 }` is a syntax error.
- `.name` comes after the flags and before `.compare`, as in the table above:
  `prop{.write = false, .name = "speed"}`.

#### When `set` refuses

`set` finds the property by the member's type at compile time and by its address at run
time. A type no writable property has is a compile error. Next to a property of the same
type, four mistakes compile and end in a `qFatal` naming the class:

- a member that carries no `prop{}`
- a copy, `int v = s.volume; s.set(v, 7)`
- a member of another object, `s.set(other.volume, 7)`
- a property declared `.write = false`, for which the message names
  [`change`](#changing-a-read-only-property)

`setProperty<"volume">` cannot make them: a wrong name or a read-only property is a
compile error.

A class with a member function named `set`, `reset`, `announce` or `change` hides the one here. Write
`this->object::set(member, value)` there, and `resetProperty(member)` for a reset. The other way
around, `object` hides a function of these names in a base, a Qt class or a reflex one. Call it with
the class name, `this->QThing::announce()`. For a slot `change` of a base `document`, write
`d.document::change()` and `connect(&b, &button::clicked, &d, &document::change)`. `d.change()`
fails with *is protected within this context*.

#### Move-only types

A read copies the member out and a write copies the value in, so a `std::unique_ptr`
property needs a [getter](#accessors) returning it by value and a setter taking it by
`const&`. A missing one is a compile error naming the member. Read it with
`property<"x">()` and never with `QObject::property()`: Qt then writes the value into an
empty `QVariant`, which leaks it or crashes, on a moc'ed class too. A `std::shared_ptr`
needs none of this.

### Observing a property

Connect to the member, with a slot that takes the value or one that does not:

```cpp
counter c;
int     seen          = 0;
int     notifications = 0;

QObject::connect(&c, &counter::value, [&seen](int value) { seen = value; });
QObject::connect(&c, &counter::value, [&notifications] { ++notifications; });
c.set(c.value, 3);
// seen == 3, notifications == 1
```

The signal carries what a read answers after the write: the clamped value after a setter
that clamps, and the getter's result. `disconnect` and `QMetaMethod::fromSignal` take the
member too.

A private property cannot be named from outside its class, and a write-only one has no value
to send. Both are observed by name:

```cpp
QObject::connect(&c, &counter::propertyChanged<"value">, [&seen](int value) { seen = value; });
```

`connect` answers an invalid connection, and Qt warns `signal not found`, for a member
with no `prop{}`, a `.notify = false` property and a write-only one. For a type no
property of the class can send or take it is a compile error.

A slot may write the property it observes. The slots connected after it then receive the
newest value first, so a slot that can run during another write reads the member instead of
its argument.

A connection with `this` as the receiver lives until the end of `~QObject`, as with moc, and
`destroyed` is emitted before that. A slot on `destroyed` that writes the sender then runs the
lambda on an object whose class is gone. Hold the connection in a
[`qt::connection_guard`](#connection_guard), which ends with the class:

```cpp
struct watcher : qt::object<watcher>
{
  explicit watcher(counter& source)
      : news_{QObject::connect(&source, &counter::value, this, [this] { ++heard; })}
  {}

  int heard = 0;

private:
  qt::connection_guard news_;
};
```

### Binding properties

A data member that is a property is the slot too, for any signal whose first argument converts to
its type:

```cpp
QObject::connect(&a, &counter::value, &b, &counter::value);           // property to property
QObject::connect(&slider, &QSlider::valueChanged, &b, &counter::value);  // any signal
```

The delivery is a `set` on the receiver, so its setter, listener and notify signal run.
Always name the receiver: `connect(&a, &counter::value, &counter::value)` writes into the
sender.

**A [computed property](#computed-properties) given as the slot does nothing.** The connection is
valid, and each delivery calls the getter and drops the result. Write through its setter in a
lambda:

```cpp
QObject::connect(&a, &sheet::width, &b, [&b](int v) { b.setProperty<"area">(v); });
```

Two properties bound both ways settle, because a write that leaves the value unchanged
notifies nothing:

```cpp
QObject::connect(&a, &dial::angle, &b, &dial::angle);
QObject::connect(&b, &dial::angle, &a, &dial::angle);
```

**Three kinds of pair never settle and recurse until the stack is gone**: a `double`
holding NaN, which never equals itself, a type [nothing can
compare](#what-counts-as-a-change), a view with a setter included, and two setters that
never agree on a value. Bind such a pair one way, or through a lambda that decides when to
stop.

Qt does not check the class of the receiver here. A delivery to an object of another class
is dropped with a warning naming both, for a property and for a signal chained into a
`signal` member. A correct program can print it while it closes: a base class that deletes
its children in its destructor, as `QWidget` does, still delivers their signals when the
reflex class of the receiver is already gone.

### A signal of your own

`qt::notifier<^^p>` makes a declared signal the notify signal of `p`, which then generates
none. It serves one signal shared by several properties, a public signal over a private
property, and a class ported from moc:

```cpp
struct canvas : qt::object<canvas>
{
  friend qt::access<canvas>;

  [[= qt::prop{}]] int width  = 0;
  [[= qt::prop{}]] int height = 0;

  [[= qt::notifier<^^width>, = qt::notifier<^^height>]] signal<> resized{this};

private:
  [[= qt::prop{}]] int zoom = 1;

public:
  [[= qt::notifier<^^zoom>]] signal<int> zoomed{this};
};
```

- The signal goes below the properties it names, in the same class.
- It is sent the value when its first argument has the property's type, and nothing
  otherwise. Any further argument has to be `qt::defaulted<>`.
- `connect(&c, &canvas::zoom, ...)` follows it when it carries the value and serves that
  property alone. For `width`, connect to `&canvas::resized`.
- `propertyChanged<"x">` does not exist for such a property. Emit the signal, or call
  [`announce`](#announcing-a-change), which runs the listener too.

A signal, slot or invocable named `<p>Changed` next to a property that generates its own
is a compile error, since Qt would see two of one name. So is a signal named after the one
an inherited property generates, since no write would emit it.

### Accessors

Member functions can take over the read, the write and the reaction to a change:

```cpp
struct scaled : qt::object<scaled>
{
  [[= qt::prop{}]] int raw = 0;

  [[= qt::getter<^^raw>]] int getRaw() const
  {
    return raw * 2;
  }

  [[= qt::setter<^^raw>]] void setRaw(int value)
  {
    change(raw, value / 2);
  }

  [[= qt::listener<^^raw>]] void onRawChanged()
  {
    ++changes;
  }

  int changes = 0;
};
```

- A **getter** is callable with no argument and returns the property's type or one
  converting to it.
- A **setter** is callable with one lvalue of the property's type: `QString const&` and
  `QStringView` do for a `QString`, `QString&&` does not. It replaces the assignment. Write the
  member with [`change`](#changing-a-read-only-property) in it: the change is announced once,
  through `set`, through Qt and when C++ calls the setter directly. After a plain assignment a
  direct call tells nobody.
- A **listener** runs after a change, before the notify signal. It is callable with the
  value, `void onRawChanged(int value)`, or with no argument. One that could take either
  gets the value when its parameter has exactly the property's type. For a write-only
  property there is no value to take. A listener is allowed on any property that is not
  constant, since [`announce`](#announcing-a-change) runs it on a read-only one.
- A **resetter** is callable with no argument, see [below](#resetting).

A listener may delete the object, and the notify signal is not emitted then. A setter and a
resetter on a `.constant` property never run, and are a compile error.

Defaulted trailing arguments are fine, and so is a static member function. There is one
accessor of each kind per property. One listener or one resetter may name several
properties, a getter or a setter only one. A floating-point value may not pass through an
integer: a `double` getter on an `int` property is a compile error, an `int` getter on a
`double` one is not. Every mistake is reported at compile time with the names of the
function and the property.

#### Resetting

`qt::resetter<^^p>` names the member function that puts a property back:

```cpp
struct heater : qt::object<heater>
{
  [[= qt::prop{}]] int target = 20;

  [[= qt::resetter<^^target>]] void resetTarget()
  {
    change(target, 20);
  }
};
```

```cpp
heater h;
h.set(h.target, 25);
h.reset(h.target);              // h.target == 20, targetChanged(20) emitted
h.resetProperty<"target">();    // the same by name
```

`QMetaProperty::reset` and `target = undefined` in QML run it too.

`resetTarget()` called by itself, from C++ or from a button, notifies as well, since it writes with
`change`.

`reset(member)` refuses what `set` refuses, in the same way. A property declared `.write =
false` may have a resetter, for C++ and `QMetaProperty::reset`: QML refuses any assignment
to it, `undefined` included. A constant one may not.

#### What counts as a change

A write or a reset that leaves the value unchanged notifies nobody. Without a setter the
new value is compared with the member. With a setter, and on a reset, the property is read
before and after the function, through its getter if it has one, so a clamping setter at
its limit is silent. The two reads are left out for a property with no listener, no notify signal
and no dependent. After a
[`change` in the function](#change-in-a-setter), the last value told takes the place of the one read
before.

Where nothing can be compared, every write notifies:

- a type without `operator==`
- a view such as `std::string_view` or `QStringView` with a setter, which may free what it
  points at
- a property with a setter declared `.read = false`

A pointer is compared as a pointer: a setter that changes what a `std::shared_ptr` points at
notifies nobody.

NaN never equals itself, so a write that leaves a `double` at NaN through a setter always notifies,
after a `change` in that setter a second time.

A setter that calls `announce` on its own property notifies once: the write does not repeat it. One
that emits the notify signal itself is counted on top, two notifications for one change. One that
calls `set` on it recurses without end. [`change`](#changing-a-read-only-property) is the write to
use there, and in a function that applies the value later:

```cpp
void applied()
{
  change(speed, requested);
}
```

### Computed properties

`qt::prop` on a member function publishes what it returns, with no member behind it:

```cpp
struct sheet : qt::object<sheet>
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

  [[= qt::prop{.name = "ratio"}]] double getRatio() const
  {
    return double(width) / height;
  }

  [[= qt::notifier<^^getRatio>]] signal<double> ratioChanged{this};
};
```

```cpp
sheet s;
s.property<"area">();         // 6
s.setProperty<"area">(12);    // runs setArea, emits areaChanged(12)
s.ratioChanged(s.property<"ratio">());
```

- Without a setter it is read-only. A setter, a resetter, a listener and a notifier name the
  function as they name a member.
- A write through the setter notifies when the value read after it differs. Nothing follows the
  inputs: `s.set(s.width, 5)` does not announce `area`, and a QML binding on it goes stale.
  [`qt::depends`](#following-the-inputs) cures that.
- An object has to say how a change is announced, with `qt::depends`, a notifier, a setter or a
  resetter, or say that there is none, with `.notify = false` or `.constant = true`. Anything
  else is a compile error. A gadget has no signals and needs nothing.
- The function has to be callable with no argument. It returns something Qt can copy,
  by value or by reference, so no array and no `std::unique_ptr`. It cannot be `static`, nor a
  slot or an invocable as well. A virtual one answers the override.
- A virtual getter publishes its property as `VIRTUAL`, and an override with a `prop{}` of the same
  name as `OVERRIDE`, where Qt has the two, from 6.11 on. The QML engine then warns when another
  property of a derived class, in C++ or in QML, takes the name. It also warns of an override of a
  property that moc published as `VIRTUAL`, which reflection does not see: drop its `prop{}`, or
  declare it `.final = true`.
- In a gadget it has to be `const` too. An object may have one that is not, to
  [hand out a member](#handing-out-a-member).
- **By name always works.** It is no member, so `set(area, 12)` does not compile, `connect` on it
  passes no value, and as a [slot](#binding-properties) it does nothing.
  `setProperty<"area">(12)`, `propertyChanged<"area">` and `announce<"area">()` have none of these
  limits.
- `connect(&s, &sheet::area, slot)` runs a slot that takes no argument. For the value, connect to
  `&sheet::propertyChanged<"area">`. On a virtual getter it fails at run time with Qt's *signal
  not found*. Linked with `--icf=all`, which gives two equal functions one address, connect by
  name.
- `^^area` does not compile when `area` is overloaded.

#### Handing out a member

An object that owns another one publishes a pointer to it:

```cpp
struct engine : qt::object<engine>
{
  using object::object;

  [[= qt::prop{}]] int power = 90;
};

struct truck : qt::object<truck>
{
  [[= qt::prop{.constant = true}]] engine* motor()
  {
    return &motor_;
  }
  engine const* motor() const
  {
    return &motor_;
  }

private:
  engine motor_{this};
};
```

The overload without an annotation is for C++, where a `truck const` hands out an `engine const`.
Qt reads the other one, so `property<"motor">()` on a `truck const` is a compile error.

#### Following the inputs

`qt::depends` names the properties a computed one is computed from, and a change of any of them
announces it:

```cpp
struct panel : qt::object<panel>
{
  [[= qt::prop{}]] int width  = 2;
  [[= qt::prop{}]] int height = 3;

  [[= qt::prop{}, = qt::depends<^^width, ^^height>]] int area() const
  {
    return width * height;
  }

  [[= qt::prop{}, = qt::depends<^^area>]] int cost() const
  {
    return 10 * area();
  }
};
```

```cpp
panel p;
p.set(p.width, 5);    // widthChanged(5), areaChanged(15), costChanged(150)
```

- Each dependent property is announced once per change, after its inputs, listener and signal,
  through any number of steps. Its value is compared with the one before only when it
  [asks for it](#telling-only-a-difference).
- `set`, a reset, `announce` and `propertyChanged<"width">` on an input all announce what
  depends on it. Emitting a [signal of your own](#a-signal-of-your-own) by hand does not, nor
  does `QMetaObject::invokeMethod` on a signal.
- Two inputs written one after the other announce it twice. Written by hand and announced
  [in one call](#announcing-a-change), they announce it once.
- A setter or a resetter of a dependent property announces nothing by itself. What it writes
  with `set` does. One that changes something else, a plain member for instance, ends with
  `announce<"area">()`.
- A signal without an argument shared by an input and its dependent is emitted once per change,
  after the listeners of both. One that carries the value is emitted for each.
- The inputs are properties of the same class, declared above, of
  [a base](#following-an-input-of-a-base), or of
  [another object](#following-an-input-of-another-object). Write `qt::depends` on the
  declaration in the class, and not on a definition outside it, which other files do not see.
- An override of a property with `qt::depends` takes no annotation. What the base announces carries
  the value of the override. For an input of its own the override calls `announce<"range">()` after a
  change of it. `prop{}` with `qt::depends` on the override as well is a compile error: Qt shows that
  one alone, and it hears nothing of the inputs of the base. With a notifier, a setter or
  `.notify = false` instead it compiles and is a property of its own, and what the base announces
  does not reach it.
- A listener or a slot on the way may delete the object. The rest is not announced then.

#### Following an input of a base

An input may be a property of a base that is a `qt::object`, any number of classes up and a computed
one included:

```cpp
struct deep_panel : qt::object<deep_panel, panel>
{
  [[= qt::prop{}]] int depth = 4;

  [[= qt::prop{}, = qt::depends<^^depth, ^^panel::area>]] int volume() const
  {
    return depth * area();
  }

  void resize(int to_depth, int to_width)
  {
    change(depth, to_depth, width, to_width);
  }
};
```

```cpp
deep_panel d;
d.set(d.width, 5);    // widthChanged(5), areaChanged(15), costChanged(150), volumeChanged(60)
d.resize(2, 6);       // depthChanged(2), widthChanged(6), then area, cost and volumeChanged(36)
```

- What the class computes is announced after everything the base announces, once per change, wherever
  the write is made. It needs no connection and no constructor.
- An input declared `.notify = false` in the base does as well. `set`, a reset, `change` and
  [`announce`](#announcing-a-change) reach what depends on it.
- For a write in the constructor or the destructor of the base, nothing of the derived class is
  announced, since the derived object does not exist there. A data member of the derived class that
  writes to the base from its own constructor or destructor does reach the getter, which then reads
  members that do not exist.
- A property of a base that is a gadget or a plain struct is a compile error, since nothing announces
  it. Leave it out and call `announce<"volume">()` after a write.
- A property that moc published is a compile error too. Connect its notify signal to
  `announce<"volume">()`.
- For a getter that overrides the one of a property and carries no `prop{}`, name the property,
  `^^panel::area`, and not the override.
- Each write and each announcement asks the object for its derived dependents, about 25
  instructions. A `final` class is not asked. Declare a class `final` that is made in large numbers,
  or written often, and never derived.

#### Following an input of another object

`qt::through` names a property of the object that a member holds, and a `qt::follow` below that
member makes the connection:

```cpp
class market;

struct shopper : qt::object<shopper>
{
  [[= qt::prop{}]] market* at = nullptr;
  qt::follow<^^at>         at_link{this};
  [[= qt::prop{}]] int     money = 10;

  [[= qt::prop{}, = qt::depends<^^money, qt::through<^^at, "price">>]] bool canBuy() const;
};

class market : public qt::object<market>
{
public:
  [[= qt::prop{}]] int price = 12;
};

inline bool shopper::canBuy() const
{
  return at != nullptr and money >= at->price;
}
```

```cpp
market  near, far;
shopper s;
s.set(s.at, &near);           // atChanged, canBuyChanged(false)
near.set(near.price, 8);      // canBuyChanged(true)
far.set(far.price, 20);       // nobody follows it yet
s.set(s.at, &far);            // atChanged, canBuyChanged(false)
near.set(near.price, 5);      // nobody follows it any more
```

- The name is the one Qt knows, and serves for a class that is only declared so far. For a complete
  one the reflection does as well, `qt::through<^^at, ^^market::price>`. Either is checked where the
  constructor of the class is compiled, and the class of the holder has to be complete there.
- The holder is a pointer, a `QPointer` or another smart pointer, a reference, or the object itself
  as a member. It need not be a property. One `qt::follow` serves every property reached through
  it. A class that derives another needs one of its own for what it computes.
- A holder that is a property is an input too. When it changes, the class follows the new object
  first, and then announces what depends on it, once and with the values of the new object. Null is
  no object.
- A plain assignment of the holder is not seen. Write it with `set` or `change`, or call
  `announce(at)` after it, in the body of a constructor as well.
- The other object announces its own change first. When it changes several of the properties
  named, or one object is in two holders, a dependent of both is announced for each.
- A property declared `.compare = true` is announced for the news of the other object in any case,
  and for another object in the holder only when its value differs. Do not replace the holder
  while that news is under way, from a slot on any signal of that object, on `destroyed` or on what
  is announced for the news, if a compared property depends on it: the property can keep the value
  told before.
- When the object in a `QPointer` is destroyed, what depends on it is announced, and the pointer
  is null by then. The holder itself is not announced. For a plain pointer nobody can tell: set it
  to null before the object goes. When a compared property depends on it, `set(at, nullptr)` reads
  the old object first, so a slot on `destroyed` is too late.
- The connections end with the `qt::follow`, so a slot on `destroyed` may change the other object.
  A `connect` of your own [does not](#observing-a-property).
- A member declared above the `qt::follow` that writes to the object from its own constructor or
  destructor must not write what such a property depends on: the `qt::follow` does not exist there.
- The other property needs a notify signal. One of a moc class is reached by name, and a name it does
  not have is a warning at run time.
- Two objects may follow each other. They stop when the values do, for a type with `operator==`.
  Without one the announcement does not end and the program crashes.

QML cannot assign a property whose type is a `QPointer`. For an object that may die first, keep the
`QPointer` private and publish the plain pointer over it:

```cpp
class stall : public qt::object<stall>
{
  friend qt::access<stall>;

  QPointer<market>  at_;
  qt::follow<^^at_> at_link_{this};

public:
  [[= qt::prop{}]] market* at() const
  {
    return at_;
  }

  [[= qt::prop{}, = qt::depends<^^at, qt::through<^^at_, "price">>]] int price() const
  {
    return at_ ? at_->price : 0;
  }

private:
  [[= qt::setter<^^at>]] void setAt(market* next)
  {
    at_ = next;
  }
};
```

```cpp
stall s;
auto* m = new market;
s.setProperty<"at">(m);      // atChanged, priceChanged(12)
m->set(m->price, 8);         // priceChanged(8)
delete m;                    // priceChanged(0)
```

The computed property names both: `^^at` for another object, the `qt::through` for the news of the
one that is there.

#### Telling only a difference

Many inputs may change before a computed value does. `.compare = true` announces it only then:

```cpp
struct battery : qt::object<battery>
{
  [[= qt::prop{}]] int charge = 100;

  [[= qt::prop{.compare = true}, = qt::depends<^^charge>]] bool low() const
  {
    return charge < 20;
  }

  [[= qt::prop{}, = qt::depends<^^low>]] QString icon() const
  {
    return low() ? "red" : "green";
  }
};
```

```cpp
battery b;
b.set(b.charge, 60);    // chargeChanged(60)
b.set(b.charge, 10);    // chargeChanged(10), lowChanged(true), iconChanged("red")
```

- `set`, a reset and `change` read the getter before the write and once more when its turn comes. The
  listener and the signal are left out when the two are equal, and so is what depends on this
  property alone. Use it for a getter that costs less than the slots it saves.
- Without a setter the member is compared first, and nothing is read when it stays. A write that runs
  a setter reads the getter before it, whether anything changes or not.
- The getter runs before the write, so one that throws there stops the write.
- When a slot or the setter announces the property meanwhile, the last value told takes the place of
  the one read before. A slot that then puts the property back to the value before the write
  announces that value once more.
- `announce` compares nothing, on an input or on the property itself: the change was made before, and
  the old value is gone.
- A plain assignment before `change` in the same function is not seen either. The value read before is
  the one that the assignment left. Hand both to one `change`. In a setter or a resetter of an input
  it is seen, since the write that runs it read the getter first. A direct call of the setter does
  not.
- A signal without an argument that several properties share is emitted once when one of them is
  announced.
- It is a compile error on a data member, on a property without `qt::depends`, and for a type that
  [nothing can compare](#what-counts-as-a-change), a view and a pointer to characters included.

### Announcing a change

`announce` runs the listener and emits the notify signal of a property that changed without
`set` or `change`, for a class that assigns first and tells later:

```cpp
struct recorder : qt::object<recorder>
{
  [[= qt::prop{.write = false}]] int peak = 0;

  [[= qt::prop{}]] int margin() const
  {
    return 100 - peak;
  }
  [[= qt::notifier<^^margin>]] signal<int> marginChanged{this};

  void sample(int value)
  {
    if(value > peak)
    {
      peak = value;
      announce(peak);          // peakChanged(value)
      announce<"margin">();    // marginChanged(100 - value)
    }
  }
};
```

- By member it takes a data member, found as `set` finds it, with the same mistakes fatal at run
  time. By name it takes any property, a computed or an inherited one included.
- What [depends](#following-the-inputs) on the property is announced with it. With
  `qt::depends<^^peak>` on `margin`, in place of the notifier, `announce(peak)` does for both.
- It reads the value and does not compare: called twice, it announces twice. The write whose setter
  announces the property does [not repeat](#change-in-a-setter) it. A listener that announces its own
  property calls itself without end, where `set` stops at the same value.
- The property cannot be constant. In a gadget it needs a listener, and in a `final` object a
  listener, a notify signal or a property that depends on it. In any other object a property declared
  `.notify = false` does as well: a derived class [may depend on it](#following-an-input-of-a-base).

Several properties that changed together are announced in one call, by member or by name:

```cpp
struct marker : qt::object<marker>
{
  [[= qt::prop{.write = false}]] int x = 0;
  [[= qt::prop{.write = false}]] int y = 0;

  [[= qt::prop{}, = qt::depends<^^x, ^^y>]] int distance() const
  {
    return x + y;
  }

  void moveTo(int to_x, int to_y)
  {
    x = to_x;
    y = to_y;
    announce(x, y);    // xChanged(x), yChanged(y), distanceChanged(x + y)
  }
};
```

- `announce<"x", "y">()` does the same.
- The call is one change. Each property is announced in argument order, then what depends on any of
  them, once each. `announce(x); announce(y);` announces `distance` twice.
- `change` keeps the same order, so what depends on the first property is announced after the last
  one. In a slot on `phase` of the [`board`](#change-in-a-setter), `roads()` answers for the new map,
  and what is bound to `roads` still shows the old one.
- A property named twice, or named next to one it depends on, is announced once, at its first
  place in the list. `announce<"distance", "x">()` announces `distance` before `x`.
- A listener named for several of them runs once for each, as it may take the value.
- A slot may announce again. That inner change runs to its end, then the outer one goes on.
- A notify signal without an argument that several of them share is emitted once, after their
  listeners.
- The members may differ in type and may come from a base. What depends on a property of a base is
  announced before what depends on one of the class itself.

`propertyChanged<"x">(value)` emits the generated signal and announces what depends on `x`, without
the listener of `x`. A derived class may emit the signal of a property it inherits.
`announce` needs no value.

#### Next to a model

A property that goes with the rows of an item model is told at another place for one row than for
a reset:

```cpp
class roster : public qt::object<roster, QAbstractListModel>
{
public:
  using object::object;

  [[= qt::prop{.write = false}]] int count = 0;
  [[= qt::prop{.write = false}]] int round = 1;

  int rowCount(QModelIndex const& = {}) const override
  {
    return int(names_.size());
  }
  QVariant data(QModelIndex const& at, int role) const override
  {
    return role == Qt::DisplayRole ? names_.value(at.row()) : QVariant{};
  }

  void add(QString const& name)
  {
    beginInsertRows({}, rowCount(), rowCount());
    names_.push_back(name);
    count = rowCount();
    endInsertRows();
    announce(count);
  }

  void startOver()
  {
    beginResetModel();
    names_.clear();
    change(count, 0, round, 1);
    endResetModel();
  }

private:
  QStringList names_;
};
```

- **One row**: assign before `endInsertRows` and call `announce` after it. `change` fits on neither
  side. Before it, `count` is announced in the middle of the row change. After it, a slot on
  `rowsInserted` reads the old `count`.
- **A reset**: call `change` between the two ends, once the rows are gone. Before the reset, a slot
  on `round` still finds the old rows. After it, a slot on `modelReset` that starts the next round
  runs first, and nobody hears of the one that ended.
- A slot that runs inside the reset may add rows. If one does, leave out `beginInsertRows` and
  `endInsertRows` until the reset ends, and count nested resets. `begin_clear` and `end_clear` in
  [the outpost](examples/outpost/model.hpp) do both.

### Naming conventions

`[[= qt::naming::qt_style]]` on the class finds the accessors by the names Qt code usually
gives them:

```cpp
struct[[= qt::naming::qt_style]] conventional : qt::object<conventional>
{
  [[= qt::prop{}]] int p1 = 0;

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
    ++changes;
  }

  int changes = 0;
};
```

`resetP1` is the resetter and a signal `p1Changed` the notifier. For a property with a
[`.name`](#a-name-of-its-own), these follow that name. An annotation still wins over a name.

- Among overloads that can be called, one with exactly the property's type wins, then a
  `const` one. A listener taking the value wins over one that does not, so the usual Qt slot
  `onP1Changed(int)` works. A tie is a compile error asking for an annotation.
- A name whose overloads can none of them be called is a compile error listing them.
- Only what the property uses is looked for: a read-only one ignores its `setP1`, a
  write-only one its `getP1`.

### Timers

A `qt::timer<^^handler>` data member calls the member function `handler`:

```cpp
struct poller : qt::object<poller>
{
  void tick()
  {
    ++ticks;
  }

  qt::timer<^^tick> poll{this};

  int ticks = 0;
};
```

```cpp
poller p;
p.poll.start(50ms);    // true, false when Qt refused
p.poll.start(1s);      // restarts with the new interval
p.poll.isActive();     // true
p.poll.stop();         // true, false when it was not running
```

`start` takes an integral `std::chrono` duration or an `int` in milliseconds, then a
`Qt::TimerType`. Qt refuses on a thread with no event dispatcher. A handler may stop or
restart its own timer, and a derived object drives a timer its base declares.

- From another thread than the object's, `start` and `stop` change nothing, print a warning
  and answer `false`.
- An interval over a hundred years counts as a hundred years.
- `isActive()` still answers `true` after the object's thread has finished, where Qt drops
  the timer. `start` it again.
- A class that overrides `timerEvent` takes over the dispatch.
- Write `{this}`. An owner that would never fire the timer is a compile error, but another
  object of the same class is not caught.
- Name one handler once. A base with `qt::timer<^^t>` and a derived class with
  `qt::timer<^^base::t>` spell one function in two ways, and GCC 16.2.1 then emits the
  timer's functions twice: the assembler stops on `symbol ... is already defined`, with no
  line of your code.

### Translations

`tr("text")` looks the text up under the class, as in a `Q_OBJECT` class, and `lupdate`
files it there. `lupdate` also prints `Class 'x' lacks Q_OBJECT macro`, which can be
ignored. In a class template it does not see `this->tr(...)`: write
`QCoreApplication::translate("context", "text")` there.

### Class infos

`[[= qt::classinfo{key, value}]]` on the class is a `Q_CLASSINFO`, one per annotation:

```cpp
struct [[= qt::classinfo{"author", "reflex"}]] described
    : qt::object<described>
{
  [[= qt::prop{}]] int value = 0;
};
```

---

## Gadgets

`qt::gadget<Super>` publishes a value type that is no `QObject`, as `Q_GADGET` does.
Properties, accessors, slots, invocables, class infos and enums work. A signal or a timer
needs a `QObject`, and declaring one is a compile error naming it.

```cpp
struct point : qt::gadget<point>
{
  [[= qt::prop{}]] int x = 0;
  [[= qt::prop{}]] int y = 0;

  [[= qt::invocable]] int manhattan() const
  {
    return x + y;
  }
};
```

```cpp
point p;
point::staticMetaObject.property(0).writeOnGadget(&p, 3);
// p.x == 3

const QVariant boxed = QVariant::fromValue(p);
// boxed.metaType().flags() carries QMetaType::IsGadget
```

### Extending a gadget

The second argument names the class to extend:

```cpp
struct point3 : qt::gadget<point3, point>
{
  [[= qt::prop{}]] int z = 0;
};
```

```cpp
point3 p;
p.set(p.x, 3);
p.setProperty<"y">(4);
// point3::staticMetaObject.superClass() == &point::staticMetaObject
```

`point3` inherits the properties and the methods of `point`, in C++, in Qt and in QML. The
second argument is one of these:

- a `qt::gadget`
- a struct published [without a base](#without-a-base)
- a class with moc's `Q_GADGET`. Its properties cannot be reflected, so `setProperty<"x">` on one
  does not compile, and `set` on its member does not compile, or is fatal at run time when the
  derived class has a writable property of the same type. `QMetaProperty` and QML reach them.
- a plain struct over one of these, as long as it declares nothing for Qt itself. One that does
  has to be published, and the error says how.

The struct stays an aggregate, and each base adds two levels of braces: `point3{{{{}, 3, 4}}, 5}`.
Plain structs with [`[[= qt::publish]]`](#without-a-base) take one per base, `vec3{{3, 4}, 5}`.
A base without a default constructor is built through `gadget`:

```cpp
struct size : qt::gadget<size>
{
  explicit size(int v) : value(v) {}

  [[= qt::prop{}]] int value;
};

struct large : qt::gadget<large, size>
{
  large() : gadget{size(7)} {}
};
```

In a class template, name the class in front of it: `large() : large::gadget{size(7)} {}`.
When the base has a virtual function, `gadget` takes its constructors as well,
`large() : gadget{7} {}`, which also serves a base that cannot be moved.

#### Which bases are refused

The error comes when something asks for the metaobject, and gives the base to write.

- Qt hands a `point3` to the metaobject of `point` at the same address. A virtual function in the
  derived class when the base has none, a virtual base, and another base with data in front of it
  break that.
- Only one published class can be linked. A second public one is refused, and so is a published
  class beside `qt::gadget<point3>`, which belongs in the second argument.
- An unpublished public base with annotations for Qt would lose them.
- A second `qt::gadget` or `Q_GADGET`, private or not, brings a second `staticMetaObject`. Hold it
  in a member.

A private or protected struct published without a base is left out without an error. `set` on
one of its members, called inside the class, does not compile, or is fatal at run time when
the class has a writable property of the same type.

#### Names and conversions

`gadget` hides a function of the base named `set`, `reset`, `announce`, `property`,
`setProperty` or `resetProperty`. Call it through the base, `d.base::reset()`.

A `QVariant` holding a `point3` converts to `point` and slices it.

### Without a base

`[[= qt::publish]]` publishes a struct as it is:

```cpp
struct [[= qt::publish]] vec2
{
  [[= qt::prop{}]] int x = 0;
  [[= qt::prop{}]] int y = 0;

  [[= qt::invocable]] int norm2() const
  {
    return x * x + y * y;
  }
};
```

Qt cannot tell it from a `qt::gadget`: the same tables, `QVariant`, QML value types. The
struct stays an aggregate, `vec2{3, 4}`, and with no base it has no `set`, no `reset` and
no `property<"x">()`. A plain write to a member runs no setter and no listener. A write
through Qt, `writeOnGadget` or QML, does. On a class template, every instantiation is
published.

The metaobject lives outside the class:

```cpp
const QMetaObject& mo = qt::meta_object_of<vec2>();
```

`meta_object_of<T>()` works for every class here. `qt::adopted<T>` says whether `T` was
published this way. It is read from the definition: asking about a type that is only
forward-declared answers `false` for the rest of the file.

A struct deriving a published one is not published by it. With an annotation of its own it
extends that base for Qt as well. The base can also be a `qt::gadget` or a `Q_GADGET`:

```cpp
struct [[= qt::publish]] vec3 : vec2
{
  [[= qt::prop{}]] int z = 0;
};
// qt::meta_object_of<vec3>().superClass() == &qt::meta_object_of<vec2>()
```

What a base does depends on how `vec3` inherits it:

| base | result |
|---|---|
| one published class, public | `vec3` inherits its properties and methods in Qt and QML |
| two published classes, public | compile error, a metaobject has one superclass |
| public, not published, with anything annotated for Qt | compile error, publish it or drop the annotation |
| public, nothing annotated | left out, and a published class behind it still counts |
| private or protected | left out |

The base has to share its address with the struct, as for [a gadget](#which-bases-are-refused).

Over a `qt::gadget` or a `Q_GADGET` base, the struct inherits what that base declares:

- From a `qt::gadget`, `set`, `reset`, `announce`, `property<"x">()` and its other functions. They
  reach the struct's own properties as well.
- The name `staticMetaObject`, which is the one of the base. `QRangeModel` reads that name, so a
  model over the struct shows the columns of the base alone. Derive `qt::gadget<vec3, base>` to
  give the struct one of its own.
- A metaobject for `QMetaType::fromType<vec3*>()`, the one of `vec3`. Over a published struct, or
  over nothing, a pointer has none.

A class deriving `QObject` cannot carry the annotation, and the error says what to write
instead. These errors come when something asks about the class, such as `QVariant` or a
`REFLEX_QT_MODULE`.

### A type you do not own

`make_gadget` publishes a type from a header you cannot change:

```cpp
struct generated
{
  int id = 0;
};

consteval
{
  reflex::qt::make_gadget(^^generated);
}
```

- The block sits at global scope. The type can live anywhere, `make_gadget(^^app::vec2)`.
- Put it right under the type. It has to come before anything asks whether the type is published,
  and looking at a published struct that derives it asks. A later block is a compile error.

Such a type is published for its metatype, its class name and its public enumerations. A
property still needs an annotation on the member.

---

## Enums and flags

Every public nested enumeration is published, and so is every public `QFlags` alias over
one:

```cpp
struct styled : qt::object<styled>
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

  [[= qt::prop{}]] Color   color = Red;
  [[= qt::prop{}]] Mode    mode  = Mode::Fast;
  [[= qt::prop{}]] Options options;
};
```

`qt::skip` keeps a public one out, and `qt::publish` lets a private or protected one in:

```cpp
struct cache : qt::object<cache>
{
  friend qt::access<cache>;

  enum class [[= qt::skip]] tier { cold, warm };

private:
  enum class state { idle, busy };
  enum class [[= qt::publish]] mode { fast, slow };

  enum bit { none = 0, one = 1 };
  using bits [[= qt::publish]] = QFlags<bit>;

  [[= qt::prop{}]] state current = state::idle;
  [[= qt::prop{}]] mode  speed   = mode::fast;
};
```

`cache` publishes `mode` and `bits`.

- An alias answers for its own access and annotation, not for its enumeration's.
  `Q_DECLARE_FLAGS` has no place for an annotation, so write the alias with `using`.
- An unpublished enumeration still types a property or a parameter.
  `QMetaProperty::enumerator()` is then invalid, as for moc without `Q_ENUM`.
- An unnamed enumeration is never published, nor an alias over an enumeration of another
  class.
- An annotation that contradicts another or has nothing to publish is a compile error, on
  a data member and a member function too. On an alias over a template other than `QFlags`
  it does nothing.

### Enumerations of a namespace

An enumeration that several classes share sits in their namespace, and the namespace publishes it:

```cpp
namespace [[= qt::publish, = qt::qml{.name = "Shop"}]] shop
{
enum class State { open, closed };

enum Trait { Cheap = 1, Fast = 2 };
using Traits = QFlags<Trait>;

struct counter : qt::object<counter>
{
  [[= qt::prop{}]] State  now = State::open;
  [[= qt::prop{}]] Traits kind;
};
}
```

`isEnumType()` is then true for `now` and `kind`, in a class of any namespace, and text converts
to the value and back. QML writes `Shop.State.closed` for an `enum class` and `Shop.Cheap` for a
plain one, or `Shop.Trait.Cheap`. What follows `Shop.` has to start with an uppercase letter, or QML
finds nothing.

- **Each file annotates its own block.** The annotation covers the enumerations and the `QFlags`
  aliases that the same file declares directly in the namespace. One in a file without the
  annotation stays unpublished, so a class means the same whatever else a program includes.
- A `QFlags` alias stands in the file of its enumeration, or it does not count.
- `enum class [[= qt::publish]] State` publishes that one alone, whatever its namespace says. Every
  declaration of it carries the annotation, one without the enumerators too. Where the first one
  lacks it, `isEnumType()` is false, without a message.
- When the namespace has no `qt::qml`, `isEnumType()` is true and QML can pass the value on, but has
  no name for it.
- [The exporter](#building-the-module) names on stderr each enumeration that this leaves out, and
  each one that starts with no uppercase letter in a namespace QML names. The build goes on. Of such
  a one QML finds the values that do start with one, `Shop.Cheap`.
- `qt::qml` is for QML only and one block is enough. Blocks that repeat it have to agree. The
  name starts with an uppercase letter.
- A class with a property over the enumeration includes its definition. After a mere
  `enum class State : int;` in another file, Qt may not find the enumeration.
- `qt::skip` keeps an enumeration out. A nested namespace takes an annotation of its own.

### Enumerations of another class

A property over an enumeration that another class publishes is one for Qt too, whether reflex.qt or
moc published the class. A `QVariant` with an enumeration of a class turns into its name and back:

```cpp
struct lamp : qt::object<lamp>
{
  enum class State { off, on };
  [[= qt::prop{}]] State state = State::on;
};

struct room : qt::object<room>
{
  [[= qt::prop{}]] lamp::State light = lamp::State::on;
};

room r;
r.property("light").toString();                          // "on"
r.setProperty("light", "off");
QVariant(QStringLiteral("on")).value<lamp::State>();     // lamp::State::on
```

- A class published by `make_gadget` is left out: the property is no enumeration for Qt, and a
  `QVariant` has the number.
- The class that declares the enumeration has to be complete. `QMetaType::fromType<State>()` in an
  initializer in the body of `lamp` itself leaves a `QVariant` with the number, everywhere.
- `enumerator().enclosingMetaObject()` has the name of that class and only the enumerations in use,
  unless it is a base. Do not compare it with `&lamp::staticMetaObject`.

---

## Class templates

A class template carries its own signals, slots and properties, which moc cannot do:

```cpp
template <typename T> struct stack : qt::object<stack<T>>
{
  using base = qt::object<stack<T>>;
  template <typename... Args> using signal = typename base::template signal<Args...>;

  signal<T> pushed{this};

  [[= qt::slot]] void push(T v)
  {
    items.push_back(v);
    this->set(depth, int(items.size()));
    pushed(v);
  }

  [[= qt::prop{}]] int depth = 0;

  std::vector<T> items;
};
```

```cpp
stack<int> s;
QObject::connect(&s, &stack<int>::pushed, [](int v) { /* ... */ });
QObject::connect(&s, &stack<int>::depth, [](int depth) { /* ... */ });

QMetaObject::invokeMethod(&s, "push", Q_ARG(int, 7));
s.metaObject()->className();  // "stack<int>"
```

The base is dependent, so `signal` needs the `using` line, `set` and `announce` need `this->`, and
the forms taking a name need `this->template`, `this->template announce<"depth">()`.

A data member named in `qt::getter`, `qt::setter`, `qt::resetter`, `qt::listener`, `qt::notifier`,
`qt::depends` or `qt::through` needs a type that depends on a template parameter. GCC 16 takes any
other one for a member of the template, not of the instantiation, and the class does not compile.
`std::conditional_t<true, int, T>` is an `int` that depends on `T`, and in a `template <int N>`
`std::conditional_t<N == 0, int, int>` is one that depends on `N`:

```cpp
template <typename T> struct tank : qt::object<tank<T>>
{
  using number = std::conditional_t<true, int, T>;

  [[= qt::prop{}]] number level = 0;

  [[= qt::setter<^^level>]] void setLevel(int to) { level = std::min(to, 10); }

  [[= qt::prop{}, = qt::depends<^^level>]] int percent() const { return 10 * level; }

  std::vector<T> drops;
};
```

Each instantiation is a class of its own to Qt, named as `QMetaType` names it:
`fixed<double, 4>` answers `fixed<double,4>`. QML needs a name it can spell, so `qt::qml`
goes on a plain class deriving one:

```cpp
class [[= qt::qml{.name = "IntStack"}]] int_stack : public qt::object<int_stack, stack<int>>
{
public:
  using qt::object<int_stack, stack<int>>::object;
};
```

---

## Private members

As with moc, private members can be published. One line gives reflex.qt access to all of
them:

```cpp
struct controller : qt::object<controller>
{
  friend qt::access<controller>;

  int seen = 0;

private:
  [[= qt::slot]] void onThing(int n)
  {
    seen += n;
  }

  [[= qt::prop{}]] int count = 0;
};
```

It covers slots, invocables, properties, accessors, signals, timer handlers and
`qt::publish` enums. A class whose published members are all public needs nothing. A base
with private members writes its own line. Without it the build stops and says what to add:

```
error: ... 'what()': 'reflex.qt cannot reach controller::onThing:
                      add 'friend reflex::qt::access<controller>;' to controller'
```

A signal is published public wherever it is declared, as moc does. The QML engine refuses to
bind a handler to anything else.

---

## QML

Three things make a QML module: annotated classes, a module body naming them, and two
calls in the build script.

### QML types

```cpp
struct [[= qt::qml{}]] controller : qt::object<controller>
{
  [[= qt::prop{}]] int count = 0;
};

struct [[= qt::qml{.singleton = true}]] settings : qt::object<settings> { };

struct [[= qt::qml{.name = "Gauge", .uncreatable = "ask Factory"}]] meter
    : qt::object<meter> { };

struct [[= qt::qml{.name = "span"}]] span : qt::gadget<span> { };
```

| field | moc macro | class info |
|---|---|---|
| none | `QML_ELEMENT` | `QML.Element` = `auto` |
| `.name = "Gauge"` | `QML_NAMED_ELEMENT(Gauge)` | `QML.Element` = `Gauge` |
| `.name = "span"` on a gadget | `QML_VALUE_TYPE(span)` | `QML.Element` = `span` |
| `.singleton = true` | `QML_SINGLETON` | `QML.Singleton` = `true` |
| `.uncreatable = "why"` | `QML_UNCREATABLE("why")` | `QML.Creatable` = `false` and `QML.UncreatableReason` = `why` |
| none on a gadget with a default constructor | `QML_STRUCTURED_VALUE` | `QML.Creatable` = `true` and `QML.CreationMethod` = `structured` |
| `.structured = false` | none | leaves out the two above |
| `.added_in = {2, 3}` | `QML_ADDED_IN_VERSION(2, 3)` | `QML.AddedInVersion` = `515` |
| `.removed_in = {3, 0}` | `QML_REMOVED_IN_VERSION(3, 0)` | `QML.RemovedInVersion` = `768` |

QML writes a member of a value type, `probe.offset.dx = 5`, and the whole value,
`probe.offset = { dx: 5, dy: 6 }`. An invocable takes `{ dx: 5, dy: 6 }` as well:

```cpp
struct [[= qt::qml{.name = "offset"}]] offset : qt::gadget<offset>
{
  [[= qt::prop{}]] int dx = 0;
  [[= qt::prop{}]] int dy = 0;
};
```

The members left out keep the value of the default constructor. The engine ignores a key that the
gadget does not have or cannot write, without a message: `{ dx: 5, dyy: 6 }` leaves `dy` at `0`.
`probe.offset = null` gives the value of the default constructor, without a message too.
With `.structured = false` both are an error again, as is every write of the whole value from an
object.

A gadget without a default constructor, with `.uncreatable` or with `.structured = false` is written
member by member only. So is a struct with `qt::publish` and no `qt::qml`, since QML does not know
the type, and the two class infos by hand do not change that. The engine then answers
`Cannot assign QJSValue to ...` when the line runs, and `qmllint` says nothing. A `qt::classinfo`
with the key `QML.Creatable` or `QML.CreationMethod` takes the place of the one written here.

A version is one integer, `major * 256 + minor`. `qt::classinfo` reaches the same table,
so a `QML_*` macro Qt adds later can be spelled the day it appears:

```cpp
struct [[= qt::classinfo{"QML.HasCustomParser", "true"}]] parsed
    : qt::object<parsed> { };
```

**A singleton or an uncreatable type needs `reflex/qt/qml.hpp`**, included from the header
the QML module registers. Without it the class registers as an ordinary creatable type.
The header is separate because it pulls in QtQml.

### The module body

```cpp
#include <reflex/qt/moc/export.hpp>

REFLEX_QT_MODULE(app_types, m)
{
  m.expose<^^app::controllers>();   // every reflex.qt class declared in the namespace
  m.expose<app::settings>();        // one class
}

int main(int argc, char** argv)
{
  return reflex::qt::moc::export_main<app_types>(argc, argv);
}
```

A namespace takes the classes declared directly in it, in declaration order. Name a nested
one to reach into it. The enumerations of [a published namespace](#enumerations-of-a-namespace)
come with the namespace, and not with one of its classes.

A base that is a specialization of a class template, such as `model<item>`, comes along with the
class that derives it, since no namespace holds one. A property or a parameter of such a type does
not bring it, so name it. A class with a published member reflex.qt cannot
[access](#private-members) is a compile error.

### Building the module

```python
from reflex_build.qt import add_metatypes, qml_module, use_qt

qt_qml = use_qt(project, env, ["Qml"])

metatypes, exporter = add_metatypes(
    "app", ["module.cpp"], link=[qt_qml.Qml], include_roots=["include"]
)

types = qml_module(
    "app-types", env,
    uri="Com.Example.App",
    qml_files=["app/Main.qml"],
    metatypes=metatypes,
    link=[qt_qml.Qml, project.get_target("reflex.qt")],
)
types.depends(exporter)
types.private.include_dirs.append("include")

app = project.QtProgram("app", env, sources=["main.cpp"], link=[qt_qml.Qml])
app.link(project.get_target("reflex.qt"))
app.link(types)
```

**Link the module into the program**, as the last line does. Without it the program has
neither the types nor the QML files.

`module.cpp` is the module body with its `main`, which has to call `export_main`: `add_metatypes`
passes it options, and expects a second file from it. `add_metatypes` builds and runs it, which
writes the metatypes document moc would write. `qml_module` hands that document to
`qmltyperegistrar`, compiles the registration, and embeds the QML files, the `qmldir` and
the `.qmltypes` under `:/qt/qml/<uri as path>/`. `qml_files` are relative to the project
root.

`link` holds every Qt module whose classes the published types derive, `qt_qml.Quick` for a
`QQuickItem`. The registrar reads the types of those modules, and of Core and Qml always, so
`qmllint` knows the members a type inherits.

`include_roots` are the include directories the module compiles the registration with. They
decide how the registration spells your header, `app/thing.hpp` instead of an absolute path.

One module publishes either reflex types or `Q_OBJECT` types, not both. A moc'ed class
gets its own through `project.QtQmlModule`.

### Running the exporter by hand

ninja compiles with relative paths, so the exporter has to be told where the compiler ran:

```console
$ ./build/qt/reflex-qt-clock-export - -I qt/examples
cannot resolve ../qt/examples/clock/types.hpp: the compiler recorded a relative path,
pass -C <the directory the compiler ran in>
$ ./build/qt/reflex-qt-clock-export - -C build -I qt/examples   # writes the document
```

`write_metatypes` is the same without a command line:

```cpp
reflex::qt::moc::write_metatypes<app_types>(
    argv[1], {.include_roots = {"include"}, .compile_dir = "/path/the/compiler/ran/in"});
// /src/app/include/app/thing.hpp  ->  app/thing.hpp
```

It refuses to write a path that resolves to no file.

The registration of [a published namespace](#enumerations-of-a-namespace) needs a variable that
reflection cannot declare. The exporter writes it to a header, given with `-N <file>` or
`.namespace_header`, and the document names that header by its absolute path. `add_metatypes`
does it.

---

## Utilities

### `connection_guard`

Disconnects what it holds when it goes out of scope. Move-only, since a copy would
disconnect the same connection twice.

```cpp
emitter sender;
{
  qt::connection_guard guard = QObject::connect(&sender, &emitter::ping, [] { });
  sender.ping();
}
sender.ping();   // nothing runs, the guard disconnected on scope exit
```

`release()` hands the connection out and leaves the guard empty. `reset()` drops what it
holds and optionally takes another connection.

### `QString` formatting

`reflex/qt/format.hpp`, pulled in by the umbrella header, formats a `QString` as UTF-8
through the full string format spec.

```cpp
std::format("{}", QString{"hello"});     // "hello"
std::format("{:>7}", QString{"hi"});     // "     hi"
std::format("{:.2}", QString{"hello"});  // "he"
```

Narrow only: `std::format(L"{}", s)` is a compile error.

### `describe` and `dump`

`reflex/qt/debug.hpp` renders a metaobject's class infos, methods, properties and enums.
It reads a moc'ed class the same way. Include it by itself, it is not part of
`reflex/qt.hpp`.

```cpp
#include <reflex/qt/debug.hpp>

const std::string text = qt::describe<counter>();
// class counter
//   signal      valueChanged(int)
//   slot        bump()
//   property    value : int

qt::dump(some_qobject);   // the same text, to stdout
```

### Qt types in `reflex.serde`

`reflex/qt/serde.hpp` lets the backends of `reflex.serde` write and read `QString`,
`QUrl`, `QUuid`, `QDateTime`, `QDate`, `QTime`, `QFlags`, `QMap`, `QHash` and `QSet`,
wherever they appear in a value but in an XML attribute. Include it by itself, it is not
part of `reflex/qt.hpp`, and in every file that serializes such a type. A file without it
does not compile, with a message that does not name the header: `'const class QString' has
no member named 'empty'`, `no match for call to '(const reflex::serde::serialize_cpo)`,
`Unsupported BSON target type: QDateTime`.

```cpp
#include <reflex/qt/serde.hpp>
#include <reflex/serde/json.hpp>

enum class effect { slow = 1, splash = 2 };

struct tower
{
  QString                name;
  QDateTime              built;
  QFlags<effect>         effects;
  QMap<QString, int>     hits;
  std::optional<QString> note;
};

std::string text;
reflex::serde::json::serializer{text}.dump(some_tower);
// {"name":"Frost","built":"2026-12-28T07:15:00.000+01:00","effects":["slow","splash"],
//  "hits":{"boss":3},"note":null}

const tower back = reflex::serde::json::deserializer{text}.load<tower>();
```

| type | JSON, YAML | TOML | BSON | XML, CSV |
|---|---|---|---|---|
| `QString` | UTF-8 text | UTF-8 text | UTF-8 text | UTF-8 text |
| `QDateTime` | ISO 8601 text, `null` when invalid | the same, `""` when invalid | its date type, null when invalid | as in TOML |
| `QDate`, `QTime` | `2026-12-28`, `07:15:00.000`, `null` when invalid | the same, `""` when invalid | the same text, null when invalid | as in TOML |
| `QUrl` | fully encoded text | the same | the same | the same |
| `QUuid` | text without braces | the same | a binary of subtype 4 | text without braces |
| `QFlags<E>` | a list of names | a list of names | a list of names | `slow\|splash`, empty for none |
| `QMap`, `QHash` | a map | a table | a document | compile error |
| `QSet` | a list | a list | a list | compile error |

- A `QDateTime` is written with milliseconds and its offset, so a named zone becomes the
  offset it had then. BSON keeps the instant alone and gives it back in UTC. Text without
  an offset is local time. Text that is no date throws, and so does writing a year that
  has not four digits. A `QDateTime` in BSON takes every year, a `QDate` is text there and
  does not.
- A `QDate` is read from `2026-12-28` alone, not from another form and not with a time.
  TOML reads dates and times without quotes too.
- A `QUrl` is read strictly, so a space in it throws. An invalid one throws when written,
  an empty one is an empty text. A password in the URL is written as it is. One with a
  second `#`, in its fragment, or with a user and no host reads back with the same text,
  and Qt does not find the two equal. With a user, no host and a path that does not start
  with `/`, `x://u@a`, that text names a host and no path.
- A `QUuid` is read with braces or without. The null one is all zeros and not `null`.
- A `QSet` is written in the order of `<` when its elements have one, so that the same set
  gives the same text, else in the order of the hash, which changes from run to run. An
  element that is there twice is taken once. Elements that differ and that `<` calls equal
  may change places.
- An enumerator of several bits is written only for a bit that has no name of its own, and
  is read always. A bit without any name throws when written, an unknown name when read.
- A key of a `QMap` or a `QHash` is a `QString`, a `QUrl`, a `QUuid`, a `QDate`, a
  `QTime`, an integer, a `bool`, an enumeration or a type with a `reflex::serde::map_key`.
  It is the text of the table, and only that spelling is read. An invalid date or time
  throws. A `QHash` is written in the order of its keys, which need an `operator<`.
- TOML writes a `QMap` and a `QHash` as a `std::map`, under a `[header]`, and reads them
  from headers, dotted keys and inline tables.
- A jinja template cannot look into a `QMap` or a `QHash`: a key that is there reads as
  `null`. Use a `std::map`.
- An XML attribute cannot be of one of these types. The compiler lists the types XML takes
  and does not name the member. Make it a child element, or a `std::string`.
- An unpaired surrogate has no UTF-8 form, and is lost. A null `QString` is written as an
  empty one.
- A `std::optional` that holds an invalid date or time reads back empty in JSON, YAML,
  BSON and CSV. In CSV one that holds an empty `QString`, `QUrl` or `QFlags` does so too.
- `QList` needs no header, nor does `QByteArray`, but reading one from BSON does not
  compile. `QVariant`, `QMultiMap` and the other types of Qt are not covered.

The smaller types, in JSON:

```cpp
struct release
{
  QUrl          url;
  QDate         day;
  QTime         at;
  QUuid         id;
  QSet<QString> tags;
};
// {"url":"https://example.org/a%20b","day":"2026-12-28","at":"07:15:00.000",
//  "id":"67c8770b-44f1-410a-ab9a-f9b5446f13ee","tags":["beta","qt"]}
```

An overload of your own wins over those of the header, for all formats or for one. One for a
`QMap` or a `QHash` makes it a value in TOML, not a `[header]`, whatever it writes:

```cpp
template <typename Out, reflex::serde::json::options Opts>
auto tag_invoke(
    reflex::tag_t<reflex::serde::serialize>,
    reflex::serde::json::serializer<Out, Opts>& to,
    QFlags<effect> const&                       value)
{
  return reflex::serde::serialize(to, value.toInt());
}
```

---

## Building

`reflex.qt` is a header-only pcons target that carries its Qt dependency:

```python
from reflex_build.qt import use_qt

qt  = use_qt(project, env, ["Core", "Widgets"])
app = project.QtProgram("app", env, sources=["main.cpp"], link=[qt.Widgets])
app.link(project.get_target("reflex.qt"))
```

Call `use_qt` and not `find_qt`. It adds two flags this toolchain needs: Qt's headers become
system headers, since they trip a GCC 16 warning, and the Qt modules get `-fPIC`. It answers
`None` when Qt is absent, and the module then skips itself.

In another build system: `-std=gnu++26 -freflection -fimplicit-constexpr -fPIC`,
`core/include` and `qt/include` on the include path, and Qt's headers as system headers.

`reflex/qt/moc/` and `reflex/qt/serde.hpp` also need `serde/include` and `poly/include` on the
include path, and `reflex/qt/qml.hpp` needs `Qt6Qml`.

With `-fsanitize=undefined`, a class that uses `prop{.name = ...}`, `qt::classinfo` or
`qt::qml` does not compile: *is not a constant expression*, from a GCC 16 bug. Add
`-fno-sanitize=null,nonnull-attribute,returns-nonnull-attribute`. `-fsanitize=address` is not
concerned.

The examples build with `pcons REFLEX_BUILD_PROGRAMS=true`:

```console
$ pcons run qt-example widgets
$ pcons run qt-example clock
$ pcons run qt-example outpost
```

`widgets` is a `QWidget` counter. `clock` is a QML module with a ticking clock, a value
type, a singleton and an enumeration. `outpost` is a game. The headless check runs every shape the
two QML modules publish and lints their QML:

```console
$ python3 qt/examples/qml-check.py build
```

---

## Shared libraries

A class that crosses a library boundary in a build with `-fvisibility=hidden` carries this
attribute, in the one header both sides include:

```cpp
struct __attribute__((visibility("default"))) counter : qt::object<counter>
{
  [[= qt::prop{}]] int value = 0;
};
```

Without it the build links, signals still connect and fire, and `qobject_cast` answers null:
each binary has its own `staticMetaObject`. A struct published with `qt::publish` takes the
attribute next to the annotation,
`struct [[= qt::publish]] __attribute__((visibility("default"))) vec2`.

**Do not use `Q_DECL_EXPORT`**, nor a macro that expands to it. Where Qt is built with
protected visibility it binds the library to its own copy, and the cast answers null even
in a build that works with no attribute at all.

Only GCC on Linux was tried.

---

## Differences from moc

The metaobject reads back as moc's does, field for field: class name, class infos, method
signatures, kinds and flags, metatypes, property flags, notify indices and enumerators. A
[cross-check](tests/moc-cross-check.py) runs real moc on equivalent classes and compares the
documents and the `.qmltypes`, and a unit test compares the metaobjects. What differs:

- **Enumerations.** moc publishes what `Q_ENUM` and `Q_FLAG` mark, whatever the access.
  Here a public one is published unasked, and a flags alias next to its enumeration, so
  `enumeratorCount()` can be higher.
- **Signal parameter names.** Empty, on a `signal` member since a data member carries types and not
  names, and on a generated notify signal so that `onValueChanged: use(value)` in QML reads the
  property. `onValueChanged: v => use(v)` takes the argument.
- **`T&` parameters.** Published as `T`, so QML, a queued connection and `SIGNAL(s(int))`
  can use them. What the slot writes through the reference reaches the caller only in a
  direct call or a direct `invokeMethod`. `T&&` is a compile error, and moc's output for
  one does not compile either.
- **Aliases in a type name.** moc echoes an alias, reflection sees the type behind it.
  `qreal*` reads `double*`, `std::size_t` reads `ulong`, `QList<qint64>` reads
  `QList<qlonglong>`, `std::string` reads `std::__cxx11::basic_string<char>`, an inline
  namespace stays, and an own enumeration in a template keeps its scope,
  `QList<styled::Mode>`. Qt's flags aliases match, `QList<Qt::Alignment>`.
- **Function types in a type name.** `std::function<int(uint)>` here, as
  `QMetaType::name()` has it. moc and `SIGNAL()` keep `unsigned int` between the
  parentheses and move a `const` out of them, so a string-based `connect` finds nothing. A
  function pointer parameter is found only in the exact spelling of `methodSignature()`.
- **The metatypes document** always qualifies an own enumeration, where moc writes what the
  author wrote. `qmltyperegistrar` resolves either.
- **`VIRTUAL` and `OVERRIDE`** follow from the getter, where moc writes them only when told.
- **Resetting a constant property** is a compile error, where moc accepts `RESET` next to
  `CONSTANT`.
- **`EnumOrFlag`** is set on enumerations only. moc sets it on every type it cannot resolve.
- **String table order.** By kind here, by first use in moc.

The type names matter to a string-based `connect` only. Connect by pointer, or spell the
type as `methodSignature()` answers it.

---

## Not supported

- **Property attributes** `STORED`, `DESIGNABLE`, `SCRIPTABLE`, `USER` and `REVISION`. The
  first three read as moc's default, true, and `USER` as false.
- **`BINDABLE` and `QProperty` bindings.** No property is bindable.
- **`Q_REVISION`.**
- **`QMetaEnum::fromType<E>()` for an enumeration of a published namespace.** Qt asks for a
  function in the namespace of `E`, which reflection cannot declare, so the call does not
  compile. `QMetaType::fromType<E>().metaObject()` holds the `QMetaEnum`.
- **`Q_INTERFACES` and `Q_PLUGIN_METADATA`.** `qobject_cast` to an interface answers null,
  and a plugin needs moc.
- **Constructors.** `QMetaObject::newInstance` finds none, so `QML_CONSTRUCTIBLE_VALUE` cannot work.
  QML creates ordinary types without them. `QML_STRUCTURED_VALUE` needs none, see
  [value types](#qml-types).
- **`QML_ATTACHED`, `QML_EXTENDED`, `QML_FOREIGN`, `QML_INTERFACE` and
  `QML_SEQUENTIAL_CONTAINER`.** Their class infos can be written with `qt::classinfo`,
  which is enough for the `.qmltypes` and not for the engine.
- **A class that does not name itself.** `struct derived : base` over a published class keeps
  `base`'s metaobject, so Qt cannot see a property, a slot or anything else `derived` declares
  for it. Write `qt::object<derived, base>` for an object and `qt::gadget<derived, base>` for a
  gadget. Forgetting it is a compile error where reflex.qt meets the real type: `set` and its
  siblings called on or inside `derived`, `connect` on one of its properties, `qobject_cast`,
  `findChild`, `QVariant`, `meta_object_of`, the QML exporter, and a class that extends
  `derived`. Code that only goes through a `base&` reports nothing.

  A `derived` that declares nothing for Qt is fine, and is still no target for `qobject_cast`,
  `findChild` and `findChildren`, as a class without `Q_OBJECT` is not. Cast to `base`.
- **Disconnecting by naming a target signal or property, and `Qt::UniqueConnection` onto
  one.** Qt compares slots that are member functions only. A unique connection aborts in a
  debug build and connects nothing in a release one. To disconnect, keep the connection:

  ```cpp
  const auto chain = QObject::connect(&sender, &emitter::pair, &receiver, &emitter::pair);
  QObject::disconnect(&sender, &emitter::pair, &receiver, &emitter::pair);  // false
  QObject::disconnect(chain);                                              // true
  ```

- **C++ modules.** Qt and named modules do not work together on this toolchain, so
  `reflex.qt` ships as headers alone.
- **A QML import path on disk.** The module lives in the binary's resources, so `qmllint`
  needs a staged directory, which `examples/qml-check.py` makes, and there is no
  `.qmlls.ini`.

Two shapes `connect` cannot see through, since Qt hands over an offset and no type:

- Two published members that share an address through `[[no_unique_address]]`. This is a
  compile error naming both.
- A virtual member function that is not a signal, given in the signal's place. It can bind
  a `bool` property where moc's class warns `signal not found`, and the slot then reads
  the wrong argument. Nothing can diagnose it.

---

## Versions

This revision was built and tested with **Qt 6.12.1 and GCC 16.2.1 on Linux**. The suite and the
moc cross-check pass on Qt 6.11.1 as well. Qt 6.10 was last tried with an earlier revision, on
6.10.2. The project asks for GCC 16.1.0 or later.

Other Qt minor versions than 6.10 to 6.12 stop the build:

```
static assertion failed: reflex.qt reproduces moc's private metaobject layout and is
only tested against Qt 6.10.x to 6.12.x; configure with
REFLEX_QT_ALLOW_UNTESTED_QT=true to try anyway
```

The reason is that `reflex.qt` fills Qt's own moc structures, which carry no compatibility
promise and have changed between minor versions before. Widen the window in
`detail/version.hpp` only after running the suite against the new version.

---

> See [tests](tests) for more examples, [examples/widgets](examples/widgets) for a working
> application, and [examples/clock](examples/clock) for a QML module that binds a computed
> property. [examples/outpost](examples/outpost) is a whole game: list models, class hierarchies,
> timers, value types and a file, with a window and a headless check.
