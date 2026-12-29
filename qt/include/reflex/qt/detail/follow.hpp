#pragma once

#include <reflex/const_check.hpp>
#include <reflex/meta.hpp>
#include <reflex/qt/access.hpp>
#include <reflex/qt/detail/property.hpp>

#include <QtCore/qlogging.h>
#include <QtCore/qmetaobject.h>
#include <QtCore/qobject.h>
#include <QtCore/qpointer.h>

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace reflex::qt
{
namespace detail
{
/** @brief the object that @p holder is, refers to or points to, null with none */
template <typename T> auto object_in(T& holder)
{
  if constexpr(meta::is_class_type(^^T) and meta::is_base_of_type(^^QObject, ^^T))
  {
    return std::addressof(holder);
  }
  else if constexpr(std::is_pointer_v<T> or requires { holder.operator->(); })
  {
    return std::to_address(holder);
  }
  else
  {
    return nullptr;
  }
}

/** @brief a property to connect to: the class that has it, and its published name there */
struct far_property
{
  meta::info  owner;
  char const* name;

  friend consteval bool operator==(far_property const&, far_property const&) = default;
};

/** @brief whether @p Class or a base of it is of moc, which keeps its properties as strings */
consteval bool has_moc_class(meta::info Class)
{
  for(auto b : bases_of(Class, meta::access_context::unprivileged()))
  {
    const auto base = dealias(type_of(b));
    if(meta::is_base_of_type(^^QObject, base) and ^^QObject != base and has_moc_class(base))
    {
      return true;
    }
  }
  return not names_itself(Class)
     and not is_reflex_base(Class)
     and meta::member_named(Class, "staticMetaObject", meta::access_context::unchecked())
      != meta::null;
}

/** @brief what @p far means for a holder with a @p Class, rejecting what nobody would hear
 *
 * A name that a class of moc may know is looked up when the connection is made.
 */
consteval auto resolve_far(meta::info Class, far_input const& far) -> far_property
{
  const std::string through = "the qt::through of " + std::string{identifier_of(far.holder)};
  const std::string holds =
      through + ", which holds a " + std::string{display_string_of(Class)} + ", names ";
  auto p = far.property;
  if(p != meta::null)
  {
    const auto owner  = has_parent(p) ? parent_of(p) : meta::null;
    const bool member = owner != meta::null and meta::is_type(owner) and meta::is_class_type(owner);
    const std::string named = holds + std::string{display_string_of(p)};
    REFLEX_META_CHECK(
        member and (owner == Class or meta::is_base_of_type(owner, Class)),
        named + ", which is no member of it", far.holder);
    REFLEX_META_CHECK(
        declares_property(owner, p),
        named
            + ", which is no property reflex.qt knows; "
            + (names_itself(owner) ? "annotate it with prop{}"
                                   : "give the name of the property, as in Q_PROPERTY"),
        far.holder);
  }
  else
  {
    p = reachable_property_named(Class, far.name);
    if(p == meta::null and (std::string_view{far.name} == "objectName" or has_moc_class(Class)))
    {
      return {Class, far.name};
    }
    if(p == meta::null)
    {
      check_not_renamed(Class, far.name);
    }
    REFLEX_META_CHECK(
        p != meta::null,
        holds
            + far.name
            + ", and "
            + std::string{display_string_of(Class)}
            + " has no property of that name",
        far.holder);
  }
  const std::string named = holds + std::string{published_name_of(p)};
  REFLEX_META_CHECK(
      meta::is_subclass_of(parent_of(p), ^^qt::object, meta::access_context::unchecked()),
      named
          + ", which its base "
          + class_name_of(parent_of(p))
          + " declares, a gadget without signals",
      far.holder);
  REFLEX_META_CHECK(
      not property_spec_of(p).constant,
      named + ", which is constant and never changes; drop it from qt::depends", far.holder);
  REFLEX_META_CHECK(
      property_spec_of(p).notifying(),
      named + ", which publishes no notify signal; drop its .notify = false", far.holder);
  return {parent_of(p), std::define_static_string(published_name_of(p))};
}

/** @brief one connection of a `qt::follow`, and the properties it tells */
struct far_link
{
  far_property              far;
  constant_list<meta::info> dependents;
};

/** @brief what @p Super reaches through @p Holder, which holds a @p Class, each property once */
consteval auto far_links_of(meta::info Super, meta::info Holder, meta::info Class)
    -> std::vector<far_link>
{
  std::vector<far_property>            named;
  std::vector<std::vector<meta::info>> dependents;
  for(auto p : properties_of(Super))
  {
    if(is_backed(p))
    {
      continue;
    }
    for(auto const& far : far_inputs_of(p))
    {
      if(far.holder != Holder)
      {
        continue;
      }
      const auto found = resolve_far(Class, far);
      const auto place = std::size_t(std::ranges::find(named, found) - named.begin());
      if(place == named.size())
      {
        named.push_back(found);
        dependents.emplace_back();
      }
      if(not std::ranges::contains(dependents[place], p))
      {
        dependents[place].push_back(p);
      }
    }
  }
  std::vector<far_link> links;
  for(std::size_t i = 0; i < named.size(); ++i)
  {
    links.push_back({named[i], keep(dependents[i])});
  }
  return links;
}

/** @brief every property of @p Super that reaches something through @p Holder */
consteval auto far_dependents_of(meta::info Super, meta::info Holder) -> std::vector<meta::info>
{
  std::vector<meta::info> found;
  for(auto p : properties_of(Super))
  {
    if(not is_backed(p) and std::ranges::any_of(far_inputs_of(p), [&](far_input const& far) {
         return far.holder == Holder;
       }))
    {
      found.push_back(p);
    }
  }
  return found;
}

/** @brief rejects a `qt::follow` that @p Super does not declare, or with a holder it cannot read */
template <typename Super, meta::info Holder> consteval bool check_follow()
{
  const std::string named = "the qt::follow of " + std::string{display_string_of(Holder)};
  check_instantiated(named + " names ", Holder, ^^Super);
  REFLEX_META_CHECK(
      meta::is_subclass_of(^^Super, ^^qt::object, meta::access_context::unchecked()),
      named
          + " is owned by a "
          + class_name_of(^^Super)
          + ", which is no qt::object and has no property to announce",
      ^^Super);
  REFLEX_META_CHECK(
      meta::is_nonstatic_data_member(Holder)
          and (parent_of(Holder) == dealias(^^Super) or meta::is_base_of_type(parent_of(Holder), ^^Super)),
      named + " names no data member of " + class_name_of(^^Super), ^^Super);
  REFLEX_META_CHECK(
      links_of(^^Super, Holder).size() == 1,
      named
          + " is owned by a "
          + class_name_of(^^Super)
          + ", which has to declare it, once; write {this}",
      ^^Super);
  using owner = [:parent_of(Holder):];
  using held =
      std::remove_pointer_t<decltype(object_in(std::declval<typename[:type_of(Holder):]&>()))>;
  REFLEX_META_CHECK(
      not meta::is_class_type(^^held) or meta::is_complete_type(^^held),
      named
          + " holds a "
          + std::string{display_string_of(dealias(^^held))}
          + ", which is only declared here; define the constructor of "
          + class_name_of(^^Super)
          + " where the class is complete",
      ^^Super);
  REFLEX_META_CHECK(
      meta::is_class_type(^^held) and meta::is_base_of_type(^^QObject, ^^held),
      named
          + " names a member of type "
          + std::string{display_string_of(type_of(Holder))}
          + ", which neither is nor points to a QObject",
      ^^Super);
  access<owner>::require_reachable(Holder);
  access<Super>::require_reachable(links_of(^^Super, Holder).front());
  return true;
}

/** @brief whether @p Holder is a `QPointer`, null once its object is destroyed */
consteval bool clears_itself(meta::info Holder)
{
  return meta::is_template_instance_of(dealias(meta::remove_const(type_of(Holder))), ^^QPointer);
}

/** @brief the connections to the object in a holder, cut before the class of the owner is gone */
class object_link
{
public:
  object_link() = default;

  ~object_link()
  {
    cut();
  }

  object_link(object_link const&)            = delete;
  object_link& operator=(object_link const&) = delete;

  /** @brief whether @p object has the address of the one followed, which may be dead */
  bool holds(QObject const* object) const noexcept
  {
    return object_ == object;
  }

  /** @brief whether the object followed is dead, or tells its end by now */
  bool lost() const noexcept
  {
    return object_ != nullptr and alive_.isNull();
  }

  /** @brief Forgets an object that is dead, since the holder may have another at its address. */
  void renew()
  {
    if(lost())
    {
      follow(nullptr);
    }
  }

  /** @brief Leaves the object followed for @p object, which may be null. */
  void follow(QObject const* object)
  {
    cut();
    object_ = object;
    alive_  = object;
  }

  void add(QMetaObject::Connection connection)
  {
    connections_.push_back(std::move(connection));
  }

private:
  void cut()
  {
    for(auto const& connection : connections_)
    {
      QObject::disconnect(connection);
    }
    connections_.clear();
  }

  QObject const*                       object_ = nullptr;
  QPointer<QObject const>              alive_;
  std::vector<QMetaObject::Connection> connections_;
};

/** @brief a byte whose address names what tells @p Dependents for a change of another object */
template <meta::info... Dependents> inline char far_change_tag{};

/** @brief Announces @p Property again within its own announcement, unless its value was told. */
template <typename Super, meta::info Property> void announce_if_untold(Super& self)
{
  bool stands = false;
  if constexpr(last_told<Super, Property>::compares)
  {
    running_accessor::for_each<Super, Property>(
        self, [&](auto& told, auto&) { stands = stands or told.stands(self); });
  }
  if(not stands)
  {
    last_told<Super, Property> told;
    const running_accessor     running{
        std::addressof(std::as_const(self)), &property_tag<Property>, &told};
    announce_property<Super, Property>(self);
  }
}

/** @brief Announces @p Dependents as one change, for a change of another object.
 *
 * The news of two objects that depend on each other comes back here. The second time
 * round the values are kept, and it ends when they are the ones told.
 */
template <typename Super, meta::info... Dependents> void announce_far_change(Super& self)
{
  void const* const object = std::addressof(std::as_const(self));
  auto* const       tag    = &far_change_tag<Dependents...>;
  if(not running_accessor::runs(object, tag))
  {
    const running_accessor running{object, tag, nullptr};
    if constexpr(sizeof...(Dependents) == 1)
    {
      (announce_property<Super, Dependents>(self), ...);
    }
    else
    {
      using joint = joint_change<Super, Dependents...>;
      static constexpr std::array positions{joint::template position_of<Dependents>()...};
      joint::announce(self, positions);
    }
    return;
  }
  const auto alive = watch<Super>(self);
  ((alive ? announce_if_untold<Super, Dependents>(self) : void()), ...);
}

consteval auto far_change_of(meta::info Super, auto const& dependents) -> meta::info
{
  std::vector<meta::info> arguments{Super};
  for(auto p : dependents)
  {
    arguments.push_back(meta::reflect_constant(p));
  }
  return substitute(^^announce_far_change, arguments);
}
} // namespace detail

/** @brief follows the object that the data member @p Holder holds, for `qt::through`
 *
 * ```cpp
 * struct tower : qt::object<tower>
 * {
 *   explicit tower(game& g) : board{&g}
 *   {}
 *
 *   [[= qt::prop{}]] int          level = 1;
 *   [[= qt::prop{}]] game*        board;
 *   qt::follow<^^board>           board_link{this};
 *
 *   [[= qt::prop{}, = qt::depends<^^level, qt::through<^^board, "gold">>]] bool canUpgrade() const;
 * };
 * ```
 *
 * It is declared below the holder, and connects when it is constructed, to the notify
 * signal of each property named. When the holder is a property, a write of it by `set`
 * or `change` moves the connections before what depends on it is announced. A plain
 * assignment needs an `announce` after it.
 *
 * The connections end with this member, before the class of the owner is gone. With a
 * `QPointer` as holder, the end of the object it holds is a change as well.
 */
template <meta::info Holder> class follow
{
public:
  /** @brief Deleted, since the owner is what the object followed announces to. */
  follow() = delete("a follow is constructed with its owner: write follow<^^holder> name{this}");

  /** @brief Connects to the object in the holder of @p owner, whose class has to declare this. */
  template <typename Owner> follow(Owner* owner)
  {
    [[maybe_unused]] static constexpr bool checked = detail::check_follow<Owner, Holder>();
    if constexpr(checked)
    {
      update(*owner);
      if(held_by(*owner) == nullptr)
      {
        check_moc_names<Owner>();
      }
    }
  }

  follow(follow const&)            = delete;
  follow& operator=(follow const&) = delete;

private:
  template <typename Super, meta::info Property> friend void detail::update_links(Super&);
  template <typename Super, meta::info Property> friend void detail::renew_links(auto&);

  template <typename Super> static auto held_by(Super& self)
  {
    using owner = [:meta::parent_of(Holder):];
    return detail::object_in(access<owner>::template member<Holder>(static_cast<owner&>(self)));
  }

  template <typename Super> static consteval auto links()
  {
    using held = std::remove_cv_t<std::remove_pointer_t<decltype(held_by(std::declval<Super&>()))>>;
    return define_static_array(detail::far_links_of(^^Super, Holder, dealias(^^held)));
  }

  /** @brief the notify signal to connect to, with a warning for a name that a class of moc lacks */
  template <typename Class, char const* name> static auto signal_of() -> QMetaMethod
  {
    const auto& meta   = Class::staticMetaObject;
    const auto  signal = meta.property(meta.indexOfProperty(name)).notifySignal();
    if(not signal.isValid())
    {
      qWarning(
          "reflex.qt: %s has no property %s with a notify signal to follow", meta.className(),
          name);
    }
    return signal;
  }

  /** @brief Looks up the names that only a run can, while there is no object to connect to. */
  template <typename Super> static void check_moc_names()
  {
    template for(constexpr auto link : links<Super>())
    {
      if constexpr(detail::has_moc_class(link.far.owner))
      {
        signal_of<typename[:link.far.owner:], link.far.name>();
      }
    }
  }

  template <typename Super> void update(Super& self)
  {
    auto* const object = held_by(self);
    if constexpr(detail::clears_itself(Holder))
    {
      if(object != nullptr)
      {
        link_.renew();
      }
    }
    if(link_.holds(object) or awaits_end(object))
    {
      return;
    }
    link_.follow(object);
    if(object == nullptr)
    {
      return;
    }
    template for(constexpr auto link : links<Super>())
    {
      if(const auto signal = signal_of<typename[:link.far.owner:], link.far.name>();
         signal.isValid())
      {
        static constexpr auto tell = &[:detail::far_change_of(^^Super, link.dependents):];
        link_.add(QMetaObject::connect(object, signal, &self, hear<Super>(self, tell)));
      }
    }
    if constexpr(detail::clears_itself(Holder))
    {
      static constexpr auto tell =
          &[:detail::far_change_of(^^Super, detail::far_dependents_of(^^Super, Holder)):];
      link_.add(QObject::connect(object, &QObject::destroyed, &self, [&self] {
        if(held_by(self) == nullptr)
        {
          tell(self);
        }
      }));
    }
  }

  /** @brief whether the holder lost its object by itself, which the object still says if it has not
   */
  bool awaits_end(QObject const* object) const
  {
    return detail::clears_itself(Holder) and object == nullptr and link_.lost();
  }

  /** @brief a slot that runs @p tell, unless the holder has left the object without a word yet */
  template <typename Super> auto hear(Super& self, void (*tell)(Super&))
  {
    return [this, &self, tell] {
      if(link_.holds(held_by(self)))
      {
        tell(self);
      }
    };
  }

  detail::object_link link_;
};
} // namespace reflex::qt
