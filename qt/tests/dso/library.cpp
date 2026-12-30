#include <dso/shared.hpp>

#include <QtCore/qmetaobject.h>

namespace dso_test
{
void ground::setGauge(int value)
{
  const int before = gauge;
  gauge            = value;
  change(refused, refused + 1);
  gauge = before;
}

void ground::setKept(int value)
{
  change(kept, value);
}

void ground::keep(int to_kept)
{
  set(kept, to_kept);
}

void ground::fill(int to_gauge)
{
  set(gauge, to_gauge);
}

void ground::raise(int to_level)
{
  set(level, to_level);
}

void ground::both(int to_level, int to_quiet)
{
  change(level, to_level, quiet, to_quiet);
}

void ground::tell()
{
  announce(quiet);
}

void follower::lead(ground* to_on)
{
  set(on, to_on);
}

void follower::join(follower* to_peer)
{
  set(peer, to_peer);
}

follower* make_follower()
{
  return new follower;
}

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

QObject* make_lamp()
{
  return new lamp;
}

QString lamp_seen_by_library(QObject* object)
{
  const QMetaObject* mo     = object->metaObject();
  const auto         shines = mo->property(mo->indexOfProperty("shines"));
  return shines.isEnumType() ? QString::fromLatin1(shines.enumerator().valueToKey(
                                   int(shines.read(object).value<state>())))
                             : QString{};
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
