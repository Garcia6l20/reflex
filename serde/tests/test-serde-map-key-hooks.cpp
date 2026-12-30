#include <doctest/doctest.h>

import reflex.serde.bson;
import reflex.serde.json;
import reflex.serde.toml;
import reflex.serde.yaml;

import std;

using namespace reflex;
using namespace reflex::serde;

template <> struct reflex::serde::map_key<unsigned>
{
  static std::string to_text(unsigned key)
  {
    return std::format("{:#x}", key);
  }
  static std::optional<unsigned> from_text(std::string_view text)
  {
    if(not text.starts_with("0x"))
    {
      return std::nullopt;
    }
    unsigned key = 0;
    std::from_chars(text.data() + 2, text.data() + text.size(), key, 16);
    return key;
  }
};

template <> struct reflex::serde::map_key<bson::datetime>
{
  static std::string to_text(bson::datetime const& key)
  {
    return std::to_string(key.millis_since_epoch);
  }
  static bson::datetime from_text(std::string_view text)
  {
    bson::datetime key{};
    std::from_chars(text.data(), text.data() + text.size(), key.millis_since_epoch);
    return key;
  }
};

struct hk_less
{
  bool operator()(auto const& a, auto const& b) const
  {
    return serde::map_key<std::remove_cvref_t<decltype(a)>>::to_text(a)
         < serde::map_key<std::remove_cvref_t<decltype(b)>>::to_text(b);
  }
};

template <typename T> static std::string hk_text(auto make, T const& value)
{
  std::string out;
  auto        ser = make(out);
  ser.dump(value);
  return out;
}

template <typename Key>
static void hk_check(
    std::map<Key, int, hk_less> const& map,
    std::string const&                 json_text,
    std::string const&                 yaml_text,
    std::string const&                 toml_text)
{
  using map_type  = std::map<Key, int, hk_less>;
  const auto same = [&](map_type const& read) {
    CHECK_EQ(hk_text([](std::string& out) { return json::serializer{out}; }, read), json_text);
  };
  CHECK_EQ(hk_text([](std::string& out) { return yaml::serializer{out}; }, map), yaml_text);
  CHECK_EQ(hk_text([](std::string& out) { return toml::serializer{out}; }, map), toml_text);
  same(map);
  same(json::deserializer{json_text}.template load<map_type>());
  same(yaml::deserializer{yaml_text}.template load<map_type>());
  same(toml::deserializer{toml_text}.template load<map_type>());

  std::vector<std::byte> bytes;
  bson::serializer       ser{std::back_inserter(bytes)};
  ser.dump(map);
  same(bson::deserializer{bytes.begin(), bytes.end()}.template load<map_type>());
}

TEST_CASE("map key hooks: an integer")
{
  hk_check<unsigned>(
      {
          {7,  2},
          {64, 1}
  },
      R"({"0x40":1,"0x7":2})", "'0x40': 1\n'0x7': 2", "0x40 = 1\n0x7 = 2");
  CHECK_THROWS_WITH_AS(
      (void)(yaml::deserializer{std::string_view{"64: 1\n"}}.load<std::map<unsigned, int>>()),
      doctest::Contains("Key '64' is no unsigned int"), std::runtime_error);
  CHECK(
      yaml::deserializer{
          std::string_view{"0x40: 1\n"}
  }
          .load<std::map<unsigned, int>>()
      == std::map<unsigned, int>{{64, 1}});
}

TEST_CASE("map key hooks: a type with an Extended JSON form")
{
  hk_check<bson::datetime>(
      {
          {bson::datetime{5},  1},
          {bson::datetime{-7}, 2}
  },
      R"({"-7":2,"5":1})", "'-7': 2\n'5': 1", "-7 = 2\n5 = 1");
}
