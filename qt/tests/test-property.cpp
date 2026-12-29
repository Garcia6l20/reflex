#include <doctest/doctest.h>

#include <reflex/const_check.hpp>
#include <reflex/qt.hpp>

#include <sys/wait.h>
#include <unistd.h>

#include <QtCore/QMetaMethod>
#include <QtCore/QMetaProperty>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QStringView>
#include <QtCore/QVariant>

#include <memory>
#include <span>
#include <string>
#include <cmath>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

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

struct constant_only : reflex::qt::object<constant_only>
{
  [[= prop{.constant = true}]] int fixed = 3;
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

struct[[= reflex::qt::naming::qt_style]] overloaded : reflex::qt::object<overloaded>
{
  [[= prop{}]] int     first  = 0;
  [[= prop{}]] int     second = 0;
  [[= prop{}]] QString name;
  [[= prop{}]] QString flagged;
  [[= prop{}]] QString viewed;
  [[= prop{}]] double  ratio                      = 0;
  [[= prop{.notify = false}]] int         silent  = 0;
  [[= prop{}]] int                        counted = 0;

  void setFirst(QString const& text)
  {
    first = text.toInt();
  }

  void setFirst(int value)
  {
    first = value + 1;
  }

  long getSecond() const
  {
    return -1;
  }

  int getSecond()
  {
    return second;
  }

  void setSecond(long)
  {
    second = -1;
  }

  void setSecond(int value)
  {
    second = value + 1;
  }

  void setSecond(QString const& text)
  {
    second = text.toInt();
  }

  QString& getName()
  {
    ++mutable_reads;
    return name;
  }

  QString const& getName() const
  {
    return name;
  }

  void setName(QString&& value)
  {
    ++moves;
    name = std::move(value);
  }

  void setName(QString const& value)
  {
    name = value;
  }

  void setFlagged(QString const& value, bool upper = false)
  {
    flagged = upper ? value.toUpper() : value;
  }

  void setViewed(QStringView value)
  {
    viewed = value.toString();
  }

  int getRatio() const
  {
    return int(ratio);
  }

  void onSilentChanged()
  {
    ++silent_changes;
  }

  static int getCounted()
  {
    return last_counted * 10;
  }

  static void setCounted(int value)
  {
    last_counted = value;
  }

  static inline int last_counted = 0;

  int mutable_reads  = 0;
  int moves          = 0;
  int silent_changes = 0;
};

struct[[= reflex::qt::naming::qt_style]] uncalled : reflex::qt::object<uncalled>
{
  [[= prop{.write = false}]] int   peak  = 1;
  [[= prop{.constant = true}]] int limit = 2;
  [[= prop{}]] const int           floor = 3;
  [[= prop{.read = false}]] int    sink  = 4;

  void setPeak(int, int)
  {}

  void onPeakChanged(int)
  {}

  void setLimit(QObject*)
  {}

  void setFloor()
  {}

  int getSink(int) const
  {
    return 0;
  }
};

struct converting : reflex::qt::object<converting>
{
  [[= prop{}]] double ratio = 0;

  [[= getter<^^ratio>]] int readRatio(int scale = 1) const
  {
    return int(ratio) * scale;
  }

  [[= setter<^^ratio>]] void writeRatio(float value, bool negate = false)
  {
    ratio = negate ? -double(value) : double(value);
  }

  [[= listener<^^ratio>]] void onRatio(int step = 1)
  {
    changes += step;
  }

  int changes = 0;
};

struct observed : reflex::qt::object<observed>
{
  [[= prop{}]] int                     first  = 0;
  [[= prop{}]] int                     second = 0;
  [[= prop{}]] int                     capped = 0;
  [[= prop{}]] double                  ratio  = 0;
  [[= prop{}]] QString                 text;
  [[= prop{.read = false}]] int        sink   = 0;
  [[= prop{.notify = false}]] unsigned quiet  = 0;
  [[= prop{}]] std::unique_ptr<int>    owned;
  int                                  plain  = 0;

  [[= setter<^^capped>]] void setCapped(int value)
  {
    capped = value > 10 ? 10 : value;
  }

  [[= getter<^^ratio>]] int getRatio() const
  {
    return int(ratio);
  }

  [[= getter<^^owned>]] std::unique_ptr<int> getOwned() const
  {
    return owned ? std::make_unique<int>(*owned) : nullptr;
  }

  [[= setter<^^owned>]] void setOwned(std::unique_ptr<int> const& value)
  {
    owned = value ? std::make_unique<int>(*value) : nullptr;
  }

  [[= slot]] void swap()
  {
    const int kept = first;
    set(first, second);
    set(second, kept);
  }
};

struct incomparable
{
  int v = 0;
};

struct settled : reflex::qt::object<settled>
{
  [[= prop{}]] int                         capped = 0;
  [[= prop{}]] double                      ratio  = 0;
  [[= prop{}]] incomparable                loose;
  [[= prop{}]] std::vector<incomparable>   many;
  [[= prop{}]] std::vector<incomparable>   bare;
  [[= prop{.read = false}]] int            sink   = 0;
  [[= prop{}]] int                         manual = 0;
  [[= prop{}]] int                         nested = 0;
  [[= prop{}]] int                         later  = 0;
  [[= prop{.notify = false}]] int          quiet  = 0;

  [[= getter<^^quiet>]] int getQuiet() const
  {
    ++quiet_reads;
    return quiet;
  }

  [[= setter<^^quiet>]] void setQuiet(int value)
  {
    quiet = value;
  }

  [[= setter<^^capped>]] void setCapped(int value)
  {
    capped = value > 10 ? 10 : value;
  }

  [[= listener<^^capped>]] void onCapped()
  {
    ++heard;
  }

  [[= setter<^^ratio>]] void setRatio(double value)
  {
    ratio = value;
  }

  [[= setter<^^loose>]] void setLoose(incomparable value)
  {
    loose = value;
  }

  [[= setter<^^many>]] void setMany(std::vector<incomparable> const& value)
  {
    many = value;
  }

  [[= setter<^^sink>]] void setSink(int value)
  {
    sink = value;
  }

  [[= setter<^^manual>]] void setManual(int value)
  {
    manual = value;
    propertyChanged<"manual">(value);
  }

  [[= setter<^^nested>]] void setNested(int value)
  {
    if(value > 10)
    {
      set(nested, 10);
      return;
    }
    nested = value;
  }

  [[= setter<^^later>]] void setLater(int value)
  {
    pending = value;
  }

  void land()
  {
    later = pending;
    propertyChanged<"later">(later);
  }

  int         heard       = 0;
  int         pending     = 0;
  mutable int quiet_reads = 0;
};


struct sharing_accessors : reflex::qt::object<sharing_accessors>
{
  [[= prop{}]] int     x    = 0;
  [[= prop{}]] int     y    = 0;
  [[= prop{}]] QString name;
  [[= prop{}]] int     flag = 0;

  [[= listener<^^x>, = listener<^^y>, = listener<^^name>]] void onAny()
  {
    ++any;
  }

  [[= listener<^^flag>]] void onFlag(bool force = false)
  {
    forced = force;
    ++flags;
  }

  [[= resetter<^^x>, = resetter<^^y>]] void clear()
  {
    x = 0;
    y = 0;
  }

  int  any    = 0;
  int  flags  = 0;
  bool forced = true;
};

struct silent_listener : reflex::qt::object<silent_listener>
{
  [[= prop{.notify = false}]] int p1    = 0;
  [[= prop{.write = false}]] int  count = 3;

  [[= listener<^^p1>]] void onP1Changed(int value)
  {
    heard = value;
  }

  [[= resetter<^^count>]] void clear()
  {
    count = 0;
  }

  [[= listener<^^count>]] void onCount()
  {
    ++cleared;
  }

  int heard   = 0;
  int cleared = 0;
};

struct listening : reflex::qt::object<listening>
{
  [[= prop{}]] int              level  = 0;
  [[= prop{}]] int              capped = 0;
  [[= prop{}]] QString          text;
  [[= prop{.read = false}]] int sink = 0;
  [[= prop{}]] int              stepped = 0;

  [[= listener<^^level>]] void onLevel(int value)
  {
    levels.push_back(value);
  }

  [[= setter<^^capped>]] void setCapped(int value)
  {
    capped = value > 10 ? 10 : value;
  }

  [[= listener<^^capped>]] void onCapped(double value)
  {
    last = value;
  }

  [[= listener<^^text>]] void onText(QStringView value)
  {
    heard = value.toString();
  }

  [[= listener<^^sink>]] void onSink(int value = -1)
  {
    sunk = value;
  }

  [[= listener<^^stepped>]] void onStepped(int value = 1)
  {
    steps += value;
  }

  QList<int> levels;
  double     last = 0;
  QString    heard;
  int        sunk  = 0;
  int        steps = 0;
};

struct[[= reflex::qt::naming::qt_style]] ported_listener : reflex::qt::object<ported_listener>
{
  [[= prop{}]] int value = 0;
  [[= prop{}]] int both  = 0;

  [[= slot]] void onValueChanged(int next)
  {
    seen = next;
  }

  void onBothChanged()
  {
    bare = true;
  }

  void onBothChanged(int next)
  {
    given = next;
  }

  int  seen  = 0;
  int  given = 0;
  bool bare  = false;
};

struct viewing : reflex::qt::object<viewing>
{
  std::string store = "initial text of the length that takes the heap";

  [[= prop{}]] std::string_view title = store;

  [[= setter<^^title>]] void setTitle(std::string_view value)
  {
    std::string(value).swap(store);
    title = store;
  }
};

struct adopting : QObject
{
  ~adopting() override
  {
    const auto adopted = children();
    for(auto* child : adopted)
    {
      delete child;
    }
  }
};

struct adopting_heir : reflex::qt::object<adopting_heir, adopting>
{
  signal<QObject*> gone{this};
};

struct noted : reflex::qt::object<noted>
{
  [[= prop{}]] int               value  = 0;
  [[= prop{}]] int               width  = 0;
  [[= prop{}]] int               height = 0;
  [[= prop{}]] int               capped = 0;
  [[= prop{}]] int               maybe  = 0;
  [[= prop{.read = false}]] int  sink   = 0;
  [[= prop{}]] int               plain  = 0;

