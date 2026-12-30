#pragma once

#ifndef REFLEX_EXPORT
#define REFLEX_EXPORT
#endif

#ifndef REFLEX_MODULE
#include <reflex/serde/annotations.hpp>

#include <bit>
#include <cstring>
#endif

#include <reflex/serde/single_value.hpp>
#include <reflex/serde/detail/map_key.hpp>

REFLEX_EXPORT namespace reflex::serde
{
  /**
   * @brief What a reader does with a key no member of the destination aggregate matches.
   *
   * A field of each backend's `read_options`. JSON, YAML, TOML and BSON default to `error`, XML to
   * `skip`, which is what each did before the option existed.
   */
  enum class unknown_keys
  {
    error,
    skip,
  };

  /**
   * @brief What a reader does with text that follows the value it was asked for.
   *
   * A field of `json::read_options`, `ignore` by default. Under `error` the outermost `load` throws
   * when anything but whitespace, or a comment where the options accept them, is left.
   */
  enum class trailing
  {
    ignore,
    error,
  };

  namespace detail
  {
    // First eight bytes of a name, little-end first, zero padded. Bounded: it
    // never reads past the name, so it is safe on a view into a document buffer
    // that ends at a page boundary.
    constexpr std::uint64_t name_word(std::string_view s) noexcept
    {
      if !consteval
      {
        if constexpr(std::endian::native == std::endian::little)
        {
          std::uint64_t w = 0;
          std::memcpy(&w, s.data(), s.size() < 8 ? s.size() : 8);
          return w;
        }
      }
      std::uint64_t w = 0;
      for(std::size_t i = 0; i < s.size() and i < 8; ++i)
      {
        w |= static_cast<std::uint64_t>(static_cast<unsigned char>(s[i])) << (8 * i);
      }
      return w;
    }

    // FNV-1a rather than reflex::hash_bytes, which is a heavier mix than this
    // needs: the strategy below is only chosen when every name fits eight
    // bytes, and there FNV measures faster, 4.88 against 5.77 ns per lookup at
    // 32 members.
    constexpr std::uint64_t name_digest(std::string_view s) noexcept
    {
      std::uint64_t h = 14695981039346656037ULL;
      for(char c : s)
      {
        h = (h ^ static_cast<unsigned char>(c)) * 1099511628211ULL;
      }
      return h;
    }

    // Below this many members a straight chain of comparisons wins: the one-off
    // setup a digest or a prefix word needs costs more than the comparisons it
    // saves. Measured on GCC 16.1.1 at -O3, where the chain overtakes both
    // between 20 and 24 members.
    inline constexpr std::size_t wide_object_threshold = 24;
  } // namespace detail

  template <typename T> struct object_visitor;

  template <detail::members_c T> struct object_visitor<T>
  {
    static constexpr auto __access_context = std::meta::access_context::current();

    static consteval auto __members()
    {
      return define_static_array(
          nonstatic_data_members_of(remove_reference(^^T), __access_context));
    }

    // A name past eight bytes does not fit a machine word, which is what
    // decides between the two wide-object strategies.
    static consteval bool __any_long_name()
    {
      for(auto member : nonstatic_data_members_of(remove_reference(^^T), __access_context))
      {
        if(std::string_view{serialized_name(member)}.size() > 8)
        {
          return true;
        }
      }
      return false;
    }

    template <bool Try, typename Fn, decays_to_c<T> Agg>
    static inline constexpr decltype(auto) __visit(
        [[maybe_unused]] Fn&&             fn,
        [[maybe_unused]] std::string_view key,
        [[maybe_unused]] Agg&&            agg)
    {
      constexpr std::size_t count = __members().size();

      if constexpr(count < detail::wide_object_threshold)
      {
        template for(constexpr auto& member : __members())
        {
          constexpr std::string_view name = serialized_name(member);
          if(key == name)
          {
            if constexpr(Try)
            {
              std::forward<Fn>(fn)(std::forward<Agg>(agg).[:member:]);
              return true;
            }
            else
            {
              return std::forward<Fn>(fn)(std::forward<Agg>(agg).[:member:]);
            }
          }
        }
      }
      else if constexpr(__any_long_name())
      {
        // Names run past a word, so a full comparison per member is expensive.
        // Reject on length and first word, and compare in full only on a hit.
        const std::uint64_t kw = detail::name_word(key);
        template for(constexpr auto& member : __members())
        {
          constexpr std::string_view name = serialized_name(member);
          if(key.size() == name.size() and kw == detail::name_word(name) and key == name)
          {
            if constexpr(Try)
            {
              std::forward<Fn>(fn)(std::forward<Agg>(agg).[:member:]);
              return true;
            }
            else
            {
              return std::forward<Fn>(fn)(std::forward<Agg>(agg).[:member:]);
            }
          }
        }
      }
      else
      {
        // Every name fits a word, so a comparison is already cheap and only the
        // number of them hurts. Digest the key once and reject on an integer.
        const std::uint64_t kd = detail::name_digest(key);
        template for(constexpr auto& member : __members())
        {
          constexpr std::string_view name = serialized_name(member);
          if(kd == detail::name_digest(name) and key == name)
          {
            if constexpr(Try)
            {
              std::forward<Fn>(fn)(std::forward<Agg>(agg).[:member:]);
              return true;
            }
            else
            {
              return std::forward<Fn>(fn)(std::forward<Agg>(agg).[:member:]);
            }
          }
        }
      }
      if constexpr(Try)
      {
        return false;
      }
      else
      {
        throw std::runtime_error("Key not found in object");
      }
    }

    template <typename Fn, decays_to_c<T> Agg>
    static inline constexpr decltype(auto) operator()(Fn&& fn, std::string_view key, Agg&& agg)
    {
      return __visit<false>(std::forward<Fn>(fn), key, std::forward<Agg>(agg));
    }

    template <typename Fn, decays_to_c<T> Agg>
    static inline constexpr bool try_visit(Fn&& fn, std::string_view key, Agg&& agg)
    {
      return __visit<true>(std::forward<Fn>(fn), key, std::forward<Agg>(agg));
    }
  };

  namespace detail
  {
    // A key reaches the visitor as document text, so a map is only visitable
    // when its key type can be made from that text. `try_emplace` is what
    // insert-on-miss needs and it also keeps out std::multimap, whose
    // duplicate keys no single visit can name.
    template <typename T>
    concept visitable_map_c =
        entries_c<T>
        // A type that is both an aggregate and a map keeps being read through
        // its members, which is what it has always been read through.
        and not detail::members_c<T>
        and readable_key_c<typename T::key_type>
        and requires(T& map, typename T::key_type key) {
              map.find(key);
              map.try_emplace(std::move(key));
            };
  } // namespace detail

  template <detail::visitable_map_c T> struct object_visitor<T>
  {
    template <typename Fn, decays_to_c<T> Map>
    static inline constexpr decltype(auto) operator()(Fn&& fn, std::string_view key, Map&& map)
    {
      using key_type = typename T::key_type;
      if constexpr(not detail::coded_key_c<key_type>)
      {
        return visit_key(std::forward<Fn>(fn), key_type{key}, map);
      }
      else if constexpr(not std::is_const_v<std::remove_reference_t<Map>>)
      {
        return visit_key(std::forward<Fn>(fn), detail::parse_key<key_type>(key), map);
      }
      else
      {
        if(auto k = detail::key_from_text<key_type>(key))
        {
          visit_key(std::forward<Fn>(fn), *std::move(k), map);
        }
      }
    }

    /** @brief Calls @p fn with the entry @p key names, and adds none when there is none. */
    template <typename Fn, decays_to_c<T> Map>
    static inline constexpr void lookup(Fn&& fn, std::string_view key, Map&& map)
    {
      using key_type  = typename T::key_type;
      const auto find = [&](key_type const& k) {
        if(auto it = map.find(k); it != map.end())
        {
          std::forward<Fn>(fn)(it->second);
        }
      };
      if constexpr(not detail::coded_key_c<key_type>)
      {
        find(key_type{key});
      }
      else if(auto k = detail::key_from_text<key_type>(key))
      {
        find(*k);
      }
    }

  private:
    template <typename Fn, typename Map>
    static inline constexpr decltype(auto) visit_key(Fn&& fn, typename T::key_type k, Map& map)
    {
      auto it = map.find(k);
      if(it != map.end())
      {
        return std::forward<Fn>(fn)(it->second);
      }
      else
      {
        // A map answers to any key, so a miss is not the error it is on an
        // aggregate: the entry the document names is created and handed over.
        // A const map cannot create it and reports the miss the way the
        // poly::obj visitor does, by leaving the callback uncalled.
        if constexpr(not std::is_const_v<Map>)
        {
          return std::forward<Fn>(fn)(map.try_emplace(std::move(k)).first->second);
        }
        else
        {
          static_assert(
              std::is_void_v<decltype(std::forward<Fn>(fn)(it->second))>,
              "a const object cannot create the entry a missed key names, so there is nothing to "
              "return: give this visit a callback returning void");
        }
      }
    }
  };

  template <typename T>
  concept object_visitable_c = not meta::is_template_instance_of(decay(^^T), ^^std::array)
                           and is_complete_type(^^object_visitor<std::decay_t<T>>);

  // Walk a dotted path, one segment per hop, and hand the callback whatever the
  // last segment names. Returns nothing: any hop may fail to reach the next, so
  // the callback is the only way out.
  template <object_visitable_c T, typename Fn>
  constexpr void object_visit(std::span<std::string_view> keys, T && value, Fn && fn)
  {
    auto first = keys.front();
    auto rest  = keys.subspan(1);
    if(rest.empty())
    {
      static_assert(
          std::is_void_v<decltype(object_visitor<std::decay_t<T>>{}(
              std::forward<Fn>(fn), first, std::forward<T>(value)))>,
          "a dotted path is walked at run time and may not resolve, so object_visit has nothing "
          "to return: give this visit a callback returning void");
      object_visitor<std::decay_t<T>>{}(std::forward<Fn>(fn), first, std::forward<T>(value));
    }
    else
    {
      object_visitor<std::decay_t<T>>{}(
          [&]<typename N>([[maybe_unused]] N&& nested) -> void {
            using U = std::decay_t<N>;
            if constexpr(object_visitable_c<U>)
            {
              object_visit(rest, std::forward<decltype(nested)>(nested), std::forward<Fn>(fn));
            }
            else
            {
              // The segment landed on a value with no members and the path has
              // not run out. Handing the callback the object this walk stands in
              // would let a document write into a member it never named.
              //
              // Reported the way the const-container miss above is, by leaving
              // the callback uncalled. A throw would serve neither caller:
              // jinja's context::visit is noexcept and reads an uncalled
              // callback as an undefined name to look for in the next scope,
              // and toml refuses the path before the walk starts.
            }
          },
          first, std::forward<T>(value));
    }
  }

  // Visit one member named by the whole key. A dot in the key is part of the
  // name, not a path separator, which is what a caller holding a key read out
  // of a document wants: there a dot is an ordinary character, and treating it
  // as a path lets a document reach into a member it never named.
  template <object_visitable_c T, typename Fn>
  constexpr decltype(auto) object_visit_flat(std::string_view key, T && value, Fn && fn)
  {
    return object_visitor<std::decay_t<T>>{}(std::forward<Fn>(fn), key, std::forward<T>(value));
  }

  /**
   * @brief Visit the one member named by the whole @p key, a dot included, and report a miss.
   *
   * The non-throwing form of `object_visit_flat`. A reader under `unknown_keys::skip` calls it and
   * discards the value when no member matched. The callback's result is discarded. An aggregate
   * visitor answers through its `try_visit`. Any other visitor is called as it is, and a miss is a
   * callback it left uncalled: a map inserts the key and never misses.
   *
   * @param key The member name, as read from a document.
   * @param value The object to look the member up in.
   * @param fn Called with the member, at most once.
   * @return Whether @p fn was called.
   */
  template <object_visitable_c T, typename Fn>
  constexpr bool object_try_visit_flat(std::string_view key, T && value, Fn && fn)
  {
    using visitor = object_visitor<std::decay_t<T>>;
    if constexpr(requires {
                   visitor::try_visit(std::forward<Fn>(fn), key, std::forward<T>(value));
                 })
    {
      return visitor::try_visit(std::forward<Fn>(fn), key, std::forward<T>(value));
    }
    else
    {
      bool matched = false;
      visitor{}(
          [&]<typename M>(M&& member) {
            matched = true;
            std::forward<Fn>(fn)(std::forward<M>(member));
          },
          key, std::forward<T>(value));
      return matched;
    }
  }

  namespace detail
  {
  /**
   * @brief Visit the one member named by the whole @p key, as `object_visit_flat` does, and add no
   * entry to a map that has none of that name.
   *
   * For a caller that only reads, where `object_visit_flat` serves a reader that fills the object.
   * @p fn is left uncalled on such a miss. An aggregate still throws for a name it does not have.
   */
  template <object_visitable_c T, typename Fn>
  constexpr void object_lookup_flat(std::string_view key, T && value, Fn && fn)
  {
    using visitor = object_visitor<std::decay_t<T>>;
    if constexpr(requires {
                   visitor::lookup(std::forward<Fn>(fn), key, std::forward<T>(value));
                 })
    {
      visitor::lookup(std::forward<Fn>(fn), key, std::forward<T>(value));
    }
    else
    {
      visitor{}(std::forward<Fn>(fn), key, std::forward<T>(value));
    }
  }

  /**
   * @brief `object_lookup_flat` along a dotted path. @p fn is left uncalled when a segment names
   * nothing, or a value with no members.
   */
  template <object_visitable_c T, typename Fn>
  constexpr void object_lookup(std::string_view key, T && value, Fn && fn)
  {
    const auto dot = key.find('.');
    if(dot == std::string_view::npos)
    {
      object_lookup_flat(key, std::forward<T>(value), std::forward<Fn>(fn));
      return;
    }
    object_lookup_flat(
        key.substr(0, dot), std::forward<T>(value),
        [&]<typename N>([[maybe_unused]] N&& nested) -> void {
          if constexpr(object_visitable_c<std::decay_t<N>>)
          {
            object_lookup(key.substr(dot + 1), std::forward<N>(nested), std::forward<Fn>(fn));
          }
        });
  }
  } // namespace detail

  // Longest dotted path object_visit will split. Keys reach this function
  // straight from a document, so the segment count is input-controlled and the
  // copy below has to be bounded.
  inline constexpr std::size_t max_key_depth = 32;

  // Split a dotted key and walk it. Returns nothing, like the span overload.
  template <object_visitable_c T, typename Fn>
  constexpr void object_visit(std::string_view key, T && value, Fn && fn)
  {
    // Most keys carry no dot at all, and the split machinery below costs about
    // as much as the member scan it feeds. Skip straight to the visitor when
    // there is nothing to split.
    if(key.find('.') == std::string_view::npos)
    {
      // Asserted again here: a key with no dot never reaches the span overload,
      // and which key a caller passes must not decide whether its callback's
      // answer is discarded.
      static_assert(
          std::is_void_v<decltype(object_visit_flat(
              key, std::forward<T>(value), std::forward<Fn>(fn)))>,
          "a dotted path is walked at run time and may not resolve, so object_visit has nothing "
          "to return: give this visit a callback returning void, or call object_visit_flat");
      object_visit_flat(key, std::forward<T>(value), std::forward<Fn>(fn));
      return;
    }

    const auto to_sv = [](auto&& r) { return std::string_view(r.begin(), r.end()); };
    auto       rng   = key | std::views::split('.') | std::views::transform(to_sv);

    std::array<std::string_view, max_key_depth> keys;
    std::size_t                                 key_count = 0;
    for(auto segment : rng)
    {
      if(key_count == max_key_depth)
      {
        throw std::runtime_error("Object key has more than 32 dotted segments");
      }
      keys[key_count++] = segment;
    }
    if(key_count == 0)
    {
      // empty key, treat as single key with empty string
      keys[0]   = key;
      key_count = 1;
    }
    return object_visit(
        std::span(keys.data(), key_count), std::forward<T>(value), std::forward<Fn>(fn));
  }

} // namespace reflex::serde
