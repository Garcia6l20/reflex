#include <doctest/doctest.h>

import reflex.serde.bson;
import reflex.serde.json;
import reflex.serde.toml;
import reflex.serde.yaml;

import std;

using namespace reflex;
using namespace reflex::serde;

enum class mk_plain
{
  red,
  green,
  yes,
};

enum class[[= derive(Format, Parse)]] mk_annotated
{
  red,
  green,
};

enum class[[= derive(Format)]] mk_format_only
{
  red,
  green,
};

enum class[[= derive(Format, Parse, EnumFlags)]] mk_flags
{
  a = 1,
  b = 2,
};

enum class mk_alias
{
  first = 1,
  again = 1,
};

enum class mk_as_number
{
  low  = 1,
  high = 2,
};

enum class[[= derive(Format, Parse)]] mk_swapped
{
  a,
  b,
};

template <typename Ser>
concept mk_text_serializer_c =
    std::same_as<Ser, json::serializer<std::back_insert_iterator<std::string>>>
    or std::same_as<Ser, yaml::serializer<std::back_insert_iterator<std::string>>>;

template <mk_text_serializer_c Ser>
auto tag_invoke(tag_t<serde::serialize>, Ser& ser, mk_as_number const& value)
{
  return serde::serialize(ser, std::to_underlying(value));
}

template <typename OutputIt, json::options Opts>
OutputIt tag_invoke(
    tag_t<serde::serialize>,
    json::serializer<OutputIt, Opts>& ser,
    mk_swapped const&                 value)
{
  return serde::serialize(ser, std::string{value == mk_swapped::a ? "b" : "a"});
}

template <typename OutputIt, yaml::options Opts>
OutputIt tag_invoke(
    tag_t<serde::serialize>,
    yaml::serializer<OutputIt, Opts>& ser,
    mk_swapped const&                 value)
{
  return serde::serialize(ser, std::string{value == mk_swapped::a ? "b" : "a"});
}

enum class mk_shifted
{
  a,
  b,
};

template <> struct std::formatter<mk_shifted, char> : std::formatter<std::string_view, char>
{
  auto format(mk_shifted value, auto& ctx) const
  {
    return std::formatter<std::string_view, char>::format(value == mk_shifted::a ? "b" : "a", ctx);
  }
};

class mk_name
{
  std::string text_;

public:
  mk_name() = default;
  explicit mk_name(std::string_view from) : text_{from}
  {}

  std::string const& text() const
  {
    return text_;
  }
  auto operator<=>(mk_name const&) const = default;
};

template <> struct reflex::serde::map_key<mk_name>
{
  static std::string_view to_text(mk_name const& key)
  {
    return key.text();
  }
  static mk_name from_text(std::string_view text)
  {
    return mk_name{text};
  }
};

struct mk_tile
{
  int x = 0;
  int y = 0;

  auto operator<=>(mk_tile const&) const = default;
};

template <> struct reflex::serde::map_key<mk_tile>
{
  static std::string to_text(mk_tile const& key)
  {
    return std::format("{}.{}", key.x, key.y);
  }
  static mk_tile from_text(std::string_view text)
  {
    mk_tile    key;
    const auto last  = text.data() + text.size();
    const auto first = std::from_chars(text.data(), last, key.x);
    if(first.ec != std::errc{} or first.ptr == last or *first.ptr != '.')
    {
      throw std::invalid_argument("a tile is x.y");
    }
    std::from_chars(first.ptr + 1, last, key.y);
    return key;
  }
};

enum class mk_hooked
{
  low,
  high,
};

template <typename Ser> auto tag_invoke(tag_t<serde::serialize>, Ser& ser, mk_hooked const& value)
{
  return serde::serialize(ser, std::to_underlying(value));
}

template <> struct reflex::serde::map_key<mk_hooked>
{
  static std::string to_text(mk_hooked key)
  {
    return key == mk_hooked::low ? "high" : "low";
  }
  static std::optional<mk_hooked> from_text(std::string_view text)
  {
    if(text == "high")
    {
      return mk_hooked::low;
    }
    if(text == "low")
    {
      return mk_hooked::high;
    }
    return std::nullopt;
  }
};

struct mk_folded
{
  std::string text;

  operator std::string_view() const
  {
    return "not the key";
  }
  auto operator<=>(mk_folded const&) const = default;
};