  [[= setter<^^capped>]] void setCapped(int next)
  {
    capped = next > 10 ? 10 : next;
  }

  [[= listener<^^value>]] void onValue()
  {
    value += 100;
  }

  [[= notifier<^^value>]] signal<int, defaulted<int>>                              told{this, 9};
  [[= notifier<^^width>, = notifier<^^height>, = notifier<^^sink>]] signal<>       sized{this};
  [[= notifier<^^capped>]] signal<int const&>                                      capping{this};
  [[= notifier<^^maybe>]] signal<defaulted<int>>                                   maybeSent{this, -1};
};

struct resettable : reflex::qt::object<resettable>
{
  [[= prop{}]] int                level  = 7;
  [[= prop{.write = false}]] int  count  = 0;
  [[= prop{}]] int                other  = 0;
  [[= prop{.notify = false}]] int quiet  = 3;
  [[= prop{.read = false}]] int   hidden = 3;

  [[= resetter<^^level>]] void resetLevel()
  {
    level = 7;
  }

  [[= resetter<^^count>]] void clearCount()
  {
    count = 0;
  }

  [[= resetter<^^quiet>]] void resetQuiet()
  {
    quiet = 0;
  }

  [[= resetter<^^hidden>]] void resetHidden()
  {
    hidden = 0;
  }

  [[= listener<^^level>]] void onLevel()
  {
    ++heard;
  }

  [[= notifier<^^count>]] signal<int> counted{this};

  int heard = 0;
};

struct own_reset : reflex::qt::object<own_reset>
{
  [[= prop{}]] int level = 0;

  [[= resetter<^^level>]] void resetLevel()
  {
    level = 7;
  }

  [[= slot]] void reset()
  {
    resetProperty(level);
  }
};

struct resettable_heir : reflex::qt::object<resettable_heir, resettable>
{
  [[= prop{}]] int own = 5;

  [[= resetter<^^own>]] void resetOwn()
  {
    own = 5;
  }

  [[= slot]] void clear()
  {
    reset(level);
    reset(own);
  }
};

struct[[= reflex::qt::naming::qt_style]] styled_resetter : reflex::qt::object<styled_resetter>
{
  friend reflex::qt::access<styled_resetter>;

  [[= prop{.write = false}]] int   level = 7;
  [[= prop{.constant = true}]] int fixed = 1;

  void onLevelChanged()
  {
    ++heard;
  }

  void resetFixed(int)
  {}

  int heard = 0;

private:
  void resetLevel()
  {
    level = 0;
  }
};

struct sharing : reflex::qt::object<sharing>
{
  [[= prop{}]] int     width  = 0;
  [[= prop{}]] int     height = 0;
  [[= prop{}]] QString name;
  [[= prop{}]] int     low  = 0;
  [[= prop{}]] int     high = 0;
  [[= prop{}]] int     own  = 0;

  [[= notifier<^^width>, = notifier<^^height>, = notifier<^^name>]] signal<defaulted<int>> resized{
      this, -1};
  [[= notifier<^^low>, = notifier<^^high>]] signal<int> moved{this};
  [[= notifier<^^own>]] signal<defaulted<int>>          owned{this, -1};
};

struct[[= reflex::qt::naming::qt_style]] styled_notifier : reflex::qt::object<styled_notifier>
{
  friend reflex::qt::access<styled_notifier>;

  signal<int> levelChanged{this};
  signal<int> quietChanged{this};

  [[= prop{.notify = false}]] int quiet = 0;

private:
  [[= prop{}]] int level = 0;
};

struct empty_value
{
  bool operator==(empty_value const&) const = default;
};

struct unpublished_overlap : reflex::qt::object<unpublished_overlap>
{
  [[no_unique_address]] [[= prop{}]] empty_value e1;
  [[no_unique_address]] empty_value              marker;
  [[= prop{}]] int                               x = 5;
};

struct harmless_overlap : reflex::qt::object<harmless_overlap>
{
  [[no_unique_address]] empty_value                       first;
  [[no_unique_address]] empty_value                       second;
  [[no_unique_address]] [[= prop{.notify = false}]] empty_value third;
  [[= prop{}]] int                                        x = 5;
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

struct driving : reflex::qt::object<driving, locked>
{};

struct redeclaring : reflex::qt::object<redeclaring, locked>
{
  [[= prop{}]] int open = 0;

  [[= notifier<^^open>]] signal<int> openChanged{this};
};

struct reusing_a_silent_name : reflex::qt::object<reusing_a_silent_name, locked>
{
  signal<int> frozenSet{this};
  signal<int> extraChanged{this};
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

struct listening_to_a_constant : reflex::qt::object<listening_to_a_constant>
{
  [[= prop{.constant = true}]] int p1 = 0;

  [[= listener<^^p1>]] void onP1Changed()
  {}
};

struct listening_to_a_read_only : reflex::qt::object<listening_to_a_read_only>
{
  [[= prop{.write = false}]] int p1 = 0;

  [[= listener<^^p1>]] void onP1Changed()
  {}
};

template <typename T> struct templated : reflex::qt::object<templated<T>>
{
  [[= prop{}]] T p1            = 0;
  T              not_annotated = 0;

  [[= getter<^^templated::not_annotated>]] T getP1() const
  {
    return p1;
  }
};

template <typename T> struct templated_getter : reflex::qt::object<templated_getter<T>>
{
  [[= prop{}]] int p1 = 0;

  [[= reflex::qt::getter<^^p1>]] int readP1() const
  {
    return p1;
  }
};

template <typename T> struct templated_setter : reflex::qt::object<templated_setter<T>>
{
  [[= prop{}]] int p1 = 0;

  [[= reflex::qt::setter<^^p1>]] void writeP1(int)
  {}
};

template <typename T> struct templated_resetter : reflex::qt::object<templated_resetter<T>>
{
  [[= prop{}]] int p1 = 0;

  [[= reflex::qt::resetter<^^p1>]] void clearP1()
  {}
};

template <typename T> struct templated_listener : reflex::qt::object<templated_listener<T>>
{
  [[= prop{}]] int p1 = 0;

  [[= reflex::qt::listener<^^p1>]] void hearP1()
  {}
};

template <typename T> struct templated_notifier : reflex::qt::object<templated_notifier<T>>
{
  [[= prop{}]] int p1 = 0;

  [[= reflex::qt::notifier<^^p1>]] typename templated_notifier::template signal<int> p1Moved{this};
};

template <int N> struct valued : reflex::qt::gadget<valued<N>>
{
  [[= prop{}]] std::conditional_t<N == 0, int, int> p1 = 0;

  [[= reflex::qt::setter<^^p1>]] void writeP1(int)
  {}
};

template <typename T>
struct[[= reflex::qt::naming::qt_style]] templated_style : reflex::qt::object<templated_style<T>>
{
  [[= prop{}]] T p1 = 0;

  void setP1()
  {}
};

struct[[= reflex::qt::naming::qt_style]] getter_with_argument
    : reflex::qt::object<getter_with_argument>
{
  [[= prop{}]] int p1 = 0;

  int getP1(int) const
  {
    return p1;
  }
};

struct[[= reflex::qt::naming::qt_style]] setter_of_another_type
    : reflex::qt::object<setter_of_another_type>
{
  [[= prop{}]] int p1 = 0;

  void setP1(QObject*)
  {}
};

struct[[= reflex::qt::naming::qt_style]] static_getter_with_argument
    : reflex::qt::object<static_getter_with_argument>
{
  [[= prop{}]] int p1 = 0;

  static int getP1(int)
  {
    return 0;
  }
};

struct[[= reflex::qt::naming::qt_style]] fraction_dropped : reflex::qt::object<fraction_dropped>
{
  [[= prop{}]] int p1 = 0;

  double getP1() const
  {
    return 0.5;
  }
};

struct[[= reflex::qt::naming::qt_style]] fraction_refused : reflex::qt::object<fraction_refused>
{
  [[= prop{}]] double p1 = 0;

  void setP1(int)
  {}
};

struct annotated_fraction_dropped : reflex::qt::object<annotated_fraction_dropped>
{
  [[= prop{}]] int p1 = 0;

  [[= getter<^^p1>]] float getP1() const
  {
    return 0.5f;
  }
};

struct annotated_fraction_refused : reflex::qt::object<annotated_fraction_refused>
{
  [[= prop{}]] double p1 = 0;

  [[= setter<^^p1>]] void setP1(int const&)
  {}
};

struct annotated_read_only : reflex::qt::object<annotated_read_only>
{
  [[= prop{.write = false}]] int p1 = 0;

  [[= setter<^^p1>]] void setP1(int, int)
  {}
};

struct[[= reflex::qt::naming::qt_style]] listener_with_argument
    : reflex::qt::object<listener_with_argument>
{
  [[= prop{}]] int p1 = 0;

  void onP1Changed(QObject*)
  {}
};

struct getter_of_two : reflex::qt::object<getter_of_two>
{
  [[= prop{}]] int p1 = 0;
  [[= prop{}]] int p2 = 0;

  [[= getter<^^p1>, = getter<^^p2>]] int read() const
  {
    return p1;
  }
};

struct setter_of_two : reflex::qt::object<setter_of_two>
{
  [[= prop{}]] int p1 = 0;
  [[= prop{}]] int p2 = 0;

  [[= setter<^^p1>, = setter<^^p2>]] void write(int value)
  {
    p1 = value;
  }
};

struct listener_of_two_types : reflex::qt::object<listener_of_two_types>
{
  [[= prop{}]] int     p1 = 0;
  [[= prop{}]] QString p2;

  [[= listener<^^p1>, = listener<^^p2>]] void onAny(int)
  {}
};

struct listener_of_another_type : reflex::qt::object<listener_of_another_type>
{
  [[= prop{}]] int p1 = 0;

