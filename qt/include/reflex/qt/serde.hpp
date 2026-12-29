#pragma once

#include <reflex/serde.hpp>
#include <reflex/serde/bson_value.hpp>
#include <reflex/serde/toml_table.hpp>

#include <QtCore/qbytearray.h>
#include <QtCore/qbytearrayview.h>
#include <QtCore/qdatetime.h>
#include <QtCore/qflags.h>
#include <QtCore/qhash.h>
#include <QtCore/qlist.h>
#include <QtCore/qmap.h>
#include <QtCore/qset.h>
#include <QtCore/qstring.h>
#include <QtCore/qstringconverter.h>
#include <QtCore/qtimezone.h>
#include <QtCore/qurl.h>
#include <QtCore/quuid.h>

#include <algorithm>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <meta>
#include <optional>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace reflex::qt::detail
{
/** @brief a format whose values are texts, with no list, no map and no null */
template <typename Backend>
inline constexpr bool text_only_v = Backend::format_name == "XML" or Backend::format_name == "CSV";

/** @brief a format with a null of its own */
template <typename Backend>
inline constexpr bool has_null_v = not text_only_v<Backend> and Backend::format_name != "TOML";

inline std::string utf8(QString const& text)
{
  const QByteArray bytes = text.toUtf8();
  return std::string(bytes.constData(), static_cast<std::size_t>(bytes.size()));
}

/** @brief @p text with all its characters, a leading U+FEFF too, which `QString::fromUtf8` drops */
inline QString from_utf8(std::string_view text)
{
  QStringDecoder decoder{
      QStringDecoder::Utf8,
      QStringDecoder::Flag::ConvertInitialBom | QStringDecoder::Flag::Stateless};
  return decoder.decode(QByteArrayView{text.data(), static_cast<qsizetype>(text.size())});
}

/** @brief @p value in ISO 8601, with milliseconds and the offset from UTC */
inline QString iso_form(QDateTime const& value)
{
  constexpr int minute = 60;
  return value.toOffsetFromUtc(value.offsetFromUtc() / minute * minute).toString(Qt::ISODateWithMs);
}

inline QString iso_form(QDate value)
{
  return value.toString(Qt::ISODate);
}

inline QString iso_form(QTime value)
{
  return value.toString(Qt::ISODateWithMs);
}

inline void from_iso_form(QString const& text, QDateTime& value)
{
  value = QDateTime::fromString(text, Qt::ISODateWithMs);
}

inline void from_iso_form(QString const& text, QDate& value)
{
  value = QDate::fromString(text, Qt::ISODate);
  if(iso_form(value) != text)
  {
    value = {};
  }
}

inline void from_iso_form(QString const& text, QTime& value)
{
  value = QTime::fromString(text, Qt::ISODateWithMs);
}

/** @throws std::runtime_error when @p value has no text, for a year without four digits */
template <typename T> std::string iso_text(T const& value)
{
  const QString text = iso_form(value);
  if(text.isEmpty())
  {
    throw std::runtime_error(
        std::format(
            "A {} that is invalid, or of a year without four digits, has no ISO 8601 text",
            display_string_of(^^T)));
  }
  return utf8(text);
}

/** @throws std::runtime_error when @p text is no @p T */
template <typename T> T from_iso_text(std::string_view text)
{
  T value;
  from_iso_form(from_utf8(text), value);
  if(not value.isValid())
  {
    throw std::runtime_error(
        std::format("'{}' is no {} in ISO 8601", text, display_string_of(^^T)));
  }
  return value;
}

/** @throws std::runtime_error when @p text is no URL */
inline QUrl from_url_text(std::string_view text)
{
  QUrl value{from_utf8(text), QUrl::StrictMode};
  if(not value.isValid() and not text.empty())
  {
    throw std::runtime_error(std::format("'{}' is no URL: {}", text, utf8(value.errorString())));
  }
  return value;
}

/** @throws std::runtime_error when @p value is invalid and not empty, since it has no text */
inline std::string url_text(QUrl const& value)
{
  if(not value.isValid() and not value.isEmpty())
  {
    throw std::runtime_error(
        std::format("An invalid QUrl has no text: {}", utf8(value.errorString())));
  }
  return utf8(value.toString(QUrl::FullyEncoded));
}

inline std::string uuid_text(QUuid const& value)
{
  return utf8(value.toString(QUuid::WithoutBraces));
}

/** @throws std::runtime_error when @p text is no UUID, with braces or without */
inline QUuid from_uuid_text(std::string_view text)
{
  const bool  braces = text.starts_with('{') and text.ends_with('}');
  const auto  digits = braces ? text.substr(1, text.size() - 2) : text;
  const QUuid value  = QUuid::fromString(from_utf8(digits));
  if(from_utf8(digits).compare(value.toString(QUuid::WithoutBraces), Qt::CaseInsensitive) != 0)
  {
    throw std::runtime_error(std::format("'{}' is no UUID", text));
  }
  return value;
}

/** @brief the BSON subtype of a UUID in the byte order of RFC 4122 */
inline constexpr std::byte uuid_subtype{4};

template <typename Ser, typename T> auto write_iso(Ser& ser, T const& value)
{
  if(value.isValid())
  {
    return serde::serialize(ser, iso_text(value));
  }
  if constexpr(has_null_v<Ser>)
  {
    return serde::serialize(ser, poly::null);
  }
  else
  {
    return serde::serialize(ser, std::string{});
  }
}

template <typename T, typename De> T read_iso(De& de)
{
  if constexpr(has_null_v<De>)
  {
    const auto text = de.template load<std::optional<std::string>>();
    return text ? from_iso_text<T>(*text) : T{};
  }
  else
  {
    const auto text = de.template load<std::string>();
    return text.empty() ? T{} : from_iso_text<T>(text);
  }
}

/** @brief an enumerator of a flags type */
struct flag_name
{
  char const*   name = nullptr;
  std::uint64_t bits = 0;
};

template <typename Enum> inline constexpr std::uint64_t bits_of(typename QFlags<Enum>::Int value)
{
  return static_cast<std::make_unsigned_t<typename QFlags<Enum>::Int>>(value);
}

template <typename Enum> consteval std::vector<flag_name> flag_names()
{
  std::vector<flag_name> names;
  template for(constexpr auto e : define_static_array(enumerators_of(^^Enum)))
  {
    names.push_back(
        {std::define_static_string(identifier_of(e)),
         bits_of<Enum>(static_cast<typename QFlags<Enum>::Int>(extract<Enum>(constant_of(e))))});
  }
  return names;
}

/** @brief the names of the bits of @p flags, in the order of the enumerators
 *
 * An enumerator of several bits is named only for a bit that has no name of its own.
 *
 * @throws std::runtime_error when a bit has no name
 */
template <typename Enum> std::vector<std::string> names_of(QFlags<Enum> flags)
{
  static constexpr auto all   = std::define_static_array(flag_names<Enum>());
  const std::uint64_t   value = bits_of<Enum>(flags.toInt());
  std::uint64_t         left  = value;
  std::vector<bool>     named(all.size());
  for(const bool single : {true, false})
  {
    for(std::size_t i = 0; i < all.size(); ++i)
    {
      const std::uint64_t bits = all[i].bits;
      if(std::has_single_bit(bits) == single and (value & bits) == bits and (left & bits) != 0)
      {
        named[i] = true;
        left &= ~bits;
      }
    }
  }
  if(left != 0)
  {
    throw std::runtime_error(
        std::format(
            "The bits {:#x} of a QFlags<{}> have no name", left,
            display_string_of(dealias(^^Enum))));
  }
  std::vector<std::string> names;
  for(std::size_t i = 0; i < all.size(); ++i)
  {
    if(named[i])
    {
      names.emplace_back(all[i].name);
    }
  }
  return names;
}

/** @throws std::runtime_error when @p name is no enumerator of @p Enum */
template <typename Enum> QFlags<Enum> flag_named(std::string_view name)
{
  template for(constexpr auto e : define_static_array(enumerators_of(^^Enum)))
  {
    if(name == identifier_of(e))
    {
      constexpr Enum value = extract<Enum>(constant_of(e));
      return QFlags<Enum>{value};
    }
  }
  throw std::runtime_error(
      std::format("'{}' is no flag of {}", name, display_string_of(dealias(^^Enum))));
}

template <typename Set> consteval std::string no_set_error(std::string_view format)
{
  return std::string(display_string_of(dealias(^^Set)))
       + " has no form in "
       + std::string(format)
       + (format == "CSV" ? ", where a cell holds no list, a QList neither. Write a row for each"
                            " element"
                          : ", where only a sequence is a list. Use a QList");
}

template <typename Map> consteval std::string no_map_error(std::string_view format)
{
  return std::string(display_string_of(dealias(^^Map)))
       + " has no form in "
       + std::string(format)
       + ", which has no maps in serde. "
       + (format == "CSV" ? "Write a row for each entry"
                          : "Use a QList of a struct with a key and a value");
}

template <typename T>
concept ordered_c = requires(T const& a, T const& b) {
  { a < b } -> std::convertible_to<bool>;
};

template <typename Hash> consteval std::string no_order_error()
{
  return std::string(display_string_of(dealias(^^Hash)))
       + " needs an operator< for its keys, whose order is the one of the entries in a document";
}
} // namespace reflex::qt::detail