template <> struct reflex::serde::map_key<mk_folded>
{
  static std::string to_text(mk_folded const& key)
  {
    return key.text;
  }
  static mk_folded from_text(std::string_view text)
  {
    mk_folded key;
    for(char c : text)
    {
      key.text += c >= 'A' and c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    }
    return key;
  }
};

struct mk_label
{
  std::string text;

  mk_label() = default;
  explicit mk_label(std::string_view from) : text{from}
  {}

  operator std::string_view() const
  {
    return text;
  }
  auto operator<=>(mk_label const&) const = default;
};

class mk_short
{
  std::string long_;

public:
  mk_short() = default;
  explicit mk_short(std::string_view from) : long_{from}
  {}

  std::string const& full() const
  {
    return long_;
  }
  operator std::string_view() const
  {
    return std::string_view{long_}.substr(long_.find(':') + 1);
  }
  auto operator<=>(mk_short const&) const = default;
};

template <mk_text_serializer_c Ser>
auto tag_invoke(tag_t<serde::serialize>, Ser& ser, mk_short const& value)
{
  return serde::serialize(ser, value.full());
}

class mk_base
{
  std::string text_;

public:
  mk_base() = default;
  explicit mk_base(std::string_view from) : text_{from}
  {}

  operator std::string_view() const
  {
    return text_;
  }
  auto operator<=>(mk_base const&) const = default;
};

struct mk_derived : mk_base
{
  using mk_base::mk_base;
};

template <mk_text_serializer_c Ser>
auto tag_invoke(tag_t<serde::serialize>, Ser& ser, mk_base const&)
{
  return serde::serialize(ser, 1);
}

struct mk_from_text_only
{
  std::string text;

  explicit mk_from_text_only(std::string_view from) : text{from}
  {}

  auto operator<=>(mk_from_text_only const&) const = default;
};

struct[[= derive(Format)]] mk_written_only
{
  int id = 0;

  auto operator<=>(mk_written_only const&) const = default;
};

template <typename Map> struct mk_doc
{
  Map m;
  int after = 0;

  bool operator==(mk_doc const&) const = default;
};

struct mk_cell
{
  int         x = 0;
  std::string s;

  bool operator==(mk_cell const&) const = default;
};

template <typename T> static std::string mk_json(T const& value)
{
  std::string out;
  json::serializer{out}.dump(value);
  return out;
}

template <typename T> static std::string mk_yaml(T const& value)
{
  std::string out;
  yaml::serializer{out}.dump(value);
  return out;
}

template <typename T> static std::string mk_toml(T const& value)
{
  std::string out;
  toml::serializer{out}.dump(value);
  return out;
}

template <typename T> static std::vector<std::byte> mk_bson(T const& value)
{
  std::vector<std::byte> out;
  bson::serializer       ser{std::back_inserter(out)};
  ser.dump(value);
  return out;
}

template <typename T> static T mk_from_json(std::string_view text)
{
  return json::deserializer{text}.template load<T>();
}

template <typename T> static T mk_from_yaml(std::string_view text)
{
  return yaml::deserializer{text}.template load<T>();
}

template <typename T> static T mk_from_toml(std::string_view text)
{
  return toml::deserializer{text}.template load<T>();
}

template <typename T> static T mk_from_bson(std::vector<std::byte> const& data)
{
  return bson::deserializer{data.begin(), data.end()}.template load<T>();
}

template <typename Map> static void mk_round_trip(Map const& map)
{
  CHECK_EQ(mk_from_json<Map>(mk_json(map)), map);
  CHECK_EQ(mk_from_yaml<Map>(mk_yaml(map)), map);
  CHECK_EQ(mk_from_toml<Map>(mk_toml(map)), map);
  CHECK_EQ(mk_from_bson<Map>(mk_bson(map)), map);

  const mk_doc<Map> doc{map, 7};
  CHECK(mk_from_json<mk_doc<Map>>(mk_json(doc)) == doc);
  CHECK(mk_from_yaml<mk_doc<Map>>(mk_yaml(doc)) == doc);
  CHECK(mk_from_toml<mk_doc<Map>>(mk_toml(doc)) == doc);
  CHECK(mk_from_bson<mk_doc<Map>>(mk_bson(doc)) == doc);
}

