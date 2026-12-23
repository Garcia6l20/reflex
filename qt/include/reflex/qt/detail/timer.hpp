#pragma once

#include <reflex/const_check.hpp>
#include <reflex/meta.hpp>
#include <reflex/qt/access.hpp>

#include <QtCore/qlogging.h>
#include <QtCore/qmetaobject.h>
#include <QtCore/qnamespace.h>
#include <QtCore/qobject.h>
#include <QtCore/qthread.h>

#include <chrono>
#include <cstddef>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace reflex::qt
{
template <typename Super> class gadget;
template <typename Super, typename ParentT> class object;

namespace detail
{
/** @brief rejects a timer declaration naming anything it cannot call with no argument */
consteval bool check_timer_handler(meta::info Handler)
{
  REFLEX_META_CHECK(meta::is_function(Handler) and meta::is_class_member(Handler)
                        and not meta::is_static_member(Handler),
                    "a timer names a non-static member function, but "
                        + std::string{display_string_of(Handler)} + " is not one",
                    Handler);
  REFLEX_META_CHECK(meta::min_arity_of(Handler) == 0,
                    "a timer calls its handler with no argument, and "
                        + std::string{display_string_of(Handler)} + " requires one",
                    Handler);
  return true;
}
}

namespace detail
{
consteval bool check_timer_owner(meta::info Owner, meta::info handler);
}

/** @brief a timer calling the member function @p Handler, declared as a data member
 *
 * ```cpp
 * namespace qt = reflex::qt;
 *
 * struct poller : qt::object<poller>
 * {
 *   void tick();
 *   qt::timer<^^tick> poll{this};
 *
 *   void begin() { poll.start(50ms); }
 * };
 * ```
 *
 * The owner's `timerEvent` dispatches it, on the owner's thread. The storage is
 * a member because it cannot live in the CRTP base: `object<Super, ParentT>` is
 * instantiated while @p Super is still incomplete, so a table sized from its
 * members is not spellable there. A class with no timer pays nothing.
 */
template <meta::info Handler> class timer
{
  consteval
  {
    detail::check_timer_handler(Handler);
  }

public:
  /** @brief Deleted, since a timer runs on the object that owns it. */
  timer() = delete("a timer is constructed with its owner: write timer<^^handler> name{this}");

  /** @brief Ties the timer to @p owner, whose class has to declare it. */
  template <typename Owner> timer(Owner* owner) noexcept
  {
    [[maybe_unused]] static constexpr bool checked = detail::check_timer_owner(^^Owner, Handler);
    if constexpr(std::is_convertible_v<Owner*, QObject*>)
    {
      owner_ = owner;
    }
  }

  timer(timer const&)            = delete;
  timer& operator=(timer const&) = delete;

  /** @brief Starts the timer, or restarts a running one with @p interval.
   *
   * An interval over a hundred years counts as a hundred years, so
   * `std::chrono::milliseconds::max()` never fires. Qt warns about a negative
   * one and takes a millisecond.
   *
   * @return whether the timer was started. `false` when Qt refused, which it
   *         does on a thread with no event dispatcher, and the timer is then
   *         stopped. Also `false`, with a warning and nothing changed, when
   *         called from another thread than the owner's.
   */
  template <typename Rep, typename Period>
    requires(not std::chrono::treat_as_floating_point_v<Rep>)
  bool start(std::chrono::duration<Rep, Period> interval,
             Qt::TimerType                      type = Qt::CoarseTimer)
  {
    if(not on_owner_thread("start"))
    {
      return false;
    }
    stop();
    id_ = owner_->startTimer(in_nanoseconds(interval), type);
    return isActive();
  }

  /** @brief Starts the timer, or restarts a running one, every @p milliseconds. */
  bool start(int milliseconds, Qt::TimerType type = Qt::CoarseTimer)
  {
    return start(std::chrono::milliseconds{milliseconds}, type);
  }

  /** @brief Stops the timer.
   *
   * @return whether it was running. `false`, with a warning and nothing
   *         changed, when called from another thread than the owner's.
   */
  bool stop()
  {
    if(not on_owner_thread("stop") or not isActive())
    {
      return false;
    }
    owner_->killTimer(std::exchange(id_, 0));
    return true;
  }

  /** @brief Whether the timer is running. */
  [[nodiscard]] bool isActive() const noexcept
  {
    return id_ != 0;
  }

private:
  template <typename, typename> friend class object;

  /** @brief @p interval in nanoseconds, at most a hundred years either way
   *
   * Compared as `long double`: the common type of an unsigned interval and a
   * signed limit is unsigned, and other pairs overflow on the way to it.
   */
  template <typename Rep, typename Period>
  static constexpr auto in_nanoseconds(std::chrono::duration<Rep, Period> interval)
      -> std::chrono::nanoseconds
  {
    using wide = std::chrono::duration<long double>;

    constexpr std::chrono::hours longest{24 * 36'500};
    if(wide{interval} > wide{longest})
    {
      return longest;
    }
    if(wide{interval} < -wide{longest})
    {
      return -longest;
    }
    return std::chrono::duration_cast<std::chrono::nanoseconds>(interval);
  }

  bool on_owner_thread(const char* call) const
  {
    static constexpr auto handler = std::define_static_string(display_string_of(Handler));
    if(owner_ == nullptr)
    {
      qWarning("reflex.qt: %s() on the timer of %s does nothing, its owner is not a QObject",
               call,
               handler);
      return false;
    }
    if(owner_->thread() != QThread::currentThread())
    {
      qWarning("reflex.qt: %s() on the timer of %s was called from another thread than the one its "
               "%s lives in",
               call,
               handler,
               owner_->metaObject()->className());
      return false;
    }
    return true;
  }

  QObject* owner_ = nullptr;
  int      id_    = 0;
};

namespace detail
{
consteval auto timer_type_of(meta::info M) -> meta::info
{
  return meta::dealias(meta::remove_const(type_of(M)));
}

consteval bool is_timer_member(meta::info M)
{
  return meta::is_template_instance_of(timer_type_of(M), ^^timer);
}

/** @brief the member function a timer member drives
 *
 * `template_arguments_of` yields a reflection *of* a value argument, so an
 * `std::meta::info` parameter comes back wrapped one level deep and must be
 * unwrapped before it compares equal to the handler's own reflection.
 */
consteval auto timer_handler_of(meta::info M) -> meta::info
{
  return extract<meta::info>(template_arguments_of(timer_type_of(M))[0]);
}

/** @brief the timer member driving @p handler, or `meta::null`
 *
 * @p Super's own members come first, then its bases depth-first.
 */
consteval auto timer_member_of(meta::info Super, meta::info handler) -> meta::info
{
  for(auto m : meta::nonstatic_data_members_of(Super, meta::access_context::unchecked()))
  {
    if(is_timer_member(m) and timer_handler_of(m) == handler)
    {
      return m;
    }
  }
  for(auto b : bases_of(Super, meta::access_context::unchecked()))
  {
    if(const auto found = timer_member_of(type_of(b), handler); found != meta::null)
    {
      return found;
    }
  }
  return meta::null;
}

/** @brief the timer members @p Super declares itself
 *
 * A base's timers are dispatched by that base's own `timerEvent`, which the
 * derived one delegates to, so this walk is deliberately not recursive.
 */
consteval auto timer_members_of(meta::info Super) -> std::vector<meta::info>
{
  std::vector<meta::info> list;
  for(auto m : meta::nonstatic_data_members_of(Super, meta::access_context::unchecked()))
  {
    if(is_timer_member(m))
    {
      list.push_back(m);
    }
  }
  return list;
}

/** @brief rejects an owner whose `timerEvent` would never dispatch @p handler
 *
 * `object<Super>` dispatches the timers `Super` declares, so the class holding
 * the member has to be some `object`'s own argument. A gadget has its rejection
 * when its metaobject is built.
 */
consteval bool check_timer_owner(meta::info Owner, meta::info handler)
{
  constexpr auto ctx    = meta::access_context::unchecked();
  const auto     member = timer_member_of(Owner, handler);
  REFLEX_META_CHECK(member != meta::null,
                    "a timer for " + std::string{display_string_of(handler)} + " is owned by a "
                        + class_name_of(Owner)
                        + ", which declares no such timer and would never fire it; write {this}",
                    handler);

  const auto declaring = parent_of(member);
  for(auto b : bases_of(declaring, ctx))
  {
    const auto base = dealias(type_of(b));
    REFLEX_META_CHECK(
        meta::is_subclass_of(declaring, substitute(^^qt::gadget, {declaring}), ctx)
            or (not meta::is_subclass_of(base, ^^QObject, ctx) and base != ^^QObject),
        "the timer " + std::string{identifier_of(member)} + " of " + class_name_of(declaring)
            + " would never fire, since " + class_name_of(declaring)
            + " does not name itself in reflex::qt::object; derive reflex::qt::object<"
            + std::string{display_string_of(declaring)} + ", "
            + std::string{display_string_of(base)} + ">",
        member);
  }
  return true;
}

/** @brief rejects a timer @p Super's `timerEvent` cannot dispatch */
consteval bool validate_timers(meta::info Super)
{
  const auto members = timer_members_of(Super);
  for(std::size_t i = 0; i < members.size(); ++i)
  {
    const auto handler = timer_handler_of(members[i]);
    const auto owner   = meta::parent_of(handler);

    REFLEX_META_CHECK(
        owner == Super or meta::is_subclass_of(Super, owner, meta::access_context::unchecked()),
        "the timer " + std::string{identifier_of(members[i])} + " names "
            + std::string{display_string_of(handler)}
            + ", a member function of neither its own class nor a base",
        members[i]);

    for(std::size_t j = i + 1; j < members.size(); ++j)
    {
      REFLEX_META_CHECK(timer_handler_of(members[j]) != handler,
                        "the timers " + std::string{identifier_of(members[i])} + " and "
                            + std::string{identifier_of(members[j])} + " both name "
                            + std::string{display_string_of(handler)}
                            + "; declare one timer per handler",
                        members[j]);
    }
  }
  return true;
}

/** @brief rejects every timer of @p Super its `timerEvent` cannot dispatch or splice */
template <typename Super> consteval bool check_timers()
{
  validate_timers(^^Super);
  template for(constexpr auto m : define_static_array(timer_members_of(^^Super)))
  {
    qt::access<Super>::require_reachable(m);
    constexpr auto handler = timer_handler_of(m);
    using handler_owner    = [:meta::parent_of(handler):];
    qt::access<handler_owner>::require_reachable(handler);
  }
  return true;
}
}
}
