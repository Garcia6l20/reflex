#include <outpost/scores.hpp>
#include <outpost/stress.hpp>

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

  if(shooting and argc < 3)
  {
    std::println(stderr, "--screenshot needs the name of the file to write");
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
  if(checking and not write_broken_scores())
  {
    return EXIT_FAILURE;
  }

  const std::string     stressed = checking ? outpost::stress() : std::string{};
  QQmlApplicationEngine engine;

  if(shooting)
  {
    engine.setInitialProperties({
        {"file", QString::fromLocal8Bit(argv[2])}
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
                               and read.m_player
                                == shown->m_player
                               and read.problem.isEmpty();
      std::println(
          "{}, {}, read back {} kept {}", stressed,
          check->property("summary").toString().toStdString(), same, kept_broken_scores());
    });
  }
  if(checking or shooting)
  {
    QTimer::singleShot(watchdog, &app, [] { QCoreApplication::exit(EXIT_FAILURE); });
  }
  return QGuiApplication::exec();
}
