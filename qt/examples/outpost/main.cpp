#include <outpost/bot.hpp>
#include <outpost/scores.hpp>
#include <outpost/stress.hpp>

#include <QtCore/qbytearray.h>
#include <QtCore/qdatetime.h>
#include <QtCore/qdir.h>
#include <QtCore/qfile.h>
#include <QtCore/qfileinfo.h>
#include <QtCore/qstandardpaths.h>
#include <QtCore/qstring.h>
#include <QtCore/qtimer.h>
#include <QtGui/qguiapplication.h>
#include <QtQml/qqmlapplicationengine.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <print>
#include <string>
#include <string_view>

/** @brief Sends the scores to an empty directory for tests, away from those of the user. */
static bool use_test_directory()
{
  QStandardPaths::setTestModeEnabled(true);
  const QString file = outpost::Scores::file();
  return QStandardPaths::isTestModeEnabled()
     and file.contains(QStringLiteral("qttest"))
     and QFileInfo{file}.dir().removeRecursively();
}

/** @brief a file of scores that was cut in the middle */
static constexpr char broken_scores[] = "{\"player\":\"somebody\",\"best\":[{";

static bool write_broken_scores()
{
  const QString file = outpost::Scores::file();
  QFile         target{file};
  return QDir{}.mkpath(QFileInfo{file}.path())
     and target.open(QIODevice::WriteOnly)
     and target.write(broken_scores)
       > 0;
}

/** @brief the file of the earlier rules, with a field nobody knows and six games */
static constexpr char earlier_scores[] =
    R"({"player":"veteran","color":"red","best":[{"player":"a","wave":9,"gold":1},)"
    R"({"player":"b","wave":10,"gold":2},{"player":"c","wave":10,"gold":900},)"
    R"({"player":"d","wave":3,"gold":4},{"player":"e","wave":4,"gold":5},)"
    R"({"player":"f","wave":5,"gold":6}]})";

/** @brief when the file of the earlier rules was written, long ago */
static auto earlier_time() -> QDateTime
{
  return QDateTime{
      QDate{2026, 1, 2},
      QTime{3,    4, 5}
  };
}

static bool write_earlier_scores()
{
  QFile target{outpost::Scores::earlier_file()};
  return target.open(QIODevice::WriteOnly)
     and target.write(earlier_scores)
       > 0
     and target.flush()
     and target.setFileTime(earlier_time(), QFileDevice::FileModificationTime);
}

/** @brief whether nobody touched the file of the earlier rules */
static bool kept_earlier_scores()
{
  QFile kept{outpost::Scores::earlier_file()};
  return kept.open(QIODevice::ReadOnly)
     and kept.readAll()
      == earlier_scores
     and QFileInfo{kept}.lastModified()
      == earlier_time();
}

/** @brief Replaces the content of @p name. */
static bool put(QString const& name, QByteArray const& text)
{
  QFile file{name};
  return file.open(QIODevice::WriteOnly) and file.write(text) == text.size();
}

/** @brief scores with a field nobody knows, another map, later and earlier rules, and one table
 * twice */
static constexpr char mixed_scores[] =
    R"({"player":"p","shiny":1,"tables":[)"
    R"({"map":2,"rules":5,"best":[{"player":"m","wave":2,"gold":2}]},)"
    R"({"map":1,"rules":6,"best":[{"player":"n","wave":9,"gold":9}]},)"
    R"({"map":1,"rules":2,"best":[{"player":"q","wave":10,"gold":5}]},)"
    R"({"map":2,"rules":2,"best":[{"player":"s","wave":10,"gold":7}]},)"
    R"({"map":1,"rules":5,"best":[{"player":"o","wave":4,"gold":4}]},)"
    R"({"map":1,"rules":5,"best":[{"player":"r","wave":5,"gold":4}]}]})";

