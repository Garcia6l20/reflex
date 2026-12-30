#include <doctest/doctest.h>

import reflex.serde.bson;
import reflex.serde.csv;
import reflex.serde.json;
import reflex.serde.toml;
import reflex.serde.xml;
import reflex.serde.yaml;

import std;

using namespace reflex;
using namespace reflex::serde;

struct sq_unwritable
{
  void* address = nullptr;

  bool operator==(sq_unwritable const&) const = default;
};

template <typename Element> class sq_text
{
  std::string          text_;
  std::vector<Element> units_;

public:
  using value_type = Element;

  sq_text() = default;
  explicit sq_text(std::string_view text) : text_{text}, units_(text.size())
  {}

  auto begin() const
  {
    return units_.begin();
  }
  auto end() const
  {
    return units_.end();
  }
  std::size_t size() const
  {
    return units_.size();
  }
  bool empty() const
  {
    return units_.empty();
  }
  std::string const& text() const
  {
    return text_;
  }

  bool operator==(sq_text const& other) const
  {
    return text_ == other.text_;
  }
  auto operator<=>(sq_text const& other) const
  {
    return text_ <=> other.text_;
  }
};

struct sq_open
{
  using value_type = int;

  std::vector<int> units;

  auto begin() const
  {
    return units.begin();
  }
  auto end() const
  {
    return units.end();
  }
  std::size_t size() const
  {
    return units.size();
  }
  bool empty() const
  {
    return units.empty();
  }

  bool operator==(sq_open const&) const = default;
};

template <typename Element>
inline constexpr bool reflex::serde::is_single_value<sq_text<Element>> = true;

template <typename Element> struct reflex::serde::map_key<sq_text<Element>>
{
  static std::string to_text(sq_text<Element> const& key)
  {
    return key.text();
  }
  static sq_text<Element> from_text(std::string_view text)
  {
    return sq_text<Element>{text};
  }
};

template <> inline constexpr bool reflex::serde::is_single_value<sq_open> = true;

template <typename Ser, typename Element>
auto tag_invoke(tag_t<serde::serialize>, Ser& ser, sq_text<Element> const& value)
{
  return serde::serialize(ser, value.text());
}

template <typename De, typename Element>
sq_text<Element> tag_invoke(tag_t<serde::deserialize>, De& de, std::type_identity<sq_text<Element>>)
{
  return sq_text<Element>{de.template load<std::string>()};
}

template <typename Ser> auto tag_invoke(tag_t<serde::serialize>, Ser& ser, sq_open const& value)
{
  return serde::serialize(ser, static_cast<int>(value.units.size()));
}

template <typename De>
sq_open tag_invoke(tag_t<serde::deserialize>, De& de, std::type_identity<sq_open>)
{
  return {std::vector<int>(static_cast<std::size_t>(de.template load<int>()))};
}

class sq_day
{
  long days_ = -1;

public:
  sq_day() = default;
  explicit sq_day(long days) : days_{days}
  {}

  long days() const
  {
    return days_;
  }
  auto operator<=>(sq_day const&) const = default;
};

struct sq_point
{
  int x = 0;
  int y = 0;

  auto operator<=>(sq_point const&) const = default;
};

class sq_hash
{
  std::vector<int> values_;

public:
  using key_type    = std::string;
  using mapped_type = int;
  using value_type  = int;

  sq_hash() = default;
  explicit sq_hash(std::vector<int> values) : values_{std::move(values)}
  {}

  auto begin() const
  {
    return values_.begin();
  }
  auto end() const
  {
    return values_.end();
  }
  std::size_t size() const
  {
    return values_.size();
  }
  bool empty() const
  {
    return values_.empty();
  }
  std::vector<int> const& values() const
  {
    return values_;
  }
  auto operator<=>(sq_hash const&) const = default;
};

struct sq_couple
{
  using first_type  = int;
  using second_type = int;

  int first  = 0;
  int second = 0;

