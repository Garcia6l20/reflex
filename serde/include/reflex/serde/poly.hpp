#pragma once

#ifndef REFLEX_EXPORT
#define REFLEX_EXPORT
#endif

#ifndef REFLEX_MODULE
#include <reflex/exception.hpp>
#include <reflex/poly.hpp>

#include <reflex/serde/object_visit.hpp>
#endif

REFLEX_EXPORT namespace reflex::serde
{

template <typename... Ts> struct object_visitor<poly::obj<Ts...>>
{
  template <typename Fn, decays_to_c<poly::obj<Ts...>> Obj>
  static inline constexpr decltype(auto) operator()(
      Fn&&             fn,
      std::string_view key,
      Obj&&            obj) // noexcept(noexcept(fwd(fn)(std::get<0>(fwd(v)))))
  {
    auto it = std::ranges::find_if(obj, [key](auto const& elem) { return elem.first == key; });
    if(it != obj.end())
    {
      return reflex::visit(std::forward<Fn>(fn), it->second);
    }
    else
    {
      if constexpr(not std::is_const_v<std::remove_reference_t<decltype(obj)>>)
      {
        return std::forward<Fn>(fn)(
            std::forward<Obj>(obj).emplace(std::string{key}, poly::null).first->second);
      }
      else
      {
        static_assert(
            std::is_void_v<decltype(reflex::visit(std::forward<Fn>(fn), it->second))>,
            "a const object cannot create the entry a missed key names, so there is nothing to "
            "return: give this visit a callback returning void");
      }
    }
  }

  /** @brief Calls @p fn with the member @p key names, and adds none when there is none. */
  template <typename Fn, decays_to_c<poly::obj<Ts...>> Obj>
  static inline constexpr void lookup(Fn&& fn, std::string_view key, Obj&& obj)
  {
    auto it = std::ranges::find_if(obj, [key](auto const& elem) { return elem.first == key; });
    if(it != obj.end())
    {
      reflex::visit(std::forward<Fn>(fn), it->second);
    }
  }
};

template <typename... Ts> struct object_visitor<poly::var<Ts...>>
{
  template <typename Fn, decays_to_c<poly::var<Ts...>> Var>
  static inline constexpr decltype(auto) operator()(Fn&& fn, std::string_view key, Var&& var)
  {
    // using return_type = decltype(std::forward<Fn>(fn)(std::declval<poly::null_t&&>()));
    return visit(
        [&]<typename N>(N&& nested) {
          using U = std::decay_t<N>;
          if constexpr(decays_to_c<N, poly::obj<Ts...>>)
          {
            return object_visitor<poly::obj<Ts...>>{}(
                std::forward<Fn>(fn), key, std::forward<N>(nested));
          }
          else if constexpr(object_visitable_c<U>)
          {
            return object_visit_flat(key, std::forward<N>(nested), std::forward<Fn>(fn));
          }
          else
          {
            throw runtime_error("Cannot access key '{}' of non-object value", key);
          }
        },
        var);
  }

  /** @brief Looks @p key up in what @p var holds, and adds nothing to it. */
  template <typename Fn, decays_to_c<poly::var<Ts...>> Var>
  static inline constexpr void lookup(Fn&& fn, std::string_view key, Var&& var)
  {
    visit(
        [&]<typename N>(N&& nested) -> void {
          if constexpr(object_visitable_c<std::decay_t<N>>)
          {
            detail::object_lookup_flat(key, std::forward<N>(nested), std::forward<Fn>(fn));
          }
          else
          {
            throw runtime_error("Cannot access key '{}' of non-object value", key);
          }
        },
        var);
  }
};

} // namespace reflex::serde
