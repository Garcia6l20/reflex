#include <doctest/doctest.h>

#include <reflex/qt.hpp>
#include <reflex/qt/serde.hpp>
#include <reflex/serde/bson.hpp>
#include <reflex/serde/csv.hpp>
#include <reflex/serde/json.hpp>
#include <reflex/serde/toml.hpp>
#include <reflex/serde/xml.hpp>
#include <reflex/serde/yaml.hpp>

#include <QtCore/QDateTime>
#include <QtCore/QFlags>
#include <QtCore/QHash>
#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QSet>
#include <QtCore/QString>
#include <QtCore/QTimeZone>
#include <QtCore/QUrl>
#include <QtCore/QUuid>

#include <cstddef>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace qt    = reflex::qt;
namespace serde = reflex::serde;

namespace shop
{
enum class effect
{
  none   = 0,
  slow   = 1,
  splash = 2,
  chill  = 3,
  heavy  = 4 | 8,
  last   = int(0x80000000),
};
using effects = QFlags<effect>;

enum class kind
{
  gun,
  mortar,
};

struct[[= qt::publish]] offer
{
  [[= qt::prop{}]] int       price = 0;
  [[= qt::prop{}]] QString   name;
  [[= qt::prop{}]] QDateTime until;
  [[= qt::prop{}]] effects   does;
  std::optional<QString>     note;
  int                        last = 0;

  bool operator==(offer const&) const = default;
};

struct catalog
{
  int                                          first = 0;
  offer                                        best;
  QList<offer>                                 offers;
  QList<QString>                               tags;
  QList<QDateTime>                             dates;
  QList<effects>                               all;
  QMap<QString, int>                           stock;
  QMap<int, QString>                           by_number;
  QMap<kind, offer>                            by_kind;
  QHash<QString, QDateTime>                    seen;
  QMap<QString, QMap<int, int>>                nested;
  std::map<QString, effects>                   plain;
  std::optional<QDateTime>                     opened;
  std::optional<effects>                       maybe;
  std::optional<QMap<QString, QList<QString>>> groups;
  int                                          last = 0;

  bool operator==(catalog const&) const = default;
};
} // namespace shop

namespace [[= qt::publish]] shelf
{
enum class kind
{
  gun,
  mortar
};
enum trait
{
  slow   = 1,
  splash = 2
};
using traits = QFlags<trait>;

struct tower : qt::gadget<tower>
{
  [[= qt::prop{}]] traits          does;
  [[= qt::prop{}]] QMap<kind, int> sold;

  bool operator==(tower const& o) const
  {
    return does == o.does and sold == o.sold;
  }
};
} // namespace shelf

using shop::effect;
using shop::effects;

static QDateTime moment(int offset = 3600)
{
  return QDateTime{
      QDate{2026, 12, 28},
      QTime{7, 15, 0, 42},
      QTimeZone::fromSecondsAheadOfUtc(offset)
  };
}

static char const* no_iso_text(std::string_view type)
{
  static std::string text;
  text = "A "
       + std::string{type}
       + " that is invalid, or of a year without four digits, has no ISO 8601 text";
  return text.c_str();
}

static QString odd_text()
{
  return QString::fromUtf8("a \"q\" \\ \xc3\xa9 \xf0\x9f\x8e\xae <&> | , ' #\n\tb: c");
}

static shop::offer full_offer()
{
  return {5, odd_text(), moment(), effects{effect::slow} | effect::splash, QStringLiteral("n"), 7};
}

static shop::catalog full_catalog()
{
  const shop::offer full = full_offer();
  return {
      .first  = 1,
      .best   = full,
      .offers = {full, {}},
      .tags   = {odd_text(), {}, QStringLiteral("null")},
      .dates  = {moment(), {}, moment(0)},
      .all    = {effects{effect::heavy}, {}},
      .stock = {{odd_text(), 1}, {{}, 2}, {QStringLiteral("12:30"), 3}, {QStringLiteral("a.b"), 4}},
      .by_number = {{-1, QStringLiteral("x")}, {10, {}}},
      .by_kind   = {{shop::kind::mortar, full}, {shop::kind::gun, {}}},
      .seen      = {{QStringLiteral("z"), moment()}, {QStringLiteral("a"), {}}},
      .nested    = {{QStringLiteral("m"), {{1, 2}, {3, 4}}}, {QStringLiteral("e"), {}}},
      .plain     = {{QStringLiteral("p"), effect::slow}},
      .opened    = moment(-19800),
      .maybe     = effects{effect::last},
      .groups    = QMap<QString, QList<QString>>{{QStringLiteral("g"), {QStringLiteral("h")}}},
      .last      = 9,
  };
}