/** @brief whether a game is added to its own table of such a file, and the others stay */
static bool kept_mixed_scores()
{
  if(not put(outpost::Scores::file(), mixed_scores))
  {
    return false;
  }
  const QList<outpost::score> first{
      {QStringLiteral("c"), 10, 900},
      {QStringLiteral("b"), 10, 2  },
      {QStringLiteral("a"), 9,  1  },
      {QStringLiteral("f"), 5,  6  },
      {QStringLiteral("e"), 4,  5  }
  };
  const QList<outpost::score> second{
      {QStringLiteral("q"), 10, 5}
  };
  const QList<outpost::score_table> earlier{
      {1, 2, second},
      {1, 1, first }
  };

  outpost::Scores scores;
  const bool      read = scores.best.first().best.size()
                      == 2
                     and scores.problem.isEmpty()
                     and scores.earlier
                      == earlier;
  scores.record(1, 6, 6, false);
  QFile file{outpost::Scores::file()};
  return read
     and file.open(QIODevice::ReadOnly)
     and file.readAll()
      == R"({"player":"p","tables":[)"
         R"({"map":2,"rules":5,"best":[{"player":"m","wave":2,"gold":2}]},)"
         R"({"map":1,"rules":6,"best":[{"player":"n","wave":9,"gold":9}]},)"
         R"({"map":1,"rules":2,"best":[{"player":"q","wave":10,"gold":5}]},)"
         R"({"map":1,"rules":5,"best":[{"player":"p","wave":6,"gold":6},)"
         R"({"player":"r","wave":5,"gold":4},{"player":"o","wave":4,"gold":4}]},)"
         R"({"map":2,"rules":2,"best":[{"player":"s","wave":10,"gold":7}]}]})";
}

/** @brief what the high scores show of the mixed file, before and after each press of the button */
static std::string pressed_through_versions()
{
  QQmlApplicationEngine engine;
  if(not put(outpost::Scores::file(), mixed_scores))
  {
    return {};
  }
  engine.loadFromModule("Reflex.Outpost", "CheckScores");
  return engine.rootObjects().isEmpty()
           ? std::string{}
           : engine.rootObjects().constFirst()->property("summary").toString().toStdString();
}

/** @brief whether a damaged file of the earlier rules is still reported after a game */
static bool told_damaged_earlier_scores()
{
  if(not put(outpost::Scores::earlier_file(), broken_scores))
  {
    return false;
  }
  outpost::Scores scores;
  const QString   first = scores.problem;
  scores.record(1, 1, 1, false);
  return not first.isEmpty() and scores.problem == first;
}

/** @brief whether the problem names the file of the earlier rules when it cannot be opened */
static bool named_unreadable_earlier_scores()
{
  const QString name = outpost::Scores::earlier_file();
  if(not QFile::remove(name) or not QDir{}.mkdir(name))
  {
    return false;
  }
  const outpost::Scores scores;
  return scores.problem.contains(QStringLiteral("scores.json")) and QDir{}.rmdir(name);
}

/** @brief how many maps each state of the files opens, and what a record changes */
static std::string opened_maps()
{
  using outpost::Scores;
  const QString old = Scores::earlier_file();
  const auto    now = [](QByteArray const& tables) {
    (void)put(Scores::file(), "{\"player\":\"p\",\"tables\":[" + tables + "]}");
    return Scores{}.mapsOpen;
  };
  (void)QFile::remove(old);
  (void)QFile::remove(Scores::file());
  std::string said = std::format("open {}", Scores{}.mapsOpen);
  for(char const* tables :
      {R"({"map":1,"rules":3,"best":[{"player":"a","wave":10,"gold":1}]})",
       R"({"map":1,"rules":3,"best":[{"player":"a","wave":9,"gold":1}]})",
       R"({"map":1,"rules":5,"best":[{"player":"a","wave":10,"gold":1}]})",
       R"({"map":2,"rules":1,"best":[]})", R"({"map":2,"rules":9,"best":[]},{"map":3,"rules":1})",
       R"({"map":3,"rules":1,"best":[]})"})
  {
    said += std::format(" {}", now(tables));
  }
  (void)QFile::remove(Scores::file());
  (void)put(old, earlier_scores);
  said += std::format(" {}", Scores{}.mapsOpen);
  (void)QFile::remove(old);

  Scores        first;
  Scores        second;
  outpost::Game game;
  game.setProperty<"scores">(&first);
  first.record(1, 10, 1, false);
  first.record(2, 10, 1, true);
  said += std::format(", lost {}", first.mapsOpen);
  first.record(1, 10, 1, true);
  said += std::format(
      " won {} beside {} in the game {}", first.mapsOpen, second.mapsOpen, game.mapsOpen());
  game.setProperty<"scores">(nullptr);
  second.record(1, 2, 1, false);
  said += std::format(" then {} later {}", second.mapsOpen, Scores{}.mapsOpen);
  first.record(2, 10, 7, true);
  first.record(3, 10, 8, true);
  said += std::format(" let go {}", game.mapsOpen());
  game.setProperty<"scores">(&first);
  said += std::format(" again {}", game.mapsOpen());
  const Scores after;
  said += std::format(
      " all {} games {} {} {}", after.mapsOpen, after.best[0].best.size(),
      after.best[1].best.size(), after.best[2].best.size());
  return said;
}

