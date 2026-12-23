#pragma once

#include <QtCore/qflags.h>

/** @file
 *
 * Types both sides of the metatypes cross-check name in a signature. moc echoes
 * and normalizes a type it never parses, so one definition serves the pair.
 */

/** @brief a class template whose members have to be spelled with their scope */
template <typename T> struct shape_box
{
  enum class mode
  {
    slow,
    fast
  };

  enum bit
  {
    none = 0,
    one  = 1
  };

  using bits = QFlags<bit>;

  struct part
  {
    T held{};
  };
};

/** @brief a class template taking a template */
template <template <typename> typename Container> struct shape_of
{
};
