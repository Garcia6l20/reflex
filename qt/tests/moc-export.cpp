#include "moc-pair.hpp"

#include <reflex/qt/moc/export.hpp>

REFLEX_QT_MODULE(pair_types, m)
{
  m.expose<twin>();
  m.expose<twin_qml>();
  m.expose<twin_gadget>();
  m.expose<twin_solid>();
  m.expose<twin_base>();
  m.expose<twin_derived>();
  m.expose<twin_flags>();
  m.expose<twin_styled>();
  m.expose<twin_adopted>();
  m.expose<twin_published>();
  m.expose<twin_lid>();
  m.expose<twin_sheet>();
  m.expose<twin_over_bare>();
  m.expose<twin_crate>();
  m.expose<twin_policy>();
  m.expose<twin_const>();
  m.expose<twin_spelling>();
  m.expose<twin_notifier>();
  m.expose<twin_reset>();
  m.expose<twin_named>();
  m.expose<twin_computed>();
  m.expose<twin_computed_gadget>();
  m.expose<twin_overridable>();
  m.expose<twin_overriding>();
  m.expose<twin_spaced>();
  m.expose<^^twin_space>();
}

int main(int argc, char** argv) { return reflex::qt::moc::export_main<pair_types>(argc, argv); }
