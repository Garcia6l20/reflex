#include <doctest/doctest.h>

import reflex.serde.yaml;

import std;

using namespace reflex;
using namespace reflex::serde;

using yk_ints  = std::map<std::string, int>;
using yk_texts = std::map<std::string, std::string>;

struct yk_names
{
  [[= serde::rename{"12:30"}]] int    time        = 0;
  [[= serde::rename{"http://h"}]] int url         = 0;
  [[= serde::rename{"a: b"}]] int     spaced      = 0;
  [[= serde::rename{"a:"}]] int       last        = 0;
  [[= serde::rename{":a"}]] int       first       = 0;
  [[= serde::rename{"a #b"}]] int     hash        = 0;
  [[= serde::rename{"- a"}]] int      dash        = 0;
  [[= serde::rename{"? a"}]] int      question    = 0;
  [[= serde::rename{"42"}]] int       number      = 0;
  [[= serde::rename{"0x1"}]] int      hexadecimal = 0;
  [[= serde::rename{"true"}]] int     boolean     = 0;
  [[= serde::rename{"null"}]] int     nothing     = 0;
  [[= serde::rename{"{a"}]] int       brace       = 0;
  [[= serde::rename{"a:{b"}]] int     inner       = 0;

  bool operator==(yk_names const&) const = default;
};

struct yk_pair
{
  int a = 0;
  int b = 0;

  bool operator==(yk_pair const&) const = default;
};

struct yk_tree
{
  [[= serde::rename{"http://h"}]] yk_pair node;
  [[= serde::rename{"12:30"}]] int        time = 0;

  bool operator==(yk_tree const&) const = default;
};

template <typename T> static std::string yk_dump(T const& value)
{
  std::string out;
  yaml::serializer{out}.dump(value);
  return out;
}

template <typename T> static T yk_load(std::string const& text)
{
  std::istringstream stream{text};
  const T            streamed = yaml::deserializer{stream}.template load<T>();
  const T            read     = yaml::deserializer{std::string_view{text}}.template load<T>();
  CHECK(streamed == read);
  return read;
}

template <typename T> static void yk_refuses(std::string const& text, char const* message)
{
  CAPTURE(text);
  std::istringstream stream{text};
  CHECK_THROWS_WITH_AS(
      (void)yaml::deserializer{stream}.template load<T>(), message, std::runtime_error);
  CHECK_THROWS_WITH_AS(
      (void)yaml::deserializer{std::string_view{text}}.template load<T>(), message,
      std::runtime_error);
}

template <typename T> static void yk_round_trip(T const& value)
{
  const std::string text = yk_dump(value);
  CAPTURE(text);
  CHECK(yk_load<T>(text) == value);
}

static void yk_check_key(std::string const& key)
{
  yk_round_trip(
      yk_ints{
          {key, 1}
  });
  yk_round_trip(
      yk_texts{
          {key, "y\""},
          {"z", key  }
  });
  yk_round_trip(
      std::map<std::string, yk_ints>{
          {key, {{"q", 1}, {key, 2}}}
  });
  yk_round_trip(
      std::map<std::string, std::vector<yk_ints>>{
          {key, {{{key, 1}}, {{"q", 2}}}}
  });
  yk_round_trip(yaml::value{yaml::object{{key, yaml::value{1.0}}}});
}

static std::vector<std::string> yk_keys()
{
  constexpr std::string_view alphabet = "a1: \"'{[,]}#-\\?";
  std::vector<std::string>   keys{"",    "12:30", "http://h",   "a: b",  "a:b:c", "a #b", "- a",
                                  "? a", "it's",  "say \"hi\"", "a:\"b", "a:{b",  "a:[b", "'' #'",
                                  "42",  "0x40",  "true",       "false", "null",  "~",    "yes",
                                  "---", "...",   "a\tb",       "a:\tb", "a\nb",  "C:\\x"};
  for(char x : alphabet)
  {
    keys.push_back({x});
    for(char y : alphabet)
    {
      keys.push_back({x, y});
    }
  }
  return keys;
}

TEST_CASE("yaml keys: every key written reads back")
{
  for(std::string const& key : yk_keys())
  {
    yk_check_key(key);
  }
}