template <typename Key>
static void mk_rejects_yaml(std::string const& key, std::string const& message)
{
  CAPTURE(key);
  CHECK_THROWS_WITH_AS(
      (void)(mk_from_yaml<std::map<Key, int>>("\"" + key + "\": 1\n")),
      doctest::Contains(message.c_str()), std::runtime_error);
}

template <typename Key>
static void mk_rejects_strict(std::string const& key, std::string const& message)
{
  using map_type = std::map<Key, int>;
  CAPTURE(key);
  CHECK_THROWS_WITH_AS(
      (void)mk_from_json<map_type>("{\"" + key + "\":1}"), message.c_str(), std::runtime_error);
  CHECK_THROWS_WITH_AS(
      (void)mk_from_toml<map_type>("\"" + key + "\" = 1\n"), doctest::Contains(message.c_str()),
      std::runtime_error);
  CHECK_THROWS_WITH_AS(
      (void)mk_from_bson<map_type>(mk_bson(
          std::map<std::string, int>{
              {key, 1}
  })),
      message.c_str(), std::runtime_error);
}

template <typename Key> static void mk_rejects(std::string const& key, std::string const& message)
{
  mk_rejects_yaml<Key>(key, message);
  mk_rejects_strict<Key>(key, message);
}

TEST_CASE_TEMPLATE(
    "map keys: integers of each width and sign, with their limits",
    T,
    signed char,
    unsigned char,
    short,
    unsigned short,
    int,
    unsigned,
    long,
    unsigned long,
    long long,
    unsigned long long)
{
  constexpr T low  = std::numeric_limits<T>::min();
  constexpr T high = std::numeric_limits<T>::max();
  mk_round_trip(
      std::map<T, int>{
          {low,   1},
          {T{42}, 2},
          {high,  3}
  });

  CHECK_EQ(
      mk_json(
          std::map<T, int>{
              {high, 1}
  }),
      "{\"" + std::to_string(high) + "\":1}");
  const std::string type{display_string_of(dealias(^^T))};
  const std::string above = std::to_string(high) + "0";
  mk_rejects<T>(above, "Key '" + above + "' is out of range for " + type);
  if constexpr(std::is_unsigned_v<T>)
  {
    mk_rejects_strict<T>("-1", "Key '-1' is out of range for " + type);
    mk_rejects_yaml<T>("-1", "Key '-1' is out of range for " + type);
  }
}

TEST_CASE("map keys: the text in each format")
{
  const std::map<int, int> ints{
      {-5, 2},
      {10, 3}
  };
  CHECK_EQ(mk_json(ints), R"({"-5":2,"10":3})");
  CHECK_EQ(mk_yaml(ints), "-5: 2\n10: 3");
  CHECK_EQ(mk_toml(ints), "-5 = 2\n10 = 3");
  CHECK_EQ(
      mk_bson(ints), mk_bson(
                         std::map<std::string, int>{
                             {"-5", 2},
                             {"10", 3}
  }));

  std::string pretty;
  json::serializer{pretty, std::cw<json::options{.indent = 2}>}.dump(ints);
  CHECK_EQ(pretty, "{\n  \"-5\": 2,\n  \"10\": 3\n}");

  CHECK_EQ(mk_json(std::pair{1, 2}), R"({"1":2})");
}

TEST_CASE("map keys: bool and char")
{
  const std::map<bool, int> bools{
      {false, 1},
      {true,  2}
  };
  CHECK_EQ(mk_json(bools), R"({"false":1,"true":2})");
  CHECK_EQ(mk_yaml(bools), "false: 1\ntrue: 2");
  CHECK_EQ(mk_toml(bools), "false = 1\ntrue = 2");
  mk_round_trip(bools);
  mk_rejects<bool>("1", "Key '1' is no bool");
  mk_rejects<bool>("True", "Key 'True' is no bool");

  const std::map<char, int> chars{
      {'1', 1},
      {'a', 2}
  };
  CHECK_EQ(mk_json(chars), R"({"1":1,"a":2})");
  CHECK_EQ(mk_yaml(chars), "'1': 1\na: 2");
  mk_round_trip(chars);
  mk_rejects<char>("ab", "Key 'ab' is no char");
}

