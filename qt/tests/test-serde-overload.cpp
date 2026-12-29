#include <doctest/doctest.h>

#include <reflex/qt/serde.hpp>
#include <reflex/serde/json.hpp>
#include <reflex/serde/yaml.hpp>

#include <QtCore/QString>

#include <map>
#include <string>
#include <type_traits>

namespace serde = reflex::serde;

template <typename Ser>
auto tag_invoke(reflex::tag_t<serde::serialize>, Ser& ser, QString const& value)
{
  return serde::serialize(ser, value.toUpper().toStdString());
}

template <typename De>
QString tag_invoke(reflex::tag_t<serde::deserialize>, De& de, std::type_identity<QString>)
{
  return QString::fromStdString(de.template load<std::string>()).toLower();
}

TEST_CASE("serde: a generic overload of the user for a QString, in every format")
{
  const std::map<std::string, QString> value{
      {"k", QStringLiteral("ab")}
  };
  std::string json;
  serde::json::serializer{json}.dump(value);
  CHECK(json == R"({"k":"AB"})");
  CHECK(serde::json::deserializer{json}.load<std::map<std::string, QString>>() == value);

  std::string yaml;
  serde::yaml::serializer{yaml}.dump(value);
  CHECK(yaml == "k: AB");
  CHECK(serde::yaml::deserializer{yaml}.load<std::map<std::string, QString>>() == value);
}
