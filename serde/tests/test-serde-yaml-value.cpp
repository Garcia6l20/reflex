#include <doctest/doctest.h>

import reflex.serde.bson;
import reflex.serde.yaml;

import std;

using namespace reflex;
using namespace reflex::serde;

using yv_ints  = std::map<std::string, int>;
using yv_lists = std::map<std::string, std::vector<yv_ints>>;

struct yv_model
{
  yaml::value                         any;
  std::optional<std::vector<yv_ints>> list;
  int                                 after = 0;

  bool operator==(yv_model const&) const = default;
};

template <typename T> static std::string yv_dump(T const& value)
{
  std::string out;
  yaml::serializer{out}.dump(value);
  return out;
}

template <typename T> static T yv_load(std::string const& text)
{
  std::istringstream stream{text};
  const T            streamed = yaml::deserializer{stream}.template load<T>();
  const T            read     = yaml::deserializer{std::string_view{text}}.template load<T>();
  CHECK_EQ(yv_dump(streamed), yv_dump(read));
  return read;
}

template <typename T> static void yv_refuses_entry(std::string const& text)
{
  CAPTURE(text);
  std::istringstream stream{text};
  constexpr auto     message = "YAML: expected a key and found '- '";
  CHECK_THROWS_WITH_AS(
      (void)yaml::deserializer{stream}.template load<T>(), doctest::Contains(message),
      std::runtime_error);
  CHECK_THROWS_WITH_AS(
      (void)yaml::deserializer{std::string_view{text}}.template load<T>(),
      doctest::Contains(message), std::runtime_error);
}

static std::string yv_flow(std::string const& text)
{
  return yv_dump(yv_load<yaml::value>(text));
}

static void yv_same(std::string const& flush, std::string const& indented)
{
  CAPTURE(flush);
  CHECK_EQ(yv_flow(flush), yv_flow(indented));
  CHECK_EQ(yv_dump(yv_load<bson::value>(flush)), yv_dump(yv_load<bson::value>(indented)));
}

TEST_CASE("yaml value: a sequence at the indent of its key")
{
  CHECK_EQ(yv_flow("k:\n- a: 1\n- a: 2\n"), "k:\n  - a: 1\n  - a: 2");
  yv_same("k:\n- a: 1\n- a: 2\n", "k:\n  - a: 1\n  - a: 2\n");
  yv_same("k:\n- 1\n- 2\nl: 3\n", "k: [1, 2]\nl: 3\n");
  yv_same("k:\n- a\nl:\n- b\n", "{k: [a], l: [b]}\n");
  yv_same("k:\n  l:\n  - 1\n  m: 2\nn: 3\n", "k: {l: [1], m: 2}\nn: 3\n");
  yv_same("- k:\n  - 1\n  - 2\n- 3\n", "- {k: [1, 2]}\n- 3\n");
  yv_same("- k:\n- 3\n", "- {k: null}\n- 3\n");
  yv_same("k:\n- a:\n  - 1\n  b: 2\n- c:\n- d\n", "k: [{a: [1], b: 2}, {c: null}, d]\n");
  yv_same("k:\n- - 1\n  - 2\n- []\n", "k: [[1, 2], []]\n");
  yv_same("k: # c\n\n# c\n- 1 # c\n\n# c\n- 2\n\nl: 3\n", "k: [1, 2]\nl: 3\n");
  yv_same("k:\n-\n- 1\n-\n", "k: [null, 1, null]\n");
  yv_same("k:\n- \n- a: 1\n", "k: [null, {a: 1}]\n");
  yv_same("-\n- a\n", "[null, a]\n");
  yv_same("- # c\n- a\n- # c\n  - b\n", "[null, a, [b]]\n");
  yv_same("k: # c\n- # c\n- - 1\n", "k: [null, [1]]\n");
  yv_same("k:\n- a\n  b\n- |\n  t\n- 'q'\n", "k: ['a b', \"t\\n\", q]\n");
  yv_same("k:\nl: -1\n", "k: null\nl: -1\n");
}

TEST_CASE("yaml value: the typed readers and the value type agree")
{
  const std::string text = "k:\n- a: 1\n- a: 2\n  b: 3\nl:\n- c: 4\n";
  const yv_lists    lists{
      {"k", {{{"a", 1}}, {{"a", 2}, {"b", 3}}}},
      {"l", {{{"c", 4}}}                      }
  };
  CHECK(yv_load<yv_lists>(text) == lists);
  CHECK(
      yv_load<std::map<std::string, std::optional<std::vector<yv_ints>>>>(text)
      == std::map<std::string, std::optional<std::vector<yv_ints>>>{lists.begin(), lists.end()});
  CHECK_EQ(yv_flow(text), yv_dump(yv_load<yaml::value>(yv_dump(lists))));

  const std::string model = "any:\n- a: 1\nlist:\n- a: 2\nafter: 3\n";
  const yv_model    read  = yv_load<yv_model>(model);
  CHECK_EQ(yv_dump(read.any), "- a: 1");
  CHECK(read.list == std::vector<yv_ints>{{{"a", 2}}});
  CHECK_EQ(read.after, 3);
  const yv_model none = yv_load<yv_model>("any:\nlist:\nafter: 3\n");
  CHECK(none.any.is_null());
  CHECK(none.list == std::nullopt);
  CHECK_EQ(none.after, 3);
}

