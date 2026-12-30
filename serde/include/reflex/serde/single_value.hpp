#pragma once

#ifndef REFLEX_EXPORT
#define REFLEX_EXPORT
#endif

#ifndef REFLEX_MODULE
#include <reflex/concepts.hpp>
#include <reflex/derive.hpp>
#include <reflex/format.hpp>
#include <reflex/meta.hpp>
#include <reflex/parse.hpp>
#include <reflex/visit.hpp>

#include <string>
#include <type_traits>
#endif

REFLEX_EXPORT namespace reflex::serde
{
  /**
   * @brief Whether a type is one value, for its own overloads to write and read.
   *
   * Specialize it to `true` for a type a backend would take apart or not know, such as the string,
   * the date or the hash map of another library. Every backend then leaves the type to its
   * `serialize` and `deserialize` overloads, as a member and as an element too, and a missing one
   * is a compile error, also for a type with a formatter. It has no effect on a string type, on a
   * std::optional and on a type reflex::visit opens.
   */
  template <typename T> inline constexpr bool is_single_value = false;

  namespace detail
  {
  /** @brief A type no backend looks into, see is_single_value. */
  template <typename T>
  concept opaque_c = is_single_value<std::remove_cvref_t<T>>
                 and not str_c<T>
                 and not optional_c<std::remove_cvref_t<T>>
                 and not visitable_c<T>;

  /** @brief A range every backend writes as a sequence. */
  template <typename T>
  concept sequence_c = seq_c<T> and not opaque_c<T>;

  /** @brief A map every backend writes entry by entry. */
  template <typename T>
  concept entries_c = map_c<T> and not opaque_c<T>;

  /** @brief A pair every backend writes as one entry. */
  template <typename T>
  concept entry_c = pair_c<T> and not opaque_c<T>;

  /** @brief An aggregate a backend may take apart. */
  template <typename T>
  concept members_c = aggregate_c<T> and not opaque_c<T>;

  /** @brief A type a backend writes through its formatter. */
  template <typename T>
  concept formatted_c = derives_c<T, derive_t<Format>> and not opaque_c<T>;

  /** @brief A type a backend reads through its parser. */
  template <typename T>
  concept parsed_c = derives_c<T, derive_t<Parse>> and not opaque_c<T>;

  template <typename T> consteval std::string opaque_error(char const* cpo)
  {
    return std::string(display_string_of(dealias(^^T)))
         + " has serde::is_single_value on and no "
         + cpo
         + " overload for this backend";
  }
  } // namespace detail
}
