#pragma once

#ifndef REFLEX_EXPORT
#define REFLEX_EXPORT
#endif

REFLEX_EXPORT namespace reflex::serde::toml
{
  /**
   * @brief Whether a type that is one value is a table in TOML, as a `std::map` is.
   *
   * An aggregate and a map of the standard library are tables already and need no opt-in.
   *
   * Specialize it to `true` beside serde::is_single_value, for a map of another library whose
   * overloads write and read a `std::map`. A member of that type then gets a `[header]`, and is
   * read from headers and from dotted keys as well as from an inline table.
   *
   * The reader reaches an entry with `map[key]`, which has to give a reference and to add an entry
   * that is not there. The type of the key is `T::key_type`. An overload that writes a value and
   * no table throws when it is written.
   */
  template <typename T> inline constexpr bool is_table = false;

  namespace detail
  {
  /** @brief Whether is_table is on for @p T by the header of its default overloads, under
   * `tag_default_t`. An overload of the user under `tag_t` then takes the type out of the tables.
   */
  template <typename T> inline constexpr bool is_library_table = false;
  } // namespace detail
}