  auto operator<=>(sq_couple const&) const = default;
};

enum class sq_level
{
  low,
  high,
};

struct[[= derive(Format)]] sq_formatted
{
  int id = 0;

  auto operator<=>(sq_formatted const&) const = default;
};

enum class[[= derive(Format, Parse)]] sq_formatted_level
{
  low,
  high,
};

struct sq_table : std::map<std::string, int>
{
  using std::map<std::string, int>::map;
};

template <> inline constexpr bool reflex::serde::is_single_value<sq_day>             = true;
template <> inline constexpr bool reflex::serde::is_single_value<sq_point>           = true;
template <> inline constexpr bool reflex::serde::is_single_value<sq_hash>            = true;
template <> inline constexpr bool reflex::serde::is_single_value<sq_couple>          = true;
template <> inline constexpr bool reflex::serde::is_single_value<sq_level>           = true;
template <> inline constexpr bool reflex::serde::is_single_value<sq_formatted>       = true;
template <> inline constexpr bool reflex::serde::is_single_value<sq_formatted_level> = true;
template <> inline constexpr bool reflex::serde::is_single_value<sq_table>           = true;

static std::string sq_encode(sq_day const& value)
{
  return value.days() < 0 ? "" : "day " + std::to_string(value.days());
}
static std::string sq_encode(sq_point const& value)
{
  return std::format("{}, {}", value.x, value.y);
}
static std::string sq_encode(sq_hash const& value)
{
  std::string text;
  for(int one : value.values())
  {
    text += static_cast<char>('a' + one);
  }
  return text;
}
static std::string sq_encode(sq_couple const& value)
{
  return std::format("{}/{}", value.first, value.second);
}
static std::string sq_encode(sq_level const& value)
{
  return value == sq_level::low ? "LOW" : "HIGH";
}
static std::string sq_encode(sq_formatted const& value)
{
  return "#" + std::to_string(value.id);
}
static std::string sq_encode(sq_formatted_level const& value)
{
  return value == sq_formatted_level::low ? "LOW" : "HIGH";
}

static int sq_number(std::string_view text)
{
  int value = 0;
  std::from_chars(text.data(), text.data() + text.size(), value);
  return value;
}

static void sq_decode(std::string const& text, sq_day& value)
{
  value = text.empty() ? sq_day{} : sq_day{sq_number(std::string_view{text}.substr(4))};
}
static void sq_decode(std::string const& text, sq_point& value)
{
  value = {sq_number(text), sq_number(std::string_view{text}.substr(text.find(' ') + 1))};
}
static void sq_decode(std::string const& text, sq_hash& value)
{
  value = sq_hash{
      text
      | std::views::transform([](char c) { return c - 'a'; })
      | std::ranges::to<std::vector<int>>()};
}
static void sq_decode(std::string const& text, sq_couple& value)
{
  value = {sq_number(text), sq_number(std::string_view{text}.substr(text.find('/') + 1))};
}
static void sq_decode(std::string const& text, sq_level& value)
{
  value = text == "LOW" ? sq_level::low : sq_level::high;
}
static void sq_decode(std::string const& text, sq_formatted& value)
{
  value = {sq_number(std::string_view{text}.substr(1))};
}
static void sq_decode(std::string const& text, sq_formatted_level& value)
{
  value = text == "LOW" ? sq_formatted_level::low : sq_formatted_level::high;
}

template <typename T>
concept sq_encoded_c = requires(T const& value) { sq_encode(value); };

template <typename Ser, sq_encoded_c T>
auto tag_invoke(tag_t<serde::serialize>, Ser& ser, T const& value)
{
  return serde::serialize(ser, sq_encode(value));
}

template <typename De, sq_encoded_c T>
T tag_invoke(tag_t<serde::deserialize>, De& de, std::type_identity<T>)
{
  T value{};
  sq_decode(de.template load<std::string>(), value);
  return value;
}