TEST_CASE("map keys: enums")
{
  const std::map<mk_plain, int> plain{
      {mk_plain::green, 1},
      {mk_plain::yes,   2}
  };
  CHECK_EQ(mk_json(plain), R"({"green":1,"yes":2})");
  CHECK_EQ(mk_yaml(plain), "green: 1\n'yes': 2");
  CHECK_EQ(mk_toml(plain), "green = 1\nyes = 2");
  CHECK_EQ(
      mk_bson(plain), mk_bson(
                          std::map<std::string, int>{
                              {"green", 1},
                              {"yes",   2}
  }));
  mk_round_trip(plain);
  mk_rejects<mk_plain>("blue", "Key 'blue' is no mk_plain");
  mk_rejects<mk_plain>("1", "Key '1' is no mk_plain");
  mk_rejects<mk_plain>("", "Key '' is no mk_plain");

  const std::map<mk_annotated, int> annotated{
      {mk_annotated::red,   1},
      {mk_annotated::green, 2}
  };
  CHECK_EQ(mk_json(annotated), R"({"red":1,"green":2})");
  mk_round_trip(annotated);
  mk_rejects<mk_annotated>("blue", "Key 'blue' is no mk_annotated");

  mk_round_trip(
      std::map<mk_format_only, int>{
          {mk_format_only::green, 2}
  });
  mk_rejects<mk_format_only>("blue", "Key 'blue' is no mk_format_only");

  const std::map<mk_flags, int> flags{
      {mk_flags::a,               1},
      {mk_flags::a | mk_flags::b, 2}
  };
  CHECK_EQ(mk_json(flags), R"({"a":1,"a|b":2})");
  mk_round_trip(flags);
}

TEST_CASE("map keys: an enum whose formatter gives one enumerator the name of another")
{
  const std::map<mk_shifted, int> map{
      {mk_shifted::a, 1},
      {mk_shifted::b, 2}
  };
  CHECK_EQ(mk_json(map), R"({"b":1,"a":2})");
  mk_round_trip(map);
}

TEST_CASE("map keys: an enum value without a name throws")
{
  const std::map<mk_plain, int> map{
      {static_cast<mk_plain>(9), 1}
  };
  const char* message = "A map key of type mk_plain has the value 9, which has no name";
  CHECK_THROWS_WITH_AS((void)mk_json(map), message, std::runtime_error);
  CHECK_THROWS_WITH_AS((void)mk_yaml(map), message, std::runtime_error);
  CHECK_THROWS_WITH_AS((void)mk_toml(map), message, std::runtime_error);
  CHECK_THROWS_WITH_AS((void)mk_bson(map), message, std::runtime_error);
}

TEST_CASE("map keys: unordered and nested maps")
{
  mk_round_trip(
      std::unordered_map<int, int>{
          {1,  2},
          {-3, 4}
  });
  mk_round_trip(
      std::map<int, std::map<mk_plain, std::map<bool, int>>>{
          {1, {{mk_plain::red, {{true, 1}}}}              },
          {2, {{mk_plain::green, {{false, 2}, {true, 3}}}}}
  });
  mk_round_trip(
      std::map<int, mk_cell>{
          {1, {1, "a"}},
          {2, {2, "b"}}
  });
  mk_round_trip(
      std::map<int, std::vector<int>>{
          {1, {1, 2}},
          {2, {3}   }
  });
  mk_round_trip(
      std::map<int, std::vector<mk_cell>>{
          {1, {{1, "a"}, {2, "b"}}}
  });
  mk_round_trip(std::map<int, int>{});
}

TEST_CASE("map keys: TOML tables and dotted keys come back to an entry")
{
  using map_type = std::map<int, std::map<int, int>>;
  CHECK_EQ(
      mk_from_toml<map_type>("1.2 = 3\n1.4 = 5\n"), map_type{
                                                        {1, {{2, 3}, {4, 5}}}
  });

  using deep = std::map<int, std::map<int, std::map<int, int>>>;
  CHECK_EQ(
      mk_from_toml<deep>("[1.2]\n3 = 4\n[1.5]\n6 = 7\n"), deep{
                                                              {1, {{2, {{3, 4}}}, {5, {{6, 7}}}}}
  });
}

