#include <namespace/kinds.hpp>

const QMetaObject* carrier_seen_elsewhere()
{
  return &yard::carrier::staticMetaObject;
}

const QMetaObject* painter_seen_elsewhere()
{
  return &yard::painter::staticMetaObject;
}

const QMetaObject* kind_scope_seen_elsewhere()
{
  return QMetaType::fromType<yard::kind>().metaObject();
}
