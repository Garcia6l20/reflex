#pragma once

#include <reflex/constant.hpp>
#include <reflex/meta.hpp>
#include <reflex/qt/access.hpp>
#include <reflex/qt/detail/annotations.hpp>
#include <reflex/qt/detail/follow.hpp>
#include <reflex/qt/detail/object_impl.hpp>
#include <reflex/qt/detail/timer.hpp>
#include <reflex/qt/gadget.hpp>

#include <QtCore/qcoreevent.h>
#include <QtCore/qmetaobject.h>
#include <QtCore/qnamespace.h>
#include <QtCore/qobject.h>
#include <QtCore/qobjectdefs.h>

#include <memory>
#include <ranges>
#include <type_traits>
#include <utility>

namespace reflex::qt
{
/** @brief CRTP base publishing @p Super to Qt as a `Q_OBJECT` class
 *
 * ```cpp
 * namespace qt = reflex::qt;
 *
 * struct counter : qt::object<counter>
 * {
 *   [[= qt::prop{}]] int value = 0;
 *
 *   [[= qt::slot]] void bump() { set(value, value + 1); }
 * };
 *
 * QObject::connect(&c, &counter::value, [](int value) { });
 * ```
 *
 * No `Q_OBJECT` macro is written and moc never runs. `metaObject`,
 * `qt_metacast` and `qt_metacall` are overridden here, the `QMetaObject` comes
 * from `gadget<Super>`, and the `QtPrivate` specializations below make stock
 * Qt accept @p Super as a moc'ed class: `HasQ_OBJECT_Macro` so that `connect`
 * and `qobject_cast` admit it, and `FunctionPointer` so that new-style
 * `connect` accepts a `signal` or a property where it expects a member function.
 *
 * A property gets a `<name>Changed` notify signal carrying the new value,
 * unless its annotation says `.notify = false` or `.constant = true`. The
 * member is what `connect` takes. `&Super::propertyChanged<"name">` is the same
 * signal by name, for a private property or a write-only one.
 *
 * A `timer<^^handler> name{this}` data member is a timer driving the member
 * function `handler`; `timerEvent` is overridden here to dispatch it, so a
 * class that overrides `timerEvent` itself takes over that dispatch.
 */
template <typename Super, typename ParentT> class object : public ParentT, public gadget<Super>
{
  template <typename, typename...> friend class detail::signal_decl;
  friend struct detail::dependents_access;

  using inherited_names = std::conditional_t<
      meta::is_subclass_of(^^ParentT, ^^qt::object, meta::access_context::unchecked()),
      QObject,
      ParentT>;

public:
  using parent_type = ParentT;

  using ParentT::ParentT;

  ~object() override = default;

  using gadget<Super>::staticMetaObject;

#ifndef QT_NO_TRANSLATION
  /** @brief The translation of @p text filed under the class, `Q_OBJECT`'s own `tr`.
   *
   * Without it the name would be `QObject::tr`, which looks under `QObject`.
   */
  static QString tr(const char* text, const char* comment = nullptr, int n = -1)
  {
    return staticMetaObject.tr(text, comment, n);
  }
#endif

  const QMetaObject* metaObject() const override
  {
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
  }

  void* qt_metacast(const char* clname) override;
  int   qt_metacall(QMetaObject::Call c, int id, void** a) override;

  using inherited_names::property;
  using gadget<Super>::property;

  using inherited_names::setProperty;
  using gadget<Super>::setProperty;

  using gadget<Super>::announce;
  using gadget<Super>::set;
  using gadget<Super>::reset;
  using gadget<Super>::resetProperty;

  /** @brief emits the notify signal of the property named @p name with @p value
   *
   * Only a property whose annotation leaves `.notify` on has one, so naming a
   * property declared `.notify = false` is a compile error rather than a
   * connect target that never fires. What depends on the property is announced
   * after it. A property of a base is named on the derived class as well, and
   * one the class publishes under the same name comes first.
   */
  template <constant_string name>
    requires(detail::notifier_carries_value(detail::required_property_named(^^Super, *name)))
  void propertyChanged(
      typename[:detail::property_type_of(detail::required_property_named(^^Super, *name)):] value)
  {
    notify<name>(value);
  }

  /** @brief emits the notify signal of the write-only property named @p name */
  template <constant_string name>
    requires(not detail::notifier_carries_value(detail::required_property_named(^^Super, *name)))
  void propertyChanged()
  {
    notify<name>();
  }

protected:
  using gadget<Super>::change;

  /** @brief a signal of @p Super, declared as a data member
   *
   * The one name reflex.qt publishes through the base rather than in
   * namespace `reflex::qt`: a signal has to know the class that emits it, and
   * only the base knows @p Super.
   */
  template <typename... Args> using signal = detail::signal_decl<Super, Args...>;

  void timerEvent(QTimerEvent* event) override;

private:
  /** @brief what the class of the object tells when a property of a base changes, null with nothing
   *
   * Called where a base announces, so it answers for the class whose constructor or
   * destructor runs, and never for one further down.
   */
  virtual auto reflex_qt_dependents() const -> detail::derived_dependents const*
  {
    return detail::derived_dependents_of<Super>();
  }

  template <constant_string name> void notify(auto&... value)
  {
    static constexpr auto declared = detail::required_property_named(^^Super, *name);

    [[maybe_unused]] static constexpr bool checked = detail::check_notifying(declared);

    if constexpr(parent_of(declared) != dealias(^^Super))
    {
      using owner = [:parent_of(declared):];
      static_cast<owner&>(static_cast<Super&>(*this))
          .owner::template propertyChanged<name>(std::move(value)...);
    }
    else
    {
      using reached = detail::steps_reached<Super, declared>;

      auto&                              self = static_cast<Super&>(*this);
      const detail::derived_write<Super> above{self, reached{}, false};
      const auto                         emission = [&]
      { detail::emit_generated<Super, declared>(*this, value...); };

      if constexpr(detail::has_dependents_on(^^Super, declared))
      {
        detail::announce_with_dependents<Super, declared>(
            self, detail::watch<Super>(self), emission);
      }
      else
      {
        emission();
      }
      above.announce(reached{});
    }
  }

  template <typename... Args, typename... CallArgs>
  void trigger(detail::signal_decl<Super, Args...>* sig, CallArgs const&... args);
};

template <typename Super, typename ParentT>
void object<Super, ParentT>::timerEvent(QTimerEvent* event)
{
  [[maybe_unused]] static constexpr bool checked = detail::check_timers<Super>();

  auto& self = *static_cast<Super*>(this);
  template for(constexpr auto m : define_static_array(detail::timer_members_of(^^Super)))
  {
    if(access<Super>::template member<m>(self).id_ == event->timerId())
    {
      constexpr auto handler = detail::timer_handler_of(m);
      using handler_owner    = [:meta::parent_of(handler):];
      access<handler_owner>::template call<handler>(static_cast<handler_owner&>(self));
      return;
    }
  }
  ParentT::timerEvent(event);
}

template <typename Super, typename ParentT>
void* object<Super, ParentT>::qt_metacast(const char* clname)
{
  return detail::object_impl<Super, ParentT>::metacast(static_cast<Super*>(this), clname);
}

template <typename Super, typename ParentT>
int object<Super, ParentT>::qt_metacall(QMetaObject::Call c, int id, void** a)
{
  id = ParentT::qt_metacall(c, id, a);
  if(id < 0)
  {
    return id;
  }
  return detail::object_impl<Super, ParentT>::metacall(static_cast<Super*>(this), c, id, a);
}

template <typename Super, typename ParentT>
template <typename... Args, typename... CallArgs>
void object<Super, ParentT>::trigger(detail::signal_decl<Super, Args...>* sig,
                                     CallArgs const&... args)
{
  using strings = typename detail::gadget_impl<Super>::strings;

  auto& self = *static_cast<Super*>(this);
  template for(constexpr auto i : std::views::iota(0uz, strings::method_count))
  {
    if constexpr(strings::methods[i].kind == detail::method_kind::signal_member
                 and not strings::methods[i].cloned
                 and dealias(remove_const(type_of(strings::methods[i].member)))
                         == ^^detail::signal_decl<Super, Args...>)
    {
      if(&access<Super>::template member<strings::methods[i].member>(self) == sig)
      {
        QMetaObject::activate<void>(this, &staticMetaObject, int(i), nullptr, args...);
        return;
      }
    }
  }
}
}

