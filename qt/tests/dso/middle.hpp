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
} // namespace dso_test