template <typename Ser> auto tag_invoke(tag_t<serde::serialize>, Ser& ser, sq_table const& value)
{
  return serde::serialize(ser, static_cast<std::map<std::string, int> const&>(value));
}

template <typename De>
sq_table tag_invoke(tag_t<serde::deserialize>, De& de, std::type_identity<sq_table>)
{
  sq_table value;
  static_cast<std::map<std::string, int>&>(value) = de.template load<std::map<std::string, int>>();
  return value;
}

template <typename T> struct sq_row
{
  int              n = 0;
  T                a;
  std::optional<T> o;
  std::string      last;

  bool operator==(sq_row const&) const = default;
};

template <typename T> struct sq_list
{
  int              n = 0;
  T                a;
  std::optional<T> o;
  std::vector<T>   v;
  int              after = 0;

  bool operator==(sq_list const&) const = default;
};

template <typename T> struct sq_nested
{
  sq_list<T>               list;
  std::map<std::string, T> m;
  std::vector<sq_row<T>>   rows;

  bool operator==(sq_nested const&) const = default;
};

struct sq_doc_text
{
  int                         n = 0;
  sq_text<int>                a;
  std::optional<sq_text<int>> o;
  std::vector<sq_text<int>>   v;
  int                         after = 0;

  bool operator==(sq_doc_text const&) const = default;
};

struct sq_doc_unwritable
{
  int                                   n = 0;
  sq_text<sq_unwritable>                a;
  std::optional<sq_text<sq_unwritable>> o;
  std::vector<sq_text<sq_unwritable>>   v;
  int                                   after = 0;

  bool operator==(sq_doc_unwritable const&) const = default;
};

struct sq_doc_open
{
  int                    n = 0;
  sq_open                a;
  std::optional<sq_open> o;
  std::vector<sq_open>   v;
  int                    after = 0;

  bool operator==(sq_doc_open const&) const = default;
};

struct sq_doc_day
{
  int                   n = 0;
  sq_day                a;
  std::optional<sq_day> o;
  std::vector<sq_day>   v;
  int                   after = 0;

  bool operator==(sq_doc_day const&) const = default;
};

struct sq_doc_point
{
  int                     n = 0;
  sq_point                a;
  std::optional<sq_point> o;
  std::vector<sq_point>   v;
  int                     after = 0;

  bool operator==(sq_doc_point const&) const = default;
};

struct sq_doc_hash
{
  int                    n = 0;
  sq_hash                a;
  std::optional<sq_hash> o;
  std::vector<sq_hash>   v;
  int                    after = 0;

  bool operator==(sq_doc_hash const&) const = default;
};

struct sq_doc_couple
{
  int                      n = 0;
  sq_couple                a;
  std::optional<sq_couple> o;
  std::vector<sq_couple>   v;
  int                      after = 0;

  bool operator==(sq_doc_couple const&) const = default;
};

struct sq_doc_level
{
  int                     n = 0;
  sq_level                a;
  std::optional<sq_level> o;
  std::vector<sq_level>   v;
  int                     after = 0;

  bool operator==(sq_doc_level const&) const = default;
};

struct sq_doc_formatted
{
  int                         n = 0;
  sq_formatted                a;
  std::optional<sq_formatted> o;
  std::vector<sq_formatted>   v;
  int                         after = 0;

  bool operator==(sq_doc_formatted const&) const = default;
};

struct sq_doc_formatted_level
{
  int                               n = 0;
  sq_formatted_level                a;
  std::optional<sq_formatted_level> o;
  std::vector<sq_formatted_level>   v;
  int                               after = 0;

  bool operator==(sq_doc_formatted_level const&) const = default;
};

template <typename T> static sq_list<T> sq_list_of(T const& x, T const& y)
{
  return {
      1, x, y, {x, y},
         2
  };
}

template <typename T> static sq_nested<T> sq_nested_of(T const& x, T const& y)
{
  return {
      sq_list_of(x, y), {{"k", x},       {"l", y}                 },
        {{1, x, y, "p"}, {2, y, std::nullopt, "q"}}
  };
}

