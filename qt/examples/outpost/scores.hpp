#pragma once

#include <reflex/qt/qml.hpp>
#include <reflex/serde/json.hpp>

#include <QtCore/qdir.h>
#include <QtCore/qfile.h>
#include <QtCore/qfileinfo.h>
#include <QtCore/qlist.h>
#include <QtCore/qlockfile.h>
#include <QtCore/qpointer.h>
#include <QtCore/qsavefile.h>
#include <QtCore/qstandardpaths.h>
#include <QtCore/qstring.h>

#include <algorithm>
#include <exception>
#include <functional>
#include <iterator>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>

namespace qt = reflex::qt;

namespace outpost
{
using json_writer = decltype(reflex::serde::json::serializer{std::declval<std::string&>()});

/** @brief how the scores are read: a later version may add fields, but no text after them */
inline constexpr reflex::serde::json::read_options lenient{
    .unknown_keys = reflex::serde::unknown_keys::skip,
    .trailing     = reflex::serde::trailing::error};
using json_reader = decltype(reflex::serde::json::deserializer{
    std::declval<std::string const&>(), std::cw<lenient>});
} // namespace outpost

/** @brief Writes a `QString` as a JSON string, in the namespace of `QString` for serde to find it.
 */
inline auto tag_invoke(
    reflex::tag_t<reflex::serde::serialize>,
    outpost::json_writer& to,
    QString const&        text)
{
  return reflex::serde::serialize(to, text.toStdString());
}

/** @brief Reads a `QString` from a JSON string. */
inline auto tag_invoke(
    reflex::tag_t<reflex::serde::deserialize>,
    outpost::json_reader& from,
    std::type_identity<QString>) -> QString
{
  return QString::fromStdString(from.load<std::string>());
}

namespace outpost
{
/** @brief a game that ended */
struct[[= qt::publish, = qt::qml{.name = "score"}]] score
{
  [[= qt::prop{}]] QString player;
  [[= qt::prop{}]] int     wave = 0;
  [[= qt::prop{}]] int     gold = 0;

  bool operator==(score const&) const = default;
};

/** @brief the best games on one map under one version of the rules */
struct[[= qt::publish, = qt::qml{.name = "scoreTable"}]] score_table
{
  [[= qt::prop{}]] int          map   = 0;
  [[= qt::prop{}]] int          rules = 0;
  [[= qt::prop{}]] QList<score> best;

  bool operator==(score_table const&) const = default;
};

/** @brief the best games and the name of the player, kept in a file
 *
 * Two windows may be open at once: each write takes in what the other one wrote.
 *
 * The games of the first version of the outpost, easier to win, are in a file of
 * their own, which is only ever read: a window of that version may still write it.
 */
class[[= qt::qml{.singleton = true}]] Scores : public qt::object<Scores>
{
  friend qt::access<Scores>;

public:
  static constexpr int kept = 5;

  /** @brief the version of the balance, since games of two versions do not compare */
  static constexpr int rules = 5;

  static constexpr int map = 1;

  explicit Scores(QObject* parent = nullptr) : object(parent)
  {
    auto       found = read();
    const auto old   = read_earlier();
    earlier          = earlier_tables(found.content, old.content.best);
    earlier_problem_ = old.problem;
    m_player = named(found.content.player.isEmpty() ? old.content.player : found.content.player);
    best     = games_of(found.content, rules);
    problem  = or_earlier(found.problem);
  }

  /** @brief the best games, the best one first */
  [[= qt::prop{.write = false}]] QList<score> best;

  /** @brief the best games under each version of the earlier rules, the newest first, read once
   *
   * Each has its own ranking, or those of the easiest version would push the others out.
   */
  [[= qt::prop{.write = false}]] QList<score_table> earlier;

  [[= qt::prop{.name = "playerName"}]] QString m_player;

  /** @brief why the file could not be read or written, empty when it could */
  [[= qt::prop{.write = false}]] QString problem;

  /** @brief Enters a game that ended under the name of the player. */
  [[= qt::invocable]] void record(int wave, int gold)
  {
    const QPointer self  = this;
    auto           games = best;
    games.push_back({m_player, wave, gold});
    change(best, ranked(std::move(games)));
    if(self)
    {
      save();
    }
  }

  /** @brief the file, in the data directory of the application */
  static auto file() -> QString
  {
    return in_data(QStringLiteral("outpost.json"));
  }

  /** @brief the file of the earlier rules, never written */
  static auto earlier_file() -> QString
  {
    return in_data(QStringLiteral("scores.json"));
  }

private:
  struct saved
  {
    QString            player;
    QList<score_table> tables;
  };

  struct earlier_saved
  {
    QString      player;
    QList<score> best;
  };

  template <typename Content> struct reading
  {
    Content content;
    QString problem;
  };

  static auto in_data(QString const& name) -> QString
  {
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QChar(u'/') + name;
  }

  /** @brief the best games of this map under @p version of the rules, in @p content */
  static auto games_of(saved const& content, int version) -> QList<score>
  {
    QList<score> games;
    for(score_table const& one : content.tables)
    {
      if(one.map == map and one.rules == version)
      {
        games = merged(games, ranked(one.best));
      }
    }
    return games;
  }

