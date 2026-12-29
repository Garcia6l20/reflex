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

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <tuple>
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

/** @brief the class a call through `gadget<Super>` on a @p Self searches for its properties
 *
 * @p Super, unless a published struct derives it on the way from @p Self. Such a
 * struct inherits these functions from its gadget base and has properties of
 * its own.
 */
consteval auto subject_of(meta::info Super, meta::info Self) -> meta::info
{
  const auto owner = metaobject_owner_of(Self);
  if(owner == meta::null or owner == Super)
  {
    return Super;
  }
  if(is_adopted(owner))
  {
    return owner;
  }
  const auto base = gadget_base_of(owner);
  return base == meta::null ? Super : subject_of(Super, base);
}

template <typename Super, typename Self>
constexpr meta::info subject =
    declarations_seen<Self> ? subject_of(dealias(^^Super), dealias(meta::remove_cv(^^Self)))
                            : meta::null;

/** @brief @ref subject for a reflection, which may also name a property of @p Super */
consteval auto holder_of(meta::info Super, meta::info Subject, meta::info Property) -> meta::info
{
  return declares_property(Super, Property) ? dealias(Super) : Subject;
}

template <typename Super, typename Self, meta::info Property>
using holder_t = [:holder_of(^^Super, subject<Super, Self>, Property):];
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

  template <detail::property_ref Property, typename Self> auto property(this Self& self)
  {
    return detail::read_property<detail::holder_t<Super, Self, Property.value>, Property.value>(self);
  }

  /** @brief Reads the property named @p name, including one a base declares.
   *
   * The lookup searches @p Super and its bases, so a property inherited from
   * another reflex class is reachable from the derived type. A property
   * declared in @p Super shadows one of the same name in a base. On a published
   * struct deriving @p Super, it searches the struct.
   */
  template <constant_string name, typename Self> auto property(this Self& self)
  {
    static constexpr auto p = detail::required_member_named(detail::subject<Super, Self>, *name);
    using owner             = [:meta::parent_of(p):];
    using holder            = std::conditional_t<std::is_const_v<Self>, owner const, owner>;
    return detail::read_property<owner, p>(static_cast<holder&>(self));
  }

  /** @brief Writes @p value to the property stored in the data member @p member.
   *
   * ```cpp
   * set(count, count + 1);
   * ```
   *
   * The same write as `setProperty<"count">`, setter, listener and notify
   * signal included, for a property of @p Super, of a reflex.qt base or of a
   * published struct deriving @p Super. The property is found by the member's
   * type at compile time and by its address at run time.
   *
   * A member whose type no writable property has is a compile error. Next to a
   * property of the same type, four mistakes are fatal at run time instead: a
   * member that is not a property, one declared `.write = false`, a copy, and a
   * member of another object.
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

  template <detail::property_ref Property, typename Self> void resetProperty(this Self& self)
  {
    detail::reset_property<detail::holder_t<Super, Self, Property.value>, Property.value>(self);
  }

  /** @brief Resets the property named @p name, one a base declares included. */
  template <constant_string name, typename Self> void resetProperty(this Self& self)
  {
    static constexpr auto p = detail::required_member_named(detail::subject<Super, Self>, *name);
    using owner             = [:meta::parent_of(p):];
    detail::reset_property<owner, p>(static_cast<owner&>(self));
  }

  /** @brief Announces a change of the property stored in the data member @p member.
   *
   * ```cpp
   * peak = 9;
   * announce(peak);
   * ```
   *
   * Runs the listener and emits the notify signal with the value as it is,
   * whether it changed or not. For a change made past @ref set, on a property
   * declared `.write = false` above all. The property is found the way @ref set
   * finds it, with the same mistakes fatal at run time.
   */
  template <typename T> void announce(this auto& self, T& member)
  {
    change_at<detail::change::announce>(
        self,
        member,
        []<typename Owner, meta::info P>(Owner& holder)
        { detail::announce_property<Owner, P>(holder); });
  }

  /** @brief Announces a change of the property named @p name, a computed one or one a base declares included. */
  template <constant_string name, typename Self> void announce(this Self& self)
  {
    static constexpr auto subject = detail::subject<Super, Self>;
    if constexpr(std::is_const_v<Self>)
    {
      [[maybe_unused]] static constexpr bool checked =
          detail::check_mutable(subject, true, detail::change::announce);
    }
    else
    {
      static constexpr auto p = detail::required_member_named(subject, *name);
      using owner             = [:meta::parent_of(p):];
      detail::announce_property<owner, p>(static_cast<owner&>(self));
    }
  }

  /** @brief Announces a change of several properties, stored in @p members, as one.
   *
   * ```cpp
   * x = to_x;
   * y = to_y;
   * announce(x, y);
   * ```
   *
   * Each property is announced in argument order, as by the call with one member,
   * then what depends on any of them, once each. A notify signal without an
   * argument that several of them share is emitted once, after their listeners.
   */
  template <typename... Ts>
    requires(sizeof...(Ts) > 1)
  void announce(this auto& self, Ts&... members)
  {
    static constexpr auto subject = detail::subject<Super, std::remove_reference_t<decltype(self)>>;
    using object                  = [:subject:];
    using joint                   = detail::joint_change<object, ^^Ts...>;

    const std::array positions{position_at<joint>(self, members)...};
    if constexpr(not std::is_const_v<std::remove_reference_t<decltype(self)>>)
    {
      joint::announce(static_cast<object&>(self), positions);
    }
  }

  /** @brief The same by name, for computed properties and those a base declares as well. */
  template <constant_string first, constant_string second, constant_string... rest, typename Self>
  void announce(this Self& self)
  {
    static constexpr auto subject = detail::subject<Super, Self>;
    if constexpr(std::is_const_v<Self>)
    {
      [[maybe_unused]] static constexpr bool checked =
          detail::check_mutable(subject, true, detail::change::announce);
    }
    else
    {
      using object = [:subject:];
      using joint  = detail::joint_change<object,
                                          detail::required_announceable_named(subject, *first),
                                          detail::required_announceable_named(subject, *second),
                                          detail::required_announceable_named(subject, *rest)...>;

      static constexpr std::array positions{
          joint::template position_of<detail::required_member_named(subject, *first)>(),
          joint::template position_of<detail::required_member_named(subject, *second)>(),
          joint::template position_of<detail::required_member_named(subject, *rest)>()...};
      joint::announce(static_cast<object&>(self), positions);
    }
  }

  template <detail::property_ref Property, typename T, typename Self>
  void setProperty(this Self& self, T&& value)
  {
    detail::write_property<detail::holder_t<Super, Self, Property.value>, Property.value>(
        self, std::forward<T>(value));
  }

  /** @brief Writes @p value to the property named @p name, notifying once.
   *
   * The lookup searches @p Super and its bases. An inherited property is
   * written and notified through the class that declares it, so its notify
   * signal carries that class's own method index. A write of the value the
   * property already holds notifies nothing.
   */
  template <constant_string name, typename T, typename Self>
  void setProperty(this Self& self, T&& value)
  {
    static constexpr auto p = detail::required_member_named(detail::subject<Super, Self>, *name);
    using owner             = [:meta::parent_of(p):];
    detail::write_property<owner, p>(static_cast<owner&>(self), std::forward<T>(value));
  }

