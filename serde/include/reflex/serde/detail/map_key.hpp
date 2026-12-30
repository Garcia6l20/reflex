#pragma once

#ifndef REFLEX_EXPORT
#define REFLEX_EXPORT
#endif

#ifndef REFLEX_MODULE
#include <reflex/concepts.hpp>
#include <reflex/enum.hpp>
#include <reflex/parse.hpp>
#include <reflex/visit.hpp>

#include <algorithm>
#include <charconv>
#include <concepts>
#include <cstddef>
#include <format>
#include <meta>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#endif

#include <reflex/serde/map_key.hpp>
#include <reflex/serde/single_value.hpp>

REFLEX_EXPORT namespace reflex::serde::detail
{
  template <typename K>
  concept integer_key_c = std::integral<K>
                      and not std::same_as<K, wchar_t>
                      and not std::same_as<K, char8_t>
                      and not std::same_as<K, char16_t>
                      and not std::same_as<K, char32_t>;

  template <typename K>
  concept enum_key_c = enum_c<K> and not std::same_as<K, std::byte>;

  /** @brief A map key with a serde::map_key of its own. */
  template <typename K>
  concept hooked_key_c = requires { sizeof(serde::map_key<K>); };

  /** @brief A map key that is no text itself and has one text form, see key_text. */
  template <typename K>
  concept coded_key_c = hooked_key_c<K> or integer_key_c<K> or enum_key_c<K>;

  /** @brief A map key written as a decimal number. */
  template <typename K>
  concept decimal_key_c = integer_key_c<K>
                      and not hooked_key_c<K>
                      and not std::same_as<K, bool>
                      and not std::same_as<K, char>;

  /** @brief A map key a reader can make from the text of a document. */
  template <typename K>
  concept readable_key_c =
      coded_key_c<K> or (str_c<K> and std::constructible_from<K, std::string_view>);

  /** @brief A map no reader can fill, for the type of its keys. */
  template <typename T>
  concept unreadable_map_c = entries_c<T>
                         and not members_c<T>
                         and not str_c<T>
                         and not readable_key_c<typename T::key_type>;

  template <typename K> consteval std::string key_type_error()
  {
    const std::string name{display_string_of(dealias(^^K))};
    if constexpr(str_c<K>)
    {
      return name
           + " is a map key for writing only, no reader can make one from text. Read the keys as"
             " std::string";
    }
    return name
         + " cannot be a map key: a key is a string, an integer, a bool, a char, an enum or a type"
           " with a serde::map_key. Specialize serde::map_key<"
         + name
         + ">, or convert the keys to std::string";
  }

  template <typename K> consteval std::string overridden_key_error()
  {
    const std::string name{display_string_of(dealias(^^K))};
    if constexpr(not enum_key_c<K>)
    {
      return name
           + " cannot be a map key: it has a serialize overload of its own, and a key is the text "
             "it"
             " converts to. Specialize serde::map_key<"
           + name
           + ">, or convert the keys to std::string";
    }
    return name
         + " cannot be a map key: it has a serialize overload of its own, and a key is read back by"
           " the name of its enumerator. Specialize serde::map_key<"
         + name
         + ">, drop the overload for derive(Format, Parse), or convert the keys to std::string";
  }

  /** @brief Whether the serde::map_key of @p K has both functions. */
  template <hooked_key_c K> consteval bool complete_hook()
  {
    return requires(K const& key, std::string_view text) {
      std::string_view(serde::map_key<K>::to_text(key));
      { serde::map_key<K>::from_text(text) } -> std::convertible_to<std::optional<K>>;
    };
  }

  template <typename K> consteval std::string hook_error()
  {
    const std::string name{display_string_of(dealias(^^K))};
    return "serde::map_key<"
         + name
         + "> needs a static to_text("
         + name
         + " const&) that returns text, and a static from_text(std::string_view) that returns a "
         + name
         + " or a std::optional of it";
  }

  template <typename K>
  inline constexpr std::string_view key_type_name =
      std::define_static_string(display_string_of(dealias(^^K)));

  /** @brief The text of @p key: what its serde::map_key gives, digits, `true` or `false`, the
   * character itself, or what `std::format` or else the enumerator's name gives.
   * @throws std::runtime_error when an enum value has no name
   */
  template <coded_key_c K> std::string key_text(K const& key)
  {
    if constexpr(hooked_key_c<K>)
    {
      static_assert(complete_hook<K>(), hook_error<K>());
      return std::string(std::string_view(serde::map_key<K>::to_text(key)));
    }
    else if constexpr(std::same_as<K, bool>)
    {
      return key ? "true" : "false";
    }
    else if constexpr(std::same_as<K, char>)
    {
      return std::string(1, key);
    }
    else if constexpr(std::integral<K>)
    {
      char       buf[64];
      const auto end = std::to_chars(buf, buf + sizeof(buf), key).ptr;
      return std::string(buf, end);
    }
    else if constexpr(
        std::formattable<K, char> and (enum_flags_c<K> or not derives_c<K, derive_t<Format>>))
    {
      return std::format("{}", key);
    }
    else
    {
      std::optional<std::string_view> name;
      template for(constexpr auto e : define_static_array(enumerators_of(^^K)))
      {
        if(not name and key == [:e:])
        {
          name = identifier_of(e);
        }
      }
      if(not name)
      {
        throw std::runtime_error(
            std::format(
                "A map key of type {} has the value {}, which has no name", key_type_name<K>,
                key_text(std::to_underlying(key))));
      }
      return std::string{*name};
    }
  }

  /** @brief The key @p text parses to, another spelling than key_text's included. */
  template <coded_key_c K> std::optional<K> loose_key(std::string_view text)
  {
    std::optional<K> key;
    if constexpr(hooked_key_c<K>)
    {
      static_assert(complete_hook<K>(), hook_error<K>());
      key = serde::map_key<K>::from_text(text);
    }
    else if constexpr(std::same_as<K, bool>)
    {
      if(text == "true" or text == "false")
      {
        key = text == "true";
      }
    }
    else if constexpr(std::same_as<K, char>)
    {
      if(text.size() == 1)
      {
        key = text.front();
      }
    }
    else if constexpr(std::integral<K>)
    {
      K          value{};
      const auto last      = text.data() + text.size();
      const auto [ptr, ec] = std::from_chars(text.data(), last, value);
      if(ec == std::errc{} and ptr == last)
      {
        key = value;
      }
    }
    else if constexpr(derives_c<K, derive_t<Parse>>)
    {
      if(auto parsed = parse<K>(text))
      {
        key = *parsed;
      }
    }
    else
    {
      template for(constexpr auto e : define_static_array(enumerators_of(^^K)))
      {
        if(not key and key_text<K>([:e:]) == text)
        {
          key = [:e:];
        }
      }
      template for(constexpr auto e : define_static_array(enumerators_of(^^K)))
      {
        if(not key and identifier_of(e) == text)
        {
          key = [:e:];
        }
      }
    }
    return key;
  }

  /** @brief The key whose text is exactly @p text, so two texts never name one key. */
  template <coded_key_c K> std::optional<K> key_from_text(std::string_view text)
  {
    auto key = loose_key<K>(text);
    if(key and key_text(*key) != text)
    {
      key.reset();
    }
    return key;
  }

  template <typename K> [[noreturn]] void throw_key_range(std::string_view text)
  {
    throw std::runtime_error(
        std::format("Key '{}' is out of range for {}", text, key_type_name<K>));
  }

  /** @brief key_from_text, for a reader.
   * @throws std::runtime_error when @p text names no key
   */
  template <coded_key_c K> K parse_key(std::string_view text)
  {
    auto key = loose_key<K>(text);
    if(not key)
    {
      if constexpr(decimal_key_c<K>)
      {
        const auto digits = text.substr(text.starts_with('-') ? 1 : 0);
        if(not digits.empty() and digits.find_first_not_of("0123456789") == std::string_view::npos)
        {
          throw_key_range<K>(text);
        }
      }
      throw std::runtime_error(std::format("Key '{}' is no {}", text, key_type_name<K>));
    }
    if(const auto written = key_text(*key); written != text)
    {
      throw std::runtime_error(
          std::format("Key '{}' of type {} is written {}", text, key_type_name<K>, written));
    }
    return *std::move(key);
  }

  [[noreturn]] inline void throw_duplicate_key(std::string_view text)
  {
    throw std::runtime_error(std::format("Key '{}' is in the map twice", text));
  }

  /** @brief The text a document has for @p key, in @p scratch when it is no text itself. */
  template <typename K> std::string_view key_name(K const& key, std::string& scratch)
  {
    static_assert(readable_key_c<K> or str_c<K>, key_type_error<K>());
    if constexpr(coded_key_c<K>)
    {
      scratch = key_text(key);
      return scratch;
    }
    else if constexpr(array_of_c<K> and str_c<K>)
    {
      return std::string_view(key.data(), std::ranges::find(key, '\0') - key.begin());
    }
    else
    {
      return std::string_view(key);
    }
  }

  /** @brief Stores @p value under the key @p text names, in a map a BSON document is read into.
   * @throws std::runtime_error when @p text names no key, or one that is no text and is there
   */
  template <typename Map>
  void store_entry(Map & map, std::string_view text, typename Map::mapped_type && value)
  {
    using key_type = typename Map::key_type;
    static_assert(readable_key_c<key_type>, key_type_error<key_type>());
    if constexpr(coded_key_c<key_type>)
    {
      if(not map.try_emplace(parse_key<key_type>(text), std::move(value)).second)
      {
        throw_duplicate_key(text);
      }
    }
    else
    {
      map[key_type{text}] = std::move(value);
    }
  }

  /** @brief Refuses @p text when it names a key @p map holds, showing it as @p spelled. A map with
   * text keys and any other destination take everything, as a repeated key overwrites there.
   */
  template <typename Map>
  void check_new_key(Map const& map, std::string_view text, std::string_view spelled)
  {
    if constexpr(entries_c<Map> and not members_c<Map>)
    {
      if constexpr(coded_key_c<typename Map::key_type>)
      {
        const auto key = key_from_text<typename Map::key_type>(text);
        if(key and map.find(*key) != map.end())
        {
          throw_duplicate_key(spelled);
        }
      }
    }
  }

  template <typename Map> void check_new_key(Map const& map, std::string_view text)
  {
    check_new_key(map, text, text);
  }
}
