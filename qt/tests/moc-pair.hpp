#pragma once

#include "moc-shapes.hpp"

#include <reflex/qt.hpp>
#include <reflex/qt/moc/export.hpp>

#include <QtCore/qlist.h>
#include <QtCore/qmap.h>
#include <QtCore/qnamespace.h>
#include <QtCore/qstring.h>

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <tuple>
#include <utility>
#include <vector>

/** @file
 *
 * The reflex.qt side of the metatypes cross-check. `twin` matches `mirror` and
 * `twin_qml` matches `mirror_qml`, member for member and in the same order, at
 * global scope so that the enumeration's qualified name differs from moc's by
 * the class name alone.
 */
namespace mocqt = reflex::qt;

struct [[= mocqt::qml{}]] [[= mocqt::classinfo{"author", "reflex"}]] twin
    : mocqt::object<twin>
{
  friend mocqt::access<twin>;

  enum Mode
  {
    Fast,
    Slow
  };

  enum class Level : unsigned char
  {
    Low,
    High
  };

private:
  [[= mocqt::prop{}]] int count = 0;

public:
  [[= mocqt::prop{}]] int extra = 0;

private:
  [[= mocqt::prop{.constant = true}]] QString title;

public:
  [[= mocqt::prop{.final = true, .required = true}]] Mode mode = Fast;

  [[= mocqt::prop{.constant = true}]] int fixed = 7;

  [[= mocqt::prop{}]] Qt::Alignment align = Qt::AlignLeft;

  signal<int> bumped{this};

private:
  /** @brief a signal declared private, which moc has no spelling for
   *
   * `Q_SIGNALS` is a public access specifier, so `mirror` declares `nudged`
   * public. The pair agrees only while reflex stamps a signal `AccessPublic`
   * whatever section it sits in, which is what the QML engine's property cache
   * reads.
   */
  signal<int> nudged{this};

public:
  [[= mocqt::getter<^^count>]] int getCount() const
  {
    return count;
  }

  [[= mocqt::setter<^^count>]] void setCount(int value)
  {
    count = value;
  }

  [[= mocqt::getter<^^title>]] QString getTitle() const
  {
    return title;
  }

  [[= mocqt::invocable]] QString caption(int width) const
  {
    return QString::number(width);
  }

  [[= mocqt::invocable]] void reset()
  {
    setProperty<^^count>(0);
  }

  [[= mocqt::slot]] void increment(int by)
  {
    setProperty<^^count>(count + by);
  }

private:
  [[= mocqt::slot]] void hidden()
  {
  }
};

/** @brief one `qml` annotation standing for the six macros `mirror_qml` carries */
struct [[= mocqt::qml{.name        = "Gauge",
                      .singleton   = true,
                      .uncreatable = "ask the factory",
                      .added_in    = {1, 2},
                      .removed_in  = {2, 0}}]] twin_qml : mocqt::object<twin_qml>
{
  friend mocqt::access<twin_qml>;

  [[= mocqt::prop{}]] int level = 0;
};

/** @brief the gadget half of the pair, matching `mirror_gadget` */
struct [[= mocqt::qml{.name = "span"}]] twin_gadget : mocqt::gadget<twin_gadget>
{
  [[= mocqt::prop{}]] int length = 0;

  [[= mocqt::prop{}]] unsigned int span_uint = 0;

  [[= mocqt::prop{}]] short span_short = 0;

  [[= mocqt::prop{}]] unsigned short span_ushort = 0;

  [[= mocqt::prop{}]] unsigned char span_uchar = 0;

  [[= mocqt::prop{}]] signed char span_schar = 0;

  [[= mocqt::prop{}]] long span_long = 0;

  [[= mocqt::prop{}]] unsigned long span_ulong = 0;

  [[= mocqt::prop{}]] long long span_llong = 0;

  [[= mocqt::prop{}]] unsigned long long span_ullong = 0;

  [[= mocqt::invocable]] int doubled() const
  {
    return length * 2;
  }

  [[= mocqt::slot]] void stretch(int by = 1)
  {
    length += by;
  }
};

/** @brief a gadget extending a gadget, matching `mirror_solid` */
struct [[= mocqt::qml{.name = "solid"}]] twin_solid : mocqt::gadget<twin_solid, twin_gadget>
{
  [[= mocqt::prop{}]] int height = 0;

