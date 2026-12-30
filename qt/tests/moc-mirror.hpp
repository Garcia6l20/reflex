#pragma once

#include "moc-shapes.hpp"

#include <QtCore/qlist.h>
#include <QtCore/qmap.h>
#include <QtCore/qnamespace.h>
#include <QtCore/qobject.h>
#include <QtCore/qstring.h>
#include <QtQmlIntegration/qqmlintegration.h>

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <tuple>
#include <utility>
#include <vector>

/** @file
 *
 * The moc side of the metatypes cross-check: hand-written `Q_OBJECT` classes
 * whose members match `twin` and `twin_qml` in `moc-pair.hpp` one for one, in
 * the same order.
 * `moc --output-json` on this header and `write_metatypes` on `twin` must
 * produce the same document; `moc-cross-check.py` diffs them.
 *
 * moc never runs on it in the build. `test-moc-json.cpp` includes it so a change
 * to `twin` cannot leave the mirror behind as invalid C++.
 */
class mirror : public QObject
{
  Q_OBJECT
  QML_ELEMENT
  Q_CLASSINFO("author", "reflex")

  Q_PROPERTY(int count READ getCount WRITE setCount NOTIFY countChanged)
  Q_PROPERTY(int extra MEMBER extra NOTIFY extraChanged)
  Q_PROPERTY(QString title READ getTitle CONSTANT)
  Q_PROPERTY(Mode mode MEMBER mode NOTIFY modeChanged FINAL REQUIRED)
  Q_PROPERTY(int fixed MEMBER fixed CONSTANT)
  Q_PROPERTY(Qt::Alignment align MEMBER align NOTIFY alignChanged)

public:
  enum Mode
  {
    Fast,
    Slow
  };
  Q_ENUM(Mode)

  enum class Level : unsigned char
  {
    Low,
    High
  };
  Q_ENUM(Level)

  int getCount() const
  {
    return count_;
  }

  void setCount(int value)
  {
    count_ = value;
  }

  QString getTitle() const
  {
    return {};
  }

  Q_INVOKABLE QString caption(int width) const
  {
    return QString::number(width);
  }

  Q_INVOKABLE void reset()
  {
    count_ = 0;
  }

  int  extra = 0;
  Mode mode  = Fast;
  int  fixed = 7;

  Qt::Alignment align = Qt::AlignLeft;

Q_SIGNALS:
  void bumped(int);
  void nudged(int);
  void countChanged(int);
  void extraChanged(int);
  void modeChanged(Mode);
  void alignChanged(Qt::Alignment);

public Q_SLOTS:
  void increment(int by)
  {
    count_ += by;
  }

private Q_SLOTS:
  void hidden()
  {
  }

private:
  int count_ = 0;
};

/** @brief the QML macros, as one class, mirroring `twin_qml`
 *
 * Every `QML_*` macro moc turns into a class info and nothing else, which is
 * what one `qt::qml{}` annotation stands for on the reflex side.
 */
class mirror_qml : public QObject
{
  Q_OBJECT
  QML_NAMED_ELEMENT(Gauge)
  QML_SINGLETON
  QML_UNCREATABLE("ask the factory")
  QML_ADDED_IN_VERSION(1, 2)
  QML_REMOVED_IN_VERSION(2, 0)

  Q_PROPERTY(int level MEMBER level NOTIFY levelChanged)

public:
  int level = 0;

Q_SIGNALS:
  void levelChanged(int);
};

/** @brief the gadget half of the pair, mirroring `twin_gadget`
 *
 * A `Q_GADGET` has no signals, so no property here can carry `NOTIFY`: moc
 * rejects that outright. It is the shape the metatypes document used to invent
 * a notify signal for.
 */
class mirror_gadget
{
  Q_GADGET
  QML_VALUE_TYPE(span)
  QML_STRUCTURED_VALUE