  [[= listener<^^p1>]] void onP1(QObject*)
  {}
};

struct listener_without_a_value : reflex::qt::object<listener_without_a_value>
{
  [[= prop{.read = false}]] int p1 = 0;

  [[= listener<^^p1>]] void onP1(int)
  {}
};

struct[[= reflex::qt::naming::qt_style]] tied_setters : reflex::qt::object<tied_setters>
{
  [[= prop{}]] int p1 = 0;

  void setP1(long value)
  {
    p1 = int(value);
  }

  void setP1(short value)
  {
    p1 = value;
  }
};

struct rvalue_setter : reflex::qt::object<rvalue_setter>
{
  [[= prop{}]] QString p1;

  [[= setter<^^p1>]] void setP1(QString&&)
  {}
};

struct rvalue_qualified : reflex::qt::object<rvalue_qualified>
{
  [[= prop{}]] int p1 = 0;

  [[= getter<^^p1>]] int getP1() &&
  {
    return p1;
  }
};

struct neither_readable_nor_writable : reflex::qt::object<neither_readable_nor_writable>
{
  [[= prop{.read = false, .write = false}]] int p1 = 0;
};

struct overlapping : reflex::qt::object<overlapping>
{
  [[no_unique_address]] [[= prop{}]] empty_value e1;
  [[no_unique_address]] [[= prop{}]] empty_value e2;
  [[= prop{}]] int                               x = 5;
};

struct overlapping_signal : reflex::qt::object<overlapping_signal>
{
  friend reflex::qt::access<overlapping_signal>;

private:
  [[no_unique_address]] [[= prop{}]] empty_value e1;
  [[no_unique_address]] [[= prop{}]] empty_value e2;
  signal<QString>                                named{this};
};

struct notifier_of_nothing : reflex::qt::object<notifier_of_nothing>
{
  int p1 = 0;

  [[= notifier<^^p1>]] signal<> told{this};
};

struct inherited_target : reflex::qt::object<inherited_target, locked>
{
  [[= notifier<^^locked::open>]] signal<> told{this};
};

struct two_notifiers : reflex::qt::object<two_notifiers>
{
  [[= prop{}]] int p1 = 0;

  [[= notifier<^^p1>]] signal<>    told{this};
  [[= notifier<^^p1>]] signal<int> said{this};
};

struct notifier_of_the_silent : reflex::qt::object<notifier_of_the_silent>
{
  [[= prop{.notify = false}]] int p1 = 0;

  [[= notifier<^^p1>]] signal<> told{this};
};

struct notifier_of_a_constant : reflex::qt::object<notifier_of_a_constant>
{
  [[= prop{}]] const int p1 = 0;

  [[= notifier<^^p1>]] signal<> told{this};
};

struct notifier_on_a_member : reflex::qt::object<notifier_on_a_member>
{
  [[= prop{}]] int p1 = 0;

  [[= notifier<^^p1>]] int told = 0;
};

struct notifier_on_a_method : reflex::qt::object<notifier_on_a_method>
{
  [[= prop{}]] int p1 = 0;

  [[= notifier<^^p1>]] void told()
  {}
};

struct notifier_of_another_type : reflex::qt::object<notifier_of_another_type>
{
  [[= prop{}]] int p1 = 0;

  [[= notifier<^^p1>]] signal<QString> told{this};
};

struct notifier_wanting_two : reflex::qt::object<notifier_wanting_two>
{
  [[= prop{}]] int p1 = 0;

  [[= notifier<^^p1>]] signal<int, int> told{this};
};

struct notifier_of_the_unreadable : reflex::qt::object<notifier_of_the_unreadable>
{
  [[= prop{.read = false}]] int p1 = 0;

  [[= notifier<^^p1>]] signal<int> told{this};
};

struct resetter_with_argument : reflex::qt::object<resetter_with_argument>
{
  [[= prop{}]] int p1 = 0;

  [[= resetter<^^p1>]] void resetP1(int)
  {}
};

struct resetter_of_a_constant : reflex::qt::object<resetter_of_a_constant>
{
  [[= prop{.constant = true}]] int p1 = 0;

  [[= resetter<^^p1>]] void resetP1()
  {}
};

struct resetter_of_a_const : reflex::qt::object<resetter_of_a_const>
{
  [[= prop{}]] const int p1 = 0;

  [[= resetter<^^p1>]] void resetP1()
  {}
};

struct two_resetters : reflex::qt::object<two_resetters>
{
  [[= prop{}]] int p1 = 0;

  [[= resetter<^^p1>]] void resetP1()
  {}

  [[= resetter<^^p1>]] void clearP1()
  {}
};

struct[[= reflex::qt::naming::qt_style]] styled_resetter_with_argument
    : reflex::qt::object<styled_resetter_with_argument>
{
  [[= prop{}]] int p1 = 0;

  void resetP1(int)
  {}
};

struct notifier_by_reference : reflex::qt::object<notifier_by_reference>
{
  [[= prop{}]] int p1 = 0;

  [[= notifier<^^p1>]] signal<int&> told{this};
};

struct[[= reflex::qt::naming::qt_style]] unwanted_notifier
    : reflex::qt::object<unwanted_notifier>
{
  [[= prop{}]] int p1 = 0;

  signal<QString> p1Changed{this};
};

struct shadowing_signal : reflex::qt::object<shadowing_signal, locked>
{
  signal<int> openChanged{this};
};

struct shadowing_grandchild : reflex::qt::object<shadowing_grandchild, driving>
{
  signal<int> openChanged{this};
};

struct colliding_signal : reflex::qt::object<colliding_signal>
{
  [[= prop{}]] int p1 = 0;

  signal<int> p1Changed{this};
};

struct colliding_slot : reflex::qt::object<colliding_slot>
{
  [[= prop{}]] int p1 = 0;

  [[= slot]] void p1Changed()
  {}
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
                                 "which is no property of unknown_property; annotate it with "
                                 "prop{}",
                                 qtd::validate_properties(^^bad::unknown_property));
    REFLEX_CONSTEVAL_THROWS_WITH("the getter getP1 names bad::unknown_property::p1, which is no "
                                 "property of foreign_property; annotate it with prop{}",
                                 qtd::validate_properties(^^bad::foreign_property));
    REFLEX_CONSTEVAL_THROWS_WITH("the property p1 already has a getter, getP1; keep one",
                                 qtd::validate_properties(^^bad::duplicate_getter));
    REFLEX_CONSTEVAL_THROWS_WITH("the setter setP1 must take int, the type of p1",
                                 qtd::validate_properties(^^bad::mismatched_setter));
    REFLEX_CONSTEVAL_THROWS_WITH("the getter getP1 must return int, the type of p1",
                                 qtd::validate_properties(^^bad::mismatched_getter));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^silent_listener));
    REFLEX_CONSTEVAL_THROWS_WITH("the listener onP1Changed can never run: nothing changes p1",
                                 qtd::validate_properties(^^bad::listening_to_a_constant));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^bad::listening_to_a_read_only));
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
  }
}

TEST_CASE("a bad accessor on a class template names the instance")
{
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH("which is no property of templated<int>; annotate it with prop{}",
                                 qtd::validate_properties(^^bad::templated<int>));
    REFLEX_CONSTEVAL_THROWS_WITH("the property p1 of templated_style<int> has no usable setter",
                                 qtd::validate_properties(^^bad::templated_style<int>));
    REFLEX_CONSTEVAL_THROWS_WITH("templated<int> declares no property named nope",
                                 qtd::required_property_named(^^bad::templated<int>, "nope"));
  }
}

TEST_CASE("an annotation of a class template that names a member of a fixed type says the way out")
{
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH("the getter readP1 names bad::templated_getter<T>::p1, "
                                 "which GCC leaves a member of the template, since its type "
                                 "depends on no template parameter; declare it with one that does, "
                                 "such as std::conditional_t<true, int, T>",
                                 qtd::validate_properties(^^bad::templated_getter<double>));
    REFLEX_CONSTEVAL_THROWS_WITH("the setter writeP1 names bad::templated_setter<T>::p1, "
                                 "which GCC leaves a member of the template, since its type "
                                 "depends on no template parameter; declare it with one that does, "
                                 "such as std::conditional_t<true, int, T>",
                                 qtd::validate_properties(^^bad::templated_setter<double>));
    REFLEX_CONSTEVAL_THROWS_WITH("the resetter clearP1 names bad::templated_resetter<T>::p1, "
                                 "which GCC leaves a member of the template, since its type "
                                 "depends on no template parameter; declare it with one that does, "
                                 "such as std::conditional_t<true, int, T>",
                                 qtd::validate_properties(^^bad::templated_resetter<double>));
    REFLEX_CONSTEVAL_THROWS_WITH("the listener hearP1 names bad::templated_listener<T>::p1, "
                                 "which GCC leaves a member of the template, since its type "
                                 "depends on no template parameter; declare it with one that does, "
                                 "such as std::conditional_t<true, int, T>",
                                 qtd::validate_properties(^^bad::templated_listener<double>));
    REFLEX_CONSTEVAL_THROWS_WITH("the notifier p1Moved names bad::templated_notifier<T>::p1, "
                                 "which GCC leaves a member of the template, since its type "
                                 "depends on no template parameter; declare it with one that does, "
                                 "such as std::conditional_t<true, int, T>",
                                 qtd::validate_properties(^^bad::templated_notifier<double>));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^bad::valued<3>));
  }
}

