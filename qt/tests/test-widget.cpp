#include <doctest/doctest.h>

#include <reflex/qt.hpp>

#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>

namespace qt = reflex::qt;

struct gauge : qt::object<gauge, QWidget>
{
  [[= qt::prop{.write = false}]] int level = 0;

  void show_level(int value)
  {
    change(level, value);
    update();
  }
};

TEST_CASE("a widget calls QWidget::update next to change")
{
  qputenv("QT_QPA_PLATFORM", "offscreen");
  int          argc   = 1;
  char         name[] = "widget";
  char*        argv[] = {name, nullptr};
  QApplication app(argc, argv);

  gauge g;
  int   heard = 0;
  QObject::connect(&g, &gauge::level, [&](int value) { heard = value; });
  g.show_level(4);
  CHECK(heard == 4);
}