TEST_CASE("map keys: a key is only the text it is written as")
{
  for(const std::string key : {"x", "", " 1", "1 ", "1.0", "1e2", "0x", "1_000"})
  {
    mk_rejects<int>(key, "Key '" + key + "' is no int");
  }
  for(const std::string key : {"+1", "0x1", "0o17", "-0x1"})
  {
    mk_rejects_strict<int>(key, "Key '" + key + "' is no int");
  }
  mk_rejects_strict<int>("01", "Key '01' of type int is written 1");
  mk_rejects_strict<int>("-0", "Key '-0' of type int is written 0");
  mk_rejects<mk_flags>("b|a", "Key 'b|a' of type mk_flags is written a|b");
  mk_rejects<mk_alias>("again", "Key 'again' of type mk_alias is written first");
  mk_round_trip(
      std::map<mk_alias, int>{
          {mk_alias::first, 1}
  });
}

TEST_CASE("map keys: YAML takes the spellings of an integer value")
{
  const std::map<int, int> map{
      {64,  1},
      {15,  2},
      {1,   3},
      {-16, 4},
      {7,   5},
      {0,   6}
  };
  constexpr std::string_view block = "0x40: 1\n0o17: 2\n+1: 3\n-0x10: 4\n\"007\": 5\n-0: 6\n";
  CHECK_EQ(mk_from_yaml<std::map<int, int>>(block), map);
  CHECK_EQ(
      mk_from_yaml<std::map<int, int>>("{0x40: 1, 0o17: 2, +1: 3, -0x10: 4, 007: 5, -0: 6}\n"),
      map);
  for(const std::string key : {"0x40", "0o17", "+1", "-0x10", "007", "-0"})
  {
    CAPTURE(key);
    CHECK_EQ(
        mk_from_yaml<std::map<int, int>>(key + ": 1\n").begin()->first,
        mk_from_yaml<int>(key + "\n"));
  }
  CHECK_EQ(
      mk_yaml(
          std::map<int, int>{
              {0x40, 1}
  }),
      "64: 1");
  mk_rejects_yaml<signed char>("0x80", "Key '0x80' is out of range for signed char");
  mk_rejects_yaml<unsigned>("-0x1", "Key '-0x1' is no unsigned int");
  CHECK_EQ(
      mk_from_yaml<std::map<std::string, int>>("0x40: 1\n"), std::map<std::string, int>{
                                                                 {"0x40", 1}
  });
}

TEST_CASE("map keys: two keys with one value")
{
  using map_type = std::map<int, int>;
  SUBCASE("the same text")
  {
    CHECK_THROWS_WITH_AS(
        (void)mk_from_json<map_type>(R"({"1":1,"2":2,"1":3})"), "Key '1' is in the map twice",
        std::runtime_error);
    CHECK_THROWS_WITH_AS(
        (void)mk_from_yaml<map_type>("1: 1\n1: 2\n"),
        doctest::Contains("Key '1' is in the map twice"), std::runtime_error);
    CHECK_THROWS_WITH_AS(
        (void)mk_from_yaml<map_type>("{1: 1, 1: 2}\n"),
        doctest::Contains("Key '1' is in the map twice"), std::runtime_error);
    CHECK_THROWS_AS((void)mk_from_toml<map_type>("1 = 1\n1 = 2\n"), std::runtime_error);
    CHECK_THROWS_AS(
        (void)mk_from_toml<mk_doc<map_type>>("m = { 1 = 1, 1 = 2 }\n"), std::runtime_error);
    const auto twice = mk_bson(
        std::multimap<std::string, int>{
            {"1", 1},
            {"1", 2}
    });
    CHECK_THROWS_WITH_AS(
        (void)mk_from_bson<map_type>(twice), "Key '1' is in the map twice", std::runtime_error);
  }
  SUBCASE("two texts")
  {
    CHECK_THROWS_AS((void)mk_from_json<map_type>(R"({"1":1,"01":2})"), std::runtime_error);
    CHECK_THROWS_WITH_AS(
        (void)mk_from_yaml<map_type>("64: 1\n0x40: 2\n"), "Key '0x40' is in the map twice",
        std::runtime_error);
    CHECK_THROWS_WITH_AS(
        (void)mk_from_yaml<map_type>("{+1: 1, 1: 2}\n"), "Key '1' is in the map twice",
        std::runtime_error);
    CHECK_THROWS_AS((void)mk_from_toml<map_type>("1 = 1\n01 = 2\n"), std::runtime_error);
  }
  SUBCASE("text keys overwrite, as they did")
  {
    using text_map = std::map<std::string, int>;
    CHECK_EQ(
        mk_from_json<text_map>(R"({"1":1,"1":2})"), text_map{
                                                        {"1", 2}
    });
  }
}

