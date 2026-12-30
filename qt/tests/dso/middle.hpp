#pragma once

#include <dso/shared.hpp>

#include <QtCore/qobject.h>

namespace dso_test
{
/** @brief a moc class of the program, between a reflex class of the library and one of the program */
class middle : public ground
{
  Q_OBJECT
  Q_PROPERTY(int width READ width WRITE setWidth NOTIFY widthChanged)

public:
  int width() const
  {
    return width_;
  }
  void setWidth(int value)
  {
    if(width_ != value)
    {
      width_ = value;
      Q_EMIT widthChanged(value);
    }
  }

Q_SIGNALS:
  void widthChanged(int);

private:
  int width_ = 1;
};

/** @brief publishes two enumerations, of which @ref blinker uses one and @ref signpost the other */
struct beacon : qt::object<beacon>
{
  enum class State
  {
    off,
    on
  };
  enum class Trait
  {
    warm,
    bright
  };
};
struct blinker : qt::object<blinker, beacon>
{
  [[= qt::prop{}]] State state = State::on;
};

/** @brief a moc class under a reflex class, over an enumeration of a base further up */
class signpost : public blinker
{
  Q_OBJECT
  Q_PROPERTY(dso_test::beacon::Trait trait MEMBER trait)

public:
  Trait trait = Trait::warm;
};
} // namespace dso_test
