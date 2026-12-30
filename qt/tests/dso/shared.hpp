#pragma once

#include <reflex/qt.hpp>

#include <QtCore/qobject.h>
#include <QtCore/qstring.h>
#include <QtCore/qvariant.h>

namespace qt = reflex::qt;

/** @file
 *
 * The class the shared library test passes between two binaries, both built with
 * `-fvisibility=hidden`. The attribute is what gives them one `staticMetaObject`.
 * `Q_DECL_EXPORT` would not: it can mean protected visibility.
 */
#define DSO_TEST_API __attribute__((visibility("default")))

namespace [[= qt::publish]] dso_test
{
enum class state
{
  off,
  on = 4
};

/** @brief a property over an enumeration of the namespace, which the program adds others to */
struct DSO_TEST_API lamp : qt::object<lamp>
{
  [[= qt::prop{}]] state shines = state::on;
};

/** @brief a new @ref lamp, owned by the caller */
DSO_TEST_API QObject* make_lamp();

/** @brief the name the library reads for @ref lamp::shines, empty when Qt knows no enumeration */
DSO_TEST_API QString lamp_seen_by_library(QObject* object);

/** @brief created by the library, cast and observed by the program */
struct DSO_TEST_API counter : qt::object<counter>
{
  signal<int> bumped{this};

  [[= qt::prop{}]] int value = 0;

  [[= qt::slot]] void bump()
  {
    set(value, value + 1);
    bumped(value * 10);
  }
};

/** @brief written by the library, followed by classes of the program */
struct DSO_TEST_API ground : qt::object<ground>
{
  [[= qt::prop{}]] int                  level = 0;
  [[= qt::prop{.notify = false}]] int   quiet = 0;
  [[= qt::prop{}, = qt::depends<^^level>]] int range() const
  {
    return 10 * level;
  }

  [[= qt::prop{}]] int gauge   = 0;
  [[= qt::prop{}]] int refused = 0;

  /** @brief refuses every value, and tells @ref refused while the member holds it */
  [[= qt::setter<^^gauge>]] void setGauge(int value);

  [[= qt::prop{}, = qt::depends<^^gauge, ^^refused>]] int sum() const
  {
    return gauge + refused;
  }

  [[= qt::prop{}]] int kept = 0;

  /** @brief announces the value itself, with `change` */
  [[= qt::setter<^^kept>]] void setKept(int value);

  void fill(int to_gauge);
  void keep(int to_kept);
  void raise(int to_level);
  void both(int to_level, int to_quiet);
  void tell();
};

/** @brief follows a @ref ground, or another of its kind, which either binary puts in place */
struct DSO_TEST_API follower : qt::object<follower>
{
  [[= qt::prop{}]] ground*   on = nullptr;
  qt::follow<^^on>           on_link{this};
  [[= qt::prop{}]] follower* peer = nullptr;
  qt::follow<^^peer>         peer_link{this};

  [[= qt::prop{}, = qt::depends<qt::through<^^on, "level">, qt::through<^^peer, "seen">>]] int
      seen() const
  {
    return on != nullptr ? on->level : peer != nullptr ? peer->seen() : -1;
  }

  void lead(ground* to_on);
  void join(follower* to_peer);
};

/** @brief a new @ref follower, owned by the caller */
DSO_TEST_API follower* make_follower();

/** @brief a struct published by annotation, crossing inside a `QVariant` */
struct [[= qt::publish]] DSO_TEST_API reading
{
  [[= qt::prop{}]] int level = 0;
};

/** @brief a gadget the program extends */
struct DSO_TEST_API mark : qt::gadget<mark>
{
  [[= qt::prop{}]] int place = 0;
};

/** @brief a @ref reading boxed by the library */
DSO_TEST_API QVariant make_reading(int level);

/** @brief the level the library reads through the metaobject of @p boxed, -1 for another type */
DSO_TEST_API int level_seen_by_library(QVariant const& boxed);

/** @brief the metaobject of @ref reading as the library sees it */
DSO_TEST_API const QMetaObject* reading_metaobject();

/** @brief the metaobject of @ref mark as the library sees it */
DSO_TEST_API const QMetaObject* mark_metaobject();

/** @brief the @ref mark::place the library reads from @p boxed, converted to a @ref mark */
DSO_TEST_API int place_seen_by_library(QVariant const& boxed);

/** @brief a new @ref counter, owned by the caller */
DSO_TEST_API QObject* make_counter();

/** @brief whether the library's own `qobject_cast` admits @p object */
DSO_TEST_API bool library_casts(QObject* object);

/** @brief bumps @p object, a @ref counter, from the library's code */
DSO_TEST_API void bump_from_library(QObject* object);
} // namespace dso_test
