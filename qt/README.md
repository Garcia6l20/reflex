# reflex.qt

> **Qt metaobjects from C++26 reflection.** No `Q_OBJECT`, no `Q_GADGET`, no moc.

`reflex.qt` builds a class's `QMetaObject` at compile time from reflection over its
members. Derive from `reflex::qt::object<T>`, annotate what Qt should see, and stock Qt
treats the class as if moc had processed it: `connect`, `qobject_cast`,
`QMetaObject::invokeMethod`, `QVariant`, `QMetaProperty` and queued connections all work.

The metaobject it produces reads back identical to real moc's, field for field: class name,
class infos, method signatures and kinds, clone flags, constness, return and parameter
metatypes, parameter names for slots and invocables, property flags and notify indices, and
every enumerator. What differs is listed under [Differences from moc](#differences-from-moc).

QML works the same way: annotate a class with `[[= qt::qml{}]]`, name it in a module body,
and `qmltyperegistrar` registers it from a metatypes document reflection wrote. See
[Metatypes and QML](#metatypes-and-qml).

Header-only. `#include <reflex/qt.hpp>` and link `Qt6Core`. The `reflex/qt/moc/` headers
also need `reflex.serde` on the include path, and `reflex/qt/qml.hpp` needs `Qt6Qml`.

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

`value` is a plain `int` and a Qt property: `set` writes it and notifies, `connect` on the
member observes it, and Qt and QML see `value` with its signal `valueChanged(int)`. A plain
`value = 3` compiles too and **notifies nobody**.

`counter` publishes one notify signal, one slot and one property, in the method table order
moc would use.

Every annotation lives in namespace `reflex::qt`. The snippets here open with
`namespace qt = reflex::qt;` and write `qt::prop{}`. A file-scope `using namespace
reflex::qt;` gives the bare `prop{}` instead. `signal` is the one name that comes from the
base rather than the namespace, because a signal has to know the class that emits it.

---

## Objects

`reflex::qt::object<Super, ParentT = QObject>` is a CRTP base. `Super` is the class being
declared, `ParentT` is its Qt base. Any `QObject` works as `ParentT`, a moc'ed one
included, so a reflex class can derive from `QWidget` and a reflex class can derive from
another reflex class.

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

Method and property offsets come out the way moc computes them, so
`QMetaObject::superClass()` chains and an inherited property is written and notified
through the class that declares it.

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
construction. Qt publishes one method table entry per reachable arity, so `pair` appears as
both `pair(int,int)` and `pair(int)` and a `SIGNAL(pair(int))` connect delivers once.
Every `defaulted<T>` has to be trailing, the way a C++ default argument does; one followed
by a plain argument is a compile error naming the argument that follows it.

The count has to come from the signal's *type*. The metaobject emits the clone entries
while it reflects over the class, before any object exists, and the defaults are
constructor arguments that never appear in the member's type. That is why the marker
cannot be inferred away.

### Slots and invocables

`[[= qt::slot]]` publishes a member function as a slot, `[[= qt::invocable]]` as a `Q_INVOKABLE`
method. Both accept default arguments and both keep their parameter names.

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

`[[= qt::prop{}]]` on a data member publishes it as a `Q_PROPERTY`: readable, writable,
and notifying through a generated `<name>Changed` signal that carries the value. The moc
declaration it matches is `Q_PROPERTY(int volume MEMBER volume NOTIFY volumeChanged)` plus
the signal, not `MEMBER` alone: moc generates no notify signal for a `MEMBER` property, so
a bare `Q_PROPERTY(int plainint MEMBER plainint_)` leaves the method table empty and
`hasNotifySignal()` false. `prop{.notify = false}` is what reads back like that one.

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
| `.read` | `true` | clearing it drops `Readable` and the `ReadProperty` metacall |
| `.write` | `true` | clearing it drops `Writable`, a write through `QMetaProperty` fails |
| `.notify` | `true` | clearing it drops the `<name>Changed` signal from the method table |
| `.constant` | `false` | setting it adds `Constant` and implies neither writable nor notifying |
| `.final` | `false` | setting it adds `Final` |
| `.required` | `false` | setting it adds `Required` |

`.constant` next to `WRITE` or `NOTIFY` is what moc rejects, so it wins over both here
rather than being diagnosed. The other flags default to `true` and an explicit `true`
cannot be told apart from the default.

A `const` member is always `.constant`, spelled or not, and its published type drops the
`const` as moc's does. An annotated setter or listener on one is a compile error, and so is
`.read = false`.

`set` writes a property through its member, inside the class and outside it, inherited
properties included:

```cpp
settings s;

s.set(s.volume, 7);                             // setter, listener and signal run
```

The value is converted to the property's type at the call, as for any function argument,
so a string literal does for a `QString`. An assignment, `s.volume = 7`, only changes the
member: no setter, no listener, no signal.

`set` recognizes the property by the member's type at compile time and by its address at
run time. A member of a type no writable property has does not compile. Next to a property
of the same type, three mistakes do compile and end in a `qFatal` naming the class:

- a member that carries no `prop{}`
- a copy, `int v = s.volume; s.set(v, 7)`
- a member of another object, `s.set(other.volume, 7)`

The same write by name is checked entirely at compile time, and `QObject`'s own `QVariant`
form still works:

```cpp
s.setProperty<"volume">(7);
const int typed = s.property<"volume">();       // 7, an int

s.setProperty("volume", 9);                     // QObject's, through QVariant
const QVariant boxed = s.property("volume");    // QVariant(int, 9)
```

`s.property<"volume">()` runs the getter where `s.volume` reads the member. A class with a
member function `set` of its own hides this one, and reaches it as `this->object::set`. In a
class template the base is dependent, so write `this->set(...)`.

A write of the value the property already holds notifies nothing, as moc's own
`setProperty` does. See [what counts as a change](#what-counts-as-a-change).

A read copies the member out and a write copies the value in, so a move-only type such as
`std::unique_ptr` needs a [getter](#accessors) to be readable and a setter to be writable.
Without them it is a compile error naming the member. A getter returning the type by value
works, and so does a setter taking it by `const&`. Read such a property with
`property<"x">()` and never with `QObject::property()`: Qt then writes the value into an
empty `QVariant`, which leaks it or crashes, on a moc'ed class too. A `std::shared_ptr`
needs none of this.

### Accessors

A property backed by a data member can route its read, its write and its change handling
through member functions. The annotation names the property by reflection, so a typo is a
compile error at the annotation rather than an accessor that silently never runs.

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
    raw = value / 2;
  }

  [[= qt::listener<^^raw>]] void onRawChanged()
  {
    ++changes;
  }

  int changes = 0;
};
```

- A getter is callable with no argument and returns the property's type or one converting to
  it. A read answers the property's type either way.
- A setter is callable with one lvalue of the property's type, so `QString const&` and
  `QStringView` both do for a `QString`, and `QString&&` does not. It replaces the
  assignment. The listener and the notify signal run when a read after it differs from a
  read before it, see [below](#what-counts-as-a-change).
- A listener is callable with no argument, runs after the write and before the notify
  signal, and is rejected on a property declared `.notify = false`.
- A floating-point value may not pass through an integer: a `double` getter on an `int`
  property and an `int` setter on a `double` one are compile errors. The other way round is
  fine.
- A resetter is callable with no argument.
- Defaulted trailing arguments are fine on all of them, and so is a static member function.
- One accessor of each kind per property. A second one is a compile error.

#### Resetting

`qt::resetter<^^p>` names the member function that puts a property back, moc's `RESET`:

```cpp
struct heater : qt::object<heater>
{
  [[= qt::prop{}]] int target = 20;

  [[= qt::resetter<^^target>]] void resetTarget()
  {
    target = 20;
  }
};
```

```cpp
heater h;
h.set(h.target, 25);
h.reset(h.target);              // h.target == 20, targetChanged(20) emitted
h.resetProperty<"target">();    // the same by name
```

`QMetaProperty::reset` and `target = undefined` in QML run it too. The function only changes
the value: the listener and the notify signal follow by themselves when it did, where a moc
class has to emit its own signal.

**Calling `resetTarget()` itself notifies nobody.** Connect a button to a lambda calling
`reset`, or to a slot that does:

```cpp
QObject::connect(&button, &QPushButton::clicked, &h, [&h] { h.reset(h.target); });
```

`reset(member)` finds the property the way `set` does, with the same compile errors and the
same `qFatal`. In a class with a `reset` of its own, write `resetProperty(member)`. A
property declared `.write = false` may have a resetter, for C++ and `QMetaProperty::reset`:
QML refuses any assignment to it, `undefined` included. A constant one may not, which is
stricter than moc.

#### What counts as a change

A write or a reset that changes nothing notifies nobody. Without a setter the new value is
compared with the member. With one, and on a reset, the property is read before and after
the function, through its getter if it has one, so a clamping setter at its limit is
silent.

Where nothing can be compared, every write notifies: a type without `operator==`, a view
such as `std::string_view` or `QStringView` with a setter, since the setter may free what
it points at, and a property with a setter declared `.read = false`. A pointer is compared
as a pointer: a setter that changes what a `std::shared_ptr` points at notifies nobody.
The two reads are left out when the property has neither a listener nor a notify signal.

A setter that notifies by itself is counted on top. Calling `propertyChanged<"x">(value)`,
or `set` on its own property, gives two notifications for a write that changes the value.
A setter that stores the request and applies it later changes nothing when it returns, so
it does have to notify once the value lands:

```cpp
void applied()
{
  speed = requested;
  propertyChanged<"speed">(speed);
}
```

A property with a [declared signal](#declaring-the-signal-yourself) emits that signal
instead.

### Naming conventions

`[[= qt::naming::qt_style]]` on the class finds the accessors by the names Qt code
usually gives them, `resetP1` for a resetter included, with no annotation on any of them.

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

An annotated accessor still wins over a conventionally named one. A `signal` named
`p1Changed` is the property's [notify signal](#declaring-the-signal-yourself). The
listener is `onP1Changed` and not `p1Changed`, which belongs to that signal, declared or
generated.

The conventional functions follow the rules above, and an overload set is resolved:

- Among the overloads that can be called, one with exactly the property's type wins, then a
  `const` one. So `setP1(int)` is taken next to `setP1(QString const&)`, in either order.
- A tie, such as `setP1(long)` next to `setP1(short)` for an `int`, is a compile error
  asking for an annotation.
- A name whose overloads can none of them be called is a compile error listing them. Rename
  the function or annotate another one.
- Only the accessors the property calls are looked for. A read-only property ignores its
  `setP1`, and its `onP1Changed` too unless it has a resetter. A write-only one ignores its
  `getP1`.
- `onP1Changed()` runs on a `.notify = false` property too, where an annotated listener is
  rejected.

### Notify signals

A property gets a `<name>Changed` signal unless it says `.notify = false` or
`.constant = true`. Connect to the member, with a slot that takes the value or one that does
not:

```cpp
counter c;
int     seen          = 0;
int     notifications = 0;

QObject::connect(&c, &counter::value, [&seen](int value) { seen = value; });
QObject::connect(&c, &counter::value, [&notifications] { ++notifications; });
c.set(c.value, 3);
// seen == 3, notifications == 1
```

The signal carries what a read answers after the write: a setter that clamps sends the
clamped value, and a getter's result is sent rather than the member. `disconnect` and
`QMetaMethod::fromSignal` take the member too.

The signal has a name for the two cases the member cannot serve, a private property observed
from outside the class and a property declared `.read = false`, whose signal has no value to
carry:

```cpp
QObject::connect(&c, &counter::propertyChanged<"value">, [&seen](int value) { seen = value; });
```

Naming a property that publishes no notify signal is a compile error. On the member, a
type no property can either send or take is one too. Otherwise `connect` answers an
invalid connection and Qt warns `signal not found`, for a member with no `prop{}`, for a
`.notify = false` property and for a write-only one.

Two shapes `connect` cannot see through, since Qt hands over an offset and no type:

- Members that share an address through `[[no_unique_address]]`, when one is a signal or a
  notifying property. This is a compile error naming both.
- A virtual member function that is not a signal. By mistake in the signal's place, it can
  bind a `bool` property where moc's class warns `signal not found`, and the slot then reads
  the wrong argument. Nothing can diagnose it.

A slot may write the property it observes. The slots connected after it then receive the
values in the wrong order, the newest first, as with any signal carrying its value. A slot
that can run during another write reads the member instead of its argument.

A property stands as the slot too, for any signal whose first argument converts to its type:

```cpp
QObject::connect(&a, &counter::value, &b, &counter::value);           // property to property
QObject::connect(&slider, &QSlider::valueChanged, &b, &counter::value);  // any signal
```

The delivery is a `set` on the receiver: setter, listener and notify signal run, and a
member that is not a writable property ends in the same `qFatal`. Name the receiver:
without one, `connect(&a, &counter::value, &counter::value)` writes into the sender.

Qt does not check the class of a receiver for a data member. A delivery to an object of
another class is dropped with a warning naming both, for a property and for a signal chained
into a `signal` member. A correct program can print it while it closes: a base class that
deletes its children in its destructor, as `QWidget` does, still delivers their signals when
the reflex class of the receiver is already gone.

Two properties bound both ways settle, with setters or without, because a write that leaves
the value unchanged notifies nothing:

```cpp
QObject::connect(&a, &dial::angle, &b, &dial::angle);
QObject::connect(&b, &dial::angle, &a, &dial::angle);
```

**Two kinds of pair recurse until the stack is gone**, since every write of theirs
notifies: a `double` holding NaN, which never equals itself, and a property with nothing
to compare, of a type without `operator==`. Two setters that never agree on a value do the
same. Bind such a pair one way, or through a lambda that decides when to stop.

#### Declaring the signal yourself

`qt::notifier<^^p>` makes a declared signal the notify signal of `p`, which then generates
none. It is for one signal shared by several properties, for a public signal over a private
property, and for a class ported from moc:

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

- The signal goes below the properties it names, since `^^width` has to be declared.
- It is sent the value when its first argument has the property's type, and nothing
  otherwise. Any further argument has to be `qt::defaulted<>`.
- `connect(&c, &canvas::zoom, ...)` follows it when it carries the value and notifies that
  property alone. A shared signal would deliver the other properties' values, and `resized`
  sends none, so for `width` connect to `&canvas::resized`. On the member, Qt warns `signal
  not found`.
- A property with such a signal has no `propertyChanged<"x">`. Naming it is a compile error.
- The signal and the property are declared in the same class.

A signal, a slot or an invocable named `<p>Changed` next to a property `p` that generates
its own is a compile error, since Qt would see two of one name. Under `naming::qt_style` a
signal of that name is the notifier, with no annotation.

A signal named after the generated notify signal of an *inherited* property is a compile
error too, since no write would emit it. Connect to the property, or rename the signal.

### Timers

A `qt::timer<^^handler>` data member calls the member function `handler`. It is constructed
with `this`, as a signal is, and carries its own `start` and `stop`:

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

`start` takes an integral `std::chrono` duration or an `int` in milliseconds, and a
`Qt::TimerType` after it. An interval over a hundred years counts as a hundred years. Qt
refuses on a thread with no event dispatcher, and the timer is then inactive. Called from
another thread than the object's, `start` and `stop` change nothing, print a warning and
answer `false`. A handler may stop or restart its own timer. `isActive()` still answers
`true` after the object's thread has finished, where Qt drops the timer: `start` it again.

The timer costs two words in the class that wants it, and a class with no timer pays
nothing. A derived object drives a timer its base declares. A class that overrides
`timerEvent` itself takes over the dispatch. `QObject::startTimer` and `QObject::killTimer`
are untouched, for a timer you dispatch yourself.

These are compile errors: a handler that is not a non-static member function or that
cannot be called with no argument, one that belongs to neither the class nor a base, two
timers with one handler, an owner whose class declares no such timer, and a class that
declares one without naming itself in `qt::object`. Another object of the same class as
the owner is not caught, so write `{this}`.

Name one handler once. A base with `qt::timer<^^t>` and a derived class with
`qt::timer<^^base::t>` spell one function in two ways, and GCC 16.2.1 then emits the
timer's functions twice: the assembler stops on `symbol ... is already defined`, with no
line of your code.

---

## Gadgets

`reflex::qt::gadget<Super>` publishes a non-`QObject` value type, the way `Q_GADGET` does.
Properties, slots, invocables, class infos and enums all work, the way moc publishes them
on a `Q_GADGET`. Signals and timers do not: a gadget is not a `QObject`, so there is no
`QMetaObject::activate` to emit a signal and no `timerEvent` to dispatch a timer. Declaring
either is a compile error naming the member.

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

`QMetaType::fromType<point>()` is registered under the class name, `point` reports
`IsGadget` and `point*` reports `PointerToGadget`. `Q_DECLARE_METATYPE` is not needed.

---

## Adopted gadgets

A struct that does not derive `qt::gadget<T>` is published by an annotation:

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

`vec2` then carries everything `struct vec2 : qt::gadget<vec2>` would, and Qt cannot tell
the two apart: the same property and method tables, `QMetaType::IsGadget`, `QVariant`, the
metatypes document, QML value types. What it does not carry is the base, so `vec2{3, 4}`
braces flat where the CRTP spelling needs `vec2{{}, 3, 4}`. A class template takes the
annotation too, and every instantiation is then a gadget of its own.

The annotation publishes the class it is written on. A struct deriving an annotated one is
not published by it, and when it carries its own annotation it publishes its own members
and not the inherited ones. Three classes cannot carry it, and the error says what to
write instead:

- one that names itself in `qt::gadget` or `qt::object`, which is published already
- one that derives a `QObject`, reflex or not: write `qt::object<widget, base>`
- one that derives a gadget: hold the base in a property

The error comes when something asks about the class, such as `meta_object_of`, `QVariant`
or a `REFLEX_QT_MODULE`. Calling only `metaObject()` on a class deriving a `qt::object`
class asks nothing, and answers the base's metaobject.

The metaobject lives outside the class, since nothing can add a member to one from outside:

```cpp
const QMetaObject& mo = qt::meta_object_of<vec2>();
```

`meta_object_of<T>()` answers `T::staticMetaObject` for a CRTP class and the adopted one
otherwise, so it reads either. `qt::adopted<T>` and `qt::is_adopted(^^T)` say which.

The annotation is read from the definition, and the answer is cached from the first query. A
query of `adopted<T>` while `T` is only forward-declared answers `false` for the rest of the
translation unit, and no diagnostic says so.

### A type you do not own

`make_gadget` publishes a type a generator writes, or one from a header you do not own,
without touching it:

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

Using both on one type is harmless. Two rules come with the consteval block, and neither is
diagnosed:

- **It sits at global scope.** The mark completes a specialization of a reflex.qt template,
  and a specialization has to be declared in a namespace enclosing the template it
  specializes. Inside another namespace GCC rejects it as `specialization of ... in
  different namespace`. The type itself can live anywhere: `make_gadget(^^app::vec2)`.
- **It precedes every query of `adopted<T>`.** The flag is a variable template and its value
  is cached from the first instantiation, so a mark that comes after one is silently lost -
  the class publishes nothing and no diagnostic says so. Put the block right under the type.

An annotation is still an annotation: a property needs `[[= qt::prop{}]]` on the member,
so a type whose definition is genuinely out of reach is adopted for its metatype and its
class name rather than for a property table. A signal or a timer is rejected the way it is
on any gadget. With no base there is no `set`, no `reset`, no `property<"x">()` and no
`setProperty<"x">` either: write the member, nothing listens. `qt::object` has no
counterpart: `metaObject()`, `qt_metacast` and `qt_metacall` are virtual overrides over a
real `QObject` base, and nothing outside a class body supplies those.

---

## Class templates

A class template is a `reflex.qt` class like any other. moc parses source text and never
sees an instantiation, so `Q_OBJECT` inside a template does not link and the standing
workaround is a non-template base holding the signals. `staticMetaObject` here is built by
reflecting over the instantiated type, so the template carries its own signals, slots,
invocables and properties.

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

Each instantiation gets its own `QMetaObject`, named the way `QMetaType` names the type, so
`stack<int>` and `stack<QString>` are unrelated to `qobject_cast` and to
`QMetaObject::inherits`. Non-type parameters read the same, and gadgets
work too: `fixed<double, 4>` answers `fixed<double,4>` from `className()`, from
`QMetaType::name()` and in the metatypes document.

Two spellings the language forces, neither of them specific to reflex: the base is
dependent, so `signal` needs the `using` line above or `typename base::template signal<T>`
at each declaration, and `set` needs `this->`. The named `setProperty` needs
`this->template`.

QML needs a name it can spell, and an annotation on a template would apply to every
instantiation, so `qt::qml` goes on a plain class deriving one:

```cpp
class [[= qt::qml{.name = "IntStack"}]] int_stack : public qt::object<int_stack, stack<int>>
{
public:
  using qt::object<int_stack, stack<int>>::object;
};
```

The engine builds it, and the properties and signals declared in `stack<int>` bind from QML
the way its own do. `REFLEX_QT_MODULE` walks the types of a namespace and a class template
is not a type, so nothing else in the module document changes.

---

## Enums and flags

Every public nested enumeration is published, and so is every public member alias of a
`QFlags` specialization over one. No annotation, no `Q_ENUM`, no `Q_FLAG`.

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

`QMetaEnum` reads back `isScoped`, `isFlag`, `is64Bit` and every key and value the way moc
would fill them. An enum-typed property carries `EnumOrFlag` and answers
`QMetaProperty::isEnumType()`.

What moc cannot do is publish any of this unmarked: it emits what `Q_ENUM` and `Q_FLAG`
name and nothing else. The two descriptors themselves it does reach, from
`Q_DECLARE_FLAGS(Options, Option)` plus both macros, which emits exactly the pair above.
What it never reaches is that pair from a plain `using Options = QFlags<Option>;`:
`Q_ENUM(Option)` plus `Q_FLAG(Options)` over an alias spelled that way collapses to the
single `Option` descriptor and drops the flag entry. Here both get their own, so
`QMetaEnum::valueToKey` on a bare `Option` value resolves. A `QFlags` alias whose argument is
declared in another class is skipped, because its enumerators belong to that class's
metaobject.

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

`cache` publishes `mode` and `bits`. The rules:

- An alias answers for its own access and annotations, not for its enumeration's, so `bits`
  is published and `bit` is not. `Q_DECLARE_FLAGS` has no place for an annotation: write the
  alias with `using`.
- An unpublished enumeration still types a property, a parameter or a return value.
  `current` reads and writes, and `QMetaProperty::enumerator()` is invalid on it, which is
  what moc gives an enumeration without `Q_ENUM`.
- An unnamed enumeration is never published, since Qt looks one up by name.
- `qt::publish` on an unnamed enumeration, or on an alias over an enumeration of another
  class, and both annotations on one member, are compile errors. So is either annotation
  on a data member or a member function. An alias over a template other than `QFlags` is
  not looked at, and an annotation on it does nothing.

---

## Private members

moc publishes a class's private slots and private properties, so `reflex.qt` queries the
class with an unchecked access context and reaches members that are private to it.
Splicing one is still access-checked, and every such splice in the module is written inside
`reflex::qt::access<Super>`, so one friend declaration opens all of them.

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

The line opens private slots, invocables, properties, accessors, signal members, timer
handlers and `qt::publish` enums at once. A class whose annotated members are all public
needs nothing, and neither does a private enum without an annotation: it is not published.
A base carrying private members writes its own line, because a member is spliced through
the `access` of the class that declares it.

A signal is the one member whose access does not reach the metaobject: it is published
public wherever it is declared, because `Q_SIGNALS` is a public access specifier and moc has
no spelling for a private signal. That is not cosmetic. The QML engine's property cache
reads the access flag, and refuses to bind `on<Signal>` to anything else, with
`Cannot assign to non-existent property` and nothing on stderr.

Without it the class does not compile, and the diagnostic names the member and the line to
add:

```
error: ... 'what()': 'reflex.qt cannot reach controller::onThing:
                      add 'friend reflex::qt::access<controller>;' to controller'
```

---

## Shared libraries

`qobject_cast` compares the address of `staticMetaObject`, which reflex.qt defines in
every binary that uses the class. The dynamic linker makes them one, unless the class is
hidden. A class that crosses a library boundary in a build with `-fvisibility=hidden`
therefore carries the attribute, in the one header both sides include:

```cpp
struct __attribute__((visibility("default"))) counter : qt::object<counter>
{
  [[= qt::prop{}]] int value = 0;
};
```

Without it the build links, signals still connect and fire, and `qobject_cast` answers null.
moc defines `staticMetaObject` once, in the library, so the same mistake there is usually a
link error.

**Do not use `Q_DECL_EXPORT`**, nor a macro that expands to it. Where Qt is built with
protected visibility it means `visibility("protected")`, which binds the library to its own
copy. The cast then answers null, even in a build with default visibility that works with no
attribute at all.

A struct published with `qt::publish` takes the same attribute, next to the annotation:
`struct [[= qt::publish]] __attribute__((visibility("default"))) vec2`.

Only GCC on Linux was tried. Windows is not supported.

---

## Class infos

`[[= qt::classinfo{key, value}]]` on the class becomes a `Q_CLASSINFO` entry, one
per annotation, in declaration order.

```cpp
struct [[= qt::classinfo{"author", "reflex"}]] described
    : qt::object<described>
{
  [[= qt::prop{}]] int value = 0;
};
```

---

## Metatypes and QML

`qmltyperegistrar` reads the JSON document moc writes with `--output-json`. reflex.qt emits
the same document from reflection, so a reflex class can be registered with the QML engine
without moc running on anything.

Declare the classes a document describes with a module body, in the shape of
`REFLEX_PY_MODULE`:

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

`export_main` reads the output path and the `-I` roots off the command line the build
passes. `write_metatypes<app_types>(path, opts)` is the same thing without the argument
parsing.

The body is a `consteval` function, so the list is a compile-time one. Nothing runs before
`main`, there is no registry, and a class appears in the document because a body named it.
A namespace sweep takes the classes declared directly in the namespace, in declaration
order, and does not recurse: name a nested namespace to reach into it.

`expose` rejects, at the call, anything that is not a complete class deriving
`qt::gadget<T>` or `qt::object<T>`, and any class with a published member that
[`qt::access<T>`](#private-members) cannot splice. The second is deliberate: a document
describing fewer members than the `QMetaObject` in the same binary is worse than no
document.

### QML types

`[[= qt::qml{}]]` publishes a class to QML. One aggregate carries every option, the way
`prop{}` does, so the options compose instead of needing a name per combination:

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

Each field is the class info moc writes for the macro it stands for, read off a real moc
run rather than off the macro definitions:

| field | moc macro | class info |
|---|---|---|
| none | `QML_ELEMENT` | `QML.Element` = `auto` |
| `.name = "Gauge"` | `QML_NAMED_ELEMENT(Gauge)` | `QML.Element` = `Gauge` |
| `.name = "span"` on a gadget | `QML_VALUE_TYPE(span)` | `QML.Element` = `span` |
| `.singleton = true` | `QML_SINGLETON` | `QML.Singleton` = `true` |
| `.uncreatable = "why"` | `QML_UNCREATABLE("why")` | `QML.Creatable` = `false` and `QML.UncreatableReason` = `why` |
| `.added_in = {2, 3}` | `QML_ADDED_IN_VERSION(2, 3)` | `QML.AddedInVersion` = `515` |
| `.removed_in = {3, 0}` | `QML_REMOVED_IN_VERSION(3, 0)` | `QML.RemovedInVersion` = `768` |

A version is one integer, `major * 256 + minor`. Major version `0` reads as no version
given, which is the default.

`qt::classinfo` reaches the same table, so a `QML_*` macro Qt adds later is expressible the
day it appears and needs no new field here:

```cpp
struct [[= qt::classinfo{"QML.HasCustomParser", "true"}]] parsed
    : qt::object<parsed> { };
```

### `reflex/qt/qml.hpp`

A singleton and an uncreatable type need more than a class info.
`qmlRegisterTypesAndRevisions` decides both from `QQmlPrivate::QmlSingleton<T>` and
`QQmlPrivate::QmlUncreatable<T>`, which read a nested enumeration and a marker member
function that `QML_SINGLETON` and `QML_UNCREATABLE` declare in the class body. Qt compares
the marker's owning class against `T`, so a CRTP base cannot supply either.
`reflex/qt/qml.hpp` specializes the two traits from the same annotation instead.

Include it from the header the QML module registers. It stays out of `reflex/qt.hpp`,
which pulls in QtCore alone:

```cpp
#include <reflex/qt/qml.hpp>
```

A class whose header does not reach it registers as an ordinary creatable type, and its
`QML.Singleton` class info goes unread.

### Building a QML module

`reflex_build.qt` declares the whole module on top of the builders pcons already exposes:
`add_metatypes` builds the exporter and `qml_module` hands its document to
`qmltyperegistrar`.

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
```

`module.cpp` is the module body plus the one-line `main` above. `include_roots` are the
exporter's own include directories and the roots it spells `inputFile` relative to, so pass
the ones the QML module compiles the generated registration with.

`qml_module` is `project.QtQmlModule` without moc: it runs `qmltyperegistrar` on the
exporter's document, synthesizes the `qmldir`, embeds the QML files, the `qmldir` and the
generated `.qmltypes` under `:/qt/qml/<uri as path>/`, and returns an object target that
`app.link(types)` pulls in whole. `qml_files` are project-root relative, the way pcons takes
them.

`qmltyperegistrar` generates the registration and the module compiles it, so nothing is
hand-written. The generated file includes the header `inputFile` names and instantiates
`qmlRegisterTypesAndRevisions<T>`, which reads `QQmlPrivate::QmlResolved<T>`,
`QmlExtended<T>`, `QmlSingleton<T>`, `QmlInterface<T>`, `QmlSequence<T>`,
`QmlUncreatable<T>` and `QmlAnonymous<T>` alongside the metaobject. The primary templates
answer for a class that declares none of the corresponding macros, which is why an ordinary
reflex.qt class compiles there untouched, and why a singleton or an uncreatable type needs
[`reflex/qt/qml.hpp`](#reflexqtqmlhpp) on that include line.

Nothing merges moc's collection with the exporter's document, so one module publishes either
reflex types or `Q_OBJECT` types, not both. A moc'ed class gets its own module through
`project.QtQmlModule`.

One failure mode is worth knowing, because it is invisible in the document.
`qmlRegisterTypesAndRevisions` reads `QML.Element` back off the **runtime metaobject**, not
off the JSON, and a class missing it fails at load with *Missing QML.Element class info*
while its `.qmltypes` looks perfect. reflex.qt feeds the blob and the document from the one
annotation, so the two cannot disagree here.

The exporter needs to be told where the compiler ran. ninja compiles from the build
directory with relative paths, so `source_location_of(...).file_name()` records one, and the
binary carries nothing that says what it was relative to. `add_metatypes` passes
`-C <build dir>` for that; a hand-run exporter must pass it too, from any working directory:

```console
$ ./build/qt/reflex-qt-clock-export - -I qt/examples
cannot resolve ../qt/examples/clock/types.hpp: the compiler recorded a relative path,
pass -C <the directory the compiler ran in>
$ ./build/qt/reflex-qt-clock-export - -C build -I qt/examples   # writes the document
```

It refuses to guess rather than write a spelling nothing can include, and a path that
resolves to no file is an error on the same grounds.

### `inputFile`

`qmltyperegistrar` writes `#if __has_include(<inputFile>)` into the registration it
generates, so the path has to resolve as an angled include on the line that compiles that
file. With no root matching, the spelling is the recorded path completed with `compile_dir`
and canonicalized, so an absolute path off the machine that built it. Name the include
directories the consumer will pass to get the short, relocatable spelling instead:

```cpp
reflex::qt::moc::write_metatypes<app_types>(
    argv[1], {.include_roots = {"include"}, .compile_dir = "/path/the/compiler/ran/in"});
// /src/app/include/app/thing.hpp  ->  app/thing.hpp
```

`compile_dir` is what `-C` fills in `export_main`. It can be left empty only where the
compiler recorded absolute paths.

### What the document says

The fields are moc's schema, not reflex's, and the values come from the same reflections the
`QMetaObject` is built from rather than from a readback of it. So a property carries the
real names of its `getter` and `setter` where moc carries `READ` and `WRITE`, a property
with neither carries `member` the way moc's `MEMBER` does, a slot and an invocable carry
their parameter names, and `constant`, `final` and `required` come from the `prop{}`
annotation. An absent field is left out rather than written as `null`, which is what moc
does and what `qmltyperegistrar` reads.

`qt/tests/moc-cross-check.py` is the proof: it runs real moc on `qt/tests/moc-mirror.hpp`
and the exporter on the equivalent reflex classes, normalizes both and diffs them, then runs
`qmltyperegistrar` on each document and diffs the two `.qmltypes`. The pair covers an
object, a QML singleton, a value-type gadget, a class with const members, a class deriving
another reflex.qt class, one declaring its own flags and a protected slot, one under
`naming::qt_style`, a struct published by `make_gadget` and one by `qt::publish`, one with
unpublished enumerations, and one with the type names moc normalizes, and both diffs are
empty once the signal parameter names below are dropped from each side. `pcons test` runs it
as `qt.moc-cross-check` and skips it where Qt's tools are not installed.

---

## Differences from moc

Eight, all understood. Five are observable through the `QMetaObject` API: the enumeration
descriptors, the signal parameter names, a type spelled through an alias, a function type
and a `T&` parameter. The other three show up in the metatypes document or nowhere.

- **String table order.** moc orders the string table by first use, this orders it by kind.
  Both tables hold the same strings and every reference into them is an index, so nothing
  reads differently.
- **`EnumOrFlag` on a property of a custom class type.** moc sets it on every property
  whose type it cannot resolve, because it cannot tell an enumeration from a struct.
  Reflection can, so the flag is set only for an actual enumeration. `isEnumType()` reads
  `false` on both sides.
- **One descriptor per public nested enumeration.** moc publishes what `Q_ENUM` and
  `Q_FLAG` mark, whatever the access. This publishes every public nested enumeration and
  every public `QFlags` alias over one, minus `qt::skip` and plus `qt::publish`, so a
  class with a flag alias gets one more descriptor than moc emits for the same shape, and
  `QMetaObject::enumeratorCount()` reads the difference. moc can emit the same pair:
  `Q_DECLARE_FLAGS(Options, Option)` plus `Q_ENUM(Option)` plus `Q_FLAG(Options)` gets it
  there, measured. Only the alias spelling loses it - `Q_ENUM(E)` and `Q_FLAG(QFlags<E>)`
  over a `using` alias yields a single descriptor and drops the flag entry.
- **Signal parameter names.** Empty on a `signal` member, where moc has them. A generated
  notify signal names its argument after the property. See
  [Not supported yet](#not-supported-yet).
- **The spelling of a type in the metatypes document.** moc echoes a property's or a
  parameter's type as the author wrote it, so `Q_PROPERTY(Mode mode ...)` reads
  `"type": "Mode"` and `Q_PROPERTY(mirror::Mode mode ...)` reads `"type": "mirror::Mode"`.
  Reflection cannot see the spelling, so the document always carries the qualified name.
  `qmltyperegistrar` resolves either, and the blob is unaffected: it spells a nested
  enumeration unqualified on both sides. `qt/tests/moc-cross-check.py` drops the
  qualification explicitly rather than letting the mirror hide the difference.
- **An alias inside a type name.** Other names are normalized as moc's are: `const char*`,
  `QList<uint>` for `QList<unsigned int>`, `QMap<QString,const QObject*>`. moc also echoes
  an alias as written, and reflection sees the type behind it. `qreal*` reads `double*`,
  `std::size_t` reads `ulong`, `QList<qint64>` reads `QList<qlonglong>`, `std::string`
  reads `std::__cxx11::basic_string<char>`, and an enumeration of the class keeps its
  scope inside a template, `QList<styled::Mode>`. Qt's own `QFlags` aliases are found
  again, so `QList<Qt::Alignment>` matches. A type in an inline namespace keeps that
  namespace. This matters to a string-based `connect` only: spell the type in `SIGNAL()`
  and `SLOT()` the way `methodSignature()` answers it, or connect by pointer.
- **A function type inside a type name.** Reflex writes `std::function<int(uint)>` and
  `std::function<void(const QString&)>`, which is what `QMetaType::name()` answers. moc
  and `QMetaObject::normalizedSignature()` keep `unsigned int` between the parentheses,
  and move a `const` out of them, `std::function<const void(QString&)>`. `SIGNAL()` and
  `SLOT()` go through that normalization, so a string-based `connect` on such a signature
  finds nothing. A function pointer parameter is found only when the string spells it
  exactly as `methodSignature()` does.
  Connect by pointer.
- **A `T&` parameter is published as `T`.** moc publishes `void bump(int&)` as
  `bump(int&)`, which QML cannot call, a queued connection cannot deliver and
  `SIGNAL(s(int))` does not match. Here all three work. What the slot writes through the
  reference reaches the caller only in a direct call or a direct `invokeMethod`. A `T&&`
  parameter is a compile error in a slot, an invocable or a signal: a metacall has no
  rvalue to pass, and moc's output for one does not compile either.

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

Narrow only. A `wchar_t` specialization would transcode UTF-16 into a unit that is 4 bytes
on Linux and 2 on Windows, so `std::format(L"{}", s)` is an error where it is written
rather than platform-dependent output.

### `describe` and `dump`

`reflex/qt/debug.hpp` renders a metaobject's class infos, methods, properties and enums.
The walk is a runtime one over `QMetaObject`, so it reads a reflex class and a real moc'ed
one the same way. It is deliberately not in `reflex/qt.hpp`, so including the module does
not drag `<print>` into every translation unit.

```cpp
#include <reflex/qt/debug.hpp>

const std::string text = qt::describe<counter>();
// class counter
//   signal      valueChanged(int)
//   slot        bump()
//   property    value : int

qt::dump(some_qobject);   // the same text, to stdout
```

---

## Building

`reflex.qt` is a header-only pcons target that carries its Qt dependency, so a consumer
links it and nothing else.

```python
from reflex_build.qt import use_qt

qt  = use_qt(project, env, ["Core", "Widgets"])
app = project.QtProgram("app", env, sources=["main.cpp"], link=[qt.Widgets])
app.link(project.get_target("reflex.qt"))
```

`use_qt` returns what `find_qt` returns, `None` included, and it defaults to
`required=False`. When Qt is absent `qt/pcons-build.py` gets that `None` and skips the
module, leaving the rest of the build green.

pcons scans for `Q_OBJECT`, `Q_GADGET` and `Q_NAMESPACE` to decide what needs moc. A
reflex.qt class carries none of them, so the scan finds nothing and no moc edge is emitted.
`automoc=False` is not needed.

Call `use_qt` rather than `find_qt`: two flags are load-bearing on this toolchain and
`reflex_build/qt.py` applies them there, so a build that reaches `find_qt` directly gets
neither. Qt's include directories move to `system_include_dirs`, because Qt 6.11 headers
trip `-Wsfinae-incomplete` on GCC 16 and `-Werror` makes that fatal. The Qt modules get
`-fPIC`, because this Qt is built `-reduce-relocations` and linking without it fails with a
copy relocation against `QByteArray::_empty`.

The examples under `qt/examples/` build with `pcons REFLEX_BUILD_PROGRAMS=true` and run
with

```console
$ pcons run qt-example widgets
$ pcons run qt-example clock
```

Both open a window. `widgets` is a `QWidget` counter, `clock` is a QML module: a ticking
clock, a `span` value type, a `Settings` singleton and a `Palette` enumeration, all
published from reflection and driven from `Main.qml`.

`reflex-qt-clock --check` loads `Check.qml` instead, a headless root that exercises every
published shape and quits. `qt/examples/qml-check.py` runs that offscreen, checks it exits
0, prints its summary line and writes nothing to stderr, then lints both QML files against
the `.qmltypes` the build generated:

```console
$ python3 qt/examples/qml-check.py build
```

---

## Qt version

Qt **6.10.x**, **6.11.x** and **6.12.x**. `detail/version.hpp` asserts the window:

```
static assertion failed: reflex.qt reproduces moc's private metaobject layout and is
only tested against Qt 6.10.x to 6.12.x; configure with
REFLEX_QT_ALLOW_UNTESTED_QT=true to try anyway
```

All three are measured, not assumed: the suite and `qt.moc-cross-check` have run green on
6.12.1 and 6.11.1 against the host's moc and on 6.10.2 against the CI image's. The versions
differ in one place, and only in the metatypes document: moc gained a property's `override`
and `virtual` keys in 6.11, so `reflex.qt` writes them from there on and leaves them out on
6.10.
`qmltyperegistrar` reads neither, and the `.qmltypes` generated from the two documents are
identical.

The pin is not caution. `reflex.qt` fills `QtMocHelpers::UintData`, `FunctionData`,
`PropertyData`, `EnumData` and `StringRefStorage` and specializes
`QtPrivate::HasQ_OBJECT_Macro`, `QtPrivate::FunctionPointer`, `QtPrivate::IsGadgetHelper`
and `QMetaTypeId`. Those are Qt's own internals with no compatibility promise, and the
metaobject data layout has changed between Qt minor releases before. `qtmochelpers.h` and
`qtmocconstants.h` are public headers in 6.11.1, so no `private_headers=` is needed, but
the layout they describe is still unstable.

`pcons REFLEX_QT_ALLOW_UNTESTED_QT=true` turns the assertion off, through `reflex_build`'s
`get_var` like the other build options. Widen the window in the header only after actually
building and running the suite against another Qt, as 6.10 and 6.12 were.

---

## Not supported yet

**The QML macros that declare a type rather than a class info.** `QML_ATTACHED`,
`QML_EXTENDED`, `QML_FOREIGN` and `QML_SEQUENTIAL_CONTAINER` each declare a nested typedef
and a marker member function that Qt reads back off the class; `QML_INTERFACE` declares a
nested enumeration and a marker instead, the same shape `QML_SINGLETON` has. `qt::qml`
covers the singleton and uncreatable pair; the rest would each need another `QQmlPrivate`
specialization in `reflex/qt/qml.hpp`. The class infos are reachable through
`qt::classinfo` meanwhile, which is enough for the `.qmltypes` and not enough for the
engine.

**A QML import path on disk.** A pcons QML module lives in the binary's resources, so
`qmllint` and `qmlls` need a directory tree with a `qmldir` in it.
`qt/examples/qml-check.py` stages one in a temporary directory for the lint run, and
nothing writes a `.qmlls.ini`.

**C++ modules.** Qt and C++ named modules do not work together on this toolchain, so
`reflex.qt` ships as headers rather than as a `.cppm`, alone among the reflex modules. Its
headers include `reflex/meta.hpp`, `reflex/constant.hpp` and friends rather than importing
them. `reflex.core` and `serde` expose usable headers alongside their module interfaces, so
nothing is missing.

**Constructors.** `qt_constructors` is empty, so `QMetaObject::newInstance` finds nothing
and no constructor is published. QML instantiates a registered type through C++ rather than
through the metaobject, so this costs nothing there, but `QML_CONSTRUCTIBLE_VALUE` and
`QML_STRUCTURED_VALUE` build a value type from its published constructors and cannot work
without them.

**Computed properties.** A property is a data member. A property backed only by accessors,
with no storage, is not expressible: a getter and a setter are optional decorations on a
member, not a substitute for one.

**Signal parameter names.** `QMetaMethod::parameterNames()` returns empty strings for a
`signal` member. A `signal<int, qt::defaulted<int>>` carries types and not names, which is a
permanent consequence of declaring a signal as a data member. Slot and invocable parameter
names are emitted and match moc. This is cosmetic for `connect` and `invokeMethod` and
shows only in tooling.

**Disconnecting by naming a target signal or a target property.** Both connect,
`connect(&a, &A::sig, &b, &B::sig)` delivers, but the matching `disconnect` overload
returns `false` and disconnects nothing. Qt compares the stored slot object against a
member function pointer, and a reflex signal or property is a data member. Keep the
`QMetaObject::Connection` and disconnect that instead.

```cpp
const auto chain = QObject::connect(&sender, &emitter::pair, &receiver, &emitter::pair);
QObject::disconnect(&sender, &emitter::pair, &receiver, &emitter::pair);  // false
QObject::disconnect(chain);                                              // true
```

**A gadget inheriting a gadget.** `struct derived : qt::gadget<derived>, base_g` makes
`staticMetaObject` ambiguous between the two bases and does not compile, and
`struct derived : base_g`, the only other spelling, never instantiates `gadget<derived>`: it
inherits `base_g`'s metaobject whole, so `derived::staticMetaObject` is `base_g`'s, down to
its `className()`, and the properties `derived` declares are invisible to Qt. Nothing
diagnoses it, because no reflex code runs for a class that does not name the CRTP base. Its
metatype is still its own, so `QVariant` does not confuse the two. An object inherits
properly through `qt::object<derived, base>`; a gadget has no equivalent.

**`QProperty` bindings.** `BindableProperty` is answered the way moc answers it for a
non-bindable property. Nothing is `QBindable`.

**Anything but Linux and GCC 16.2.1.** The module is written against a compiler with
working C++26 reflection and has been built and run nowhere else.

---

> See [tests](tests) for more examples, [examples/widgets](examples/widgets) for a working
> application, and [examples/clock](examples/clock) for a QML module.