static constexpr auto to_json = [](std::string& out) { return serde::json::serializer{out}; };
static constexpr auto to_yaml = [](std::string& out) { return serde::yaml::serializer{out}; };
static constexpr auto to_toml = [](std::string& out) { return serde::toml::serializer{out}; };
static constexpr auto to_xml  = [](std::string& out) { return serde::xml::serializer{out}; };
static constexpr auto to_csv  = [](std::string& out) { return serde::csv::serializer{out}; };

template <typename T> static std::string dump(auto make, T const& value)
{
  std::string out;
  auto        ser = make(out);
  ser.dump(value);
  return out;
}

template <typename T> static T from_json(std::string const& text)
{
  std::istringstream stream{text};
  const T            streamed = serde::json::deserializer{stream}.template load<T>();
  const T            read = serde::json::deserializer{std::string_view{text}}.template load<T>();
  CHECK(streamed == read);
  return read;
}

template <typename T> static T from_yaml(std::string const& text)
{
  return serde::yaml::deserializer{std::string_view{text}}.template load<T>();
}

template <typename T> static T from_toml(std::string const& text)
{
  return serde::toml::deserializer{std::string_view{text}}.template load<T>();
}

template <typename T> static T from_xml(std::string const& text)
{
  return serde::xml::deserializer{std::string_view{text}}.template load<T>();
}

template <typename T> static T from_csv(std::string const& text)
{
  return serde::csv::deserializer{std::string_view{text}}.template load<T>();
}

template <typename T> static std::vector<std::byte> to_bson(T const& value)
{
  std::vector<std::byte> out;
  serde::bson::serializer{out}.dump(value);
  return out;
}

template <typename T> static T from_bson(std::vector<std::byte> const& data)
{
  return serde::bson::deserializer{data.begin(), data.end()}.template load<T>();
}

template <typename T> static void check_text_formats(T const& value)
{
  const auto json = dump(to_json, value);
  const auto yaml = dump(to_yaml, value);
  CAPTURE(json);
  CAPTURE(yaml);
  CHECK(from_json<T>(json) == value);
  CHECK(from_yaml<T>(yaml) == value);
}

template <typename T> static void check_all_with_maps(T const& value)
{
  check_text_formats(value);
  CHECK(from_toml<T>(dump(to_toml, value)) == value);
  CHECK(from_bson<T>(to_bson(value)) == value);
}

TEST_CASE("serde: a struct of Qt types, in the formats with maps")
{
  check_all_with_maps(full_catalog());
  check_all_with_maps(shop::catalog{});
}

TEST_CASE("serde: a struct of Qt types, in XML and CSV")
{
  const QList<shop::offer> offers{full_offer(), {}};
  for(shop::offer const& one : offers)
  {
    CHECK(from_xml<shop::offer>(dump(to_xml, one)) == one);
  }
  CHECK(from_csv<QList<shop::offer>>(dump(to_csv, offers)) == offers);

  const shop::offer simple{
      1, QStringLiteral("a"), moment(), effects{effect::slow} | effect::splash, {}, 2};
  CHECK(
      dump(to_xml, simple)
      == "<offer><price>1</price><name>a</name><until>2026-12-28T07:15:00.042+01:00</until>"
         "<does>slow|splash</does><last>2</last></offer>");
  CHECK(
      dump(to_csv, QList{simple})
      == "price,name,until,does,note,last\r\n"
         "1,a,2026-12-28T07:15:00.042+01:00,slow|splash,,2\r\n");
}

struct lists
{
  QList<QString>   names;
  QList<QDateTime> dates;
  QList<effects>   flags;

  bool operator==(lists const&) const = default;
};

TEST_CASE("serde: lists of Qt types in XML")
{
  const lists value{
      {odd_text(),            {}},
      {moment(),              {}},
      {effects{effect::slow}, {}}
  };
  CHECK(from_xml<lists>(dump(to_xml, value)) == value);
}