TEST_CASE("a conventional accessor that cannot be called is rejected by name")
{
  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^overloaded));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^converting));

    REFLEX_CONSTEVAL_THROWS_WITH(
        "the property p1 of getter_with_argument has no usable getter: naming::qt_style looks for "
        "one callable with no argument and returning int or a type converting to it without "
        "dropping a fraction, and found int bad::getter_with_argument::getP1(int) const; fix the signature, rename it, or annotate "
        "the getter",
        qtd::validate_properties(^^bad::getter_with_argument));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the property p1 of setter_of_another_type has no usable setter: naming::qt_style looks "
        "for one callable with one int lvalue",
        qtd::validate_properties(^^bad::setter_of_another_type));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the property p1 of static_getter_with_argument has no usable getter",
        qtd::validate_properties(^^bad::static_getter_with_argument));
    REFLEX_CONSTEVAL_THROWS_WITH("the setter setP1 must be callable with one argument",
                                 qtd::validate_properties(^^bad::annotated_read_only));
    REFLEX_CONSTEVAL_THROWS_WITH("the property p1 of listener_with_argument has no usable listener",
                                 qtd::validate_properties(^^bad::listener_with_argument));
    REFLEX_CONSTEVAL_THROWS_WITH("the getter read names both p1 and p2, and cannot tell which one "
                                 "it is called for; write one getter per property",
                                 qtd::validate_properties(^^bad::getter_of_two));
    REFLEX_CONSTEVAL_THROWS_WITH("the setter write names both p1 and p2",
                                 qtd::validate_properties(^^bad::setter_of_two));
    REFLEX_CONSTEVAL_THROWS_WITH("the listener onAny must be callable with no argument or with one "
                                 "QString, the value of p2",
                                 qtd::validate_properties(^^bad::listener_of_two_types));
    REFLEX_CONSTEVAL_THROWS_WITH("the listener onP1 must be callable with no argument or with one "
                                 "int, the value of p1",
                                 qtd::validate_properties(^^bad::listener_of_another_type));
    REFLEX_CONSTEVAL_THROWS_WITH("the listener onP1 must be callable with no argument",
                                 qtd::validate_properties(^^bad::listener_without_a_value));
    REFLEX_CONSTEVAL_THROWS_WITH("the property p1 of tied_setters has several setters that fit "
                                 "equally: void bad::tied_setters::setP1(long int), void "
                                 "bad::tied_setters::setP1(short int); annotate the one to use",
                                 qtd::validate_properties(^^bad::tied_setters));
    REFLEX_CONSTEVAL_THROWS_WITH("the setter setP1 must take QString, the type of p1, or a type an "
                                 "lvalue of it converts to",
                                 qtd::validate_properties(^^bad::rvalue_setter));
    REFLEX_CONSTEVAL_THROWS_WITH("the getter getP1 is &&-qualified",
                                 qtd::validate_properties(^^bad::rvalue_qualified));
  }
}

TEST_CASE("an accessor passing a floating-point value through an integer is rejected")
{
  static_assert(not qtd::converts_between(^^double, ^^int));
  static_assert(not qtd::converts_between(^^float const&, ^^long long));
  static_assert(not qtd::converts_between(^^double, ^^bool));
  static_assert(not qtd::converts_between(^^double, ^^char));
  static_assert(qtd::converts_between(^^int, ^^double));
  static_assert(qtd::converts_between(^^double, ^^float));
  static_assert(qtd::converts_between(^^long long, ^^short));
  static_assert(qtd::converts_between(^^int, ^^bool));
  static_assert(qtd::converts_between(^^Qt::Orientation, ^^int));
  static_assert(qtd::converts_between(^^Qt::Orientation, ^^double));

  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH("the property p1 of fraction_dropped has no usable getter",
                                 qtd::validate_properties(^^bad::fraction_dropped));
    REFLEX_CONSTEVAL_THROWS_WITH("the property p1 of fraction_refused has no usable setter",
                                 qtd::validate_properties(^^bad::fraction_refused));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the getter getP1 must return int, the type of p1, or a type converting to it without "
        "dropping a fraction, and returns float",
        qtd::validate_properties(^^bad::annotated_fraction_dropped));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the setter setP1 must take double, the type of p1, or a type an lvalue of it converts to "
        "without dropping a fraction, and takes const int&",
        qtd::validate_properties(^^bad::annotated_fraction_refused));
  }
}

TEST_CASE("a conventional name the property never calls is left alone")
{
  uncalled u;

  CHECK(u.property("peak").toInt() == 1);
  CHECK(u.property("limit").toInt() == 2);
  CHECK(u.property("floor").toInt() == 3);
  REQUIRE(u.setProperty("sink", 5));
  CHECK(u.sink == 5);
}

TEST_CASE("a move-only property without the accessor it needs is rejected by name")
{
  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^owning));

    REFLEX_CONSTEVAL_THROWS_WITH(
        "cannot be copied out of the member p1 of move_only; give it a getter, or hold a "
        "std::shared_ptr",
        qtd::validate_properties(^^bad::move_only));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "cannot be copied out of the member p1 of const_move_only; give it a getter",
        qtd::validate_properties(^^bad::const_move_only));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "cannot be copied into the member p1 of move_only_without_setter; give it a setter, "
        "declare it .write = false, or hold a std::shared_ptr",
        qtd::validate_properties(^^bad::move_only_without_setter));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "cannot be copied into the member p1 of move_only_write_only; give it a setter",
        qtd::validate_properties(^^bad::move_only_write_only));
  }
}

/** @brief names its property by a reflection taken inside the class */
struct named_inside : gadget<named_inside>
{
  [[= prop{}]] int value = 1;
  [[= resetter<^^value>]] void clear()
  {
    value = 0;
  }

  int read()
  {
    return property<^^value>();
  }
  void write(int v)
  {
    setProperty<^^value>(v);
  }
  void restore()
  {
    resetProperty<^^value>();
  }
};

TEST_CASE("a property is one template argument wherever its reflection is taken")
{
  named_inside n;

  n.write(5);
  CHECK(n.property<^^named_inside::value>() == 5);
  n.setProperty<^^named_inside::value>(6);
  CHECK(n.read() == 6);
  CHECK(n.property<"value">() == 6);
  n.resetProperty<^^named_inside::value>();
  CHECK(n.read() == 0);
  n.setProperty<"value">(7);
  n.restore();
  CHECK(n.value == 0);
}

TEST_CASE("a reflection that names no property is kept for the rejection to name")
{
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH(
        "accessed::listener_calls is not a property of accessed; annotate it with prop{}",
        qtd::check_readable(^^accessed, qtd::property_ref{^^accessed::listener_calls}.value));
  }
  static_assert(qtd::property_ref{^^int}.value == ^^int);
  static_assert(qtd::property_ref{^^::}.value == ^^::);
  static_assert(qtd::property_ref{^^accessed::p1}.value == ^^accessed::p1);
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
    REFLEX_CONSTEVAL_NOTHROW(qtd::required_property_named(^^driving, "open"));
    REFLEX_CONSTEVAL_THROWS_WITH("accessed declares no property named nope",
                                 qtd::required_property_named(^^accessed, "nope"));
    REFLEX_CONSTEVAL_THROWS_WITH("accessed and its public bases declare no member named nope",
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

TEST_CASE("set and connect reach a property through its member")
{
  observed o;
  int      first  = -1;
  int      second = -1;
  int      calls  = 0;

  REQUIRE(QObject::connect(&o, &observed::first, [&](int value) { first = value; }));
  REQUIRE(QObject::connect(&o, &observed::second, &o, [&](int value) { second = value; }));
  REQUIRE(QObject::connect(&o, &observed::first, [&calls] { ++calls; }));

  o.set(o.first, 3);
  CHECK(o.first == 3);
  CHECK(first == 3);
  CHECK(second == -1);
  CHECK(calls == 1);

  o.set(o.first, 3);
  CHECK(calls == 1);

  o.set(o.second, 4);
  CHECK(second == 4);

  REQUIRE(QMetaObject::invokeMethod(&o, "swap"));
  CHECK(first == 4);
  CHECK(second == 3);

  o.first = 9;
  CHECK(first == 4);
}

TEST_CASE("a notifier carries what a read answers")
{
  observed o;

  int capped = 0;
  QObject::connect(&o, &observed::capped, [&](int value) { capped = value; });
  o.set(o.capped, 40);
  CHECK(capped == 10);

  double ratio = 0;
  QObject::connect(&o, &observed::ratio, [&](double value) { ratio = value; });
  o.set(o.ratio, 5.5);
  CHECK(ratio == 5.0);

  QString text;
  QObject::connect(&o, &observed::text, [&](QString const& value) { text = value; });
  o.set(o.text, "typed");
  CHECK(text == "typed");
  REQUIRE(o.setProperty("text", QStringLiteral("boxed")));
  CHECK(text == "boxed");

  int owned = 0;
  QObject::connect(&o, &observed::owned, [&](std::unique_ptr<int> const& value) { owned = *value; });
  o.set(o.owned, std::make_unique<int>(6));
  CHECK(owned == 6);

  o.set(o.quiet, 2);
  CHECK(o.quiet == 2);
}

TEST_CASE("a notifier is connected by name with its value")
{
  observed o;
  int      first = 0;
  int      sinks = 0;

  QObject::connect(&o, &observed::propertyChanged<"first">, [&](int value) { first = value; });
  QObject::connect(&o, &observed::propertyChanged<"sink">, [&sinks] { ++sinks; });

  o.set(o.first, 2);
  CHECK(first == 2);
  o.propertyChanged<"first">(8);
  CHECK(first == 8);
  o.set(o.sink, 1);
  CHECK(sinks == 1);

  REQUIRE(QMetaObject::invokeMethod(&o, "firstChanged", Q_ARG(int, 12)));
  CHECK(first == 12);
}

TEST_CASE("connect refuses a member whose notifier does not carry the value")
{
  observed o;
  CHECK_FALSE(QObject::connect(&o, &observed::sink, [](int) {}));
  CHECK_FALSE(QObject::connect(&o, &observed::plain, [](int) {}));

  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(qtd::check_connectable(^^observed, ^^int));
    REFLEX_CONSTEVAL_NOTHROW(qtd::check_connectable(^^observed, ^^unsigned));
    REFLEX_CONSTEVAL_THROWS_WITH("observed has no property of type short int to connect; annotate "
                                 "the member with prop{}",
                                 qtd::check_connectable(^^observed, ^^short));
    REFLEX_CONSTEVAL_THROWS_WITH("observed has no writable property of type long int for set()",
                                 qtd::check_changeable(^^observed, ^^long, qtd::change::write));
    REFLEX_CONSTEVAL_THROWS_WITH("constant_only has no property of type int to connect, and "
                                 "fixed is constant: it takes no write and has no notify signal",
                                 qtd::check_connectable(^^constant_only, ^^int));
    REFLEX_CONSTEVAL_THROWS_WITH("set() was called on a const observed; a property changes "
                                 "through a non-const object",
                                 qtd::check_mutable(^^observed, true, qtd::change::write));
    REFLEX_CONSTEVAL_THROWS_WITH("immutable has no writable property of type const int for set()",
                                 qtd::check_changeable(^^immutable, ^^const int, qtd::change::write));
  }
}