namespace reflex::qt::detail
{
/** @brief @p receiver as the @p Super whose @p target a signal is connected to, or null
 *
 * Qt checks the class of a receiver for a member function only. For a data
 * member any `QObject` compiles, so a wrong one is reported here. It is a
 * warning and not fatal, because a correct program gets here too: a base class
 * deleting its children in its destructor still delivers their signals, to an
 * object whose own class is gone by then.
 */
template <typename Super> Super* checked_receiver(QObject* receiver, const char* target)
{
  auto* const object = qobject_cast<Super*>(receiver);
  if(object == nullptr)
  {
    static constexpr auto name     = std::define_static_string(spelled_type_name(^^Super));
    const char* const     received = receiver->metaObject()->className();
    qWarning("reflex.qt: a signal connected to a %s of %s delivered nothing: the receiver is a %s%s",
             target,
             name,
             received,
             qstrcmp(name, received) == 0
                 ? " of another shared library; give the class default visibility"
                 : ", or is being destroyed and no longer a full object");
  }
  return object;
}

/** @brief writes a signal's argument to the property @p member of @p receiver */
template <typename Super, typename T>
void deliver_to_property(QObject* receiver, T Super::* member, std::type_identity_t<T> value)
{
  if(auto* const object = checked_receiver<Super>(receiver, "property"))
  {
    static_cast<gadget<Super>&>(*object).set(object->*member, std::move(value));
  }
}
}

