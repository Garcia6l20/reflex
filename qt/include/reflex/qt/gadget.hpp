#pragma once

#include <reflex/constant.hpp>
#include <reflex/meta.hpp>
#include <reflex/qt/access.hpp>
#include <reflex/qt/adopt.hpp>
#include <reflex/qt/detail/annotations.hpp>
#include <reflex/qt/detail/gadget_impl.hpp>

#include <QtCore/qlogging.h>
#include <QtCore/qmetaobject.h>
#include <QtCore/qmetatype.h>

#include <memory>
#include <type_traits>
#include <utility>

namespace reflex::qt
{
/** @brief CRTP base publishing @p Super to Qt as a `Q_GADGET`
 *
 * ```cpp
 * namespace qt = reflex::qt;
 *
 * struct point : qt::gadget<point>
 * {
 *   [[= qt::prop{}]] int x = 0;
 *   [[= qt::invocable]] int twice() const { return 2 * x; }
 * };
 * ```
 *
 * @ref set writes a property through the member itself. A plain assignment
 * compiles too and runs no setter, no listener and no notify signal.
 *
 * No `Q_GADGET` macro is written and moc never runs: `staticMetaObject` is
 * built from reflection over @p Super, and the `QtPrivate::IsGadgetHelper`
 * specializations below tell Qt to accept @p Super as a gadget.
 *
 * The visibility attribute exports nothing by itself. An instantiation is never
 * more visible than its argument, so `staticMetaObject` leaves a shared library
 * built with `-fvisibility=hidden` only when @p Super does.
 */
template <typename Super> class __attribute__((visibility("default"))) gadget
{
public:
  static inline const QMetaObject staticMetaObject = detail::gadget_impl<Super>::metaObject();

  template <meta::info Property> auto property(this auto& self)
  {
    return detail::read_property<Super, Property>(self);
  }

  /** @brief Reads the property named @p name, including one a base declares.
   *
   * The lookup searches @p Super and its bases, so a property inherited from
   * another reflex class is reachable from the derived type. A property
   * declared in @p Super shadows one of the same name in a base.
   */
  template <constant_string name> auto property(this auto& self)
  {
    static constexpr auto p = detail::required_member_named(^^Super, *name);
    using owner             = [:meta::parent_of(p):];
    return static_cast<owner&>(self).template property<p>();
  }

  /** @brief Writes @p value to the property stored in the data member @p member.
   *
   * ```cpp
   * set(count, count + 1);
   * ```
   *
   * The same write as `setProperty<"count">`, setter, listener and notify
   * signal included, for a property of @p Super or of a reflex.qt base. The
   * property is found by the member's type at compile time and by its address
   * at run time.
   *
   * A member whose type no writable property has is a compile error. Next to a
   * property of the same type, three mistakes are fatal at run time instead: a
   * member that is not a property, a copy, and a member of another object.
   * `setProperty<"name">` cannot make them.
   */
  template <typename T> void set(this auto& self, T& member, std::type_identity_t<T> value)
  {
    static constexpr bool is_const = std::is_const_v<std::remove_reference_t<decltype(self)>>;
    if constexpr(is_const)
    {
      [[maybe_unused]] static constexpr bool checked = detail::check_mutable(^^Super, is_const);
    }
    else
    {
      [[maybe_unused]] static constexpr bool checked = detail::check_settable(^^Super, ^^T);

      auto& object = static_cast<Super&>(self);
      template for(constexpr auto p :
                   define_static_array(detail::settable_properties_of(^^Super, ^^T)))
      {
        using owner  = [:meta::parent_of(p):];
        auto& holder = static_cast<owner&>(object);
        if(std::addressof(access<owner>::template member<p>(holder)) == std::addressof(member))
        {
          if constexpr(detail::accessor_for<^^setter_t>(^^owner, p) != meta::null)
          {
            detail::write_property<owner, p>(holder, value);
          }
          else
          {
            detail::write_property<owner, p>(holder, std::move(value));
          }
          return;
        }
      }

      static constexpr auto name = std::define_static_string(detail::spelled_type_name(^^Super));
      qFatal("reflex.qt: set() on %s was given a member that is not a writable property of this "
             "object",
             name);
    }
  }

  template <meta::info Property, typename T> void setProperty(this auto& self, T&& value)
  {
    detail::write_property<Super, Property>(self, std::forward<T>(value));
  }

  /** @brief Writes @p value to the property named @p name, notifying once.
   *
   * The lookup searches @p Super and its bases. An inherited property is
   * written and notified through the class that declares it, so its notify
   * signal carries that class's own method index. A write of the value the
   * property already holds notifies nothing.
   */
  template <constant_string name, typename T> void setProperty(this auto& self, T&& value)
  {
    static constexpr auto p = detail::required_member_named(^^Super, *name);
    using owner             = [:meta::parent_of(p):];
    static_cast<owner&>(self).template setProperty<p>(std::forward<T>(value));
  }
};
}

QT_BEGIN_NAMESPACE
namespace QtPrivate
{
template <typename Super>
  requires(reflex::meta::is_complete_type(^^Super)
           and reflex::meta::is_subclass_of(^^Super,
                                            ^^reflex::qt::gadget,
                                            reflex::meta::access_context::unchecked())
           and not IsPointerToTypeDerivedFromQObject<Super*>::Value)
struct IsGadgetHelper<Super, void>
{
  enum
  {
    IsRealGadget          = true,
    IsGadgetOrDerivedFrom = true
  };
};

template <typename Super>
  requires(reflex::meta::is_complete_type(^^Super)
           and reflex::meta::is_subclass_of(^^Super,
                                            ^^reflex::qt::gadget,
                                            reflex::meta::access_context::unchecked())
           and not IsPointerToTypeDerivedFromQObject<Super*>::Value)
struct IsPointerToGadgetHelper<Super*, void>
{
  using BaseType = Super;

  enum
  {
    IsRealGadget          = true,
    IsGadgetOrDerivedFrom = true
  };
};
}

template <typename Super>
  requires(reflex::meta::is_complete_type(^^Super)
           and (reflex::meta::is_subclass_of(^^Super,
                                             ^^reflex::qt::gadget,
                                             reflex::meta::access_context::unchecked())
                or reflex::qt::adopted<Super>))
struct QMetaTypeId<Super>
{
  enum
  {
    Defined = std::is_default_constructible_v<Super>
  };

  static int qt_metatype_id()
  {
    Q_CONSTINIT static QBasicAtomicInt metatype_id = Q_BASIC_ATOMIC_INITIALIZER(0);
    if(const int id = metatype_id.loadAcquire())
    {
      return id;
    }
    const auto       name = reflex::meta::display_string_of(^^Super);
    const QByteArray raw(name.data(), qsizetype(name.size()));
    const int        newId =
        qRegisterNormalizedMetaType<Super>(QMetaObject::normalizedType(raw.constData()));
    metatype_id.storeRelease(newId);
    return newId;
  }
};
QT_END_NAMESPACE