TEST_CASE("yaml keys: the bytes of a key with a colon")
{
  CHECK_EQ(
      yk_dump(
          yk_ints{
              {"12:30", 1}
  }),
      "12:30: 1");
  CHECK_EQ(
      yk_dump(
          yk_ints{
              {"http://h", 1}
  }),
      "http://h: 1");
  CHECK_EQ(
      yk_dump(
          yk_ints{
              {"a: b", 1}
  }),
      "'a: b': 1");
  CHECK_EQ(
      yk_dump(
          yk_ints{
              {"a:", 1}
  }),
      "'a:': 1");
  CHECK_EQ(
      yk_dump(
          yk_ints{
              {"a:\"b", 1}
  }),
      "a:\"b: 1");
}

TEST_CASE("yaml keys: renamed members")
{
  const yk_names names{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14};
  CHECK(yk_dump(names).starts_with("12:30: 1\nhttp://h: 2\n'a: b': 3\n'a:': 4\n:a: 5\n"));
  yk_round_trip(names);
  yk_round_trip(std::vector<yk_names>{names, {}});
  yk_round_trip(
      yk_tree{
          {1, 2},
          3
  });
}

TEST_CASE("yaml keys: load_commented and dump with comments")
{
  constexpr std::string_view text =
      "# head\nhttp://h: # node\n  # it's: x\n  a: 1 # a:1\n  b: 2\n# time\n12:30: 3 # end\n";
  const auto check = [](auto reader) {
    const auto read = reader.template load_commented<yk_tree>();
    CHECK(
        read.value
        == yk_tree{
            {1, 2},
            3
    });
    CHECK_EQ(serde::comment(read.comments.node).leading, std::vector<std::string>{"head"});
    CHECK_EQ(serde::comment(read.comments.node).trailing, "node");
    CHECK_EQ(serde::comment(read.comments.node.a).leading, std::vector<std::string>{"it's: x"});
    CHECK_EQ(serde::comment(read.comments.node.a).trailing, "a:1");
    CHECK_EQ(serde::comment(read.comments.time).leading, std::vector<std::string>{"time"});
    CHECK_EQ(serde::comment(read.comments.time).trailing, "end");
    std::string out;
    yaml::serializer{out, std::cw<yaml::options{.comments = true}>}.dump(read.value, read.comments);
    return out;
  };
  constexpr auto    opts = std::cw<yaml::read_options{.comments = true}>;
  const std::string once = check(yaml::deserializer{text, opts});
  CHECK_EQ(check(yaml::deserializer{std::string_view{once}, opts}), once);
  std::istringstream stream{once};
  CHECK_EQ(check(yaml::deserializer{stream, opts}), once);
}

static yaml::value yk_object(std::string const& key, yaml::value value)
{
  return yaml::value{yaml::object{{key, std::move(value)}}};
}

TEST_CASE("yaml keys: block mappings written by hand")
{
  CHECK(
      yk_load<yk_ints>("http://h:8080/x : 1\n'12:30': 2\n\"a:b\": 3\na:c:\t4\n::1: 5\n: 6\n")
      == yk_ints{
          {"http://h:8080/x", 1},
          {"12:30",           2},
          {"a:b",             3},
          {"a:c",             4},
          {"::1",             5},
          {"",                6}
  });
  CHECK(
      yk_load<yk_texts>("a:\"x: y\"\nb:{c: 1}\nit's: \"it's\"\nd:e:\n")
      == yk_texts{
          {"a:\"x", "y\"" },
          {"b:{c",  "1}"  },
          {"it's",  "it's"},
          {"d:e",   ""    }
  });
  CHECK(
      yk_load<yk_texts>("d:e:")
      == yk_texts{
          {"d:e", ""}
  });
  CHECK(
      yk_load<std::map<std::string, yk_ints>>("a:b:\n  c:d: 1\n")
      == std::map<std::string, yk_ints>{
          {"a:b", {{"c:d", 1}}}
  });
}

TEST_CASE("yaml keys: the value type agrees with the typed readers")
{
  const yaml::value one{1.0};
  CHECK(yk_load<yaml::value>("http://h: 1\n") == yk_object("http://h", one));
  CHECK(yk_load<yaml::value>("it's: 1\n") == yk_object("it's", one));
  CHECK(yk_load<yaml::value>("say \"hi: 1\n") == yk_object("say \"hi", one));
  CHECK(yk_load<yaml::value>("'it''s: x': 1\n") == yk_object("it's: x", one));
  CHECK(yk_load<yaml::value>("''' #': 1\n") == yk_object("' #", one));
  CHECK(yk_load<yaml::value>("a:1\n") == yaml::value{std::string{"a:1"}});
  CHECK(
      yk_load<yaml::value>("- it's: 1\n- a:b: 1\n")
      == yaml::value{
          yaml::array{yk_object("it's", one), yk_object("a:b", one)}
  });
}