TEST_CASE("serde: Qt types as the root")
{
  check_text_formats(odd_text());
  check_text_formats(QString{});
  check_text_formats(moment());
  check_text_formats(QDateTime{});
  check_text_formats(effects{effect::slow} | effect::splash);
  check_text_formats(effects{});
  check_text_formats(QList<QDateTime>{moment(), {}});
  check_text_formats(std::optional<QString>{});
  check_text_formats(std::optional<QString>{QStringLiteral("null and void")});
  check_text_formats(std::optional<QString>{QStringLiteral("null")});
  check_all_with_maps(
      QMap<QString, int>{
          {odd_text(), 1},
          {{},         2}
  });
  check_all_with_maps(
      QHash<QString, QString>{
          {QStringLiteral("a"), odd_text()}
  });
  check_all_with_maps(
      QMap<QString, shop::offer>{
          {QStringLiteral("a"), full_offer()}
  });
}

TEST_CASE("serde: the enumerations of a published namespace read back in every format")
{
  shelf::tower tower;
  tower.does = shelf::traits{shelf::slow} | shelf::splash;
  tower.sold = {{shelf::kind::mortar, 3}};
  CHECK(dump(to_json, tower) == R"({"does":["slow","splash"],"sold":{"mortar":3}})");
  check_text_formats(tower);
}

TEST_CASE("serde: the text of each Qt type")
{
  CHECK(dump(to_json, QStringLiteral("a\"b")) == R"("a\"b")");
  CHECK(dump(to_json, moment()) == R"("2026-12-28T07:15:00.042+01:00")");
  CHECK(dump(to_json, moment(0)) == R"("2026-12-28T07:15:00.042Z")");
  CHECK(dump(to_json, QDateTime{}) == "null");
  CHECK(dump(to_json, effects{effect::splash} | effect::slow) == R"(["slow","splash"])");
  CHECK(dump(to_json, effects{}) == "[]");
  CHECK(
      dump(
          to_json,
          QMap<int, int>{
              {2,  3},
              {-1, 4}
  })
      == R"({"-1":4,"2":3})");
  CHECK(
      dump(
          to_json,
          QMap<shop::kind, bool>{
              {shop::kind::mortar, true}
  })
      == R"({"mortar":true})");
  CHECK(
      dump(
          to_json,
          QHash<int, int>{
              {3,  0},
              {1,  0},
              {10, 0},
              {2,  0}
  })
      == R"({"1":0,"2":0,"3":0,"10":0})");
  CHECK(
      dump(
          to_toml,
          std::map<std::string, QDateTime>{
              {"t", {}}
  })
      == "t = \"\"");
}

TEST_CASE("serde: a QDateTime")
{
  SUBCASE("a named zone becomes its offset, and the instant stays")
  {
    const QTimeZone zone{"Europe/Paris"};
    REQUIRE(zone.isValid());
    const QDateTime summer{
        QDate{2026, 7, 1},
        QTime{12, 0},
        zone
    };
    CHECK(dump(to_json, summer) == R"("2026-07-01T12:00:00.000+02:00")");
    CHECK(from_json<QDateTime>(dump(to_json, summer)) == summer);
    const QDateTime old{
        QDate{1890, 1, 1},
        QTime{12, 0},
        zone
    };
    REQUIRE(old.offsetFromUtc() % 60 != 0);
    CHECK(from_json<QDateTime>(dump(to_json, old)) == old);
  }
  SUBCASE("BSON keeps the instant, as its own date type")
  {
    const auto data = to_bson(
        std::map<std::string, QDateTime>{
            {"t", moment()}
    });
    CHECK(
        from_bson<std::map<std::string, serde::bson::datetime>>(data)["t"].millis_since_epoch
        == moment().toMSecsSinceEpoch());
    const auto back = from_bson<std::map<std::string, QDateTime>>(data)["t"];
    CHECK(back == moment());
    CHECK(back.timeSpec() == Qt::UTC);
    const QDateTime far{
        QDate{12026, 1, 1},
        QTime{0, 0},
        QTimeZone::UTC
    };
    CHECK(
        from_bson<QMap<QString, QDateTime>>(to_bson(
                                                QMap<QString, QDateTime>{
                                                    {{}, far}
    }))
            .first()
        == far);
  }
  SUBCASE("other ways to write one")
  {
    CHECK(from_json<QDateTime>(R"("2026-12-28T06:15:00.042Z")") == moment());
    CHECK(
        from_json<QDateTime>(R"("2026-12-28T07:15:00")")
        == QDateTime{
            QDate{2026, 12, 28},
            QTime{7, 15}
    });
    CHECK(
        from_toml<std::map<std::string, QDateTime>>("t = 2026-12-28T06:15:00.042Z\n")["t"]
        == moment());
  }
  SUBCASE("text that is no date, and a date with no text")
  {
    CHECK_THROWS_WITH_AS(
        (void)from_json<QDateTime>(R"("tomorrow")"), "'tomorrow' is no QDateTime in ISO 8601",
        std::runtime_error);
    CHECK_THROWS_AS((void)from_json<QDateTime>(R"("")"), std::runtime_error);
    CHECK_THROWS_WITH_AS(
        (void)dump(
            to_json,
            QDateTime{
                QDate{10000, 1, 1},
                QTime{0, 0},
                QTimeZone::UTC
    }),
        no_iso_text("QDateTime"), std::runtime_error);
  }
}