  Q_PROPERTY(int length MEMBER length)
  Q_PROPERTY(unsigned int span_uint MEMBER span_uint)
  Q_PROPERTY(short span_short MEMBER span_short)
  Q_PROPERTY(unsigned short span_ushort MEMBER span_ushort)
  Q_PROPERTY(unsigned char span_uchar MEMBER span_uchar)
  Q_PROPERTY(signed char span_schar MEMBER span_schar)
  Q_PROPERTY(long span_long MEMBER span_long)
  Q_PROPERTY(unsigned long span_ulong MEMBER span_ulong)
  Q_PROPERTY(long long span_llong MEMBER span_llong)
  Q_PROPERTY(unsigned long long span_ullong MEMBER span_ullong)

public:
  Q_INVOKABLE int doubled() const
  {
    return length * 2;
  }

  int                length      = 0;
  unsigned int       span_uint   = 0;
  short              span_short  = 0;
  unsigned short     span_ushort = 0;
  unsigned char      span_uchar  = 0;
  signed char        span_schar  = 0;
  long               span_long   = 0;
  unsigned long      span_ulong  = 0;
  long long          span_llong  = 0;
  unsigned long long span_ullong = 0;

public Q_SLOTS:
  void stretch(int by = 1)
  {
    length += by;
  }
};

/** @brief a gadget extending a gadget, mirroring `twin_solid` */
class mirror_solid : public mirror_gadget
{
  Q_GADGET
  QML_VALUE_TYPE(solid)
  QML_STRUCTURED_VALUE

  Q_PROPERTY(int height MEMBER height)

public:
  Q_INVOKABLE int volume() const
  {
    return height * length;
  }

  int height = 0;
};

/** @brief the base of the inheritance chain, mirroring `twin_base` */
class mirror_base : public QObject
{
  Q_OBJECT

  Q_PROPERTY(int level MEMBER level NOTIFY levelChanged)

public:
  int level = 0;

Q_SIGNALS:
  void levelChanged(int);

public Q_SLOTS:
  void climb()
  {
    ++level;
  }
};

/** @brief a class deriving another metaobject class, mirroring `twin_derived` */
class mirror_derived : public mirror_base
{
  Q_OBJECT

  Q_PROPERTY(int depth MEMBER depth NOTIFY depthChanged)

public:
  int depth = 0;

Q_SIGNALS:
  void depthChanged(int);

public Q_SLOTS:
  void dive()
  {
    ++depth;
  }
};

/** @brief a class declaring its own flags and a protected slot
 *
 * Mirrors `twin_flags`. `Q_DECLARE_FLAGS` is what reflex.qt sees as a plain
 * `QFlags` alias next to the enumeration.
 *
 * Both `Q_ENUM(Option)` and `Q_FLAG(Options)` are written because reflex.qt
 * publishes every nested enumeration and every `QFlags` alias over one, and has
 * no spelling for publishing the flags alone. `Q_FLAG` by itself describes one
 * enumeration named `Options` with `"alias": "Option"`; the pair describes two,
 * the plain one first.
 *
 * The property type is spelled `mirror_flags::Options` rather than `Options`
 * because moc 6.11.1 generates `assignFlags<Options>(_v, _t->())` - the member
 * name dropped, which does not compile - for a `MEMBER` property typed with the
 * class's own unqualified `QFlags` alias. The qualified spelling takes the
 * ordinary member path and the metatypes document is the same either way.
 *
 * `optionsChanged` repeats the qualified spelling. moc 6.12.1 compares the two
 * as text and emits the signal without its argument when they differ.
 */
class mirror_flags : public QObject
{
  Q_OBJECT

  Q_PROPERTY(mirror_flags::Options options MEMBER options NOTIFY optionsChanged)

public:
  enum Option
  {
    NoOption = 0x0,
    First    = 0x1,
    Second   = 0x2
  };
  Q_DECLARE_FLAGS(Options, Option)
  Q_ENUM(Option)
  Q_FLAG(Options)

  Options options;

Q_SIGNALS:
  void optionsChanged(mirror_flags::Options);

protected Q_SLOTS:
  void guarded()
  {
    options = {};
  }
};

/** @brief the accessors `naming::qt_style` finds by convention, mirroring `twin_styled` */
class mirror_styled : public QObject
{
  Q_OBJECT

  Q_PROPERTY(int weight READ getWeight WRITE setWeight NOTIFY weightChanged)

public:
  int getWeight() const
  {
    return weight;
  }

