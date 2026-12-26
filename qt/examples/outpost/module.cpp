#include <outpost/game.hpp>
#include <outpost/scores.hpp>

#include <reflex/qt/moc/export.hpp>

REFLEX_QT_MODULE(reflex_outpost_types, m)
{
  m.expose<outpost::ObjectModel<outpost::Creep>>();
  m.expose<outpost::ObjectModel<outpost::Tower>>();
  m.expose<outpost::ObjectModel<outpost::Shell>>();
  m.expose<^^outpost>();
}

int main(int argc, char** argv)
{
  return reflex::qt::moc::export_main<reflex_outpost_types>(argc, argv);
}
