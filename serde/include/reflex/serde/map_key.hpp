#pragma once

#ifndef REFLEX_EXPORT
#define REFLEX_EXPORT
#endif

#ifndef REFLEX_MODULE
#include <algorithm>
#include <filesystem>
#include <string>
#include <string_view>
#endif

REFLEX_EXPORT namespace reflex::serde
{
  /**
   * @brief How a type becomes a map key, and how it is read back.
   *
   * A document has text for a key, whatever the format. Specialize it for a type that is no text
   * itself, with two static functions:
   *
   * - `to_text(T const&)` returns the text, as a `std::string` or a `std::string_view`
   * - `from_text(std::string_view)` returns the key, as a `T`, or as a `std::optional<T>` that is
   *   empty for text that names no key
   *
   * Every backend that has maps uses it for both directions, before any overload and any formatter.
   * Text that `from_text` takes and `to_text` would write another way is an error.
   */
  template <typename T> struct map_key;

  /** @brief A path as a key: its UTF-8 text as it is, with `/` between its parts on every system.
   */
  template <> struct map_key<std::filesystem::path>
  {
    static std::string to_text(std::filesystem::path const& key)
    {
      const std::u8string text = key.u8string();
      std::string         result(text.begin(), text.end());
      if constexpr(std::filesystem::path::preferred_separator != '/')
      {
        std::ranges::replace(result, '\\', '/');
      }
      return result;
    }
    static std::filesystem::path from_text(std::string_view text)
    {
      return std::u8string(text.begin(), text.end());
    }
  };
}
