#pragma once

#include <reflex/const_check.hpp>
#include <reflex/constant.hpp>
#include <reflex/meta.hpp>
#include <reflex/qt/access.hpp>
#include <reflex/qt/detail/metatype.hpp>
#include <reflex/utils.hpp>

#include <QtCore/qanystringview.h>
#include <QtCore/qbytearrayview.h>
#include <QtCore/qlatin1stringview.h>
#include <QtCore/qobjectdefs.h>
#include <QtCore/qpointer.h>
#include <QtCore/qstringview.h>
#include <QtCore/qttypetraits.h>
#include <QtCore/qutf8stringview.h>

#include <algorithm>
#include <array>
#include <bitset>
#include <concepts>
#include <cstddef>
#include <initializer_list>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace reflex::qt
{
template <typename Super, typename BaseT = void> class gadget;
template <typename Super, typename ParentT> class object;
template <typename T> struct defaulted;
template <meta::info Holder> class follow;

struct slot_t;
struct invocable_t;

consteval bool is_adopted(meta::info T);

namespace detail
{
template <typename ObjectT, typename... Args> class signal_decl;
template <typename Super> struct gadget_impl;
}

/** @brief accessor naming conventions, annotating the class itself */
namespace naming
{
struct qt_style_t
{};

/** @brief finds a property's accessors by the names Qt code usually gives them
 *
 * A property `p1` takes `getP1` as its getter, `setP1` as its setter, `resetP1`
 * as its resetter and `onP1Changed` as its listener, with no annotation on any
 * of them. An annotated accessor still wins over a conventionally named one.
 *
 * An overload set is resolved to the member function fitting the property's
 * type exactly, then to a `const` one. A name taken by functions none of which
 * can be called is an error, and so is a tie. Only the accessors the property
 * calls are looked for, so a read-only one ignores its `setP1`.
 *
 * A `signal` named `p1Changed` becomes the notify signal of `p1`, as if it
 * carried `notifier<^^p1>`. The listener is *not* `p1Changed`: the name belongs
 * to the notify signal, declared or generated.
 *
 * ```cpp
 * namespace qt = reflex::qt;
 *
 * struct [[= qt::naming::qt_style]] data : qt::object<data>
 * {
 *   [[= qt::prop{}]] int p1 = 0;
 *
 *   int  getP1() const { return p1 * 2; }
 *   void setP1(int value) { p1 = value / 2; }
 *   void onP1Changed() {}
 * };
 * ```
 */
inline constexpr qt_style_t qt_style{};
} // namespace naming

/** @brief marks a data member as a `Q_PROPERTY`, or a member function as one it computes
 *
 * The defaults are readable, writable, and notifying through a generated
 * `<name>Changed` signal, which is `Q_PROPERTY(T x MEMBER x NOTIFY xChanged)`
 * plus the signal rather than `MEMBER` alone: moc generates no notify signal
 * for a `MEMBER` property, so `prop{.notify = false}` is the one that reads
 * back like a bare `MEMBER`. Turning a flag off is a designated initializer.
 *
 * ```cpp
 * [[= prop{}]]                  int a;   // read, write, notify
 * [[= prop{.write = false}]]    int b;   // read-only, still notifies
 * [[= prop{.notify = false}]]   int c;   // no cChanged() in the method table
 * [[= prop{.constant = true}]]  int d;   // read-only and silent, both implied
 * ```
 *
 * `constant` implies neither writable nor notifying, which is the only
 * combination Qt accepts: moc rejects `CONSTANT` next to `WRITE` or `NOTIFY`.
 * Since the other flags default to true, an explicit `true` cannot be told
 * apart from the default, so the implication is silent rather than diagnosed.
 * A `const` data member is `constant` whether the annotation says so or not.
 * Read the effective values through @ref writable and @ref notifying.
 *
 * @ref name publishes the member under another name than its C++ one:
 *
 * ```cpp
 * [[= prop{.name = "speed"}]] int m_speed = 0;   // speedChanged, setProperty<"speed">
 * ```
 *
 * On a `const` member function the property is what the function returns. It is
 * read-only without a `qt::setter`, and on an object something has to announce a
 * change, a `qt::notifier`, a setter, a resetter or @ref depends:
 *
 * ```cpp
 * [[= prop{}]] int area() const { return width * height; }
 * [[= notifier<^^area>]] signal<int> areaChanged{this};
 * ```
 */
struct prop
{
  bool read     = true;
  bool write    = true;
  bool notify   = true;
  bool constant = false;
  bool final    = false;
  bool required = false;

  /** @brief The name Qt and the by-name functions know the property by, empty for the C++ one. */
  constant_string name{""};

  /** @brief Whether a property with @ref depends is announced only when its value differs.
   *
   * `set`, `reset` and `change` read the getter before the write and after it.
   * `announce` compares nothing.
   */
  bool compare = false;

  /** @brief Whether the property accepts a write, `constant` taken into account. */
  constexpr bool writable() const noexcept
  {
    return write and not constant;
  }

  /** @brief Whether the property has a notify signal, `constant` taken into account. */
  constexpr bool notifying() const noexcept
  {
    return notify and not constant;
  }
};

template <meta::info Property> struct getter_t
{
};

/** @brief marks a member function as the reader of @p Property
 *
 * ```cpp
 * [[= prop{}]] int p1 = 0;
 * [[= getter<^^p1>]] int getP1() const { return p1 * 2; }
 * ```
 *
 * The property is reflected rather than named, so a typo is a compile error at
 * the annotation instead of an accessor that silently never runs. The member
 * must already be declared, which is the natural order anyway.
 */
template <meta::info Property> inline constexpr getter_t<Property> getter{};

template <meta::info Property> struct setter_t
{
};

/** @brief marks a member function as the writer of @p Property
 *
 * The setter replaces the assignment. The property is read before and after it,
 * and the listener and the notify signal run when the two differ. They run on
 * every write when there is nothing to compare: a property declared
 * `.read = false`, a type without `operator==`, or a view. A setter that applies the
 * value later notifies by itself, with `announce(p1)`.
 *
 * ```cpp
 * [[= setter<^^p1>]] void setP1(int value) { p1 = value / 2; }
 * ```
 */
template <meta::info Property> inline constexpr setter_t<Property> setter{};

template <meta::info Property> struct resetter_t
{
};

/** @brief marks a member function as what resets @p Property
 *
 * It runs on `reset(p1)`, on `QMetaProperty::reset` and when QML assigns
 * `undefined`. The listener and the notify signal follow when the value
 * changed, where moc leaves both to the function.
 *
 * ```cpp
 * [[= resetter<^^p1>]] void resetP1() { p1 = 7; }
 * ```
 */
template <meta::info Property> inline constexpr resetter_t<Property> resetter{};

template <meta::info Property> struct listener_t
{
};

/** @brief marks a member function as the change handler of @p Property
 *
 * Called after a write or a reset that changed the value, before the notify
 * signal if there is one. It may take the value, which is read after the
 * change. A constant property refuses it. A read-only one does not, since
 * `announce` runs it.
 *
 * ```cpp
 * [[= listener<^^p1>]] void onP1Changed(int value) { std::println("p1 = {}", value); }
 * ```
 */
template <meta::info Property> inline constexpr listener_t<Property> listener{};

template <meta::info Property> struct notifier_t
{
};

/** @brief makes a `signal` the notify signal of @p Property
 *
 * The property then generates none of its own. The signal is emitted after a
 * write, with the value when its first argument is of the property's type and
 * with nothing otherwise. One signal may serve several properties.
 *
 * ```cpp
 * [[= prop{}]] int width  = 0;
 * [[= prop{}]] int height = 0;
 * [[= notifier<^^width>, = notifier<^^height>]] signal<> sizeChanged{this};
 * ```
 *
 * The signal is declared below the properties it names.
 */
template <meta::info Property> inline constexpr notifier_t<Property> notifier{};

template <meta::info... Inputs> struct depends_t
{
};

/** @brief names the properties a computed one is computed from
 *
 * ```cpp
 * [[= prop{}]] int width  = 0;
 * [[= prop{}]] int height = 0;
 * [[= prop{}, = depends<^^width, ^^height>]] int area() const { return width * height; }
 * ```
 *
 * A change of an input then announces the computed property after it, with its
 * listener and its notify signal, through any number of steps and once each.
 * The value is not compared. The inputs are properties of the same class,
 * declared above it, or of a `qt::object` it derives. @ref through names one of
 * another object.
 */
template <meta::info... Inputs> inline constexpr depends_t<Inputs...> depends{};

namespace detail
{
/** @brief a property of another object, by its published name or by its reflection */
struct far_ref
{
  constant_string name{""};
  meta::info      property = meta::null;

  consteval far_ref(char const* published) : name{published}
  {}

  consteval far_ref(meta::info reflected) : property{reflected}
  {}
};

template <meta::info Holder, far_ref Far> struct through_t
{
};
}

/** @brief names in @ref depends a property of the object that the member @p Holder holds
 *
 * ```cpp
 * Game*               game;
 * qt::follow<^^game> game_link{this};
 *
 * [[= prop{}, = depends<^^level, through<^^game, "gold">>]] bool canUpgrade() const;
 * ```
 *
 * @p Far is the name of the property, for a class that is not complete yet, or its
 * reflection. The holder is a pointer, a smart pointer such as `QPointer`, a
 * reference or the object itself. The class declares a @ref follow for it. A holder
 * that is a property is an input as well.
 */
template <meta::info Holder, detail::far_ref Far>
inline constexpr meta::info through = ^^detail::through_t<Holder, Far>;

namespace detail
{
/** @brief the @p Template @p Super derives with itself as first argument, `meta::null` with none
 *
 * @param Template `gadget` or `object`
 */
consteval auto own_base_of(meta::info Super, meta::info Template) -> meta::info
{
  const auto find = [Super = dealias(Super), Template](this auto const& self, meta::info from)
      -> meta::info
  {
    for(auto b : bases_of(from, meta::access_context::unchecked()))
    {
      const auto base = dealias(type_of(b));
      if(meta::is_template_instance_of(base, Template)
         and dealias(template_arguments_of(base)[0]) == Super)
      {
        return base;
      }
      if(const auto found = self(base); found != meta::null)
      {
        return found;
      }
    }
    return meta::null;
  };
  return find(Super);
}

/** @brief the `gadget` @p Super derives with itself as first argument, `meta::null` with none */
consteval auto own_gadget_of(meta::info Super) -> meta::info
{
  return own_base_of(Super, ^^qt::gadget);
}

/** @brief whether @p Super derives a `gadget` naming @p Super, through `object` included
 *
 * A class deriving `gadget<other>` alone is published as `other`.
 */
consteval bool derives_own_gadget(meta::info Super)
{
  return own_gadget_of(Super) != meta::null;
}

/** @brief the published class the gadget @p Super extends, `meta::null` with none */
consteval auto gadget_base_of(meta::info Super) -> meta::info
{
  const auto own = own_gadget_of(Super);
  if(own == meta::null)
  {
    return meta::null;
  }
  const auto base = dealias(meta::remove_cv(template_arguments_of(own)[1]));
  return base == ^^void ? meta::null : base;
}

/** @brief whether reflex.qt publishes @p Super under its own name, with a base or without one */
consteval bool names_itself(meta::info Super)
{
  return derives_own_gadget(Super) or is_adopted(Super);
}

/** @brief how many subobjects of the class @p Base an object of @p Super holds, bases of any access */
consteval auto subobjects_of(meta::info Super, meta::info Base) -> std::size_t
{
  std::vector<meta::info> virtuals;
  const auto              count = [&virtuals, Base](this auto const& self, meta::info from) -> std::size_t
  {
    std::size_t found = 0;
    for(auto b : bases_of(from, meta::access_context::unchecked()))
    {
      const auto base = dealias(type_of(b));
      if(is_virtual(b))
      {
        if(std::ranges::contains(virtuals, base))
        {
          continue;
        }
        virtuals.push_back(base);
      }
      found += base == Base ? 1 : self(base);
    }
    return found;
  };
  return dealias(Super) == Base ? 1 : count(dealias(Super));
}

/** @brief the member @p name of @p Super, or of the first public base declaring one
 *
 * A private or protected base is left out: Qt does not see it, and nothing but
 * its own derived class can convert to it.
 */
consteval auto reachable_member_named(meta::info Super, std::string_view name) -> meta::info
{
  const auto own = meta::member_named(Super, name, meta::access_context::unchecked());
  if(own != meta::null)
  {
    return own;
  }
  for(auto b : bases_of(Super, meta::access_context::unprivileged()))
  {
    if(const auto found = reachable_member_named(dealias(type_of(b)), name); found != meta::null)
    {
      return found;
    }
  }
  return meta::null;
}

/** @brief whether a data member holds the value of @p Property */
consteval bool is_backed(meta::info Property)
{
  return meta::is_nonstatic_data_member(Property);
}

/** @brief the type @p Property is declared with, `const` included
 *
 * What a getter returns is copied out, so a computed property has the bare type
 * of the result.
 */
consteval auto declared_type_of(meta::info Property) -> meta::info
{
  return is_backed(Property) ? type_of(Property) : meta::remove_cvref(return_type_of(Property));
}

/** @brief the type a metacall stores @p Property's value in, never `const` */
consteval auto property_type_of(meta::info Property) -> meta::info
{
  return meta::remove_cv(declared_type_of(Property));
}

/** @brief whether @p Property is a `const` member, which nothing can change */
consteval bool is_const_member(meta::info Property)
{
  return is_backed(Property) and meta::is_const_type(declared_type_of(Property));
}

/** @brief whether @p Property is a data member of exactly the type @p type */
consteval bool is_member_of_type(meta::info Property, meta::info type)
{
  return is_backed(Property) and dealias(declared_type_of(Property)) == dealias(type);
}

/** @brief the name Qt knows @p Property by, where `identifier_of` is the C++ one */
consteval auto published_name_of(meta::info Property) -> std::string_view;

/** @brief @p Property's `prop` annotation, `constant` on a `const` member */
consteval auto property_spec_of(meta::info Property) -> prop
{
  auto spec     = meta::annotation_value_of_with<prop>(Property);
  spec.constant = spec.constant or is_const_member(Property);
  return spec;
}

/** @brief whether a write of @p Property is allowed, which a computed one needs a setter for */
consteval bool is_writable(meta::info Property);

/** @brief a constant array a variable template can hold and `extract` can read back */
template <typename T> struct constant_list
{
  T const*    first = nullptr;
  std::size_t count = 0;

  consteval T const* begin() const
  {
    return first;
  }

  consteval T const* end() const
  {
    return first + count;
  }
};

template <typename T> consteval auto keep(std::vector<T> const& list) -> constant_list<T>
{
  const auto kept = std::define_static_array(list);
  return {kept.data(), kept.size()};
}

/** @brief the value of the variable template @p variable for the reflections @p arguments
 *
 * Every class-wide scan and every answer about one property is a variable
 * template read through here. Each is computed once, and GCC counts the
 * operations of each apart: `-fconstexpr-ops-limit` otherwise stops a class
 * of a dozen properties with accessors.
 */
template <typename T, std::size_t N>
consteval T recall(meta::info variable, meta::info const (&arguments)[N])
{
  meta::info constants[N];
  for(std::size_t i = 0; i < N; ++i)
  {
    constants[i] = std::meta::reflect_constant(arguments[i]);
  }
  return extract<T>(substitute(variable, constants));
}

/** @brief a member and the name it is looked up by */
struct named_member
{
  meta::info  member;
  char const* name;
  std::size_t length;

  consteval bool is_named(std::string_view other) const
  {
    return std::string_view{name, length} == other;
  }
};

/** @brief a member function or a signal, and the property an annotation of it names */
struct member_link
{
  meta::info member;
  meta::info property;
};

consteval auto name_member(meta::info member, std::string_view name) -> named_member
{
  return {member, std::define_static_string(name), name.size()};
}

/** @brief the name of the notify signal @p Property generates */
consteval std::string notifier_name_of(meta::info Property)
{
  return std::string{published_name_of(Property)} + "Changed";
}

/** @brief whether the data member @p Member is a `signal` */
consteval bool is_signal(meta::info Member)
{
  return meta::is_template_instance_of(dealias(meta::remove_const(type_of(Member))), ^^signal_decl);
}

/** @brief the properties the `notifier` annotations of @p Member name */
consteval auto notifier_targets_of(meta::info Member) -> std::vector<meta::info>
{
  std::vector<meta::info> targets;
  for(auto a : meta::annotations_of_with(Member, ^^notifier_t))
  {
    targets.push_back(extract<meta::info>(template_arguments_of(type_of(a))[0]));
  }
  return targets;
}

/** @brief the `.name` the annotation of @p Property gives, empty for the C++ name */
consteval auto find_given_name(meta::info Property) -> named_member
{
  for(auto a : meta::annotations_of_with(Property, ^^prop))
  {
    return name_member(Property, *extract<prop const&>(constant_of(a)).name);
  }
  return {Property, nullptr, 0};
}

template <meta::info Property> constexpr named_member found_given_name = find_given_name(Property);

consteval auto published_name_of(meta::info Property) -> std::string_view
{
  const auto given = recall<named_member>(^^found_given_name, {Property});
  return given.length == 0 ? identifier_of(Property) : std::string_view{given.name, given.length};
}

consteval auto scan_functions(meta::info Super) -> std::vector<named_member>
{
  std::vector<named_member> found;
  for(auto m : members_of(Super, meta::access_context::unchecked()))
  {
    if(is_function(m))
    {
      found.push_back(name_member(m, meta::spelling_of(m)));
    }
  }
  return found;
}

consteval auto scan_signals(meta::info Super) -> std::vector<named_member>
{
  std::vector<named_member> found;
  for(auto m : meta::nonstatic_data_members_of(Super, meta::access_context::unchecked()))
  {
    if(is_signal(m) and has_identifier(m))
    {
      found.push_back(name_member(m, identifier_of(m)));
    }
  }
  return found;
}

consteval auto scan_notifiers(meta::info Super) -> std::vector<member_link>
{
  std::vector<member_link> found;
  for(auto m : meta::nonstatic_data_members_of(Super, meta::access_context::unchecked()))
  {
    if(is_signal(m))
    {
      for(auto p : notifier_targets_of(m))
      {
        found.push_back({m, p});
      }
    }
  }
  return found;
}

consteval auto scan_properties(meta::info Super) -> std::vector<meta::info>
{
  std::vector<meta::info> found;
  for(auto m : members_of(Super, meta::access_context::unchecked()))
  {
    if((meta::is_nonstatic_data_member(m) or is_function(m)) and meta::has_annotation(m, ^^prop))
    {
      found.push_back(m);
    }
  }
  return found;
}

consteval auto scan_published_names(meta::info Super) -> std::vector<named_member>
{
  std::vector<named_member> found;
  for(auto p : scan_properties(Super))
  {
    const auto given = find_given_name(p);
    found.push_back(given.length == 0 ? name_member(p, identifier_of(p)) : given);
  }
  return found;
}

template <meta::info Super> constexpr auto kept_functions  = keep(scan_functions(Super));
template <meta::info Super> constexpr auto kept_signals    = keep(scan_signals(Super));
template <meta::info Super> constexpr auto kept_notifiers  = keep(scan_notifiers(Super));
template <meta::info Super> constexpr auto kept_properties = keep(scan_properties(Super));
template <meta::info Super>
constexpr auto kept_published_names = keep(scan_published_names(Super));

/** @brief every member function of @p Super, with its name */
consteval auto functions_of(meta::info Super) -> constant_list<named_member>
{
  return recall<constant_list<named_member>>(^^kept_functions, {Super});
}

/** @brief every signal of @p Super, with its name */
consteval auto signals_of(meta::info Super) -> constant_list<named_member>
{
  return recall<constant_list<named_member>>(^^kept_signals, {Super});
}

/** @brief every property of @p Super, in declaration order */
consteval auto properties_of(meta::info Super) -> constant_list<meta::info>
{
  return recall<constant_list<meta::info>>(^^kept_properties, {Super});
}

/** @brief every property of @p Super, with the name it is published under */
consteval auto published_names_of(meta::info Super) -> constant_list<named_member>
{
  return recall<constant_list<named_member>>(^^kept_published_names, {Super});
}

/** @brief whether @p Super itself publishes @p Property */
consteval bool declares_property(meta::info Super, meta::info Property)
{
  for(auto p : properties_of(Super))
  {
    if(p == Property)
    {
      return true;
    }
  }
  return false;
}

/** @brief whether @p Member belongs to a class template itself, and to no instance of it
 *
 * GCC 16 keeps it so in the annotations of an instance when its type depends on
 * no parameter of the template. Only that class has no size.
 */
consteval bool is_uninstantiated(meta::info Member)
{
  return has_parent(Member) and is_type(parent_of(Member)) and is_class_type(parent_of(Member))
     and size_of(parent_of(Member)) == 0;
}

/** @brief rejects a @p Named that @ref is_uninstantiated, which @p Carrier names in its annotation
 *
 * @param naming the start of the message, up to the name
 */
consteval void check_instantiated(std::string const& naming, meta::info Named, meta::info Carrier)
{
  REFLEX_META_CHECK(not is_uninstantiated(Named),
                    naming + std::string{display_string_of(Named)}
                        + ", which GCC leaves a member of the template, since its type depends on no "
                          "template parameter; declare it with one that does, such as "
                          "std::conditional_t<true, "
                        + std::string{display_string_of(type_of(Named))} + ", T>",
                    Carrier);
}

/** @brief a property as a template argument, in the one spelling @ref properties_of gives it
 *
 * `^^area` and `^^box::area` compare equal, and GCC 16 can still take them for
 * two arguments and emit one symbol twice, which it does for a member function.
 * The constructor settles the spelling before the argument exists. What names no
 * property is kept as it is, for @ref check_declared to reject.
 */
struct property_ref
{
  meta::info value;

  consteval property_ref(meta::info raw) : value{raw}
  {
    if(not has_parent(raw) or not is_type(parent_of(raw)) or not is_class_type(parent_of(raw))
       or is_uninstantiated(raw))
    {
      return;
    }
    for(auto p : properties_of(parent_of(raw)))
    {
      if(p == raw)
      {
        value = p;
        return;
      }
    }
  }
};

/** @brief a `qt::through` in the `depends` annotation of a property */
struct far_input
{
  meta::info  holder;
  meta::info  property;
  char const* name;
};

consteval bool is_through(meta::info Input)
{
  return is_type(Input) and meta::is_template_instance_of(Input, ^^through_t);
}

/** @brief whether a `qt::through` is an annotation of @p Member itself, where nothing reads it */
consteval bool has_stray_through(meta::info Member)
{
  return std::ranges::any_of(annotations_of(Member),
                             [](meta::info a)
                             {
                               return dealias(meta::remove_const(type_of(a)))
                                       == dealias(^^std::meta::info)
                                  and is_through(extract<meta::info>(a));
                             });
}

consteval auto scan_far_inputs(meta::info Property) -> std::vector<far_input>
{
  std::vector<far_input> found;
  for(auto a : meta::annotations_of_with(Property, ^^depends_t))
  {
    for(auto argument : template_arguments_of(type_of(a)))
    {
      if(const auto input = extract<meta::info>(argument); is_through(input))
      {
        const auto named = template_arguments_of(input);
        const auto far   = extract<far_ref>(named[1]);
        found.push_back({property_ref{extract<meta::info>(named[0])}.value,
                         property_ref{far.property}.value,
                         std::define_static_string(*far.name)});
      }
    }
  }
  return found;
}

template <meta::info Property> constexpr auto kept_far_inputs = keep(scan_far_inputs(Property));

/** @brief what the computed @p Property reaches with `qt::through` */
consteval auto far_inputs_of(meta::info Property) -> constant_list<far_input>
{
  return recall<constant_list<far_input>>(^^kept_far_inputs, {Property});
}

/** @brief whether @p Holder is a property that can get another object */
consteval bool is_input_holder(meta::info Holder)
{
  return meta::is_nonstatic_data_member(Holder) and not is_uninstantiated(Holder)
     and declares_property(parent_of(Holder), Holder) and not property_spec_of(Holder).constant;
}

consteval auto scan_inputs(meta::info Property) -> std::vector<meta::info>
{
  std::vector<meta::info> found;
  for(auto a : meta::annotations_of_with(Property, ^^depends_t))
  {
    for(auto argument : template_arguments_of(type_of(a)))
    {
      auto input = extract<meta::info>(argument);
      if(is_through(input))
      {
        input = extract<meta::info>(template_arguments_of(input)[0]);
        if(not is_input_holder(input))
        {
          continue;
        }
      }
      if(const auto named = property_ref{input}.value; not std::ranges::contains(found, named))
      {
        found.push_back(named);
      }
    }
  }
  return found;
}

template <meta::info Property> constexpr auto kept_inputs = keep(scan_inputs(Property));

/** @brief the properties the computed @p Property names in `qt::depends`, and holders in `qt::through` */
consteval auto inputs_of(meta::info Property) -> constant_list<meta::info>
{
  return recall<constant_list<meta::info>>(^^kept_inputs, {Property});
}

/** @brief the declared signal notifying @p Property, `meta::null` when it is generated
 *
 * An annotation naming the property wins. Failing that, and only when the class
 * carries `naming::qt_style`, a signal named `<property>Changed` does.
 */
consteval auto notifier_for(meta::info Property) -> meta::info;

consteval auto find_notifier(meta::info Property) -> meta::info
{
  const auto owner = parent_of(Property);
  for(auto const& link : recall<constant_list<member_link>>(^^kept_notifiers, {owner}))
  {
    if(link.property == Property)
    {
      return link.member;
    }
  }
  if(property_spec_of(Property).notifying() and meta::has_annotation(owner, ^^naming::qt_style_t))
  {
    const std::string name = notifier_name_of(Property);
    for(auto const& signal : signals_of(owner))
    {
      if(signal.is_named(name))
      {
        return signal.member;
      }
    }
  }
  return meta::null;
}

template <meta::info Property> constexpr meta::info found_notifier = find_notifier(Property);

consteval auto notifier_for(meta::info Property) -> meta::info
{
  return recall<meta::info>(^^found_notifier, {Property});
}

/** @brief the type of the first argument of the declared @p Signal, `meta::null` with none */
consteval auto first_argument_of(meta::info Signal) -> meta::info
{
  const auto arguments = template_arguments_of(dealias(meta::remove_const(type_of(Signal))));
  if(arguments.size() < 2)
  {
    return meta::null;
  }
  const auto first = dealias(arguments[1]);
  return meta::is_template_instance_of(first, ^^defaulted) ? dealias(template_arguments_of(first)[0])
                                                           : first;
}

/** @brief whether the first argument of the declared @p Signal takes @p Property's value */
consteval bool takes_value_of(meta::info Signal, meta::info Property)
{
  const auto taken = first_argument_of(Signal);
  return taken != meta::null
     and dealias(meta::remove_cvref(taken)) == dealias(property_type_of(Property));
}

/** @brief how many arguments the declared @p Signal cannot be emitted without */
consteval auto required_arguments_of(meta::info Signal) -> std::size_t
{
  const auto arguments = template_arguments_of(dealias(meta::remove_const(type_of(Signal))));
  return std::size_t(std::ranges::count_if(arguments.begin() + 1,
                                           arguments.end(),
                                           [](meta::info a)
                                           { return not meta::is_template_instance_of(a, ^^defaulted); }));
}

/** @brief whether @p Property's notify signal has the value as its first argument
 *
 * A write-only property has no value to send, and notifies without it.
 */
consteval bool notifier_carries_value(meta::info Property)
{
  const auto spec = property_spec_of(Property);
  if(not spec.notifying() or not spec.read)
  {
    return false;
  }
  const auto declared = notifier_for(Property);
  return declared == meta::null or takes_value_of(declared, Property);
}

/** @brief whether `connect` on the member @p Property observes it
 *
 * The notify signal has to carry the value, and to notify no other property: a
 * shared one would deliver theirs as if it were this one's.
 */
consteval bool observed_through_member(meta::info Property);

consteval bool find_observed(meta::info Property)
{
  if(not is_backed(Property) or not notifier_carries_value(Property))
  {
    return false;
  }
  const auto declared = notifier_for(Property);
  if(declared == meta::null)
  {
    return true;
  }
  for(auto p : properties_of(parent_of(Property)))
  {
    if(p != Property and notifier_for(p) == declared)
    {
      return false;
    }
  }
  return true;
}

template <meta::info Property> constexpr bool found_observed = find_observed(Property);

consteval bool observed_through_member(meta::info Property)
{
  return recall<bool>(^^found_observed, {Property});
}

/** @brief whether `connect` on the getter of the computed @p Property finds its notify signal
 *
 * The slot takes no argument, since the type of a getter promises none, and a
 * signal shared with other properties serves as well. A pointer to a virtual function
 * starts with an offset, as one to a data member does, and cannot be told from
 * it.
 */
consteval bool observed_through_getter(meta::info Property)
{
  return not is_backed(Property) and not meta::is_virtual(Property);
}

/** @brief the property @p Super itself publishes as @p name, `meta::null` with none */
consteval auto property_named(meta::info Super, std::string_view name) -> meta::info
{
  for(auto const& p : published_names_of(Super))
  {
    if(p.is_named(name))
    {
      return p.member;
    }
  }
  return meta::null;
}

/** @brief what @p Accessor is called in a diagnostic */
template <meta::info Accessor> consteval auto accessor_noun() -> std::string_view
{
  if constexpr(Accessor == ^^getter_t)
  {
    return "getter";
  }
  else if constexpr(Accessor == ^^setter_t)
  {
    return "setter";
  }
  else if constexpr(Accessor == ^^resetter_t)
  {
    return "resetter";
  }
  else if constexpr(Accessor == ^^listener_t)
  {
    return "listener";
  }
  else
  {
    static_assert(false, "not an accessor annotation");
  }
}

/** @brief the name convention mode gives @p Accessor for the property @p name */
template <meta::info Accessor>
consteval auto conventional_name_of(std::string_view name) -> std::string
{
  std::string capitalized{name};
  capitalized[0] = char(reflex::to_upper(capitalized[0]));

  if constexpr(Accessor == ^^getter_t)
  {
    return "get" + capitalized;
  }
  else if constexpr(Accessor == ^^setter_t)
  {
    return "set" + capitalized;
  }
  else if constexpr(Accessor == ^^resetter_t)
  {
    return "reset" + capitalized;
  }
  else if constexpr(Accessor == ^^listener_t)
  {
    return "on" + capitalized + "Changed";
  }
  else
  {
    static_assert(false, "not an accessor annotation");
  }
}

/** @brief whether @p fn takes @p count arguments, the defaulted ones left out */
consteval bool callable_with(meta::info fn, std::size_t count)
{
  return not meta::is_rvalue_reference_qualified(fn) and meta::min_arity_of(fn) <= count
     and count <= meta::parameter_types_of(fn).size();
}

/** @brief whether converting @p from to @p to is implicit and keeps the fraction
 *
 * Brace initialization is no substitute for the second half: it calls `int` to
 * `double` narrowing as well.
 */
consteval bool converts_between(meta::info from, meta::info to)
{
  return meta::is_convertible_type(from, to)
     and not(meta::is_floating_point_type(meta::remove_cvref(from))
             and meta::is_integral_type(meta::remove_cvref(to)));
}

/** @brief whether the listener @p fn is passed the value of a property of type @p type
 *
 * One callable with nothing as well is passed the value only as exactly @p type:
 * `onCountChanged(bool force = false)` has another use for its argument.
 *
 * @p type is `meta::null` for a write-only property, which has none to pass.
 */
consteval bool listens_to_value(meta::info fn, meta::info type)
{
  if(type == meta::null or not callable_with(fn, 1))
  {
    return false;
  }
  const auto taken = meta::parameter_types_of(fn).front();
  return converts_between(meta::add_lvalue_reference(type), taken)
     and (not callable_with(fn, 0) or dealias(meta::remove_cvref(taken)) == dealias(type));
}

/** @brief the type of @p Property as its @p Accessor meets it, see @ref listens_to_value */
template <meta::info Accessor> consteval auto met_type_of(meta::info Property) -> meta::info
{
  return Accessor == ^^listener_t and not property_spec_of(Property).read
             ? meta::null
             : property_type_of(Property);
}

/** @brief whether @p fn can act as the @p Accessor of a property of type @p type
 *
 * The question is whether the metacall's own call compiles: a getter's result
 * has to convert to @p type, a setter receives an lvalue of it. A floating-point
 * value passing through an integer is refused although it compiles. Types are
 * compared rather than a call tried, since a private accessor is usable.
 */
template <meta::info Accessor> consteval bool usable_as(meta::info fn, meta::info type)
{
  if constexpr(Accessor == ^^getter_t)
  {
    return callable_with(fn, 0) and converts_between(return_type_of(fn), type);
  }
  else if constexpr(Accessor == ^^setter_t)
  {
    return callable_with(fn, 1)
       and converts_between(meta::add_lvalue_reference(type),
                            meta::parameter_types_of(fn).front());
  }
  else if constexpr(Accessor == ^^listener_t)
  {
    return callable_with(fn, 0) or listens_to_value(fn, type);
  }
  else
  {
    return callable_with(fn, 0);
  }
}

/** @brief how well a usable @p fn fits, the exact type counting before `const`
 *
 * A listener taking the value counts before one that does not.
 */
template <meta::info Accessor> consteval int fitness_of(meta::info fn, meta::info type)
{
  bool exact = true;
  if constexpr(Accessor == ^^getter_t)
  {
    exact = dealias(meta::remove_cvref(return_type_of(fn))) == dealias(type);
  }
  else if constexpr(Accessor == ^^setter_t)
  {
    exact = dealias(meta::remove_cvref(meta::parameter_types_of(fn).front())) == dealias(type);
  }
  else if constexpr(Accessor == ^^listener_t)
  {
    if(listens_to_value(fn, type))
    {
      const auto taken = dealias(meta::remove_cvref(meta::parameter_types_of(fn).front()));
      return 4 + (taken == dealias(type) ? 2 : 0) + (meta::is_const(fn) ? 1 : 0);
    }
  }
  return (exact ? 2 : 0) + (meta::is_const(fn) ? 1 : 0);
}

consteval auto scan_accessors(meta::info Super, meta::info Accessor) -> std::vector<member_link>
{
  std::vector<member_link> found;
  for(auto const& fn : functions_of(Super))
  {
    for(auto a : meta::annotations_of_with(fn.member, Accessor))
    {
      found.push_back({fn.member, extract<meta::info>(template_arguments_of(type_of(a))[0])});
    }
  }
  return found;
}

template <meta::info Super, meta::info Accessor>
constexpr auto kept_accessors = keep(scan_accessors(Super, Accessor));

/** @brief the member functions of @p Super annotated with @p Accessor, and what each names
 *
 * `template_arguments_of` yields a reflection *of* a value argument, so the
 * `std::meta::info` the annotation carries is extracted before it compares equal
 * to the member's own reflection.
 */
consteval auto annotated_accessors_of(meta::info Super, meta::info Accessor)
    -> constant_list<member_link>
{
  return recall<constant_list<member_link>>(^^kept_accessors, {Super, Accessor});
}

/** @brief the member function an annotation makes @p Property's @p Accessor
 *
 * The first of several. @ref check_accessors_of rejects the others.
 */
template <meta::info Accessor>
consteval auto annotated_accessor_for(meta::info Super, meta::info Property) -> meta::info
{
  for(auto const& link : annotated_accessors_of(Super, Accessor))
  {
    if(link.property == Property)
    {
      return link.member;
    }
  }
  return meta::null;
}

consteval bool is_resettable(meta::info Property);

/** @brief every member function named as @p Property's @p Accessor
 *
 * Empty unless @p Super carries `naming::qt_style`, and empty for an accessor
 * @p Property never calls: a getter when it is not readable, a setter when it is
 * not writable, and a resetter or a listener when it is constant. A computed
 * property is its own getter.
 */
template <meta::info Accessor>
consteval auto conventional_candidates_for(meta::info Super, meta::info Property)
    -> std::vector<meta::info>
{
  const auto spec   = property_spec_of(Property);
  bool       called = spec.writable();
  if constexpr(Accessor == ^^getter_t)
  {
    called = spec.read and is_backed(Property);
  }
  else if constexpr(Accessor == ^^resetter_t or Accessor == ^^listener_t)
  {
    called = not spec.constant;
  }
  if(not called or not meta::has_annotation(Super, ^^naming::qt_style_t))
  {
    return {};
  }
  const std::string       name = conventional_name_of<Accessor>(published_name_of(Property));
  std::vector<meta::info> candidates;
  for(auto const& fn : functions_of(Super))
  {
    if(fn.is_named(name))
    {
      candidates.push_back(fn.member);
    }
  }
  return candidates;
}

/** @brief the @p candidates fitting @p type best, more than one when they tie */
template <meta::info Accessor>
consteval auto best_accessors_among(std::vector<meta::info> const& candidates, meta::info type)
    -> std::vector<meta::info>
{
  std::vector<meta::info> best;
  int                     fitness = -1;
  for(auto fn : candidates)
  {
    if(not usable_as<Accessor>(fn, type))
    {
      continue;
    }
    if(const int found = fitness_of<Accessor>(fn, type); found >= fitness)
    {
      if(found > fitness)
      {
        best.clear();
      }
      fitness = found;
      best.push_back(fn);
    }
  }
  return best;
}

/** @brief the member function of @p Super acting as @p Property's @p Accessor
 *
 * An annotation naming the property wins. Failing that, and only when @p Super
 * carries `naming::qt_style`, the best-fitting conventionally named member
 * function does. `meta::null` when @p Super has neither, and when the choice is
 * one @ref validate_properties rejects.
 */
template <meta::info Accessor>
consteval auto accessor_for(meta::info Super, meta::info Property) -> meta::info;

template <meta::info Accessor>
consteval auto find_accessor(meta::info Super, meta::info Property) -> meta::info
{
  if(Accessor == ^^getter_t and not is_backed(Property))
  {
    return Property;
  }
  if(const auto found = annotated_accessor_for<Accessor>(Super, Property); found != meta::null)
  {
    return found;
  }
  const auto best = best_accessors_among<Accessor>(
      conventional_candidates_for<Accessor>(Super, Property), met_type_of<Accessor>(Property));
  return best.size() == 1 ? best.front() : meta::null;
}

template <meta::info Accessor, meta::info Super, meta::info Property>
constexpr meta::info found_accessor = find_accessor<Accessor>(Super, Property);

template <meta::info Accessor>
consteval auto accessor_for(meta::info Super, meta::info Property) -> meta::info
{
  return recall<meta::info>(^^found_accessor, {Accessor, Super, Property});
}

consteval bool is_writable(meta::info Property)
{
  return property_spec_of(Property).writable()
     and (is_backed(Property)
          or accessor_for<^^setter_t>(parent_of(Property), Property) != meta::null);
}

/** @brief whether @p Property has a resetter */
consteval bool is_resettable(meta::info Property)
{
  return not property_spec_of(Property).constant
     and accessor_for<^^resetter_t>(parent_of(Property), Property) != meta::null;
}

/** @brief rejects conventionally named accessors of @p Property that leave no single choice */
template <meta::info Accessor>
consteval void check_conventional_accessor(meta::info Super, meta::info Property)
{
  if(annotated_accessor_for<Accessor>(Super, Property) != meta::null)
  {
    return;
  }
  const auto candidates = conventional_candidates_for<Accessor>(Super, Property);
  if(candidates.empty())
  {
    return;
  }

  const auto        type = property_type_of(Property);
  const auto        best = best_accessors_among<Accessor>(candidates, met_type_of<Accessor>(Property));
  if(best.size() == 1)
  {
    return;
  }
  const std::string noun{accessor_noun<Accessor>()};
  const std::string type_name{display_string_of(dealias(type))};
  const std::string subject =
      "the property " + std::string{published_name_of(Property)} + " of " + class_name_of(Super);

  std::string list;
  for(auto fn : best.empty() ? candidates : best)
  {
    list += (list.empty() ? "" : ", ") + std::string{display_string_of(fn)};
  }

  std::string expected = "callable with no argument";
  if constexpr(Accessor == ^^getter_t)
  {
    expected += " and returning " + type_name
              + " or a type converting to it without dropping a fraction";
  }
  else if constexpr(Accessor == ^^setter_t)
  {
    expected = "callable with one " + type_name + " lvalue without dropping a fraction";
  }
  else if constexpr(Accessor == ^^listener_t)
  {
    expected += " or with one " + type_name;
  }

  REFLEX_META_CHECK(not best.empty(),
                    subject + " has no usable " + noun + ": naming::qt_style looks for one "
                        + expected + ", and found " + list + "; fix the signature, rename it, or "
                        + "annotate the " + noun,
                    candidates.front());
  REFLEX_META_CHECK(best.size() == 1,
                    subject + " has several " + noun + "s that fit equally: " + list
                        + "; annotate the one to use",
                    best.front());
}

template <meta::info Accessor> consteval void check_accessors_of(meta::info Super)
{
  for(auto const& [fn, p] : annotated_accessors_of(Super, Accessor))
  {
    const std::string noun{accessor_noun<Accessor>()};
    const std::string named = noun + " " + meta::spelling_of(fn);

    check_instantiated("the " + named + " names ", p, fn);
    REFLEX_META_CHECK(declares_property(Super, p),
                      "the " + named + " names " + std::string{display_string_of(p)}
                          + ", which is no property of " + class_name_of(Super)
                          + "; annotate it with prop{}",
                      fn);
    REFLEX_META_CHECK(Accessor != ^^getter_t or is_backed(p),
                      "the " + named + " names " + std::string{identifier_of(p)}
                          + ", which is computed and its own getter; drop the annotation",
                      fn);
    const auto first = annotated_accessor_for<Accessor>(Super, p);
    REFLEX_META_CHECK(first == fn,
                      "the property " + std::string{published_name_of(p)} + " already has a " + noun
                          + ", " + meta::spelling_of(first) + "; keep one",
                      fn);
    if constexpr(Accessor == ^^getter_t or Accessor == ^^setter_t)
    {
      for(auto const& other : annotated_accessors_of(Super, Accessor))
      {
        REFLEX_META_CHECK(other.member != fn or other.property == p,
                          "the " + named + " names both " + std::string{identifier_of(p)} + " and "
                              + std::string{identifier_of(other.property)}
                              + ", and cannot tell which one it is called for; write one " + noun
                              + " per property",
                          fn);
      }
    }
    REFLEX_META_CHECK(Accessor == ^^getter_t or not is_const_member(p),
                      "the " + named + " names " + std::string{identifier_of(p)}
                          + ", which is a const member and never changes; drop the " + noun
                          + " or the const",
                      fn);

    const auto        type = property_type_of(p);
    const std::string type_name{display_string_of(dealias(type))};
    REFLEX_META_CHECK(not meta::is_rvalue_reference_qualified(fn),
                      "the " + named + " is &&-qualified and cannot be called on the object",
                      fn);

    if constexpr(Accessor == ^^setter_t)
    {
      REFLEX_META_CHECK(not property_spec_of(p).constant,
                        "the " + named + " can never run: " + std::string{identifier_of(p)}
                            + " is declared .constant = true; drop one of the two",
                        fn);
    }
    if constexpr(Accessor == ^^getter_t)
    {
      REFLEX_META_CHECK(
          callable_with(fn, 0), "the " + named + " must be callable with no argument", fn);
      REFLEX_META_CHECK(usable_as<Accessor>(fn, type),
                        "the " + named + " must return " + type_name + ", the type of "
                            + std::string{identifier_of(p)}
                            + ", or a type converting to it without dropping a fraction, and "
                              "returns "
                            + std::string{display_string_of(return_type_of(fn))},
                        fn);
    }
    else if constexpr(Accessor == ^^setter_t)
    {
      REFLEX_META_CHECK(
          callable_with(fn, 1), "the " + named + " must be callable with one argument", fn);
      REFLEX_META_CHECK(usable_as<Accessor>(fn, type),
                        "the " + named + " must take " + type_name + ", the type of "
                            + std::string{identifier_of(p)}
                            + ", or a type an lvalue of it converts to without dropping a "
                              "fraction, and takes "
                            + std::string{display_string_of(meta::parameter_types_of(fn).front())},
                        fn);
    }
    else if constexpr(Accessor == ^^resetter_t)
    {
      REFLEX_META_CHECK(
          callable_with(fn, 0), "the " + named + " must be callable with no argument", fn);
      REFLEX_META_CHECK(not property_spec_of(p).constant,
                        "the " + named + " needs " + std::string{identifier_of(p)}
                            + " to change; drop its .constant = true",
                        fn);
    }
    else
    {
      REFLEX_META_CHECK(usable_as<Accessor>(fn, met_type_of<Accessor>(p)),
                        "the " + named + " must be callable with no argument or with one "
                            + type_name + ", the value of " + std::string{identifier_of(p)},
                        fn);
      REFLEX_META_CHECK(not property_spec_of(p).constant,
                        "the " + named + " can never run: nothing changes "
                            + std::string{identifier_of(p)}
                            + ", which is constant; drop the listener, or the .constant = true",
                        fn);
    }
  }
}

/** @brief rejects a property whose member a metacall cannot copy
 *
 * A read without a getter copies the member out, a write without a setter
 * copies the value in. A move-only type allows neither, and either accessor
 * takes over its half.
 */
consteval void check_copies_of(meta::info Super, meta::info Property)
{
  const auto        spec   = property_spec_of(Property);
  const auto        type   = property_type_of(Property);
  const auto        lvalue = meta::add_lvalue_reference(type);
  const std::string member =
      std::string{identifier_of(Property)} + " of " + class_name_of(Super);

  REFLEX_META_CHECK(not spec.read or accessor_for<^^getter_t>(Super, Property) != meta::null
                        or meta::is_convertible_type(
                            meta::add_lvalue_reference(declared_type_of(Property)), type),
                    std::string{display_string_of(type)} + " cannot be copied out of the member "
                        + member + "; give it a getter, or hold a std::shared_ptr",
                    Property);
  REFLEX_META_CHECK(is_backed(Property) or meta::is_copy_constructible_type(type),
                    std::string{display_string_of(type)} + ", the result of " + member
                        + ", cannot be copied, and Qt reads a property into a copy; return a "
                          "std::shared_ptr",
                    Property);
  REFLEX_META_CHECK(not is_writable(Property)
                        or accessor_for<^^setter_t>(Super, Property) != meta::null
                        or meta::is_assignable_type(lvalue, lvalue),
                    std::string{display_string_of(type)} + " cannot be copied into the member "
                        + member
                        + "; give it a setter, declare it .write = false, or hold a "
                          "std::shared_ptr",
                    Property);
}

/** @brief rejects a `notifier` annotation of @p Super that cannot be honoured */
consteval void check_notifier_annotations(meta::info Super)
{
  constexpr auto          ctx = meta::access_context::unchecked();
  std::vector<meta::info> claimed;
  for(auto fn : meta::member_functions_annotated_with(Super, ^^notifier_t, ctx))
  {
    REFLEX_META_ERROR("the member function " + meta::spelling_of(fn)
                          + " carries qt::notifier, which goes on a signal<...> data member",
                      fn);
  }
  for(auto m : meta::nonstatic_data_members_of(Super, ctx))
  {
    for(auto p : notifier_targets_of(m))
    {
      const std::string named = "the notifier " + std::string{identifier_of(m)};
      REFLEX_META_CHECK(is_signal(m), named + " is not a signal<...> data member", m);
      check_instantiated(named + " names ", p, m);
      REFLEX_META_CHECK(declares_property(Super, p),
                        named + " names " + std::string{display_string_of(p)}
                            + ", which is no property of " + class_name_of(Super)
                            + "; annotate it with prop{}",
                        m);
      REFLEX_META_CHECK(property_spec_of(p).notifying(),
                        named + " names " + std::string{identifier_of(p)}
                            + ", which never notifies; drop its .notify = false, its .constant = "
                              "true or its const",
                        m);
      REFLEX_META_CHECK(not std::ranges::contains(claimed, p),
                        "the property " + std::string{published_name_of(p)}
                            + " already has a notifier; keep one",
                        m);
      claimed.push_back(p);
    }
  }
}

/** @brief rejects a signal still named after the member of a property `.name` renamed
 *
 * Under `naming::qt_style` it notified the property until the annotation gave
 * another name, and nothing emits it since.
 */
consteval void check_stale_notifier(meta::info Super, meta::info Property)
{
  const std::string name{published_name_of(Property)};
  const std::string stale = std::string{identifier_of(Property)} + "Changed";
  if(name == identifier_of(Property))
  {
    return;
  }
  for(auto const& signal : signals_of(Super))
  {
    const auto m        = signal.member;
    const auto notified = [m](meta::info p) { return notifier_for(p) == m; };
    const auto list     = properties_of(Super);
    REFLEX_META_CHECK(not signal.is_named(stale) or std::any_of(list.begin(), list.end(), notified),
                      "the signal " + stale + " of " + class_name_of(Super)
                          + " is named after the member " + std::string{identifier_of(Property)}
                          + ", which is published as " + name
                          + ", and no write emits it; rename it to " + name
                          + "Changed, or annotate it with qt::notifier<^^"
                          + std::string{identifier_of(Property)} + ">",
                      m);
  }
}

/** @brief rejects a notify signal of @p Property that cannot be emitted or published
 *
 * A declared one has to be callable with the value or with nothing. A generated
 * one needs its name to itself, or Qt would publish two signals of one name and
 * a write would emit only one.
 */
consteval void check_notifier_of(meta::info Super, meta::info Property)
{
  const auto spec = property_spec_of(Property);
  if(not spec.notifying())
  {
    return;
  }
  check_stale_notifier(Super, Property);
  const std::string property{published_name_of(Property)};

  if(const auto declared = notifier_for(Property); declared != meta::null)
  {
    const std::string signal{identifier_of(declared)};
    const auto        required = required_arguments_of(declared);
    const auto        taken    = first_argument_of(declared);
    const auto        targets  = notifier_targets_of(declared);
    const std::string by_name =
        std::ranges::contains(targets, Property)
            ? ""
            : "; naming::qt_style picked it by its name, so rename it or declare " + property
                  + " .notify = false";
    REFLEX_META_CHECK(
        required == 0 or (required == 1 and takes_value_of(declared, Property)),
        "the signal " + signal + " cannot notify " + property
            + ": it has to be callable with no argument, or with one "
            + std::string{display_string_of(dealias(property_type_of(Property)))} + by_name,
        declared);
    REFLEX_META_CHECK(not takes_value_of(declared, Property) or not meta::is_reference_type(taken)
                          or meta::is_const_type(meta::remove_reference(taken)),
                      "the signal " + signal + " takes the value of " + property + " as "
                          + std::string{display_string_of(taken)}
                          + ", and a write has only a copy to send; take it by value or by const "
                            "reference"
                          + by_name,
                      declared);
    REFLEX_META_CHECK(required == 0 or spec.read,
                      "the signal " + signal + " takes the value of " + property
                          + ", which is declared .read = false and has none to send" + by_name,
                      declared);
    return;
  }

  constexpr auto    ctx  = meta::access_context::unchecked();
  const std::string name = notifier_name_of(Property);
  for(auto m : meta::nonstatic_data_members_of(Super, ctx))
  {
    REFLEX_META_CHECK(not is_signal(m) or not has_identifier(m) or identifier_of(m) != name,
                      "the property " + property + " of " + class_name_of(Super)
                          + " generates the signal " + name
                          + ", and the class declares one of that name; delete it, the generated "
                            "one carries the value, or annotate it with qt::notifier<^^"
                          + std::string{identifier_of(Property)}
                          + "> below the property, or declare the property .notify = false",
                      m);
  }
  for(auto const& [fn, spelled, length] : functions_of(Super))
  {
    if(std::string_view{spelled, length} != name)
    {
      continue;
    }
    REFLEX_META_CHECK(not meta::has_annotation(fn, ^^qt::slot_t)
                          and not meta::has_annotation(fn, ^^qt::invocable_t),
                      "the property " + property + " of " + class_name_of(Super)
                          + " generates the signal " + name
                          + ", and the class publishes a member function of that name; rename it, "
                            "or declare the property .notify = false",
                      fn);
  }
}

/** @brief rejects a signal of @p Super named as the one an inherited property generates
 *
 * Every write emits the inherited one, so a slot on the new one never runs. A
 * signal notifying a property of @p Super itself is another matter.
 */
consteval void check_shadowed_notifiers(meta::info Super, meta::info Base)
{
  constexpr auto ctx = meta::access_context::unchecked();
  const auto     own = properties_of(Super);
  for(auto b : bases_of(Base, meta::access_context::unprivileged()))
  {
    const auto base = dealias(type_of(b));
    check_shadowed_notifiers(Super, base);
    if(not derives_own_gadget(base))
    {
      continue;
    }
    for(auto p : properties_of(base))
    {
      if(not property_spec_of(p).notifying() or notifier_for(p) != meta::null)
      {
        continue;
      }
      const std::string name = notifier_name_of(p);
      for(auto m : meta::nonstatic_data_members_of(Super, ctx))
      {
        const bool same = is_signal(m) and has_identifier(m) and identifier_of(m) == name;
        REFLEX_META_CHECK(
            not same
                or std::ranges::any_of(own.begin(),
                                       own.end(),
                                       [m](meta::info p) { return notifier_for(p) == m; }),
            "the signal " + name + " of " + class_name_of(Super)
                + " has the name of the notify signal the inherited property "
                + std::string{published_name_of(p)} + " of " + class_name_of(base)
                + " generates, and no write emits it; delete it and connect to the property, or "
                  "rename it",
            m);
      }
    }
  }
}

/** @brief whether @p name is spelled like an identifier
 *
 * A keyword is one here: moc publishes a property named `default` as well.
 */
consteval bool is_identifier(std::string_view name)
{
  const auto letter = [](char c)
  { return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or c == '_' or (c & 0x80) != 0; };
  const auto digit = [](char c) { return c >= '0' and c <= '9'; };
  return not name.empty() and letter(name.front())
     and std::ranges::all_of(name, [&](char c) { return letter(c) or digit(c); });
}

/** @brief rejects two properties of @p Super published under one name */
consteval void check_published_names(meta::info Super)
{
  std::vector<std::string_view> seen;
  for(auto const& p : published_names_of(Super))
  {
    const auto name = published_name_of(p.member);
    REFLEX_META_CHECK(not std::ranges::contains(seen, name),
                      std::string{identifier_of(property_named(Super, name))} + " and "
                          + std::string{identifier_of(p.member)} + " of " + class_name_of(Super)
                          + " are both published as " + std::string{name}
                          + "; give one of them another name",
                      p.member);
    seen.push_back(name);
  }
}

/** @brief rejects a member function carrying `prop` that cannot be read as a property */
consteval void check_computed(meta::info Property)
{
  const std::string named = "the property " + meta::spelling_of(Property) + " of "
                          + class_name_of(parent_of(Property)) + " is computed and ";
  REFLEX_META_CHECK(has_identifier(Property),
                    named + "has no name; annotate a named member function",
                    Property);
  REFLEX_META_CHECK(not meta::is_static_member(Property),
                    named + "static; read the object it belongs to, or publish an invocable",
                    Property);
  REFLEX_META_CHECK(not meta::is_rvalue_reference_qualified(Property),
                    named + "&&-qualified, and cannot be called on the object",
                    Property);
  const auto parameters = parameters_of(Property);
  REFLEX_META_CHECK(parameters.empty() or not meta::is_explicit_object_parameter(parameters[0]),
                    named + "takes an explicit object parameter, which is not supported; make it a "
                            "const member function",
                    Property);
  REFLEX_META_CHECK(meta::is_const(Property)
                        or meta::is_subclass_of(parent_of(Property),
                                                ^^qt::object,
                                                meta::access_context::unchecked()),
                    named + "not const, and Qt reads a property from a const gadget; add const",
                    Property);
  REFLEX_META_CHECK(callable_with(Property, 0),
                    named + "has a required parameter; a read passes none",
                    Property);
  REFLEX_META_CHECK(dealias(meta::remove_cv(return_type_of(Property))) != ^^void,
                    named + "returns void; return the value",
                    Property);
  REFLEX_META_CHECK(not meta::is_array_type(meta::remove_reference(return_type_of(Property))),
                    named + "returns an array, which Qt has no value for; return a QList or a "
                            "std::array",
                    Property);
  REFLEX_META_CHECK(not meta::has_annotation(Property, ^^qt::slot_t)
                        and not meta::has_annotation(Property, ^^qt::invocable_t),
                    named + "a slot or an invocable as well; keep one of the two annotations",
                    Property);
  REFLEX_META_CHECK(property_spec_of(Property).read,
                    named + "declared .read = false, and is nothing but its getter; drop the flag",
                    Property);
}

/** @brief rejects a computed property of the object @p Super whose change nothing announces
 *
 * QML would show the first value for good.
 */
consteval void check_announced(meta::info Super, meta::info Property)
{
  if(is_backed(Property) or not property_spec_of(Property).notifying())
  {
    return;
  }
  const std::string name{identifier_of(Property)};
  REFLEX_META_CHECK(meta::has_annotation(Property, ^^depends_t)
                        or notifier_for(Property) != meta::null or is_writable(Property)
                        or is_resettable(Property),
                    "the property " + std::string{published_name_of(Property)} + " of "
                        + class_name_of(Super)
                        + " is computed and nothing announces a change; name what it is computed "
                          "from in qt::depends<...>, annotate a signal with qt::notifier<^^"
                        + name + ">, give it a qt::setter<^^" + name + "> or a qt::resetter<^^" + name
                        + ">, or declare it .constant = true or .notify = false",
                    Property);
}

/** @brief whether two values of @p T compare
 *
 * Qt's trait and not a `requires`: the `operator==` of `std::vector<T>` is
 * there for a `T` that has none.
 */
template <typename T> constexpr bool comparable = QTypeTraits::has_operator_equal_v<T>;

/** @brief whether a @p T refers to storage it does not own
 *
 * The setter may free what a copy taken before it points at. Qt's string views
 * answer `false` to `std::ranges::view`.
 */
template <typename T>
constexpr bool is_view = std::ranges::view<T> or std::same_as<T, QStringView>
                      or std::same_as<T, QByteArrayView> or std::same_as<T, QAnyStringView>
                      or std::same_as<T, QLatin1StringView> or std::same_as<T, QUtf8StringView>;

/** @brief whether @p Type is a pointer to characters, a text whose address says nothing of it */
consteval bool points_to_text(meta::info Type)
{
  if(not meta::is_pointer_type(dealias(Type)))
  {
    return false;
  }
  constexpr std::array characters{^^char,
                                  ^^signed char,
                                  ^^unsigned char,
                                  ^^wchar_t,
                                  ^^char8_t,
                                  ^^char16_t,
                                  ^^char32_t,
                                  ^^QChar,
                                  ^^QLatin1Char};
  return std::ranges::contains(characters,
                               dealias(meta::remove_cv(meta::remove_pointer(dealias(Type)))));
}

/** @brief rejects `.compare = true` on a @p Property that has no value to compare */
consteval void check_compared(meta::info Property)
{
  const std::string named = "the property " + std::string{published_name_of(Property)}
                          + " is declared .compare = true, and ";
  REFLEX_META_CHECK(not is_backed(Property),
                    named + "is a data member, which set and change compare already; drop the flag",
                    Property);
  REFLEX_META_CHECK(meta::has_annotation(Property, ^^depends_t),
                    named + "carries no qt::depends, so no input announces it; name what it is "
                            "computed from, or drop the flag",
                    Property);
  const auto type = property_type_of(Property);
  REFLEX_META_CHECK(extract<bool>(substitute(^^comparable, {type})),
                    named + "its type " + std::string{display_string_of(type)}
                        + " has no operator==; add one, or drop the flag",
                    Property);
  REFLEX_META_CHECK(not extract<bool>(substitute(^^is_view, {type})) and not points_to_text(type),
                    named + "its type " + std::string{display_string_of(type)}
                        + " is a view of what the write may free; return a value that owns it, or "
                          "drop the flag",
                    Property);
}

/** @brief rejects what @p Property's own annotation asks for and cannot have */
consteval void check_spec_of(meta::info Property)
{
  if(not is_backed(Property))
  {
    check_computed(Property);
  }
  const auto given = find_given_name(Property);
  REFLEX_META_CHECK(given.length == 0 or is_identifier({given.name, given.length}),
                    std::string{display_string_of(Property)} + " is published as \""
                        + std::string{published_name_of(Property)}
                        + "\", which is no identifier; use letters, digits and underscores",
                    Property);
  const auto spec = property_spec_of(Property);
  if(spec.compare)
  {
    check_compared(Property);
  }
  REFLEX_META_CHECK(spec.read or spec.write,
                    "the property " + std::string{published_name_of(Property)}
                        + " is neither readable nor writable; set .read or .write",
                    Property);
  REFLEX_META_CHECK(spec.read or not is_const_member(Property),
                    "the property " + std::string{published_name_of(Property)}
                        + " is a const member declared .read = false, so it is neither "
                          "readable nor writable; drop one of the two",
                    Property);
}

consteval auto overridden_property_in(meta::info       Class,
                                      meta::info       reader,
                                      std::string_view name,
                                      bool             object) -> meta::info
{
  constexpr auto ctx = meta::access_context::unchecked();
  for(auto b : bases_of(Class, meta::access_context::unprivileged()))
  {
    const auto base  = dealias(type_of(b));
    const auto found = property_named(base, name);
    if(found != meta::null and object == meta::is_subclass_of(base, ^^qt::object, ctx))
    {
      const auto hidden = accessor_for<^^getter_t>(base, found);
      if(hidden != meta::null and meta::is_virtual(hidden) and has_identifier(hidden)
         and identifier_of(hidden) == identifier_of(reader)
         and meta::is_const(hidden) == meta::is_const(reader))
      {
        return found;
      }
    }
    if(const auto below = overridden_property_in(base, reader, name, object); below != meta::null)
    {
      return below;
    }
  }
  return meta::null;
}

/** @brief the nearest property of a base that @p Property of @p Super overrides, or `meta::null`
 *
 * The two are published under one name, and the getter of the one overrides the
 * getter of the other. Qt shows @p Property in place of it. A property of that
 * name in between, which is no override, is passed over.
 */
consteval auto overridden_property_of(meta::info Super, meta::info Property) -> meta::info
{
  const auto reader = accessor_for<^^getter_t>(Super, Property);
  if(reader == meta::null or not meta::is_override(reader) or not has_identifier(reader))
  {
    return meta::null;
  }
  return overridden_property_in(
      Super,
      reader,
      published_name_of(Property),
      meta::is_subclass_of(Super, ^^qt::object, meta::access_context::unchecked()));
}

/** @brief what `Q_PROPERTY` says of overriding, `VIRTUAL`, `OVERRIDE` or neither */
enum class accessor_kind
{
  plain,
  overridable,
  overriding
};

/** @brief what the getter of @p Property of @p Super makes of the property
 *
 * The QML engine warns when a property hides an overridable one and is not
 * overriding, and when it is overriding and hides none. moc refuses both next
 * to `FINAL`.
 */
consteval auto accessor_kind_of(meta::info Super, meta::info Property) -> accessor_kind
{
  const auto reader = accessor_for<^^getter_t>(Super, Property);
  const auto spec   = property_spec_of(Property);
  if(reader == meta::null or not meta::is_virtual(reader) or not spec.read or spec.final)
  {
    return accessor_kind::plain;
  }
  return overridden_property_of(Super, Property) == meta::null ? accessor_kind::overridable
                                                               : accessor_kind::overriding;
}

/** @brief rejects a dependent property @p Property that overrides a dependent one of a base
 *
 * Qt shows the override alone. The base goes on announcing its own property, for
 * its own inputs, and nobody hears that.
 */
consteval void check_overridden_depends(meta::info Super, meta::info Property)
{
  for(auto base = overridden_property_of(Super, Property); base != meta::null;
      base      = overridden_property_of(parent_of(base), base))
  {
    const std::string name{published_name_of(Property)};
    REFLEX_META_CHECK(not meta::has_annotation(base, ^^depends_t),
                      "the property " + name + " of " + class_name_of(Super)
                          + " overrides the one of " + class_name_of(parent_of(base))
                          + ", and both carry qt::depends; Qt shows the override alone, which "
                            "hears nothing of the inputs of the base: drop prop{} and qt::depends "
                            "from the override, and call announce<\""
                          + name + "\">() after a change of an input of its own",
                      Property);
  }
}

/** @brief the property of a base that @p Function of @p Class overrides, itself none, or `meta::null` */
consteval auto property_overridden_by(meta::info Class, meta::info Function) -> meta::info
{
  if(not is_function(Function) or not has_identifier(Function) or not meta::is_override(Function))
  {
    return meta::null;
  }
  for(auto b : bases_of(Class, meta::access_context::unprivileged()))
  {
    const auto base = dealias(type_of(b));
    for(auto p : properties_of(base))
    {
      if(is_function(p) and meta::is_virtual(p) and has_identifier(p)
         and identifier_of(p) == identifier_of(Function))
      {
        return p;
      }
    }
    if(const auto below = property_overridden_by(base, Function); below != meta::null)
    {
      return below;
    }
  }
  return meta::null;
}

/** @brief what to do about @p Input, which is no property @p Dependent can name in `qt::depends` */
consteval auto cure_for_input(meta::info Dependent, meta::info Input) -> std::string
{
  const auto owner = has_parent(Input) ? parent_of(Input) : meta::null;
  if(owner == meta::null or not meta::is_type(owner) or not meta::is_class_type(owner)
     or is_uninstantiated(Input))
  {
    return "annotate it with prop{}";
  }
  if(declares_property(owner, Input))
  {
    return "name the member that holds the " + std::string{display_string_of(owner)}
         + ", qt::through<^^holder, ^^" + std::string{display_string_of(owner)}
         + "::" + std::string{identifier_of(Input)}
         + ">, and declare a qt::follow<^^holder> link{this} below it";
  }
  if(const auto overridden = property_overridden_by(owner, Input); overridden != meta::null)
  {
    return "it overrides one, so name that, ^^" + std::string{display_string_of(parent_of(overridden))}
         + "::" + std::string{identifier_of(overridden)};
  }
  if(meta::is_subclass_of(owner, ^^QObject, meta::access_context::unchecked())
     and not names_itself(owner))
  {
    return std::string{display_string_of(owner)}
         + " is no reflex.qt class; leave it out, and call announce<\""
         + std::string{published_name_of(Dependent)}
         + "\">() when it changes, from its notify signal if it has one";
  }
  return "annotate it with prop{}";
}

/** @brief the members of @p Super that follow the object in @p Holder, one in a valid class */
consteval auto links_of(meta::info Super, meta::info Holder) -> std::vector<meta::info>
{
  std::vector<meta::info> found;
  for(auto m : meta::nonstatic_data_members_of(Super, meta::access_context::unchecked()))
  {
    const auto type = dealias(meta::remove_const(type_of(m)));
    if(meta::is_template_instance_of(type, ^^qt::follow)
       and extract<meta::info>(template_arguments_of(type)[0]) == Holder)
    {
      found.push_back(m);
    }
  }
  return found;
}

consteval bool scan_links(meta::info Super)
{
  return std::ranges::any_of(
      meta::nonstatic_data_members_of(Super, meta::access_context::unchecked()),
      [](meta::info m)
      {
        return meta::is_template_instance_of(dealias(meta::remove_const(type_of(m))), ^^qt::follow);
      });
}

/** @brief whether @p Super itself has a `qt::follow` */
template <meta::info Super> constexpr bool has_links = scan_links(Super);

/** @brief rejects a `qt::through` of @p Property that nothing in @p Super follows
 *
 * The class of the holder may be incomplete here. Its property is checked where the
 * `qt::follow` is constructed.
 */
consteval void check_far_inputs(meta::info Super, meta::info Property)
{
  for(auto const& far : far_inputs_of(Property))
  {
    const std::string named = "the property " + meta::spelling_of(Property) + " of "
                            + class_name_of(Super) + " depends through ";
    check_instantiated(named, far.holder, Property);
    REFLEX_META_CHECK(meta::is_nonstatic_data_member(far.holder)
                          and (parent_of(far.holder) == dealias(Super)
                               or meta::is_base_of_type(parent_of(far.holder), Super)),
                      named + std::string{display_string_of(far.holder)}
                          + ", which is no data member of " + class_name_of(Super)
                          + "; name the member that holds the other object",
                      Property);
    const std::string holder{identifier_of(far.holder)};
    const auto        links = links_of(Super, far.holder);
    REFLEX_META_CHECK(not links.empty(),
                      named + holder + ", and " + class_name_of(Super)
                          + " does not follow it; declare qt::follow<^^" + holder + "> " + holder
                          + "_link{this} below " + holder,
                      Property);
    REFLEX_META_CHECK(links.size() == 1,
                      class_name_of(Super) + " has more than one qt::follow<^^" + holder
                          + ">; keep one",
                      links.back());
  }
}

/** @brief rejects a `depends` annotation of @p Super that cannot be honoured
 *
 * An input is a property of the class, or of a base that is an object and tells
 * the class of a change. An input comes before what depends on it. In the class
 * nothing else can be written. An annotation on a definition outside it can name anything, and only
 * the files that see the definition would know.
 */
consteval void check_depends(meta::info Super)
{
  constexpr auto ctx = meta::access_context::unchecked();
  for(auto m : members_of(Super, ctx))
  {
    if((not is_function(m) and not meta::is_nonstatic_data_member(m))
       or not meta::has_annotation(m, ^^depends_t))
    {
      continue;
    }
    const std::string name{meta::spelling_of(m)};
    REFLEX_META_CHECK(is_function(m),
                      "the data member " + name + " of " + class_name_of(Super)
                          + " carries qt::depends, and is computed from nothing; annotate the "
                            "member function that computes a value",
                      m);
    REFLEX_META_CHECK(meta::has_annotation(m, ^^prop),
                      "the member function " + name + " of " + class_name_of(Super)
                          + " carries qt::depends and is no property; annotate it with prop{} as "
                            "well",
                      m);
    const std::string named = "the property " + name + " of " + class_name_of(Super);
    REFLEX_META_CHECK(meta::is_subclass_of(Super, ^^qt::object, ctx),
                      named + " carries qt::depends, and a gadget has no signals to announce it "
                              "with; drop the annotation",
                      m);
    REFLEX_META_CHECK(not property_spec_of(m).constant,
                      named + " carries qt::depends and is declared .constant = true; drop one of "
                              "the two",
                      m);
    REFLEX_META_CHECK(not has_stray_through(m),
                      named + " carries a qt::through of its own; write it inside qt::depends<...>",
                      m);
    check_overridden_depends(Super, m);
    check_far_inputs(Super, m);
    const auto inputs = inputs_of(m);
    REFLEX_META_CHECK(inputs.count + far_inputs_of(m).count > 0,
                      named + " carries an empty qt::depends<>; name the properties it is computed "
                              "from",
                      m);
    for(auto input : inputs)
    {
      const std::string input_name{display_string_of(input)};
      check_instantiated(named + " depends on ", input, m);
      const auto owner = has_parent(input) ? parent_of(input) : meta::null;
      const bool inherited =
          owner != meta::null and meta::is_type(owner) and meta::is_class_type(owner)
          and owner != dealias(Super) and meta::is_base_of_type(owner, Super)
          and declares_property(owner, input);
      REFLEX_META_CHECK(not inherited or meta::is_subclass_of(owner, ^^qt::object, ctx),
                        named + " depends on " + std::string{identifier_of(input)}
                            + ", a property of its base " + std::string{display_string_of(owner)}
                            + ", which is no qt::object and announces nothing; leave it out, and "
                              "call announce<\""
                            + std::string{published_name_of(m)} + "\">() after each write of "
                            + std::string{identifier_of(input)}
                            + ". With no other input, annotate a signal with qt::notifier<^^" + name
                            + "> in place of qt::depends",
                        m);
      REFLEX_META_CHECK(inherited or declares_property(Super, input),
                        named + " depends on " + input_name + ", which is no property of "
                            + class_name_of(Super) + "; " + cure_for_input(m, input),
                        m);
      REFLEX_META_CHECK(not property_spec_of(input).constant,
                        named + " depends on " + std::string{identifier_of(input)}
                            + ", which is constant and never changes; drop it from qt::depends",
                        m);
      const auto list = properties_of(Super);
      REFLEX_META_CHECK(inherited
                            or std::ranges::find(list.begin(), list.end(), input)
                                   < std::ranges::find(list.begin(), list.end(), m),
                        named + " depends on " + std::string{identifier_of(input)}
                            + ", which is not declared above it; write qt::depends on the "
                              "declaration in the class, below its inputs",
                        m);
    }
  }
}

/** @brief rejects annotated accessors and signals of @p Super that cannot be honoured */
consteval bool validate_annotations(meta::info Super)
{
  for(auto p : properties_of(Super))
  {
    check_spec_of(p);
  }
  check_published_names(Super);
  check_accessors_of<^^getter_t>(Super);
  check_accessors_of<^^setter_t>(Super);
  check_accessors_of<^^resetter_t>(Super);
  check_accessors_of<^^listener_t>(Super);
  check_notifier_annotations(Super);
  check_depends(Super);
  return true;
}

/** @brief rejects what the names, the types and the notify signal of @p Property rule out */
consteval bool validate_property(meta::info Super, meta::info Property)
{
  check_conventional_accessor<^^getter_t>(Super, Property);
  check_conventional_accessor<^^setter_t>(Super, Property);
  check_conventional_accessor<^^resetter_t>(Super, Property);
  check_conventional_accessor<^^listener_t>(Super, Property);
  check_copies_of(Super, Property);
  if(meta::is_subclass_of(Super, ^^qt::object, meta::access_context::unchecked()))
  {
    check_notifier_of(Super, Property);
    check_announced(Super, Property);
  }
  return true;
}

/** @brief rejects a property or an accessor annotation that cannot be honoured
 *
 * The checks of @ref valid_properties in one evaluation. A test pins each
 * rejection by calling it directly under `REFLEX_CONSTEVAL_THROWS`.
 */
consteval bool validate_properties(meta::info Super)
{
  validate_annotations(Super);
  for(auto p : properties_of(Super))
  {
    validate_property(Super, p);
  }
  check_shadowed_notifiers(Super, Super);
  return true;
}

template <meta::info Super> constexpr bool valid_annotations = validate_annotations(Super);

template <meta::info Super, meta::info Property>
constexpr bool valid_property = validate_property(Super, Property);

/** @brief whether every property of @p Super can be honoured, checked once and one at a time */
template <typename Super> constexpr bool valid_properties = [] consteval
{
  bool valid = valid_annotations<^^Super>;
  for(auto p : properties_of(^^Super))
  {
    valid = valid and recall<bool>(^^valid_property, {^^Super, p});
  }
  check_shadowed_notifiers(^^Super, ^^Super);
  return valid;
}();

/** @brief rejects a member @p Super does not publish as a property */
consteval void check_declared(meta::info Super, meta::info Property)
{
  const auto owner  = has_parent(Property) ? parent_of(Property) : meta::null;
  const bool member = owner != meta::null and meta::is_type(owner) and meta::is_class_type(owner);
  REFLEX_META_CHECK(not member or owner == dealias(Super)
                        or not meta::is_base_of_type(owner, Super)
                        or not declares_property(owner, Property),
                    std::string{display_string_of(Property)} + " is a property " + class_name_of(Super)
                        + " inherits from " + class_name_of(owner) + "; give its name, <\""
                        + std::string{published_name_of(Property)} + "\">, instead of its reflection",
                    Property);
  REFLEX_META_CHECK(declares_property(Super, Property),
                    std::string{display_string_of(Property)} + " is not a property of "
                        + class_name_of(Super) + "; annotate it with prop{}",
                    Property);
}

/** @brief rejects a read of something @p Super does not publish as readable */
consteval bool check_readable(meta::info Super, meta::info Property)
{
  check_declared(Super, Property);
  REFLEX_META_CHECK(property_spec_of(Property).read,
                    "the property " + std::string{published_name_of(Property)}
                        + " is declared .read = false and cannot be read",
                    Property);
  return true;
}

/** @brief rejects a write of something @p Super does not publish as writable */
consteval bool check_writable(meta::info Super, meta::info Property)
{
  check_declared(Super, Property);
  REFLEX_META_CHECK(not is_const_member(Property),
                    "the property " + std::string{published_name_of(Property)}
                        + " is a const member and cannot be written",
                    Property);
  REFLEX_META_CHECK(is_backed(Property) or not property_spec_of(Property).writable()
                        or is_writable(Property),
                    "the property " + std::string{published_name_of(Property)}
                        + " is computed and has no setter; annotate a member function with "
                          "qt::setter<^^"
                        + std::string{identifier_of(Property)} + ">",
                    Property);
  REFLEX_META_CHECK(is_writable(Property),
                    "the property " + std::string{published_name_of(Property)}
                        + " is declared .write = false or .constant = true and cannot be written",
                    Property);
  return true;
}

/** @brief rejects a property with no notify signal */
consteval bool check_notifying(meta::info Property)
{
  REFLEX_META_CHECK(not is_const_member(Property),
                    "the property " + std::string{published_name_of(Property)}
                        + " is a const member and publishes no notify signal",
                    Property);
  REFLEX_META_CHECK(property_spec_of(Property).notifying(),
                    "the property " + std::string{published_name_of(Property)}
                        + " publishes no notify signal; drop its .notify = false or "
                          ".constant = true",
                    Property);
  const auto declared = notifier_for(Property);
  REFLEX_META_CHECK(declared == meta::null,
                    "the property " + std::string{published_name_of(Property)}
                        + " is notified by the declared signal "
                        + std::string{identifier_of(declared)} + "; connect to it, or call announce, instead",
                    Property);
  return true;
}

/** @brief the property published as @p name by @p Super, or by the first public base with one */
consteval auto reachable_property_named(meta::info Super, std::string_view name) -> meta::info
{
  if(const auto own = property_named(Super, name); own != meta::null)
  {
    return own;
  }
  for(auto b : bases_of(Super, meta::access_context::unprivileged()))
  {
    const auto found = reachable_property_named(dealias(type_of(b)), name);
    if(found != meta::null)
    {
      return found;
    }
  }
  return meta::null;
}

consteval void collect_inherited_notified(meta::info               Super,
                                          meta::info               Class,
                                          std::vector<meta::info>& found)
{
  for(auto b : bases_of(Class, meta::access_context::unprivileged()))
  {
    const auto base = dealias(type_of(b));
    if(not meta::is_subclass_of(base, ^^qt::object, meta::access_context::unchecked()))
    {
      continue;
    }
    for(auto const& p : published_names_of(base))
    {
      if(property_spec_of(p.member).notifying() and notifier_for(p.member) == meta::null
         and reachable_property_named(Super, published_name_of(p.member)) == p.member)
      {
        found.push_back(p.member);
      }
    }
    collect_inherited_notified(Super, base, found);
  }
}

/** @brief the properties @p Super inherits with a generated notify signal, but those it hides */
consteval auto inherited_notified_of(meta::info Super) -> std::vector<meta::info>
{
  std::vector<meta::info> found;
  collect_inherited_notified(Super, Super, found);
  return found;
}

/** @brief rejects @p name when it is the C++ name of a property published under another one */
consteval void check_not_renamed(meta::info Super, std::string_view name)
{
  const auto found = reachable_member_named(Super, name);
  REFLEX_META_CHECK(found == meta::null or not meta::has_annotation(found, ^^prop)
                        or published_name_of(found) == name,
                    std::string{name} + " of " + class_name_of(Super) + " is published as "
                        + std::string{published_name_of(found)} + "; write <\""
                        + std::string{published_name_of(found)} + "\">",
                    Super);
}

/** @brief the property of an object published as @p name in @p Super or a base of it
 *
 * Rejects an unknown name, and a property of a base that is a gadget.
 */
consteval auto required_property_named(meta::info Super, std::string_view name) -> meta::info
{
  const auto p = reachable_property_named(Super, name);
  if(p == meta::null)
  {
    check_not_renamed(Super, name);
  }
  else
  {
    REFLEX_META_CHECK(meta::is_subclass_of(parent_of(p),
                                           ^^qt::object,
                                           meta::access_context::unchecked()),
                      "the property " + std::string{name} + " of " + class_name_of(Super)
                          + " is declared by " + class_name_of(parent_of(p))
                          + ", which is a gadget and has no signals",
                      Super);
  }
  REFLEX_META_CHECK(p != meta::null,
                    class_name_of(Super) + " declares no property named "
                        + std::string{name},
                    Super);
  return p;
}

/** @brief the property published as @p name in @p Super or a base, rejecting an unknown name
 *
 * A member that is no property is returned as well, for the caller to name.
 */
consteval auto required_member_named(meta::info Super, std::string_view name) -> meta::info
{
  auto p = reachable_property_named(Super, name);
  if(p == meta::null)
  {
    check_not_renamed(Super, name);
    p = reachable_member_named(Super, name);
  }
  const auto hidden = p != meta::null
                        ? meta::null
                        : meta::member_named(Super, name, meta::access_context::unchecked(), true);
  REFLEX_META_CHECK(hidden == meta::null,
                    "the member " + std::string{name} + " of " + class_name_of(Super)
                        + " belongs to " + class_name_of(parent_of(hidden))
                        + ", a private or protected base, which Qt and access by name leave out",
                    Super);
  REFLEX_META_CHECK(p != meta::null,
                    class_name_of(Super) + " and its public bases declare no member named "
                        + std::string{name},
                    Super);
  REFLEX_META_CHECK(subobjects_of(Super, parent_of(p)) == 1,
                    class_name_of(Super) + " inherits " + class_name_of(parent_of(p))
                        + " more than once, so its member " + std::string{name}
                        + " is ambiguous; go through the base that holds the one you mean",
                    Super);
  return p;
}

/** @brief whether @p Super emits a signal for @p Property */
consteval bool emits_for(meta::info Super, meta::info Property)
{
  return property_spec_of(Property).notifying()
     and meta::is_subclass_of(Super, ^^qt::object, meta::access_context::unchecked());
}

consteval bool scan_dependents(meta::info Super)
{
  const auto list = properties_of(Super);
  return std::any_of(list.begin(),
                     list.end(),
                     [](meta::info p)
                     { return not is_backed(p) and meta::has_annotation(p, ^^depends_t); });
}

template <meta::info Super> constexpr bool has_dependents = scan_dependents(Super);

/** @brief one property to announce, and whether to emit its notify signal then
 *
 * A signal without a value that several properties of one change share is
 * emitted for the last of them, after the listener of each.
 */
struct change_step
{
  meta::info property;
  bool       emits;
};

consteval auto scan_steps(meta::info Super, meta::info Property) -> std::vector<change_step>
{
  std::vector<meta::info> changed{Property};
  for(auto p : properties_of(Super))
  {
    if(is_backed(p))
    {
      continue;
    }
    const auto inputs = inputs_of(p);
    if(std::any_of(inputs.begin(),
                   inputs.end(),
                   [&](meta::info input) { return std::ranges::contains(changed, input); }))
    {
      changed.push_back(p);
    }
  }

  std::vector<change_step> steps;
  for(std::size_t i = 0; i < changed.size(); ++i)
  {
    const auto signal = notifier_for(changed[i]);
    const bool shared = signal != meta::null and not notifier_carries_value(changed[i])
                    and std::any_of(changed.begin() + i + 1,
                                    changed.end(),
                                    [signal](meta::info p) { return notifier_for(p) == signal; });
    steps.push_back({changed[i], emits_for(Super, changed[i]) and not shared});
  }
  return steps;
}

template <meta::info Super, meta::info Property>
constexpr auto kept_steps = keep(scan_steps(Super, Property));

/** @brief @p Property and what depends on it, each once and after its inputs
 *
 * An annotation names only what is declared above it, so the order of
 * declaration is one of dependency, and there is no cycle.
 */
consteval auto steps_of(meta::info Super, meta::info Property) -> constant_list<change_step>
{
  return recall<constant_list<change_step>>(^^kept_steps, {Super, Property});
}

/** @brief whether another property of @p Super depends on @p Property */
consteval bool has_dependents_on(meta::info Super, meta::info Property)
{
  return recall<bool>(^^has_dependents, {Super}) and steps_of(Super, Property).count > 1;
}

/** @brief whether a change of @p Property has anybody to tell
 *
 * A listener, a notify signal, or a property that depends on it.
 */
consteval bool is_observed(meta::info Super, meta::info Property)
{
  return accessor_for<^^listener_t>(Super, Property) != meta::null or emits_for(Super, Property)
      or has_dependents_on(Super, Property);
}

/** @brief whether a class deriving the object @p Super may depend on a property of it */
consteval bool may_be_derived(meta::info Super)
{
  return meta::is_subclass_of(Super, ^^qt::object, meta::access_context::unchecked())
     and not meta::is_final_type(Super);
}

/** @brief whether a change of @p Property has anybody to tell, a class deriving its own included
 *
 * Writable or not: `announce` is for the change nothing else notifies.
 */
consteval bool may_be_heard(meta::info Property)
{
  return not property_spec_of(Property).constant
     and (may_be_derived(parent_of(Property)) or is_observed(parent_of(Property), Property));
}

/** @brief whether a write compares @p Property before it tells it, as `.compare` asks */
consteval bool is_compared(meta::info Property)
{
  return property_spec_of(Property).compare and may_be_heard(Property);
}

/** @brief whether another property of @p Super depends on @p Property and is compared */
consteval bool has_compared_dependents_on(meta::info Super, meta::info Property)
{
  if(not has_dependents_on(Super, Property))
  {
    return false;
  }
  const auto steps = steps_of(Super, Property);
  return std::any_of(steps.begin(),
                     steps.end(),
                     [&](change_step const& step)
                     { return step.property != Property and is_compared(step.property); });
}

/** @brief what the member handed to `set`, `reset`, `announce` or `change` has to be */
enum class change : unsigned
{
  write,
  reset,
  announce,
  assign
};

/** @brief whether the class itself can assign the member behind @p Property, which Qt may not write */
consteval bool is_assignable(meta::info Property)
{
  return is_backed(Property) and not property_spec_of(Property).constant;
}

/** @brief whether @p Property allows @p Change */
consteval bool allows(meta::info Property, change Change)
{
  switch(Change)
  {
  case change::write:
    return is_writable(Property);
  case change::reset:
    return is_resettable(Property);
  case change::announce:
    return may_be_heard(Property);
  case change::assign:
    return is_assignable(Property);
  }
  return false;
}

/** @brief the member function @p Change stands for, and the property it takes, for a message */
consteval auto name_of(change Change) -> std::string_view
{
  switch(Change)
  {
  case change::write:
    return "set";
  case change::reset:
    return "reset";
  case change::announce:
    return "announce";
  case change::assign:
    return "change";
  }
  return "";
}

consteval auto target_of(change Change) -> std::string_view
{
  switch(Change)
  {
  case change::write:
    return "a writable";
  case change::reset:
    return "a resettable";
  case change::announce:
    return "an announceable";
  case change::assign:
    return "a changeable";
  }
  return "";
}

/** @brief the properties of type @p type in @p Super and its public reflex.qt bases that allow @p Change
 *
 * A base @p Super holds more than once is left out: no conversion reaches it, and
 * the properties of @p Super itself have to stay writable.
 */
consteval auto changeable_properties_of(meta::info Super, meta::info type, change Change)
    -> std::vector<meta::info>
{
  std::vector<meta::info> found;
  const auto collect = [&found, Super, type, Change](this auto const& self, meta::info from) -> void
  {
    if(names_itself(from) and subobjects_of(Super, from) == 1)
    {
      for(auto p : properties_of(from))
      {
        if(allows(p, Change) and is_member_of_type(p, type) and not std::ranges::contains(found, p))
        {
          found.push_back(p);
        }
      }
    }
    for(auto b : bases_of(from, meta::access_context::unprivileged()))
    {
      self(dealias(type_of(b)));
    }
  };
  collect(dealias(Super));
  return found;
}

/** @brief the properties @ref changeable_properties_of finds for `change` and not for `set` */
consteval auto read_only_properties_of(meta::info Super, meta::info type) -> std::vector<meta::info>
{
  auto found = changeable_properties_of(Super, type, change::assign);
  std::erase_if(found, [](meta::info p) { return is_writable(p); });
  return found;
}

/** @brief rejects a @p Change of a member of a type no fitting property of @p Super has */
consteval bool check_changeable(meta::info Super, meta::info type, change Change)
{
  const auto cure = [&] -> std::string_view
  {
    switch(Change)
    {
    case change::write:
      return read_only_properties_of(Super, type).empty()
               ? "annotate the member with prop{}, and leave .write on"
               : "one is declared .write = false, which the class writes with change(member, value)";
    case change::reset:
      return "give the property a qt::resetter";
    case change::announce:
      return may_be_derived(Super)
               ? "annotate the member with prop{}, and not as .constant"
               : "the property needs a qt::listener or a notify signal, and cannot be constant";
    case change::assign:
      return "annotate the member with prop{}, and not as .constant";
    }
    return "";
  }();
  REFLEX_META_CHECK(not changeable_properties_of(Super, type, Change).empty(),
                    class_name_of(Super) + " has no "
                        + std::string{target_of(Change).substr(target_of(Change).find(' ') + 1)}
                        + " property of type " + std::string{display_string_of(dealias(type))}
                        + " for " + std::string{name_of(Change)} + "(); " + std::string{cure},
                    Super);
  return true;
}

/** @brief rejects a @p Change through a `const` object */
consteval bool check_mutable(meta::info Super, bool is_const, change Change)
{
  REFLEX_META_CHECK(not is_const,
                    std::string{name_of(Change)}
                        + "() was called on a const " + class_name_of(Super)
                        + "; a property changes through a non-const object",
                    Super);
  return true;
}

/** @brief rejects a `connect` on a member of a type no property of @p Super has
 *
 * One type serves both ends of a connection, so a property only one of them can
 * use is enough: a notifying one for the signal, a writable one for the slot.
 */
consteval bool check_connectable(meta::info Super, meta::info type)
{
  for(auto p : properties_of(Super))
  {
    if((observed_through_member(p) or is_writable(p)) and is_member_of_type(p, type))
    {
      return true;
    }
  }
  for(auto p : properties_of(Super))
  {
    REFLEX_META_CHECK(not is_backed(p) or not property_spec_of(p).constant
                          or dealias(property_type_of(p)) != dealias(meta::remove_const(type)),
                      class_name_of(Super) + " has no property of type "
                          + std::string{display_string_of(dealias(property_type_of(p)))}
                          + " to connect, and "
                          + std::string{published_name_of(p)}
                          + " is constant: it takes no write and has no notify signal",
                      p);
  }
  REFLEX_META_ERROR(class_name_of(Super) + " has no property of type "
                        + std::string{display_string_of(dealias(type))}
                        + " to connect; annotate the member with prop{}, leaving .read and "
                          ".notify on to observe it or .write on to write it",
                    Super);
}

/** @brief rejects a read of @p Property from a `const` object through a getter that is not `const` */
consteval bool check_const_read(meta::info Property, meta::info Getter)
{
  const auto object = Getter == meta::null ? meta::null : meta::explicit_object_type_of(Getter);
  if(object != meta::null)
  {
    REFLEX_META_CHECK(not meta::is_reference_type(object)
                          or meta::is_const_type(meta::remove_reference(object)),
                      "the property " + std::string{published_name_of(Property)}
                          + " is read from a const object, and its getter "
                          + meta::spelling_of(Getter)
                          + " takes its object by non-const reference; take it by const reference",
                      Property);
    return true;
  }
  REFLEX_META_CHECK(Getter == meta::null or meta::is_const(Getter) or meta::is_static_member(Getter),
                    "the property " + std::string{published_name_of(Property)}
                        + " is read from a const object, and its getter "
                        + meta::spelling_of(Getter) + " is not const; add const to it",
                    Property);
  return true;
}

/** @brief Reads the property @p Property of @p Super out of @p self.
 *
 * The result has the property's type whatever the getter returns, so every read
 * path sees the one the metaobject publishes.
 *
 * At namespace scope rather than in `gadget<Super>`, so a type that does not
 * derive the CRTP base is read the same way.
 */
template <typename Super, meta::info Property>
auto read_property(auto& self) -> typename[:property_type_of(Property):]
{
  [[maybe_unused]] static constexpr bool checked =
      check_readable(^^Super, Property) and valid_properties<Super>;

  static constexpr auto reader = accessor_for<^^getter_t>(^^Super, Property);
  if constexpr(std::is_const_v<std::remove_reference_t<decltype(self)>>)
  {
    [[maybe_unused]] static constexpr bool readable = check_const_read(Property, reader);
  }
  if constexpr(reader != meta::null)
  {
    return qt::access<Super>::template call<reader>(self);
  }
  else
  {
    return qt::access<Super>::template member<Property>(self);
  }
}

/** @brief Runs the listener of @p Property. */
template <typename Super, meta::info Property> void run_listener(auto& self)
{
  static constexpr auto handler = accessor_for<^^listener_t>(^^Super, Property);
  if constexpr(handler != meta::null)
  {
    if constexpr(listens_to_value(handler, met_type_of<^^listener_t>(Property)))
    {
      auto value = read_property<Super, Property>(self);
      qt::access<Super>::template call<handler>(self, value);
    }
    else
    {
      qt::access<Super>::template call<handler>(self);
    }
  }
}

/** @brief Emits the generated notify signal of @p Property, with @p value unless there is none. */
template <typename Super, meta::info Property> void emit_generated(auto& self, auto&... value)
{
  static constexpr auto index = gadget_impl<Super>::strings::generated_index_of(Property);

  void* args[] = {nullptr, std::addressof(value)...};
  QMetaObject::activate(&self, &Super::staticMetaObject, int(index), args);
}

/** @brief Emits the notify signal of @p Property, declared or generated. */
template <typename Super, meta::info Property> void emit_notifier(auto& self)
{
  if constexpr(emits_for(^^Super, Property))
  {
    static constexpr auto declared = notifier_for(Property);
    if constexpr(declared != meta::null)
    {
      auto& signal = qt::access<Super>::template member<declared>(self);
      if constexpr(notifier_carries_value(Property))
      {
        signal(read_property<Super, Property>(self));
      }
      else
      {
        signal();
      }
    }
    else if constexpr(notifier_carries_value(Property))
    {
      auto value = read_property<Super, Property>(self);
      emit_generated<Super, Property>(self, value);
    }
    else
    {
      emit_generated<Super, Property>(self);
    }
  }
}

/** @brief whether an object still exists, a `QPointer` kept out of line
 *
 * Every property with an accessor has one, and Qt inlines the counting: that
 * doubled the object code of a class of forty.
 */
class object_watch
{
public:
  [[gnu::noinline]] explicit object_watch(QObject* object) : pointer_{object}
  {}

  [[gnu::noinline]] ~object_watch()
  {}

  object_watch(object_watch const&)            = delete;
  object_watch& operator=(object_watch const&) = delete;

  explicit operator bool() const noexcept
  {
    return not pointer_.isNull();
  }

private:
  QPointer<QObject> pointer_;
};

/** @brief what @ref watch answers for a gadget, which nothing deletes through Qt */
struct always_alive
{
  constexpr explicit operator bool() const noexcept
  {
    return true;
  }
};

/** @brief a guard that is false once @p self, an object, is deleted
 *
 * Whatever runs a listener, a slot or an accessor may come back to an object
 * that is gone.
 */
template <typename Super> auto watch(auto& self)
{
  if constexpr(meta::is_subclass_of(^^Super, ^^qt::object, meta::access_context::unchecked()))
  {
    return object_watch{&self};
  }
  else
  {
    return always_alive{};
  }
}

/** @brief a byte whose address names @p Property at run time
 *
 * Not `const`, so a linker that folds equal read-only data keeps one for each.
 */
template <meta::info Property> inline char property_tag{};

/** @brief the dependents told last with a value of an input that nobody was told */
class stale_dependents
{
public:
  /** @param dependent the @ref property_tag of a property about to be told */
  void note(char const* dependent, bool stale)
  {
    std::erase(tags_, dependent);
    if(stale)
    {
      tags_.push_back(dependent);
    }
  }

  bool any() const noexcept
  {
    return not tags_.empty();
  }

  bool holds(char const* dependent) const
  {
    return std::ranges::contains(tags_, dependent);
  }

private:
  std::vector<char const*> tags_;
};

/** @brief what a write compares @p Property with, the one it writes or one that depends on it
 *
 * The value before the write, then the last one told. A type that does not
 * compare, a view and a property that is not read have none to keep: a telling
 * stands there until the end, whatever is assigned after it.
 */
template <typename Super, meta::info Property> class last_told
{
  using property_type = [:property_type_of(Property):];

public:
  /** @brief whether a value of it can be kept over a write and compared after it */
  static constexpr bool compares =
      comparable<property_type> and not is_view<property_type> and property_spec_of(Property).read;

  last_told() = default;

  /** @param self the object before the write */
  explicit last_told(auto& self)
  {
    if constexpr(compares)
    {
      record(self);
    }
  }

  /** @brief Takes the value that @p self is about to tell. */
  void record(auto& self)
  {
    if constexpr(compares)
    {
      value_.emplace(read_property<Super, Property>(self));
    }
    else
    {
      value_ = true;
    }
  }

  /** @brief whether the write of @p self has nothing left to tell */
  bool stands(auto& self) const
  {
    if constexpr(compares)
    {
      return value_.has_value() and *value_ == read_property<Super, Property>(self);
    }
    else
    {
      return value_;
    }
  }

private:
  std::conditional_t<compares, std::optional<property_type>, bool> value_{};
};

/** @brief a property that a write in progress compares at its turn, on the stack of its thread
 *
 * What is told of the property meanwhile goes into its @ref last_told, for every
 * such write, one further out included.
 */
class __attribute__((visibility("default"))) running_accessor
{
public:
  /** @param tag names the property, since a gadget shares its address with its first member
   *  @param told the @ref last_told of the property that @p tag names, which outlives the object
   *  @param noted takes what is told too early, null when nothing depends on the property */
  running_accessor(void const*       object,
                   char const*       tag,
                   void*             told,
                   stale_dependents* noted = nullptr)
      : object_{object}, tag_{tag}, told_{told}, noted_{noted}, outer_{innermost_}
  {
    innermost_ = this;
  }

  ~running_accessor()
  {
    innermost_ = outer_;
  }

  running_accessor(running_accessor const&)            = delete;
  running_accessor& operator=(running_accessor const&) = delete;

  /** @brief whether a write that keeps a value is in progress in this thread */
  static bool any() noexcept
  {
    return innermost_ != nullptr;
  }

  /** @brief whether one that names @p tag of @p object is running in this thread */
  static bool runs(void const* object, char const* tag) noexcept
  {
    for(auto* it = innermost_; it != nullptr; it = it->outer_)
    {
      if(it->object_ == object and it->tag_ == tag)
      {
        return true;
      }
    }
    return false;
  }

  /** @brief Hands @p apply each one running in this thread for @p Property, its @ref last_told first. */
  template <typename Super, meta::info Property> static void for_each(auto& self, auto&& apply)
  {
    for(auto* it = innermost_; it != nullptr; it = it->outer_)
    {
      if(it->tag_ == &property_tag<Property>
         and it->object_ == std::addressof(static_cast<Super const&>(self)))
      {
        apply(*static_cast<last_told<Super, Property>*>(it->told_), *it);
      }
    }
  }

  /** @brief takes what is told too early, or null */
  auto noted() const noexcept -> stale_dependents*
  {
    return noted_;
  }

  /** @brief whether the write of this one has nothing left to tell of @p Property
   *
   * It made those it compares right before this one, so they come first further out.
   */
  template <typename Super, meta::info Property> bool stands(auto& self) const
  {
    for(auto* it = this; it != nullptr; it = it->outer_)
    {
      if(it->tag_ == &property_tag<Property>
         and it->object_ == std::addressof(static_cast<Super const&>(self)))
      {
        return static_cast<last_told<Super, Property>*>(it->told_)->stands(self);
      }
    }
    return true;
  }

private:
  static inline constinit thread_local running_accessor* innermost_ = nullptr;

  void const*       object_;
  char const*       tag_;
  void*             told_;
  stale_dependents* noted_;
  running_accessor* outer_;
};

/** @brief whether a setter or a resetter of @p Super serves @p Property, and the write tells it
 *
 * A property with `depends` is told by its inputs.
 */
consteval bool has_writing_accessor(meta::info Super, meta::info Property)
{
  return not meta::has_annotation(Property, ^^depends_t)
     and (accessor_for<^^setter_t>(Super, Property) != meta::null
          or accessor_for<^^resetter_t>(Super, Property) != meta::null);
}

/** @brief whether a write or a far change can hold a @ref last_told of @p Property of @p Super */
consteval bool has_last_told(meta::info Super, meta::info Property)
{
  return has_writing_accessor(Super, Property) or is_compared(Property)
      or far_inputs_of(Property).count > 0;
}

/** @brief what @p Property is computed from, itself first, up to the compared ones or to the end */
consteval auto scan_reached_inputs(meta::info Property, bool past_compared)
    -> std::vector<meta::info>
{
  std::vector<meta::info> reached{Property};
  for(std::size_t i = 0; i < reached.size(); ++i)
  {
    if(i > 0 and not past_compared and is_compared(reached[i]))
    {
      continue;
    }
    for(auto input : inputs_of(reached[i]))
    {
      if(not std::ranges::contains(reached, input))
      {
        reached.push_back(input);
      }
    }
  }
  return reached;
}

/** @brief the inputs of @p Property whose write keeps @ref stale_dependents */
consteval auto scan_noting_inputs(meta::info Property) -> std::vector<meta::info>
{
  auto reached = scan_reached_inputs(Property, true);
  std::erase_if(reached,
                [&](meta::info p)
                {
                  const auto owner = parent_of(p);
                  return p == Property or not has_writing_accessor(owner, p)
                      or not meta::is_subclass_of(
                          owner, ^^qt::object, meta::access_context::unchecked());
                });
  return reached;
}

template <meta::info Property> constexpr auto noting_inputs = keep(scan_noting_inputs(Property));

/** @brief those that say whether @p Property is told too early: @p Input, and compared ones of it */
consteval auto scan_deciding_inputs(meta::info Property, meta::info Input) -> std::vector<meta::info>
{
  auto reached = scan_reached_inputs(Property, false);
  std::erase_if(reached,
                [&](meta::info p)
                {
                  return p != Input
                     and (p == Property or not is_compared(p)
                          or not std::ranges::contains(scan_reached_inputs(p, true), Input));
                });
  return reached;
}

template <meta::info Property, meta::info Input>
constexpr auto deciding_inputs = keep(scan_deciding_inputs(Property, Input));

/** @brief whether @p Property is told too early for @p write, which runs an accessor of @p Input */
template <meta::info Property, meta::info Input>
bool is_early_for(running_accessor const& write, auto& self)
{
  bool early = false;
  template for(constexpr auto p : deciding_inputs<Property, Input>)
  {
    using owner = [:parent_of(p):];
    if constexpr(last_told<owner, p>::compares)
    {
      early = early or not write.stands<owner, p>(static_cast<owner&>(self));
    }
  }
  return early;
}

/** @brief Notes in the writes that run an accessor of an input whether @p Property is told too early.
 *
 * Each is asked with the values it told itself: a nested one started from others.
 */
template <meta::info Property> [[gnu::noinline]] void note_dependent(auto& self)
{
  template for(constexpr auto input : noting_inputs<Property>)
  {
    using owner = [:parent_of(input):];
    running_accessor::for_each<owner, input>(
        static_cast<owner&>(self),
        [&](auto&, running_accessor const& write)
        {
          if(auto* const noted = write.noted(); noted != nullptr)
          {
            noted->note(&property_tag<Property>, is_early_for<Property, input>(write, self));
          }
        });
  }
}

/** @brief Gives the writes in progress that compare @p Property the value about to be told. */
template <typename Super, meta::info Property> void record_told(auto& self)
{
  if constexpr(not is_compared(Property) and noting_inputs<Property>.count > 0)
  {
    if(running_accessor::any()) [[unlikely]]
    {
      note_dependent<Property>(self);
    }
  }
  if constexpr(has_last_told(^^Super, Property))
  {
    running_accessor::for_each<Super, Property>(self,
                                                [&](auto& told, auto&) { told.record(self); });
  }
}

/** @brief a property known at run time, by the metaobject of its class and its place there
 *
 * A class has one metaobject across shared libraries, which a @ref property_tag need not have.
 */
struct property_key
{
  QMetaObject const* owner = nullptr;
  std::size_t        index = 0;

  friend bool operator==(property_key const&, property_key const&) = default;
};

/** @brief the @ref property_key of @p Property, an empty one when its class is no object */
template <meta::info Property> consteval auto key_of() -> property_key
{
  using owner = [:parent_of(Property):];
  if constexpr(meta::is_subclass_of(^^owner, ^^qt::object, meta::access_context::unchecked()))
  {
    const auto list = properties_of(^^owner);
    return {&owner::staticMetaObject,
            std::size_t(std::ranges::find(list.begin(), list.end(), Property) - list.begin())};
  }
  else
  {
    return {};
  }
}

/** @brief the old values of compared properties of a derived class, while a base is written */
class held_dependents
{
public:
  virtual ~held_dependents() = default;
};

/** @brief how a class tells its properties that depend on one of a base, for a write made there */
struct derived_dependents
{
  /** @brief Reads what @ref announce compares, before the properties @p reached change.
   *
   * @param writer the class that announces them with its own dependents and those of its bases
   * @param held receives the old values, null for an announcement, which compares nothing
   * @return whether anything beyond @p writer depends on @p reached
   */
  bool (*begin)(QObject&                          self,
                QMetaObject const*                writer,
                std::span<property_key const>     reached,
                std::unique_ptr<held_dependents>* held);

  /** @brief Announces what depends on the properties @p told, each once and after its inputs.
   *
   * @param held what @ref begin left there, or null, and then nothing is compared
   * @param stale those to announce in any case, or null
   */
  void (*announce)(QObject&                      self,
                   QMetaObject const*            writer,
                   std::span<property_key const> told,
                   held_dependents*              held,
                   stale_dependents const*       stale);
};

/** @brief whether a property of @p Super itself depends on one of a base */
consteval bool scan_inherited_inputs(meta::info Super)
{
  const auto list = properties_of(Super);
  return std::any_of(list.begin(),
                     list.end(),
                     [](meta::info p)
                     {
                       const auto inputs = inputs_of(p);
                       return std::any_of(inputs.begin(),
                                          inputs.end(),
                                          [&](meta::info input)
                                          { return parent_of(input) != parent_of(p); });
                     });
}

template <meta::info Super> constexpr bool has_inherited_inputs = scan_inherited_inputs(Super);

/** @brief @p Super or its nearest base with a property that depends on a base, or `meta::null` */
consteval auto find_following(meta::info Super) -> meta::info
{
  if(not meta::is_subclass_of(Super, ^^qt::object, meta::access_context::unchecked()))
  {
    return meta::null;
  }
  if(recall<bool>(^^has_inherited_inputs, {Super}))
  {
    return Super;
  }
  for(auto b : bases_of(Super, meta::access_context::unprivileged()))
  {
    if(const auto found = find_following(dealias(type_of(b))); found != meta::null)
    {
      return found;
    }
  }
  return meta::null;
}

/** @brief the properties of the bases of @p Super that a class on the way to it depends on */
consteval auto inherited_inputs_of(meta::info Super) -> std::vector<meta::info>
{
  std::vector<meta::info> found;
  const auto              collect = [&found](this auto const& self, meta::info from) -> void
  {
    for(auto b : bases_of(from, meta::access_context::unprivileged()))
    {
      self(dealias(type_of(b)));
    }
    for(auto p : properties_of(from))
    {
      for(auto input : inputs_of(p))
      {
        if(parent_of(input) != from and not std::ranges::contains(found, input))
        {
          const auto list = properties_of(parent_of(input));
          found.push_back(*std::ranges::find(list.begin(), list.end(), input));
        }
      }
    }
  };
  collect(Super);
  return found;
}

template <typename Super, meta::info... Keys> struct joint_change;

consteval auto inherited_change_of(meta::info Super) -> meta::info
{
  std::vector<meta::info> arguments{Super};
  for(auto input : inherited_inputs_of(Super))
  {
    arguments.push_back(meta::reflect_constant(input));
  }
  return substitute(^^joint_change, arguments);
}

/** @brief what an object of class @p Super answers a write of a base, null with nothing to tell */
template <typename Super> auto derived_dependents_of() -> derived_dependents const*
{
  static constexpr auto following = find_following(dealias(^^Super));
  if constexpr(following == meta::null)
  {
    return nullptr;
  }
  else
  {
    using joint = [:inherited_change_of(following):];
    return &joint::from_bases;
  }
}

/** @brief asks an object for the @ref derived_dependents of the class it is by now */
struct dependents_access
{
  template <typename Super> static auto of(Super& self) -> derived_dependents const*
  {
    using base = [:own_base_of(^^Super, ^^qt::object):];
    return static_cast<base const&>(self).reflex_qt_dependents();
  }
};

/** @brief what the classes deriving a writer add to one write, out of line since few have any */
class derived_state
{
public:
  derived_state(QObject&                         self,
                QMetaObject const*               writer,
                derived_dependents const&        dependents,
                std::unique_ptr<held_dependents> held)
      : self_{self}, writer_{writer}, dependents_{dependents}, alive_{&self}, held_{std::move(held)}
  {}

  [[gnu::noinline]] ~derived_state()
  {}

  derived_state(derived_state const&)            = delete;
  derived_state& operator=(derived_state const&) = delete;

  /** @brief A state for @p self, or null when nothing beyond @p writer depends on @p reached.
   *
   * @param compares whether the values are read now, before a write, and compared after it
   */
  [[gnu::noinline]] static auto open(QObject&                      self,
                                     QMetaObject const*            writer,
                                     derived_dependents const&     dependents,
                                     std::span<property_key const> reached,
                                     bool                          compares)
      -> std::unique_ptr<derived_state>
  {
    std::unique_ptr<held_dependents> held;
    if(not dependents.begin(self, writer, reached, compares ? &held : nullptr))
    {
      return nullptr;
    }
    return std::make_unique<derived_state>(self, writer, dependents, std::move(held));
  }

  /** @brief Announces what depends on @p told, unless the object is gone. */
  [[gnu::noinline]] void announce(std::span<property_key const> told,
                                  stale_dependents const*       stale) const
  {
    if(alive_)
    {
      dependents_.announce(self_, writer_, told, held_.get(), stale);
    }
  }

private:
  QObject&                         self_;
  QMetaObject const*               writer_;
  derived_dependents const&        dependents_;
  object_watch                     alive_;
  std::unique_ptr<held_dependents> held_;
};

/** @brief what classes deriving @p Super add to one write or announcement made by @p Super
 *
 * False when they add nothing. It holds a guard of its own, taken before the first
 * listener or slot runs.
 */
template <typename Super, bool Derivable = may_be_derived(^^Super)> class derived_write
{
public:
  /** @param reached gives the keys of the properties that may change, asked only when needed
   *  @param compares as @ref derived_state::open takes it */
  derived_write(Super& self, auto const& reached, bool compares)
  {
    auto const* const dependents = dependents_access::of(self);
    if(dependents != derived_dependents_of<Super>()) [[unlikely]]
    {
      state_ =
          derived_state::open(self, &Super::staticMetaObject, *dependents, reached(), compares);
    }
  }

  explicit operator bool() const noexcept
  {
    return state_ != nullptr;
  }

  /** @brief Announces what depends on the keys that @p told gives. */
  void announce(auto const& told, stale_dependents const* stale = nullptr) const
  {
    if(state_ != nullptr) [[unlikely]]
    {
      state_->announce(told(), stale);
    }
  }

private:
  std::unique_ptr<derived_state> state_;
};

template <typename Super> class derived_write<Super, false>
{
public:
  derived_write(Super&, auto const&, bool)
  {}

  explicit constexpr operator bool() const noexcept
  {
    return false;
  }

  void announce(auto const&, stale_dependents const* = nullptr) const
  {}
};

/** @brief the keys of @p Property and of what depends on it in @p Super */
template <typename Super, meta::info Property>
inline constexpr auto step_keys = []<std::size_t... I>(std::index_sequence<I...>)
{
  return std::array<property_key, sizeof...(I)>{
      key_of<steps_of(^^Super, Property).begin()[I].property>()...};
}(std::make_index_sequence<steps_of(^^Super, Property).count>{});

/** @brief @ref step_keys for @ref derived_write */
template <typename Super, meta::info Property> struct steps_reached
{
  auto operator()() const -> std::span<property_key const>
  {
    return step_keys<Super, Property>;
  }
};

/** @brief whether @p Holder can get another object, which a reference and an object cannot */
consteval bool is_replaceable(meta::info Holder)
{
  const auto type = dealias(type_of(Holder));
  return not meta::is_reference_type(type) and not meta::is_const_type(type)
     and not(meta::is_class_type(type) and meta::is_base_of_type(^^QObject, type));
}

consteval auto scan_replaceable_holders(meta::info Property) -> std::vector<meta::info>
{
  std::vector<meta::info> found;
  for(auto const& far : far_inputs_of(Property))
  {
    if(is_replaceable(far.holder) and not std::ranges::contains(found, far.holder))
    {
      found.push_back(far.holder);
    }
  }
  return found;
}

template <meta::info Property>
constexpr auto replaceable_holders = keep(scan_replaceable_holders(Property));

/** @brief Follows the objects that the holders of @p Property have by now.
 *
 * It comes before @p Property is told, whatever the reason. So a holder that changed is
 * followed anew before anybody hears of what depends on it.
 */
template <typename Super, meta::info Property> void update_links(Super& self)
{
  if constexpr(far_inputs_of(Property).count > 0)
  {
    template for(constexpr auto holder : replaceable_holders<Property>)
    {
      static constexpr auto link = links_of(^^Super, holder).front();
      qt::access<Super>::template member<link>(self).update(self);
    }
  }
}

/** @brief Has a link of @p Super to the object in @p Property, about to be told, look at it again.
 *
 * Only then may the object be another one at the same address. A pointer that dangles
 * is not followed when something else is told.
 */
template <typename Super, meta::info Property> void renew_links(auto& self)
{
  if constexpr(is_backed(Property) and has_links<^^Super>)
  {
    template for(constexpr auto link : define_static_array(links_of(^^Super, Property)))
    {
      qt::access<Super>::template member<link>(self).link_.renew();
    }
  }
}

/** @brief Runs the listener of @p Property and, with @p Emits, emits its notify signal.
 *
 * The listener may delete the object, and nothing is emitted then.
 */
template <typename Super, meta::info Property, bool Emits>
void announce_alone(auto& self, auto const& alive)
{
  renew_links<Super, Property>(self);
  update_links<Super, Property>(self);
  record_told<Super, Property>(self);
  if constexpr(not Emits)
  {
    run_listener<Super, Property>(self);
  }
  else if constexpr(accessor_for<^^listener_t>(^^Super, Property) == meta::null)
  {
    emit_notifier<Super, Property>(self);
  }
  else
  {
    run_listener<Super, Property>(self);
    if(alive)
    {
      record_told<Super, Property>(self);
      emit_notifier<Super, Property>(self);
    }
  }
}

/** @brief Runs @p announce_own, then announces what depends on @p Property.
 *
 * Any of the listeners and slots on the way may delete the object. @p alive was
 * taken before the first of them, and is asked before each step.
 */
template <typename Super, meta::info Property>
void announce_with_dependents(auto& self, auto const& alive, auto&& announce_own)
{
  announce_own();
  template for(constexpr auto step : steps_of(^^Super, Property))
  {
    if constexpr(step.property != Property)
    {
      if(not alive)
      {
        return;
      }
      announce_alone<Super, step.property, step.emits>(self, alive);
    }
  }
}

/** @brief Runs the listener of @p Property, emits its notify signal, and announces its dependents.
 *
 * @param alive the guard of a caller that ran user code already
 * @param above tells the dependents of the classes deriving @p Super
 */
template <typename Super, meta::info Property>
void notify_change(Super&                      self,
                   auto const&                 alive,
                   derived_write<Super> const& above,
                   stale_dependents const*     stale = nullptr)
{
  if constexpr(not has_dependents_on(^^Super, Property))
  {
    announce_alone<Super, Property, emits_for(^^Super, Property)>(self, alive);
  }
  else
  {
    announce_with_dependents<Super, Property>(
        self,
        alive,
        [&]
        { announce_alone<Super, Property, steps_of(^^Super, Property).begin()->emits>(self, alive); });
  }
  above.announce(steps_reached<Super, Property>{}, stale);
}

/** @brief The same for a caller with no guard, which takes one only when something follows user code. */
template <typename Super, meta::info Property>
void notify_change(Super& self, derived_write<Super> const& above)
{
  if constexpr(has_dependents_on(^^Super, Property)
               or (emits_for(^^Super, Property)
                   and accessor_for<^^listener_t>(^^Super, Property) != meta::null))
  {
    notify_change<Super, Property>(self, watch<Super>(self), above);
  }
  else
  {
    notify_change<Super, Property>(self, always_alive{}, above);
  }
}

/** @brief rejects an announcement nobody would hear */
consteval bool check_announceable(meta::info Super, meta::info Property)
{
  check_declared(Super, Property);
  const std::string named = "the property " + std::string{published_name_of(Property)};
  REFLEX_META_CHECK(not property_spec_of(Property).constant,
                    named + " is constant, so it has no change to announce",
                    Property);
  REFLEX_META_CHECK(
      may_be_heard(Property),
      named + " has neither a listener nor a notify signal to announce it with; give it a "
              "qt::listener<^^"
          + std::string{identifier_of(Property)} + ">"
          + (meta::is_subclass_of(Super, ^^qt::object, meta::access_context::unchecked())
                 ? ", or drop its .notify = false"
                 : ", since a gadget has no signals"),
      Property);
  return true;
}

/** @brief @ref required_member_named, rejecting a property nobody would hear change */
consteval auto required_announceable_named(meta::info Super, std::string_view name) -> meta::info
{
  const auto p = required_member_named(Super, name);
  check_announceable(parent_of(p), p);
  return p;
}

/** @brief Runs the listener of @p Property and emits its notify signal, changed or not. */
template <typename Super, meta::info Property> void announce_property(auto& self)
{
  [[maybe_unused]] static constexpr bool checked =
      check_announceable(^^Super, Property) and valid_properties<Super>;
  notify_change<Super, Property>(
      self, derived_write<Super>{self, steps_reached<Super, Property>{}, false});
}

/** @brief the properties a change of @p keys can announce, bases first and in declaration order
 *
 * A key is the type of a member, which stands for every property of that type
 * whose change somebody may hear, or a property.
 */
consteval auto joint_properties(meta::info Super, std::vector<meta::info> const& keys)
    -> std::vector<meta::info>
{
  std::vector<meta::info> named;
  for(auto key : keys)
  {
    if(is_type(key))
    {
      for(auto p : changeable_properties_of(Super, key, change::assign))
      {
        if(may_be_heard(p))
        {
          named.push_back(p);
        }
      }
    }
    else
    {
      named.push_back(key);
    }
  }

  std::vector<meta::info> found;
  std::vector<meta::info> visited;
  const auto collect = [&](this auto const& self, meta::info from) -> void
  {
    if(std::ranges::contains(visited, from))
    {
      return;
    }
    visited.push_back(from);
    for(auto b : bases_of(from, meta::access_context::unprivileged()))
    {
      self(dealias(type_of(b)));
    }

    for(auto p : properties_of(from))
    {
      const auto inputs = inputs_of(p);
      if(std::ranges::contains(named, p)
         or std::any_of(inputs.begin(),
                        inputs.end(),
                        [&](meta::info input) { return std::ranges::contains(found, input); }))
      {
        found.push_back(p);
      }
    }
  };
  collect(dealias(Super));
  return found;
}

/** @brief a set of positions in the properties of a @ref joint_change */
template <std::size_t N> using position_set = std::bitset<N>;

/** @brief the properties of @p list that each one is computed from, all at lower positions */
template <std::size_t N>
consteval auto joint_inputs(std::span<meta::info const> list) -> std::array<position_set<N>, N>
{
  std::array<position_set<N>, N> inputs{};
  for(std::size_t i = 0; i < N; ++i)
  {
    if(is_backed(list[i]))
    {
      continue;
    }
    const auto named = inputs_of(list[i]);
    for(std::size_t j = 0; j < i; ++j)
    {
      inputs[i][j] = std::ranges::contains(named, list[j]);
    }
  }
  return inputs;
}

/** @brief the other properties of @p list whose announcement tells the signal of each one as well
 *
 * Only a property whose signal carries no value has any: it leaves the signal to
 * the last of them. A signal that carries a value is emitted for each.
 */
template <std::size_t N>
consteval auto joint_signals(std::span<meta::info const> list) -> std::array<position_set<N>, N>
{
  const auto bare = [](meta::info p)
  {
    return notifier_for(p) != meta::null and emits_for(parent_of(p), p)
       and not notifier_carries_value(p);
  };
  std::array<std::size_t, N> first{};
  position_set<N>            leaves;
  for(std::size_t i = 0; i < N; ++i)
  {
    first[i]  = i;
    leaves[i] = bare(list[i]);
    if(leaves[i])
    {
      const auto same = [&](meta::info p) { return notifier_for(p) == notifier_for(list[i]); };
      first[i]        = std::size_t(std::ranges::find_if(list, same) - list.begin());
    }
  }

  std::array<position_set<N>, N> shared{};
  for(std::size_t i = 0; i < N; ++i)
  {
    for(std::size_t j = 0; j < N; ++j)
    {
      shared[i][j] = i != j and leaves[i] and first[i] == first[j];
    }
  }
  return shared;
}

/** @brief the positions whose set in @p sharing holds each one */
template <std::size_t N>
consteval auto joint_covers(std::array<position_set<N>, N> const& sharing)
    -> std::array<position_set<N>, N>
{
  std::array<position_set<N>, N> covers{};
  for(std::size_t i = 0; i < N; ++i)
  {
    for(std::size_t j = 0; j < N; ++j)
    {
      covers[i][j] = sharing[j][i];
    }
  }
  return covers;
}

/** @brief whether each property of @p list is computed, in any number of steps, from a base */
template <std::size_t N>
consteval auto joint_followers(std::span<meta::info const>              list,
                               std::array<position_set<N>, N> const& inputs)
    -> std::array<bool, N>
{
  std::array<bool, N> follows{};
  for(std::size_t i = 0; i < N; ++i)
  {
    for(std::size_t j = 0; j < i; ++j)
    {
      follows[i] =
          follows[i] or (inputs[i][j] and (follows[j] or parent_of(list[j]) != parent_of(list[i])));
    }
  }
  return follows;
}

/** @brief the old value of a compared @p Property while a write is in progress */
template <meta::info Property> class held_value
{
  using owner = [:meta::parent_of(Property):];

public:
  held_value() = default;

  ~held_value()
  {
    if(held_)
    {
      std::destroy_at(&running_);
    }
  }

  /** @brief Takes the value of @p self, and keeps up with what is told of it from here on.
   *
   * At most once.
   */
  void hold(owner& self)
  {
    told_.record(self);
    std::construct_at(
        &running_, std::addressof(std::as_const(self)), &property_tag<Property>, &told_);
    held_ = true;
  }

  /** @brief whether @p self has the value told last */
  bool stands(owner& self) const
  {
    return told_.stands(self);
  }

private:
  last_told<owner, Property> told_;

  /** @brief Stands in for a `std::optional<running_accessor>`, zeroed until @ref hold
   *
   * With the optional, GCC 16.2.1 at -O3 gives a false maybe-uninitialized warning and
   * segfaults while printing it. Go back to the optional once GCC is fixed.
   */
  union
  {
    std::array<std::byte, sizeof(running_accessor)> idle_{};
    running_accessor                                running_;
  };
  bool held_ = false;
};

/** @brief a @ref held_value for each of @p Properties, the first one made first and gone last */
template <meta::info... Properties> class held_values
{
};

template <meta::info First, meta::info... Rest> class held_values<First, Rest...>
{
public:
  template <meta::info Property> auto& at(this auto& self)
  {
    if constexpr(Property == First)
    {
      return self.first_;
    }
    else
    {
      return self.rest_.template at<Property>();
    }
  }

private:
  held_value<First>    first_;
  held_values<Rest...> rest_;
};

consteval auto held_values_of(std::span<meta::info const> properties) -> meta::info
{
  std::vector<meta::info> compared;
  for(auto p : properties)
  {
    if(is_compared(p))
    {
      compared.push_back(meta::reflect_constant(p));
    }
  }
  return substitute(^^held_values, compared);
}

/** @brief several properties of a @p Super announced as one change
 *
 * Which ones is known by address at run time, so the order is worked out there.
 *
 * @tparam Keys what @ref joint_properties takes, one per property named
 */
template <typename Super, meta::info... Keys> struct joint_change
{
private:
  static constexpr auto properties =
      std::define_static_array(joint_properties(^^Super, {Keys...}));

  static constexpr std::size_t size = properties.size();

  static constexpr auto inputs    = joint_inputs<size>(properties);
  static constexpr auto sharing   = joint_signals<size>(properties);
  static constexpr auto covers    = joint_covers<size>(sharing);
  static constexpr auto positions =
      std::define_static_array(std::views::iota(std::size_t(0), size));

  static constexpr auto keys = []<std::size_t... I>(std::index_sequence<I...>)
  { return std::array<property_key, size>{key_of<properties[I]>()...}; }
      (std::make_index_sequence<size>{});

  /** @brief the keys of the properties in a set, for @ref derived_write */
  class key_list
  {
  public:
    [[gnu::noinline]] explicit key_list(position_set<size> const& set)
    {
      for(std::size_t i = 0; i < size; ++i)
      {
        if(set[i])
        {
          keys_[count_++] = keys[i];
        }
      }
    }

    operator std::span<property_key const>() const
    {
      return std::span{keys_}.first(count_);
    }

  private:
    std::array<property_key, size> keys_;
    std::size_t                    count_ = 0;
  };

  /** @brief @ref renew_links for the holders in @p told, in every class that follows one */
  static void renew_followers([[maybe_unused]] Super&                    self,
                              [[maybe_unused]] position_set<size> const& told)
  {
    template for(constexpr auto i : positions)
    {
      if constexpr(far_inputs_of(properties[i]).count > 0)
      {
        using owner = [:meta::parent_of(properties[i]):];
        template for(constexpr auto holder : replaceable_holders<properties[i]>)
        {
          if constexpr(std::ranges::contains(properties, holder))
          {
            if(told[position_of<holder>()])
            {
              renew_links<owner, holder>(self);
            }
          }
        }
      }
    }
  }

  /** @param pending what this change still has to announce after @p Position */
  template <std::size_t Position>
  static void announce_at(Super&                                     self,
                          auto const&                                alive,
                          [[maybe_unused]] position_set<size> const& pending)
  {
    static constexpr auto p = properties[Position];
    using owner             = [:meta::parent_of(p):];
    auto& holder            = static_cast<owner&>(self);
    if constexpr(sharing[Position].any())
    {
      if((sharing[Position] & pending).any())
      {
        announce_alone<owner, p, false>(holder, alive);
        return;
      }
    }
    announce_alone<owner, p, emits_for(^^owner, p)>(holder, alive);
  }

  static void announce_step(Super&                    self,
                            auto const&               alive,
                            position_set<size> const& pending,
                            std::size_t               position)
  {
    template for(constexpr auto i : positions)
    {
      if(position == i)
      {
        announce_at<i>(self, alive, pending);
        return;
      }
    }
  }

  /** @brief the properties at the positions @p named, and what depends on them through any other */
  static auto reached_from(std::span<std::size_t const> named) -> position_set<size>
  {
    position_set<size> reached;
    for(const auto position : named)
    {
      reached[position] = true;
    }
    return reached_from(reached);
  }

  static auto reached_from(position_set<size> reached) -> position_set<size>
  {
    template for(constexpr auto i : positions)
    {
      if constexpr(inputs[i].any())
      {
        reached[i] = reached[i] or (inputs[i] & reached).any();
      }
    }
    return reached;
  }

  /** @brief Notes in @p owed whether the property at @p position leaves its signal to a later one */
  static void settle_signals([[maybe_unused]] std::size_t               position,
                             [[maybe_unused]] position_set<size> const& pending,
                             [[maybe_unused]] position_set<size>&       owed)
  {
    if constexpr(std::ranges::any_of(sharing, [](auto const& others) { return others.any(); }))
    {
      owed &= ~covers[position];
      owed[position] = (sharing[position] & pending).any();
    }
  }

  /** @brief Emits the signal that was left to the property at @p Position, itself unchanged. */
  template <std::size_t Position>
  static void pass_at(Super& self, position_set<size> const& pending, position_set<size>& owed)
  {
    template for(constexpr auto i : positions)
    {
      if constexpr(covers[Position][i])
      {
        if(owed[i] and not(sharing[i] & pending).any())
        {
          using owner = [:meta::parent_of(properties[i]):];
          owed[i]     = false;
          emit_notifier<owner, properties[i]>(static_cast<owner&>(self));
          return;
        }
      }
    }
  }

  /** @brief whether one of the properties is told only when its value differs */
  static constexpr bool compares = std::ranges::any_of(properties, is_compared);

  /** @brief the old values that @ref hold takes and @ref announce_pending compares with */
  using held = [:held_values_of(properties):];

  /** @brief Reads what @ref announce_pending compares, before those in @p reached change. */
  static void hold(Super& self, position_set<size> const& reached, held& before)
  {
    template for(constexpr auto i : positions)
    {
      if constexpr(is_compared(properties[i]))
      {
        if(reached[i])
        {
          before.template at<properties[i]>().hold(self);
        }
      }
    }
  }

  /** @brief Announces those in @p pending that follow from @p changed, and adds them there.
   *
   * A compared property is told by its value alone, whether an input was told
   * here or not: a slot may have told the input and left this one to us.
   *
   * @tparam Inherited whether @p pending holds only what a class computes from a base
   * @param owed the signals left to a later property, as @ref settle_signals notes them
   * @param before the old values, or null to compare nothing
   * @param stale those to announce in any case, which is no change of them, or null
   */
  template <bool Inherited>
  static void announce_pending(Super&                  self,
                               auto const&             alive,
                               position_set<size>      pending,
                               position_set<size>&     changed,
                               position_set<size>      owed,
                               held const*             before,
                               stale_dependents const* stale)
  {
    static constexpr auto followers = joint_followers<size>(properties, inputs);
    template for(constexpr auto i : positions)
    {
      if constexpr(inputs[i].any() and (not Inherited or followers[i]))
      {
        if(pending[i])
        {
          if(not alive)
          {
            return;
          }
          pending[i] = false;
          changed[i] = (inputs[i] & changed).any();
          if constexpr(is_compared(properties[i]))
          {
            if(before != nullptr)
            {
              changed[i] = not before->template at<properties[i]>().stands(self);
            }
          }
          if(changed[i] or (stale != nullptr and stale->holds(&property_tag<properties[i]>)))
          {
            settle_signals(i, pending, owed);
            announce_at<i>(self, alive, pending);
          }
          else
          {
            using owner = [:meta::parent_of(properties[i]):];
            update_links<owner, properties[i]>(static_cast<owner&>(self));
            pass_at<i>(self, pending, owed);
          }
        }
      }
    }
  }

  /** @brief @ref announce, without what has the value in @p before and what follows from it alone
   *
   * @param told whether everybody knows the properties at @p named already
   */
  static void announce_changed(Super&                       self,
                               std::span<std::size_t const> named,
                               held const&                  before,
                               bool                         told,
                               stale_dependents const*      stale,
                               derived_write<Super> const&  above)
  {
    auto               pending = reached_from(named);
    renew_followers(self, pending);
    position_set<size> changed;
    position_set<size> owed;
    const auto&        alive = watch<Super>(self);
    for(const auto position : named)
    {
      if(not pending[position])
      {
        continue;
      }
      if(not alive)
      {
        return;
      }
      pending[position] = false;
      if(told)
      {
        continue;
      }
      changed[position] = true;
      settle_signals(position, pending, owed);
      announce_step(self, alive, pending, position);
    }
    announce_pending<false>(self, alive, pending, changed, owed, &before, stale);
    above.announce([&] { return key_list{changed}; }, stale);
  }

  static void announce(Super&                       self,
                       std::span<std::size_t const> named,
                       derived_write<Super> const&  above)
  {
    const auto  reached = reached_from(named);
    auto        pending = reached;
    renew_followers(self, pending);
    const auto& alive   = watch<Super>(self);
    for(const auto position : named)
    {
      if(pending[position])
      {
        if(not alive)
        {
          return;
        }
        pending[position] = false;
        announce_step(self, alive, pending, position);
      }
    }
    template for(constexpr auto i : positions)
    {
      if constexpr(inputs[i].any())
      {
        if(pending[i])
        {
          if(not alive)
          {
            return;
          }
          pending[i] = false;
          announce_at<i>(self, alive, pending);
        }
      }
    }
    above.announce([&] { return key_list{reached}; });
  }

  static auto positions_of(std::span<property_key const> from) -> position_set<size>
  {
    position_set<size> found;
    for(std::size_t i = 0; i < size; ++i)
    {
      found[i] = std::ranges::contains(from, keys[i]);
    }
    return found;
  }

  /** @brief what follows from @p from in the classes that derive @p writer, which tells the rest */
  static auto beyond(QMetaObject const* writer, position_set<size> const& from)
      -> position_set<size>
  {
    auto reached = reached_from(from);
    for(std::size_t i = 0; i < size; ++i)
    {
      reached[i] = reached[i] and not writer->inherits(keys[i].owner);
    }
    return reached;
  }

  struct held_for_base final : held_dependents
  {
    position_set<size> pending;
    held               before;
  };

  static bool begin_from_base(QObject&                          object,
                              QMetaObject const*                writer,
                              std::span<property_key const>     reached,
                              std::unique_ptr<held_dependents>* kept)
  {
    const auto pending = beyond(writer, positions_of(reached));
    if constexpr(compares)
    {
      if(kept != nullptr and pending.any())
      {
        auto old     = std::make_unique<held_for_base>();
        old->pending = pending;
        hold(static_cast<Super&>(object), pending, old->before);
        *kept = std::move(old);
      }
    }
    return pending.any();
  }

  static void announce_from_base(QObject&                      object,
                                 QMetaObject const*            writer,
                                 std::span<property_key const> told,
                                 held_dependents*              kept,
                                 stale_dependents const*       stale)
  {
    auto&       self    = static_cast<Super&>(object);
    auto        changed = positions_of(told);
    auto* const old     = static_cast<held_for_base*>(kept);
    auto        pending = old != nullptr ? old->pending : beyond(writer, changed);
    renew_followers(self, changed);
    if(stale != nullptr and stale->any())
    {
      template for(constexpr auto i : positions)
      {
        pending[i] = pending[i] or stale->holds(&property_tag<properties[i]>);
      }
    }
    announce_pending<true>(self,
                           watch<Super>(self),
                           pending,
                           changed,
                           {},
                           old != nullptr ? &old->before : nullptr,
                           stale);
  }

public:
  /** @brief a change of properties of @p Super, made before it: what it tells after it */
  class write
  {
  public:
    /** @param named the positions of the properties, which outlive the write */
    write(Super& self, std::span<std::size_t const> named)
        : named_{named}, above_{self, [&] { return key_list{reached_from(named)}; }, true}
    {
      if constexpr(compares)
      {
        hold(self, reached_from(named), before_);
      }
    }

    /** @param stale as @ref derived_dependents::announce takes it */
    void announce(Super& self, stale_dependents const* stale = nullptr) const
    {
      if constexpr(compares)
      {
        announce_changed(self, named_, before_, false, stale, above_);
      }
      else
      {
        joint_change::announce(self, named_, above_);
      }
    }

    /** @brief Announces the dependents that differ, for properties whose last value told stands. */
    void announce_dependents(Super& self, stale_dependents const* stale) const
    {
      announce_changed(self, named_, before_, true, stale, above_);
    }

  private:
    std::span<std::size_t const> named_;
    derived_write<Super>         above_;
    [[no_unique_address]] held   before_;
  };

  /** @brief Announces those in @p stale alone, for a write that compares nothing. */
  [[gnu::noinline]] static void announce_stale(Super&                       self,
                                               std::span<std::size_t const> named,
                                               stale_dependents const&      stale,
                                               derived_write<Super> const&  above)
  {
    announce_changed(self, named, held{}, true, &stale, above);
  }

  /** @brief what @p Super tells for a write of a base, when @p Keys are the inputs it has there */
  static constexpr derived_dependents from_bases{&begin_from_base, &announce_from_base};

  /** @brief the position of a property nobody hears change, which @ref announce never takes */
  static constexpr std::size_t unheard = std::size_t(-1);

  /** @brief where @p Property is in @ref properties, which has to hold it */
  template <meta::info Property> static consteval auto position_of() -> std::size_t
  {
    static_assert(std::ranges::contains(properties, Property),
                  "the property is not one this change can announce");
    return std::size_t(std::ranges::find(properties, Property) - properties.begin());
  }

  /** @brief Announces the properties at the positions @p named, then what depends on them. */
  static void announce(Super& self, std::span<std::size_t const> named)
  {
    announce(self,
             named,
             derived_write<Super>{self, [&] { return key_list{reached_from(named)}; }, false});
  }
};

/** @brief the property named @p name, rejecting one `change` cannot assign */
consteval auto required_assignable_named(meta::info Super, std::string_view name) -> meta::info
{
  const auto p = required_member_named(Super, name);
  check_declared(parent_of(p), p);
  REFLEX_META_CHECK(is_backed(p),
                    "the property " + std::string{name}
                        + " is computed, so it has no member to change; change what it is computed "
                          "from",
                    p);
  REFLEX_META_CHECK(is_assignable(p),
                    "the property " + std::string{name} + " is constant and cannot be changed",
                    p);
  return p;
}

/** @brief whether @p arguments are members, each followed by a value that converts to its type */
consteval bool are_changes(std::vector<meta::info> const& arguments)
{
  if(arguments.empty() or arguments.size() % 2 != 0)
  {
    return false;
  }
  for(std::size_t i = 0; i < arguments.size(); i += 2)
  {
    if(not is_lvalue_reference_type(arguments[i])
       or not is_convertible_type(arguments[i + 1], remove_cvref(arguments[i])))
    {
      return false;
    }
  }
  return true;
}

/** @brief rejects @p arguments that @ref are_changes refuses, naming the first at fault */
consteval bool check_changes(std::vector<meta::info> const& arguments)
{
  const std::string form = "change takes members, each followed by a value that converts to its "
                           "type: change(x, to_x, y, to_y)";
  REFLEX_META_CHECK(not arguments.empty() and arguments.size() % 2 == 0, form, meta::null);
  for(std::size_t i = 0; i < arguments.size(); i += 2)
  {
    REFLEX_META_CHECK(are_changes({arguments[i], arguments[i + 1]}),
                      form + "; pair " + std::to_string(i / 2 + 1) + " is "
                          + std::string{display_string_of(arguments[i])} + " and "
                          + std::string{display_string_of(arguments[i + 1])},
                      meta::null);
  }
  return true;
}

/** @brief rejects a value of type @p Value for the member behind @p Property */
consteval bool check_changeable_to(meta::info Property, meta::info Value)
{
  REFLEX_META_CHECK(is_convertible_type(Value, declared_type_of(Property)),
                    "change<\"" + std::string{published_name_of(Property)}
                        + "\">() takes a value that converts to "
                        + std::string{display_string_of(declared_type_of(Property))} + ", and not "
                        + std::string{display_string_of(Value)},
                    Property);
  return true;
}

/** @brief a write of @p Property, made before it: what it tells once the value is there
 *
 * With a compared property among the dependents it reads their old values first.
 */
template <typename Super,
          meta::info Property,
          bool Compares = has_compared_dependents_on(^^Super, Property)>
class pending_write
{
public:
  explicit pending_write(Super& self) : above_{self, steps_reached<Super, Property>{}, true}
  {}

  /** @brief whether a class deriving @p Super has a property that depends on this one */
  bool followed() const
  {
    return bool(above_);
  }

  void announce(Super& self) const
  {
    notify_change<Super, Property>(self, above_);
  }

  /** @param alive as @ref notify_change takes it */
  void announce(Super& self, auto const& alive, stale_dependents const* stale) const
  {
    notify_change<Super, Property>(self, alive, above_, stale);
  }

  /** @brief Announces the dependents that differ, for a property whose last value told stands.
   *
   * @param stale as @ref derived_dependents::announce takes it
   */
  void announce_dependents(Super& self, stale_dependents const* stale) const
  {
    if constexpr(has_dependents_on(^^Super, Property))
    {
      if(stale->any()) [[unlikely]]
      {
        using joint = joint_change<Super, Property>;
        static constexpr std::array named{joint::template position_of<Property>()};
        joint::announce_stale(self, named, *stale, above_);
        return;
      }
    }
    above_.announce([] { return std::span<property_key const>{}; }, stale);
  }

private:
  derived_write<Super> above_;
};

template <typename Super, meta::info Property> class pending_write<Super, Property, true>
{
  using joint = joint_change<Super, Property>;

  static constexpr std::array named{joint::template position_of<Property>()};

public:
  explicit pending_write(Super& self) : write_{self, named}
  {}

  void announce(Super& self) const
  {
    write_.announce(self);
  }

  void announce(Super& self, auto const&, stale_dependents const* stale) const
  {
    write_.announce(self, stale);
  }

  void announce_dependents(Super& self, stale_dependents const* stale) const
  {
    write_.announce_dependents(self, stale);
  }

private:
  typename joint::write write_;
};

/** @brief Runs @p change, a member function of @p Super's, and notifies what it did to @p Property.
 *
 * The property is read before and after, and compared with the last value told
 * when @p change told one. Without a listener, a notify signal or a dependent
 * there is nobody to tell and nothing is read. Nor is there when a slot told on the way deletes
 * the object.
 *
 * A dependent told with a value that @p change took back is told once more. The notes for that
 * are kept up until the end when there is one, since a slot may tell it first.
 *
 * A property with `depends` is announced by its inputs, which @p change writes.
 */
template <typename Super, meta::info Property> void notify_after(auto& self, auto&& change)
{
  if constexpr(not may_be_heard(Property) or meta::has_annotation(Property, ^^depends_t))
  {
    change();
  }
  else
  {
    pending_write<Super, Property> write{self};
    if constexpr(not is_observed(^^Super, Property))
    {
      if(not write.followed())
      {
        change();
        return;
      }
    }
    last_told<Super, Property> told{self};

    std::optional<stale_dependents> noted;
    if constexpr(has_dependents_on(^^Super, Property))
    {
      noted.emplace();
    }
    else if(write.followed()) [[unlikely]]
    {
      noted.emplace();
    }
    auto* const stale = noted.has_value() ? &*noted : nullptr;

    void const* const object = std::addressof(static_cast<Super const&>(self));
    const auto        alive  = watch<Super>(self);
    {
      const running_accessor running{object, &property_tag<Property>, &told, stale};
      change();
    }
    if(not alive)
    {
      return;
    }
    const auto announce = [&]
    {
      if(told.stands(self))
      {
        write.announce_dependents(self, stale);
      }
      else
      {
        write.announce(self, alive, stale);
      }
    };
    if(stale != nullptr and stale->any()) [[unlikely]]
    {
      const running_accessor running{object, &property_tag<Property>, &told, stale};
      announce();
    }
    else
    {
      announce();
    }
  }
}

/** @brief whether assigning @p value changes @p member, always so for a type that does not compare */
template <typename T> bool differs(T const& member, T const& value)
{
  if constexpr(comparable<T> and requires { member == value; })
  {
    return not(member == value);
  }
  else
  {
    return true;
  }
}

/** @brief Assigns @p value to the member behind @p Property, and announces a change somebody hears. */
template <typename Super, meta::info Property, typename T> void change_property(auto& self, T& value)
{
  [[maybe_unused]] static constexpr bool checked = valid_properties<Super>;

  auto& member = qt::access<Super>::template member<Property>(self);
  if(not differs<T>(member, value))
  {
    return;
  }
  if constexpr(may_be_heard(Property))
  {
    pending_write<Super, Property> write{self};
    member = std::move(value);
    write.announce(self);
  }
  else
  {
    member = std::move(value);
  }
}

/** @brief Writes @p value to the property @p Property of @p Super, notifying a change. */
template <typename Super, meta::info Property, typename T> void write_property(auto& self, T&& value)
{
  [[maybe_unused]] static constexpr bool checked =
      check_writable(^^Super, Property) and valid_properties<Super>;

  static constexpr auto writer = accessor_for<^^setter_t>(^^Super, Property);
  if constexpr(writer != meta::null)
  {
    notify_after<Super, Property>(
        self,
        [&] { qt::access<Super>::template call<writer>(self, std::forward<T>(value)); });
  }
  else if constexpr(is_backed(Property))
  {
    auto& target = qt::access<Super>::template member<Property>(self);
    if constexpr(comparable<typename[:property_type_of(Property):]>
                 and requires { target == value; })
    {
      if(target == value)
      {
        return;
      }
    }
    pending_write<Super, Property> write{self};
    target = std::forward<T>(value);
    write.announce(self);
  }
}

/** @brief rejects a reset of something @p Super does not publish as resettable */
consteval bool check_resettable(meta::info Super, meta::info Property)
{
  check_declared(Super, Property);
  REFLEX_META_CHECK(is_resettable(Property),
                    "the property " + std::string{published_name_of(Property)}
                        + " has no resetter; annotate a member function with qt::resetter",
                    Property);
  return true;
}

/** @brief Runs the resetter of the property @p Property of @p Super, notifying a change. */
template <typename Super, meta::info Property> void reset_property(auto& self)
{
  [[maybe_unused]] static constexpr bool checked =
      check_resettable(^^Super, Property) and valid_properties<Super>;

  static constexpr auto function = accessor_for<^^resetter_t>(^^Super, Property);
  notify_after<Super, Property>(self,
                                [&] { qt::access<Super>::template call<function>(self); });
}
} // namespace detail
} // namespace reflex::qt