TEST_CASE("two members connect cannot tell apart are rejected by name")
{
  CHECK(harmless_overlap::staticMetaObject.indexOfProperty("x") >= 0);

  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(qtd::check_offsets(^^observed));
    REFLEX_CONSTEVAL_NOTHROW(qtd::check_offsets(^^harmless_overlap));
    REFLEX_CONSTEVAL_THROWS_WITH("bad::overlapping::e2 and bad::overlapping::x share an address, "
                                 "which connect cannot tell apart; drop [[no_unique_address]]",
                                 qtd::check_offsets(^^bad::overlapping));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "bad::overlapping_signal::e2 and bad::overlapping_signal::named share an address",
        qtd::check_offsets(^^bad::overlapping_signal));
    REFLEX_CONSTEVAL_NOTHROW(qtd::check_offsets(^^unpublished_overlap));
  }
}

TEST_CASE("a declared signal notifies the properties it names")
{
  const QMetaObject& mo = noted::staticMetaObject;

  QList<QByteArray> signatures;
  for(int i = mo.methodOffset(); i < mo.methodCount(); ++i)
  {
    signatures.push_back(mo.method(i).methodSignature());
  }
  CHECK(signatures
        == QList<QByteArray>{"told(int,int)",
                             "told(int)",
                             "sized()",
                             "capping(int)",
                             "maybeSent(int)",
                             "maybeSent()",
                             "plainChanged(int)"});

  const auto notify_of = [&mo](const char* name)
  { return mo.property(mo.indexOfProperty(name)).notifySignalIndex(); };
  CHECK(notify_of("value") == mo.indexOfSignal("told(int,int)"));
  CHECK(notify_of("width") == mo.indexOfSignal("sized()"));
  CHECK(notify_of("height") == notify_of("width"));
  CHECK(notify_of("maybe") == mo.indexOfSignal("maybeSent(int)"));
}

TEST_CASE("a declared notifier fires once per write with what a read answers")
{
  noted       n;
  QList<int>  told;
  QList<int>  extra;
  QList<int>  capping;
  QList<int>  maybe;
  int         sized = 0;
  QObject::connect(&n, &noted::told, [&](int value, int more) { told << value; extra << more; });
  QObject::connect(&n, &noted::capping, [&](int value) { capping << value; });
  QObject::connect(&n, &noted::maybeSent, [&](int value) { maybe << value; });
  QObject::connect(&n, &noted::sized, [&sized] { ++sized; });

  n.set(n.value, 1);
  CHECK(told == QList<int>{101});
  CHECK(extra == QList<int>{9});
  REQUIRE(n.setProperty("value", 2));
  CHECK(told == QList<int>{101, 102});
  n.setProperty<"value">(102);
  CHECK(told.size() == 2);

  n.set(n.capped, 40);
  CHECK(capping == QList<int>{10});
  n.set(n.maybe, 3);
  CHECK(maybe == QList<int>{3});

  n.set(n.width, 1);
  n.set(n.height, 1);
  n.set(n.sink, 1);
  CHECK(sized == 3);
}

TEST_CASE("connect on a member follows its declared notifier, as signal and as slot")
{
  noted a;
  noted b;
  int   value = 0;

  REQUIRE(QObject::connect(&a, &noted::value, [&value](int next) { value = next; }));
  a.set(a.value, 1);
  CHECK(value == 101);

  CHECK_FALSE(QObject::connect(&a, &noted::width, [](int) {}));
  CHECK_FALSE(QObject::connect(&a, &noted::sink, [](int) {}));

  int capped = 0;
  REQUIRE(QObject::connect(&a, &noted::maybe, &b, &noted::capped));
  REQUIRE(QObject::connect(&b, &noted::capped, [&capped](int next) { capped = next; }));
  REQUIRE(QObject::connect(&b, &noted::capped, &b, &noted::plain));
  a.set(a.maybe, 25);
  CHECK(capped == 10);
  CHECK(b.plain == 10);

  CHECK(QMetaMethod::fromSignal(&noted::value).methodSignature() == "told(int,int)");
}

TEST_CASE("connect on a member refuses a signal the property shares")
{
  sharing  s;
  observed target;

  int width = 0;
  int low   = 0;
  CHECK_FALSE(QObject::connect(&s, &sharing::width, [&width](int value) { width = value; }));
  CHECK_FALSE(QObject::connect(&s, &sharing::low, [&low](int value) { low = value; }));
  CHECK_FALSE(QObject::connect(&s, &sharing::width, &target, &observed::first));

  s.set(s.width, 10);
  s.set(s.height, 777);
  s.set(s.name, "n");
  s.set(s.high, 5);
  CHECK(width == 0);
  CHECK(low == 0);
  CHECK(target.first == 0);

  QList<int> resized;
  int        own = 0;
  REQUIRE(QObject::connect(&s, &sharing::resized, [&](int value) { resized << value; }));
  REQUIRE(QObject::connect(&s, &sharing::own, [&own](int value) { own = value; }));
  s.set(s.width, 11);
  s.set(s.height, 12);
  s.set(s.name, "m");
  s.set(s.own, 4);
  CHECK(resized == QList<int>{11, 12, -1});
  CHECK(own == 4);
}

TEST_CASE("the naming convention finds a declared notifier")
{
  const QMetaObject& mo = styled_notifier::staticMetaObject;
  CHECK(mo.methodCount() == mo.methodOffset() + 2);
  CHECK(mo.property(mo.indexOfProperty("level")).notifySignal().methodSignature()
        == "levelChanged(int)");
  CHECK(not mo.property(mo.indexOfProperty("quiet")).hasNotifySignal());

  styled_notifier s;
  int             level = 0;
  int             quiet = 0;
  QObject::connect(&s, &styled_notifier::levelChanged, [&level](int value) { level = value; });
  QObject::connect(&s, &styled_notifier::quietChanged, [&quiet](int) { ++quiet; });
  REQUIRE(s.setProperty("level", 6));
  s.set(s.quiet, 1);
  CHECK(level == 6);
  CHECK(quiet == 0);
}

TEST_CASE("a notifier that cannot be honoured is rejected by name")
{
  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^noted));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^styled_notifier));

    REFLEX_CONSTEVAL_THROWS_WITH("the notifier told names bad::notifier_of_nothing::p1, which is "
                                 "no property of notifier_of_nothing; annotate it with prop{}",
                                 qtd::validate_properties(^^bad::notifier_of_nothing));
    REFLEX_CONSTEVAL_THROWS_WITH("the notifier told names locked::open, which is no property "
                                 "of inherited_target; annotate it with prop{}",
                                 qtd::validate_properties(^^bad::inherited_target));
    REFLEX_CONSTEVAL_THROWS_WITH("the property p1 already has a notifier; keep one",
                                 qtd::validate_properties(^^bad::two_notifiers));
    REFLEX_CONSTEVAL_THROWS_WITH("the notifier told names p1, which never notifies",
                                 qtd::validate_properties(^^bad::notifier_of_the_silent));
    REFLEX_CONSTEVAL_THROWS_WITH("the notifier told names p1, which never notifies",
                                 qtd::validate_properties(^^bad::notifier_of_a_constant));
    REFLEX_CONSTEVAL_THROWS_WITH("the notifier told is not a signal<...> data member",
                                 qtd::validate_properties(^^bad::notifier_on_a_member));
    REFLEX_CONSTEVAL_THROWS_WITH("the member function told carries qt::notifier, which goes on a "
                                 "signal<...> data member",
                                 qtd::validate_properties(^^bad::notifier_on_a_method));
    REFLEX_CONSTEVAL_THROWS_WITH("the signal told cannot notify p1: it has to be callable with no "
                                 "argument, or with one int",
                                 qtd::validate_properties(^^bad::notifier_of_another_type));
    REFLEX_CONSTEVAL_THROWS_WITH("the signal told cannot notify p1",
                                 qtd::validate_properties(^^bad::notifier_wanting_two));
    REFLEX_CONSTEVAL_THROWS_WITH("the signal told takes the value of p1, which is declared .read = "
                                 "false and has none to send",
                                 qtd::validate_properties(^^bad::notifier_of_the_unreadable));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the property p1 of colliding_signal generates the signal p1Changed, and the class "
        "declares one of that name; delete it, the generated one carries the value, or annotate it "
        "with qt::notifier<^^p1> below the property, or declare the property .notify = false",
        qtd::validate_properties(^^bad::colliding_signal));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "generates the signal p1Changed, and the class publishes a member function of that name",
        qtd::validate_properties(^^bad::colliding_slot));
    REFLEX_CONSTEVAL_THROWS_WITH("the signal told takes the value of p1 as int&, and a write has "
                                 "only a copy to send; take it by value or by const reference",
                                 qtd::validate_properties(^^bad::notifier_by_reference));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "with one int; naming::qt_style picked it by its name, so rename it or declare p1 .notify "
        "= false",
        qtd::validate_properties(^^bad::unwanted_notifier));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the signal openChanged of shadowing_signal has the name of the notify signal the "
        "inherited property open of locked generates, and no write emits it",
        qtd::validate_properties(^^bad::shadowing_signal));
    REFLEX_CONSTEVAL_THROWS_WITH("the inherited property open of locked generates",
                                 qtd::validate_properties(^^bad::shadowing_grandchild));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^redeclaring));
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^reusing_a_silent_name));
    REFLEX_CONSTEVAL_THROWS_WITH("the property value is notified by the declared signal told; "
                                 "connect to it, or call announce, instead",
                                 qtd::check_notifying(^^noted::value));
  }
}