  [[= mocqt::invocable]] int volume() const
  {
    return height * length;
  }
};

/** @brief the base of the inheritance chain, matching `mirror_base` */
struct twin_base : mocqt::object<twin_base>
{
  [[= mocqt::prop{}]] int level = 0;

  [[= mocqt::slot]] void climb()
  {
    ++level;
  }
};

/** @brief a class deriving another reflex.qt class, matching `mirror_derived` */
struct twin_derived : mocqt::object<twin_derived, twin_base>
{
  [[= mocqt::prop{}]] int depth = 0;

  [[= mocqt::slot]] void dive()
  {
    ++depth;
  }
};

/** @brief a class declaring its own flags and a protected slot, matching `mirror_flags` */
struct twin_flags : mocqt::object<twin_flags>
{
  friend mocqt::access<twin_flags>;

  enum Option
  {
    NoOption = 0x0,
    First    = 0x1,
    Second   = 0x2
  };

  using Options = QFlags<Option>;

  [[= mocqt::prop{}]] Options options;

protected:
  [[= mocqt::slot]] void guarded()
  {
    options = {};
  }
};

/** @brief accessors found by convention rather than by annotation, matching `mirror_styled` */
struct[[= mocqt::naming::qt_style]] twin_styled : mocqt::object<twin_styled>
{
  friend mocqt::access<twin_styled>;

  [[= mocqt::prop{}]] int weight = 0;

  int getWeight() const
  {
    return weight;
  }

  void setWeight(int value)
  {
    weight = value;
  }

  void onWeightChanged()
  {
    ++notifications;
  }

  int notifications = 0;
};

/** @brief a struct published by `make_gadget` rather than by a base, matching `mirror_adopted` */
struct [[= mocqt::qml{.name = "vec"}]] twin_adopted
{
  [[= mocqt::prop{}]] int dx = 0;
  [[= mocqt::prop{}]] int dy = 0;

  [[= mocqt::invocable]] int norm2() const
  {
    return dx * dx + dy * dy;
  }
};

consteval
{
  mocqt::make_gadget(^^twin_adopted);
}

/** @brief a struct published by annotation, matching `mirror_published` */
struct [[= mocqt::publish]] [[= mocqt::qml{.name = "extent"}]] twin_published
{
  [[= mocqt::prop{}]] int width = 0;

  [[= mocqt::invocable]] int area() const
  {
    return width * width;
  }
};

/** @brief a gadget extending a published struct, matching `mirror_crate` */
struct [[= mocqt::qml{.name = "crate"}]] twin_crate : mocqt::gadget<twin_crate, twin_published>
{
  [[= mocqt::prop{}]] int depth = 0;
};

/** @brief a published struct extending another, matching `mirror_lid` */
struct [[= mocqt::publish]] [[= mocqt::qml{.name = "lid"}]] twin_lid : twin_published
{
  [[= mocqt::prop{}]] int height = 0;
};

/** @brief a published struct extending a gadget, matching `mirror_sheet` */
struct [[= mocqt::publish]] [[= mocqt::qml{.name = "sheet"}]] twin_sheet : twin_gadget
{
  [[= mocqt::prop{}]] int height = 0;
};

/** @brief a struct over a gadget declaring nothing for Qt, matching `mirror_bare` */
struct twin_bare : twin_gadget
{
  int unseen = 3;
};

/** @brief a gadget extending it, matching `mirror_over_bare` */
struct [[= mocqt::qml{.name = "overBare", .structured = false}]] twin_over_bare
    : mocqt::gadget<twin_over_bare, twin_bare>
{
  [[= mocqt::prop{}]] int height = 2;
};

/** @brief enumerations kept out, let in and used unpublished, matching `mirror_policy` */
struct twin_policy : mocqt::object<twin_policy>
{
  friend mocqt::access<twin_policy>;

  enum class [[= mocqt::skip]] Cache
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

  enum class [[= mocqt::publish]] Speed
  {
    Fast,
    Slow
  };

  enum Bit
  {
    NoBit = 0x0,
    One   = 0x1
  };

  using Bits = QFlags<Bit>;

