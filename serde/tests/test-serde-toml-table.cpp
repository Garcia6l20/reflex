#include <doctest/doctest.h>

import reflex.serde.json;
import reflex.serde.toml;

import std;

using namespace reflex;
using namespace reflex::serde;

template <typename Key, typename Value> class tt_flat
{
  std::vector<std::pair<Key, Value>> entries_;

public:
  using key_type = Key;

  tt_flat() = default;
  tt_flat(std::initializer_list<std::pair<Key, Value>> entries) : entries_{entries}
  {}
  explicit tt_flat(std::map<Key, Value> const& map) : entries_{map.begin(), map.end()}
  {}

  Value& operator[](Key const& key)
  {
    const auto found = std::ranges::find(entries_, key, &std::pair<Key, Value>::first);
    return found != entries_.end() ? found->second : entries_.emplace_back(key, Value{}).second;
  }
  std::map<Key, Value> to_map() const
  {
    return {entries_.begin(), entries_.end()};
  }
  bool operator==(tt_flat const& other) const
  {
    return to_map() == other.to_map();
  }
};

template <typename Key, typename Value>
inline constexpr bool reflex::serde::is_single_value<tt_flat<Key, Value>> = true;

template <typename Key, typename Value>
inline constexpr bool reflex::serde::toml::is_table<tt_flat<Key, Value>> = true;

template <typename Ser, typename Key, typename Value>
auto tag_invoke(tag_t<serde::serialize>, Ser& ser, tt_flat<Key, Value> const& value)
{
  return serde::serialize(ser, value.to_map());
}

template <typename De, typename Key, typename Value>
tt_flat<Key, Value>
    tag_invoke(tag_t<serde::deserialize>, De& de, std::type_identity<tt_flat<Key, Value>>)
{
  return tt_flat<Key, Value>{de.template load<std::map<Key, Value>>()};
}

template <typename Key, typename Value> using tt_std = std::map<Key, Value>;

struct tt_offer
{
  std::string name;
  int         price = 0;

  bool operator==(tt_offer const&) const = default;
};

template <template <typename, typename> typename Map> struct tt_doc
{
  int                                               version = 0;
  Map<std::string, tt_offer>                        offers;
  Map<int, int>                                     numbers;
  std::optional<Map<std::string, std::vector<int>>> maybe;
  Map<std::string, Map<std::string, int>>           nested;
  Map<std::string, std::vector<tt_offer>>           arrays;
  std::vector<Map<std::string, int>>                list;
  [[= serde::inline_table]] Map<std::string, int>   one_line;
  int                                               last = 0;

  bool operator==(tt_doc const&) const = default;
};

template <template <typename, typename> typename Map> static tt_doc<Map> tt_full()
{
  return {
      .version  = 1,
      .offers   = {{"a", {"x", 1}}, {"b.c", {}}},
      .numbers  = {{-1, 2}, {3, 4}},
      .maybe    = Map<std::string, std::vector<int>>{{"m", {1, 2}}},
      .nested   = {{"o", {{"p", 5}}}, {"q r", {}}},
      .arrays   = {{"s", {{"y", 6}, {"z", 7}}}},
      .list     = {{{"t", 8}}, {}, {{"u", 9}}},
      .one_line = {{"v", 10}},
      .last     = 11
  };
}

template <typename T> static std::string tt_dump(T const& value)
{
  std::string out;
  toml::serializer{out}.dump(value);
  return out;
}

template <typename T, toml::read_options Opts = toml::read_options{}>
static std::string tt_read(std::string const& text)
{
  std::string out;
  try
  {
    const T read = toml::deserializer{std::string_view{text}, std::cw<Opts>}.template load<T>();
    std::istringstream stream{text};
    CHECK(toml::deserializer{stream, std::cw<Opts>}.template load<T>() == read);
    json::serializer{out}.dump(read);
  }
  catch(std::exception const& error)
  {
    out = error.what();
  }
  return out;
}

TEST_CASE("toml table: written as a std::map is")
{
  const auto text = tt_dump(tt_full<tt_std>());
  CHECK_EQ(tt_dump(tt_full<tt_flat>()), text);
  CHECK(text.contains("[offers.a]\n"));
  CHECK(text.contains("[[arrays.s]]\n"));
  CHECK(text.contains("one_line = { v = 10 }\n"));
  CHECK(toml::deserializer{text}.load<tt_doc<tt_flat>>() == tt_full<tt_flat>());
  CHECK_EQ(tt_dump(tt_doc<tt_flat>{}), tt_dump(tt_doc<tt_std>{}));
}

