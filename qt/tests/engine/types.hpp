#pragma once

#include <reflex/qt/qml.hpp>

#include <QtCore/qobject.h>

namespace qt = reflex::qt;

/** @file
 *
 * The types the engine test publishes to QML. They exist to be built by a real
 * `QQmlApplicationEngine`, which is the only thing that reads a property cache
 * over a reflex class: `qmltyperegistrar` and `qmllint` accept shapes the
 * engine then refuses.
 */
namespace [[= qt::publish, = qt::qml{.name = "Engine"}]] engine_test
{
enum class Gear
{
  low,
  top = 4
};
enum Paint
{
  Matt = 1,
  Gloss
};

/** @brief a QML value type published without a base, by `make_gadget` below */
struct [[= qt::qml{.name = "vec2"}]] vec2
{
  [[= qt::prop{}]] int dx = 0;
  [[= qt::prop{}]] int dy = 0;

  [[= qt::invocable]] int norm2() const
  {
    return dx * dx + dy * dy;
  }
};

/** @brief a QML value type published by annotation, which QML writes member by member */
struct [[= qt::publish]] [[= qt::qml{.name = "extent", .structured = false}]] extent
{
  [[= qt::prop{}]] int width = 0;

  [[= qt::invocable]] int area() const
  {
    return width * width;
  }
};

/** @brief a QML value type extending another */
struct [[= qt::qml{.name = "crate"}]] crate : qt::gadget<crate, extent>
{
  [[= qt::prop{}]] int depth = 0;
};

/** @brief a published struct extending a published one */
struct [[= qt::publish]] [[= qt::qml{.name = "lid"}]] lid : extent
{
  [[= qt::prop{}]] int height = 0;
};

/** @brief a published struct extending a gadget */
struct [[= qt::publish]] [[= qt::qml{.name = "chest"}]] chest : crate
{
  [[= qt::prop{}]] int height = 0;
};
}

consteval
{
  qt::make_gadget(^^engine_test::vec2);
}

namespace engine_test
{
/** @brief a value type that QML writes member by member, over one it writes as a whole */
struct [[= qt::qml{.name = "marker", .structured = false}]] marker : qt::gadget<marker, vec2>
{
  [[= qt::prop{}]] int color = 0;
};

/** @brief the one type `Main.qml` instantiates, published as `Probe` */
class [[= qt::qml{.name = "Probe"}]] probe : public qt::object<probe>
{
  friend qt::access<probe>;

public:
  using qt::object<probe>::object;

  /** @brief what @ref ping carries, written from QML */
  [[= qt::prop{}]] int level = 0;

  /** @brief written and compared in QML through the name of the namespace */
  [[= qt::prop{}]] Gear running = Gear::low;

  [[= qt::invocable]] bool in_gear(Gear value) const
  {
    return value == running;
  }

  /** @brief an adopted gadget reached as a QML value type */
  [[= qt::prop{}]] vec2 offset{3, 4};

  /** @brief an annotated struct reached as a QML value type */
  [[= qt::prop{}]] extent size{6};

  /** @brief a value type that does not follow the one it extends */
  [[= qt::prop{}]] marker mark;

  /** @brief takes a value type that QML writes in place */
  [[= qt::invocable]] int norm2_of(vec2 const& v) const
  {
    return v.norm2();
  }

  /** @brief a gadget whose QML reads go through its base as well */
  [[= qt::prop{}]] crate box{{{6}}, 7};

  /** @brief a published struct whose QML reads go through a published base */
  [[= qt::prop{}]] lid cover{{2}, 3};

  /** @brief a published struct whose QML reads go through two bases */
  [[= qt::prop{}]] chest trunk{{{{2}}, 3}, 4};

  /** @brief a property QML knows as `speed` */
  [[= qt::prop{.name = "speed"}]] int m_speed = 3;

  /** @brief computed from @ref m_speed, with a setter that writes it */
  [[= qt::prop{}]] int doubleSpeed() const
  {
    return 2 * m_speed;
  }
  [[= qt::setter<^^doubleSpeed>]] void setDoubleSpeed(int value)
  {
    set(m_speed, value / 2);
  }

  /** @brief follows @ref m_speed and @ref level, with no write of its own */
  [[= qt::prop{}, = qt::depends<^^m_speed, ^^level>]] int reachable() const
  {
    return m_speed * 100 + level;
  }

  /** @brief Raises @ref level by one from C++. */
  [[= qt::invocable]] void raise()
  {
    set(level, level + 1);
    set(gauge, gauge + 1);
  }

  /** @brief Emits @ref pinged with @ref level plus one. */
  [[= qt::invocable]] void ping()
  {
    pinged(level + 1);
  }

  /** @brief @p value plus one, taken by reference and published by value */
  [[= qt::invocable]] int next(int& value) const
  {
    return ++value;
  }

  /** @brief a property whose setter stops at ten */
  [[= qt::prop{}]] int limited = 0;

  [[= qt::setter<^^limited>]] void setLimited(int value)
  {
    limited = value > 10 ? 10 : value;
  }

  /** @brief what QML's `undefined` runs */
  [[= qt::resetter<^^limited>]] void resetLimited()
  {
    limited = 3;
  }

  /** @brief a property notified by the declared @ref gaugeChanged */
  [[= qt::prop{}]] int gauge = 0;

  [[= qt::notifier<^^gauge>]] signal<int> gaugeChanged{this};

private:
  signal<int> pinged{this};
};

/** @brief a class template, published to QML through @ref int_holder
 *
 * moc cannot parse an instantiation, so a `Q_OBJECT` template is a link error.
 * The metaobject here comes from reflection over `holder<T>` itself.
 */
template <typename T> class holder : public qt::object<holder<T>>
{
  using base = qt::object<holder<T>>;

public:
  template <typename... Args> using signal = typename base::template signal<Args...>;

  using base::base;

  [[= qt::prop{}]] T value{};

  /** @brief Emits @ref doubled with @ref value twice over. */
  [[= qt::invocable]] void twice()
  {
    doubled(value + value);
  }

  signal<T> doubled{this};
};

/** @brief `holder<int>` under a name QML can spell */
class [[= qt::qml{.name = "IntHolder"}]] int_holder : public qt::object<int_holder, holder<int>>
{
public:
  using qt::object<int_holder, holder<int>>::object;
};
} // namespace engine_test
