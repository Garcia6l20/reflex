#include <QtCore/qtimer.h>
#include <QtGui/qguiapplication.h>
#include <QtQml/qqmlapplicationengine.h>

#include <chrono>
#include <cstdlib>
#include <print>
#include <string_view>

int main(int argc, char** argv)
{
  using namespace std::chrono_literals;

  constexpr auto watchdog = 30s;
  const bool     checking = argc > 1 and std::string_view{argv[1]} == "--check";

  QGuiApplication       app(argc, argv);
  QQmlApplicationEngine engine;

  engine.loadFromModule("Reflex.Outpost", checking ? "Check" : "Main");
  if(engine.rootObjects().isEmpty())
  {
    return EXIT_FAILURE;
  }

  if(not checking)
  {
    return QGuiApplication::exec();
  }

  auto* const check = engine.rootObjects().constFirst();
  QObject::connect(&app, &QCoreApplication::aboutToQuit, check, [check] {
    std::println("{}", check->property("summary").toString().toStdString());
  });
  QTimer::singleShot(watchdog, &app, [] { QCoreApplication::exit(EXIT_FAILURE); });

  return QGuiApplication::exec();
}