QT_BEGIN_NAMESPACE
namespace QtPrivate
{
/** @brief the answer `Q_OBJECT` gives for a class that names itself
 *
 * `qobject_cast` and `findChild` ask it. A class that does not name itself has the
 * metaobject of its base, and a cast to it would accept any object of the base.
 */
template <typename Super>
  requires(reflex::meta::is_complete_type(^^Super)
           and reflex::meta::is_subclass_of(^^Super,
                                            ^^reflex::qt::object,
                                            reflex::meta::access_context::unchecked()))
struct HasQ_OBJECT_Macro<Super>
{
  static_assert(reflex::qt::detail::declarations_seen<Super>);

  enum
  {
    Value = reflex::qt::detail::is_reflex_base(dealias(^^Super))
            or reflex::qt::detail::has_own_metaobject(dealias(^^Super))
  };
};

template <typename ObjectT, typename... Args>
struct FunctionPointer<reflex::qt::detail::signal_decl<ObjectT, Args...> ObjectT::*>
{
  using Object     = ObjectT;
  using Arguments  = List<reflex::qt::detail::drop_default_t<Args>...>;
  using ReturnType = void;
  using Function   = reflex::qt::detail::signal_decl<ObjectT, Args...> ObjectT::*;

  enum
  {
    ArgumentCount             = sizeof...(Args),
    IsPointerToMemberFunction = true
  };

  template <typename SignalArgs, typename R> static void call(Function f, QObject* o, void** arg)
  {
    auto* const self = reflex::qt::detail::checked_receiver<Object>(o, "signal");
    if(self == nullptr)
    {
      return;
    }
    [&]<typename... CallArgs>(List<CallArgs...>)
    {
      [&]<std::size_t... I>(std::index_sequence<I...>)
      {
        (self->*f)(*reinterpret_cast<std::remove_reference_t<CallArgs>*>(arg[I + 1])...);
      }(std::index_sequence_for<CallArgs...>());
    }(SignalArgs());
  }
};

/** @brief lets a slot returning nothing observe a getter returning a reference
 *
 * Qt has two specializations for the pair and neither is the better one, so any
 * `connect` on it stops the build. No pair Qt accepts comes here.
 */
template <typename A> struct AreArgumentsCompatible<void, A&>
{
  enum
  {
    value = true
  };
};

/** @brief lets `connect` take a property's data member, as signal and as slot
 *
 * As a signal it stands for the notify signal. The type promises one argument
 * for every member it admits, so `qt_static_metacall` recognizes only a
 * property whose notify signal carries the value. Qt reports any other as
 * "signal not found".
 *
 * As a slot it is a `set` on the receiver. Qt asks a receiver of a data member
 * to be a `QObject` and nothing more, so its class is checked at delivery.
 */
template <typename ObjectT, typename T>
  requires(not reflex::meta::is_function_type(^^T)
           and not reflex::meta::is_template_instance_of(^^T, ^^reflex::qt::detail::signal_decl)
           and reflex::meta::is_complete_type(^^ObjectT)
           and reflex::meta::is_subclass_of(^^ObjectT,
                                            ^^reflex::qt::object,
                                            reflex::meta::access_context::unchecked()))
struct FunctionPointer<T ObjectT::*>
{
  using Object     = ObjectT;
  using Arguments  = List<T>;
  using ReturnType = void;
  using Function   = T ObjectT::*;

  enum
  {
    ArgumentCount             = reflex::qt::detail::declarations_seen<ObjectT>
                                        and reflex::qt::detail::check_connectable(^^ObjectT, ^^T)
                                    ? 1
                                    : 0,
    IsPointerToMemberFunction = true
  };

  template <typename SignalArgs, typename R>
  static void call(Function member, QObject* receiver, void** args)
  {
    [&]<typename Argument>(List<Argument>)
    {
      reflex::qt::detail::deliver_to_property<Object>(
          receiver, member, *reinterpret_cast<std::remove_reference_t<Argument>*>(args[1]));
    }(SignalArgs());
  }
};
}
QT_END_NAMESPACE