static auto sq_dump(auto make, auto const& value)
{
  std::string out;
  auto        ser = make(out);
  ser.dump(value);
  return out;
}

static constexpr auto sq_to_json = [](std::string& out) { return json::serializer{out}; };
static constexpr auto sq_to_yaml = [](std::string& out) { return yaml::serializer{out}; };
static constexpr auto sq_to_toml = [](std::string& out) { return toml::serializer{out}; };
static constexpr auto sq_to_xml  = [](std::string& out) { return xml::serializer{out}; };
static constexpr auto sq_to_csv  = [](std::string& out) { return csv::serializer{out}; };

template <typename T> static std::vector<std::byte> sq_bson(T const& value)
{
  std::vector<std::byte> out;
  bson::serializer       ser{std::back_inserter(out)};
  ser.dump(value);
  return out;
}

template <typename T> static T sq_from_bson(std::vector<std::byte> const& data)
{
  return bson::deserializer{data.begin(), data.end()}.template load<T>();
}

template <typename Doc, typename T> static void sq_check(T const& x, T const& y)
{
  const Doc doc{
      1, x, y, {x, y},
         2
  };
  const auto nested = sq_nested_of(x, y);
  using nested_type = sq_nested<T>;

  const auto as_json = sq_dump(sq_to_json, nested);
  CHECK(json::deserializer{as_json}.template load<nested_type>() == nested);
  const auto as_yaml = sq_dump(sq_to_yaml, nested);
  CHECK(yaml::deserializer{as_yaml}.template load<nested_type>() == nested);
  const auto as_toml = sq_dump(sq_to_toml, nested);
  CHECK(toml::deserializer{as_toml}.template load<nested_type>() == nested);
  const auto as_xml = sq_dump(sq_to_xml, doc);
  CHECK(xml::deserializer{as_xml}.template load<Doc>() == doc);
  CHECK(sq_from_bson<nested_type>(sq_bson(nested)) == nested);
  CHECK(sq_from_bson<T>(sq_bson(x)) == x);

  const std::vector<sq_row<T>> rows{
      {1, x, y,            "p"},
      {2, y, std::nullopt, "q"}
  };
  const auto as_csv = sq_dump(sq_to_csv, rows);
  CHECK(csv::deserializer{as_csv}.template load<std::vector<sq_row<T>>>() == rows);
  std::istringstream stream{as_csv};
  CHECK(csv::deserializer{stream}.template load<std::vector<sq_row<T>>>() == rows);
}

TEST_CASE("single value: a range with overloads of its own, in every backend")
{
  SUBCASE("elements a backend could write")
  {
    sq_check<sq_doc_text>(sq_text<int>{"x, \"y\""}, sq_text<int>{"z"});
  }
  SUBCASE("elements no backend can write")
  {
    sq_check<sq_doc_unwritable>(sq_text<sq_unwritable>{"x, \"y\""}, sq_text<sq_unwritable>{"z"});
  }
  SUBCASE("an aggregate, not taken apart")
  {
    sq_check<sq_doc_open>(
        sq_open{
            {0, 0}
    },
        sq_open{{0, 0, 0}});
  }
  SUBCASE("an empty text")
  {
    sq_check<sq_doc_text>(sq_text<int>{""}, sq_text<int>{"z"});
  }
}

