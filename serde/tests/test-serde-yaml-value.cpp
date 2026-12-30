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

TEST_CASE("yaml value: an optional text that starts like a null")
{
  using optional = std::optional<std::string>;
  using texts    = std::map<std::string, optional>;
  for(const std::string text :
      {"null and void", "Null x", "NULL x", "~ x", "~ ~", "null null", "null  x", "null }",
       "null, x", "null #x", "null\tx", "null", "~", "nullable", "~x", "nUll x", "null:x",
       "null: x", ""})
  {
    CAPTURE(text);
    CHECK(yv_load<optional>(yv_dump(optional{text})) == optional{text});
    const texts map{
        {"k", text        },
        {"l", std::nullopt},
        {"m", text        }
    };
    CHECK(yv_load<texts>(yv_dump(map)) == map);
    const std::vector<optional> list{text, std::nullopt, text};
    CHECK(yv_load<std::vector<optional>>(yv_dump(list)) == list);
  }
  CHECK_EQ(yv_dump(optional{"null and void"}), "null and void");

  CHECK(
      yv_load<texts>("{a: null x, b: ~ x, c: null, d: ~ , e: null # x\n, f: ~}\n")
      == texts{
          {"a", "null x"    },
          {"b", "~ x"       },
          {"c", std::nullopt},
          {"d", std::nullopt},
          {"e", std::nullopt},
          {"f", std::nullopt}
  });
  CHECK(
      yv_load<texts>("a: null\tx\nb: null \t\nc: Null # x\nd: ~\t# x\ne: null#x\nf: ~")
      == texts{
          {"a", "null\tx"   },
          {"b", std::nullopt},
          {"c", std::nullopt},
          {"d", std::nullopt},
          {"e", "null#x"    },
          {"f", std::nullopt}
  });
}

template <typename T> static void yv_refuses_null(std::string const& text)
{
  CAPTURE(text);
  std::istringstream stream{text};
  CHECK_THROWS_AS((void)yaml::deserializer{stream}.template load<T>(), std::runtime_error);
  CHECK_THROWS_AS(
      (void)yaml::deserializer{std::string_view{text}}.template load<T>(), std::runtime_error);
}

TEST_CASE("yaml value: an optional is absent only for a null, however it is written")
{
  using texts   = std::map<std::string, std::optional<std::string>>;
  using numbers = std::map<std::string, std::optional<int>>;
  using lists   = std::map<std::string, std::optional<std::vector<int>>>;
  using maps    = std::map<std::string, std::optional<yv_ints>>;
  for(const std::string word : {"~", "null", "Null", "NULL"})
  {
    for(const std::string& after :
        {"k: " + word, "k: " + word + "\n", "k: " + word + "\r\n", "k: " + word + " \t \n",
         "k: " + word + " # c\n", "k: " + word + "\t#\n", "k: " + word + "\n  # c\n",
         "{k: " + word + "}", "{k: " + word + " }", "{k: " + word + "\n}",
         "{k: " + word + " # c\n}", "k:\n  " + word + "\n", "k: # c\n  " + word + " # d\n"})
    {
      CAPTURE(after);
      CHECK(
          yv_load<texts>(after)
          == texts{
              {"k", std::nullopt}
      });
      CHECK(
          yv_load<numbers>(after)
          == numbers{
              {"k", std::nullopt}
      });
      CHECK(
          yv_load<lists>(after)
          == lists{
              {"k", std::nullopt}
      });
      CHECK(
          yv_load<maps>(after)
          == maps{
              {"k", std::nullopt}
      });
    }
    CHECK(
        yv_load<numbers>("{k: " + word + " , j: 1}")
        == numbers{
            {"k", std::nullopt},
            {"j", 1           }
    });
    CHECK(
        yv_load<std::vector<std::optional<std::string>>>("- " + word + "\n- " + word + " x\n")
        == std::vector<std::optional<std::string>>{std::nullopt, word + " x"});
    for(auto const& [document, text] : std::vector<std::pair<std::string, std::string>>{
            {"k: " + word + " x\n",        word + " x" },
            {"k: " + word + " }\n",        word + " }" },
            {"k: " + word + "\tx\n",       word + "\tx"},
            {"k: " + word + "#x\n",        word + "#x" },
            {"k: " + word + ", x\n",       word + ", x"},
            {"k: " + word + ":x\n",        word + ":x" },
            {"{k: " + word + " x}\n",      word + " x" },
            {"k:\n  " + word + " x\n",     word + " x" },
            {"k: " + word + "\n  x\n",     word + " x" },
            {"k: " + word + "\n\n  x\n",   word + "\nx"},
            {"k: " + word + "\n  x # c\n", word + " x" }
    })
    {
      CAPTURE(document);
      CHECK(
          yv_load<texts>(document)
          == texts{
              {"k", text}
      });
      yv_refuses_null<numbers>(document);
      yv_refuses_null<lists>(document);
    }
    CHECK(
        yv_load<texts>("k: '" + word + "'\nl: \"" + word + "\"\n")
        == texts{
            {"k", word},
            {"l", word}
    });
    CHECK(
        yv_load<maps>("k:\n  " + word + ": 1\n")
        == maps{
            {"k", yv_ints{{word, 1}}}
    });
    CHECK(
        yv_load<maps>("k:\n  " + word + " : 1\n")
        == maps{
            {"k", yv_ints{{word, 1}}}
    });
    CHECK(
        yv_load<maps>("k:\n  " + word + "#x: 1\n")
        == maps{
            {"k", yv_ints{{word + "#x", 1}}}
    });
  }
  for(const std::string text : {"{k: }", "{k:}", "{k: # c\n}"})
  {
    CAPTURE(text);
    CHECK(
        yv_load<texts>(text)
        == texts{
            {"k", std::nullopt}
    });
    CHECK(
        yv_load<numbers>(text)
        == numbers{
            {"k", std::nullopt}
    });
    CHECK(
        yv_load<lists>(text)
        == lists{
            {"k", std::nullopt}
    });
  }
  CHECK(
      yv_load<texts>("{k: , j: ''}")
      == texts{
          {"k", std::nullopt},
          {"j", ""          }
  });

  using sized           = std::map<std::string, std::optional<heapless::string<8>>>;
  using array           = std::map<std::string, std::optional<std::array<char, 8>>>;
  const std::string two = "k: null x\nl: ~\n  x\nm: null\n";
  CHECK(
      yv_load<sized>(two)
      == sized{
          {"k", heapless::string<8>{"null x"}},
          {"l", heapless::string<8>{"~ x"}   },
          {"m", std::nullopt                 }
  });
  CHECK(
      yv_load<array>(two)
      == array{
          {"k", std::array<char, 8>{"null x"}},
          {"l", std::array<char, 8>{"~ x"}},
          {"m", std::nullopt}
  });
  CHECK_THROWS((void)yv_load<sized>("k: null\n  and much longer\n"));
}