TEST_CASE("yaml keys: flow mappings written by hand")
{
  using nested = std::map<std::string, yk_ints>;
  using lists  = std::map<std::string, std::vector<int>>;
  CHECK(
      yk_load<yk_ints>("{\"a\":1,'b':2, \"c\" : 3}\n")
      == yk_ints{
          {"a", 1},
          {"b", 2},
          {"c", 3}
  });
  CHECK(
      yk_load<yk_ints>("{http://h: 1, 12:30: 2, a:b\n: 3}\n")
      == yk_ints{
          {"http://h", 1},
          {"12:30",    2},
          {"a:b",      3}
  });
  CHECK(
      yk_load<nested>("{\"a\":{\"b\":1},c:{d: 2}}\n")
      == nested{
          {"a", {{"b", 1}}},
          {"c", {{"d", 2}}}
  });
  CHECK(
      yk_load<lists>("{\"a\":[1,2],b:[3]}\n")
      == lists{
          {"a", {1, 2}},
          {"b", {3}   }
  });
  CHECK(
      yk_load<yk_texts>("{a:, b:}\n")
      == yk_texts{
          {"a", ""},
          {"b", ""}
  });
}

TEST_CASE("yaml keys: a colon with no space after it does not end a key")
{
  constexpr auto hint =
      "YAML: expected ':' after the key 'a:1'. A ':' ends a key only with a space after it: 'a: 1'";
  yk_refuses<yk_ints>("a:1\n", hint);
  yk_refuses<yk_pair>("a:1\n", hint);
  yk_refuses<yk_ints>("{a:1}\n", hint);
  yk_refuses<yk_ints>("{b: 2, a:1}\n", hint);
  yk_refuses<yaml::value>("{a:1}\n", hint);
  yk_refuses<std::map<int, int>>(
      "1:2\n", "YAML: expected ':' after the key '1:2'. A ':' ends a key only with a space after "
               "it: '1: 2'");

  yk_refuses<yk_ints>(
      "http://h\n",
      "YAML: expected ':' after the key 'http://h'. A ':' ends a key only with a space after it");

  yk_refuses<yk_ints>("a\n", "YAML: expected ':' after the key 'a'");
  yk_refuses<yk_ints>("{a}\n", "YAML: expected ':' after the key 'a'");
  yk_refuses<yk_ints>("'a:1'\n", "YAML: expected ':' after the key 'a:1'");

  constexpr auto     opts = std::cw<yaml::read_options{.comments = true}>;
  yaml::deserializer commented{std::string_view{"a:1\n"}, opts};
  CHECK_THROWS_WITH_AS((void)commented.load_commented<yk_pair>(), hint, std::runtime_error);
}

TEST_CASE("yaml keys: a space and a hash end a key")
{
  constexpr auto message = "YAML: expected ':' after the key 'timeout'";
  yk_refuses<yk_ints>("timeout # seconds: 5\n", message);
  yk_refuses<yk_ints>("port: 1\ntimeout\t# seconds: 5\n", message);
  yk_refuses<yk_pair>("a: 1\ntimeout # seconds: 5\n", message);
  yk_refuses<yaml::value>("port: 1\ntimeout # seconds: 5\n", message);
  yk_refuses<std::map<std::string, yk_ints>>("m:\n  timeout # seconds: 5\n", message);
  yk_refuses<yk_ints>("{timeout # seconds: 5\n}\n", message);
  CHECK(yk_load<yaml::value>("timeout # seconds: 5\n") == yaml::value{std::string{"timeout"}});

  constexpr auto     skip = std::cw<yaml::read_options{.unknown_keys = serde::unknown_keys::skip}>;
  yaml::deserializer skipping{std::string_view{"a: 1\ntimeout # seconds: 5\n"}, skip};
  CHECK_THROWS_WITH_AS((void)skipping.load<yk_pair>(), message, std::runtime_error);
  constexpr auto     opts = std::cw<yaml::read_options{.comments = true}>;
  yaml::deserializer commented{std::string_view{"a: 1\ntimeout # seconds: 5\n"}, opts};
  CHECK_THROWS_WITH_AS((void)commented.load_commented<yk_pair>(), message, std::runtime_error);

  CHECK(
      yk_load<yk_ints>("{a # n: 1\n: 2, b: # c: 3\n 4}\n")
      == yk_ints{
          {"a", 2},
          {"b", 4}
  });
  CHECK(
      yk_load<yk_texts>("a#b: c#d # e: f\n'g #h': 'i #j' # k\n#l: m\n")
      == yk_texts{
          {"a#b",  "c#d" },
          {"g #h", "i #j"}
  });
}