TEST_CASE("toml table: read as a std::map is, from text written by hand")
{
  for(const std::string text :
      {"[offers]\n",
       "[offers]\na = { name = 'x' }\n",
       "[offers.a]\nname = 'x'\nprice = 2\n[offers.b]\nname = 'y'\n",
       "offers.a.name = 'x'\noffers.a.price = 1\n",
       "offers = { a = { name = 'x' } }\n",
       "offers = { a.name = 'x', a.price = 2 }\n",
       "[numbers]\n1 = 2\n-3 = 4\n",
       "numbers.1 = 2\n",
       "[maybe]\na = [1]\n",
       "maybe.a = [1]\n",
       "[nested.x]\ny = 1\n[nested.\"x 2\"]\n",
       "[nested]\nx.y = 1\n",
       "[[arrays.x]]\nname = 'a'\n[[arrays.x]]\nname = 'b'\n",
       "[[list]]\na = 1\n[[list]]\nb = 2\n",
       "[numbers]\nq = 1\n",
       "[numbers]\n01 = 1\n",
       "[numbers]\n1 = 2\n1 = 3\n",
       "[offers.a]\nname = 'x'\n[offers.a]\nprice = 1\n",
       "[offers.a]\nzz = 1\n",
       "[[offers]]\nname = 'x'\n",
       "[offers.a]\nname = 'x'\n[offers]\nb = { name = 'y' }\n",
       "offers = { a = { name = 'x' } }\n[offers.b]\nname = 'y'\n",
       "[version.a]\nb = 1\n"})
  {
    CAPTURE(text);
    CHECK_EQ(tt_read<tt_doc<tt_flat>>(text), tt_read<tt_doc<tt_std>>(text));
  }
  CHECK_EQ(
      tt_read<tt_doc<tt_flat>>("[numbers]\nq = 1\n"),
      tt_read<tt_doc<tt_std>>("[numbers]\nq = 1\n"));
  CHECK(tt_read<tt_doc<tt_flat>>("[numbers]\nq = 1\n").contains("Key 'q' is no int"));
}

TEST_CASE("toml table: unknown keys below an entry are skipped")
{
  constexpr toml::read_options skip{.unknown_keys = serde::unknown_keys::skip};
  const std::string            text =
      "[offers.a]\nzz = 1\nname = 'x'\n[offers.a.more]\nb = 1\n[other.c]\nd = 1\n";
  CHECK_EQ(tt_read<tt_doc<tt_flat>, skip>(text), tt_read<tt_doc<tt_std>, skip>(text));
  CHECK(tt_read<tt_doc<tt_flat>, skip>(text).contains(R"("offers":{"a":{"name":"x","price":0}})"));
}

TEST_CASE("toml table: comments")
{
  constexpr std::string_view text  = "# version\nversion = 1\n\n# numbers\n[numbers] # trailing\n"
                                     "# one\n1 = 2\n\n# offers\n[offers.a]\nname = 'x'\n";
  const auto                 round = [&]<typename Doc>(std::type_identity<Doc>) {
    toml::deserializer de{text, std::cw<toml::read_options{.comments = true}>};
    const auto         read = de.load_commented<Doc>();
    std::string        out;
    toml::serializer{out, std::cw<toml::options{.comments = true}>}.dump(read.value, read.comments);
    CHECK_EQ(serde::comment(read.comments.numbers).leading.back(), "numbers");
    CHECK_EQ(serde::comment(read.comments.numbers).trailing, "trailing");
    return out;
  };
  CHECK_EQ(
      round(std::type_identity<tt_doc<tt_flat>>{}), round(std::type_identity<tt_doc<tt_std>>{}));
}

TEST_CASE("toml table: as the root")
{
  const tt_flat<std::string, tt_offer> value{
      {"a", {"x", 1}}
  };
  const auto text = tt_dump(value);
  CHECK_EQ(text, tt_dump(value.to_map()));
  CHECK(toml::deserializer{text}.load<tt_flat<std::string, tt_offer>>() == value);
}

struct tt_text
{
  int x = 0;
};

struct tt_library
{
  using key_type = std::string;