  [[= mocqt::prop{}]] State state = State::Idle;
  [[= mocqt::prop{}]] Bits  bits;

  [[= mocqt::slot]] void take(Cache cache, State next, Speed speed, Bits mask)
  {
    state = cache == Cache::Cold and speed == Speed::Fast ? next : State::Idle;
    bits  = mask;
  }
};

/** @brief const data members, matching `mirror_const` */
struct twin_const : mocqt::object<twin_const>
{
  [[= mocqt::prop{}]] const int                     bare    = 3;
  [[= mocqt::prop{.constant = true}]] const QString spelled = QStringLiteral("fixed");
};

/** @brief type names moc normalizes, matching `mirror_spelling` */
struct twin_spelling : mocqt::object<twin_spelling>
{
  [[= mocqt::prop{.notify = false}]] QList<unsigned int> counts;
  [[= mocqt::prop{.notify = false}]] const QObject*      target = nullptr;

  signal<QList<unsigned int>, const QObject*> spelled{this};

  [[= mocqt::invocable]] QList<unsigned int> list() const
  {
    return counts;
  }

  [[= mocqt::invocable]] const QObject* object() const
  {
    return target;
  }

  [[= mocqt::slot]] void text(const char*)
  {
  }

  [[= mocqt::slot]] void watch(const QObject*)
  {
  }

  [[= mocqt::slot]] void numbers(QList<unsigned int>)
  {
  }

  [[= mocqt::slot]] void wide(QList<unsigned long long>)
  {
  }

  [[= mocqt::slot]] void index(QMap<QString, const QObject*>)
  {
  }

  [[= mocqt::slot]] void precise(long double)
  {
  }

  [[= mocqt::slot]] void buffers(QList<const uchar*>)
  {
  }

  [[= mocqt::slot]] void longs(QList<unsigned long>)
  {
  }

  [[= mocqt::slot]] void offsets(QList<long long>)
  {
  }

  [[= mocqt::slot]] void table(const char* const*)
  {
  }

  [[= mocqt::slot]] void words(char* const*)
  {
  }

  [[= mocqt::slot]] void nested(QList<QList<unsigned int>>)
  {
  }

  [[= mocqt::slot]] void vector(std::vector<int>)
  {
  }

  [[= mocqt::slot]] void map(std::map<int, unsigned int>)
  {
  }

  [[= mocqt::slot]] void array(std::array<unsigned int, 3>)
  {
  }

  [[= mocqt::slot]] void callback(std::function<void(int)>)
  {
  }

  [[= mocqt::slot]] void reader(std::function<const char*(QObject*)>)
  {
  }

  [[= mocqt::slot]] void pair(std::pair<const QObject*, unsigned short>)
  {
  }

  [[= mocqt::slot]] void total(unsigned long long*)
  {
  }

  [[= mocqt::slot]] void raw(const unsigned int*)
  {
  }

  [[= mocqt::slot]] void precisions(QList<long double>)
  {
  }

  [[= mocqt::slot]] void shared(std::shared_ptr<const QObject>)
  {
  }

  [[= mocqt::slot]] void none(std::tuple<>)
  {
  }

  [[= mocqt::slot]] void device(volatile int*)
  {
  }

  [[= mocqt::slot]] void opaque(const void*)
  {
  }

  [[= mocqt::slot]] void aligned(QList<Qt::Alignment>)
  {
  }

  [[= mocqt::slot]] void scopedEnum(shape_box<unsigned int>::mode)
  {
  }

  [[= mocqt::slot]] void scopedFlags(shape_box<unsigned int>::bits)
  {
  }

  [[= mocqt::slot]] void scopedClass(const shape_box<unsigned int>::part*)
  {
  }

  [[= mocqt::slot]] void scopedList(QList<shape_box<unsigned int>::mode>)
  {
  }

  [[= mocqt::slot]] void ofTemplate(shape_of<QList>)
  {
  }

  [[= mocqt::slot]] void constant(const QList<unsigned int>&)
  {
  }
};

/** @brief declared signals notifying the properties, matching `mirror_notifier` */
struct twin_notifier : mocqt::object<twin_notifier>
{
  [[= mocqt::prop{}]] int value  = 0;
  [[= mocqt::prop{}]] int width  = 0;
  [[= mocqt::prop{}]] int height = 0;
  [[= mocqt::prop{}]] int plain  = 0;

