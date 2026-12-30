#pragma once

#ifndef REFLEX_EXPORT
#define REFLEX_EXPORT
#endif

#ifndef REFLEX_MODULE
#include <cstdint>
#include <utility>

#include <reflex/tag_invoke.hpp>
#endif

#include <reflex/serde/annotations.hpp>
#include <reflex/serde/comments.hpp>
#include <reflex/serde/mmap_input_stream.hpp>
#include <reflex/serde/object_visit.hpp>
#include <reflex/serde/poly.hpp>

/// serializers registry
REFLEX_EXPORT namespace reflex::serde::ser
{}

/// deserializers registry
REFLEX_EXPORT namespace reflex::serde::de
{}

REFLEX_EXPORT namespace reflex::serde
{
  constexpr struct _optional
  {
  } optional;

  consteval auto serializers()
  {
    constexpr auto ctx = std::meta::access_context::current();
    return members_of(^^reflex::serde::ser, ctx);
  }

  constexpr auto with_serializer(std::string_view file_format, auto out, auto&& fn)
  {
    template for(constexpr auto entry : define_static_array(serializers()))
    {
      if(identifier_of(entry) == file_format)
      {
        constexpr auto ser_template = extract<std::meta::info>(entry);
        constexpr auto ser_type     = substitute(ser_template, {remove_cvref(type_of(^^out))});
        typename[:ser_type:] ser{out};
        fn(ser);
        return;
      }
      // std::println("Checked serializer: {}", identifier_of(entry));
    }
    throw runtime_error("No serializer found for file format '{}'", file_format);
  }

  consteval auto deserializers()
  {
    constexpr auto ctx = std::meta::access_context::current();
    return members_of(^^reflex::serde::de, ctx);
  }

  constexpr auto with_deserializer(std::string_view file_format, auto rng, auto&& fn)
  {
    template for(constexpr auto entry : define_static_array(deserializers()))
    {
      if(identifier_of(entry) == file_format)
      {
        constexpr auto de_template = extract<std::meta::info>(entry);
        auto           begin       = rng.begin();
        auto           end         = rng.end();
        constexpr auto de_type     = substitute(de_template, {remove_cvref(type_of(^^begin))});
        typename[:de_type:] de{begin, end};
        fn(de);
        return;
      }
      // std::println("Checked deserializer: {}", identifier_of(entry));
    }
    throw runtime_error("No deserializer found for file format '{}'", file_format);
  }

  namespace detail
  {
  template <typename S> inline constexpr bool ext_json_serializer_v = false;

  template <typename S>
  concept ext_json_serializer_c = ext_json_serializer_v<std::remove_cvref_t<S>>;

  template <typename D> inline constexpr bool ext_json_deserializer_v = false;

  template <typename D>
  concept ext_json_deserializer_c = ext_json_deserializer_v<std::remove_cvref_t<D>>;

  template <typename T> inline constexpr bool ext_json_type_v = false;

  template <typename Var> struct ext_json_value
  {
    static constexpr bool enabled = false;
  };

  template <typename Var, typename U> constexpr decltype(auto) ext_json_alternative(U const& value)
  {
    if constexpr(requires { ext_json_value<Var>::wrap(value); })
    {
      return ext_json_value<Var>::wrap(value);
    }
    else
    {
      return (value);
    }
  }

  template <typename Var> Var relaxed_integer(std::int64_t value)
  {
    static_assert(
        Var::template can_hold<std::int32_t>() and Var::template can_hold<std::int64_t>(),
        "an ext_json_value value type must hold std::int32_t and std::int64_t");
    if(std::in_range<std::int32_t>(value))
    {
      return Var{static_cast<std::int32_t>(value)};
    }
    return Var{value};
  }
  }

  namespace detail
  {
  /** @brief A deserializer whose read options make text after the value an error. */
  template <typename De>
  concept checks_trailing_c = requires {
    requires std::remove_cvref_t<De>::read_opts.trailing
                 == decltype(std::remove_cvref_t<De>::read_opts.trailing)::error;
  };
  } // namespace detail

  inline constexpr struct serialize_cpo : customization_point_object
  {
  } serialize;
  inline constexpr struct deserialize_cpo : customization_point_object
  {
    using customization_point_object::operator();

    /** @brief Reads a @p T, and throws when the outermost read leaves text after it. */
    template <detail::checks_trailing_c De, typename T>
      requires customizable_c<deserialize_cpo, De&, std::type_identity<T>>
    T operator()(this deserialize_cpo const& self, De& de, std::type_identity<T> type)
    {
      return de.outermost(
          [&] -> T { return self.customization_point_object::operator()(de, type); });
    }
  } deserialize;

  namespace detail
  {
  /** @brief Stands for a @p K in a call, and finds the overloads written for @p K only: the ones of
   * a serializer for every type with derive(Format) do not take it, nor the ones for a base.
   */
  template <typename K> struct key_probe
  {
    template <std::same_as<K> T> operator T const&() const;
  };

  /** @brief An enum with a serialize overload of its own for @p Ser, which is no map key. */
  template <typename K, typename Ser>
  concept overridden_key_c =
      enum_key_c<K>
      and not hooked_key_c<K>
      and (tag_invocable_c<tag_t<serialize>, Ser&, key_probe<K> const&>
           or (not derives_c<K, derive_t<Format>>
               and tag_invocable_c<tag_t<serialize>, Ser&, K const&>));

  /** @brief A string class with a serialize overload of its own for @p Ser, which may write another
   * text than the one it converts to.
   */
  template <typename K, typename Ser>
  concept overridden_text_c = std::is_class_v<K>
                          and str_c<K>
                          and not hooked_key_c<K>
                          and not str_c<key_probe<K>>
                          and tag_invocable_c<tag_t<serialize>, Ser&, key_probe<K> const&>;

  /** @brief Whether @p Map has keys that @p Ser would write through an overload of their own, with
   * @p Texts string classes too.
   */
  template <typename Map, typename Ser, bool Texts> consteval bool overridden_keys()
  {
    if constexpr(entries_c<Map> and not members_c<Map>)
    {
      return overridden_key_c<typename Map::key_type, Ser>
          or (Texts and overridden_text_c<typename Map::key_type, Ser>);
    }
    else
    {
      return false;
    }
  }

  template <typename Map> consteval std::string overridden_keys_error()
  {
    if constexpr(map_c<Map>)
    {
      return overridden_key_error<typename Map::key_type>();
    }
    else
    {
      return {};
    }
  }
  } // namespace detail

  template <typename Ser, detail::opaque_c T>
  void tag_invoke(tag_default_t<serialize>, Ser&, T const&)
  {
    static_assert(false, detail::opaque_error<T>("serialize"));
  }

  template <typename De, detail::opaque_c T>
  T tag_invoke(tag_default_t<deserialize>, De&, std::type_identity<T>)
  {
    static_assert(false, detail::opaque_error<T>("deserialize"));
    std::unreachable();
  }

} // namespace reflex::serde