  std::map<std::string, int> entries;

  int& operator[](std::string const& key)
  {
    return entries[key];
  }
};

template <> inline constexpr bool reflex::serde::is_single_value<tt_library>                = true;
template <> inline constexpr bool reflex::serde::toml::is_table<tt_library>                 = true;
template <> inline constexpr bool reflex::serde::toml::detail::is_library_table<tt_library> = true;

template <typename Ser> auto tag_invoke(tag_t<serde::serialize>, Ser& ser, tt_text const& value)
{
  return serde::serialize(ser, std::to_string(value.x));
}

template <typename Ser> auto tag_invoke(tag_t<serde::serialize>, Ser& ser, tt_library const& value)
{
  return serde::serialize(ser, static_cast<int>(value.entries.size()));
}

template <typename Key, typename Value> struct tt_wrong
{
  using key_type = Key;

  std::map<Key, Value> entries;

  Value& operator[](Key const& key)
  {
    return entries[key];
  }
};

template <typename Key, typename Value>
inline constexpr bool reflex::serde::is_single_value<tt_wrong<Key, Value>> = true;

template <typename Key, typename Value>
inline constexpr bool reflex::serde::toml::is_table<tt_wrong<Key, Value>> = true;

template <typename Ser, typename Key, typename Value>
auto tag_invoke(tag_t<serde::serialize>, Ser& ser, tt_wrong<Key, Value> const&)
{
  return serde::serialize(ser, std::string{"text"});
}

template <typename T> struct tt_places
{
  int                      first = 0;
  T                        member;
  std::vector<T>           list;
  std::map<std::string, T> map;
  std::optional<T>         maybe;
  int                      last = 0;
};

struct tt_one_line
{
  [[= serde::inline_table]] tt_library                             one;
  [[= serde::inline_table]] std::vector<tt_library>                list;
  [[= serde::inline_table]] std::optional<std::vector<tt_library>> maybe;
};

struct tt_number
{
  int x = 0;
};

template <typename Ser> auto tag_invoke(tag_t<serde::serialize>, Ser& ser, tt_number const& value)
{
  return serde::serialize(ser, value.x);
}

TEST_CASE("toml table: an overload that writes a value below a header throws")
{
  using wrong            = tt_wrong<std::string, int>;
  constexpr auto refused = [](auto const& value, char const* key) {
    const std::string message = std::string{"on the line of the header of '"} + key + "'";
    CHECK_THROWS_WITH_AS(
        (void)tt_dump(value), doctest::Contains(message.c_str()), std::runtime_error);
  };
  refused(
      std::map<std::string, wrong>{
          {"k", {}}
  },
      "k");
  refused(
      std::map<std::string, std::vector<wrong>>{
          {"k", {{}}}
  },
      "k");
  refused(
      std::map<std::string, std::map<std::string, wrong>>{
          {"k", {{"l", {}}}}
  },
      "k.l");
  refused(
      std::map<std::string, std::optional<wrong>>{
          {"k", wrong{}}
  },
      "k");
  refused(tt_places<wrong>{}, "member");
  refused(tt_places<tt_text>{}, "member");
  refused(tt_places<tt_number>{}, "member");
  CHECK_THROWS_WITH_AS(
      (void)tt_dump(tt_places<tt_number>{}), doctest::Contains("overload of tt_number wrote"),
      std::runtime_error);
  refused(
      std::map<std::string, std::vector<tt_text>>{
          {"k", {{}}}
  },
      "k");

  std::string      out;
  toml::serializer commented{out, std::cw<toml::options{.comments = true}>};
  CHECK_THROWS_AS(
      commented.dump(tt_places<tt_text>{}, serde::comments_of<tt_places<tt_text>>{}),
      std::runtime_error);
}

struct tt_direct
{
  int x = 0;
};

template <typename OutputIt, toml::options Opts>
OutputIt tag_invoke(
    tag_t<serde::serialize>,
    toml::serializer<OutputIt, Opts>& ser,
    tt_direct const&                  value)
{
  return ser.out() = std::format_to(ser.out(), "{}", value.x);
}

struct tt_default
{
  int x = 0;
};

template <typename OutputIt, toml::options Opts>
OutputIt tag_invoke(
    tag_default_t<serde::serialize>,
    toml::serializer<OutputIt, Opts>& ser,
    tt_default const&                 value)
{
  return serde::serialize(ser, value.x);
}