TEST_CASE("serde: a QFlags")
{
  SUBCASE("several bits are named for a bit with no name of its own")
  {
    CHECK(dump(to_json, effects{effect::chill}) == R"(["slow","splash"])");
    CHECK(dump(to_json, effects{effect::heavy} | effect::slow) == R"(["slow","heavy"])");
    CHECK(dump(to_json, effects{effect::last}) == R"(["last"])");
    CHECK(from_json<effects>(R"(["chill"])") == (effects{effect::slow} | effect::splash));
    CHECK(from_json<effects>(R"(["none"])") == effects{});
  }
  SUBCASE("a bit with no name")
  {
    CHECK_THROWS_WITH_AS(
        (void)dump(to_json, effects::fromInt(1 | 4 | 16)),
        "The bits 0x14 of a QFlags<shop::effect> have no name", std::runtime_error);
  }
  SUBCASE("a name that is no flag")
  {
    CHECK_THROWS_WITH_AS(
        (void)from_json<effects>(R"(["slow","Slow"])"), "'Slow' is no flag of shop::effect",
        std::runtime_error);
    CHECK_THROWS_AS(
        (void)from_xml<shop::offer>("<offer><does>slow||splash</does></offer>"),
        std::runtime_error);
  }
  SUBCASE("an enumeration of Qt")
  {
    const Qt::Alignment both = Qt::AlignLeft | Qt::AlignTop;
    CHECK(from_json<Qt::Alignment>(dump(to_json, both)) == both);
    CHECK(dump(to_json, both) == R"(["AlignLeft","AlignTop"])");
  }
}

TEST_CASE("serde: a QString that starts with U+FEFF")
{
  const QString marked = QChar{0xFEFF} + QStringLiteral("a") + QChar{0xFEFF};
  check_text_formats(marked);
  check_all_with_maps(
      QMap<QString, QString>{
          {marked, marked}
  });
}

TEST_CASE("serde: a QString from bytes that are no UTF-8")
{
  const QString cut = QStringLiteral("caf") + QChar{QChar::ReplacementCharacter};
  CHECK(from_json<QString>("\"caf\xe9\"") == cut);
  CHECK(from_json<QString>("\"\xe9\"") == QString{QChar{QChar::ReplacementCharacter}});
  CHECK(from_yaml<QString>("caf\xe9") == cut);
}

TEST_CASE("serde: a QFlags of an enumeration with deprecated enumerators")
{
  const Qt::WindowFlags flags = Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint;
  CHECK(from_json<Qt::WindowFlags>(dump(to_json, flags)) == flags);
}

template <template <typename, typename> typename Map> struct tables
{
  int                                     first = 0;
  Map<QString, shop::offer>               offers;
  Map<int, int>                           numbers;
  std::optional<Map<QString, QList<int>>> maybe;
  Map<QString, Map<QString, int>>         nested;
  Map<QString, QList<shop::offer>>        arrays;
  QList<Map<QString, int>>                list;
  int                                     last = 0;

  bool operator==(tables const&) const = default;
};

template <typename Key, typename Value> using std_map = std::map<Key, Value>;

template <typename T> static std::string toml_result(std::string const& text)
{
  try
  {
    return dump(to_json, from_toml<T>(text));
  }
  catch(std::exception const& error)
  {
    return error.what();
  }
}