TEST_CASE("map keys: value types and Extended JSON")
{
  constexpr std::string_view text = R"({"1":{"-2":[3]}})";
  CHECK_EQ(mk_json(mk_from_json<json::value>(text)), text);

  using map_type = std::map<int, bson::value>;
  const map_type map{
      {1, bson::value{bson::datetime{5}}},
      {2, bson::value{7}                }
  };
  CHECK_EQ(mk_json(map), R"({"1":{"$date":{"$numberLong":"5"}},"2":7})");
  mk_round_trip(map);
}

TEST_CASE("map keys: a const map reports text that names no key as a miss")
{
  const std::map<int, int> map{
      {1, 2}
  };
  int        seen = 0;
  const auto note = [&](int const& v) { seen = v; };
  serde::object_visit_flat("x", map, note);
  serde::object_visit_flat("3", map, note);
  CHECK_EQ(seen, 0);
  serde::object_visit_flat("1", map, note);
  CHECK_EQ(seen, 2);
}

TEST_CASE("map keys: text that can only be written")
{
  using text_map = std::map<std::string, int>;
  const text_map read{
      {"a",  1},
      {"bc", 2}
  };
  const auto check = [&](auto const& map) {
    CHECK_EQ(mk_json(map), R"({"a":1,"bc":2})");
    CHECK_EQ(mk_yaml(map), "a: 1\nbc: 2");
    CHECK_EQ(mk_toml(map), "a = 1\nbc = 2");
    CHECK_EQ(mk_bson(map), mk_bson(read));
  };
  check(
      std::map<char const*, int, std::less<std::string_view>>{
          {"a",  1},
          {"bc", 2}
  });
  check(
      std::map<std::array<char, 2>, int>{
          {{'a', '\0'}, 1},
          {{'b', 'c'},  2}
  });

  CHECK_EQ(mk_json(std::pair{"a", 1}), R"({"a":1})");
  CHECK_EQ(mk_yaml(std::pair{"a", 1}), "a: 1");
  CHECK_EQ(mk_toml(std::pair{"a", 1}), "a = 1");

  using serde::detail::unreadable_map_c;
  static_assert(unreadable_map_c<std::map<char const*, int>>);
  static_assert(unreadable_map_c<std::map<std::array<char, 2>, int>>);
}

TEST_CASE("map keys: a type with a serde::map_key")
{
  SUBCASE("a class")
  {
    const std::map<mk_name, int> map{
        {mk_name{""},      1},
        {mk_name{"1"},     2},
        {mk_name{"a: b"},  3},
        {mk_name{"true"},  4},
        {mk_name{"x\"\n"}, 5}
    };
    CHECK_EQ(mk_json(map), R"({"":1,"1":2,"a: b":3,"true":4,"x\"\n":5})");
    CHECK_EQ(mk_yaml(map), "'': 1\n'1': 2\n'a: b': 3\n'true': 4\n\"x\\\"\\n\": 5");
    mk_round_trip(map);
  }
  SUBCASE("an aggregate, in tables too")
  {
    const std::map<mk_tile, int> map{
        {{1, 2},  1},
        {{-3, 0}, 2}
    };
    CHECK_EQ(mk_json(map), R"({"-3.0":2,"1.2":1})");
    CHECK_EQ(mk_yaml(map), "'-3.0': 2\n'1.2': 1");
    CHECK_EQ(mk_toml(map), "\"-3.0\" = 2\n\"1.2\" = 1");
    CHECK_EQ(
        mk_bson(map), mk_bson(
                          std::map<std::string, int>{
                              {"-3.0", 2},
                              {"1.2",  1}
    }));
    mk_round_trip(map);
    mk_round_trip(
        std::map<mk_tile, std::map<mk_tile, mk_cell>>{
            {{1, 2}, {{{3, 4}, {1, "a"}}, {{5, 6}, {2, "b"}}}},
            {{7, 8}, {}                                      }
    });
    mk_round_trip(
        std::map<mk_tile, std::vector<mk_cell>>{
            {{1, 2}, {{1, "a"}, {2, "b"}}}
    });
    CHECK_EQ(
        mk_json(
            std::pair{
                mk_tile{1, 2},
                3
    }),
        R"({"1.2":3})");
    CHECK_EQ(
        mk_yaml(
            std::pair{
                mk_tile{1, 2},
                3
    }),
        "'1.2': 3");
    CHECK_EQ(
        mk_toml(
            std::pair{
                mk_tile{1, 2},
                3
    }),
        "\"1.2\" = 3");
  }
  SUBCASE("an enum with a serialize overload")
  {
    const std::map<mk_hooked, mk_hooked> map{
        {mk_hooked::low,  mk_hooked::low },
        {mk_hooked::high, mk_hooked::high}
    };
    CHECK_EQ(mk_json(map), R"({"high":0,"low":1})");
    mk_round_trip(
        std::map<mk_hooked, int>{
            {mk_hooked::low,  1},
            {mk_hooked::high, 2}
    });
  }
  SUBCASE("a type that converts to a std::string_view")
  {
    const std::map<mk_folded, int> map{
        {{"a"}, 1}
    };
    CHECK_EQ(mk_json(map), R"({"a":1})");
    mk_round_trip(map);
  }
}

