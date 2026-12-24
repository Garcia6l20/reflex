#include <dso/shared.hpp>

#include <QtCore/qmetaobject.h>

namespace dso_test
{
QVariant make_reading(int level)
{
  return QVariant::fromValue(reading{level});
}

int level_seen_by_library(QVariant const& boxed)
{
  if(boxed.metaType() != QMetaType::fromType<reading>())
  {
    return -1;
  }
  const QMetaObject* mo = boxed.metaType().metaObject();
  return mo->property(mo->indexOfProperty("level")).readOnGadget(boxed.constData()).toInt();
}

const QMetaObject* reading_metaobject()
{
  return &qt::meta_object_of<reading>();
}

const QMetaObject* mark_metaobject()
{
  return &mark::staticMetaObject;
}

int place_seen_by_library(QVariant const& boxed)
{
  return boxed.value<mark>().place;
}

QObject* make_counter()
{
  return new counter;
}

bool library_casts(QObject* object)
{
  return qobject_cast<counter*>(object) != nullptr;
}

void bump_from_library(QObject* object)
{
  static_cast<counter*>(object)->bump();
}
} // namespace dso_test
