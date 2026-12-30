#pragma once

#ifndef REFLEX_EXPORT
#define REFLEX_EXPORT
#endif

#ifndef REFLEX_MODULE
#include <cmath>
#include <cstring>

#include <reflex/format.hpp>
#include <reflex/heapless/string.hpp>
#include <reflex/parse.hpp>
#include <reflex/serde.hpp>
#include <reflex/serde/json_value.hpp>
#endif

#include <reflex/serde/detail/escape.hpp>
#include <reflex/serde/detail/io.hpp>

REFLEX_EXPORT namespace reflex::serde::json
{
  namespace detail
  {
  template <typename var_type>
    requires(meta::is_template_instance_of(^^var_type, ^^poly::var))
  constexpr auto aggregate_types_of_var()
  {
    static constexpr auto types = []() {
      std::vector<std::meta::info> types;
      template for(constexpr auto t : var_type::infos::base_types)
      {
        using T = [:t:];
        if constexpr(serde::detail::members_c<T>)
        {
          types.push_back(t);
        }
      }
      return define_static_array(types);
    }();
    return types;
  }
  template <typename var_type>
    requires(not meta::is_template_instance_of(^^var_type, ^^poly::var))
  constexpr auto aggregate_types_of_var()
  {
    static constexpr auto empty = std::array<std::meta::info, 0>{};
    return empty;
  }

  template <typename T> struct poly_round_trip;
  template <typename T, typename Ser> consteval bool  poly_writer_agrees();
  template <typename Var, typename De> consteval bool poly_reader_agrees();

  using escapes = serde::detail::json_escapes;

  constexpr bool needs_escape(char c)
  {
    return serde::detail::needs_escape<escapes, '"'>(c);
  }

  template <typename Ser> void write_escape(Ser& ser, char c)
  {
    serde::detail::write_escape<escapes, '"'>(ser, c);
  }

  template <typename Ser> void write_quoted(Ser& ser, std::string_view text)
  {
    serde::detail::write_backslash_quoted<escapes, '"'>(ser, text);
  }

  // The seven escapes JSON names, decoded, or -1 for anything else. Kept apart
  // from the \u case so it stays small enough to inline: folded together they
  // become an out-of-line call GCC declines to inline, on a path that runs once
  // per escape.
  constexpr int simple_escape(char esc)
  {
    switch(esc)
    {
      case '"':
        return '"';
      case '\\':
        return '\\';
      case '/':
        return '/';
      case 'b':
        return '\b';
      case 'f':
        return '\f';
      case 'n':
        return '\n';
      case 'r':
        return '\r';
      case 't':
        return '\t';
      default:
        return -1;
    }
  }

  // The cold half: \u, and every malformed escape. `next` yields the next body
  // byte and throws when there is none, `put` takes the decoded byte. Both
  // cursors share this so the escape semantics exist in exactly one place.
  template <typename Next, typename Emit> void decode_rare_escape(char esc, Next&& next, Emit&& put)
  {
    switch(esc)
    {
      case 'u':
      {
        // Only the subset below 0x80 is decoded, which is exactly what the
        // serializer emits: a control character, as one byte of UTF-8. Surrogate
        // pairs and higher code points would need a multi-byte encoding and
        // still throw.
        const int cp = serde::detail::decode_hex_escape(4, next, [](char d) {
          return std::format("Invalid \\u escape digit: {}", d);
        });
        if(cp > 0x7F)
        {
          throw std::runtime_error("\\uXXXX escapes not implemented");
        }
        put(static_cast<char>(cp));
        return;
      }
      default:
        throw std::runtime_error(std::format("Unknown escape: \\{}", esc));
    }
  }

  // One escape, whichever kind. The common seven stay inline at the call site.
  template <typename Next, typename Emit> void decode_escape(Next&& next, Emit&& put)
  {
    const char esc    = next();
    const int  simple = simple_escape(esc);
    if(simple >= 0)
    {
      put(static_cast<char>(simple));
      return;
    }
    decode_rare_escape(esc, next, put);
  }

  // What may legally follow a number: a structural character, or whitespace
  // before one.
  template <bool Comments = false> constexpr bool ends_number(char c) noexcept
  {
    return c == ',' or c == ']' or c == '}' or reflex::is_space(c) or (Comments and c == '/');
  }

  // `"name":` is a constant, so it is built once at compile time and promoted to
  // static storage.
  //
  // The name is checked here rather than escaped. Identifiers cannot need an
  // escape, but a serde::rename can carry an arbitrary string, and a key that
  // silently emitted an unescaped quote would produce invalid JSON.
  template <std::meta::info Member, bool Spaced = false> consteval std::string_view quoted_key()
  {
    constexpr std::string_view name = serialized_name(Member);
    static_assert(
        std::ranges::none_of(name, needs_escape),
        "a JSON object key cannot contain a quote, a backslash or a control "
        "character: check the serde::rename annotation on this member");
    std::string s;
    s.reserve(name.size() + 4);
    s += '"';
    s += name;
    s += Spaced ? "\": " : "\":";
    return {std::define_static_string(s), s.size()};
  }

  template <typename Var, typename Ser, typename U> void write_alternative(Ser& ser, U const& value)
  {
    if constexpr(serde::detail::ext_json_value<Var>::enabled and std::same_as<U, double>)
    {
      if(not std::isfinite(value))
      {
        serde::serialize(ser, serde::detail::ext_json_value<Var>::non_finite(value));
        return;
      }
    }
    serde::serialize(ser, serde::detail::ext_json_alternative<Var>(value));
  }

  template <typename De, typename V> void load_object_member(De& de, V& v)
  {
    v = de.template load<std::remove_cvref_t<V>>();
    if constexpr(meta::is_template_instance_of(^^V, ^^poly::var))
    {
      if(v.is_object())
      {
        auto& obj = v.as_object();
        auto  type_key =
            std::ranges::find_if(obj, [](auto const& pair) { return pair.first == "__type"; });
        if(type_key != obj.end())
        {
          template for(constexpr auto a : detail::aggregate_types_of_var<V>())
          {
            if(type_key->second == std::hash<std::string_view>{}(identifier_of(dealias(decay(a)))))
            {
              using Agg = [:a:];
              if constexpr(poly_round_trip<Agg>::value)
              {
                throw std::runtime_error(
                    R"(JSON: "__type" must be the first member of a wrapped poly::var alternative)");
              }
              Agg agg_value{};
              template for(constexpr auto member : define_static_array(
                               nonstatic_data_members_of(a, std::meta::access_context::current())))
              {
                constexpr std::string_view name = serialized_name(member);
                if(name == "__type")
                {
                  continue;
                }
                [[maybe_unused]] auto object_value_it = std::ranges::find_if(
                    obj, [name](auto const& pair) { return pair.first == name; });
                if(object_value_it == obj.end())
                {
                  continue;
                }
                auto& member_value = agg_value.[:member:];
                visit(
                    [&]<typename U>([[maybe_unused]] U&& v) {
                      if constexpr(requires { member_value = std::forward<U>(v); })
                      {
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wfloat-conversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
                        member_value = std::forward<U>(v);
#pragma GCC diagnostic pop
                      }
                      else
                      {
                        throw std::runtime_error("Cannot assign value to member");
                      }
                    },
                    std::move(object_value_it->second));
              }
              v = std::move(agg_value);
              break;
            }
          }
        }
      }
    }
  }

  /** @brief The one way into the JSON serializer's and deserializer's private state, for the
   * namespace-scope readers and writers.
   */
  struct json_access
  {
    template <typename Ser> using nest = typename Ser::nest;

    template <typename Backend> static bool commenting(Backend const& backend)
    {
      return backend.comments_.active;
    }

    struct no_object_capture
    {
      template <typename De> explicit no_object_capture(De&)
      {}

      void opened()
      {}

      void before_key()
      {}

      void after_key()
      {}

      void after_colon()
      {}

      template <typename Map, typename V> void enter(Map&, V&)
      {}

      void skipped()
      {}

      void leave()
      {}

      void close()
      {}
    };

    template <typename Map, typename De> class object_capture
    {
      using node_type = serde::comments_of<Map>;

      De&                      de_;
      node_type*               node_;
      bool                     root_;
      serde::comment_block     discarded_;
      serde::comment_block*    prev_ = nullptr;
      std::vector<std::string> leading_;

      void take_trailing()
      {
        if(node_ == nullptr)
        {
          return;
        }
        de_.take_trailing(prev_ != nullptr ? prev_->trailing : serde::comment(*node_).trailing);
      }

      void measure()
      {
        auto& cap = de_.comments_;
        if(root_ and cap.broke_line and serde::layout_of(*node_).indent == 0)
        {
          serde::layout_of(*node_).indent =
              static_cast<std::uint8_t>(std::min<std::size_t>(cap.line_column, 255));
          serde::layout_of(*node_).indent_char = cap.indent_char;
        }
      }

      template <std::meta::info Member> void attach()
      {
        constexpr auto node_member = serde::detail::comment_member_of<Member>();
        using member_node          = std::remove_cvref_t<typename[:type_of(node_member):]>;
        if(node_ == nullptr)
        {
          return;
        }
        auto& block = serde::comment(node_->[:node_member:]);
        block.leading.insert(
            block.leading.end(), std::make_move_iterator(leading_.begin()),
            std::make_move_iterator(leading_.end()));
        leading_.clear();
        prev_ = &block;
        if constexpr(not std::same_as<member_node, serde::comment_block>)
        {
          de_.comments_.slot.give(node_->[:node_member:]);
        }
      }

    public:
      explicit object_capture(De& de)
          : de_{de}, node_{de.comments_.slot.template take<node_type>()},
            root_{std::exchange(de.comments_.root, false) and node_ != nullptr}
      {}

      void opened()
      {
        take_trailing();
        measure();
      }

      void before_key()
      {
        measure();
      }

      void after_key()
      {
        take_trailing();
        if(node_ != nullptr)
        {
          de_.take_leading(leading_);
        }
        else
        {
          de_.drop_pending();
        }
      }

      void after_colon()
      {
        de_.drop_pending();
      }

      template <typename V> void enter(Map& value, V& v)
      {
        template for(constexpr auto member : define_static_array(
                         nonstatic_data_members_of(^^Map, std::meta::access_context::current())))
        {
          if constexpr(std::same_as<typename[:type_of(member):], V>)
          {
            if(std::addressof(value.[:member:]) == std::addressof(v))
            {
              attach<member>();
              return;
            }
          }
        }
      }

      void skipped()
      {
        leading_.clear();
        prev_ = &discarded_;
      }

      void leave()
      {
        de_.comments_.slot = {};
        de_.drop_pending();
      }

      void close()
      {
        take_trailing();
        if(node_ == nullptr)
        {
          de_.drop_pending();
          return;
        }
        de_.take_leading(serde::comment(*node_).footer);
      }
    };

    template <typename De, typename Cap>
    [[gnu::always_inline]] static inline std::string_view read_member_key(De& de, Cap& cap)
    {
      de.ltrim();
      cap.before_key();
      const std::string_view key = de.read_key();
      cap.after_key();
      de.ltrim();
      if(de.advance() != ':')
      {
        throw std::runtime_error("Expected ':' after object key");
      }
      de.ltrim();
      cap.after_colon();
      return key;
    }

    template <typename Map, typename De, typename Cap>
    [[gnu::always_inline]] static inline void
        read_member_value(De& de, Map& value, Cap& cap, std::string_view key)
    {
      serde::detail::check_new_key(value, key);
      auto load_member = [&de, &cap, &value]<typename V>(V& v) {
        cap.enter(value, v);
        load_object_member(de, v);
        cap.leave();
      };
      if constexpr(De::read_opts.unknown_keys == serde::unknown_keys::skip)
      {
        if(not serde::object_try_visit_flat(key, value, load_member))
        {
          cap.skipped();
          std::ignore = de.template load<json::value>();
          cap.leave();
        }
      }
      else
      {
        serde::object_visit_flat(key, value, load_member);
      }
    }

    template <typename De, typename Cap>
    [[gnu::always_inline]] static inline bool next_member(De& de, Cap& cap)
    {
      de.ltrim();
      const char sep = de.advance();
      if(sep == ',')
      {
        if constexpr(De::read_opts.trailing_commas)
        {
          de.ltrim();
          if(not de.at_end() and de.peek() == '}')
          {
            de.advance();
            cap.close();
            return false;
          }
        }
        return true;
      }
      if(sep == '}')
      {
        cap.close();
        return false;
      }
      throw std::runtime_error("Expected ',' or '}' in object");
    }

    template <typename Map, bool Commented, typename De>
    [[gnu::always_inline]] static inline Map read_object(De& de)
    {
      using capture_type = typename[:Commented ? ^^object_capture<Map, De> : ^^no_object_capture:];
      capture_type cap{de};

      de.skip_to_value();
      if(de.advance() != '{')
      {
        throw std::runtime_error("Expected '{' at start of JSON object");
      }

      de.ltrim();
      cap.opened();
      if(not de.at_end() and de.peek() == '}')
      {
        de.advance();
        cap.close();
        return Map{};
      }

      Map value{};
      while(true)
      {
        read_member_value(de, value, cap, read_member_key(de, cap));

        de.ltrim();
        const char sep = de.advance();
        if(sep == ',')
        {
          if constexpr(De::read_opts.trailing_commas)
          {
            de.ltrim();
            if(not de.at_end() and de.peek() == '}')
            {
              de.advance();
              cap.close();
              break;
            }
          }
          continue;
        }
        if(sep == '}')
        {
          cap.close();
          break;
        }
        throw std::runtime_error("Expected ',' or '}' in object");
      }
      return value;
    }

    template <typename Var> static Var relaxed_number(std::string_view token, double value)
    {
      if(token.find_first_not_of("-0123456789") == std::string_view::npos)
      {
        std::int64_t integer{};
        const auto   last = token.data() + token.size();
        auto [ptr, ec]    = std::from_chars(token.data(), last, integer);
        if(ec == std::errc{} and ptr == last)
        {
          return serde::detail::relaxed_integer<Var>(integer);
        }
      }
      return Var{value};
    }

    template <typename Var, bool Comments, typename De> static Var read_relaxed_number(De& de)
    {
      de.skip_to_value();
      double value{};
      if constexpr(De::bulk_scan)
      {
        const auto first = std::to_address(de.begin());
        const auto last  = std::to_address(de.end());
        auto [ptr, ec]   = std::from_chars(first, last, value);
        if(ec != std::errc{} or (ptr != last and not ends_number<Comments>(*ptr)))
        {
          throw std::runtime_error("Failed to parse number");
        }
        de.advance_to(std::next(de.begin(), ptr - first));
        return relaxed_number<Var>(std::string_view{first, ptr}, value);
      }
      else
      {
        heapless::string<64> token{};
        while(not de.at_end())
        {
          const auto c = de.peek();
          if((c == '-') or (c == '+') or (c == '.') or (c == 'e') or (c == 'E') or is_digit(c))
          {
            token.push_back(c);
            de.advance();
          }
          else
          {
            break;
          }
        }
        const auto last  = token.data() + token.size();
        auto [ptr, ec]   = std::from_chars(token.data(), last, value);
        const bool whole = ec == std::errc{} and ptr == last;
        if(not whole or (not de.at_end() and not ends_number<Comments>(de.peek())))
        {
          throw std::runtime_error("Failed to parse number");
        }
        return relaxed_number<Var>(std::string_view{token.data(), token.size()}, value);
      }
    }

    template <typename Var> static consteval bool wraps_an_alternative()
    {
      template for(constexpr auto a : aggregate_types_of_var<Var>())
      {
        if constexpr(poly_round_trip<typename[:a:]>::value)
        {
          return true;
        }
      }
      return false;
    }

    template <typename Agg, typename De> static Agg read_wrapped_value(De& de)
    {
      no_object_capture cap{de};
      if(not next_member(de, cap) or read_member_key(de, cap) != "value")
      {
        throw std::runtime_error(
            R"(JSON: expected "value" after the "__type" of a wrapped poly::var alternative)");
      }
      Agg value = de.template load<Agg>();
      if(next_member(de, cap))
      {
        throw std::runtime_error(
            R"(JSON: expected '}' after the "value" of a wrapped poly::var alternative)");
      }
      return value;
    }

    template <typename Var> static bool matches_type_id(Var const& id, std::size_t expected)
    {
      return visit(
          [expected]<typename N>(N const& n) {
            if constexpr(std::floating_point<N>)
            {
              return n == static_cast<N>(expected);
            }
            else if constexpr(std::integral<N> and not std::same_as<N, bool>)
            {
              if constexpr(
                  std::same_as<N, std::make_signed_t<N>>
                  or std::same_as<N, std::make_unsigned_t<N>>)
              {
                return std::cmp_equal(n, expected);
              }
              else
              {
                return false;
              }
            }
            else
            {
              return false;
            }
          },
          id);
    }

    template <typename Var, typename De>
    static std::optional<Var> read_wrapped(De& de, Var const& id)
    {
      std::optional<Var> result;
      template for(constexpr auto a : aggregate_types_of_var<Var>())
      {
        if constexpr(poly_round_trip<typename[:a:]>::value)
        {
          if(not result
             and matches_type_id(
                 id, std::hash<std::string_view>{}(identifier_of(dealias(decay(a))))))
          {
            result.emplace(read_wrapped_value<typename[:a:]>(de));
          }
        }
      }
      return result;
    }

    template <typename Var, typename De> static Var read_var_object(De& de)
    {
      using obj_type = typename Var::obj_type;
      no_object_capture cap{de};

      de.skip_to_value();
      if(de.advance() != '{')
      {
        throw std::runtime_error("Expected '{' at start of JSON object");
      }

      de.ltrim();
      if(not de.at_end() and de.peek() == '}')
      {
        de.advance();
        return obj_type{};
      }

      obj_type               value{};
      const std::string_view key = read_member_key(de, cap);
      if(key == "__type")
      {
        Var id = de.template load<Var>();
        if(auto wrapped = read_wrapped(de, id))
        {
          return *std::move(wrapped);
        }
        value.insert_or_assign("__type", std::move(id));
      }
      else
      {
        read_member_value(de, value, cap, key);
      }
      while(next_member(de, cap))
      {
        read_member_value(de, value, cap, read_member_key(de, cap));
      }
      return value;
    }

    template <typename Ser, typename Agg>
    static void write_commented_object(Ser& ser, Agg const& value)
    {
      using node_type        = serde::comments_of<Agg>;
      auto&            state = ser.comments_;
      node_type const* node  = state.slot.template take<node_type const>();
      std::string_view deferred;

      typename Ser::nest members;

      auto flush_deferred = [&] {
        if(not deferred.empty())
        {
          ser.write_char(' ');
          ser.write_comment(deferred);
          deferred = {};
        }
      };

      ser.write_char('{');
      if(node != nullptr and not serde::comment(*node).trailing.empty())
      {
        ser.write_char(' ');
        ser.write_comment(serde::comment(*node).trailing);
        members.enter(ser);
      }

      template for(constexpr auto member : define_static_array(
                       nonstatic_data_members_of(^^Agg, std::meta::access_context::current())))
      {
        constexpr bool omit        = serde::omits_when_empty(member);
        constexpr auto node_member = serde::detail::comment_member_of<member>();
        constexpr bool scalar_node = std::same_as<
            std::remove_cvref_t<typename[:type_of(node_member):]>, serde::comment_block>;
        auto const& member_value = value.[:member:];
        if constexpr(omit)
        {
          if(serde::is_empty_value(member_value))
          {
            continue;
          }
        }
        members.open(ser);
        flush_deferred();
        if(node != nullptr)
        {
          ser.write_comment_lines(serde::comment(node->[:node_member:]).leading);
        }
        ser.newline();
        static constexpr std::string_view key_token = quoted_key<member, true>();
        ser.write_raw(key_token);
        if constexpr(not scalar_node)
        {
          if(node != nullptr)
          {
            state.slot.give(node->[:node_member:]);
          }
        }
        reflex::visit(
            [&ser](auto const& v) {
              write_alternative<std::remove_cvref_t<decltype(member_value)>>(ser, v);
            },
            member_value);
        const bool written_inside = state.slot.node == nullptr;
        state.slot                = {};
        if(node != nullptr and (scalar_node or not written_inside))
        {
          deferred = serde::comment(node->[:node_member:]).trailing;
        }
      }
      flush_deferred();
      if(node != nullptr and not serde::comment(*node).footer.empty())
      {
        members.enter(ser);
        ser.write_comment_lines(serde::comment(*node).footer);
      }
      members.close(ser, '}');
    }
  };

  struct indent_state
  {
    int depth = 0;
  };

  /** @brief The indent state of a serializer writing comments: @p width and @p fill come from
   * the layout read with the tree, 0 when it measured nothing.
   */
  struct layout_indent_state : indent_state
  {
    int  width = 0;
    char fill  = ' ';
  };

  struct no_indent_state
  {};

  /** @brief The JSON reader's capture state.
   *
   * @p fresh_line makes the next skip start on a new line, at document start. @p broke_line tells
   * whether the last skip that consumed anything crossed a line break, @p indent_char is the
   * first byte of the indentation it measured. @p newline_last is true when the last byte it
   * consumed was a line break.
   */
  struct comment_capture : serde::detail::comment_capture
  {
    bool fresh_line   = false;
    bool broke_line   = false;
    bool newline_last = false;
    char indent_char  = ' ';
  };

  /** @brief The lines of the block comment body @p raw, one entry per line.
   *
   * Continuation lines lose their indentation and, when every non-empty one starts with `*`, that
   * decoration. An empty first or last line, the opening or closing line of a boxed comment, is
   * dropped.
   *
   * @return the lines, and whether the first one was kept, the one sharing a line with the
   * preceding token
   */
  inline std::pair<std::vector<std::string>, bool> split_block_comment(std::string_view raw)
  {
    std::vector<std::string_view> lines;
    for(auto part : raw | std::views::split('\n'))
    {
      lines.emplace_back(part.begin(), part.end());
    }
    bool decorated = false;
    for(std::size_t i = 1; i < lines.size(); ++i)
    {
      const auto start = lines[i].find_first_not_of(" \t");
      lines[i].remove_prefix(start == std::string_view::npos ? lines[i].size() : start);
    }
    for(std::size_t i = 1; i < lines.size(); ++i)
    {
      if(lines[i].empty())
      {
        continue;
      }
      decorated = lines[i].starts_with('*');
      if(not decorated)
      {
        break;
      }
    }
    if(decorated)
    {
      for(std::size_t i = 1; i < lines.size(); ++i)
      {
        if(not lines[i].empty())
        {
          lines[i].remove_prefix(1);
        }
      }
    }
    std::vector<std::string> out;
    for(auto line : lines)
    {
      out.emplace_back(serde::detail::comment_body(line));
    }
    bool first_kept = true;
    if(out.size() > 1 and out.back().empty())
    {
      out.pop_back();
    }
    if(out.size() > 1 and out.front().empty())
    {
      out.erase(out.begin());
      first_kept = false;
    }
    return {std::move(out), first_kept};
  }

  /** @brief How many reads of one deserializer are running, one inside the other. */
  struct read_depth
  {
    std::size_t running = 0;
  };

  /** @brief Stands in for read_depth in a reader that ignores what follows the value. */
  struct no_read_depth
  {};
  } // namespace detail

  /** @brief Output options of json::serializer, its second template argument. */
  struct options
  {
    int  indent   = 0;
    bool comments = false;

    constexpr bool operator==(options const&) const = default;
  };

  /** @brief Input options of json::deserializer, its second template argument. */
  struct read_options
  {
    bool                comments        = false;
    bool                trailing_commas = false;
    serde::unknown_keys unknown_keys    = serde::unknown_keys::error;
    serde::trailing     trailing        = serde::trailing::ignore;

    constexpr bool operator==(read_options const&) const = default;
  };

  template <typename OutputIt, options Opts = options{}>
  class serializer : public serde::detail::serializer_base<OutputIt>
  {
  public:
    using serde::detail::serializer_base<OutputIt>::serializer_base;

    static constexpr options opts = Opts;

    static_assert(Opts.indent >= 0, "json::options::indent cannot be negative");
    static_assert(
        Opts.indent > 0 or not Opts.comments,
        "json::options: comments need indent > 0. A // comment runs to the end of its line, and "
        "indent 0 writes the whole document on one line");

    template <typename T, auto X>
      requires std::constructible_from<OutputIt, T&> and (std::constant_wrapper<X>::value == Opts)
    serializer(T& out, std::constant_wrapper<X>) : serde::detail::serializer_base<OutputIt>(out)
    {}

    static constexpr std::string_view format_name = "JSON";

  private:
    friend serde::detail::serializer_base<OutputIt>;
    friend struct detail::json_access;

    static constexpr std::string_view key_separator = Opts.indent > 0 ? ": " : ":";

    [[no_unique_address]] typename[:Opts.comments     ? ^^detail::layout_indent_state
                                    : Opts.indent > 0 ? ^^detail::indent_state
                                                      : ^^detail::no_indent_state:] indent_{};

    [[no_unique_address]] typename[:Opts.comments ? ^^serde::detail::comment_emit
                                                  : ^^serde::detail::no_comment_state:] comments_{};

    /** @brief The width of one indent level: the layout of the tree being written, when it
     * measured one, otherwise the options'.
     */
    constexpr int indent_width() const
    {
      if constexpr(Opts.comments)
      {
        if(comments_.active and indent_.width > 0)
        {
          return indent_.width;
        }
      }
      return Opts.indent;
    }

    /** @brief Writes an object key as a JSON string. Text, and a type made from text, go through
     * serialize.
     */
    template <typename K> void write_key(K const& key)
    {
      static_assert(
          not serde::detail::overridden_key_c<K, serializer>,
          serde::detail::overridden_key_error<K>());
      static_assert(
          not serde::detail::refused_key_c<K>
              and (not serde::detail::members_c<K> or str_c<K>
                   or reflex::tag_invocable_c<tag_t<serde::serialize>, serializer&, K const&>),
          serde::detail::key_type_error<K>());
      if constexpr(serde::detail::coded_key_c<K>)
      {
        detail::write_quoted(*this, serde::detail::key_text(key));
      }
      else
      {
        serialize(*this, key);
      }
    }

    /** @brief Writes a line break and the indent of the current depth. */
    void newline()
      requires(Opts.indent > 0)
    {
      static constexpr std::string_view spaces = "                                                "
                                                 "                ";
      static constexpr std::string_view tabs = "\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t";
      std::string_view                  run  = spaces;
      if constexpr(Opts.comments)
      {
        if(comments_.active and indent_.width > 0 and indent_.fill == '\t')
        {
          run = tabs;
        }
      }
      this->write_char('\n');
      auto n = static_cast<std::size_t>(indent_.depth * indent_width());
      while(n > 0)
      {
        const std::size_t len = std::min(n, run.size());
        this->write_raw(run.substr(0, len));
        n -= len;
      }
    }

    /** @brief Writes `// ` and @p text, or a bare `//` for an empty @p text.
     * @throws std::runtime_error when @p text holds a line break
     */
    void write_comment(std::string_view text)
      requires(Opts.comments)
    {
      serde::detail::check_comment_line(text, "", format_name);
      if(text.empty())
      {
        this->write_raw("//");
        return;
      }
      this->write_raw("// ");
      this->write_raw(text);
    }

    /** @brief Writes @p lines, each on its own line at the current depth, a blank line entry as
     * an empty line.
     */
    void write_comment_lines(std::vector<std::string> const& lines)
      requires(Opts.comments)
    {
      for(auto const& line : lines)
      {
        if(line == serde::blank_line)
        {
          this->write_char('\n');
        }
        else
        {
          newline();
          write_comment(line);
        }
      }
    }

    /** @brief Takes the indent from @p node's layout and writes its header, called by
     * dump(value, comments).
     */
    template <typename Node>
    void begin_dump(Node const& node)
      requires(Opts.comments)
    {
      if constexpr(serde::detail::comment_tree_c<Node>)
      {
        indent_.width = serde::layout_of(node).indent;
        indent_.fill  = serde::layout_of(node).indent_char;
      }
      for(auto const& line : serde::comment(node).leading)
      {
        if(line != serde::blank_line)
        {
          write_comment(line);
        }
        this->write_char('\n');
      }
    }

    /** @brief Writes the footer of a root that is not an aggregate and the final line break,
     * called by dump(value, comments).
     */
    template <typename Node>
    void end_dump(Node const& node)
      requires(Opts.comments)
    {
      bool final_newline = true;
      if constexpr(serde::detail::comment_tree_c<Node>)
      {
        final_newline = serde::layout_of(node).final_newline;
      }
      else
      {
        for(auto const& line : node.footer)
        {
          this->write_char('\n');
          if(line != serde::blank_line)
          {
            write_comment(line);
          }
        }
      }
      if(final_newline)
      {
        this->write_char('\n');
      }
      indent_.width = 0;
    }

    /** @brief One container being written: separators, line breaks and the depth it opened.
     *
     * The depth is entered at the first item and left at the closing token, or on unwinding, so
     * an empty container stays on one line and a throwing value leaves the depth right.
     */
    class nest
    {
      serializer* ser_   = nullptr;
      bool        first_ = true;

    public:
      nest()                       = default;
      nest(nest const&)            = delete;
      nest& operator=(nest const&) = delete;

      ~nest()
      {
        if constexpr(Opts.indent > 0)
        {
          if(ser_ != nullptr)
          {
            --ser_->indent_.depth;
          }
        }
      }

      /** @brief Writes what precedes the next item: a comma after the first, then its line. */
      void item(serializer& ser)
      {
        open(ser);
        if constexpr(Opts.indent > 0)
        {
          ser.newline();
        }
      }

      /** @brief Writes the comma before the next item, after the first, and enters the depth. */
      void open(serializer& ser)
      {
        if(not first_)
        {
          ser.write_char(',');
        }
        first_ = false;
        enter(ser);
      }

      /** @brief Enters the depth if not yet entered, so the closing token goes on its own line. */
      void enter(serializer& ser)
      {
        if constexpr(Opts.indent > 0)
        {
          if(ser_ == nullptr)
          {
            ser_ = &ser;
            ++ser.indent_.depth;
          }
        }
      }

      /** @brief Writes the closing token @p close, on its own line when an item was written. */
      void close(serializer& ser, char close)
      {
        if constexpr(Opts.indent > 0)
        {
          if(ser_ != nullptr)
          {
            --ser.indent_.depth;
            ser_ = nullptr;
            ser.newline();
          }
        }
        ser.write_char(close);
      }
    };

  public:
    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, null_t const&)
    {
      ser.write_raw("null");
      return ser.out();
    }

    template <typename T>
    friend OutputIt
        tag_invoke(tag_t<serde::serialize>, serializer& ser, std::optional<T> const& value)
    {
      if(value.has_value())
      {
        serialize(ser, *value);
      }
      else
      {
        ser.write_raw("null");
      }
      return ser.out();
    }

    template <str_c Str>
    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, Str const& value)
    {
      if constexpr(meta::is_template_instance_of(^^Str, ^^std::array))
      {
        detail::write_quoted(
            ser, std::string_view{value.data(), ::strnlen(value.data(), value.size())});
      }
      else
      {
        detail::write_quoted(ser, std::string_view{value});
      }
      return ser.out();
    }

    template <number_c Num>
    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, Num const& value)
    {
      // The JSON grammar has no literal for a non-finite number, so emitting one
      // would produce a document no conforming reader accepts. Checked here and
      // not in write_digits, which the CSV and XML backends share and where
      // inf and nan do round-trip.
      if constexpr(std::floating_point<Num>)
      {
        if(not std::isfinite(value))
        {
          throw std::runtime_error("JSON has no literal for a non-finite number");
        }
      }
      serde::detail::write_digits(ser, value);
      return ser.out();
    }

    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, std::byte value)
    {
      serde::detail::write_digits(ser, std::to_integer<unsigned>(value));
      return ser.out();
    }

    template <std::same_as<char> Char>
    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, Char value)
    {
      ser.write_char('"');
      if(detail::needs_escape(value))
      {
        detail::write_escape(ser, value);
      }
      else
      {
        ser.write_char(value);
      }
      ser.write_char('"');
      return ser.out();
    }

    template <std::same_as<boolean> Boolean>
    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, Boolean value)
    {
      ser.write_raw(value ? "true" : "false");
      return ser.out();
    }

    template <serde::detail::formatted_c T>
    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, T const& value)
    {
      // The rendered text has to be scanned before it reaches the sink, so it
      // cannot be formatted straight through. Anything a formatter is likely to
      // produce here fits the stack buffer.
      std::array<char, 128> buf{};
      const auto            r = std::format_to_n(buf.data(), buf.size(), "{}", value);
      if(static_cast<std::size_t>(r.size) <= buf.size())
      {
        detail::write_quoted(ser, std::string_view{buf.data(), static_cast<std::size_t>(r.size)});
      }
      else
      {
        detail::write_quoted(ser, std::format("{}", value));
      }
      return ser.out();
    }

    template <serde::detail::sequence_c Seq>
    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, Seq const& value)
    {
      ser.write_char('[');
      if(value.empty())
      {
        ser.write_char(']');
        return ser.out();
      }

      if constexpr(Opts.indent > 0)
      {
        nest items;
        for(const auto& elem : value)
        {
          items.item(ser);
          serialize(ser, elem);
        }
        items.close(ser, ']');
        return ser.out();
      }

      auto view = std::views::all(value);

      for(const auto& elem : view | std::views::take(value.size() - 1))
      {
        serialize(ser, elem);
        ser.write_char(',');
      }
      serialize(ser, view.back());

      ser.write_char(']');
      return ser.out();
    }

    template <serde::detail::entry_c Pair>
    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, Pair const& value)
    {
      ser.write_char('{');
      nest entry;
      entry.item(ser);
      ser.write_key(value.first);
      ser.write_raw(key_separator);
      reflex::visit(
          [&ser](const auto& v) {
            detail::write_alternative<std::remove_cvref_t<decltype(value.second)>>(ser, v);
          },
          value.second);
      entry.close(ser, '}');
      return ser.out();
    }

    template <serde::detail::entries_c Map>
    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, Map const& value)
    {
      static_assert(
          not serde::detail::ext_json_type_v<std::remove_cvref_t<typename Map::key_type>>,
          std::string(display_string_of(dealias(^^typename Map::key_type)))
              + " cannot be a JSON object key: its Extended JSON form is a document, not a "
                "string");

      ser.write_char('{');

      nest entries;

      for(const auto& [key, val] : value)
      {
        entries.item(ser);
        ser.write_key(key);
        ser.write_raw(key_separator);
        reflex::visit(
            [&ser]<typename U>(const U& v) {
              using var_type = typename Map::mapped_type;
              constexpr bool alternative =
                  std::ranges::contains(detail::aggregate_types_of_var<var_type>(), ^^U);
              if constexpr(alternative)
              {
                static_assert(
                    detail::poly_writer_agrees<U, serializer>(),
                    "a poly::var alternative has a JSON deserialize overload, and its JSON "
                    "serialize overload takes this serializer but not the default "
                    "json::serializer, or the reverse: write it generic over "
                    "json::serializer<OutputIt, Opts>");
              }
              if constexpr(
                  alternative
                  and not reflex::tag_invocable_c<tag_t<serde::serialize>, serializer&, U const&>)
              {
                serialize(ser, v, std::cw<true>);
              }
              else if constexpr(alternative and detail::poly_round_trip<U>::value)
              {
                ser.write_char('{');
                nest members;
                members.item(ser);
                ser.write_raw(Opts.indent > 0 ? "\"__type\": " : "\"__type\":");
                serialize(ser, std::hash<std::string_view>{}(identifier_of(dealias(decay(^^U)))));
                members.item(ser);
                ser.write_raw(Opts.indent > 0 ? "\"value\": " : "\"value\":");
                serialize(ser, v);
                members.close(ser, '}');
              }
              else
              {
                detail::write_alternative<var_type>(ser, v);
              }
            },
            val);
      }
      entries.close(ser, '}');
      return ser.out();
    }

    template <visitable_c T>
    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, T const& value)
    {
      visit([&ser](const auto& v) { detail::write_alternative<T>(ser, v); }, value);
      return ser.out();
    }
  };

  template <typename... TArgs>
  serializer(std::basic_string<TArgs...> & out)
      -> serializer<std::back_insert_iterator<std::basic_string<TArgs...>>>;
  serializer(std::ofstream & out) -> serializer<std::ostreambuf_iterator<char>>;
  serializer(std::ostringstream & out) -> serializer<std::ostreambuf_iterator<char>>;
  REFLEX_SERDE_TAGGED_SERIALIZER_DEDUCTION_GUIDES(serializer);

  template <
      typename OutputIt,
      options                  Opts,
      serde::detail::members_c Agg,
      typename TagT = std::false_type>
    // std::array<char> may be considered as an aggregate
    requires(not(str_c<Agg> or serde::detail::sequence_c<Agg>))
  OutputIt tag_invoke(
      tag_default_t<serde::serialize>, serializer<OutputIt, Opts> & ser, Agg const& value,
      TagT = {})
  {
    constexpr bool tag = TagT::value;

    if constexpr(Opts.comments and not tag and serde::detail::reflected_aggregate_c<Agg>)
    {
      if(detail::json_access::commenting(ser))
      {
        detail::json_access::write_commented_object(ser, value);
        return ser.out();
      }
    }

    ser.write_char('{');

    detail::json_access::nest<serializer<OutputIt, Opts>> members;

    if constexpr(tag)
    {
      members.item(ser);
      ser.write_raw("\"__type\"");
      ser.write_raw(Opts.indent > 0 ? ": " : ":");
      // Hashing at compile time would change the emitted id, which is a wire format
      // break.
      static auto expected_id = std::hash<std::string_view>{}(identifier_of(dealias(decay(^^Agg))));
      serialize(ser, expected_id);
    }

    static constexpr auto type = decay(type_of(^^value));
    template for(constexpr auto member : define_static_array(
                     nonstatic_data_members_of(type, std::meta::access_context::current())))
    {
      constexpr bool omit         = serde::omits_when_empty(member);
      auto const&    member_value = value.[:member:];
      if constexpr(omit)
      {
        if(serde::is_empty_value(member_value))
        {
          continue;
        }
      }
      members.item(ser);
      static constexpr std::string_view key_token = detail::quoted_key<member, (Opts.indent > 0)>();
      ser.write_raw(key_token);
      reflex::visit(
          [&ser](const auto& v) {
            detail::write_alternative<std::remove_cvref_t<decltype(member_value)>>(ser, v);
          },
          member_value);
    }
    members.close(ser, '}');
    return ser.out();
  }

  template <std::input_iterator InputIt, read_options Opts = read_options{}>
  class deserializer : public serde::detail::subrange_deserializer<InputIt>
  {
    using base = serde::detail::subrange_deserializer<InputIt>;
    using base::cursor_;

    // Backs read_key() when the key cannot be borrowed. One buffer, not a pool:
    // a key is consumed by object_visit and dead before the next key is read.
    std::string key_buf_;

  public:
    using base::at_end;
    using base::base;

    static constexpr read_options read_opts = Opts;

    template <typename T, auto X>
      requires std::constructible_from<base, T> and (std::constant_wrapper<X>::value == Opts)
    deserializer(T&& in, std::constant_wrapper<X>) : base(std::forward<T>(in))
    {}

    template <auto X>
      requires(std::constant_wrapper<X>::value == Opts)
    deserializer(InputIt first, InputIt last, std::constant_wrapper<X>) : base(first, last)
    {}

    InputIt begin() const
    {
      return cursor_.begin();
    }

    InputIt end() const
    {
      return cursor_.end();
    }

    auto peek() const
    {
      if(at_end())
      {
        throw std::runtime_error("Unexpected end of JSON input");
      }
      return *cursor_.begin();
    }

    auto advance()
    {
      const auto c = peek();
      cursor_.advance(1);
      return c;
    }

    void advance_to(InputIt pos)
    {
      cursor_ = {pos, cursor_.end()};
    }

    void expect(std::string_view token)
    {
      for(char expected : token)
      {
        if(advance() != expected)
        {
          throw std::runtime_error(std::format("Expected '{}'", token));
        }
      }
    }

    // reflex::is_space accepts 0x09 to 0x0D and 0x20, so it also takes VT and
    // FF, which JSON's grammar does not. This parser has always accepted them.
    // Narrowing to " \t\n\r" would change what parses.
    void ltrim()
    {
      if constexpr(Opts.comments)
      {
        skip_space_and_comments();
      }
      else
      {
        while(not at_end() and reflex::is_space(*cursor_.begin()))
        {
          cursor_.advance(1);
        }
      }
    }

  private:
    friend base;
    friend serde::deserialize_cpo;
    friend struct detail::json_access;

    [[no_unique_address]] typename[:Opts.comments ? ^^detail::comment_capture
                                                  : ^^serde::detail::no_comment_state:] comments_{};

    [[no_unique_address]] typename[:Opts.trailing == serde::trailing::error
                                        ? ^^detail::read_depth
                                        : ^^detail::no_read_depth:] depth_{};

    /** @brief Calls @p read, and when no other read is running throws if it left anything but
     * whitespace and accepted comments. Called by deserialize and load_commented, which nest.
     */
    template <typename Read>
    std::invoke_result_t<Read&> outermost(Read&& read)
      requires(Opts.trailing == serde::trailing::error)
    {
      auto value = [this, &read] {
        ++depth_.running;
        scope_guard leave{[this] { --depth_.running; }};
        return read();
      }();
      if(depth_.running == 0)
      {
        ltrim();
        if(not at_end())
        {
          throw std::runtime_error("Unexpected text after the JSON value");
        }
      }
      return value;
    }

    /** @brief Reads the document header into @p node's leading lines, called by load_commented. */
    template <typename Node>
    void begin_commented(Node& node)
      requires(Opts.comments)
    {
      comments_.root       = true;
      comments_.fresh_line = true;
      skip_space_and_comments();
      take_leading(serde::comment(node).leading);
    }

    /** @brief Reads the document footer into @p node's footer and records the final line break. */
    template <typename Node>
    void end_commented(Node& node)
      requires(Opts.comments)
    {
      drop_pending();
      skip_space_and_comments();
      take_leading(serde::comment(node).footer);
      if constexpr(serde::detail::comment_tree_c<Node>)
      {
        if constexpr(base::bulk_scan)
        {
          serde::layout_of(node).final_newline = this->input().ends_with('\n');
        }
        else
        {
          serde::layout_of(node).final_newline = comments_.newline_last;
        }
      }
    }

    /** @brief Moves the pending comments read on the previous token's line into @p trailing,
     * joined by one space and after one space when @p trailing is not empty.
     */
    void take_trailing(std::string& trailing)
      requires(Opts.comments)
    {
      auto&       pending = comments_.pending;
      std::size_t n       = 0;
      for(; n < pending.size() and pending[n].same_line; ++n)
      {
        if(not trailing.empty())
        {
          trailing += ' ';
        }
        trailing += pending[n].text;
      }
      pending.erase(pending.begin(), pending.begin() + static_cast<std::ptrdiff_t>(n));
    }

    /** @brief Moves every pending comment and blank line into @p lines. */
    void take_leading(std::vector<std::string>& lines)
      requires(Opts.comments)
    {
      for(auto& entry : comments_.pending)
      {
        lines.push_back(std::move(entry.text));
      }
      comments_.pending.clear();
    }

    /** @brief Drops every pending comment. */
    void drop_pending()
      requires(Opts.comments)
    {
      comments_.pending.clear();
    }

    /** @brief Skips what may precede a value: nothing, or whitespace and comments when the
     * read options accept comments, so a value opening the document may follow a comment.
     */
    void skip_to_value()
    {
      if constexpr(Opts.comments)
      {
        skip_space_and_comments();
      }
    }

    /** @brief Skips whitespace, line comments and block comments.
     *
     * While load_commented runs, each comment and each blank line is queued as pending, with
     * whether it sits on the line of the preceding token, and the indentation of the line the
     * next token starts is measured.
     */
    void skip_space_and_comments()
      requires(Opts.comments)
    {
      auto&       cap       = comments_;
      const bool  capture   = cap.active;
      bool        crossed   = cap.fresh_line;
      bool        same_line = not crossed;
      bool        blank     = crossed;
      bool        consumed  = false;
      std::size_t column    = 0;
      char        fill      = ' ';
      std::string text;
      cap.fresh_line   = false;
      cap.newline_last = false;
      while(not at_end())
      {
        const char c = *cursor_.begin();
        if(c == '\n')
        {
          if(capture and crossed and blank)
          {
            cap.pending.push_back({std::string{serde::blank_line}, 0, false});
          }
          crossed   = true;
          same_line = false;
          blank     = true;
          column    = 0;
          cursor_.advance(1);
          consumed         = true;
          cap.newline_last = true;
          continue;
        }
        if(reflex::is_space(c))
        {
          if(blank)
          {
            fill = column == 0 ? c : fill;
            ++column;
          }
          cursor_.advance(1);
          consumed         = true;
          cap.newline_last = false;
          continue;
        }
        if(c != '/')
        {
          break;
        }
        cursor_.advance(1);
        consumed         = true;
        cap.newline_last = false;
        const char kind  = at_end() ? '\0' : *cursor_.begin();
        if(kind == '/')
        {
          cursor_.advance(1);
          read_line_comment(capture ? &text : nullptr);
          if(capture)
          {
            cap.pending.push_back(
                {std::string{serde::detail::comment_body(text)}, column, same_line});
          }
          blank = false;
        }
        else if(kind == '*')
        {
          cursor_.advance(1);
          const bool multi_line = read_block_comment(capture ? &text : nullptr);
          if(capture)
          {
            auto [lines, first_kept] = detail::split_block_comment(text);
            bool on_line             = same_line and first_kept;
            for(auto& line : lines)
            {
              cap.pending.push_back({std::move(line), column, on_line});
              on_line = false;
            }
          }
          if(multi_line)
          {
            crossed   = true;
            same_line = false;
          }
          blank = false;
        }
        else
        {
          throw std::runtime_error("Unexpected '/' in JSON");
        }
      }
      if(consumed)
      {
        cap.broke_line = crossed;
        if(crossed and blank)
        {
          cap.line_column = column;
          cap.indent_char = fill;
        }
      }
    }

    void read_line_comment(std::string* text)
    {
      if constexpr(base::bulk_scan)
      {
        const std::string_view rest = this->rest();
        const std::size_t      end  = std::min(rest.find('\n'), rest.size());
        if(text != nullptr)
        {
          text->assign(rest.substr(0, end));
        }
        this->skip(end);
      }
      else
      {
        if(text != nullptr)
        {
          text->clear();
        }
        while(not at_end() and *cursor_.begin() != '\n')
        {
          if(text != nullptr)
          {
            text->push_back(*cursor_.begin());
          }
          cursor_.advance(1);
        }
      }
    }

    bool read_block_comment(std::string* text)
    {
      if constexpr(base::bulk_scan)
      {
        const std::string_view rest = this->rest();
        const std::size_t      end  = rest.find("*/");
        if(end == std::string_view::npos)
        {
          throw std::runtime_error("Unterminated JSON comment");
        }
        const std::string_view body = rest.substr(0, end);
        if(text != nullptr)
        {
          text->assign(body);
        }
        this->skip(end + 2);
        return body.find('\n') != std::string_view::npos;
      }
      else
      {
        if(text != nullptr)
        {
          text->clear();
        }
        bool multi_line = false;
        bool star       = false;
        while(not at_end())
        {
          const char c = *cursor_.begin();
          cursor_.advance(1);
          if(star and c == '/')
          {
            if(text != nullptr)
            {
              text->pop_back();
            }
            return multi_line;
          }
          star       = c == '*';
          multi_line = multi_line or c == '\n';
          if(text != nullptr)
          {
            text->push_back(c);
          }
        }
        throw std::runtime_error("Unterminated JSON comment");
      }
    }

  public:
    // Reads an object key and hands back a view of it.
    //
    // The view points into the input buffer, not into anything the parse owns,
    // so advancing the cursor does not invalidate it. A key borrowed here never
    // reaches the caller: object_visit copies what it needs into the target, and
    // the fallback below parks a decoded key in key_buf_, which the next key
    // overwrites.
    //
    // Values are a different matter. A std::string_view member does hand a borrow
    // to the caller, deliberately, and carries the input-lifetime contract with
    // it. That is the string reader's business, not this one's, and it is why
    // the fallback here can keep using a buffer the next call reuses.
    //
    // The fast path is a key with no escape on a contiguous cursor, which is
    // every key in practice. It borrows. Everything else, an escaped key or a
    // non-contiguous cursor, goes through the ordinary string reader and lands
    // in key_buf_, so the escape semantics are not duplicated here.
    std::string_view read_key()
    {
      if constexpr(base::bulk_scan)
      {
        const std::string_view sv = this->rest();
        if(sv.size() >= 2 and sv.front() == '"')
        {
          // With no backslash in the body, the first quote after the opening one
          // is necessarily the terminator, so the escaped-quote walk is not
          // needed. Both scans are bounded by the key.
          const std::size_t end = sv.find('"', 1);
          if(end != std::string_view::npos)
          {
            const std::string_view span = sv.substr(1, end - 1);
            if(span.find('\\') == std::string_view::npos)
            {
              this->skip(end + 1);
              return span;
            }
          }
        }
      }
      key_buf_ = this->template load<std::string>();
      return key_buf_;
    }

    // makes load() without an explicit type read a json::value
    using default_load_type = json::value;

    friend auto tag_invoke(tag_t<serde::deserialize>, deserializer& de)
    {
      return deserialize(de, std::type_identity<json::value>{});
    }

    friend auto
        tag_invoke(tag_t<serde::deserialize>, deserializer& de, std::type_identity<json::null_t>)
    {
      de.skip_to_value();
      de.expect("null");
      return null;
    }

    template <typename T>
    friend std::optional<T> tag_invoke(
        tag_t<serde::deserialize>,
        deserializer& de,
        std::type_identity<std::optional<T>>)
    {
      de.skip_to_value();
      if(de.peek() == 'n')
      {
        de.expect("null");
        return std::nullopt;
      }
      else
      {
        return de.template load<T>();
      }
    }

    // Offset of the closing quote of the string body starting at `sv[0]`, having
    // skipped over any quote that is itself escaped.
    //
    // Linear, and it has to be argued because the obvious spelling is not. Each
    // resumed find() starts strictly after the previous candidate, so the
    // forward scans are disjoint. The backwards run counts are disjoint too:
    // two candidate quotes cannot share a backslash run, the earlier quote sits
    // between them. So the whole thing is bounded by the string length, not by
    // the length times the number of escapes.
    static std::size_t find_terminator(std::string_view sv)
    {
      std::size_t end = sv.find('"');
      while(end != std::string_view::npos)
      {
        std::size_t run = end;
        while(run > 0 and sv[run - 1] == '\\')
        {
          --run;
        }
        if(((end - run) % 2) == 0)
        {
          return end;
        }
        end = sv.find('"', end + 1);
      }
      throw std::runtime_error("Unterminated JSON string");
    }

    // Borrowed read. A std::string_view destination is handed a view of the input
    // rather than a copy, and choosing that member type is the opt-in.
    //
    // LIFETIME: the view is valid only while the input this deserializer was given
    // stays alive and unmodified. Nothing in the type system enforces that, so
    // `json::deserializer{std::string{...}}.load<T>()` leaves every borrowed
    // member dangling. Deserialize from an lvalue that outlives the result, or
    // from serde::mmap_input_stream.
    //
    // An escaped value has no borrowed form: the decoded bytes are not a run of
    // the input, and there is nowhere to put them that outlives the parse. It
    // throws. Whether a value carries an escape is the producer's choice rather
    // than the schema's, so this is the caller's risk to take, deliberately.
    //
    // The escape is found before a single byte is emitted, not partway through:
    // find_terminator bounds the body first, then one scan decides. So there is
    // no partial write to unwind, and the throw leaves the cursor untouched.
    template <str_c Str>
      requires serde::detail::borrowed_string_sink_c<Str> and deserializer::bulk_scan
    friend Str tag_invoke(tag_t<serde::deserialize>, deserializer& de, std::type_identity<Str>)
    {
      de.skip_to_value();
      if(de.advance() != '"')
      {
        throw std::runtime_error("Expected '\"' at start of JSON string");
      }

      const std::string_view sv   = de.rest();
      const std::string_view span = sv.substr(0, find_terminator(sv));
      if(span.find('\\') != std::string_view::npos)
      {
        throw std::runtime_error(
            "JSON: a borrowed string destination cannot hold an escaped value");
      }
      de.skip(span.size() + 1);
      return Str{span};
    }

    // A string destination that neither owns the storage the decoded bytes would
    // go into nor can be pointed at the input. Two shapes reach here: a type that
    // owns nothing and cannot be built from a run, char const* being one, and a
    // std::string_view on the streaming cursor, where there is no buffer to point
    // at because the input arrives a character at a time.
    //
    // Refused here rather than left to the fill path below, which is written
    // against iterators and so accepts a view syntactically, then fails on the
    // assignment with a message naming neither the type nor the member.
    //
    // A separate overload rather than a static_assert inside the good one: the
    // assert alone does not stop the body from instantiating, so the original
    // error still followed it. It returns Str rather than auto for the same
    // reason, so the caller does not then report a void conversion on top.
    template <str_c Str>
      requires(not serde::detail::string_sink_c<Str>)
          and (not(serde::detail::borrowed_string_sink_c<Str> and deserializer::bulk_scan))
    friend Str tag_invoke(tag_t<serde::deserialize>, deserializer& de, std::type_identity<Str>)
    {
      if constexpr(serde::detail::borrowed_string_sink_c<Str>)
      {
        static_assert(
            false,
            std::string(display_string_of(dealias(^^Str)))
                + " cannot be a JSON string destination on this cursor: a borrowed read needs a"
                  " contiguous input to point at, and this deserializer reads a character at a"
                  " time (use std::string, or deserialize from a contiguous input)");
      }
      else
      {
        static_assert(
            false,
            std::string(display_string_of(dealias(^^Str)))
                + " cannot be a JSON string destination: it does not own writable storage"
                  " (expected std::string, reflex::heapless::string<N> or std::array<char, N>)");
      }
      std::unreachable();
    }

    template <str_c Str>
      requires serde::detail::string_sink_c<Str>
    friend auto tag_invoke(tag_t<serde::deserialize>, deserializer& de, std::type_identity<Str>)
    {
      de.skip_to_value();
      if(de.advance() != '"')
      {
        throw std::runtime_error("Expected '\"' at start of JSON string");
      }

      Str value{};

      auto push = [&value] {
        if constexpr(serde::detail::growable_string_sink_c<Str>)
        {
          return [&value](char c) { value.push_back(c); };
        }
        else
        {
          return [it = std::begin(value), end = std::end(value)](char c) mutable {
            if(it == end)
            {
              throw std::out_of_range("String too long to fit in target type");
            }
            *it++ = c;
          };
        }
      }();

      // Appends a whole run. std::string takes it as one memcpy, which is the
      // point of the bulk path. A fixed-capacity target has no bulk append and
      // falls back to the per-character push, which keeps its bounds check: an
      // up-front check against the encoded length would wrongly reject a string
      // whose *decoded* length fits, since an escape is 2 or 6 bytes in and 1
      // byte out.
      auto append_run = [&value, &push](std::string_view run) {
        if constexpr(requires { value.append(std::string_view{}); })
        {
          value.append(run);
        }
        else
        {
          for(const char c : run)
          {
            push(c);
          }
        }
      };

      if constexpr(deserializer::bulk_scan)
      {
        const std::string_view sv = de.rest();

        // The bound, located once. Everything below is confined to it, so no
        // scan can run off into the rest of the document.
        const std::size_t      end  = find_terminator(sv);
        const std::string_view span = sv.substr(0, end);

        // The overwhelmingly common case: no escape at all, so the body is one
        // contiguous run and goes across in one append.
        std::size_t n = span.find('\\');
        if(n == std::string_view::npos)
        {
          append_run(span);
          de.skip(end + 1);
          return value;
        }

        std::size_t start = 0;
        while(true)
        {
          append_run(span.substr(start, n - start));

          std::size_t i    = n + 1;
          auto        next = [&span, &i]() -> char {
            if(i >= span.size())
            {
              throw std::runtime_error("Unterminated JSON string");
            }
            return span[i++];
          };
          const char esc    = next();
          const int  simple = detail::simple_escape(esc);
          if(simple >= 0)
          {
            push(static_cast<char>(simple));
          }
          else
          {
            detail::decode_rare_escape(esc, next, push);
          }
          start = i;

          n = span.find('\\', start);
          if(n == std::string_view::npos)
          {
            append_run(span.substr(start));
            break;
          }
        }
        de.skip(end + 1);
        return value;
      }
      else
      {
        while(not de.at_end())
        {
          const char c = de.advance();
          if(c == '"')
          {
            return value;
          }

          if(c == '\\')
          {
            const char esc    = de.advance();
            const int  simple = detail::simple_escape(esc);
            if(simple >= 0)
            {
              push(static_cast<char>(simple));
            }
            else
            {
              detail::decode_rare_escape(esc, [&de]() -> char { return de.advance(); }, push);
            }
          }
          else
          {
            push(c);
          }
        }
        throw std::runtime_error("Unterminated JSON string");
      }
    }

    template <number_c Num>
    friend auto tag_invoke(tag_t<serde::deserialize>, deserializer& de, std::type_identity<Num>)
    {
      de.skip_to_value();
      Num value;
      if constexpr(deserializer::bulk_scan)
      {
        const auto first = std::to_address(de.begin());
        const auto last  = std::to_address(de.end());
        auto [ptr, ec]   = std::from_chars(first, last, value);
        // A number is followed by more document, so the end of the input is not
        // the bound: what must follow is a structural character or whitespace.
        // Anything else, `1.2.3` being the case that used to slip through, is
        // trailing garbage and is rejected here rather than left for the next
        // token to fail on with an unrelated message.
        if(ec != std::errc{} or (ptr != last and not detail::ends_number<Opts.comments>(*ptr)))
        {
          throw std::runtime_error("Failed to parse number");
        }
        const auto offset = ptr - first;
        de.advance_to(std::next(de.begin(), offset));
      }
      else
      {
        heapless::string<64> token{};
        while(not de.at_end())
        {
          const auto c = de.peek();
          if((c == '-') or (c == '+') or (c == '.') or (c == 'e') or (c == 'E') or is_digit(c))
          {
            token.push_back(c);
            de.advance();
          }
          else
          {
            break;
          }
        }
        // Two checks, matching the contiguous path's single one. The token must
        // be consumed whole, which covers `1.2.3` where the collector is more
        // permissive than the parser, and what stopped the collector must be a
        // character that may follow a number, which covers `1.5abc`.
        auto [ptr, ec] = std::from_chars(token.data(), token.data() + token.size(), value);
        if(ec
           != std::errc{}
           or ptr
           != token.data()
           + token.size()
           or (not de.at_end() and not detail::ends_number<Opts.comments>(de.peek())))
        {
          throw std::runtime_error("Failed to parse number");
        }
      }
      return value;
    }

    friend std::byte
        tag_invoke(tag_t<serde::deserialize>, deserializer& de, std::type_identity<std::byte>)
    {
      const auto value = de.template load<long long>();
      if(value < 0 or value > 255)
      {
        throw std::out_of_range(std::format("JSON number {} is out of range for std::byte", value));
      }
      return static_cast<std::byte>(value);
    }

    friend auto tag_invoke(tag_t<serde::deserialize>, deserializer& de, std::type_identity<boolean>)
    {
      de.skip_to_value();
      if(de.peek() == 't')
      {
        de.expect("true");
        return true;
      }
      if(de.peek() == 'f')
      {
        de.expect("false");
        return false;
      }
      throw std::runtime_error("Expected 'true' or 'false'");
    }

    template <serde::detail::parsed_c T>
    friend auto tag_invoke(tag_t<serde::deserialize>, deserializer& de, std::type_identity<T>)
    {
      auto token  = de.template load<heapless::string<64>>();
      auto result = parse<std::remove_cvref_t<T>>(token);
      if(!result)
      {
        throw std::runtime_error(
            std::format(
                "Failed to parse value: {}", std::generic_category().message(int(result.error()))));
      }
      return std::move(result).value();
    }

    template <serde::detail::sequence_c Seq>
    friend auto tag_invoke(tag_t<serde::deserialize>, deserializer& de, std::type_identity<Seq>)
    {
      de.skip_to_value();
      if(de.advance() != '[')
        throw std::runtime_error("Expected '[' at start of JSON array");

      Seq value{};

      de.ltrim();
      if(not de.at_end() and de.peek() == ']')
      {
        de.advance();
        return value;
      }

      using elem_type = typename std::remove_cvref_t<decltype(value)>::value_type;

      auto push = serde::detail::make_pusher(
          value, "Array has more elements than target type can hold");

      while(true)
      {
        push(de.template load<elem_type>());

        de.ltrim();
        const char sep = de.advance();
        if(sep == ',')
        {
          de.ltrim();
          if constexpr(Opts.trailing_commas)
          {
            if(not de.at_end() and de.peek() == ']')
            {
              de.advance();
              break;
            }
          }
          continue;
        }
        if(sep == ']')
        {
          break;
        }
        throw std::runtime_error("Expected ',' or ']' in array");
      }
      return value;
    }

    template <typename var_type>
      requires(meta::is_template_instance_of(^^var_type, ^^poly::var))
    friend auto
        tag_invoke(tag_t<serde::deserialize>, deserializer& de, std::type_identity<var_type>)
            -> var_type
    {
      static_assert(
          detail::poly_reader_agrees<var_type, deserializer>(),
          "a poly::var alternative has a JSON serialize overload, and its JSON deserialize "
          "overload takes this deserializer but not json::deserializer<std::string::const_iterator>"
          ", or the reverse: write it generic over json::deserializer<InputIt, Opts>");
      de.ltrim();
      switch(de.peek())
      {
        case 't':
        case 'f':
          return de.template load<boolean>();
        case 'n':
          return de.template load<null_t>();
        case '{':
          if constexpr(serde::detail::ext_json_value<var_type>::enabled)
          {
            static_assert(
                not detail::json_access::wraps_an_alternative<var_type>(),
                "a value type read through ext_json_value must not take the poly::var __type "
                "envelope, which would read a type wrapper object as an envelope");
            return serde::detail::ext_json_value<var_type>::lift(
                de.template load<typename var_type::obj_type>());
          }
          else if constexpr(detail::json_access::wraps_an_alternative<var_type>())
          {
            return detail::json_access::read_var_object<var_type>(de);
          }
          else
          {
            return de.template load<typename var_type::obj_type>();
          }
        case '[':
          return de.template load<typename var_type::arr_type>();
        case '"':
          return de.template load<json::string>();
        default:
          if constexpr(serde::detail::ext_json_value<var_type>::enabled)
          {
            return detail::json_access::read_relaxed_number<var_type, Opts.comments>(de);
          }
          else
          {
            return de.template load<json::number>();
          }
      }
    }
  };

  REFLEX_SERDE_DESERIALIZER_DEDUCTION_GUIDES(deserializer);
  REFLEX_SERDE_TAGGED_DESERIALIZER_DEDUCTION_GUIDES(deserializer);

  namespace detail
  {
  template <typename T> consteval bool canonical_serialize()
  {
    return reflex::tag_invocable_c<
        tag_t<serde::serialize>, serializer<std::back_insert_iterator<std::string>>&, T const&>;
  }

  template <typename T> consteval bool canonical_deserialize()
  {
    return reflex::tag_invocable_c<
        tag_t<serde::deserialize>, deserializer<std::string::const_iterator>&,
        std::type_identity<T>>;
  }

  /** @brief True when @p T writes and reads itself through its own JSON overloads, so a
   * poly::var object member holding it is written as `{"__type": id, "value": ...}` and read
   * back through its deserialize overload. A type with a serialize overload alone is written
   * bare and does not read back as itself. A type with an Extended JSON text form,
   * `serde::detail::ext_json_type_v`, is always written bare: its type wrapper document already
   * names it, and a value type reading Extended JSON lifts it from that document.
   *
   * Decided on `json::serializer<std::back_insert_iterator<std::string>>` and
   * `json::deserializer<std::string::const_iterator>` with default options, since the writer and
   * the reader cannot name each other's backend type. An overload that binds one iterator type or
   * the default options only, so that the serializer or deserializer actually used disagrees with
   * that decision, is a compile error at the dump or load call.
   *
   * The envelope is a wire structure, not the type's members: `__type` must come first and
   * `value` must be its only other key, whatever `read_options::unknown_keys` says.
   */
  template <typename T> struct poly_round_trip
  {
    static consteval bool check()
    {
      if constexpr(serde::detail::ext_json_type_v<T>)
      {
        return false;
      }
      else if constexpr(not serde::detail::members_c<T>)
      {
        return false;
      }
      else if constexpr(canonical_serialize<T>())
      {
        return canonical_deserialize<T>();
      }
      else
      {
        return false;
      }
    }

    static constexpr bool value = check();
  };

  template <typename T, typename Ser> consteval bool poly_writer_agrees()
  {
    if constexpr(
        reflex::tag_invocable_c<tag_t<serde::serialize>, Ser&, T const&>
        == canonical_serialize<T>())
    {
      return true;
    }
    else
    {
      return not canonical_deserialize<T>();
    }
  }

  template <typename Var, typename De> consteval bool poly_reader_agrees()
  {
    template for(constexpr auto a : aggregate_types_of_var<Var>())
    {
      using A = typename[:a:];
      if constexpr(canonical_serialize<A>())
      {
        if constexpr(
            reflex::tag_invocable_c<tag_t<serde::deserialize>, De&, std::type_identity<A>>
            != canonical_deserialize<A>())
        {
          return false;
        }
      }
    }
    return true;
  }
  }

  template <typename InputIt, read_options Opts, object_visitable_c Map>
    requires(
        not(meta::is_template_instance_of(^^Map, ^^poly::var)
            // std::array<char> may be considered as a visitable object
            or str_c<Map>
            or serde::detail::sequence_c<Map>))
  auto tag_invoke(
      tag_default_t<serde::deserialize>, deserializer<InputIt, Opts> & de, std::type_identity<Map>)
  {
    static_assert(
        not serde::detail::overridden_keys<
            Map, serializer<std::back_insert_iterator<std::string>>>(),
        serde::detail::overridden_keys_error<Map>());
    if constexpr(Opts.comments and serde::detail::reflected_aggregate_c<Map>)
    {
      if(detail::json_access::commenting(de))
      {
        return detail::json_access::read_object<Map, true>(de);
      }
    }
    return detail::json_access::read_object<Map, false>(de);
  }

  template <typename InputIt, read_options Opts, serde::detail::unreadable_map_c Map>
  Map tag_invoke(
      tag_default_t<serde::deserialize>, deserializer<InputIt, Opts>&, std::type_identity<Map>)
  {
    static_assert(false, serde::detail::key_type_error<typename Map::key_type>());
    std::unreachable();
  }

} // namespace reflex::serde::json

namespace reflex::serde::detail
{
template <typename OutputIt, json::options Opts>
inline constexpr bool ext_json_serializer_v<json::serializer<OutputIt, Opts>> = true;

template <typename InputIt, json::read_options Opts>
inline constexpr bool ext_json_deserializer_v<json::deserializer<InputIt, Opts>> = true;
}

REFLEX_EXPORT namespace reflex::serde::ser
{
  constexpr auto json = ^^reflex::serde::json::serializer;
}

REFLEX_EXPORT namespace reflex::serde::de
{
  constexpr auto json = ^^reflex::serde::json::deserializer;
}