TEST_CASE("yaml keys: a sequence entry is no text and no number")
{
  using texts            = std::map<std::string, std::optional<std::string>>;
  using numbers          = std::map<std::string, std::optional<int>>;
  constexpr auto message = "YAML: expected a scalar and found '- ', a sequence entry";
  for(const std::string text :
      {"k:\n- a\n", "k:\n  - a\n", "k:\n- 1\n", "k:\n-\n", "k: - a\n", "k:\n- \"q\"\n"})
  {
    yk_refuses<texts>(text, message);
    yk_refuses<numbers>(text, message);
  }
  yk_refuses<yk_texts>("k: - a\n", message);
  yk_refuses<std::vector<std::string>>("- - a\n", message);
  CHECK(
      yk_load<yk_texts>("a: -b\nc: '- d'\ne: f\n  - g\n")
      == yk_texts{
          {"a", "-b"   },
          {"c", "- d"  },
          {"e", "f - g"}
  });
}

struct yk_note
{
  std::string        text;
  std::optional<int> number;
  int                after = 0;

  bool operator==(yk_note const&) const = default;
};

TEST_CASE("yaml keys: a comment is no value")
{
  using optionals = std::map<std::string, std::optional<int>>;
  using rows      = std::vector<std::vector<int>>;
  CHECK(
      yk_load<yk_texts>("a: # b\nc: #d\ne: f#g\nh:\t# i\n  j # k\n")
      == yk_texts{
          {"a", ""   },
          {"c", ""   },
          {"e", "f#g"},
          {"h", "j"  }
  });
  CHECK(
      yk_load<optionals>("a: # b\nc: 1 # d\ne: # f")
      == optionals{
          {"a", std::nullopt},
          {"c", 1           },
          {"e", std::nullopt}
  });
  CHECK(
      yk_load<std::vector<std::string>>("- # a\n- b\n- #c\n")
      == std::vector<std::string>{"", "b", ""});
  CHECK(yk_load<rows>("- # a\n- - 1\n- # b\n  - 2\n") == rows{{}, {1}, {2}});
  CHECK(yk_load<yaml::value>("a: # b\n  c\n") == yk_object("a", yaml::value{std::string{"c"}}));
  using lists = std::map<std::string, std::optional<std::vector<int>>>;
  CHECK(
      yk_load<lists>("a: # b\n- 1\nc:\n- 2\nd: # e\n")
      == lists{
          {"a", std::vector{1}},
          {"c", std::vector{2}},
          {"d", std::nullopt  }
  });

  constexpr std::string_view text = "text: # one\nnumber: # two\nafter: 3 # three\n";
  yaml::deserializer         de{text, std::cw<yaml::read_options{.comments = true}>};
  const auto                 read = de.load_commented<yk_note>();
  CHECK(read.value == yk_note{"", std::nullopt, 3});
  CHECK_EQ(serde::comment(read.comments.text).trailing, "one");
  CHECK_EQ(serde::comment(read.comments.number).trailing, "two");
  CHECK_EQ(serde::comment(read.comments.after).trailing, "three");
}

TEST_CASE("yaml keys: a quoted key may touch its value in a block mapping too")
{
  CHECK(
      yk_load<yk_ints>("\"a\":1\n'b':2\n")
      == yk_ints{
          {"a", 1},
          {"b", 2}
  });
  CHECK(yk_load<yk_pair>("\"a\":1\n'b':2\n") == yk_pair{1, 2});
}

TEST_CASE("yaml keys: an unknown key with a colon is skipped")
{
  constexpr auto opts = std::cw<yaml::read_options{.unknown_keys = serde::unknown_keys::skip}>;
  for(std::string_view text :
      {"http://h:\n  it's: 1\na: 1\nx:y: 'z'\nb: 2\n",
       "{\"x\":{y:z: 1}, a: 1, http://h: [1], b: 2}"})
  {
    CHECK(yaml::deserializer{text, opts}.load<yk_pair>() == yk_pair{1, 2});
  }
}