  void setWeight(int value)
  {
    weight = value;
  }

  int weight = 0;

Q_SIGNALS:
  void weightChanged(int);
};

/** @brief the QML value type an adopted struct produces, mirroring `twin_adopted` */
class mirror_adopted
{
  Q_GADGET
  QML_VALUE_TYPE(vec)
  QML_STRUCTURED_VALUE

  Q_PROPERTY(int dx MEMBER dx)
  Q_PROPERTY(int dy MEMBER dy)

public:
  Q_INVOKABLE int norm2() const
  {
    return dx * dx + dy * dy;
  }

  int dx = 0;
  int dy = 0;
};

/** @brief the QML value type an annotated struct produces, mirroring `twin_published` */
class mirror_published
{
  Q_GADGET
  QML_VALUE_TYPE(extent)
  QML_STRUCTURED_VALUE

  Q_PROPERTY(int width MEMBER width)

public:
  Q_INVOKABLE int area() const
  {
    return width * width;
  }

  int width = 0;
};

/** @brief a published struct extending another, mirroring `twin_lid` */
class mirror_lid : public mirror_published
{
  Q_GADGET
  QML_VALUE_TYPE(lid)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(int height MEMBER height)

public:
  int height = 0;
};

/** @brief a published struct extending a gadget, mirroring `twin_sheet` */
class mirror_sheet : public mirror_gadget
{
  Q_GADGET
  QML_VALUE_TYPE(sheet)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(int height MEMBER height)

public:
  int height = 0;
};

/** @brief a third-party struct over a moc gadget, with no macro of its own */
struct mirror_bare : mirror_gadget
{
  int unseen = 3;
};

/** @brief moc's link through @ref mirror_bare, mirroring `twin_over_bare` */
class mirror_over_bare : public mirror_bare
{
  Q_GADGET
  QML_VALUE_TYPE(overBare)
  Q_PROPERTY(int height MEMBER height)

public:
  int height = 2;
};

/** @brief a gadget extending a published struct, mirroring `twin_crate` */
class mirror_crate : public mirror_published
{
  Q_GADGET
  QML_VALUE_TYPE(crate)
  QML_STRUCTURED_VALUE

  Q_PROPERTY(int depth MEMBER depth)

public:
  int depth = 0;
};

/** @brief enumerations with and without `Q_ENUM`, mirroring `twin_policy`
 *
 * `mirror_policy::Bits` is qualified for the reason `mirror_flags` gives.
 */
class mirror_policy : public QObject
{
  Q_OBJECT

  Q_PROPERTY(State state MEMBER state NOTIFY stateChanged)
  Q_PROPERTY(mirror_policy::Bits bits MEMBER bits NOTIFY bitsChanged)

public:
  enum class Cache
  {
    Cold,
    Warm
  };

private:
  enum class State
  {
    Idle,
    Busy
  };

  enum class Speed
  {
    Fast,
    Slow
  };
  Q_ENUM(Speed)

  enum Bit
  {
    NoBit = 0x0,
    One   = 0x1
  };
  Q_DECLARE_FLAGS(Bits, Bit)

  State state = State::Idle;
  Bits  bits;

Q_SIGNALS:
  void stateChanged(State);
  void bitsChanged(mirror_policy::Bits);

private Q_SLOTS:
  void take(Cache cache, State next, Speed speed, Bits mask)
  {
    state = cache == Cache::Cold and speed == Speed::Fast ? next : State::Idle;
    bits  = mask;
  }
};

/** @brief const data members, mirroring `twin_const`
 *
 * moc strips the `const` off the published type, and needs `CONSTANT` spelled:
 * without it the generated write assigns to a const member.
 */
class mirror_const : public QObject
{
  Q_OBJECT

  Q_PROPERTY(const int bare MEMBER bare CONSTANT)
  Q_PROPERTY(const QString spelled MEMBER spelled CONSTANT)

public:
  const int     bare    = 3;
  const QString spelled = QStringLiteral("fixed");
};