TEST_CASE("serde: QMap and QHash are tables in TOML, as a std::map is")
{
  const auto full = []<template <typename, typename> typename Map>() {
    return tables<Map>{
        .first   = 1,
        .offers  = {{QStringLiteral("a.b"), full_offer()}, {QStringLiteral("c"), {}}},
        .numbers = {{-1, 2}, {30, 4}, {4, 5}},
        .maybe   = Map<QString, QList<int>>{{QStringLiteral("m"), {1}}},
        .nested  = {{QStringLiteral("n"), {{QStringLiteral("o"), 1}}}, {QStringLiteral("p"), {}}},
        .arrays  = {{QStringLiteral("q"), {full_offer(), {}}}},
        .list    = {{{QStringLiteral("r"), 1}}, {}},
        .last    = 9
    };
  };
  const auto text = dump(to_toml, full.template operator()<std_map>());
  CHECK(text.contains("[offers.\"a.b\"]\n"));
  CHECK(dump(to_toml, full.template operator()<QMap>()) == text);
  CHECK(dump(to_toml, full.template operator()<QHash>()) == text);
  CHECK(from_toml<tables<QMap>>(text) == full.template operator()<QMap>());
  CHECK(from_toml<tables<QHash>>(text) == full.template operator()<QHash>());

  for(const std::string by_hand :
      {"[offers]\n", "[offers.a]\nname = 'x'\nprice = 2\n", "offers.a.name = 'x'\n",
       "offers = { a = { name = 'x' } }\n", "[numbers]\n1 = 2\n-3 = 4\n", "numbers.1 = 2\n",
       "[maybe]\na = [1]\n", "[nested.x]\ny = 1\n", "[nested]\nx.y = 1\n",
       "[[arrays.x]]\nname = 'a'\n[[arrays.x]]\nname = 'b'\n", "[[list]]\na = 1\n[[list]]\n",
       "[numbers]\nq = 1\n", "[numbers]\n1 = 2\n1 = 3\n", "[[offers]]\nname = 'x'\n",
       "[offers.a.until]\nx = 1\n"})
  {
    CAPTURE(by_hand);
    const auto expected = toml_result<tables<std_map>>(by_hand);
    CHECK(toml_result<tables<QMap>>(by_hand) == expected);
    CHECK(toml_result<tables<QHash>>(by_hand) == expected);
  }
}

TEST_CASE("serde: a QString as a key")
{
  using map = QMap<QString, int>;
  CHECK_THROWS_WITH_AS(
      (void)from_json<map>(R"({"a":1,"a":2})"), "Key 'a' is in the map twice", std::runtime_error);
  CHECK_THROWS_AS((void)from_json<map>("{\"\xff\":1}"), std::runtime_error);
  CHECK(
      from_yaml<map>("12:30: 1\n'a': 2\n")
      == map{
          {QStringLiteral("12:30"), 1},
          {QStringLiteral("a"),     2}
  });
}

struct page
{
  int                  first = 0;
  QUrl                 url;
  QDate                date;
  QTime                time;
  QUuid                id;
  std::optional<QUrl>  other;
  std::optional<QDate> maybe_date;
  std::optional<QTime> maybe_time;
  std::optional<QUuid> maybe_id;
  int                  last = 0;

  bool operator==(page const&) const = default;
};

struct site
{
  QList<page>                all;
  QList<QUrl>                urls;
  QList<QDate>               dates;
  QList<QTime>               times;
  QList<QUuid>               ids;
  QMap<QUrl, QUrl>           by_url;
  QMap<QDate, QDate>         by_date;
  QHash<QTime, QTime>        by_time;
  std::map<QUuid, QUuid>     by_id;
  QSet<QString>              names;
  QSet<int>                  numbers;
  QSet<QDate>                days;
  QMap<QString, QSet<QUuid>> sets;
  QList<QSet<QUrl>>          listed;
  std::optional<QSet<int>>   maybe;
  int                        last = 0;

  bool operator==(site const&) const = default;
};

static QUuid some_id()
{
  return QUuid{"{67c8770b-44f1-410a-ab9a-f9b5446f13ee}"};
}

static QUrl some_url()
{
  return QUrl{
      QString::fromUtf8("https://user:p%40w@\xc3\xa9.fr:81/a b/%2F?q=\"\xc3\xa9\"&r=%25#f|g")};
}

static page full_page()
{
  return {
      1,
      some_url(),
      QDate{2026, 12, 28},
      QTime{7, 15, 0, 42},
      some_id(),
      QUrl{"a/b"},
      QDate{1, 1, 1},
      QTime{0, 0},
      QUuid{},
      2
  };
}