/** @brief the message @p run dies with, in a child process, empty when it survives */
template <typename F> static auto fatal_message(F run) -> std::string
{
  int ends[2];
  REQUIRE(::pipe(ends) == 0);

  const pid_t child = ::fork();
  REQUIRE(child >= 0);
  if(child == 0)
  {
    static int report = ends[1];
    qInstallMessageHandler(
        [](QtMsgType type, QMessageLogContext const&, QString const& message)
        {
          if(type == QtFatalMsg)
          {
            const QByteArray text = message.toUtf8();
            const auto       sent = ::write(report, text.constData(), std::size_t(text.size()));
            ::_exit(sent == text.size() ? 3 : 4);
          }
        });
    run();
    ::_exit(0);
  }
  ::close(ends[1]);

  std::string text;
  char        buffer[256];
  for(ssize_t n = 0; (n = ::read(ends[0], buffer, sizeof(buffer))) > 0;)
  {
    text.append(buffer, std::size_t(n));
  }
  ::close(ends[0]);

  int status = 0;
  REQUIRE(::waitpid(child, &status, 0) == child);
  REQUIRE(WIFEXITED(status));
  CHECK(WEXITSTATUS(status) == (text.empty() ? 0 : 3));
  return text;
}

TEST_CASE("every reset path runs the resetter and notifies a change")
{
  resettable r;
  int        level = -1;
  int        calls = 0;
  QObject::connect(&r, &resettable::level, [&](int value) { level = value; ++calls; });

  r.set(r.level, 1);
  r.reset(r.level);
  CHECK(r.level == 7);
  CHECK(level == 7);
  CHECK(calls == 2);
  CHECK(r.heard == 2);

  r.reset(r.level);
  CHECK(calls == 2);
  CHECK(r.heard == 2);

  r.set(r.level, 2);
  r.resetProperty<"level">();
  CHECK(level == 7);

  r.set(r.level, 3);
  r.resetProperty<^^resettable::level>();
  CHECK(level == 7);

  r.set(r.level, 4);
  const QMetaObject& mo = resettable::staticMetaObject;
  REQUIRE(mo.property(mo.indexOfProperty("level")).reset(&r));
  CHECK(level == 7);
  CHECK(calls == 8);
}

TEST_CASE("a class with its own reset names the member through resetProperty")
{
  own_reset o;
  int       level = 0;
  QObject::connect(&o, &own_reset::level, [&level](int value) { level = value; });

  REQUIRE(QMetaObject::invokeMethod(&o, "reset"));
  CHECK(level == 7);
  o.set(o.level, 1);
  o.resetProperty(o.level);
  CHECK(level == 7);

  o.set(o.level, 1);
  o.resetLevel();
  CHECK(o.level == 7);
  CHECK(level == 1);
}

TEST_CASE("only a property with a resetter is resettable")
{
  const QMetaObject& mo = resettable::staticMetaObject;
  resettable         r;

  const auto other = mo.property(mo.indexOfProperty("other"));
  CHECK_FALSE(other.isResettable());
  CHECK_FALSE(other.reset(&r));

  const auto count = mo.property(mo.indexOfProperty("count"));
  CHECK(count.isResettable());
  CHECK_FALSE(count.isWritable());

  int counted = -1;
  QObject::connect(&r, &resettable::counted, [&counted](int value) { counted = value; });
  r.count = 4;
  REQUIRE(count.reset(&r));
  CHECK(r.count == 0);
  CHECK(counted == 0);

  r.reset(r.quiet);
  CHECK(r.quiet == 0);

  int hidden = 0;
  QObject::connect(&r, &resettable::propertyChanged<"hidden">, [&hidden] { ++hidden; });
  r.reset(r.hidden);
  r.reset(r.hidden);
  CHECK(hidden == 2);
}

TEST_CASE("an inherited property resets through the derived object")
{
  resettable_heir h;
  h.set(h.level, 1);
  h.set(h.own, 1);
  REQUIRE(QMetaObject::invokeMethod(&h, "clear"));
  CHECK(h.level == 7);
  CHECK(h.own == 5);

  h.set(h.level, 1);
  const QMetaObject& mo = *h.metaObject();
  REQUIRE(mo.property(mo.indexOfProperty("level")).reset(&h));
  CHECK(h.level == 7);

  h.set(h.level, 1);
  h.resetProperty<"level">();
  CHECK(h.level == 7);
}

TEST_CASE("the naming convention finds a resetter, and the listener of a read-only property")
{
  const QMetaObject& mo = styled_resetter::staticMetaObject;
  CHECK(mo.property(mo.indexOfProperty("level")).isResettable());
  CHECK_FALSE(mo.property(mo.indexOfProperty("fixed")).isResettable());

  styled_resetter s;
  s.reset(s.level);
  CHECK(s.level == 0);
  CHECK(s.heard == 1);
}

TEST_CASE("a reset that cannot be honoured is rejected by name")
{
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH("the resetter resetP1 must be callable with no argument",
                                 qtd::validate_properties(^^bad::resetter_with_argument));
    REFLEX_CONSTEVAL_THROWS_WITH("the resetter resetP1 needs p1 to change; drop its .constant = "
                                 "true",
                                 qtd::validate_properties(^^bad::resetter_of_a_constant));
    REFLEX_CONSTEVAL_THROWS_WITH("the resetter resetP1 names p1, which is a const member",
                                 qtd::validate_properties(^^bad::resetter_of_a_const));
    REFLEX_CONSTEVAL_THROWS_WITH("the property p1 already has a resetter, resetP1; keep one",
                                 qtd::validate_properties(^^bad::two_resetters));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the property p1 of styled_resetter_with_argument has no usable resetter: naming::qt_style "
        "looks for one callable with no argument",
        qtd::validate_properties(^^bad::styled_resetter_with_argument));
    REFLEX_CONSTEVAL_THROWS_WITH("the property other has no resetter",
                                 qtd::check_resettable(^^resettable, ^^resettable::other));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "observed has no resettable property of type int for reset(); give the property a "
        "qt::resetter",
        qtd::check_changeable(^^observed, ^^int, qtd::change::reset));
    REFLEX_CONSTEVAL_THROWS_WITH("reset() was called on a const resettable",
                                 qtd::check_mutable(^^resettable, true, qtd::change::reset));
  }
  CHECK(fatal_message(
            []
            {
              resettable r;
              r.reset(r.other);
            })
        == "reflex.qt: reset() on resettable was given a member that is not a resettable property "
           "of this object");
}

TEST_CASE("a member connection is found by disconnect and by fromSignal")
{
  observed o;
  int      calls = 0;
  QObject::connect(&o, &observed::first, [&calls] { ++calls; });

  CHECK(QMetaMethod::fromSignal(&observed::first).methodSignature() == "firstChanged(int)");
  REQUIRE(QObject::disconnect(&o, &observed::first, nullptr, nullptr));
  o.set(o.first, 1);
  CHECK(calls == 0);
}

TEST_CASE("set on a member that is not a property of the object is fatal and says so")
{
  const std::string expected =
      "reflex.qt: set() on observed was given a member that is not a writable property of this "
      "object";

  CHECK(fatal_message(
            []
            {
              observed o;
              o.set(o.plain, 1);
            })
        == expected);
  CHECK(fatal_message(
            []
            {
              observed o;
              int      copy = o.first;
              o.set(copy, 1);
            })
        == expected);
  CHECK(fatal_message(
            []
            {
              observed o;
              observed other;
              o.set(other.first, 1);
            })
        == expected);
}

TEST_CASE("a setter that leaves the value alone notifies nobody")
{
  settled s;
  int     calls = 0;
  QObject::connect(&s, &settled::capped, [&calls] { ++calls; });

  s.set(s.capped, 40);
  CHECK(calls == 1);
  CHECK(s.heard == 1);

  s.set(s.capped, 50);
  s.setProperty<"capped">(10);
  REQUIRE(s.setProperty("capped", 60));
  CHECK(calls == 1);
  CHECK(s.heard == 1);

  s.set(s.capped, 3);
  CHECK(calls == 2);
}

TEST_CASE("a setter whose effect cannot be compared notifies on every write")
{
  settled s;
  int     loose = 0;
  int     many  = 0;
  int     bare  = 0;
  int     sink  = 0;
  int     ratio = 0;
  QObject::connect(&s, &settled::loose, [&loose] { ++loose; });
  QObject::connect(&s, &settled::many, [&many] { ++many; });
  QObject::connect(&s, &settled::bare, [&bare] { ++bare; });
  QObject::connect(&s, &settled::propertyChanged<"sink">, [&sink] { ++sink; });
  QObject::connect(&s, &settled::ratio, [&ratio] { ++ratio; });

  for(int i = 0; i < 2; ++i)
  {
    s.set(s.loose, {1});
    s.set(s.many, {{1}});
    s.set(s.bare, {{1}});
    s.set(s.sink, 1);
    s.set(s.ratio, std::nan(""));
  }
  CHECK(loose == 2);
  CHECK(many == 2);
  CHECK(bare == 2);
  CHECK(sink == 2);
  CHECK(ratio == 2);
}

TEST_CASE("a setter that notifies by itself is counted next to the write")
{
  settled s;
  int     manual = 0;
  int     nested = 0;
  int     later  = 0;
  QObject::connect(&s, &settled::manual, [&manual] { ++manual; });
  QObject::connect(&s, &settled::nested, [&nested] { ++nested; });
  QObject::connect(&s, &settled::later, [&later](int value) { later = value; });

  s.set(s.manual, 1);
  CHECK(manual == 2);
  s.set(s.manual, 1);
  CHECK(manual == 3);

  s.set(s.nested, 20);
  CHECK(nested == 1);
  s.set(s.nested, 20);
  CHECK(nested == 1);

  s.set(s.later, 7);
  CHECK(later == 0);
  s.land();
  CHECK(later == 7);
}