TEST_CASE("map keys: std::filesystem::path")
{
  using path = std::filesystem::path;
  const std::map<path, int> map{
      {path{},                                1},
      {path{"a dir"} / "b.txt",               2},
      {path{"a//b/"},                         4},
      {path{u8"/\u00e9t\u00e9/\u65e5\u672c"}, 3}
  };
  CHECK_EQ(
      mk_json(map), "{\"\":1,\"a//b/\":4,\"a dir/b.txt\":2,\"/\u00e9t\u00e9/\u65e5\u672c\":3}");
  mk_round_trip(map);
}

TEST_CASE("map keys: text a serde::map_key does not take")
{
  SUBCASE("another spelling")
  {
    mk_rejects<mk_folded>("A", "Key 'A' of type mk_folded is written a");
    mk_rejects<mk_tile>("01.2", "Key '01.2' of type mk_tile is written 1.2");
    const std::map<mk_folded, int> map{
        {{"a"}, 1}
    };
    int        seen = 0;
    const auto note = [&](int const& v) { seen = v; };
    serde::object_visit_flat("A", map, note);
    CHECK_EQ(seen, 0);
    serde::object_visit_flat("a", map, note);
    CHECK_EQ(seen, 1);
  }
  SUBCASE("an empty optional")
  {
    mk_rejects<mk_hooked>("middle", "Key 'middle' is no mk_hooked");
    const std::map<mk_hooked, int> map{
        {mk_hooked::low, 1}
    };
    int        seen = 0;
    const auto note = [&](int const& v) { seen = v; };
    serde::object_visit_flat("middle", map, note);
    CHECK_EQ(seen, 0);
    serde::object_visit_flat("high", map, note);
    CHECK_EQ(seen, 1);
  }
  SUBCASE("an exception")
  {
    using map_type = std::map<mk_tile, int>;
    CHECK_THROWS_WITH_AS(
        (void)mk_from_json<map_type>(R"({"x":1})"), "a tile is x.y", std::invalid_argument);
    CHECK_THROWS_WITH_AS(
        (void)mk_from_yaml<map_type>("x: 1\n"), doctest::Contains("a tile is x.y"),
        std::invalid_argument);
    CHECK_THROWS_WITH_AS(
        (void)mk_from_toml<map_type>("x = 1\n"), doctest::Contains("a tile is x.y"),
        std::exception);
    CHECK_THROWS_WITH_AS(
        (void)mk_from_bson<map_type>(mk_bson(
            std::map<std::string, int>{
                {"x", 1}
    })),
        "a tile is x.y", std::invalid_argument);
  }
  SUBCASE("the same key twice")
  {
    using map_type      = std::map<mk_name, int>;
    const char* message = "Key 'a' is in the map twice";
    CHECK_THROWS_WITH_AS(
        (void)mk_from_json<map_type>(R"({"a":1,"a":2})"), message, std::runtime_error);
    CHECK_THROWS_WITH_AS(
        (void)mk_from_yaml<map_type>("a: 1\na: 2\n"), doctest::Contains(message),
        std::runtime_error);
    CHECK_THROWS_AS((void)mk_from_toml<map_type>("a = 1\na = 2\n"), std::runtime_error);
    CHECK_THROWS_WITH_AS(
        (void)mk_from_bson<map_type>(mk_bson(
            std::multimap<std::string, int>{
                {"a", 1},
                {"a", 2}
    })),
        message, std::runtime_error);
  }
}