protected:
  /** @brief Assigns @p value to the data member @p member, and announces the property if it changed.
   *
   * ```cpp
   * change(peak, 9);
   * ```
   *
   * The write a class does on its own state, on a property declared
   * `.write = false` above all. It runs no setter, unlike @ref set. In the setter
   * of the property it announces at once too, and the write says nothing more when
   * that value stands. The property is found the way @ref set finds it, with the
   * same mistakes fatal at run time. A slot may delete the object.
   */
  template <typename T> void change(this auto& self, T& member, std::type_identity_t<T> value)
  {
    change_at<detail::change::assign>(
        self,
        member,
        [&value]<typename Owner, meta::info P>(Owner& holder)
        { detail::change_property<Owner, P>(holder, value); });
  }

  /** @brief Changes several properties, given as members each followed by its value, at once.
   *
   * ```cpp
   * change(x, to_x, y, to_y);
   * ```
   *
   * All are assigned first. Those that changed are then announced as by one
   * @ref announce of several members. A member given twice takes its last value.
   */
  template <typename... Args>
    requires(sizeof...(Args) != 2 or not detail::are_changes({^^Args...}))
  void change(this auto& self, Args&&... args)
  {
    [[maybe_unused]] static constexpr bool checked = detail::check_changes({^^Args...});
    if constexpr(detail::are_changes({^^Args...}))
    {
      change_all(self,
                 std::forward_as_tuple(std::forward<Args>(args)...),
                 std::make_index_sequence<sizeof...(Args) / 2>{});
    }
  }

  /** @brief Changes the property named @p name, one a base declares included. */
  template <constant_string name, typename T, typename Self>
  void change(this Self& self, T&& value)
  {
    static constexpr auto subject = detail::subject<Super, Self>;
    if constexpr(std::is_const_v<Self>)
    {
      [[maybe_unused]] static constexpr bool checked =
          detail::check_mutable(subject, true, detail::change::assign);
    }
    else
    {
      static constexpr auto p = detail::required_assignable_named(subject, *name);
      using owner             = [:meta::parent_of(p):];
      [[maybe_unused]] static constexpr bool checked = detail::check_changeable_to(p, ^^T);
      if constexpr(checked)
      {
        typename[:detail::declared_type_of(p):] converted = std::forward<T>(value);
        detail::change_property<owner, p>(static_cast<owner&>(self), converted);
      }
    }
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

  /** @brief where @p Joint has the property stored in @p member, which dies as @ref change_at does */
  template <typename Joint> static auto position_at(auto& self, auto& member) -> std::size_t
  {
    std::size_t position = Joint::unheard;
    change_at<detail::change::announce>(self,
                                        member,
                                        [&]<typename Owner, meta::info P>(Owner&)
                                        {
                                          [[maybe_unused]] static constexpr bool checked =
                                              detail::valid_properties<Owner>;
                                          position = Joint::template position_of<P>();
                                        });
    return position;
  }

  /** @brief where @p Joint has the property stored in @p member, `unheard` when nobody hears it */
  template <typename Joint> static auto target_at(auto& self, auto& member) -> std::size_t
  {
    std::size_t position = Joint::unheard;
    change_at<detail::change::assign>(self,
                                      member,
                                      [&]<typename Owner, meta::info P>(Owner&)
                                      {
                                        [[maybe_unused]] static constexpr bool checked =
                                            detail::valid_properties<Owner>;
                                        if constexpr(detail::is_announceable(P))
                                        {
                                          position = Joint::template position_of<P>();
                                        }
                                      });
    return position;
  }

  template <std::size_t... Is>
  static void change_all(auto& self, auto&& pairs, std::index_sequence<Is...>)
  {
    using self_type               = std::remove_reference_t<decltype(self)>;
    static constexpr auto subject = detail::subject<Super, self_type>;
    using object                  = [:subject:];
    using joint =
        detail::joint_change<object, ^^std::remove_reference_t<decltype(std::get<2 * Is>(pairs))>...>;

    const std::array targets{target_at<joint>(self, std::get<2 * Is>(pairs))...};
    if constexpr(not std::is_const_v<self_type>)
    {
      std::tuple<std::remove_cvref_t<decltype(std::get<2 * Is>(pairs))>...> values{
          std::get<2 * Is + 1>(std::move(pairs))...};

      std::array<std::size_t, sizeof...(Is)> changed{};
      std::size_t                            count = 0;

      const std::array<void const*, sizeof...(Is)> members{
          std::addressof(std::get<2 * Is>(pairs))...};

      std::array<bool, sizeof...(Is)> written{};

      const auto compare = [&](std::size_t i, auto const& member, auto const& value)
      {
        const auto later = std::span{members}.subspan(i + 1);
        if(std::ranges::contains(later, members[i]) or not detail::differs(member, value))
        {
          return;
        }
        written[i] = true;
        if(targets[i] != joint::unheard)
        {
          changed[count++] = targets[i];
        }
      };
      (compare(Is, std::get<2 * Is>(pairs), std::get<Is>(values)), ...);

      const auto assign = [&]
      {
        ((written[Is] ? void(std::get<2 * Is>(pairs) = std::move(std::get<Is>(values))) : void()),
         ...);
      };
      const auto heard = std::span{changed}.first(count);
      if constexpr(joint::compares)
      {
        typename joint::held before;
        joint::hold(static_cast<object&>(self), heard, before);
        assign();
        joint::announce_changed(static_cast<object&>(self), heard, before);
      }
      else
      {
        assign();
        if(count > 0)
        {
          joint::announce(static_cast<object&>(self), heard);
        }
      }
    }
  }

  /** @brief Hands @p apply the property at the address of @p member, or dies naming @p Super. */
  template <detail::change Change, typename Self, typename T, typename F>
  static void change_at(Self& self, T& member, F apply)
  {
    static constexpr auto subject = detail::subject<Super, Self>;

    static constexpr bool is_const = std::is_const_v<Self>;
    if constexpr(is_const)
    {
      [[maybe_unused]] static constexpr bool checked =
          detail::check_mutable(subject, is_const, Change);
    }
    else
    {
      [[maybe_unused]] static constexpr bool checked =
          detail::check_changeable(subject, ^^T, Change);

      auto& object = static_cast<typename[:subject:]&>(self);
      template for(constexpr auto p :
                   define_static_array(detail::changeable_properties_of(subject, ^^T, Change)))
      {
        using owner  = [:meta::parent_of(p):];
        auto& holder = static_cast<owner&>(object);
        if(std::addressof(access<owner>::template member<p>(holder)) == std::addressof(member))
        {
          apply.template operator()<owner, p>(holder);
          return;
        }
      }

      static constexpr auto name = std::define_static_string(detail::spelled_type_name(subject));
      if constexpr(Change == detail::change::write)
      {
        template for(constexpr auto p :
                     define_static_array(detail::read_only_properties_of(subject, ^^T)))
        {
          using owner = [:meta::parent_of(p):];
          if(std::addressof(access<owner>::template member<p>(static_cast<owner&>(object)))
             == std::addressof(member))
          {
            static constexpr auto property =
                std::define_static_string(detail::published_name_of(p));
            qFatal("reflex.qt: set() on %s was given %s, which is declared .write = false; the "
                   "class writes it with change(member, value)",
                   name,
                   property);
          }
        }
      }
      static constexpr auto verb = std::define_static_string(detail::name_of(Change));
      static constexpr auto kind = std::define_static_string(detail::target_of(Change));
      qFatal("reflex.qt: %s() on %s was given a member that is not %s property of this object",
             verb,
             name,
             kind);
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
  using gadget_base_type = std::remove_cv_t<BaseT>;
  using gadget_own_type  = gadget<Super>;

public:
  using gadget_base_type::gadget_base_type;
  using gadget_own_type::announce;
  using gadget_own_type::property;
  using gadget_own_type::reset;
  using gadget_own_type::resetProperty;
  using gadget_own_type::set;
  using gadget_own_type::setProperty;
  using gadget_own_type::staticMetaObject;

  gadget() = default;

  explicit gadget(gadget_base_type base) : gadget_base_type(std::move(base))
  {}

protected:
  using gadget_own_type::change;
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
