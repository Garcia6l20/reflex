#include <doctest/doctest.h>

import reflex.serde.json;

import std;

using namespace reflex;
using namespace reflex::serde;

struct tr_label
{
  std::string text;

  constexpr bool operator==(tr_label const&) const = default;
};

template <typename InputIt, json::read_options Opts>
tr_label tag_invoke(
    tag_t<serde::deserialize>,
    json::deserializer<InputIt, Opts>& de,
    std::type_identity<tr_label>)
{
  return {de.template load<std::string>()};
}

struct tr_entry
{
  tr_label                   name;
  std::vector<int>           counts;
  std::optional<int>         limit;
  std::map<std::string, int> by_name;

  constexpr bool operator==(tr_entry const&) const = default;
};

static constexpr json::read_options tr_error{.trailing = serde::trailing::error};
static constexpr json::read_options tr_comments{
    .comments = true,
    .trailing = serde::trailing::error};
static constexpr json::read_options tr_comments_ignore{.comments = true};

static constexpr std::string_view tr_entry_text =
    R"({"name": "a", "counts": [1, 2, 3], "limit": 4, "by_name": {"x": 5}})";

static tr_entry tr_entry_value()
{
  return {
      {"a"},
      {1, 2, 3},
      4, {{"x", 5}}
  };
}

template <typename T, json::read_options Opts = tr_error> static T tr_load(std::string_view text)
{
  json::deserializer de{text, std::cw<Opts>};
  return de.template load<T>();
}

template <typename T, json::read_options Opts = tr_error>
static T tr_load_stream(std::string_view text)
{
  std::istringstream in{std::string{text}};
  json::deserializer de{in, std::cw<Opts>};
  return de.template load<T>();
}

template <typename T, json::read_options Opts = tr_error>
static void tr_check_rejected(std::string_view text)
{
  CAPTURE(text);
  CHECK_THROWS_WITH_AS(
      (void)(tr_load<T, Opts>(text)), "Unexpected text after the JSON value", std::runtime_error);
  CHECK_THROWS_WITH_AS(
      (void)(tr_load_stream<T, Opts>(text)), "Unexpected text after the JSON value",
      std::runtime_error);
}

TEST_CASE("json trailing: the default leaves what follows the value")
{
  static_assert(json::read_options{}.trailing == serde::trailing::ignore);

  SUBCASE("text that is no JSON")
  {
    json::deserializer de{std::string_view{"[1, 2] junk"}};
    CHECK_EQ(de.load<std::vector<int>>(), std::vector{1, 2});
    CHECK_FALSE(de.at_end());
  }
  SUBCASE("two values, one after the other")
  {
    json::deserializer de{std::string_view{"[1, 2][3]"}};
    CHECK_EQ(de.load<std::vector<int>>(), std::vector{1, 2});
    CHECK_EQ(de.load<std::vector<int>>(), std::vector{3});
    CHECK(de.at_end());
  }
  SUBCASE("two values with a space between them")
  {
    json::deserializer de{std::string_view{"[1, 2] [3]"}};
    CHECK_EQ(de.load<std::vector<int>>(), std::vector{1, 2});
    de.ltrim();
    CHECK_EQ(de.load<std::vector<int>>(), std::vector{3});
  }
}

template <typename T> static void tr_check_direct(std::string_view text, T const& expected)
{
  CAPTURE(text);
  json::deserializer whole{text, std::cw<tr_error>};
  CHECK_EQ(serde::deserialize(whole, std::type_identity<T>{}), expected);

  const std::string  longer = std::string{text} + " x";
  json::deserializer junk{longer, std::cw<tr_error>};
  CHECK_THROWS_WITH_AS(
      (void)serde::deserialize(junk, std::type_identity<T>{}),
      "Unexpected text after the JSON value", std::runtime_error);

  json::deserializer plain{longer};
  CHECK_EQ(serde::deserialize(plain, std::type_identity<T>{}), expected);
  CHECK_FALSE(plain.at_end());
}

TEST_CASE("json trailing: a deserialize call with a type is an outermost read")
{
  tr_check_direct("[1, 2]", std::vector{1, 2});
  tr_check_direct("[]", std::vector<int>{});
  tr_check_direct(tr_entry_text, tr_entry_value());
  tr_check_direct("12", 12);
  tr_check_direct(R"("a")", std::string{"a"});
  tr_check_direct(R"("a")", tr_label{"a"});
  tr_check_direct(
      R"({"x": 5})", std::map<std::string, int>{
                         {"x", 5}
  });
}