TEST_CASE("map keys: a type that converts to a std::string_view is its text")
{
  const std::map<mk_label, int> map{
      {mk_label{"a"}, 1},
      {mk_label{"b"}, 2}
  };
  CHECK_EQ(mk_json(map), R"({"a":1,"b":2})");
  mk_round_trip(map);
}

TEST_CASE("map keys: an enum with a serialize overload is refused")
{
  using serde::detail::overridden_key_c;
  using json_ser = json::serializer<std::back_insert_iterator<std::string>>;
  using yaml_ser = yaml::serializer<std::back_insert_iterator<std::string>>;
  using toml_ser = toml::serializer<std::back_insert_iterator<std::string>>;
  static_assert(overridden_key_c<mk_as_number, json_ser>);
  static_assert(overridden_key_c<mk_as_number, yaml_ser>);
  static_assert(overridden_key_c<mk_swapped, json_ser>);
  static_assert(overridden_key_c<mk_swapped, yaml_ser>);
  static_assert(not overridden_key_c<mk_swapped, toml_ser>);
  static_assert(not overridden_key_c<mk_plain, json_ser>);
  static_assert(not overridden_key_c<mk_annotated, json_ser>);
  static_assert(not overridden_key_c<mk_annotated, yaml_ser>);
  static_assert(not overridden_key_c<mk_annotated, toml_ser>);
  static_assert(not overridden_key_c<mk_flags, json_ser>);
  static_assert(not overridden_key_c<mk_hooked, json_ser>);
}

TEST_CASE("map keys: a string class with a serialize overload is refused where it was asked")
{
  using serde::detail::overridden_text_c;
  using json_ser = json::serializer<std::back_insert_iterator<std::string>>;
  using yaml_ser = yaml::serializer<std::back_insert_iterator<std::string>>;
  using toml_ser = toml::serializer<std::back_insert_iterator<std::string>>;
  static_assert(overridden_text_c<mk_short, json_ser> and overridden_text_c<mk_short, yaml_ser>);
  static_assert(not overridden_text_c<mk_short, toml_ser>);
  static_assert(not overridden_text_c<mk_folded, json_ser>);
  static_assert(overridden_text_c<mk_base, json_ser> and overridden_text_c<mk_base, yaml_ser>);
  static_assert(not overridden_text_c<mk_derived, json_ser>);
  static_assert(not overridden_text_c<mk_derived, yaml_ser>);
  static_assert(not overridden_text_c<mk_label, json_ser>);
  static_assert(not overridden_text_c<std::string, json_ser>);
  static_assert(not overridden_text_c<std::string, yaml_ser>);
  static_assert(not overridden_text_c<std::string_view, json_ser>);
  static_assert(not overridden_text_c<std::pmr::string, json_ser>);
  static_assert(not overridden_text_c<heapless::string<8>, json_ser>);

  const std::map<mk_short, int> map{
      {mk_short{"a"}, 1}
  };
  mk_round_trip(
      std::map<mk_derived, int>{
          {mk_derived{"a"}, 1}
  });
  CHECK(mk_from_toml<std::map<mk_short, int>>(mk_toml(map)) == map);
  CHECK(mk_from_bson<std::map<mk_short, int>>(mk_bson(map)) == map);
}

TEST_CASE("map keys: refused types")
{
  using serde::detail::readable_key_c;
  static_assert(not readable_key_c<double>);
  static_assert(not readable_key_c<std::byte>);
  static_assert(not readable_key_c<wchar_t>);
  static_assert(not readable_key_c<std::optional<int>> and not readable_key_c<std::vector<int>>);
  static_assert(not readable_key_c<mk_written_only> and not readable_key_c<mk_cell>);
  static_assert(not readable_key_c<std::optional<std::string>>);
  static_assert(not readable_key_c<mk_from_text_only>);
  static_assert(readable_key_c<int> and readable_key_c<std::string>);
  static_assert(readable_key_c<mk_name> and readable_key_c<mk_tile> and readable_key_c<mk_label>);
  static_assert(not serde::object_visitable_c<std::map<double, int>>);
  static_assert(not serde::object_visitable_c<std::map<mk_from_text_only, int>>);
}