TEST_CASE("a write nobody observes does not read the property")
{
  settled s;
  s.set(s.quiet, 4);
  CHECK(s.quiet == 4);
  CHECK(s.quiet_reads == 0);
}

TEST_CASE("two properties with setters bound both ways settle")
{
  settled a;
  settled b;
  QObject::connect(&a, &settled::capped, &b, &settled::capped);
  QObject::connect(&b, &settled::capped, &a, &settled::capped);

  a.set(a.capped, 40);
  CHECK(b.capped == 10);
  b.set(b.capped, 4);
  CHECK(a.capped == 4);
  CHECK(a.heard == 2);
  CHECK(b.heard == 2);
}

TEST_CASE("a property is the target of a connection")
{
  observed a;
  observed b;

  REQUIRE(QObject::connect(&a, &observed::first, &b, &observed::second));
  a.set(a.first, 3);
  CHECK(b.second == 3);

  int capped = 0;
  REQUIRE(QObject::connect(&a, &observed::first, &b, &observed::capped));
  REQUIRE(QObject::connect(&b, &observed::capped, [&capped](int value) { capped = value; }));
  a.set(a.first, 40);
  CHECK(b.capped == 10);
  CHECK(capped == 10);

  REQUIRE(QObject::connect(&a, &observed::second, &b, &observed::ratio));
  a.set(a.second, 6);
  CHECK(b.ratio == 6.0);

  REQUIRE(QObject::connect(&a, &observed::second, &b, &observed::sink));
  a.set(a.second, 7);
  CHECK(b.sink == 7);
}

TEST_CASE("two plain properties bound both ways settle")
{
  observed a;
  observed b;
  int      writes = 0;
  QObject::connect(&a, &observed::first, [&writes] { ++writes; });
  QObject::connect(&b, &observed::first, [&writes] { ++writes; });
  QObject::connect(&a, &observed::first, &b, &observed::first);
  QObject::connect(&b, &observed::first, &a, &observed::first);

  a.set(a.first, 5);
  CHECK(b.first == 5);
  CHECK(writes == 2);

  b.set(b.first, 6);
  CHECK(a.first == 6);
  CHECK(writes == 4);
}

/** @brief the one message Qt's logging gets while @p run runs */
template <typename F> static auto message_during(F run) -> QString
{
  static QStringList messages;
  messages.clear();
  const auto previous = qInstallMessageHandler(
      [](QtMsgType, QMessageLogContext const&, QString const& message)
      { messages.push_back(message); });
  run();
  qInstallMessageHandler(previous);
  REQUIRE(messages.size() == 1);
  return messages.front();
}

TEST_CASE("a delivery to a receiver of another class is dropped with a warning")
{
  locked other;

  mixed chained;
  QObject::connect(&chained, &mixed::sig, &other, &mixed::sig);
  CHECK(message_during([&] { chained.sig(1); })
        == "reflex.qt: a signal connected to a signal of mixed delivered nothing: the receiver is a "
           "locked, or is being destroyed and no longer a full object");

  observed source;
  QObject::connect(&source, &observed::first, &other, &observed::second);
  CHECK(message_during([&] { source.set(source.first, 1); })
        == "reflex.qt: a signal connected to a property of observed delivered nothing: the receiver is a "
           "locked, or is being destroyed and no longer a full object");
}

TEST_CASE("a base class deleting its children does not end the program")
{
  auto* const parent = new adopting_heir;
  auto* const child  = new QObject(parent);
  QObject::connect(child, &QObject::destroyed, parent, &adopting_heir::gone);

  CHECK(message_during([parent] { delete parent; })
            .startsWith("reflex.qt: a signal connected to a signal of adopting_heir delivered nothing: "
                        "the receiver is a QObject"));
}

TEST_CASE("a view is not compared after the setter freed what it pointed at")
{
  static_assert(qtd::is_view<std::string_view>);
  static_assert(qtd::is_view<std::span<int>>);
  static_assert(qtd::is_view<QStringView>);
  static_assert(qtd::is_view<QByteArrayView>);
  static_assert(qtd::is_view<QAnyStringView>);
  static_assert(qtd::is_view<QLatin1StringView>);
  static_assert(qtd::is_view<QUtf8StringView>);
  static_assert(not qtd::is_view<QString>);
  static_assert(not qtd::is_view<std::vector<int>>);

  viewing v;
  int     calls = 0;
  QObject::connect(&v, &viewing::title, [&calls] { ++calls; });
  v.set(v.title, "another text of the length that takes the heap");
  v.set(v.title, "another text of the length that takes the heap");
  CHECK(v.title == "another text of the length that takes the heap");
  CHECK(calls == 2);
}

TEST_CASE("announce of several members with a wrong one is fatal before anybody hears of it")
{
  const std::string expected =
      "reflex.qt: announce() on observed was given a member that is not an announceable property "
      "of this object";
  CHECK(fatal_message(
            []
            {
              observed a;
              observed b;
              QObject::connect(&a, &observed::first, [](int) { qFatal("announced"); });
              a.announce(a.first, b.first);
            })
        == expected);
  CHECK(fatal_message(
            []
            {
              observed a;
              QObject::connect(&a, &observed::first, [](int) { qFatal("announced"); });
              a.announce(a.first, a.plain);
            })
        == expected);
}

struct self_changing : reflex::qt::object<self_changing>
{
  [[= prop{.write = false}]] int   kept   = 0;
  [[= prop{}]] int                 open   = 0;
  [[= prop{.constant = true}]] int serial = 0;
  int                              plain  = 0;

  void wrong_second(int& member)
  {
    QObject::connect(this, &self_changing::kept, [](int) { qFatal("announced"); });
    change(kept, 1, member, 2);
  }
  void wrong_alone(int& member)
  {
    change(member, 2);
  }
};

TEST_CASE("change of a member that is not a changeable property is fatal before any write")
{
  const std::string expected =
      "reflex.qt: change() on self_changing was given a member that is not a changeable property "
      "of this object";
  CHECK(fatal_message([] { self_changing s; s.wrong_second(s.plain); }) == expected);
  CHECK(fatal_message([] { self_changing s; s.wrong_second(s.serial); }) == expected);
  CHECK(fatal_message([] { self_changing s, other; s.wrong_second(other.kept); }) == expected);
  CHECK(fatal_message([] { self_changing s; s.wrong_alone(s.plain); }) == expected);
}

TEST_CASE("set on a read-only property next to a writable one names change")
{
  CHECK(fatal_message([] { self_changing s; s.set(s.kept, 1); })
        == "reflex.qt: set() on self_changing was given kept, which is declared .write = false; "
           "the class writes it with change(member, value)");
}

TEST_CASE("a property target names what it cannot do")
{
  CHECK(fatal_message(
            []
            {
              observed a;
              observed b;
              QObject::connect(&a, &observed::first, &b, &observed::plain);
              a.set(a.first, 1);
            })
        == "reflex.qt: set() on observed was given a member that is not a writable property of "
           "this object");
}

TEST_CASE("a listener takes the value a read answers after the change")
{
  listening l;
  l.set(l.level, 4);
  l.set(l.level, 4);
  CHECK(l.levels == QList<int>{4});

  l.set(l.capped, 40);
  CHECK(l.last == 10.0);
  l.set(l.text, "typed");
  CHECK(l.heard == "typed");
  l.set(l.stepped, 5);
  CHECK(l.steps == 5);

  l.set(l.sink, 7);
  CHECK(l.sunk == -1);
}

TEST_CASE("one function listens to several properties and resets several")
{
  sharing_accessors s;
  s.set(s.x, 1);
  s.set(s.y, 1);
  s.set(s.name, "n");
  CHECK(s.any == 3);

  const QMetaObject& mo = sharing_accessors::staticMetaObject;
  CHECK(mo.property(mo.indexOfProperty("x")).isResettable());
  CHECK(mo.property(mo.indexOfProperty("y")).isResettable());
  s.reset(s.y);
  CHECK(s.y == 0);
  CHECK(s.any == 4);
}

TEST_CASE("a listener's unrelated default argument is left alone")
{
  sharing_accessors s;
  s.set(s.flag, 4);
  CHECK(s.flags == 1);
  CHECK_FALSE(s.forced);
}

TEST_CASE("a listener runs wherever something can change the property")
{
  silent_listener s;
  s.set(s.p1, 4);
  CHECK(s.heard == 4);
  s.reset(s.count);
  CHECK(s.cleared == 1);
}