TEST_CASE("json trailing: error rejects text after the value")
{
  tr_check_rejected<std::vector<int>>("[1, 2] junk");
  tr_check_rejected<std::vector<int>>("[1, 2]]");
  tr_check_rejected<std::vector<int>>("[1, 2][3]");
  tr_check_rejected<std::vector<int>>("[]\n,");
  tr_check_rejected<tr_label>(R"("a" "b")");
  tr_check_rejected<int>("1 2");
  tr_check_rejected<std::optional<int>>("null null");
  tr_check_rejected<json::value>("{} {}");
  tr_check_rejected<tr_entry>(std::string{tr_entry_text} + "}");
}

TEST_CASE("json trailing: error takes a whole document, nested loads included")
{
  CHECK_EQ(tr_load<std::vector<int>>("[1, 2]"), std::vector{1, 2});
  CHECK_EQ(tr_load<std::vector<int>>("[1, 2] \t\r\n"), std::vector{1, 2});
  CHECK_EQ(tr_load<tr_label>(R"("a")"), tr_label{"a"});
  CHECK_EQ(tr_load<tr_entry>(tr_entry_text), tr_entry_value());
  CHECK_EQ(tr_load_stream<tr_entry>(std::string{tr_entry_text} + "\n"), tr_entry_value());
  CHECK_EQ(
      tr_load<std::vector<std::vector<tr_label>>>(R"([["a"], [], ["b", "c"]])"),
      std::vector<std::vector<tr_label>>{
          {{"a"}},
          {},
          {{"b"}, {"c"}}
  });

  constexpr std::string_view text = R"({"a\n": [1, {"b": null}], "c": "d"})";
  CHECK_EQ(
      std::format("{}", tr_load<json::value>(text)),
      std::format("{}", json::deserializer{text}.load<json::value>()));
}

TEST_CASE("json trailing: a deserialize call without a type is an outermost load")
{
  json::deserializer whole{std::string_view{"[1, [2]]"}, std::cw<tr_error>};
  CHECK_NOTHROW((void)serde::deserialize(whole));

  json::deserializer junk{std::string_view{"[1, [2]] 3"}, std::cw<tr_error>};
  CHECK_THROWS_WITH_AS(
      (void)serde::deserialize(junk), "Unexpected text after the JSON value", std::runtime_error);
}

TEST_CASE("json trailing: an exception inside a value leaves the next load outermost")
{
  json::deserializer de{std::string_view{R"([[1, x 7 8)"}, std::cw<tr_error>};
  CHECK_THROWS_WITH_AS(
      (void)de.load<std::vector<std::vector<int>>>(), "Failed to parse number", std::runtime_error);
  de.skip(1);
  de.ltrim();
  CHECK_THROWS_WITH_AS(
      (void)de.load<int>(), "Unexpected text after the JSON value", std::runtime_error);
  CHECK_EQ(de.load<int>(), 8);
}

TEST_CASE("json trailing: comments after the value")
{
  constexpr std::string_view text = "[1, 2] // one\n/* two */\n";

  CHECK_EQ(tr_load<std::vector<int>, tr_comments>(text), std::vector{1, 2});
  CHECK_EQ(tr_load_stream<std::vector<int>, tr_comments>(text), std::vector{1, 2});
  tr_check_rejected<std::vector<int>>(text);
  tr_check_rejected<std::vector<int>, tr_comments>("[1, 2] // one\n3");
}

TEST_CASE("json trailing: load_commented")
{
  const std::string text = "// head\n" + std::string{tr_entry_text} + "\n// foot\n";

  SUBCASE("the footer is kept, as with the default")
  {
    json::deserializer strict{text, std::cw<tr_comments>};
    json::deserializer plain{text, std::cw<tr_comments_ignore>};
    const auto         read     = strict.load_commented<tr_entry>();
    const auto         expected = plain.load_commented<tr_entry>();
    CHECK_EQ(read.value, tr_entry_value());
    CHECK_EQ(serde::comment(read.comments).footer, std::vector<std::string>{"foot"});
    CHECK(read.comments == expected.comments);
  }
  SUBCASE("text after the footer")
  {
    const std::string  longer = text + "{}";
    json::deserializer de{longer, std::cw<tr_comments>};
    CHECK_THROWS_WITH_AS(
        (void)de.load_commented<tr_entry>(), "Unexpected text after the JSON value",
        std::runtime_error);
  }
  SUBCASE("an exception leaves the next load outermost")
  {
    json::deserializer de{std::string_view{"[x 7 8"}, std::cw<tr_comments>};
    CHECK_THROWS_WITH_AS(
        (void)de.load_commented<std::vector<int>>(), "Failed to parse number", std::runtime_error);
    de.skip(1);
    CHECK_THROWS_WITH_AS(
        (void)de.load<int>(), "Unexpected text after the JSON value", std::runtime_error);
  }
}