TEST_CASE("single value: a type that is no range, in every backend")
{
  SUBCASE("a class")
  {
    static_assert(serde::detail::opaque_c<sq_day>);
    sq_check<sq_doc_day>(sq_day{}, sq_day{4});
  }
  SUBCASE("an aggregate")
  {
    static_assert(not serde::detail::reflected_aggregate_c<sq_point>);
    sq_check<sq_doc_point>(sq_point{1, 2}, sq_point{3, 4});
  }
  SUBCASE("a map whose iterator gives no pair")
  {
    static_assert(map_c<sq_hash> and not serde::object_visitable_c<sq_hash>);
    sq_check<sq_doc_hash>(
        sq_hash{
            {1, 2}
    },
        sq_hash{{3}});
  }
  SUBCASE("a pair")
  {
    static_assert(pair_c<sq_couple>);
    sq_check<sq_doc_couple>(sq_couple{1, 2}, sq_couple{3, 4});
  }
  SUBCASE("an enum")
  {
    sq_check<sq_doc_level>(sq_level::low, sq_level::high);
  }
}

TEST_CASE("single value: an overload is used before the formatter")
{
  sq_check<sq_doc_formatted>(sq_formatted{1}, sq_formatted{2});
  sq_check<sq_doc_formatted_level>(sq_formatted_level::low, sq_formatted_level::high);
  CHECK_EQ(sq_dump(sq_to_json, std::vector{sq_formatted{1}}), R"(["#1"])");
  CHECK_EQ(
      sq_dump(sq_to_csv, sq_row<sq_formatted>{1, {2}, std::nullopt, "p"}),
      "n,a,o,last\r\n1,#2,,p\r\n");
}

TEST_CASE("single value: a map written as a map by its overload")
{
  static_assert(map_c<sq_table> and not serde::detail::entries_c<sq_table>);
  const auto nested = sq_nested_of(
      sq_table{
          {"a", 1},
          {"b", 2}
  },
      sq_table{{"c", 3}});
  using nested_type = std::remove_cvref_t<decltype(nested)>;
  CHECK(json::deserializer{sq_dump(sq_to_json, nested)}.load<nested_type>() == nested);
  CHECK(yaml::deserializer{sq_dump(sq_to_yaml, nested)}.load<nested_type>() == nested);
  CHECK(toml::deserializer{sq_dump(sq_to_toml, nested)}.load<nested_type>() == nested);
  CHECK(sq_from_bson<nested_type>(sq_bson(nested)) == nested);
}

TEST_CASE("single value: the text in each backend")
{
  using text               = sq_text<int>;
  const sq_list<text> list = sq_list_of(text{"x"}, text{"y z"});
  CHECK_EQ(sq_dump(sq_to_json, list), R"({"n":1,"a":"x","o":"y z","v":["x","y z"],"after":2})");
  CHECK_EQ(sq_dump(sq_to_yaml, list), "'n': 1\na: x\no: y z\nv:\n  - x\n  - y z\nafter: 2");
  CHECK_EQ(
      sq_dump(sq_to_toml, list), "n = 1\na = \"x\"\no = \"y z\"\nv = [\"x\", \"y z\"]\nafter = 2");
  CHECK_EQ(
      sq_dump(sq_to_xml, sq_doc_text{1, list.a, list.o, list.v, 2}),
      "<sq_doc_text><n>1</n><a>x</a><o>y z</o><v>x</v><v>y "
      "z</v><after>2</after></sq_doc_text>");
  CHECK_EQ(
      sq_dump(sq_to_csv, sq_row<text>{1, text{"a,b"}, std::nullopt, "p"}),
      "n,a,o,last\r\n1,\"a,b\",,p\r\n");
  CHECK_EQ(
      sq_bson(list), sq_bson(
                         sq_list<std::string>{
                             1, "x", "y z", {"x", "y z"},
                                2
  }));
  CHECK_EQ(
      sq_dump(
          sq_to_json, sq_list_of(
                          sq_open{
                              {5}
  },
                          sq_open{{5, 6}})),
      R"({"n":1,"a":1,"o":2,"v":[1,2],"after":2})");
}

TEST_CASE("single value: map keys")
{
  using map_type = std::map<sq_text<int>, int>;
  const map_type map{
      {sq_text<int>{"a b"}, 1},
      {sq_text<int>{"c"},   2}
  };
  CHECK_EQ(sq_dump(sq_to_json, map), R"({"a b":1,"c":2})");
  CHECK(json::deserializer{sq_dump(sq_to_json, map)}.load<map_type>() == map);
  CHECK(yaml::deserializer{sq_dump(sq_to_yaml, map)}.load<map_type>() == map);
  CHECK(toml::deserializer{sq_dump(sq_to_toml, map)}.load<map_type>() == map);
  CHECK(sq_from_bson<map_type>(sq_bson(map)) == map);
}

TEST_CASE("single value: load_commented")
{
  using list_type      = sq_list<sq_text<int>>;
  const auto     list  = sq_list_of(sq_text<int>{"x"}, sq_text<int>{"y"});
  constexpr auto lines = [](auto const& node) { return serde::comment(node).leading; };
  const std::vector<std::string> expected{"note"};
  SUBCASE("json")
  {
    constexpr std::string_view text =
        "{\"n\": 1,\n// note\n\"a\": \"x\", \"o\": \"y\", \"v\": [\"x\", \"y\"], \"after\": 2}";
    json::deserializer de{text, std::cw<json::read_options{.comments = true}>};
    const auto         read = de.load_commented<list_type>();
    CHECK(read.value == list);
    CHECK_EQ(lines(read.comments.a), expected);
  }
  SUBCASE("yaml")
  {
    constexpr std::string_view text = "n: 1\n# note\na: x\no: y\nv: [x, y]\nafter: 2\n";
    yaml::deserializer         de{text, std::cw<yaml::read_options{.comments = true}>};
    const auto                 read = de.load_commented<list_type>();
    CHECK(read.value == list);
    CHECK_EQ(lines(read.comments.a), expected);
  }
  SUBCASE("toml")
  {
    constexpr std::string_view text =
        "n = 1\n# note\na = \"x\"\no = \"y\"\nv = [\"x\", \"y\"]\nafter = 2\n";
    toml::deserializer de{text, std::cw<toml::read_options{.comments = true}>};
    const auto         read = de.load_commented<list_type>();
    CHECK(read.value == list);
    CHECK_EQ(lines(read.comments.a), expected);
  }
  SUBCASE("xml")
  {
    constexpr std::string_view text = "<l><n>1</n>\n<!-- note -->\n<a>x</a><o>y</o>"
                                      "<v>x</v><v>y</v><after>2</after></l>";
    xml::deserializer          de{text, std::cw<xml::read_options{.comments = true}>};
    const auto                 read = de.load_commented<list_type>();
    CHECK(read.value == list);
    CHECK_EQ(lines(read.comments.a), expected);
  }
}

static void sq_check_comments(auto make_reader, auto make_writer, std::string_view text)
{
  auto       reader = make_reader(text);
  const auto read   = reader.template load_commented<sq_doc_point>();
  CHECK_EQ(read.value.a, sq_point{1, 2});
  CHECK_EQ(serde::comment(read.comments.a).leading, std::vector<std::string>{"note"});
  std::string out;
  auto        writer = make_writer(out);
  writer.dump(read.value, read.comments);
  auto       again_reader = make_reader(std::string_view{out});
  const auto again        = again_reader.template load_commented<sq_doc_point>();
  CHECK(again.value == read.value);
  CHECK(again.comments.a == read.comments.a);
}

TEST_CASE("single value: the comments of an aggregate")
{
  SUBCASE("json")
  {
    sq_check_comments(
        [](std::string_view in) {
          return json::deserializer{in, std::cw<json::read_options{.comments = true}>};
        },
        [](std::string& out) {
          return json::serializer{out, std::cw<json::options{.indent = 2, .comments = true}>};
        },
        "{\"n\": 1,\n// note\n\"a\": \"1, 2\", \"o\": \"3, 4\", \"v\": [\"5, 6\"], \"after\": 2}");
  }
  SUBCASE("yaml")
  {
    sq_check_comments(
        [](std::string_view in) {
          return yaml::deserializer{in, std::cw<yaml::read_options{.comments = true}>};
        },
        [](std::string& out) {
          return yaml::serializer{out, std::cw<yaml::options{.comments = true}>};
        },
        "n: 1\n# note\na: '1, 2'\no: '3, 4'\nv: ['5, 6']\nafter: 2\n");
  }
  SUBCASE("toml")
  {
    sq_check_comments(
        [](std::string_view in) {
          return toml::deserializer{in, std::cw<toml::read_options{.comments = true}>};
        },
        [](std::string& out) {
          return toml::serializer{out, std::cw<toml::options{.comments = true}>};
        },
        "n = 1\n# note\na = \"1, 2\"\no = \"3, 4\"\nv = [\"5, 6\"]\nafter = 2\n");
  }
  SUBCASE("xml")
  {
    sq_check_comments(
        [](std::string_view in) {
          return xml::deserializer{in, std::cw<xml::read_options{.comments = true}>};
        },
        [](std::string& out) {
          return xml::serializer{out, std::cw<xml::options{.indent = 2, .comments = true}>};
        },
        "<l><n>1</n>\n<!-- note -->\n<a>1, 2</a><o>3, 4</o><v>5, 6</v><after>2</after></l>");
  }
}

struct sq_twice
{
  using value_type = int;

  int const* begin() const
  {
    return nullptr;
  }
  int const* end() const
  {
    return nullptr;
  }
  std::size_t size() const
  {
    return 0;
  }
};

template <> inline constexpr bool reflex::serde::is_single_value<sq_twice> = true;

template <typename Ser> auto tag_invoke(tag_t<serde::serialize>, Ser& ser, sq_twice const&)
{
  serde::serialize(ser, 1);
  return serde::serialize(ser, 2);
}

TEST_CASE("single value: an overload writes one value for one element")
{
  CHECK_THROWS_AS(
      (void)sq_bson(
          std::map<std::string, sq_twice>{
              {"a", {}}
  }),
      std::logic_error);
  CHECK_THROWS_AS((void)sq_dump(sq_to_csv, sq_row<sq_twice>{}), std::logic_error);
}

struct sq_mute
{
  int x = 0;
};

struct sq_raw
{
  int x = 0;
};

template <> inline constexpr bool reflex::serde::is_single_value<sq_mute> = true;
template <> inline constexpr bool reflex::serde::is_single_value<sq_raw>  = true;

template <typename Ser> void tag_invoke(tag_t<serde::serialize>, Ser&, sq_mute const&)
{}

template <typename De>
sq_mute tag_invoke(tag_t<serde::deserialize>, De&, std::type_identity<sq_mute>)
{
  return {};
}

template <typename Ser> void tag_invoke(tag_t<serde::serialize>, Ser& ser, sq_raw const&)
{
  auto out = ser.out();
  *out++   = std::byte{1};
}

TEST_CASE("single value: an overload that writes or reads no value for an element")
{
  using map_type = std::map<std::string, sq_mute>;
  CHECK_THROWS_WITH_AS(
      (void)sq_bson(
          map_type{
              {"a", {}}
  }),
      "BSON: a serialize overload wrote no value for its element", std::logic_error);
  CHECK_THROWS_WITH_AS(
      (void)sq_from_bson<map_type>(sq_bson(
          std::map<std::string, int>{
              {"a", 1}
  })),
      "BSON: a deserialize overload read no value for its element", std::logic_error);
}

TEST_CASE("single value: an overload that writes raw bytes for an element")
{
  constexpr auto message = "An element is written with serialize, not as raw text or bytes";
  CHECK_THROWS_WITH_AS(
      (void)sq_bson(
          std::map<std::string, sq_raw>{
              {"a", {}}
  }),
      message, std::logic_error);
  CHECK_THROWS_WITH_AS((void)sq_dump(sq_to_csv, sq_row<sq_raw>{}), message, std::logic_error);
}

template <typename T, typename Ser>
concept sq_backend_writes_c = tag_invocable_c<tag_t<serde::serialize>, Ser&, T const&>;

template <typename T, typename De>
concept sq_backend_reads_c = tag_invocable_c<tag_t<serde::deserialize>, De&, std::type_identity<T>>;

enum class[[= derive(Format, Parse)]] sq_no_overload
{
  a,
};

enum class[[= derive(Format, Parse)]] sq_plain_formatted
{
  a,
};

template <> inline constexpr bool reflex::serde::is_single_value<sq_no_overload> = true;

template <typename T> static consteval int sq_formatter_uses()
{
  using out = std::back_insert_iterator<std::string>;
  using in  = std::string::const_iterator;
  return sq_backend_writes_c<T, json::serializer<out>>
       + sq_backend_writes_c<T, yaml::serializer<out>>
       + sq_backend_writes_c<T, toml::serializer<out>>
       + sq_backend_reads_c<T, json::deserializer<in>>
       + sq_backend_reads_c<T, yaml::deserializer<in>>
       + sq_backend_reads_c<T, toml::deserializer<in>>
       + xml::xml_text_c<T>;
}

TEST_CASE("single value: a formatter does not stand in for a missing overload")
{
  static_assert(sq_formatter_uses<sq_plain_formatted>() == 7);
  static_assert(sq_formatter_uses<sq_no_overload>() == 0);
}

struct sq_named
{
  std::string text;

  bool operator==(sq_named const&) const = default;
};

template <> inline constexpr bool reflex::serde::is_single_value<sq_named> = true;

template <typename Ser> auto tag_invoke(tag_t<serde::serialize>, Ser& ser, sq_named const&)
{
  return serde::serialize(ser, "to " + std::string{Ser::format_name});
}

template <typename De>
sq_named tag_invoke(tag_t<serde::deserialize>, De& de, std::type_identity<sq_named>)
{
  return {de.template load<std::string>() + " from " + std::string{De::format_name}};
}

struct sq_named_row
{
  sq_named a;
};

TEST_CASE("single value: an overload knows its format, writing and reading")
{
  const sq_named_row row;
  const auto         text = [&](auto make, auto read) {
    const std::string out = sq_dump(make, row);
    return read(out).a.text;
  };
  CHECK_EQ(
      text(sq_to_json, [](auto& t) { return json::deserializer{t}.template load<sq_named_row>(); }),
      "to JSON from JSON");
  CHECK_EQ(
      text(sq_to_yaml, [](auto& t) { return yaml::deserializer{t}.template load<sq_named_row>(); }),
      "to YAML from YAML");
  CHECK_EQ(
      text(sq_to_toml, [](auto& t) { return toml::deserializer{t}.template load<sq_named_row>(); }),
      "to TOML from TOML");
  CHECK_EQ(
      text(sq_to_xml, [](auto& t) { return xml::deserializer{t}.template load<sq_named_row>(); }),
      "to XML from XML");
  CHECK_EQ(
      text(
          sq_to_csv,
          [](auto& t) {
            return csv::deserializer{t}.template load<std::vector<sq_named_row>>().front();
          }),
      "to CSV from CSV");
  CHECK_EQ(sq_from_bson<sq_named_row>(sq_bson(row)).a.text, "to BSON from BSON");
}

TEST_CASE("single value: off by default")
{
  static_assert(not serde::is_single_value<std::vector<int>>);
  static_assert(serde::detail::sequence_c<std::vector<int>>);
  static_assert(not serde::detail::sequence_c<sq_open> and serde::detail::opaque_c<sq_open>);
  static_assert(not serde::object_visitable_c<sq_open>);
  static_assert(not serde::detail::opaque_c<std::string>);
  static_assert(not serde::detail::opaque_c<sq_row<int>>);
  CHECK_EQ(
      sq_dump(
          sq_to_json,
          std::vector<std::vector<int>>{
              {1},
              {2, 3}
  }),
      "[[1],[2,3]]");
}