TEST_CASE("toml table: a value written through out() to a string throws below a header")
{
  const doctest::Contains message{"overload of tt_direct wrote"};
  CHECK_THROWS_WITH_AS((void)tt_dump(tt_places<tt_direct>{}), message, std::runtime_error);
  CHECK_THROWS_WITH_AS(
      (void)tt_dump(
          std::map<std::string, std::vector<tt_direct>>{
              {"k", {{}}}
  }),
      message, std::runtime_error);

  std::string text;
  auto        inserter = std::back_inserter(text);
  CHECK_THROWS_WITH_AS(
      toml::serializer<decltype(inserter)>{inserter}.dump(tt_places<tt_direct>{}), message,
      std::runtime_error);
}

TEST_CASE("toml table: a value written below a header to a stream throws")
{
  std::ostringstream out;
  CHECK_THROWS_AS(toml::serializer{out}.dump(tt_places<tt_number>{}), std::runtime_error);
  CHECK_THROWS_AS(toml::serializer{out}.dump(tt_places<tt_default>{}), std::runtime_error);
  CHECK_THROWS_AS((void)tt_dump(tt_places<tt_default>{}), std::runtime_error);
}

TEST_CASE("toml table: an overload in place of the one of a library makes a value")
{
  const tt_library two{
      {{"a", 1}, {"b", 2}}
  };
  const tt_places<tt_library> value{
      1, two, {two, {}},
        {{"k", two}},
        two, 2
  };
  CHECK_EQ(
      tt_dump(value), "first = 1\nmember = 2\nlist = [2, 0]\nmaybe = 2\nlast = 2\n[map]\nk = 2");
  CHECK_EQ(
      tt_dump(
          tt_one_line{
              two, {two, {}},
               {{two}}
  }),
      "one = 2\nlist = [2, 0]\nmaybe = [2]");
}

enum class tt_way
{
  pair,
  raw,
  comment,
  nothing,
};

template <tt_way Way> struct tt_lines
{
  int x = 0;

  bool operator==(tt_lines const&) const = default;
};

template <typename OutputIt, toml::options Opts, tt_way Way>
OutputIt tag_invoke(
    tag_t<serde::serialize>,
    toml::serializer<OutputIt, Opts>& ser,
    tt_lines<Way> const&              value)
{
  if constexpr(Way == tt_way::pair)
  {
    ser.write_runtime_pair("x", value.x);
  }
  else if constexpr(Way == tt_way::raw)
  {
    ser.write_raw("\nx = " + std::to_string(value.x));
  }
  else if constexpr(Way == tt_way::comment)
  {
    ser.write_char(' ');
    ser.write_raw("# note\nx = " + std::to_string(value.x));
  }
  return ser.out();
}

TEST_CASE_TEMPLATE(
    "toml table: an overload that writes its own lines, or none",
    T,
    tt_lines<tt_way::pair>,
    tt_lines<tt_way::raw>,
    tt_lines<tt_way::comment>,
    tt_lines<tt_way::nothing>)
{
  const bool        nothing = std::same_as<T, tt_lines<tt_way::nothing>>;
  const std::string body    = nothing                                    ? ""
                            : std::same_as<T, tt_lines<tt_way::comment>> ? " # note\nx = 7"
                                                                         : "\nx = 7";
  const T           seven{nothing ? 0 : 7};
  CHECK_EQ(
      tt_dump(
          tt_places<T>{
              1, seven, {seven, seven},
                {{"k", seven}},
                seven, 2
  }),
      "first = 1\nlast = 2\n[member]"
          + body
          + "\n[map]\n[map.k]"
          + body
          + "\n[maybe]"
          + body
          + "\n[[list]]"
          + body
          + "\n[[list]]"
          + body);
  const std::map<std::string, std::vector<T>> lists{
      {"k", {seven}}
  };
  CHECK_EQ(tt_dump(lists), "[[k]]" + body);
  CHECK(
      toml::deserializer{tt_dump(lists)}.template load<std::map<std::string, std::vector<T>>>()
      == lists);
}

struct tt_arrays
{
  std::array<tt_offer, 2>                two;
  std::array<tt_offer, 0>                none;
  std::optional<std::array<tt_offer, 1>> maybe;
  int                                    last = 0;

  bool operator==(tt_arrays const&) const = default;
};