static site full_site()
{
  return {
      .all     = {full_page(), {}},
      .urls    = {some_url(), {}, QUrl{"mailto:a@b"}},
      .dates   = {QDate{2026, 12, 28}, {}},
      .times   = {QTime{23, 59, 59, 999}, {}},
      .ids     = {some_id(), {}},
      .by_url  = {{some_url(), QUrl{"b"}}, {{}, {}}},
      .by_date = {{QDate{2026, 12, 28}, {}}, {QDate{999, 1, 1}, QDate{9999, 12, 31}}},
      .by_time = {{QTime{7, 15}, {}}, {QTime{0, 0}, QTime{1, 2, 3}}},
      .by_id   = {{some_id(), {}}, {{}, some_id()}},
      .names   = {odd_text(), {}, QStringLiteral("a")},
      .numbers = {3, 1, 2, 10},
      .days    = {QDate{2026, 12, 28}, QDate{2025, 1, 1}},
      .sets    = {{QStringLiteral("k"), {some_id(), {}}}, {QStringLiteral("e"), {}}},
      .listed  = {{some_url(), {}}, {}},
      .maybe   = QSet<int>{5},
      .last    = 3
  };
}

TEST_CASE("serde: QUrl, QDate, QTime, QUuid and QSet, in the formats with maps")
{
  check_all_with_maps(full_site());
  check_all_with_maps(site{});
  check_all_with_maps(full_page());
  check_text_formats(some_url());
  check_text_formats(QUrl{});
  check_text_formats(QDate{2026, 12, 28});
  check_text_formats(QDate{});
  check_text_formats(QTime{7, 15});
  check_text_formats(QTime{});
  check_text_formats(some_id());
  check_text_formats(QUuid{});
  check_text_formats(QSet<QString>{odd_text(), {}});
  check_text_formats(QSet<int>{});
}

TEST_CASE("serde: QUrl, QDate, QTime and QUuid, in XML and CSV")
{
  for(page const& one : {full_page(), page{}})
  {
    CHECK(from_xml<page>(dump(to_xml, one)) == one);
  }
  const QList<page> rows{full_page(), {}};
  CHECK(from_csv<QList<page>>(dump(to_csv, rows)) == rows);
}

