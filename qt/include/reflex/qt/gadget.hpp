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
namespace detail
{
/** @brief the empty base of a gadget extending none
 *
 * One per class: two empty subobjects of one type cannot share an address, so a
 * common one would make every level of an inheritance grow.
 */
template <typename Super> struct __attribute__((visibility("default"))) no_gadget_base
{
};

template <typename Super, typename BaseT>
using gadget_parent_t = std::conditional_t<std::is_void_v<BaseT>, no_gadget_base<Super>, BaseT>;

/** @brief a gadget base no aggregate can start with, a class with a virtual function */
template <typename BaseT>
concept polymorphic_gadget = std::is_polymorphic_v<BaseT> and not std::is_base_of_v<QObject, BaseT>;
}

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
 * @p BaseT is a published class to extend, with a reflex.qt base, `qt::publish`
 * or moc's `Q_GADGET`. Its properties and methods are inherited:
 *
 * ```cpp
 * struct point3 : qt::gadget<point3, point>
 * {
 *   [[= qt::prop{}]] int z = 0;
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
template <typename Super, typename BaseT>
class __attribute__((visibility("default"))) gadget : public detail::gadget_parent_t<Super, BaseT>
{
public:
  static inline const QMetaObject staticMetaObject = detail::gadget_impl<Super>::metaObject();

  template <detail::property_ref Property> auto property(this auto& self)
  {
    return detail::read_property<Super, Property.value>(self);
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
    return detail::read_property<owner, p>(static_cast<owner&>(self));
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
    change_at<detail::change::write>(
        self,
        member,
        [&value]<typename Owner, meta::info P>(Owner& holder)
        {
          if constexpr(detail::accessor_for<^^setter_t>(^^Owner, P) != meta::null)
          {
            detail::write_property<Owner, P>(holder, value);
          }
          else
          {
            detail::write_property<Owner, P>(holder, std::move(value));
          }
        });
  }

  /** @brief Resets the property stored in the data member @p member.
   *
   * Runs its `qt::resetter`, then the listener and the notify signal when the
   * value changed. The property is found the way @ref set finds it, with the
   * same mistakes fatal at run time.
   */
  template <typename T> void reset(this auto& self, T& member)
  {
    reset_at(self, member);
  }

  /** @brief @ref reset, for a class whose own `reset` hides it. */
  template <typename T> void resetProperty(this auto& self, T& member)
  {
    reset_at(self, member);
  }

  template <detail::property_ref Property> void resetProperty(this auto& self)
  {
    detail::reset_property<Super, Property.value>(self);
  }

  /** @brief Resets the property named @p name, one a base declares included. */
  template <constant_string name> void resetProperty(this auto& self)
  {
    static constexpr auto p = detail::required_member_named(^^Super, *name);
    using owner             = [:meta::parent_of(p):];
    detail::reset_property<owner, p>(static_cast<owner&>(self));
  }

  template <detail::property_ref Property, typename T> void setProperty(this auto& self, T&& value)
  {
    detail::write_property<Super, Property.value>(self, std::forward<T>(value));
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
    detail::write_property<owner, p>(static_cast<owner&>(self), std::forward<T>(value));
  }

private:
  /** @brief hides the type of this name a moc `Q_GADGET` base declares
   *
   * Qt recognizes a gadget by that type, and its specialization of
   * `IsGadgetHelper` would be ambiguous with the one below.
   */
  static constexpr bool QtGadgetHelper = false;

  static void reset_at(auto& self, auto& member)
  {
    change_at<detail::change::reset>(self,
                                     member,
                                     []<typename Owner, meta::info P>(Owner& holder)
                                     { detail::reset_property<Owner, P>(holder); });
  }

  /** @brief Hands @p apply the property at the address of @p member, or dies naming @p Super. */
  template <detail::change Change, typename Self, typename T, typename F>
  static void change_at(Self& self, T& member, F apply)
  {
    static constexpr bool is_const = std::is_const_v<Self>;
    if constexpr(is_const)
    {
      [[maybe_unused]] static constexpr bool checked =
          detail::check_mutable(^^Super, is_const, Change);
    }
    else
    {
      [[maybe_unused]] static constexpr bool checked =
          detail::check_changeable(^^Super, ^^T, Change);

      auto& object = static_cast<Super&>(self);
      template for(constexpr auto p :
                   define_static_array(detail::changeable_properties_of(^^Super, ^^T, Change)))
      {
        using owner  = [:meta::parent_of(p):];
        auto& holder = static_cast<owner&>(object);
        if(std::addressof(access<owner>::template member<p>(holder)) == std::addressof(member))
        {
          apply.template operator()<owner, p>(holder);
          return;
        }
      }

      static constexpr auto name = std::define_static_string(detail::spelled_type_name(^^Super));
      static constexpr bool writes = Change == detail::change::write;
      qFatal("reflex.qt: %s() on %s was given a member that is not a %s property of this object",
             writes ? "set" : "reset",
             name,
             writes ? "writable" : "resettable");
    }
  }
};

/** @brief a gadget extending a class with a virtual function, built through its constructors
 *
 * Such a class ends the aggregate, so `gadget{base(...)}` needs a constructor to
 * call. Declaring one on the template above would end it for every other gadget.
 */
template <typename Super, detail::polymorphic_gadget BaseT>
class __attribute__((visibility("default"))) gadget<Super, BaseT>
    : public BaseT
    , public gadget<Super>
{
  using base_type = std::remove_cv_t<BaseT>;
  using own_type  = gadget<Super>;

public:
  using base_type::base_type;
  using own_type::property;
  using own_type::reset;
  using own_type::resetProperty;
  using own_type::set;
  using own_type::setProperty;
  using own_type::staticMetaObject;

  gadget() = default;

  explicit gadget(base_type base) : base_type(std::move(base))
  {}

private:
  static constexpr bool QtGadgetHelper = false;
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
    static constexpr auto name =
        std::define_static_string(reflex::qt::detail::spelled_type_name(^^Super));
    const int newId = qRegisterNormalizedMetaType<Super>(QMetaObject::normalizedType(name));
    metatype_id.storeRelease(newId);
    return newId;
  }
};
QT_END_NAMESPACE