/** @brief type names moc normalizes, mirroring `twin_spelling`
 *
 * No alias is spelled here except the ones Qt's static type table names: moc
 * echoes an alias and reflection sees the type behind it.
 */
class mirror_spelling : public QObject
{
  Q_OBJECT

  Q_PROPERTY(QList<unsigned int> counts MEMBER counts)
  Q_PROPERTY(const QObject* target MEMBER target)

public:
  Q_INVOKABLE QList<unsigned int> list() const
  {
    return counts;
  }

  Q_INVOKABLE const QObject* object() const
  {
    return target;
  }

  QList<unsigned int> counts;
  const QObject*      target = nullptr;

Q_SIGNALS:
  void spelled(QList<unsigned int>, const QObject*);

public Q_SLOTS:
  void text(const char*)
  {
  }

  void watch(const QObject*)
  {
  }

  void numbers(QList<unsigned int>)
  {
  }

  void wide(QList<unsigned long long>)
  {
  }

  void index(QMap<QString, const QObject*>)
  {
  }

  void precise(long double)
  {
  }

  void buffers(QList<const uchar*>)
  {
  }

  void longs(QList<unsigned long>)
  {
  }

  void offsets(QList<long long>)
  {
  }

  void table(const char* const*)
  {
  }

  void words(char* const*)
  {
  }

  void nested(QList<QList<unsigned int>>)
  {
  }

  void vector(std::vector<int>)
  {
  }

  void map(std::map<int, unsigned int>)
  {
  }

  void array(std::array<unsigned int, 3>)
  {
  }

  void callback(std::function<void(int)>)
  {
  }

  void reader(std::function<const char*(QObject*)>)
  {
  }

  void pair(std::pair<const QObject*, unsigned short>)
  {
  }

  void total(unsigned long long*)
  {
  }

  void raw(const unsigned int*)
  {
  }

  void precisions(QList<long double>)
  {
  }

  void shared(std::shared_ptr<const QObject>)
  {
  }

  void none(std::tuple<>)
  {
  }

  void device(volatile int*)
  {
  }

  void opaque(const void*)
  {
  }

  void aligned(QList<Qt::Alignment>)
  {
  }

  void scopedEnum(shape_box<unsigned int>::mode)
  {
  }

  void scopedFlags(shape_box<unsigned int>::bits)
  {
  }

  void scopedClass(const shape_box<unsigned int>::part*)
  {
  }

  void scopedList(QList<shape_box<unsigned int>::mode>)
  {
  }

  void ofTemplate(shape_of<QList>)
  {
  }

  void constant(const QList<unsigned int>&)
  {
  }
};

/** @brief a signal carrying the value and one shared by two properties, mirroring `twin_notifier` */
class mirror_notifier : public QObject
{
  Q_OBJECT

  Q_PROPERTY(int value MEMBER value NOTIFY valueChanged)
  Q_PROPERTY(int width MEMBER width NOTIFY sizeChanged)
  Q_PROPERTY(int height MEMBER height NOTIFY sizeChanged)
  Q_PROPERTY(int plain MEMBER plain NOTIFY plainChanged)

public:
  int value  = 0;
  int width  = 0;
  int height = 0;
  int plain  = 0;

Q_SIGNALS:
  void valueChanged(int);
  void sizeChanged();
  void plainChanged(int);
};

/** @brief properties with `RESET`, mirroring `twin_reset` */
class mirror_reset : public QObject
{
  Q_OBJECT

  Q_PROPERTY(int level READ getLevel WRITE setLevel RESET resetLevel NOTIFY levelChanged)
  Q_PROPERTY(int count READ getCount RESET clearCount NOTIFY countChanged)

public:
  int getLevel() const
  {
    return level;
  }

  void setLevel(int value)
  {
    level = value;
  }

  void resetLevel()
  {
    level = 0;
  }

  int getCount() const
  {
    return count;
  }

  void clearCount()
  {
    count = 0;
  }

  int level = 0;
  int count = 0;

Q_SIGNALS:
  void levelChanged(int);
  void countChanged(int);
};

/** @brief properties whose name is not the member's, mirroring `twin_named` */
class mirror_named : public QObject
{
  Q_OBJECT