  [[= mocqt::notifier<^^value>]] signal<int>                          valueChanged{this};
  [[= mocqt::notifier<^^width>, = mocqt::notifier<^^height>]] signal<> sizeChanged{this};
};

/** @brief properties with a resetter, matching `mirror_reset` */
struct twin_reset : mocqt::object<twin_reset>
{
  [[= mocqt::prop{}]] int               level = 0;
  [[= mocqt::prop{.write = false}]] int count = 0;

  [[= mocqt::getter<^^level>]] int getLevel() const
  {
    return level;
  }

  [[= mocqt::setter<^^level>]] void setLevel(int value)
  {
    level = value;
  }

  [[= mocqt::resetter<^^level>]] void resetLevel()
  {
    level = 0;
  }

  [[= mocqt::getter<^^count>]] int getCount() const
  {
    return count;
  }

  [[= mocqt::resetter<^^count>]] void clearCount()
  {
    count = 0;
  }
};

/** @brief properties published under a name of their own, matching `mirror_named` */
struct twin_named : mocqt::object<twin_named>
{
  [[= mocqt::prop{.name = "speed"}]] int m_speed = 0;
  [[= mocqt::prop{.name = "gear"}]] int  m_gear  = 0;

  [[= mocqt::getter<^^m_gear>]] int gear() const
  {
    return m_gear;
  }

  [[= mocqt::setter<^^m_gear>]] void setGear(int value)
  {
    m_gear = value;
  }
};

/** @brief properties with no member behind them, matching `mirror_computed` */
struct twin_computed : mocqt::object<twin_computed>
{
  [[= mocqt::prop{.constant = true}]] int sides() const
  {
    return 4;
  }

  [[= mocqt::prop{}]] int area() const
  {
    return width * width;
  }
  [[= mocqt::setter<^^area>]] void setArea(int value)
  {
    width = value;
  }
  [[= mocqt::resetter<^^area>]] void resetArea()
  {
    width = 0;
  }

  [[= mocqt::prop{.name = "label"}]] QString getLabel() const
  {
    return {};
  }
  [[= mocqt::notifier<^^getLabel>]] signal<> relabelled{this};

  [[= mocqt::prop{}]] int edge = 0;
  [[= mocqt::prop{}, = mocqt::depends<^^edge>]] int perimeter() const
  {
    return 4 * edge;
  }

  int width = 1;
};

/** @brief the same on a gadget, matching `mirror_computed_gadget` */
struct twin_computed_gadget : mocqt::gadget<twin_computed_gadget>
{
  [[= mocqt::prop{}]] int area() const
  {
    return 1;
  }
};

/** @brief overridable properties, matching `mirror_overridable` */
struct twin_overridable : mocqt::object<twin_overridable>
{
  [[= mocqt::prop{.constant = true}]] virtual int area() const
  {
    return 1;
  }
  [[= mocqt::prop{.constant = true}]] virtual int sides() const
  {
    return 1;
  }
  [[= mocqt::prop{.constant = true, .final = true}]] virtual int fixed() const
  {
    return 1;
  }
};

/** @brief a class overriding them, matching `mirror_overriding` */
struct twin_overriding : mocqt::object<twin_overriding, twin_overridable>
{
  [[= mocqt::prop{.constant = true}]] int area() const override
  {
    return 2;
  }
  [[= mocqt::prop{.constant = true, .name = "corners"}]] int sides() const override
  {
    return 2;
  }
};

/** @brief a published namespace, matching `mirror_space` */
namespace [[= mocqt::publish, = mocqt::qml{.name = "Space"}]] twin_space
{
enum class Kind
{
  Gun,
  Frost = 5
};
enum Trait : unsigned char
{
  Slow   = 1,
  Splash = 2
};
using Traits = QFlags<Trait>;
}

/** @brief a class with properties over its enumerations, matching `mirror_spaced` */
struct twin_spaced : mocqt::object<twin_spaced>
{
  [[= mocqt::prop{.constant = true}]] twin_space::Kind   kind = twin_space::Kind::Frost;
  [[= mocqt::prop{.constant = true}]] twin_space::Traits traits;
};