TEST_CASE("serde: the text of the smaller Qt types")
{
  CHECK(dump(to_json, QUrl{"HTTP://H/a b"}) == R"("http://h/a%20b")");
  CHECK(dump(to_json, QUrl{}) == R"("")");
  CHECK(dump(to_json, QDate{2026, 12, 28}) == R"("2026-12-28")");
  CHECK(dump(to_json, QTime{7, 15}) == R"("07:15:00.000")");
  CHECK(dump(to_json, QDate{}) == "null");
  CHECK(dump(to_json, QTime{}) == "null");
  CHECK(
      dump(
          to_toml,
          std::map<std::string, QDate>{
              {"d", {}}
  })
      == "d = \"\"");
  CHECK(dump(to_json, some_id()) == R"("67c8770b-44f1-410a-ab9a-f9b5446f13ee")");
  CHECK(dump(to_json, QUuid{}) == R"("00000000-0000-0000-0000-000000000000")");
  CHECK(
      dump(
          to_json,
          QMap<QDate, int>{
              {QDate{2026, 1, 2}, 3}
  })
      == R"({"2026-01-02":3})");
}

TEST_CASE("serde: other ways to write the smaller Qt types")
{
  CHECK(from_json<QTime>(R"("07:15")") == QTime{7, 15});
  CHECK(from_json<QUuid>(R"("{67C8770B-44F1-410A-AB9A-F9B5446F13EE}")") == some_id());
  using dates = std::map<std::string, QDate>;
  CHECK(
      from_toml<dates>("d = 2026-12-28\n")
      == dates{
          {"d", QDate{2026, 12, 28}}
  });
  CHECK(
      from_yaml<dates>("d: 2026-12-28\ne:\n")
      == dates{
          {"d", QDate{2026, 12, 28}},
          {"e", {}                 }
  });
}

TEST_CASE("serde: texts and values the smaller Qt types refuse")
{
  CHECK_THROWS_WITH_AS(
      (void)from_json<QUrl>(R"("http://[")"), doctest::Contains("'http://[' is no URL: "),
      std::runtime_error);
  CHECK_THROWS_AS((void)from_json<QUrl>(R"("http://h/a b")"), std::runtime_error);
  CHECK_THROWS_WITH_AS(
      (void)dump(to_json, QUrl{"http://["}), doctest::Contains("An invalid QUrl has no text: "),
      std::runtime_error);
  for(const std::string text :
      {"2026-12-28T07:15", "2026-02-30", "", "10000-01-01", "28.12.2026", "2026/12/28",
       "2026-12/28"})
  {
    CHECK_THROWS_WITH_AS(
        (void)from_json<QDate>('"' + text + '"'),
        ("'" + text + "' is no QDate in ISO 8601").c_str(), std::runtime_error);
  }
  CHECK_THROWS_AS((void)from_json<QTime>(R"("25:00")"), std::runtime_error);
  CHECK_THROWS_WITH_AS(
      (void)dump(to_json, QDate{10000, 1, 1}), no_iso_text("QDate"), std::runtime_error);
  for(const std::string text :
      {"", "x", "{67c8770b-44f1-410a-ab9a-f9b5446f13ee", "67c8770b-44f1-410a-ab9a-f9b5446f13ee}",
       "67c8770b-44f1-410a-ab9a-f9b5446f13ee0", "67c8770b44f1410aab9af9b5446f13ee"})
  {
    CHECK_THROWS_WITH_AS(
        (void)from_json<QUuid>('"' + text + '"'), ("'" + text + "' is no UUID").c_str(),
        std::runtime_error);
  }
  CHECK_THROWS_WITH_AS(
      (void)dump(
          to_json,
          QMap<QDate, int>{
              {{}, 1}
  }),
      no_iso_text("QDate"), std::runtime_error);
  CHECK_THROWS_WITH_AS(
      (void)to_bson(
          QMap<QTime, int>{
              {{}, 1}
  }),
      no_iso_text("QTime"), std::runtime_error);
}

TEST_CASE("serde: a QUrl that Qt does not find equal keeps its text and its parts")
{
  QUrl no_host;
  no_host.setScheme("x");
  no_host.setUserName("u");
  no_host.setPassword("p");
  for(QUrl const& url : {QUrl{"http://h/#a#b"}, no_host})
  {
    const auto text = dump(to_json, url);
    const auto back = from_json<QUrl>(text);
    CHECK(dump(to_json, back) == text);
    CHECK(back.fragment(QUrl::FullyDecoded) == url.fragment(QUrl::FullyDecoded));
    CHECK(back.userInfo() == url.userInfo());
  }
}

TEST_CASE("serde: a QUuid in BSON is a binary of subtype 4")
{
  using binaries  = std::map<std::string, serde::bson::binary>;
  using uuids     = std::map<std::string, QUuid>;
  const auto data = from_bson<binaries>(to_bson(
      uuids{
          {"i", some_id()}
  }))["i"];
  CHECK(data.subtype == std::byte{4});
  REQUIRE(data.data.size() == 16);
  CHECK(data.data.front() == std::byte{0x67});
  CHECK(data.data.back() == std::byte{0xee});
  serde::bson::binary other = data;
  other.subtype             = std::byte{0};
  CHECK_THROWS_WITH_AS(
      (void)from_bson<uuids>(to_bson(
          binaries{
              {"i", other}
  })),
      "A QUuid is a BSON binary of 16 bytes and subtype 4", std::runtime_error);
  other = data;
  other.data.pop_back();
  CHECK_THROWS_AS(
      (void)from_bson<uuids>(to_bson(
          binaries{
              {"i", other}
  })),
      std::runtime_error);
}

struct unordered
{
  int a = 0;

  bool operator==(unordered const&) const = default;
};

static std::size_t qHash(unordered value, std::size_t seed = 0)
{
  return qHash(value.a, seed);
}

TEST_CASE("serde: a QSet is a sorted list")
{
  CHECK(dump(to_json, QSet<int>{10, 3, 2, 1}) == "[1,2,3,10]");
  CHECK(dump(to_json, QSet<QString>{"b", "a", "c"}) == R"(["a","b","c"])");
  CHECK(from_json<QSet<int>>("[2,1,2]") == QSet<int>{1, 2});
  check_all_with_maps(
      QMap<QString, QSet<unordered>>{
          {QStringLiteral("k"), {{1}, {2}, {3}}}
  });
}

template <typename Out, serde::json::options Opts>
auto tag_invoke(
    reflex::tag_t<serde::serialize>,
    serde::json::serializer<Out, Opts>& ser,
    QFlags<Qt::KeyboardModifier> const& value)
{
  return serde::serialize(ser, value.toInt());
}

template <typename Ser>
auto tag_invoke(reflex::tag_t<serde::serialize>, Ser& ser, QFlags<Qt::MouseButton> const& value)
{
  return serde::serialize(ser, value.toInt());
}

TEST_CASE("serde: an overload of the user wins over the one of the header")
{
  CHECK(dump(to_json, Qt::MouseButtons{Qt::RightButton}) == "2");
  CHECK(
      dump(
          to_yaml,
          std::map<std::string, Qt::MouseButtons>{
              {"m", Qt::RightButton}
  })
      == "m: 2");
  CHECK(dump(to_json, Qt::KeyboardModifiers{Qt::ShiftModifier}) == "33554432");
  CHECK(
      dump(
          to_yaml,
          std::map<std::string, Qt::KeyboardModifiers>{
              {"m", Qt::ShiftModifier}
  })
      == "m: \n  - ShiftModifier");
}

TEST_CASE("serde: load_commented with Qt members")
{
  constexpr std::string_view text = "# price\nprice: 1\n# name\nname: a # b\nuntil: # none\n"
                                    "# flags\ndoes:\n- slow\nnote: ~\nlast: 2\n";
  serde::yaml::deserializer  de{text, std::cw<serde::yaml::read_options{.comments = true}>};
  const auto                 read = de.load_commented<shop::offer>();
  CHECK(read.value == shop::offer{1, QStringLiteral("a"), {}, effect::slow, {}, 2});
  CHECK(serde::comment(read.comments.name).leading == std::vector<std::string>{"name"});
  CHECK(serde::comment(read.comments.name).trailing == "b");
  CHECK(serde::comment(read.comments.does).leading == std::vector<std::string>{"flags"});
}

template <typename Ser>
auto tag_invoke(reflex::tag_t<serde::serialize>, Ser& ser, QMap<QString, double> const& value)
{
  std::string text;
  for(auto const& [key, number] : value.asKeyValueRange())
  {
    text += key.toStdString() + "=" + std::to_string(int(number)) + ";";
  }
  return serde::serialize(ser, text);
}

template <typename De>
QMap<QString, double>
    tag_invoke(reflex::tag_t<serde::deserialize>, De& de, std::type_identity<QMap<QString, double>>)
{
  QMap<QString, double> value;
  for(auto const& part :
      QString::fromStdString(de.template load<std::string>()).split(';', Qt::SkipEmptyParts))
  {
    value.insert(part.section('=', 0, 0), part.section('=', 1).toDouble());
  }
  return value;
}

struct overridden_maps
{
  int                                         first = 0;
  QMap<QString, double>                       member;
  QList<QMap<QString, double>>                list;
  QMap<QString, QMap<QString, double>>        map;
  std::optional<QMap<QString, double>>        maybe;
  QMap<QString, QList<QMap<QString, double>>> lists;
  int                                         last = 0;

  bool operator==(overridden_maps const&) const = default;
};

TEST_CASE("serde: an overload of the user for a QMap is a value in TOML, with nothing to turn off")
{
  const QMap<QString, double> one{
      {QStringLiteral("x"), 1},
      {QStringLiteral("y"), 2}
  };
  const overridden_maps value{
      1, one, {one, {}},
        {{QStringLiteral("k"), one}},
        one, {{QStringLiteral("l"), {one}}},
        2
  };
  const auto text = dump(to_toml, value);
  CHECK(
      text
      == "first = 1\nmember = \"x=1;y=2;\"\nlist = [\"x=1;y=2;\", \"\"]\n"
         "maybe = \"x=1;y=2;\"\nlast = 2\n[map]\nk = \"x=1;y=2;\"\n[lists]\nl = [\"x=1;y=2;\"]");
  check_all_with_maps(value);
}

struct overridden_inline
{
  [[= serde::inline_table]] QMap<QString, double> map;
  [[= serde::inline_table]] QMap<QString, int>    other;

  bool operator==(overridden_inline const&) const = default;
};

TEST_CASE("serde: serde::inline_table on a QMap with an overload of the user")
{
  const overridden_inline value{{{QStringLiteral("x"), 1}}, {{QStringLiteral("y"), 2}}};
  CHECK(dump(to_toml, value) == "map = \"x=1;\"\nother = { y = 2 }");
  check_all_with_maps(value);
}

TEST_CASE("serde: a QMap entry whose list of tables is empty keeps its key in TOML")
{
  const QMap<QString, QList<shop::offer>> value{
      {QStringLiteral("n"), {}            },
      {QStringLiteral("o"), {full_offer()}}
  };
  check_all_with_maps(value);
  check_all_with_maps(
      QMap<QString, QMap<QString, QList<shop::offer>>>{
          {QStringLiteral("m"), value}
  });
  check_all_with_maps(
      QHash<QString, QList<shop::offer>>{
          {QStringLiteral("n"), {}}
  });
  CHECK(
      dump(
          to_toml,
          QMap<QString, QList<shop::offer>>{
              {QStringLiteral("n"), {}}
  })
      == "n = []");
}