TEST_CASE("yaml value: a sequence at the indent of its key, with comments")
{
  constexpr std::string_view text =
      "# any\nany:\n# in\n- a: 1 # one\n\n- a: 2\n# list\nlist:\n- a: 3\n# after\nafter: 4 # end\n";
  yaml::deserializer de{text, std::cw<yaml::read_options{.comments = true}>};
  const auto         read = de.load_commented<yv_model>();
  CHECK_EQ(yv_dump(read.value.any), "- a: 1\n- a: 2");
  CHECK(read.value.list == std::vector<yv_ints>{{{"a", 3}}});
  CHECK_EQ(read.value.after, 4);
  CHECK_EQ(serde::comment(read.comments.any).leading, std::vector<std::string>{"any"});
  CHECK_EQ(serde::comment(read.comments.list).leading, std::vector<std::string>{"list"});
  CHECK_EQ(serde::comment(read.comments.after).leading, std::vector<std::string>{"after"});
  CHECK_EQ(serde::comment(read.comments.after).trailing, "end");
}

TEST_CASE("yaml value: a comment above the first entry does not move to the next key")
{
  constexpr auto opts = std::cw<yaml::read_options{.comments = true}>;
  for(std::string_view text :
      {"any: # t\n# c\n- x\nlist:\n# d\n- a: 1\nafter: 2\n",
       "any: # t\n\n# c\n- 'x'\nlist:\n# d\n\n- a: 1\nafter: 2\n",
       "any: # t\n# c\n- - x\nlist:\n# d\n- a: 1 # e\nafter: 2\n"})
  {
    CAPTURE(text);
    yaml::deserializer de{text, opts};
    const auto         read = de.load_commented<yv_model>();
    CHECK_EQ(serde::comment(read.comments.any).trailing, "t");
    CHECK_EQ(serde::comment(read.comments.list), serde::comment_block{});
    CHECK_EQ(serde::comment(read.comments.after), serde::comment_block{});
    CHECK(read.value.list == std::vector<yv_ints>{{{"a", 1}}});
  }
  yaml::deserializer de{std::string_view{"any:\n# c\nlist:\n- a: 1\n# e\nafter: 2\n"}, opts};
  const auto         read = de.load_commented<yv_model>();
  CHECK_EQ(serde::comment(read.comments.list).leading, std::vector<std::string>{"c"});
  CHECK_EQ(serde::comment(read.comments.after).leading, std::vector<std::string>{"e"});
}

TEST_CASE("yaml value: an entry of a sequence is no key")
{
  yv_refuses_entry<yaml::value>("a: 1\n- b: 2\n");
  yv_refuses_entry<yaml::value>("k:\n- 1\nl: 2\n- 3: 4\n");
  yv_refuses_entry<yv_ints>("a: 1\n- b: 2\n");
  yv_refuses_entry<yv_ints>("- a: 1\n");
  yv_refuses_entry<yv_model>("- after: 1\n");
  yv_refuses_entry<std::map<std::string, yv_ints>>("k:\n- a: 1\n");
  CHECK(
      yv_load<yv_ints>("-a: 1\n'- b': 2\n")
      == yv_ints{
          {"-a",  1},
          {"- b", 2}
  });
}

TEST_CASE("yaml value: a text that starts like a number")
{
  for(const std::string text : {"0x4-rev", "0x",  "0o",   "0o8", "0xg", "0x1p3", "0x1_0", "0o17z",
                                "0x4 b",   "0x4", "0o17", "1e",  "1-2", "12:30", "+0x1",  "-0x1",
                                "0b1",     "1_0", ".",    "-",   "+",   ".e1",   "01"})
  {
    CAPTURE(text);
    const yaml::value value{text};
    CHECK(yv_load<yaml::value>(yv_dump(value)) == value);
    const yaml::value nested{yaml::object{{text, yaml::value{yaml::array{value, value}}}}};
    CHECK(yv_load<yaml::value>(yv_dump(nested)) == nested);
    CHECK(yv_load<bson::value>(yv_dump(bson::value{text})) == bson::value{text});
  }
  CHECK_EQ(yv_dump(yaml::value{std::string{"0x4-rev"}}), "0x4-rev");
  CHECK(yv_load<yaml::value>("0x1F\n") == yaml::value{31.0});
  CHECK(yv_load<yaml::value>("0o17\n") == yaml::value{15.0});
  CHECK(yv_load<yaml::value>("0x4-rev\n") == yaml::value{std::string{"0x4-rev"}});
}
