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

/** @brief how the scores are read: no text after them */
inline constexpr reflex::serde::json::read_options strict{
    .trailing = reflex::serde::trailing::error};
using json_reader = decltype(reflex::serde::json::deserializer{
    std::declval<std::string const&>(), std::cw<strict>});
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

/** @brief the best games and the name of the player, kept in a file
 *
 * Two windows may be open at once: each write takes in what the other one wrote.
 */
class[[= qt::qml{.singleton = true}]] Scores : public qt::object<Scores>
{
  friend qt::access<Scores>;

public:
  static constexpr int kept = 5;

  explicit Scores(QObject* parent = nullptr) : object(parent)
  {
    auto found = read();
    m_player   = named(found.content.player);
    best       = ranked(std::move(found.content.best));
    problem    = found.problem;
  }

  /** @brief the best games, the best one first */
  [[= qt::prop{.write = false}]] QList<score> best;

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
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
         + QStringLiteral("/scores.json");
  }

private:
  struct saved
  {
    QString      player;
    QList<score> best;
  };

  struct reading
  {
    saved   content;
    QString problem;
  };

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
  auto read() -> reading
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
    const std::string text = source.readAll().trimmed().toStdString();
    source.close();
    try
    {
      reflex::serde::json::deserializer from{text, std::cw<strict>};
      return {.content = from.load<saved>(), .problem = {}};
    }
    catch(std::exception const& error)
    {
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
    auto games = merged(best, ranked(std::move(found.content.best)));
    if(may_write_)
    {
      const auto error = write({m_player, games});
      found.problem    = error.isEmpty() ? found.problem : error;
    }
    lock.unlock();
    change(problem, found.problem, best, games);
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

  bool may_write_ = true;
};
} // namespace outpost