  Q_PROPERTY(int speed MEMBER m_speed NOTIFY speedChanged)
  Q_PROPERTY(int gear READ gear WRITE setGear NOTIFY gearChanged)

public:
  int gear() const
  {
    return m_gear;
  }

  void setGear(int value)
  {
    m_gear = value;
  }

  int m_speed = 0;
  int m_gear  = 0;

Q_SIGNALS:
  void speedChanged(int);
  void gearChanged(int);
};

/** @brief properties read through a function, mirroring `twin_computed` */
class mirror_computed : public QObject
{
  Q_OBJECT

  Q_PROPERTY(int sides READ sides CONSTANT)
  Q_PROPERTY(int area READ area WRITE setArea RESET resetArea NOTIFY areaChanged)
  Q_PROPERTY(QString label READ getLabel NOTIFY relabelled)
  Q_PROPERTY(int edge MEMBER edge NOTIFY edgeChanged)
  Q_PROPERTY(int perimeter READ perimeter NOTIFY perimeterChanged)

public:
  int sides() const
  {
    return 4;
  }

  int area() const
  {
    return width * width;
  }

  void setArea(int value)
  {
    width = value;
  }

  void resetArea()
  {
    width = 0;
  }

  QString getLabel() const
  {
    return {};
  }

  int perimeter() const
  {
    return 4 * edge;
  }

  int width = 1;
  int edge  = 0;

Q_SIGNALS:
  void relabelled();
  void areaChanged(int);
  void edgeChanged(int);
  void perimeterChanged(int);
};

/** @brief the same on a gadget, mirroring `twin_computed_gadget` */
class mirror_computed_gadget
{
  Q_GADGET
  Q_PROPERTY(int area READ area)

public:
  int area() const
  {
    return 1;
  }
};

/** @brief overridable properties, mirroring `twin_overridable`
 *
 * moc writes the two keywords from 6.11 on and refuses them before.
 */
#if QT_VERSION >= QT_VERSION_CHECK(6, 11, 0)
#define MIRROR_VIRTUAL VIRTUAL
#define MIRROR_OVERRIDE OVERRIDE
#else
#define MIRROR_VIRTUAL
#define MIRROR_OVERRIDE
#endif
class mirror_overridable : public QObject
{
  Q_OBJECT
  Q_PROPERTY(int area READ area CONSTANT MIRROR_VIRTUAL)
  Q_PROPERTY(int sides READ sides CONSTANT MIRROR_VIRTUAL)
  Q_PROPERTY(int fixed READ fixed CONSTANT FINAL)

public:
  virtual int area() const
  {
    return 1;
  }
  virtual int sides() const
  {
    return 1;
  }
  virtual int fixed() const
  {
    return 1;
  }
};

/** @brief a class overriding them, mirroring `twin_overriding` */
class mirror_overriding : public mirror_overridable
{
  Q_OBJECT
  Q_PROPERTY(int area READ area CONSTANT MIRROR_OVERRIDE)
  Q_PROPERTY(int corners READ sides CONSTANT MIRROR_VIRTUAL)

public:
  int area() const override
  {
    return 2;
  }
  int sides() const override
  {
    return 2;
  }
};

/** @brief a namespace with enumerations, mirroring `twin_space` */
namespace mirror_space
{
Q_NAMESPACE
QML_NAMED_ELEMENT(Space)

enum class Kind
{
  Gun,
  Frost = 5
};
Q_ENUM_NS(Kind)

enum Trait : unsigned char
{
  Slow   = 1,
  Splash = 2
};
Q_ENUM_NS(Trait)
Q_DECLARE_FLAGS(Traits, Trait)
Q_FLAG_NS(Traits)
}

/** @brief a class with properties over them, mirroring `twin_spaced` */
class mirror_spaced : public QObject
{
  Q_OBJECT
  Q_PROPERTY(mirror_space::Kind kind MEMBER kind CONSTANT)
  Q_PROPERTY(mirror_space::Traits traits MEMBER traits CONSTANT)

public:
  mirror_space::Kind   kind = mirror_space::Kind::Frost;
  mirror_space::Traits traits;
};