namespace reflex::serde
{
template <> inline constexpr bool is_single_value<QString>   = true;
template <> inline constexpr bool is_single_value<QDateTime> = true;
template <> inline constexpr bool is_single_value<QDate>     = true;
template <> inline constexpr bool is_single_value<QTime>     = true;
template <> inline constexpr bool is_single_value<QUrl>      = true;
template <> inline constexpr bool is_single_value<QUuid>     = true;

template <typename Enum> inline constexpr bool is_single_value<QFlags<Enum>> = true;

template <typename T> inline constexpr bool is_single_value<QSet<T>> = true;

template <typename Key, typename Value>
inline constexpr bool is_single_value<QMap<Key, Value>> = true;

template <typename Key, typename Value>
inline constexpr bool is_single_value<QHash<Key, Value>> = true;

template <typename Key, typename Value>
inline constexpr bool toml::is_table<QMap<Key, Value>> = true;

template <typename Key, typename Value>
inline constexpr bool toml::is_table<QHash<Key, Value>> = true;

template <typename Key, typename Value>
inline constexpr bool toml::detail::is_library_table<QMap<Key, Value>> = true;

template <typename Key, typename Value>
inline constexpr bool toml::detail::is_library_table<QHash<Key, Value>> = true;

/** @brief a `QString` as a map key, its UTF-8 text */
template <> struct map_key<QString>
{
  static std::string to_text(QString const& key)
  {
    return qt::detail::utf8(key);
  }
  static QString from_text(std::string_view text)
  {
    return qt::detail::from_utf8(text);
  }
};

/** @brief a `QDate` as a map key, its ISO 8601 text. An invalid one throws */
template <> struct map_key<QDate>
{
  static std::string to_text(QDate const& key)
  {
    return qt::detail::iso_text(key);
  }
  static QDate from_text(std::string_view text)
  {
    return qt::detail::from_iso_text<QDate>(text);
  }
};

/** @brief a `QTime` as a map key, its ISO 8601 text. An invalid one throws */
template <> struct map_key<QTime>
{
  static std::string to_text(QTime const& key)
  {
    return qt::detail::iso_text(key);
  }
  static QTime from_text(std::string_view text)
  {
    return qt::detail::from_iso_text<QTime>(text);
  }
};

/** @brief a `QUrl` as a map key, its fully encoded text */
template <> struct map_key<QUrl>
{
  static std::string to_text(QUrl const& key)
  {
    return qt::detail::url_text(key);
  }
  static QUrl from_text(std::string_view text)
  {
    return qt::detail::from_url_text(text);
  }
};

/** @brief a `QUuid` as a map key, its text without braces */
template <> struct map_key<QUuid>
{
  static std::string to_text(QUuid const& key)
  {
    return qt::detail::uuid_text(key);
  }
  static QUuid from_text(std::string_view text)
  {
    return qt::detail::from_uuid_text(text);
  }
};

/** @brief a `QString` as UTF-8 text */
template <typename Ser> auto tag_invoke(tag_default_t<serialize>, Ser& ser, QString const& value)
{
  return serialize(ser, qt::detail::utf8(value));
}

template <typename De>
QString tag_invoke(tag_default_t<deserialize>, De& de, std::type_identity<QString>)
{
  return qt::detail::from_utf8(de.template load<std::string>());
}

/** @brief a `QDateTime` as ISO 8601 text with milliseconds and offset, in BSON as its date
 *
 * An invalid one is null, and an empty text where the format has no null. BSON keeps the instant
 * alone, and gives it back in UTC.
 *
 * @throws std::runtime_error when the year has no four digits, but in BSON
 */
template <typename Ser> auto tag_invoke(tag_default_t<serialize>, Ser& ser, QDateTime const& value)
{
  if constexpr(Ser::format_name == "BSON")
  {
    if(value.isValid())
    {
      return serialize(ser, bson::datetime{value.toMSecsSinceEpoch()});
    }
  }
  return qt::detail::write_iso(ser, value);
}

template <typename De>
QDateTime tag_invoke(tag_default_t<deserialize>, De& de, std::type_identity<QDateTime>)
{
  if constexpr(De::format_name == "BSON")
  {
    const auto value = de.template load<std::optional<bson::datetime>>();
    return value ? QDateTime::fromMSecsSinceEpoch(value->millis_since_epoch, QTimeZone::UTC)
                 : QDateTime{};
  }
  else
  {
    return qt::detail::read_iso<QDateTime>(de);
  }
}

/** @brief a `QDate` as ISO 8601 text, null or empty as a `QDateTime` when invalid */
template <typename Ser> auto tag_invoke(tag_default_t<serialize>, Ser& ser, QDate const& value)
{
  return qt::detail::write_iso(ser, value);
}

template <typename De>
QDate tag_invoke(tag_default_t<deserialize>, De& de, std::type_identity<QDate>)
{
  return qt::detail::read_iso<QDate>(de);
}

/** @brief a `QTime` as ISO 8601 text with milliseconds, null or empty as a `QDateTime` when invalid
 */
template <typename Ser> auto tag_invoke(tag_default_t<serialize>, Ser& ser, QTime const& value)
{
  return qt::detail::write_iso(ser, value);
}

template <typename De>
QTime tag_invoke(tag_default_t<deserialize>, De& de, std::type_identity<QTime>)
{
  return qt::detail::read_iso<QTime>(de);
}

/** @brief a `QUrl` as its fully encoded text, a password in it included
 *
 * @throws std::runtime_error when it is invalid and not empty
 */
template <typename Ser> auto tag_invoke(tag_default_t<serialize>, Ser& ser, QUrl const& value)
{
  return serialize(ser, qt::detail::url_text(value));
}

template <typename De> QUrl tag_invoke(tag_default_t<deserialize>, De& de, std::type_identity<QUrl>)
{
  return qt::detail::from_url_text(de.template load<std::string>());
}

/** @brief a `QUuid` as text without braces, in BSON as a binary of subtype 4 */
template <typename Ser> auto tag_invoke(tag_default_t<serialize>, Ser& ser, QUuid const& value)
{
  if constexpr(Ser::format_name == "BSON")
  {
    const QByteArray bytes = value.toRfc4122();
    const auto       data  = std::as_bytes(std::span{bytes.constData(), std::size_t(bytes.size())});
    return serialize(
        ser, bson::binary{
                 qt::detail::uuid_subtype, {data.begin(), data.end()}
    });
  }
  else
  {
    return serialize(ser, qt::detail::uuid_text(value));
  }
}

template <typename De>
QUuid tag_invoke(tag_default_t<deserialize>, De& de, std::type_identity<QUuid>)
{
  if constexpr(De::format_name == "BSON")
  {
    const auto value = de.template load<bson::binary>();
    if(value.subtype != qt::detail::uuid_subtype or value.data.size() != sizeof(QUuid))
    {
      throw std::runtime_error("A QUuid is a BSON binary of 16 bytes and subtype 4");
    }
    return QUuid::fromRfc4122(
        QByteArrayView{value.data.data(), static_cast<qsizetype>(value.data.size())});
  }
  else
  {
    return qt::detail::from_uuid_text(de.template load<std::string>());
  }
}

/** @brief a `QFlags` as the list of the names of its flags, in XML and CSV as `a|b`
 *
 * @throws std::runtime_error when a bit has no name
 */
template <typename Ser, typename Enum>
auto tag_invoke(tag_default_t<serialize>, Ser& ser, QFlags<Enum> const& value)
{
  const auto names = qt::detail::names_of(value);
  if constexpr(qt::detail::text_only_v<Ser>)
  {
    return serialize(ser, names | std::views::join_with('|') | std::ranges::to<std::string>());
  }
  else
  {
    return serialize(ser, names);
  }
}

template <typename De, typename Enum>
QFlags<Enum> tag_invoke(tag_default_t<deserialize>, De& de, std::type_identity<QFlags<Enum>>)
{
  QFlags<Enum> value;
  if constexpr(qt::detail::text_only_v<De>)
  {
    const auto text = de.template load<std::string>();
    if(not text.empty())
    {
      for(auto const& name : text | std::views::split('|'))
      {
        value |= qt::detail::flag_named<Enum>(std::string_view(name));
      }
    }
  }
  else
  {
    for(std::string const& name : de.template load<std::vector<std::string>>())
    {
      value |= qt::detail::flag_named<Enum>(name);
    }
  }
  return value;
}

/** @brief a `QSet` as a list, in the order of `<` when the elements have one */
template <typename Ser, typename T>
auto tag_invoke(tag_default_t<serialize>, Ser& ser, QSet<T> const& value)
{
  static_assert(
      not qt::detail::text_only_v<Ser>, qt::detail::no_set_error<QSet<T>>(Ser::format_name));
  QList<T> elements{value.begin(), value.end()};
  if constexpr(qt::detail::ordered_c<T>)
  {
    std::ranges::sort(elements, [](T const& a, T const& b) { return a < b; });
  }
  return serialize(ser, elements);
}

template <typename De, typename T>
QSet<T> tag_invoke(tag_default_t<deserialize>, De& de, std::type_identity<QSet<T>>)
{
  static_assert(
      not qt::detail::text_only_v<De>, qt::detail::no_set_error<QSet<T>>(De::format_name));
  const auto elements = de.template load<QList<T>>();
  return QSet<T>{elements.begin(), elements.end()};
}

/** @brief a `QMap` as a map, whose keys follow the rules of serde for map keys */
template <typename Ser, typename Key, typename Value>
auto tag_invoke(tag_default_t<serialize>, Ser& ser, QMap<Key, Value> const& value)
{
  static_assert(
      not qt::detail::text_only_v<Ser>,
      qt::detail::no_map_error<QMap<Key, Value>>(Ser::format_name));
  return serialize(ser, value.toStdMap());
}

template <typename De, typename Key, typename Value>
QMap<Key, Value>
    tag_invoke(tag_default_t<deserialize>, De& de, std::type_identity<QMap<Key, Value>>)
{
  static_assert(
      not qt::detail::text_only_v<De>, qt::detail::no_map_error<QMap<Key, Value>>(De::format_name));
  return QMap<Key, Value>(de.template load<std::map<Key, Value>>());
}

/** @brief a `QHash` as a map, in the order of its keys for the same hash to give the same text */
template <typename Ser, typename Key, typename Value>
auto tag_invoke(tag_default_t<serialize>, Ser& ser, QHash<Key, Value> const& value)
{
  static_assert(
      not qt::detail::text_only_v<Ser>,
      qt::detail::no_map_error<QHash<Key, Value>>(Ser::format_name));
  static_assert(qt::detail::ordered_c<Key>, qt::detail::no_order_error<QHash<Key, Value>>());
  const auto entries = value.asKeyValueRange();
  return serialize(ser, std::map<Key, Value>(entries.begin(), entries.end()));
}

template <typename De, typename Key, typename Value>
QHash<Key, Value>
    tag_invoke(tag_default_t<deserialize>, De& de, std::type_identity<QHash<Key, Value>>)
{
  static_assert(
      not qt::detail::text_only_v<De>,
      qt::detail::no_map_error<QHash<Key, Value>>(De::format_name));
  static_assert(qt::detail::ordered_c<Key>, qt::detail::no_order_error<QHash<Key, Value>>());
  QHash<Key, Value> value;
  for(auto& [key, entry] : de.template load<std::map<Key, Value>>())
  {
    value.insert(key, std::move(entry));
  }
  return value;
}
} // namespace reflex::serde
