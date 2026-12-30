#pragma once

#ifndef REFLEX_EXPORT
#define REFLEX_EXPORT
#endif

#ifndef REFLEX_MODULE
#include <cmath>
#include <cstring>
#include <map>
#include <vector>

#include <reflex/format.hpp>
#include <reflex/heapless/string.hpp>
#include <reflex/parse.hpp>
#include <reflex/serde.hpp>
#include <reflex/serde/toml_value.hpp>
#endif

#include <reflex/serde/detail/escape.hpp>
#include <reflex/serde/detail/io.hpp>
#include <reflex/serde/detail/line_cursor.hpp>
#include <reflex/serde/detail/text.hpp>
#include <reflex/serde/toml_table.hpp>

REFLEX_EXPORT namespace reflex::serde::toml
{
  namespace detail
  {
  using serde::detail::matches_float;
  using serde::detail::matches_int;
  using serde::detail::parse_number;
  using serde::detail::string_view_of;
  using serde::detail::toml_numbers;

  using escapes = serde::detail::toml_escapes;

  constexpr bool needs_escape(char c)
  {
    return serde::detail::needs_escape<escapes, '"'>(c);
  }

  // A literal string ('...') cannot carry a single quote and bars every control
  // character but tab. Worth choosing only where it saves an escape: 'C:\path\to'
  // beats "C:\\path\\to". A tab is left to the basic form, where it shows as \t.
  constexpr bool prefers_literal(std::string_view text)
  {
    bool worth_it = false;
    for(char c : text)
    {
      if(c == '\'' or serde::detail::is_control(c))
      {
        return false;
      }
      if(c == '\\' or c == '"')
      {
        worth_it = true;
      }
    }
    return worth_it;
  }

  // Multi-line forms are never emitted: a newline goes out as \n in a basic
  // string, which is shorter and free of the line-continuation rules.
  template <typename Ser> void write_string(Ser& ser, std::string_view text)
  {
    if(prefers_literal(text))
    {
      // Not write_doubled_quoted: a literal string cannot contain its quote at all.
      ser.write_char('\'');
      ser.write_raw(text);
      ser.write_char('\'');
      return;
    }
    serde::detail::write_backslash_quoted<escapes, '"'>(ser, text);
  }

  constexpr bool is_bare_key_char(char c)
  {
    return serde::detail::is_dec_digit(c) or (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z')
        or c == '_' or c == '-';
  }

  constexpr bool is_bare_key(std::string_view s)
  {
    return not s.empty() and std::ranges::all_of(s, is_bare_key_char);
  }

  template <typename Ser> void write_key(Ser& ser, std::string_view name)
  {
    if(is_bare_key(name))
    {
      ser.write_raw(name);
      return;
    }
    serde::detail::write_backslash_quoted<escapes, '"'>(ser, name);
  }

  // Checked rather than escaped: serde::rename already bars a dot, a quote, a
  // backslash and control characters (annotations.hpp:19). The barred dot is what
  // lets a name be spliced into a [a.b.c] path with no ambiguity about where one
  // segment ends.
  template <std::meta::info Member> consteval std::string_view key_name()
  {
    constexpr std::string_view name = serialized_name(Member);
    static_assert(
        std::ranges::none_of(name, needs_escape),
        "a TOML key cannot contain a quote, a backslash or a control character: "
        "check the serde::rename annotation on this member");
    if constexpr(is_bare_key(name))
    {
      return {std::define_static_string(name), name.size()};
    }
    else
    {
      std::string s;
      s.reserve(name.size() + 2);
      s += '"';
      s += name;
      s += '"';
      return {std::define_static_string(s), s.size()};
    }
  }

  // "name = ", built once at compile time and promoted to static storage.
  template <std::meta::info Member> consteval std::string_view assign_key()
  {
    std::string s{key_name<Member>()};
    s += " = ";
    return {std::define_static_string(s), s.size()};
  }

  // TOML's Float needs a fractional or an exponent part, so a bare `1` is an
  // Integer. to_chars is shortest-round-trip and gives "1" for the double 1.0,
  // hence the ".0". inf and nan bypass it so the ".0" test never sees them.
  template <typename Ser, std::floating_point Num> void write_float(Ser& ser, Num value)
  {
    if(std::isnan(value))
    {
      ser.write_raw("nan");
      return;
    }
    if(not std::isfinite(value))
    {
      ser.write_raw(value < 0 ? "-inf" : "inf");
      return;
    }

    char       buf[64];
    const auto r    = std::to_chars(buf, buf + sizeof(buf), value);
    const auto text = std::string_view{buf, static_cast<std::size_t>(r.ptr - buf)};
    ser.write_raw(text);
    if(text.find_first_of(".eE") == std::string_view::npos)
    {
      ser.write_raw(".0");
    }
  }

  // A header path is assembled before any of it is written.
  inline std::string encoded_key(std::string_view name)
  {
    std::string out;
    if(is_bare_key(name))
    {
      out = name;
      return out;
    }
    serde::detail::serializer_base<std::back_insert_iterator<std::string>> sink{out};
    serde::detail::write_backslash_quoted<escapes, '"'>(sink, name);
    return out;
  }

  // What a table pass classifies a member by: an engaged optional of a table
  // still gets a [header], an empty one is dropped.
  template <typename T>
  using shape_t = typename serde::detail::field_value<std::remove_cvref_t<T>>::type;

  /** @brief Whether @p T is a table to @p Ser. An overload of the user in place of the one that
   * comes with is_table may write anything, so it makes the type a value again.
   */
  template <typename T, typename Ser>
  concept own_table_c =
      is_table<T>
      and not(is_library_table<T>
              and reflex::tag_invocable_c<tag_t<serde::serialize>, Ser&, T const&>);

  // std::array<char, N> is an aggregate and must stay a scalar, so the str_c
  // guard is load-bearing. pair_c is here because a standalone pair is a one-entry
  // table; without it "k = v" follows the parent's own "key = " and produces
  // "outer = k = v", which is not a document.
  template <typename T, typename Ser>
  concept header_table_c = (serde::detail::members_c<std::remove_cvref_t<T>>
                            or serde::detail::entries_c<std::remove_cvref_t<T>>
                            or serde::detail::entry_c<std::remove_cvref_t<T>>
                            or own_table_c<std::remove_cvref_t<T>, Ser>)
                       and not str_c<std::remove_cvref_t<T>>
                       and not serde::detail::sequence_c<std::remove_cvref_t<T>>
                       and not derives_c<std::remove_cvref_t<T>, derive_t<Format>>
                       and not serde::detail::ext_json_type_v<std::remove_cvref_t<T>>;

  template <typename T, typename Ser>
  concept table_array_c = serde::detail::sequence_c<std::remove_cvref_t<T>>
                      and header_table_c<typename std::remove_cvref_t<T>::value_type, Ser>;

  /** @brief A sequence whose elements are is_table, with an overload of the user or without. */
  template <typename T>
  concept table_elements_c =
      serde::detail::sequence_c<T> and is_table<std::remove_cvref_t<typename T::value_type>>;

  template <typename T> consteval std::size_t member_count()
  {
    return nonstatic_data_members_of(^^T, std::meta::access_context::current()).size();
  }

  // TOML has no null, so a null member goes with its key exactly as an empty
  // optional does - but this one is a runtime question, not a compile-time one.
  template <typename T> bool holds_null([[maybe_unused]] T const& value)
  {
    if constexpr(meta::is_template_instance_of(^^T, ^^poly::var))
    {
      return value.is_null();
    }
    else
    {
      return false;
    }
  }

  // What header_table_c and table_array_c ask, of a var's current alternative
  // instead of its type. A mixed or empty array is an inline array.
  template <typename Var> bool var_is_table(Var const& value)
  {
    return value.is_object();
  }

  template <typename Var> bool var_is_table_array(Var const& value)
  {
    if(not value.is_array())
    {
      return false;
    }
    auto const& elems = value.as_array();
    return not elems.empty()
       and std::ranges::all_of(elems, [](auto const& elem) { return elem.is_object(); });
  }

  // How a path came to exist. A table is created once and extended never, but a
  // [header] may claim a path a longer [header] only implied, and a dotted key
  // may add a sibling to a table an earlier dotted key created.
  enum class path_kind
  {
    value,    // a "key = value" landed exactly here
    dotted,   // created by a dotted key: "a" in "a.b = 1"
    header,   // claimed by a [header], or an element of a [[header]]
    implied,  // created by a longer [header]: "a" in "[a.b]"
    array,    // claimed by a [[header]]; `count` is how many elements so far
  };

  struct path_entry
  {
    path_kind   kind;
    std::size_t count = 0;
  };

  inline constexpr std::size_t no_index = static_cast<std::size_t>(-1);

  // `index` is set only where the segment names an [[array of tables]], and says
  // which element the rest of the path is relative to.
  struct segment
  {
    std::string_view name;
    std::size_t      index = no_index;
  };

  // A path as a map key. Each segment carries its own length, so the two-segment
  // path a.b is not the one-segment key "a.b", and an array element carries its
  // index, so "[[a]] b = 1" twice names two paths and not one twice.
  inline std::string with_segment(std::string_view base, segment seg)
  {
    std::string out{base};
    out += std::to_string(seg.name.size());
    out += ':';
    out += seg.name;
    if(seg.index != no_index)
    {
      out += '@';
      out += std::to_string(seg.index);
    }
    return out;
  }

  // The same path for an error message, shown as it was decoded rather than
  // re-quoted.
  inline std::string join_path(std::span<segment const> path)
  {
    std::string out;
    for(segment seg : path)
    {
      if(not out.empty())
      {
        out += '.';
      }
      out += seg.name;
      if(seg.index != no_index)
      {
        out += std::format("[{}]", seg.index);
      }
    }
    return out;
  }

  // serde::object_visit cannot index into a sequence, which is what an [[array of
  // tables]] header addresses, so this applies the index after each hop. The
  // recursion walks the type graph and not the document, so it is finite; a walk
  // is bounded at run time by serde::max_key_depth. `full` is the whole path, so
  // a failure four segments in still says where it happened.
  template <bool Skip = false, typename Root, typename Fn>
  void table_visit(std::span<segment const> path, Root& root, Fn& fn, std::string_view full);

  // A growable sequence grows to reach the element, which is what "[[x]] appends
  // an element" means; a fixed-size one is bounds-checked instead.
  template <typename Seq>
  auto& element_at(Seq& seq, segment seg, std::string_view full)
  {
    if constexpr(requires { seq.emplace_back(); })
    {
      while(static_cast<std::size_t>(seq.size()) <= seg.index)
      {
        seq.emplace_back();
      }
    }
    else
    {
      if(seg.index >= std::size(seq))
      {
        throw std::out_of_range(std::format(
            "TOML: in '{}', '{}' is element {} of an array of tables and the destination cannot "
            "grow to reach it",
            full, seg.name, seg.index));
      }
    }
    using diff = std::ranges::range_difference_t<Seq>;
    return *std::ranges::next(std::ranges::begin(seq), static_cast<diff>(seg.index));
  }

  template <typename T>
  concept var_c = meta::is_template_instance_of(^^T, ^^poly::var);

  template <typename T>
  concept optional_table_c = optional_c<std::remove_cvref_t<T>>
                         and (object_visitable_c<typename std::remove_cvref_t<T>::value_type>
                              or is_table<typename std::remove_cvref_t<T>::value_type>);

  template <typename Table> consteval std::string no_entries_error()
  {
    return std::string(display_string_of(dealias(^^Table)))
         + " has serde::toml::is_table on and needs a key_type, and an operator[] that takes one and"
           " gives a reference to the entry";
  }

  /** @brief The entry of @p table that @p name is the key of, added when it is not there. */
  template <typename Table> auto& entry_of(Table& table, std::string_view name)
  {
    if constexpr(requires(typename Table::key_type key) {
                   requires std::is_lvalue_reference_v<decltype(table[key])>;
                 })
    {
      using key_type = typename Table::key_type;
      static_assert(
          serde::detail::readable_key_c<key_type>, serde::detail::key_type_error<key_type>());
      if constexpr(serde::detail::coded_key_c<key_type>)
      {
        return table[serde::detail::parse_key<key_type>(name)];
      }
      else
      {
        return table[key_type{name}];
      }
    }
    else
    {
      static_assert(false, no_entries_error<Table>());
    }
  }

  // The entry object_visitor creates on a miss holds null, so the path makes it a
  // table. Only null is converted; anything else is a broken document rule the
  // var's own visitor reports better. Free function and unconstrained template
  // because GCC 16 miscompiles a reflection formed inside a lambda.
  template <typename T> void make_table([[maybe_unused]] T& value)
  {
    if constexpr(var_c<T>)
    {
      if(value.is_null())
      {
        value.ensure_object();
      }
    }
    else if constexpr(optional_table_c<T>)
    {
      if(not value.has_value())
      {
        value.emplace();
      }
      make_table(*value);
    }
  }

  template <typename Var> Var lift_object(typename Var::obj_type&& object)
  {
    if constexpr(serde::detail::ext_json_value<Var>::enabled)
    {
      return serde::detail::ext_json_value<Var>::lift(std::move(object));
    }
    else
    {
      return Var{std::move(object)};
    }
  }

  template <typename Var> void lift_tree(Var& value)
  {
    if(value.is_array())
    {
      for(auto& element : value.as_array())
      {
        lift_tree(element);
      }
    }
    else if(value.is_object())
    {
      for(auto& [key, member] : value.as_object())
      {
        lift_tree(member);
      }
      value = lift_object<Var>(std::move(value.as_object()));
    }
  }

  template <typename Map> consteval bool lifts_members()
  {
    if constexpr(requires { typename Map::mapped_type; })
    {
      return serde::detail::ext_json_value<typename Map::mapped_type>::enabled;
    }
    else
    {
      return false;
    }
  }

  template <typename Map> void lift_members([[maybe_unused]] Map& map)
  {
    if constexpr(lifts_members<Map>())
    {
      for(auto& [key, value] : map)
      {
        lift_tree(value);
      }
    }
  }

  template <bool Skip, typename Node, typename Fn>
  void table_step(
      segment                  seg,
      std::span<segment const> rest,
      Node&                    node,
      Fn&                      fn,
      std::string_view         full);

  template <bool Skip, typename Node, typename Fn>
  void table_descend(
      std::span<segment const> rest,
      Node&                    node,
      Fn&                      fn,
      std::string_view         full,
      std::string_view         name)
  {
    if(rest.empty())
    {
      fn(node);
      return;
    }
    if constexpr(optional_table_c<Node>)
    {
      make_table(node);
      table_descend<Skip>(rest, *node, fn, full, name);
      return;
    }
    make_table(node);
    if constexpr(is_table<std::remove_cvref_t<Node>>)
    {
      table_step<Skip>(rest.front(), rest.subspan(1), entry_of(node, rest.front().name), fn, full);
    }
    else if constexpr(object_visitable_c<std::remove_cvref_t<Node>>)
    {
      table_visit<Skip>(rest, node, fn, full);
    }
    else
    {
      // object_visit leaves its callback uncalled on a miss, and this callback is
      // what reads the value, so the cursor would sit on unread text.
      throw std::runtime_error(std::format(
          "TOML: in '{}', '{}' is not a table and nothing can be written under it", full, name));
    }
  }

  // A free function rather than the body of the lambda below, because GCC 16
  // miscompiles the reflections the `if constexpr` chain forms inside one.
  template <bool Skip, typename Node, typename Fn>
  void table_step(
      segment                  seg,
      std::span<segment const> rest,
      Node&                    node,
      Fn&                      fn,
      std::string_view         full)
  {
    using U = std::remove_cvref_t<Node>;
    if constexpr(var_c<U>)
    {
      if(seg.index != no_index)
      {
        if(node.is_null())
        {
          node.ensure_array();
        }
        if(not node.is_array())
        {
          throw std::runtime_error(std::format(
              "TOML: in '{}', '{}' is an array of tables in the document and is already "
              "something else here",
              full, seg.name));
        }
        table_descend<Skip>(rest, element_at(node.as_array(), seg, full), fn, full, seg.name);
        return;
      }
    }
    else if constexpr(optional_c<U>)
    {
      if(seg.index != no_index)
      {
        if(not node.has_value())
        {
          node.emplace();
        }
        table_step<Skip>(seg, rest, *node, fn, full);
        return;
      }
    }
    // std::array<char, N> is both a sequence and a string and must stay a scalar.
    else if constexpr(serde::detail::sequence_c<U> and not str_c<U>)
    {
      if(seg.index != no_index)
      {
        table_descend<Skip>(rest, element_at(node, seg, full), fn, full, seg.name);
        return;
      }
    }
    else
    {
      if(seg.index != no_index)
      {
        throw std::runtime_error(std::format(
            "TOML: in '{}', '{}' is an array of tables in the document and is not a "
            "sequence in the destination",
            full, seg.name));
      }
    }
    table_descend<Skip>(rest, node, fn, full, seg.name);
  }

  template <bool Skip, typename Root, typename Fn>
  void table_visit(std::span<segment const> path, Root& root, Fn& fn, std::string_view full)
  {
    const segment seg  = path.front();
    const auto    rest = path.subspan(1);

    if constexpr(Skip)
    {
      serde::object_try_visit_flat(seg.name, root, [&]<typename N>(N&& nested) {
        table_step<true>(seg, rest, nested, fn, full);
      });
    }
    else
    {
      object_visitor<std::remove_cvref_t<Root>>{}(
          [&]<typename N>(N&& nested) { table_step<false>(seg, rest, nested, fn, full); }, seg.name,
          root);
    }
  }

  struct no_locate
  {
    constexpr void operator()(std::span<segment const>) const noexcept
    {}
  };

  struct toml_access;

  /** @brief The block of the comment node @p path names below @p node, the tree of @p Model.
   *
   * @return null when the path leaves the reflected aggregates, through an array of tables, a
   * map, a poly::var or a key no member is named after
   */
  template <typename Model, typename Node>
  serde::comment_block* comment_target(std::span<segment const> path, Node& node)
  {
    if(path.empty() or path.front().index != no_index)
    {
      return nullptr;
    }
    [[maybe_unused]] const std::string_view key = path.front().name;
    template for(constexpr auto member : define_static_array(
                     nonstatic_data_members_of(^^Model, std::meta::access_context::current())))
    {
      constexpr auto             nm   = serde::detail::comment_member_of<member>();
      constexpr std::string_view name = serialized_name(member);
      using F                         = shape_t<typename[:type_of(member):]>;
      if(key == name)
      {
        if(path.size() == 1)
        {
          return &serde::comment(node.[:nm:]);
        }
        if constexpr(serde::detail::reflected_aggregate_c<F>)
        {
          return comment_target<F>(path.subspan(1), node.[:nm:]);
        }
        else
        {
          return nullptr;
        }
      }
    }
    return nullptr;
  }
  } // namespace detail

  /** @brief Output options of toml::serializer, its second template argument. */
  struct options
  {
    bool comments = false;

    constexpr bool operator==(options const&) const = default;
  };

  /** @brief Input options of toml::deserializer, its second template argument. */
  struct read_options
  {
    bool                comments     = false;
    serde::unknown_keys unknown_keys = serde::unknown_keys::error;

    constexpr bool operator==(read_options const&) const = default;
  };

  template <typename OutputIt, options Opts = options{}>
  class serializer : public serde::detail::serializer_base<OutputIt>
  {
    // The dotted path of the table being written, without brackets: "server.tls".
    // Grown through a scope guard so a throwing member cannot leave it stale.
    std::string path_;

    // Non-zero inside an array or an inline table, where a [header] has no line.
    int inline_depth_ = 0;

    /** @brief The type whose table begins, from its header to the end of that line, else empty. */
    std::string_view header_of_;

    // The break goes before a line rather than after, so a document has neither a
    // leading nor a trailing newline.
    bool wrote_line_ = false;

    friend serde::detail::serializer_base<OutputIt>;
    friend struct detail::toml_access;

    [[no_unique_address]] typename[:Opts.comments ? ^^serde::detail::comment_emit
                                                  : ^^serde::detail::no_comment_state:] comments_{};

    /** @brief Writes `# ` and @p text, `#` alone for an empty one.
     *
     * @throws std::runtime_error when @p text holds a line break or a control character other
     * than tab, which the reader rejects
     */
    void write_comment(std::string_view text)
      requires(Opts.comments)
    {
      serde::detail::check_comment_line(text, "", format_name);
      if(std::ranges::any_of(
             text, [](char c) { return c != '\t' and serde::detail::is_control(c); }))
      {
        throw std::runtime_error(
            "TOML: a comment cannot hold a control character other than tab: '"
            + std::string(text)
            + "'");
      }
      if(text.empty())
      {
        this->write_char('#');
        return;
      }
      this->write_raw("# ");
      this->write_raw(text);
    }

    /** @brief Writes @p lines, each on its own line, a blank line entry as an empty line. */
    void write_comment_lines(std::vector<std::string> const& lines)
      requires(Opts.comments)
    {
      for(auto const& line : lines)
      {
        begin_line();
        if(line != serde::blank_line)
        {
          write_comment(line);
        }
      }
    }

    void write_trailing(std::string const& text)
      requires(Opts.comments)
    {
      if(not text.empty())
      {
        this->write_char(' ');
        write_comment(text);
      }
    }

    /** @brief write_pair, with the lines of @p block above the line and its trailing after the
     * value. Nothing is written for a key that is omitted, its comments included.
     */
    template <typename T>
    void write_commented_pair(
        std::string_view            key_token,
        T const&                    value,
        serde::comment_block const* block)
      requires(Opts.comments)
    {
      if constexpr(optional_c<std::remove_cvref_t<T>>)
      {
        if(value.has_value())
        {
          write_commented_pair(key_token, *value, block);
        }
      }
      else if(block == nullptr)
      {
        write_pair(key_token, value);
      }
      else if(not detail::holds_null(value))
      {
        write_comment_lines(block->leading);
        begin_line();
        this->write_raw(key_token);
        write_inline(value);
        write_trailing(block->trailing);
      }
    }

    /** @brief write_table, with the leading of @p node above the header, its trailing after the
     * header, and its footer after the table's body.
     *
     * The footer has no position of its own in TOML: read back, it is the leading of the next
     * header, or the root footer after the last table.
     */
    template <typename T, typename Node>
    void write_commented_table(std::string_view key, T const& value, Node const* node)
      requires(Opts.comments)
    {
      if constexpr(optional_c<std::remove_cvref_t<T>>)
      {
        if(value.has_value())
        {
          write_commented_table(key, *value, node);
        }
      }
      else if(node == nullptr)
      {
        write_table(key, value);
      }
      else
      {
        serde::comment_block const& block = serde::comment(*node);
        write_comment_lines(block.leading);
        {
          const path_guard guard{*this, key};
          begin_line();
          this->write_char('[');
          this->write_raw(path_);
          this->write_char(']');
          write_trailing(block.trailing);
          if constexpr(serde::detail::comment_tree_c<Node>)
          {
            comments_.slot.give(*node);
          }
          write_body(value);
          comments_.slot = {};
        }
        write_comment_lines(block.footer);
      }
    }

    /** @brief Writes the root's leading lines, called by dump(value, comments). */
    template <typename Node>
    void begin_dump(Node const& node)
      requires(Opts.comments)
    {
      write_comment_lines(serde::comment(node).leading);
    }

    /** @brief Writes the root's footer and, when the layout asks for it, a final line break.
     * A root trailing has no line in TOML and is not written.
     */
    template <typename Node>
    void end_dump(Node const& node)
      requires(Opts.comments)
    {
      write_comment_lines(serde::comment(node).footer);
      bool final_newline = true;
      if constexpr(serde::detail::comment_tree_c<Node>)
      {
        final_newline = serde::layout_of(node).final_newline;
      }
      if(final_newline and wrote_line_)
      {
        this->write_char('\n');
      }
    }

  public:
    using serde::detail::serializer_base<OutputIt>::serializer_base;

    static constexpr options opts = Opts;

    template <typename T, auto X>
      requires std::constructible_from<OutputIt, T&> and (std::constant_wrapper<X>::value == Opts)
    serializer(T& out, std::constant_wrapper<X>) : serde::detail::serializer_base<OutputIt>(out)
    {}

    static constexpr std::string_view format_name = "TOML";

    void write_raw(std::string_view text)
    {
      if constexpr(not serde::detail::reads_back_c<OutputIt>)
      {
        if(not header_of_.empty()) [[unlikely]]
        {
          check_header_line(text);
        }
      }
      serde::detail::serializer_base<OutputIt>::write_raw(text);
    }

    void write_char(char c)
    {
      if constexpr(not serde::detail::reads_back_c<OutputIt>)
      {
        if(not header_of_.empty()) [[unlikely]]
        {
          check_header_line({&c, 1});
        }
      }
      serde::detail::serializer_base<OutputIt>::write_char(c);
    }

    class path_guard
    {
      serializer* s_;
      std::size_t size_;

    public:
      path_guard(serializer& s, std::string_view key) : s_{&s}, size_{s.path_.size()}
      {
        if(not s.path_.empty())
        {
          s.path_ += '.';
        }
        s.path_ += key;
      }
      path_guard(path_guard const&)            = delete;
      path_guard& operator=(path_guard const&) = delete;
      ~path_guard()
      {
        s_->path_.resize(size_);
      }
    };

    class inline_guard
    {
      serializer* s_;

    public:
      explicit inline_guard(serializer& s) : s_{&s}
      {
        ++s_->inline_depth_;
      }
      inline_guard(inline_guard const&)            = delete;
      inline_guard& operator=(inline_guard const&) = delete;
      ~inline_guard()
      {
        --s_->inline_depth_;
      }
    };

    bool inline_mode() const
    {
      return inline_depth_ > 0;
    }

    [[nodiscard]] inline_guard push_inline()
    {
      return inline_guard{*this};
    }

    std::string_view path() const
    {
      return path_;
    }

    void begin_line()
    {
      if(wrote_line_)
      {
        if constexpr(not serde::detail::reads_back_c<OutputIt>)
        {
          header_of_ = {};
        }
        this->write_char('\n');
      }
      wrote_line_ = true;
    }

    // A poly::var only finds out what it is when it is visited.
    template <typename T> void write_inline(T const& value)
    {
      const inline_guard guard{*this};
      reflex::visit(
          [this](auto const& v) { serialize(*this, serde::detail::ext_json_alternative<T>(v)); },
          value);
    }

    // TOML has no null, so an empty optional takes its key with it. Only this can
    // drop a key, which is why the value-side overload throws instead.
    template <typename T> void write_pair(std::string_view key_token, T const& value)
    {
      if constexpr(optional_c<std::remove_cvref_t<T>>)
      {
        if(value.has_value())
        {
          write_pair(key_token, *value);
        }
      }
      else if(not detail::holds_null(value))
      {
        begin_line();
        this->write_raw(key_token);
        write_inline(value);
      }
    }

    template <typename T> void write_runtime_pair(std::string_view key, T const& value)
    {
      if constexpr(optional_c<std::remove_cvref_t<T>>)
      {
        if(value.has_value())
        {
          write_runtime_pair(key, *value);
        }
      }
      else if(not detail::holds_null(value))
      {
        begin_line();
        detail::write_key(*this, key);
        this->write_raw(" = ");
        write_inline(value);
      }
    }

    // Returns the next value of `first`, which an omitted key leaves untouched.
    template <typename T>
    bool write_inline_pair(bool first, std::string_view key_token, T const& value)
    {
      if constexpr(optional_c<std::remove_cvref_t<T>>)
      {
        if(not value.has_value())
        {
          return first;
        }
        return write_inline_pair(first, key_token, *value);
      }
      else
      {
        if(detail::holds_null(value))
        {
          return first;
        }
        if(not first)
        {
          this->write_raw(", ");
        }
        this->write_raw(key_token);
        write_inline(value);
        return false;
      }
    }

    /** @brief Lets only a comment or the end of the line follow a header.
     *
     * @throws std::runtime_error when an overload writes a value there, which is no document
     */
    [[gnu::noinline]] void check_header_line(std::string_view text)
    {
      const std::size_t first = text.find_first_not_of(" \t");
      if(first == text.npos)
      {
        return;
      }
      if(text[first] != '\n' and text[first] != '\r' and text[first] != '#')
      {
        throw std::runtime_error(
            std::format(
                "TOML: the serialize overload of {} wrote a value on the line of the header of"
                " '{}'. Turn serde::is_single_value on for the type and leave serde::toml::is_table"
                " off",
                header_of_, path_));
      }
      header_of_ = {};
    }

    /** @brief Writes @p value below the header that is there already. An output that appends to a
     * string is read again after the value, any other is checked at each write.
     */
    template <typename T> void write_body(T const& value)
    {
      if constexpr(serde::detail::reads_back_c<OutputIt>)
      {
        const std::size_t before = serde::detail::text_of(this->out()).size();
        serialize(*this, value);
        const std::string_view body = serde::detail::text_of(this->out()).substr(before);
        if(not body.empty() and body.front() != '\n') [[unlikely]]
        {
          header_of_ = display_string_of(dealias(^^T));
          check_header_line(body);
          header_of_ = {};
        }
      }
      else
      {
        header_of_ = display_string_of(dealias(^^T));
        serialize(*this, value);
        header_of_ = {};
      }
    }

    // `key` arrives already bare or quoted. An empty table still gets its header:
    // [empty] with nothing under it is a distinct TOML value.
    template <typename T> void write_table(std::string_view key, T const& value)
    {
      if constexpr(optional_c<std::remove_cvref_t<T>>)
      {
        if(value.has_value())
        {
          write_table(key, *value);
        }
      }
      else
      {
        const path_guard guard{*this, key};
        begin_line();
        this->write_char('[');
        this->write_raw(path_);
        this->write_char(']');
        write_body(value);
      }
    }

    /** @brief Writes `key = []` for an entry of a map whose list of tables is empty, or its key
     * would be lost.
     */
    template <typename Seq>
    static void write_empty_array(serializer& ser, std::string_view key, Seq const& value)
    {
      if constexpr(optional_c<Seq>)
      {
        if(value.has_value())
        {
          write_empty_array(ser, key, *value);
        }
      }
      else if(std::ranges::empty(value))
      {
        ser.write_runtime_pair(key, value);
      }
    }

    // One "[[path.key]]" per element. An empty sequence writes nothing: [[x]] with
    // no body is one element, not zero.
    template <typename Seq> void write_table_array(std::string_view key, Seq const& value)
    {
      if constexpr(optional_c<Seq>)
      {
        if(value.has_value())
        {
          write_table_array(key, *value);
        }
      }
      else
      {
        const path_guard guard{*this, key};
        for(auto const& elem : value)
        {
          begin_line();
          this->write_raw("[[");
          this->write_raw(path_);
          this->write_raw("]]");
          write_body(elem);
        }
      }
    }

    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, null_t const&)
    {
      throw std::runtime_error(
          "TOML has no null: a null value can only be omitted along with its key, and an array "
          "element has no key to omit");
      return ser.out();
    }

    template <typename T>
    friend OutputIt
        tag_invoke(tag_t<serde::serialize>, serializer& ser, std::optional<T> const& value)
    {
      if(not value.has_value())
      {
        throw std::runtime_error(
            "TOML has no null: an empty optional can only be omitted along with its key, and an "
            "array element has no key to omit");
      }
      serialize(ser, *value);
      return ser.out();
    }

    template <str_c Str>
    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, Str const& value)
    {
      detail::write_string(ser, detail::string_view_of(value));
      return ser.out();
    }

    template <number_c Num>
    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, Num const& value)
    {
      if constexpr(std::floating_point<Num>)
      {
        detail::write_float(ser, value);
      }
      else
      {
        serde::detail::write_digits(ser, value);
      }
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
      detail::write_string(ser, std::string_view{&value, 1});
      return ser.out();
    }

    template <std::same_as<boolean> Boolean>
    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, Boolean value)
    {
      ser.write_raw(value ? "true" : "false");
      return ser.out();
    }

    // A sequence of tables never gets here: the table writer's third pass emits
    // [[headers]] for it directly.
    template <serde::detail::sequence_c Seq>
    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, Seq const& value)
    {
      const inline_guard guard{ser};
      ser.write_char('[');
      bool first = true;
      for(auto const& elem : value)
      {
        if(not first)
        {
          ser.write_raw(", ");
        }
        first = false;
        reflex::visit(
            [&ser](auto const& v) {
              serialize(ser, serde::detail::ext_json_alternative<typename Seq::value_type>(v));
            },
            elem);
      }
      ser.write_char(']');
      return ser.out();
    }

    // Every entry of a map has the same shape, so the three passes collapse to one
    // loop and a compile-time question about mapped_type.
    template <serde::detail::entries_c Map>
    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, Map const& value)
    {
      static_assert(
          serde::detail::hooked_key_c<typename Map::key_type>
              or not serde::detail::ext_json_type_v<std::remove_cvref_t<typename Map::key_type>>,
          std::string(display_string_of(dealias(^^typename Map::key_type)))
              + " cannot be a TOML key: its Extended JSON form is a table, not a string");
      static_assert(
          not serde::detail::overridden_key_c<typename Map::key_type, serializer>,
          serde::detail::overridden_key_error<typename Map::key_type>());

      using shape = detail::shape_t<typename Map::mapped_type>;

      if(ser.inline_mode())
      {
        ser.write_raw(value.empty() ? "{" : "{ ");
        bool        first = true;
        std::string scratch;
        for(auto const& [key, val] : value)
        {
          if(detail::holds_null(val))
          {
            continue;
          }
          if(not first)
          {
            ser.write_raw(", ");
          }
          detail::write_key(ser, serde::detail::key_name(key, scratch));
          ser.write_raw(" = ");
          ser.write_inline(val);
          first = false;
        }
        ser.write_raw(value.empty() ? "}" : " }");
        return ser.out();
      }

      // Not is_template_instance_of(^^shape, ...): shape is an alias, and the
      // reflection of an alias is not the reflection of the type it names.
      if constexpr(detail::var_c<shape>)
      {
        // A poly::obj finds out at run time which shape each entry is. Same
        // passes, same order, same reason as the aggregate writer.
        std::string scratch;
        for(auto const& [key, val] : value)
        {
          if(detail::holds_null(val) or detail::var_is_table(val)
             or detail::var_is_table_array(val))
          {
            continue;
          }
          ser.write_runtime_pair(serde::detail::key_name(key, scratch), val);
        }
        for(auto const& [key, val] : value)
        {
          if(detail::var_is_table(val))
          {
            ser.write_table(detail::encoded_key(serde::detail::key_name(key, scratch)), val);
          }
        }
        for(auto const& [key, val] : value)
        {
          if(detail::var_is_table_array(val))
          {
            ser.write_table_array(
                detail::encoded_key(serde::detail::key_name(key, scratch)), val.as_array());
          }
        }
        return ser.out();
      }

      std::string scratch;
      if constexpr(detail::table_array_c<shape, serializer>)
      {
        for(auto const& [key, val] : value)
        {
          write_empty_array(ser, serde::detail::key_name(key, scratch), val);
        }
      }
      for(auto const& [key, val] : value)
      {
        const std::string_view text = serde::detail::key_name(key, scratch);
        if constexpr(detail::table_array_c<shape, serializer>)
        {
          ser.write_table_array(detail::encoded_key(text), val);
        }
        else if constexpr(detail::header_table_c<shape, serializer>)
        {
          ser.write_table(detail::encoded_key(text), val);
        }
        else
        {
          ser.write_runtime_pair(text, val);
        }
      }
      return ser.out();
    }

    template <serde::detail::entry_c Pair>
    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, Pair const& value)
    {
      using key_type = std::remove_cvref_t<decltype(value.first)>;
      static_assert(
          not serde::detail::overridden_key_c<key_type, serializer>,
          serde::detail::overridden_key_error<key_type>());
      std::string            scratch;
      const std::string_view key = serde::detail::key_name(value.first, scratch);
      if(ser.inline_mode())
      {
        ser.write_raw("{ ");
        detail::write_key(ser, key);
        ser.write_raw(" = ");
        ser.write_inline(value.second);
        ser.write_raw(" }");
        return ser.out();
      }
      ser.write_runtime_pair(key, value.second);
      return ser.out();
    }

    template <visitable_c T>
    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, T const& value)
    {
      return visit(
          [&ser](const auto& v) {
            return serialize(ser, serde::detail::ext_json_alternative<T>(v));
          },
          value);
    }

    template <serde::detail::formatted_c T>
    friend OutputIt tag_invoke(tag_t<serde::serialize>, serializer& ser, T const& value)
    {
      // Scanned by write_string before it reaches the sink, so it cannot be
      // formatted straight through.
      std::array<char, 128> buf{};
      const auto            r = std::format_to_n(buf.data(), buf.size(), "{}", value);
      if(static_cast<std::size_t>(r.size) <= buf.size())
      {
        detail::write_string(ser, std::string_view{buf.data(), static_cast<std::size_t>(r.size)});
      }
      else
      {
        detail::write_string(ser, std::format("{}", value));
      }
      return ser.out();
    }
  };

  template <typename... TArgs>
  serializer(std::basic_string<TArgs...> & out)
      -> serializer<std::back_insert_iterator<std::basic_string<TArgs...>>>;
  serializer(std::ofstream & out) -> serializer<std::ostreambuf_iterator<char>>;
  serializer(std::ostringstream & out) -> serializer<std::ostreambuf_iterator<char>>;
  REFLEX_SERDE_TAGGED_SERIALIZER_DEDUCTION_GUIDES(serializer);

  namespace detail
  {
  /** @brief The one way into the TOML serializer's private comment state, for the namespace-scope
   * aggregate writer.
   */
  struct toml_access
  {
    template <typename Agg, typename Ser> static auto take_node(Ser& ser)
    {
      return ser.comments_.slot.template take<serde::comments_of<Agg> const>();
    }

    template <std::meta::info Member, typename Ser> static constexpr void check_inline_table()
    {
      using shape = detail::shape_t<typename[:type_of(Member):]>;
      static_assert(
          not serde::is_inline_table(Member)
              or detail::header_table_c<shape, Ser>
              or detail::table_array_c<shape, Ser>
              or is_table<shape>
              or detail::table_elements_c<shape>,
          "serde::inline_table applies to a table or an array of tables");
    }

    // Three passes over the members, and pass 1 must never emit a header: a key
    // written after a [subtable] header belongs to that subtable, so a `port` line
    // trailing a [server.tls] header becomes server.tls.port, not server.port - a
    // valid document that means something else. Passes 2 and 3 split only so plain
    // subtables precede arrays of tables; either order of those is correct.
    //
    // Inside an array or an inline table there is no line for a header to sit on,
    // so the same aggregate goes out inline. That is what inline_depth_ answers.
    template <typename OutputIt, options Opts, typename Agg, typename NodePtr>
    static OutputIt write_aggregate(serializer<OutputIt, Opts>& ser, Agg const& value, NodePtr node)
    {
      using ser_type = serializer<OutputIt, Opts>;
      static constexpr auto type    = decay(type_of(^^value));
      static constexpr auto members = define_static_array(
          nonstatic_data_members_of(type, std::meta::access_context::current()));

      if constexpr(members.size() == 0)
      {
        if(ser.inline_mode())
        {
          ser.write_raw("{}");
        }
        return ser.out();
      }
      else
      {
        if(ser.inline_mode())
        {
          ser.write_raw("{ ");
          bool first = true;
          template for(constexpr auto member : members)
          {
            check_inline_table<member, ser_type>();
            constexpr bool omit = serde::omits_when_empty(member);
            if constexpr(omit)
            {
              if(serde::is_empty_value(value.[:member:]))
              {
                continue;
              }
            }
            first = ser.write_inline_pair(first, detail::assign_key<member>(), value.[:member:]);
          }
          ser.write_raw(" }");
          return ser.out();
        }

        // Pass 1 - every leaf and every array of leaves, as "key = value".
        template for(constexpr auto member : members)
        {
          using shape              = detail::shape_t<typename[:type_of(member):]>;
          constexpr bool as_inline = serde::is_inline_table(member);
          constexpr bool table_shape =
              detail::header_table_c<shape, ser_type> or detail::table_array_c<shape, ser_type>;
          check_inline_table<member, ser_type>();
          constexpr bool optional_list =
              detail::table_array_c<shape, ser_type>
              and optional_c<std::remove_cvref_t<typename[:type_of(member):]>>;
          if constexpr(not table_shape or as_inline or optional_list)
          {
            if constexpr(optional_list and not as_inline)
            {
              auto const& list = value.[:member:];
              if(not list.has_value() or not std::ranges::empty(*list))
              {
                continue;
              }
            }
            constexpr bool omit = serde::omits_when_empty(member);
            if constexpr(omit)
            {
              if(serde::is_empty_value(value.[:member:]))
              {
                continue;
              }
            }
            if constexpr(std::is_null_pointer_v<NodePtr>)
            {
              ser.write_pair(detail::assign_key<member>(), value.[:member:]);
            }
            else
            {
              constexpr auto nm = serde::detail::comment_member_of<member>();
              ser.write_commented_pair(
                  detail::assign_key<member>(),
                  value.[:member:], node == nullptr ? nullptr : &serde::comment(node->[:nm:]));
            }
          }
        }

        // Pass 2 - every table, as "[path.key]" and then its own body.
        template for(constexpr auto member : members)
        {
          using shape              = detail::shape_t<typename[:type_of(member):]>;
          constexpr bool as_inline = serde::is_inline_table(member);
          if constexpr(detail::header_table_c<shape, ser_type> and not as_inline)
          {
            constexpr bool omit = serde::omits_when_empty(member);
            if constexpr(omit)
            {
              if(serde::is_empty_value(value.[:member:]))
              {
                continue;
              }
            }
            if constexpr(std::is_null_pointer_v<NodePtr>)
            {
              ser.write_table(detail::key_name<member>(), value.[:member:]);
            }
            else
            {
              constexpr auto nm = serde::detail::comment_member_of<member>();
              ser.write_commented_table(
                  detail::key_name<member>(), value.[:member:], node == nullptr ? nullptr : &node->
                                                    [:nm:]);
            }
          }
        }

        // Pass 3 - every array of tables, as repeated "[[path.key]]".
        template for(constexpr auto member : members)
        {
          using shape              = detail::shape_t<typename[:type_of(member):]>;
          constexpr bool as_inline = serde::is_inline_table(member);
          if constexpr(detail::table_array_c<shape, ser_type> and not as_inline)
          {
            constexpr bool omit = serde::omits_when_empty(member);
            if constexpr(omit)
            {
              if(serde::is_empty_value(value.[:member:]))
              {
                continue;
              }
            }
            ser.write_table_array(detail::key_name<member>(), value.[:member:]);
          }
        }
        return ser.out();
      }
    }
  };
  } // namespace detail

  template <typename OutputIt, options Opts, serde::detail::members_c Agg>
    // std::array<char, N> is an aggregate
    requires(not(str_c<Agg> or serde::detail::sequence_c<Agg>))
  OutputIt tag_invoke(
      tag_default_t<serde::serialize>, serializer<OutputIt, Opts> & ser, Agg const& value)
  {
    if constexpr(Opts.comments)
    {
      return detail::toml_access::write_aggregate(
          ser, value, detail::toml_access::take_node<Agg>(ser));
    }
    else
    {
      return detail::toml_access::write_aggregate(ser, value, nullptr);
    }
  }

  template <std::input_iterator InputIt, read_options Opts = read_options{}>
  class deserializer : public serde::detail::line_cursor<InputIt>
  {
    using base = serde::detail::line_cursor<InputIt>;

    // One buffer, not a pool: a token is dead before the next one is read.
    std::string token_buf_;

    // Separate from token_buf_: a key and its value are read one after the other.
    std::string key_buf_;

    // Non-zero while a value is being read. The object_visitable_c tag_invoke is
    // both "read a document" and "read an inline table"; this tells them apart.
    int depth_ = 0;

    int lift_depth_ = 0;

    // The table every following assignment belongs to. The names point into
    // header_buf_ and only the next header rewrites it.
    std::vector<detail::segment> table_path_;
    std::string                  header_buf_;

    // Every path the document has claimed, and how; see detail::path_kind. Keyed
    // by the encoded path, so "[[a]] b = 1" twice is not a duplicate key.
    std::map<std::string, detail::path_entry> paths_;

    friend serde::detail::subrange_deserializer<InputIt>;

    [[no_unique_address]] typename[:Opts.comments ? ^^serde::detail::comment_capture
                                                  : ^^serde::detail::no_comment_state:] comments_{};

    struct line_capture
    {
      std::vector<std::string> lines;
      bool                     fresh = true;
    };

  public:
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
    using base::advance;
    using base::at_end;
    using base::at_line_end;
    using base::column;
    using base::is_break;
    using base::next_line;
    using base::peek;
    using base::peek_at;
    using base::skip_to_line_end;

    static constexpr std::string_view format_name = "TOML";

    // makes load() without an explicit type read a toml::value
    using default_load_type = toml::value;

    class value_scope
    {
      deserializer* d_;

    public:
      explicit value_scope(deserializer& d) : d_{&d}
      {
        ++d_->depth_;
      }
      value_scope(value_scope const&)            = delete;
      value_scope& operator=(value_scope const&) = delete;
      ~value_scope()
      {
        --d_->depth_;
      }
    };

    bool at_document_level() const
    {
      return depth_ == 0;
    }

    /** @brief Marks a table whose values may lift as Extended JSON, while it is read.
     *
     * Only the outermost such table walks its finished tree, so a nested one is walked once.
     */
    class lift_scope
    {
      deserializer* d_;
      bool          outermost_;

    public:
      lift_scope(deserializer& d, bool active) : d_{active ? &d : nullptr}
      {
        outermost_ = active and d.lift_depth_ == 0;
        if(d_ != nullptr)
        {
          ++d_->lift_depth_;
        }
      }
      lift_scope(lift_scope const&)            = delete;
      lift_scope& operator=(lift_scope const&) = delete;
      ~lift_scope()
      {
        if(d_ != nullptr)
        {
          --d_->lift_depth_;
        }
      }

      bool outermost() const
      {
        return outermost_;
      }
    };

    template <typename var_type> var_type lift_loaded(typename var_type::obj_type&& object) const
    {
      if(lift_depth_ == 0)
      {
        return detail::lift_object<var_type>(std::move(object));
      }
      return var_type{std::move(object)};
    }

    // TOML never makes indentation meaningful, so spaces and tabs are all of it.
    void skip_ws()
    {
      while(not at_line_end() and (peek_at(0) == ' ' or peek_at(0) == '\t'))
      {
        advance();
      }
    }

    // "non-eol = %x09 / %x20-7E / non-ascii": a stray control byte is reported
    // here rather than skipped over.
    void skip_comment(std::string* text = nullptr)
    {
      advance(); // '#'
      if(text != nullptr)
      {
        text->clear();
      }
      while(not at_line_end())
      {
        const char c = peek_at(0);
        if(c != '\t' and serde::detail::is_control(c))
        {
          throw std::runtime_error(
              "TOML: a control character other than tab cannot appear in a comment");
        }
        if(text != nullptr)
        {
          *text += advance();
        }
        else
        {
          advance();
        }
      }
      if(text != nullptr)
      {
        *text = std::string{serde::detail::comment_body(*text)};
      }
    }

    // Caught here rather than left to desynchronise the next line.
    void finish_line(std::string* trailing = nullptr)
    {
      skip_ws();
      if(at_line_end())
      {
        return;
      }
      if(peek_at(0) == '#')
      {
        skip_comment(trailing);
        return;
      }
      throw std::runtime_error("TOML: unexpected content after a value");
    }

    // Idempotent when the cursor already sits on content: read_document()'s loop
    // asks this about a line a value reader has already stopped on.
    bool next_content_line(line_capture* capture = nullptr)
    {
      while(true)
      {
        skip_ws();
        if(at_end())
        {
          return false;
        }
        if(not at_line_end())
        {
          if(peek_at(0) != '#')
          {
            return true;
          }
          skip_comment(capture != nullptr ? &capture->lines.emplace_back() : nullptr);
        }
        else if(capture != nullptr and capture->fresh)
        {
          capture->lines.emplace_back(serde::blank_line);
        }
        if(not next_line())
        {
          if(capture != nullptr)
          {
            capture->fresh = false;
          }
          return false;
        }
        if(capture != nullptr)
        {
          capture->fresh = true;
        }
      }
    }

    bool at_string()
    {
      if(at_line_end())
      {
        return false;
      }
      const char c = peek_at(0);
      return c == '"' or c == '\'';
    }

    // The four string forms differ in three bits - quote character, delimiter run,
    // whether escapes are honoured - so one reader covers all four.
    std::string read_string()
    {
      const char quote = peek();
      if(quote != '"' and quote != '\'')
      {
        throw std::runtime_error(std::format("TOML: expected a quoted string, got '{}'", quote));
      }
      int run = 1;
      if(peek_at(1) == quote and peek_at(2) == quote)
      {
        run = 3;
      }
      for(int i = 0; i < run; ++i)
      {
        advance();
      }
      return read_string_body(quote, run, quote == '"');
    }

    // Called with the opening delimiter already consumed.
    std::string read_string_body(char quote, int run, bool escapes)
    {
      const bool  multi = run == 3;
      std::string out;

      // "A newline immediately following the opening delimiter will be
      // trimmed." Only the first one: the second is content.
      if(multi and at_line_end() and not at_end())
      {
        next_line();
      }

      while(true)
      {
        if(at_end())
        {
          throw std::runtime_error("TOML: unterminated string");
        }
        if(at_line_end())
        {
          if(not multi)
          {
            throw std::runtime_error("TOML: a line break cannot appear in a single-line string");
          }
          out.push_back('\n');
          next_line();
          continue;
        }

        const char c = peek_at(0);
        if(c == quote)
        {
          // "mlb-quotes = 1*2quotation-mark" then the three-quote delimiter: a
          // run of four ends the string with one quote of content, a run of five
          // with two. One or two anywhere else is ordinary content.
          int n = 0;
          while(n < 6 and peek_at(static_cast<std::size_t>(n)) == quote)
          {
            ++n;
          }
          if(not multi)
          {
            advance();
            return out;
          }
          if(n < 3)
          {
            for(int i = 0; i < n; ++i)
            {
              out.push_back(quote);
              advance();
            }
            continue;
          }
          if(n > 5)
          {
            throw std::runtime_error(
                "TOML: more than two quotes in a row inside a multi-line string");
          }
          out.append(static_cast<std::size_t>(n - 3), quote);
          for(int i = 0; i < n; ++i)
          {
            advance();
          }
          return out;
        }

        if(escapes and c == '\\')
        {
          advance();
          if(multi and eat_line_continuation_())
          {
            continue;
          }
          decode_escape_(out);
          continue;
        }

        // "basic-unescaped = wschar / %x21 / %x23-5B / %x5D-7E / non-ascii": tab
        // is in, every other control byte and DEL are out.
        if(c != '\t' and serde::detail::is_control(c))
        {
          throw std::runtime_error(
              "TOML: a control character other than tab cannot appear literally in a string");
        }
        out.push_back(c);
        advance();
      }
    }

    static constexpr bool ends_token(char c)
    {
      return c == ' ' or c == '\t' or c == ',' or c == ']' or c == '}' or c == '#';
    }

    // The view points into a buffer the next token overwrites.
    std::string_view read_token()
    {
      token_buf_.clear();
      scan_token_run_();
      // The one place a value token holds a space. Continued only when a time
      // really follows, so "1979-05-27 # today" still ends at the date.
      if(is_full_date(token_buf_) and peek_at(0) == ' ' and at_time_ahead_(1))
      {
        token_buf_.push_back(' ');
        advance();
        scan_token_run_();
      }
      return token_buf_;
    }

    // Shape alone: four digits and a dash open a date, two digits and a colon open
    // a time. Both are unambiguous against every numeric form.
    bool at_date_time()
    {
      if(not serde::detail::is_dec_digit(peek_at(0)) or not serde::detail::is_dec_digit(peek_at(1)))
      {
        return false;
      }
      if(peek_at(2) == ':')
      {
        return true;
      }
      return serde::detail::is_dec_digit(peek_at(2)) and serde::detail::is_dec_digit(peek_at(3))
         and peek_at(4) == '-';
    }

    // Shape recognition, not a calendar parse: the text is carried verbatim into a
    // string. Seconds are optional as of 1.1, so "07:32" is a local time.
    static bool is_full_date(std::string_view s)
    {
      return s.size() == 10 and all_digits(s.substr(0, 4)) and s[4] == '-'
         and all_digits(s.substr(5, 2)) and s[7] == '-' and all_digits(s.substr(8, 2));
    }

    static bool is_date_time(std::string_view s)
    {
      if(s.size() >= 10 and is_full_date(s.substr(0, 10)))
      {
        if(s.size() == 10)
        {
          return true; // a local date
        }
        const char delim = s[10];
        return (delim == 'T' or delim == 't' or delim == ' ') and is_partial_time(s.substr(11));
      }
      return is_partial_time(s);
    }

    // "partial-time = time-hour ':' time-minute [ ':' time-second ... ]". Only
    // the head is checked, an offset or a fractional second is the tail.
    static bool is_partial_time(std::string_view s)
    {
      return s.size() >= 5 and all_digits(s.substr(0, 2)) and s[2] == ':'
         and all_digits(s.substr(3, 2));
    }

    std::string read_text()
    {
      if(at_string())
      {
        return read_string();
      }
      if(at_date_time())
      {
        const std::string_view token = read_token();
        if(not is_date_time(token))
        {
          throw std::runtime_error(std::format("TOML: '{}' is not a date-time", token));
        }
        return std::string{token};
      }
      throw std::runtime_error(std::format("TOML: expected a string, got '{}'", read_token()));
    }

    // Ordering matters twice. A date-time starts with a digit and so does a
    // number, so at_date_time() comes first. And Integer and Float are two TOML
    // types rather than two spellings of one, so matches_int comes before
    // matches_float: that makes `1` an integer and keeps it exact past 2^53.
    template <typename var_type> var_type resolve_value()
    {
      const char c = peek();
      if(c == '"' or c == '\'')
      {
        return var_type{read_string()};
      }
      if(c == '[')
      {
        return var_type{this->template load<typename var_type::arr_type>()};
      }
      if(c == '{')
      {
        return lift_loaded<var_type>(this->template load<typename var_type::obj_type>());
      }
      if(c == 't' or c == 'f')
      {
        return var_type{this->template load<boolean>()};
      }
      if(at_date_time())
      {
        return var_type{read_text()};
      }

      const std::string_view token = read_token();
      if(detail::matches_int<detail::toml_numbers>(token))
      {
        if constexpr(serde::detail::ext_json_value<var_type>::enabled)
        {
          if(const auto i = serde::detail::parse_int64<detail::toml_numbers>(token, "TOML"))
          {
            return serde::detail::relaxed_integer<var_type>(*i);
          }
        }
        return var_type{
            detail::parse_number<detail::toml_numbers, typename var_type::integral_type>(
                token, "TOML")};
      }
      if(detail::matches_float<detail::toml_numbers>(token))
      {
        return var_type{
            detail::parse_number<detail::toml_numbers, typename var_type::floating_point_type>(
                token, "TOML")};
      }
      throw std::runtime_error(std::format("TOML: '{}' is not a value", token));
    }

    // A bracketed, comma-separated run in 1.1's grammar, which is one rule for the
    // array and the inline table. The serializer still writes the one-line,
    // no-trailing-comma form both versions accept; do not make it match this.
    template <char Open, char Close, typename Elem>
    void read_bracketed(std::string_view what, Elem&& read_one)
    {
      // A value position, which stops a bare "key = value" line inside one from
      // being read as a document.
      const value_scope guard{*this};

      advance(); // Open, which the caller has already looked at
      if(not next_content_line())
      {
        throw std::runtime_error(std::format("TOML: unterminated {}", what));
      }
      if(peek_at(0) == Close)
      {
        advance();
        return;
      }
      while(true)
      {
        read_one();
        if(not next_content_line())
        {
          throw std::runtime_error(std::format("TOML: unterminated {}", what));
        }
        const char sep = advance();
        if(sep == Close)
        {
          return;
        }
        if(sep != ',')
        {
          throw std::runtime_error(
              std::format("TOML: expected ',' or '{}' in {}", Close, what));
        }
        if(not next_content_line())
        {
          throw std::runtime_error(std::format("TOML: unterminated {}", what));
        }
        if(peek_at(0) == Close)
        {
          advance(); // a trailing comma, which 1.1 allows in both forms
          return;
        }
      }
    }

    // The views point into key_buf_, and are built only once the buffer is final,
    // because appending a segment can reallocate it.
    std::size_t read_key_path(std::span<std::string_view> out)
    {
      return read_key_path_into(out, key_buf_);
    }

    // A [header] path has to outlive every assignment under it, so it cannot share
    // key_buf_.
    std::size_t read_key_path_into(std::span<std::string_view> out, std::string& buf)
    {
      buf.clear();
      std::array<std::size_t, serde::max_key_depth> ends{};
      std::size_t                                   count = 0;
      while(true)
      {
        skip_ws();
        if(count == out.size())
        {
          throw std::runtime_error("TOML: a key has more dotted segments than can be followed");
        }
        read_key_segment_(buf);
        ends[count++] = buf.size();
        skip_ws();
        if(at_line_end() or peek_at(0) != '.')
        {
          break;
        }
        advance(); // "dot-sep = ws %x2E ws"
      }
      std::size_t start = 0;
      for(std::size_t i = 0; i < count; ++i)
      {
        out[i] = std::string_view{buf}.substr(start, ends[i] - start);
        start  = ends[i];
      }
      return count;
    }

    template <typename Map> void read_inline_pair(Map& value)
    {
      std::array<std::string_view, serde::max_key_depth> keys{};
      const std::size_t count = read_key_path(keys);

      skip_ws();
      if(at_line_end() or peek_at(0) != '=')
      {
        throw std::runtime_error(
            std::format("TOML: expected '=' after the key '{}'", keys[count - 1]));
      }
      advance();
      if(not next_content_line())
      {
        throw std::runtime_error("TOML: a key has no value");
      }
      if(count == 1)
      {
        serde::detail::check_new_key(value, keys.front());
      }

      // table_visit, not serde::object_visit: this callback is what reads the
      // value, so an unwalkable path has to be reported or the cursor is left on
      // unread text. It also makes a null poly::var into a table on the way down.
      std::array<detail::segment, serde::max_key_depth> path{};
      for(std::size_t i = 0; i < count; ++i)
      {
        path[i] = detail::segment{keys[i], detail::no_index};
      }
      const auto full = std::span<detail::segment const>{path.data(), count};
      // Built before the value is read: the segments view key_buf_, and a
      // nested inline table reads its own key path into it.
      const std::string where = detail::join_path(full);

      auto assign = [this]<typename V>(V& v) { v = this->template load<std::remove_cvref_t<V>>(); };
      assign_or_skip_(full, value, assign, where);
    }

    // A document is flat. A [a.b.c] header re-targets every following assignment
    // at an arbitrary depth and the next may jump back to depth 1, so there is no
    // call for a recursive-descent reader to return from: this stays at the root
    // and addresses every assignment by its full path. Only reachable at depth 0.
    template <typename Root> void read_document(Root& root)
    {
      if constexpr(Opts.comments and serde::detail::reflected_aggregate_c<Root>)
      {
        if(comments_.active)
        {
          if(auto* node = comments_.slot.template take<serde::comments_of<Root>>())
          {
            read_document_commented_(root, *node);
            return;
          }
        }
      }
      table_path_.clear();
      header_buf_.clear();
      paths_.clear();

      while(next_content_line())
      {
        if(peek_at(0) == '[')
        {
          read_header_();
          materialize_table_(root);
        }
        else
        {
          read_assignment_(root);
        }
        // Leaves the cursor on the break, which next_content_line() eats on the
        // way round.
        finish_line();
      }
    }

  private:
    template <typename Target, typename Assign>
    void assign_or_skip_(
        std::span<detail::segment const> path,
        Target&                          target,
        Assign&                          assign,
        std::string_view                 where)
    {
      if constexpr(Opts.unknown_keys == serde::unknown_keys::skip)
      {
        bool reached        = false;
        auto assign_reached = [&]<typename V>(V& v) {
          reached = true;
          assign(v);
        };
        detail::table_visit<true>(path, target, assign_reached, where);
        if(not reached)
        {
          const value_scope guard{*this};
          std::ignore = this->template load<toml::value>();
        }
      }
      else
      {
        detail::table_visit(path, target, assign, where);
      }
    }

    template <typename Node>
    void begin_commented(Node&)
      requires(Opts.comments)
    {}

    template <typename Node>
    void end_commented(Node&)
      requires(Opts.comments)
    {}

    /** @brief read_document, with every comment and blank line routed into @p node.
     *
     * Lines above a key or a header go to its leading, a comment after it on the same line to its
     * trailing, and what is left at the end of input to the root footer. At the first key or
     * header, the lines up to and including the last blank one are the document header, the root's
     * leading. Lines whose key or header has no node are dropped with it.
     */
    template <typename Root, typename Node> void read_document_commented_(Root& root, Node& node)
    {
      table_path_.clear();
      header_buf_.clear();
      paths_.clear();

      line_capture         capture;
      auto&                pending = capture.lines;
      serde::comment_block discarded;
      bool                 header = true;
      while(next_content_line(&capture))
      {
        serde::comment_block* target = nullptr;
        if(peek_at(0) == '[')
        {
          read_header_();
          materialize_table_(root);
          target = detail::comment_target<Root>(table_path_, node);
        }
        else
        {
          read_assignment_(root, [&](std::span<detail::segment const> path) {
            target = detail::comment_target<Root>(path, node);
          });
        }
        if(std::exchange(header, false))
        {
          const auto last  = std::ranges::find(pending.rbegin(), pending.rend(), serde::blank_line);
          const auto split = last.base();
          auto&      leading = serde::comment(node).leading;
          leading.insert(
              leading.end(), std::make_move_iterator(pending.begin()),
              std::make_move_iterator(split));
          pending.erase(pending.begin(), split);
        }
        serde::comment_block& block = target != nullptr ? *target : discarded;
        block.leading.insert(
            block.leading.end(), std::make_move_iterator(pending.begin()),
            std::make_move_iterator(pending.end()));
        pending.clear();
        finish_line(&block.trailing);
        capture.fresh = false;
        discarded     = {};
      }
      auto& footer = serde::comment(node).footer;
      footer.insert(
          footer.end(), std::make_move_iterator(pending.begin()),
          std::make_move_iterator(pending.end()));
      serde::layout_of(node).final_newline = capture.fresh;
    }

    // The table every following assignment belongs to, until the next header.
    void read_header_()
    {
      advance(); // '['
      const bool array = not at_line_end() and peek_at(0) == '[';
      if(array)
      {
        advance();
      }

      std::array<std::string_view, serde::max_key_depth> names{};
      const std::size_t count = read_key_path_into(names, header_buf_);
      skip_ws();
      for(int i = 0; i < (array ? 2 : 1); ++i)
      {
        if(at_line_end() or peek_at(0) != ']')
        {
          throw std::runtime_error(std::format(
              "TOML: expected '{}' after the table header '{}'",
              array ? "]]" : "]",
              std::string_view{names[count - 1]}));
        }
        advance();
      }

      enter_header_(std::span<std::string_view const>{names.data(), count}, array);
    }

    // A prefix segment naming an [[array of tables]] addresses that array's
    // current element, so "[[a]] [a.sub]" reaches into the last a.
    void enter_header_(std::span<std::string_view const> names, bool array)
    {
      table_path_.clear();
      std::string key;

      for(std::size_t i = 0; i + 1 < names.size(); ++i)
      {
        detail::segment   seg{names[i], detail::no_index};
        const std::string plain = detail::with_segment(key, seg);
        const auto        it    = paths_.find(plain);
        if(it == paths_.end())
        {
          paths_.emplace(plain, detail::path_entry{detail::path_kind::implied, 0});
        }
        else if(it->second.kind == detail::path_kind::value)
        {
          throw std::runtime_error(std::format(
              "TOML: the header '{}' reaches into '{}', which an earlier assignment made a "
              "value: neither a scalar nor a table written inline can be extended by a header",
              header_text_(names, array), names[i]));
        }
        else if(it->second.kind == detail::path_kind::array)
        {
          seg.index = it->second.count - 1;
        }
        key = detail::with_segment(key, seg);
        table_path_.push_back(seg);
      }

      detail::segment   seg{names.back(), detail::no_index};
      const std::string plain = detail::with_segment(key, seg);
      if(array)
      {
        const auto [it, fresh] =
            paths_.try_emplace(plain, detail::path_entry{detail::path_kind::array, 0});
        if(not fresh and it->second.kind != detail::path_kind::array)
        {
          throw std::runtime_error(std::format(
              "TOML: '{}' names a path that is already defined as something other than an array "
              "of tables",
              header_text_(names, array)));
        }
        // "[[a]] ... [[b]] ... [[a]]" is legal and the second [[a]] is element
        // 1: the count is never reset, only ever appended to.
        seg.index = it->second.count++;
        key       = detail::with_segment(key, seg);
        paths_.emplace(key, detail::path_entry{detail::path_kind::header, 0});
      }
      else
      {
        const auto [it, fresh] =
            paths_.try_emplace(plain, detail::path_entry{detail::path_kind::header, 0});
        if(not fresh)
        {
          if(it->second.kind == detail::path_kind::array)
          {
            throw std::runtime_error(std::format(
                "TOML: the table '{}' names a path an earlier '[[{}]]' made an array of tables",
                header_text_(names, array), names.back()));
          }
          if(it->second.kind != detail::path_kind::implied)
          {
            throw std::runtime_error(std::format(
                "TOML: the table '{}' is defined twice", header_text_(names, array)));
          }
          // "[a.b]" and then "[a]": a super-table may be written after the
          // sub-table that implied it, once.
          it->second.kind = detail::path_kind::header;
        }
        key = plain;
      }
      table_path_.push_back(seg);
    }

    // "[a]" alone means a is an empty table, "[[a]]" alone one more element. A
    // typed destination has the member either way, a toml::value does not.
    template <typename Root> void materialize_table_(Root& root)
    {
      if(table_path_.empty())
      {
        return;
      }
      const auto path = std::span<detail::segment const>{table_path_.data(), table_path_.size()};
      const std::string where  = detail::join_path(path);
      auto              create = []<typename V>(V& v) { detail::make_table(v); };
      try
      {
        if constexpr(Opts.unknown_keys == serde::unknown_keys::skip)
        {
          detail::table_visit<true>(path, root, create, where);
        }
        else
        {
          detail::table_visit(path, root, create, where);
        }
      }
      catch(std::exception const& e)
      {
        rethrow_at_key_(e, where);
      }
    }

    // The header as the document spelled it, for a message.
    static std::string header_text_(std::span<std::string_view const> names, bool array)
    {
      std::string out;
      for(std::string_view name : names)
      {
        if(not out.empty())
        {
          out += '.';
        }
        out += name;
      }
      return array ? std::format("[[{}]]", out) : std::format("[{}]", out);
    }

    // Both relative to the table the last header named.
    template <typename Root, typename Locate = detail::no_locate>
    void read_assignment_(Root& root, Locate&& locate = {})
    {
      std::array<std::string_view, serde::max_key_depth> keys{};
      const std::size_t                                  count = read_key_path(keys);
      skip_ws();
      if(at_line_end() or peek_at(0) != '=')
      {
        throw std::runtime_error(
            std::format("TOML: expected '=' after the key '{}'", keys[count - 1]));
      }
      advance();
      skip_ws();
      // "keyval-sep = ws %x3D ws", ws being space and tab only: a value starts on
      // the line its key is on, though a bracket it opens may run past it.
      if(at_line_end())
      {
        throw std::runtime_error(
            std::format("TOML: the key '{}' has no value", keys[count - 1]));
      }

      std::array<detail::segment, serde::max_key_depth> full{};
      if(table_path_.size() + count > full.size())
      {
        throw std::runtime_error("TOML: a key has more dotted segments than can be followed");
      }
      std::size_t n = 0;
      for(detail::segment seg : table_path_)
      {
        full[n++] = seg;
      }
      for(std::size_t i = 0; i < count; ++i)
      {
        full[n++] = detail::segment{keys[i], detail::no_index};
      }

      const auto path = std::span<detail::segment const>{full.data(), n};
      record_assignment_(path, table_path_.size());
      locate(path);

      const std::string where = detail::join_path(path);
      auto              assign = [this]<typename V>(V& v) {
        const value_scope guard{*this};
        v = this->template load<std::remove_cvref_t<V>>();
      };
      try
      {
        assign_or_skip_(path, root, assign, where);
      }
      catch(std::exception const& e)
      {
        rethrow_at_key_(e, where);
      }
    }

    // A message this backend wrote already names the format and the offending
    // text; anything from object_visit or a destination type names neither.
    [[noreturn]] static void rethrow_at_key_(std::exception const& e, std::string_view where)
    {
      if(std::string_view{e.what()}.starts_with("TOML"))
      {
        throw;
      }
      throw std::runtime_error(std::format("TOML: key '{}': {}", where, e.what()));
    }

    // TOML's define-it-once rules, all statements about paths_. See path_kind.
    void record_assignment_(std::span<detail::segment const> path, std::size_t table_count)
    {
      std::string key;
      for(std::size_t i = 0; i + 1 < path.size(); ++i)
      {
        key = detail::with_segment(key, path[i]);
        if(i < table_count)
        {
          // Set by a header, which recorded it when it read it.
          continue;
        }
        const auto [it, fresh] =
            paths_.try_emplace(key, detail::path_entry{detail::path_kind::dotted, 0});
        if(not fresh and it->second.kind != detail::path_kind::dotted)
        {
          throw std::runtime_error(std::format(
              "TOML: the dotted key '{}' would redefine '{}', which is already defined",
              detail::join_path(path), detail::join_path(path.first(i + 1))));
        }
      }
      key = detail::with_segment(key, path.back());
      const auto [it, fresh] =
          paths_.try_emplace(key, detail::path_entry{detail::path_kind::value, 0});
      (void)it;
      if(not fresh)
      {
        throw std::runtime_error(
            std::format("TOML: the key '{}' is defined twice", detail::join_path(path)));
      }
    }

    // "simple-key = quoted-key / unquoted-key", appended to `buf`.
    void read_key_segment_(std::string& buf)
    {
      if(at_line_end())
      {
        throw std::runtime_error("TOML: expected a key");
      }
      const char c = peek_at(0);
      if(c == '"' or c == '\'')
      {
        // "quoted-key = basic-string / literal-string": the multi-line forms
        // are not keys.
        if(peek_at(1) == c and peek_at(2) == c)
        {
          throw std::runtime_error("TOML: a multi-line string cannot be a key");
        }
        buf += read_string();
        return;
      }
      const std::size_t start = buf.size();
      while(not at_line_end() and detail::is_bare_key_char(peek_at(0)))
      {
        buf.push_back(advance());
      }
      if(buf.size() == start)
      {
        throw std::runtime_error(std::format("TOML: '{}' cannot start a key", c));
      }
    }

    void scan_token_run_()
    {
      while(not at_line_end() and not ends_token(peek_at(0)))
      {
        token_buf_.push_back(advance());
      }
    }

    bool at_time_ahead_(std::size_t at)
    {
      return serde::detail::is_dec_digit(peek_at(at))
         and serde::detail::is_dec_digit(peek_at(at + 1)) and peek_at(at + 2) == ':';
    }

    static bool all_digits(std::string_view s)
    {
      return std::ranges::all_of(s, serde::detail::is_dec_digit);
    }

    // "mlb-escaped-nl = escape ws newline *( wschar / newline )": a backslash ends
    // a line by eating the break and every space, tab and blank line after it.
    // Not yaml's folding, which turns a break into a space. Called with the
    // backslash consumed; answers false and consumes nothing for a real escape.
    bool eat_line_continuation_()
    {
      std::size_t k = 0;
      while(peek_at(k) == ' ' or peek_at(k) == '\t')
      {
        ++k;
      }
      if(not is_break(peek_at(k)))
      {
        return false;
      }
      for(std::size_t i = 0; i < k; ++i)
      {
        advance();
      }
      next_line();
      while(not at_end())
      {
        const char c = peek_at(0);
        if(c == ' ' or c == '\t')
        {
          advance();
          continue;
        }
        if(is_break(c))
        {
          next_line();
          continue;
        }
        break;
      }
      return true;
    }

    int hex_digits_(int count)
    {
      return serde::detail::decode_hex_escape(
          count,
          [this] {
            if(at_line_end())
            {
              throw std::runtime_error("TOML: truncated hexadecimal escape");
            }
            return advance();
          },
          [](char d) { return std::format("TOML: invalid hexadecimal escape digit: {}", d); });
    }

    // The 1.1 compact set is \b \t \n \f \r \e \" \\ - no \0, no \a, no \v, and
    // no \/ either, which JSON has and TOML does not.
    void decode_escape_(std::string& out)
    {
      if(at_line_end())
      {
        throw std::runtime_error("TOML: a line break cannot follow a backslash here");
      }
      const char esc = advance();
      switch(esc)
      {
        case '"':
        case '\\':
          out.push_back(esc);
          return;
        case 'b':
          out.push_back('\b');
          return;
        case 't':
          out.push_back('\t');
          return;
        case 'n':
          out.push_back('\n');
          return;
        case 'f':
          out.push_back('\f');
          return;
        case 'r':
          out.push_back('\r');
          return;
        case 'e':
          out.push_back('\x1B');
          return;
        case 'x':
        case 'u':
        case 'U':
        {
          // Only the subset below 0x80 is decoded, which is exactly what the
          // serializer emits; anything above needs a multi-byte encoding.
          const int count = esc == 'x' ? 2 : (esc == 'u' ? 4 : 8);
          const int code  = hex_digits_(count);
          if(code > 0x7F)
          {
            throw std::runtime_error(
                std::format("TOML: \\{} escapes above 0x7F are not implemented", esc));
          }
          out.push_back(static_cast<char>(code));
          return;
        }
        default:
          throw std::runtime_error(std::format("TOML: unknown escape: \\{}", esc));
      }
    }

  public:
    // default_load_type covers load(), but a caller reaching the CPO directly -
    // reflex-serde-convert does - needs this too.
    friend auto tag_invoke(tag_t<serde::deserialize>, deserializer& de)
    {
      return deserialize(de, std::type_identity<toml::value>{});
    }

    friend null_t tag_invoke(
        tag_t<serde::deserialize>,
        [[maybe_unused]] deserializer& de,
        std::type_identity<null_t>)
    {
      throw std::runtime_error("TOML has no null: there is no literal to read one from");
    }

    template <typename T>
    friend std::optional<T> tag_invoke(
        tag_t<serde::deserialize>,
        deserializer& de,
        std::type_identity<std::optional<T>>)
    {
      return de.template load<T>();
    }

    friend auto tag_invoke(tag_t<serde::deserialize>, deserializer& de, std::type_identity<boolean>)
    {
      const std::string_view token = de.read_token();
      if(token == "true")
      {
        return true;
      }
      if(token == "false")
      {
        return false;
      }
      throw std::runtime_error(
          std::format("TOML: expected a boolean, got '{}'; true and false are lowercase", token));
    }

    template <number_c Num>
    friend auto tag_invoke(tag_t<serde::deserialize>, deserializer& de, std::type_identity<Num>)
    {
      if(de.at_date_time())
      {
        throw std::runtime_error(
            "TOML: a date-time is read as a string, not as a number: this backend keeps the four "
            "date-time types verbatim and maps none of them onto a calendar type");
      }
      const std::string_view token = de.read_token();
      // Grammar before parser: from_chars takes the leading zero of "0123" and the
      // bare digits behind a stripped "0x" prefix that TOML never signs.
      if(not(detail::matches_int<detail::toml_numbers>(token)
             or detail::matches_float<detail::toml_numbers>(token)))
      {
        throw std::runtime_error(std::format("TOML: '{}' is not a number", token));
      }
      return detail::parse_number<detail::toml_numbers, Num>(token, "TOML");
    }

    friend std::byte
        tag_invoke(tag_t<serde::deserialize>, deserializer& de, std::type_identity<std::byte>)
    {
      const auto n = de.template load<std::int64_t>();
      if(n < 0 or n > 255)
      {
        throw std::runtime_error(
            std::format("TOML: a byte holds an integer from 0 to 255, got {}", n));
      }
      return static_cast<std::byte>(n);
    }

    template <std::same_as<char> Char>
    friend auto tag_invoke(tag_t<serde::deserialize>, deserializer& de, std::type_identity<Char>)
    {
      const std::string text = de.read_text();
      if(text.size() != 1)
      {
        throw std::runtime_error(
            std::format("TOML: expected a single character, got '{}'", text));
      }
      return text.front();
    }

    // A separate overload rather than a static_assert inside the good one: the
    // assert alone does not stop the body instantiating.
    template <str_c Str>
      requires(not serde::detail::string_sink_c<Str>)
    friend Str tag_invoke(tag_t<serde::deserialize>, deserializer& de, std::type_identity<Str>)
    {
      if constexpr(serde::detail::borrowed_string_sink_c<Str>)
      {
        static_assert(
            false,
            std::string(display_string_of(dealias(^^Str)))
                + " cannot be a TOML string destination: this backend does not offer a borrowed"
                  " read, because three of the four string forms are decoded rather than pointed"
                  " at and the fourth can still span lines (use std::string)");
      }
      else
      {
        static_assert(
            false,
            std::string(display_string_of(dealias(^^Str)))
                + " cannot be a TOML string destination: it does not own writable storage"
                  " (expected std::string, reflex::heapless::string<N> or std::array<char, N>)");
      }
      std::unreachable();
    }

    template <str_c Str>
      requires serde::detail::string_sink_c<Str>
    friend auto tag_invoke(tag_t<serde::deserialize>, deserializer& de, std::type_identity<Str>)
    {
      const std::string text = de.read_text();

      Str value{};
      if constexpr(requires { value.append(std::string_view{}); })
      {
        value.append(std::string_view{text});
      }
      else if constexpr(serde::detail::growable_string_sink_c<Str>)
      {
        for(const char c : text)
        {
          value.push_back(c);
        }
      }
      else
      {
        auto it = std::begin(value);
        for(const char c : text)
        {
          if(it == std::end(value))
          {
            throw std::out_of_range("String too long to fit in target type");
          }
          *it++ = c;
        }
      }
      return value;
    }

    // The root of a TOML document is always a table, so this returns an object and
    // never a bare scalar, unlike json and yaml. Below it, resolve_value() decides.
    template <typename var_type>
      requires(meta::is_template_instance_of(^^var_type, ^^poly::var))
    friend auto
        tag_invoke(tag_t<serde::deserialize>, deserializer& de, std::type_identity<var_type>)
            -> var_type
    {
      if(de.at_document_level())
      {
        return de.template lift_loaded<var_type>(de.template load<typename var_type::obj_type>());
      }
      return de.template resolve_value<var_type>();
    }

    template <serde::detail::parsed_c T>
    friend auto tag_invoke(tag_t<serde::deserialize>, deserializer& de, std::type_identity<T>)
    {
      const std::string text   = de.read_text();
      auto              result = parse<std::remove_cvref_t<T>>(text);
      if(!result)
      {
        throw std::runtime_error(
            std::format(
                "Failed to parse value: {}", std::generic_category().message(int(result.error()))));
      }
      return std::move(result).value();
    }
  };

  REFLEX_SERDE_DESERIALIZER_DEDUCTION_GUIDES(deserializer);
  REFLEX_SERDE_TAGGED_DESERIALIZER_DEDUCTION_GUIDES(deserializer);

  // An array of inline tables is valid TOML from anyone else and reads through
  // the element type like any other, and so does a mixed-element array.
  template <typename InputIt, read_options Opts, serde::detail::sequence_c Seq>
  auto tag_invoke(
      tag_default_t<serde::deserialize>, deserializer<InputIt, Opts> & de, std::type_identity<Seq>)
  {
    if(de.at_end() or de.peek_at(0) != '[')
    {
      throw std::runtime_error("TOML: expected '[' at the start of an array");
    }

    Seq value{};
    using elem_type = typename std::remove_cvref_t<Seq>::value_type;
    auto push =
        serde::detail::make_pusher(value, "Array has more elements than target type can hold");

    de.template read_bracketed<'[', ']'>("an array", [&] {
      push(de.template load<elem_type>());
    });
    return value;
  }

  // An inline table and a whole document, told apart by the brace first and the
  // depth second: a table in a value position is written inline or is a [header]
  // elsewhere, so a braceless table is a document and only depth 0 begins one. A
  // top-level "{ ... }" is accepted because load<T>() is also how a caller reads
  // a bare value.
  template <typename InputIt, read_options Opts, object_visitable_c Map>
    requires(
        not(meta::is_template_instance_of(^^Map, ^^poly::var)
            // std::array<char, N> may be considered a visitable object
            or str_c<Map>
            or serde::detail::sequence_c<Map>))
  auto tag_invoke(
      tag_default_t<serde::deserialize>, deserializer<InputIt, Opts> & de, std::type_identity<Map>)
  {
    static_assert(
        not serde::detail::overridden_keys<
            Map, serializer<std::back_insert_iterator<std::string>>, false>(),
        serde::detail::overridden_keys_error<Map>());
    Map                                                    value{};
    const typename deserializer<InputIt, Opts>::lift_scope lifting{
        de, detail::lifts_members<Map>()};
    if(not de.at_end() and de.peek_at(0) == '{')
    {
      de.template read_bracketed<'{', '}'>("an inline table", [&] { de.read_inline_pair(value); });
      if(lifting.outermost())
      {
        detail::lift_members(value);
      }
      return value;
    }
    if(not de.at_document_level())
    {
      throw std::runtime_error(
          "TOML: expected '{' at the start of an inline table: a table in a value position is "
          "written inline, and a [header] cannot appear here");
    }
    de.read_document(value);
    if(lifting.outermost())
    {
      detail::lift_members(value);
    }
    return value;
  }

  template <typename InputIt, read_options Opts, serde::detail::unreadable_map_c Map>
  Map tag_invoke(
      tag_default_t<serde::deserialize>, deserializer<InputIt, Opts>&, std::type_identity<Map>)
  {
    static_assert(false, serde::detail::key_type_error<typename Map::key_type>());
    std::unreachable();
  }

} // namespace reflex::serde::toml

namespace reflex::serde::detail
{
template <typename OutputIt, toml::options Opts>
inline constexpr bool ext_json_serializer_v<toml::serializer<OutputIt, Opts>> = true;

template <typename InputIt, toml::read_options Opts>
inline constexpr bool ext_json_deserializer_v<toml::deserializer<InputIt, Opts>> = true;
}

REFLEX_EXPORT namespace reflex::serde::ser
{
  constexpr auto toml = ^^reflex::serde::toml::serializer;
}

REFLEX_EXPORT namespace reflex::serde::de
{
  constexpr auto toml = ^^reflex::serde::toml::deserializer;
}
