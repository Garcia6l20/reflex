#include <QtCore/qstring.h>
#include <QtCore/qtimer.h>
#include <QtGui/qguiapplication.h>
#include <QtQml/qqmlapplicationengine.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <print>
#include <string_view>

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

  QGuiApplication       app(argc, argv);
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
    QObject::connect(&app, &QCoreApplication::aboutToQuit, check, [check] {
      std::println("{}", check->property("summary").toString().toStdString());
    });
  }
  if(checking or shooting)
  {
    QTimer::singleShot(watchdog, &app, [] { QCoreApplication::exit(EXIT_FAILURE); });
  }
  return QGuiApplication::exec();
}