TEST_CASE("the convention finds a listener taking the value, and prefers it")
{
  ported_listener p;
  p.set(p.value, 3);
  CHECK(p.seen == 3);
  REQUIRE(QMetaObject::invokeMethod(&p, "onValueChanged", Q_ARG(int, 9)));
  CHECK(p.seen == 9);

  p.set(p.both, 6);
  CHECK(p.given == 6);
  CHECK_FALSE(p.bare);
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

TEST_CASE("a conventional overload set resolves to the accessor that fits")
{
  overloaded o;

  REQUIRE(o.setProperty("first", 4));
  CHECK(o.first == 5);
  REQUIRE(o.setProperty("second", 4));
  CHECK(o.second == 5);
  CHECK(o.property("second").toInt() == 5);

  REQUIRE(o.setProperty("name", QStringLiteral("n")));
  CHECK(o.property("name").toString() == "n");
  CHECK(o.moves == 0);
  CHECK(o.mutable_reads == 0);

  REQUIRE(o.setProperty("flagged", QStringLiteral("f")));
  CHECK(o.flagged == "f");
  REQUIRE(o.setProperty("viewed", QStringLiteral("v")));
  CHECK(o.viewed == "v");

  o.setProperty<"silent">(3);
  CHECK(o.silent_changes == 1);

  REQUIRE(o.setProperty("counted", 2));
  CHECK(overloaded::last_counted == 2);
  CHECK(o.counted == 0);
  CHECK(o.property("counted").toInt() == 20);
}

TEST_CASE("a read answers the property's type whatever the getter returns")
{
  overloaded o;
  o.ratio = 2.5;
  static_assert(std::is_same_v<decltype(o.property<"ratio">()), double>);
  CHECK(o.property<"ratio">() == 2.0);
  CHECK(o.property("ratio").metaType() == QMetaType::fromType<double>());
  CHECK(o.property("ratio").toDouble() == 2.0);

  converting c;
  REQUIRE(c.setProperty("ratio", 3.5));
  CHECK(c.ratio == 3.5);
  CHECK(c.changes == 1);
  static_assert(std::is_same_v<decltype(c.property<"ratio">()), double>);
  CHECK(c.property("ratio").toDouble() == 3.0);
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

  const QList<QByteArray> expected{"sig(int)", "beforeChanged(int)", "afterChanged(int)", "tick()"};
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
  CHECK(mo.method(mo.methodOffset()).methodSignature() == QByteArrayLiteral("openChanged(int)"));

  constant_alone o;
  CHECK(not o.setProperty("fixed", 9));
  CHECK(o.fixed == 3);
}

namespace published_name
{
namespace qt = reflex::qt;

struct car : qt::object<car>
{
  [[= qt::prop{.name = "speed"}]] int         m_speed = 1;
  [[= qt::prop{.name = "default"}]] int       m_default = 2;
  [[= qt::prop{.write = false, .name = "id"}]] int m_id = 3;

  [[= qt::resetter<^^m_speed>]] void stop()
  {
    m_speed = 0;
  }
  [[= qt::listener<^^m_speed>]] void heard(int value)
  {
    last = value;
  }

  int last = 0;
};
struct racer : qt::object<racer, car>
{
  [[= qt::prop{.name = "boost"}]] int m_boost = 4;
};
struct shadowing : qt::object<shadowing, car>
{
  [[= qt::prop{.name = "speed"}]] int m_own_speed = 5;
};

struct wheel : qt::gadget<wheel>
{
  [[= qt::prop{.name = "size"}]] int m_size = 6;
};
struct [[= qt::publish]] tyre : wheel
{
  [[= qt::prop{.name = "grip"}]] int m_grip = 7;
};

struct [[= qt::naming::qt_style]] styled : qt::object<styled>
{
  [[= qt::prop{.name = "speed"}]] int m_speed = 1;

  int getSpeed() const
  {
    return m_speed;
  }
  void setSpeed(int value)
  {
    m_speed = value * 2;
  }
  void resetSpeed()
  {
    m_speed = 0;
  }
  void onSpeedChanged(int value)
  {
    last = value;
  }
  signal<int> speedChanged{this};

  int last = 0;
};

struct [[= qt::naming::qt_style]] kept_signal : qt::object<kept_signal>
{
  [[= qt::prop{.name = "speed"}]] int m_speed = 0;
  [[= qt::notifier<^^m_speed>]] signal<int> m_speedChanged{this};

  [[= qt::prop{.name = "gear"}]] int   gauge = 0;
  [[= qt::prop{.name = "gauge"}]] int  m_gauge = 0;
  signal<int>                          gaugeChanged{this};

  [[= qt::prop{.notify = false, .name = "silent"}]] int m_silent = 0;
  signal<int>                                          m_silentChanged{this};
};

struct dollar : qt::object<dollar>
{
  [[= qt::prop{}]] int a$b = 1;
};

namespace bad
{
struct spaced : qt::object<spaced>
{
  [[= qt::prop{.name = "my speed"}]] int m_speed = 0;
};
struct digit_first : qt::object<digit_first>
{
  [[= qt::prop{.name = "2nd"}]] int m_second = 0;
};
struct twice : qt::object<twice>
{
  [[= qt::prop{}]] int                 speed   = 0;
  [[= qt::prop{.name = "speed"}]] int m_speed = 0;
};
struct [[= qt::naming::qt_style]] stale_signal : qt::object<stale_signal>
{
  [[= qt::prop{.name = "speed"}]] int m_speed = 0;

  signal<int> m_speedChanged{this};
};
struct stale_unstyled : qt::object<stale_unstyled>
{
  [[= qt::prop{.name = "speed"}]] int m_speed = 0;

  signal<int> m_speedChanged{this};
};
struct taken_signal : qt::object<taken_signal>
{
  [[= qt::prop{.name = "speed"}]] int m_speed = 0;

  signal<int> speedChanged{this};
};
}
}

TEST_CASE("a property is published under the name its annotation gives")
{
  using namespace published_name;
  const QMetaObject& mo = car::staticMetaObject;
  CHECK(mo.indexOfProperty("m_speed") == -1);
  CHECK(mo.indexOfSignal("speedChanged(int)") >= 0);
  CHECK(mo.indexOfSignal("m_speedChanged(int)") == -1);
  CHECK(mo.indexOfProperty("default") >= 0);
  CHECK(not mo.property(mo.indexOfProperty("id")).isWritable());

  car c;
  int by_member = 0;
  int by_name   = 0;
  REQUIRE(QObject::connect(&c, &car::m_speed, [&](int value) { by_member = value; }));
  REQUIRE(QObject::connect(
      &c, &car::propertyChanged<"speed">, [&](int value) { by_name = value; }));
  const QMetaObject::Connection chained = QObject::connect(&c, &car::m_speed, &c, &car::m_default);
  REQUIRE(chained);

  c.set(c.m_speed, 30);
  CHECK(by_member == 30);
  CHECK(by_name == 30);
  CHECK(c.last == 30);
  CHECK(c.m_default == 30);

  c.setProperty<"speed">(40);
  CHECK(c.property<"speed">() == 40);
  CHECK(by_member == 40);
  CHECK(c.QObject::setProperty("speed", 50));
  CHECK(c.QObject::property("speed").toInt() == 50);
  CHECK(by_name == 50);
  c.setProperty<^^car::m_speed>(60);
  CHECK(c.property<^^car::m_speed>() == 60);

  c.resetProperty<"speed">();
  CHECK(c.m_speed == 0);
  CHECK(by_member == 0);
}

TEST_CASE("a derived class reaches the published name, and can take it over")
{
  using namespace published_name;
  racer r;
  int   seen = 0;
  REQUIRE(QObject::connect(&r, &racer::m_speed, [&](int value) { seen = value; }));
  r.set(r.m_speed, 8);
  r.setProperty<"boost">(9);
  CHECK(seen == 8);
  CHECK(r.property<"speed">() == 8);
  CHECK(r.m_boost == 9);
  r.car::propertyChanged<"speed">(11);
  CHECK(seen == 11);
  r.propertyChanged<"speed">(12);
  CHECK(seen == 12);

  shadowing s;
  s.setProperty<"speed">(12);
  CHECK(s.m_own_speed == 12);
  CHECK(s.m_speed == 1);
  CHECK(s.QObject::property("speed").toInt() == 12);
}

TEST_CASE("a gadget and a published struct publish a name of their own")
{
  using namespace published_name;
  tyre t;
  t.set(t.m_grip, 8);
  t.setProperty<"size">(9);
  t.setProperty<"grip">(t.property<"grip">() + 1);
  CHECK(t.m_size == 9);
  CHECK(t.m_grip == 9);

  const QMetaObject& mo = qt::meta_object_of<tyre>();
  CHECK(mo.property(mo.indexOfProperty("size")).readOnGadget(&t).toInt() == 9);
  CHECK(mo.property(mo.indexOfProperty("grip")).writeOnGadget(&t, 10));
  CHECK(t.m_grip == 10);
}

TEST_CASE("qt_style looks for accessors of the published name")
{
  using namespace published_name;
  styled s;
  int    seen = 0;
  REQUIRE(QObject::connect(&s, &styled::speedChanged, [&](int value) { seen = value; }));
  s.set(s.m_speed, 5);
  CHECK(s.m_speed == 10);
  CHECK(s.last == 10);
  CHECK(seen == 10);
  s.reset(s.m_speed);
  CHECK(s.m_speed == 0);
}

TEST_CASE("a published name that cannot be used is rejected")
{
  using namespace published_name;
  namespace detail = reflex::qt::detail;
  consteval
  {
    REFLEX_CONSTEVAL_THROWS_WITH(
        "m_speed is published as \"my speed\", which is no identifier; use letters, digits and "
        "underscores",
        detail::validate_properties(^^published_name::bad::spaced));
    REFLEX_CONSTEVAL_NOTHROW(detail::validate_properties(^^dollar));
    REFLEX_CONSTEVAL_NOTHROW(detail::validate_properties(^^kept_signal));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the signal m_speedChanged of stale_signal is named after the member m_speed, which is "
        "published as speed, and no write emits it; rename it to speedChanged, or annotate it with "
        "qt::notifier<^^m_speed>",
        detail::validate_properties(^^published_name::bad::stale_signal));
    REFLEX_CONSTEVAL_THROWS_WITH("the signal m_speedChanged of stale_unstyled is named after",
                                 detail::validate_properties(^^published_name::bad::stale_unstyled));
    REFLEX_CONSTEVAL_THROWS_WITH("published as \"2nd\", which is no identifier",
                                 detail::validate_properties(^^published_name::bad::digit_first));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "speed and m_speed of twice are both published as speed; give one of them another name",
        detail::validate_properties(^^published_name::bad::twice));
    REFLEX_CONSTEVAL_THROWS_WITH("speedChanged", detail::validate_properties(^^published_name::bad::taken_signal));
    REFLEX_CONSTEVAL_THROWS_WITH("m_speed of car is published as speed; write <\"speed\">",
                                 detail::required_member_named(^^car, "m_speed"));
    REFLEX_CONSTEVAL_THROWS_WITH("m_speed of racer is published as speed; write <\"speed\">",
                                 detail::required_member_named(^^racer, "m_speed"));
    REFLEX_CONSTEVAL_THROWS_WITH("m_speed of car is published as speed; write <\"speed\">",
                                 detail::required_property_named(^^car, "m_speed"));
    REFLEX_CONSTEVAL_THROWS_WITH("m_speed of racer is published as speed; write <\"speed\">",
                                 detail::required_property_named(^^racer, "m_speed"));
  }
  static_assert(reflex::qt::prop{true, false}.write == false);
}