/** @brief the name of the player, found once the file of the earlier rules can be read again */
static std::string found_name()
{
  const QString old = outpost::Scores::earlier_file();
  (void)QFile::remove(outpost::Scores::file());
  (void)QDir{}.mkdir(old);
  outpost::Scores{}.record(1, 1, 1, false);
  (void)QDir{}.rmdir(old);
  (void)put(old, earlier_scores);
  return outpost::Scores{}.m_player.toStdString();
}

/** @brief whether the broken file is still there, whole, under its other name */
static bool kept_broken_scores()
{
  QFile kept{outpost::Scores::file() + QStringLiteral(".broken1")};
  return kept.open(QIODevice::ReadOnly) and kept.readAll() == broken_scores;
}

int main(int argc, char** argv)
{
  using namespace std::chrono_literals;

  constexpr auto watchdog = 30s;
  const auto     option   = std::string_view{argc > 1 ? argv[1] : ""};
  const bool     checking = option == "--check";
  const bool     shooting = option == "--screenshot";

  if(option == "--balance")
  {
    for(int map = 1; map <= int(outpost::maps.size()); ++map)
    {
      std::println("map {}, {}\n{}", map, outpost::maps[map - 1].title, outpost::Bot::report(map));
    }
    return EXIT_SUCCESS;
  }

  if(shooting and argc < 3)
  {
    std::println(stderr, "--screenshot needs the name of the file to write");
    return EXIT_FAILURE;
  }
  const int pictured = argc > 3 ? QByteArrayView{argv[3]}.toInt() : 1;
  if(shooting and (pictured < 1 or pictured > int(outpost::maps.size())))
  {
    std::println(stderr, "--screenshot knows the maps 1 to {}", outpost::maps.size());
    return EXIT_FAILURE;
  }

  QGuiApplication app(argc, argv);
  QGuiApplication::setOrganizationName(QStringLiteral("reflex"));
  QGuiApplication::setApplicationName(QStringLiteral("outpost"));

  if((checking or shooting) and not use_test_directory())
  {
    std::println(stderr, "cannot use {}", outpost::Scores::file().toStdString());
    return EXIT_FAILURE;
  }
  if(checking and not(write_broken_scores() and write_earlier_scores()))
  {
    return EXIT_FAILURE;
  }

  const std::string     stressed = checking ? outpost::stress() : std::string{};
  QQmlApplicationEngine engine;

  if(shooting)
  {
    engine.setInitialProperties({
        {"file", QString::fromLocal8Bit(argv[2])},
        {"map",  pictured                       }
    });
  }
  engine.loadFromModule("Reflex.Outpost", checking ? "Check" : shooting ? "Screenshot" : "Main");
  if(engine.rootObjects().isEmpty())
  {
    return EXIT_FAILURE;
  }

  if(checking)
  {
    auto* const check = engine.rootObjects().constFirst();
    QObject::connect(&app, &QCoreApplication::aboutToQuit, check, [check, &engine, &stressed] {
      auto* const shown = engine.singletonInstance<outpost::Scores*>("Reflex.Outpost", "Scores");
      const outpost::Scores read;
      const bool            same = shown
                                != nullptr
                               and read.best
                                == shown->best
                               and read.mapsOpen
                                == shown->mapsOpen
                               and read.m_player
                                == shown->m_player
                               and read.problem.isEmpty();
      const bool            broken  = kept_broken_scores();
      const bool            mixed   = kept_mixed_scores();
      const std::string     pressed = pressed_through_versions();
      const bool            earlier = kept_earlier_scores();
      const bool            damaged = told_damaged_earlier_scores();
      const bool            named   = named_unreadable_earlier_scores();
      const std::string     opened  = opened_maps();
      const std::string     found   = found_name();
      std::println(
          "{}, {}, read back {} kept {} mixed {} earlier {} damaged {} named {}, pressed {}, {}, "
          "name {}",
          stressed, check->property("summary").toString().toStdString(), same, broken, mixed,
          earlier, damaged, named, pressed, opened, found);
    });
  }
  if(checking or shooting)
  {
    QTimer::singleShot(watchdog, &app, [] { QCoreApplication::exit(EXIT_FAILURE); });
  }
  return QGuiApplication::exec();
}