  /** @brief the tables of the rules before these, @p first the games in the file of version 1 */
  static auto earlier_tables(saved const& content, QList<score> const& first) -> QList<score_table>
  {
    QList<score_table> found;
    for(int version = rules - 1; version > 0; --version)
    {
      auto games = games_of(content, version);
      if(version == 1)
      {
        games = merged(games, ranked(first));
      }
      if(not games.isEmpty())
      {
        found.push_back({map, version, games});
      }
    }
    return found;
  }

  /** @brief @p now, or what is wrong with the file of the earlier rules */
  auto or_earlier(QString const& now) const -> QString
  {
    return now.isEmpty() ? earlier_problem_ : now;
  }

  /** @brief @p tables with @p games for this map and these rules, the others as they were */
  static auto with_games(QList<score_table> tables, QList<score> const& games) -> QList<score_table>
  {
    tables.removeIf(is_current);
    tables.push_back({map, rules, games});
    return tables;
  }

  static auto is_current(score_table const& one) -> bool
  {
    return one.map == map and one.rules == rules;
  }

  template <typename Content> static auto parsed(QFile& source) -> Content
  {
    const std::string                 text = source.readAll().trimmed().toStdString();
    reflex::serde::json::deserializer from{text, std::cw<lenient>};
    return from.load<Content>();
  }

  static auto read_earlier() -> reading<earlier_saved>
  {
    QFile source{earlier_file()};
    if(not source.exists())
    {
      return {};
    }
    if(not source.open(QIODevice::ReadOnly))
    {
      return {
          .content = {},
          .problem = QStringLiteral("earlier scores: cannot read scores.json, %1")
                         .arg(source.errorString())};
    }
    try
    {
      return {.content = parsed<earlier_saved>(source), .problem = {}};
    }
    catch(std::exception const& error)
    {
      return {
          .content = {},
          .problem = QStringLiteral("earlier scores: %1").arg(QString::fromUtf8(error.what()))};
    }
  }

  static auto named(QString const& name) -> QString
  {
    return name.isEmpty() ? QStringLiteral("player") : name;
  }

  static auto rank(score const& s) -> std::tuple<int, int, QString>
  {
    return {s.wave, s.gold, s.player};
  }

  static auto ranked(QList<score> games) -> QList<score>
  {
    std::ranges::sort(games, std::ranges::greater{}, rank);
    games.resize(std::min(games.size(), qsizetype(kept)));
    return games;
  }

  /** @brief the games of both lists, one that is in both once, as each window read the other's */
  static auto merged(QList<score> const& mine, QList<score> const& theirs) -> QList<score>
  {
    QList<score> all;
    std::ranges::set_union(
        mine, theirs, std::back_inserter(all), std::ranges::greater{}, rank, rank);
    return ranked(std::move(all));
  }

  /** @brief Reads the file, and moves one nobody can read out of the way of the next one. */
  auto read() -> reading<saved>
  {
    QFile source{file()};
    if(not source.exists())
    {
      return {};
    }
    if(not source.open(QIODevice::ReadOnly))
    {
      may_write_ = false;
      return {.content = {}, .problem = source.errorString()};
    }
    try
    {
      return {.content = parsed<saved>(source), .problem = {}};
    }
    catch(std::exception const& error)
    {
      source.close();
      return {.content = {}, .problem = set_aside(source, QString::fromUtf8(error.what()))};
    }
  }

  auto set_aside(QFile& broken, QString const& why) -> QString
  {
    int     number = 1;
    QString name;
    do
    {
      name = QStringLiteral("%1.broken%2").arg(file()).arg(number++);
    } while(QFileInfo::exists(name));

    may_write_ = broken.rename(name);
    return may_write_ ? QStringLiteral("%1, kept as %2").arg(why, QFileInfo{name}.fileName())
                      : QStringLiteral("%1, and nothing will be saved").arg(why);
  }

  [[= qt::setter<^^m_player>]] void rename(QString const& name)
  {
    change(m_player, named(name));
  }

  [[= qt::listener<^^m_player>]] void save()
  {
    if(not may_write_)
    {
      return;
    }
    QDir{}.mkpath(QFileInfo{file()}.path());
    QLockFile lock{file() + QStringLiteral(".lock")};
    if(not lock.tryLock(1000))
    {
      change(
          problem, lock.error() == QLockFile::LockFailedError
                       ? QStringLiteral("another window is writing the scores")
                       : QStringLiteral("%1 cannot be written").arg(QFileInfo{file()}.path()));
      return;
    }
    auto found = read();
    auto games = merged(best, games_of(found.content, rules));
    if(may_write_)
    {
      const auto error = write({m_player, with_games(std::move(found.content.tables), games)});
      found.problem    = error.isEmpty() ? found.problem : error;
    }
    lock.unlock();
    change(problem, or_earlier(found.problem), best, games);
  }

  /** @brief Writes the file as a whole, and answers what went wrong. */
  static auto write(saved const& content) -> QString
  {
    std::string                     text;
    reflex::serde::json::serializer writer{text};
    writer.dump(content);

    QSaveFile  target{file()};
    const auto size    = qsizetype(text.size());
    const bool written = target.open(QIODevice::WriteOnly)
                     and target.write(text.data(), size)
                      == size
                     and target.commit();
    return written ? QString{} : target.errorString();
  }

  bool    may_write_ = true;
  QString earlier_problem_;
};
} // namespace outpost