TEST_CASE("toml table: a std::array of tables")
{
  const tt_arrays value{{{{"x", 1}, {"y", 2}}}, {}, std::array<tt_offer, 1>{{{"z", 3}}}, 4};
  const auto      text = tt_dump(value);
  CHECK_EQ(
      text, "last = 4\n[[two]]\nname = \"x\"\nprice = 1\n[[two]]\nname = \"y\"\nprice = 2\n"
            "[[maybe]]\nname = \"z\"\nprice = 3");
  CHECK(toml::deserializer{text}.load<tt_arrays>() == value);
  const tt_arrays absent{};
  CHECK(toml::deserializer{tt_dump(absent)}.load<tt_arrays>() == absent);
}

struct tt_optional_list
{
  std::optional<std::vector<tt_offer>> list;
  int                                  last = 0;

  bool operator==(tt_optional_list const&) const = default;
};

TEST_CASE("toml table: an optional list of tables")
{
  const tt_optional_list value{
      std::vector<tt_offer>{{"x", 1}, {"y", 2}},
      3
  };
  const auto text = tt_dump(value);
  CHECK_EQ(text, "last = 3\n[[list]]\nname = \"x\"\nprice = 1\n[[list]]\nname = \"y\"\nprice = 2");
  CHECK(toml::deserializer{text}.load<tt_optional_list>() == value);
  CHECK(toml::deserializer{"last = 3\n"}.load<tt_optional_list>() == tt_optional_list{{}, 3});
  const tt_optional_list empty{std::vector<tt_offer>{}, 3};
  CHECK_EQ(tt_dump(empty), "list = []\nlast = 3");
  CHECK(toml::deserializer{tt_dump(empty)}.load<tt_optional_list>() == empty);
  CHECK_EQ(tt_dump(tt_optional_list{std::nullopt, 3}), "last = 3");

  std::string      commented;
  toml::serializer ser{commented, std::cw<toml::options{.comments = true}>};
  auto             comments             = serde::comments_of<tt_optional_list>{};
  serde::comment(comments.list).leading = {"list"};
  ser.dump(empty, comments);
  CHECK_EQ(commented, "# list\nlist = []\nlast = 3\n");
  CHECK_THROWS_AS(
      (void)toml::deserializer{"[[maybe]]\na = [1]\n"}.load<tt_doc<tt_std>>(), std::runtime_error);
}

TEST_CASE("toml table: an entry of a map whose list of tables is empty keeps its key")
{
  using offers     = std::vector<tt_offer>;
  using map        = std::map<std::string, offers>;
  const auto round = []<typename T>(T const& value, std::string const& expected) {
    const auto text = tt_dump(value);
    CHECK_EQ(text, expected);
    CHECK(toml::deserializer{text}.template load<T>() == value);
  };
  round(
      map{
          {"n", {}}
  },
      "n = []");
  round(
      map{
          {"a",   {{"x", 1}}},
          {"n",   {}        },
          {"o p", {}        }
  },
      "n = []\n\"o p\" = []\n[[a]]\nname = \"x\"\nprice = 1");
  round(
      std::map<std::string, map>{
          {"m", {{"a", {{"x", 1}}}, {"n", {}}}},
          {"q", {}                            }
  },
      "[m]\nn = []\n[[m.a]]\nname = \"x\"\nprice = 1\n[q]");
  round(
      std::map<std::string, std::vector<map>>{
          {"l", {{{"n", {}}}, {}}},
          {"r", {}               }
  },
      "r = []\n[[l]]\nn = []\n[[l]]");
  round(
      std::map<std::string, std::optional<offers>>{
          {"a", offers{{"x", 1}}},
          {"n", offers{}        }
  },
      "n = []\n[[a]]\nname = \"x\"\nprice = 1");
  CHECK_EQ(
      tt_dump(
          std::map<std::string, std::optional<offers>>{
              {"n", std::nullopt}
  }),
      "");
  CHECK_EQ(
      tt_dump(
          tt_flat<std::string, offers>{
              {"n", {}        },
              {"a", {{"x", 1}}}
  }),
      tt_dump(map{{"n", {}}, {"a", {{"x", 1}}}}));
  tt_doc<tt_std>  standard;
  tt_doc<tt_flat> flat;
  standard.arrays["s"] = {};
  flat.arrays["s"]     = {};
  round(standard, tt_dump(flat));
}
