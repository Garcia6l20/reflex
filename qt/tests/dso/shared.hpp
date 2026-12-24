#pragma once

#include <reflex/qt.hpp>

#include <QtCore/qobject.h>
#include <QtCore/qvariant.h>

namespace qt = reflex::qt;

/** @file
 *
 * The class the shared library test passes between two binaries, both built with
 * `-fvisibility=hidden`. The attribute is what gives them one `staticMetaObject`.
 * `Q_DECL_EXPORT` would not: it can mean protected visibility.
 */
#define DSO_TEST_API __attribute__((visibility("default")))

namespace dso_test
{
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
