#pragma once

#include <reflex/qt.hpp>

#include <QtCore/qflags.h>

namespace qt = reflex::qt;

/** @file
 *
 * A namespace that publishes its enumerations. `more-kinds.hpp` reopens it, and
 * one translation unit of the test includes both where the other has this one
 * alone.
 */
namespace[[= qt::publish, = qt::qml{.name = "Yard"}]] yard
{
enum class kind
{
  gun,
  frost = 5
};
enum weight : unsigned char
{
  light,
  heavy
};
enum trait
{
  slow   = 1,
  splash = 2
};
using traits = QFlags<trait>;

enum class[[= qt::skip]] hidden
{
  nothing
};

namespace inner
{
enum class silent
{
  nothing
};
} // namespace inner

/** @brief `aliases.hpp` declares two `QFlags` aliases over it */
enum tone
{
  dark   = 1,
  bright = 2
};

struct painter : qt::object<painter>
{
  [[= qt::prop{}]] QFlags<tone> uses = bright;
};

struct carrier : qt::object<carrier>
{
  [[= qt::prop{}]] kind   what = kind::frost;
  [[= qt::prop{}]] kind   next = kind::gun;
  [[= qt::prop{}]] weight load = heavy;
  [[= qt::prop{}]] traits does = splash;

  [[= qt::prop{}]] hidden        unseen = hidden::nothing;
  [[= qt::prop{}]] inner::silent deeper = inner::silent::nothing;

  signal<kind, traits> built{this};

  [[= qt::slot]] void take(kind value)
  {
    set(what, value);
  }

  [[= qt::invocable]] kind swap(kind value)
  {
    const kind before = what;
    set(what, value);
    return before;
  }
};
} // namespace yard

namespace[[= qt::publish, = qt::qml{.name = "Yard"}]] yard
{
enum class phase
{
  day,
  night
};
} // namespace yard
