#pragma once

#include <reflex/const_check.hpp>
#include <reflex/constant.hpp>
#include <reflex/meta.hpp>
#include <reflex/qt/detail/metatype.hpp>
#include <reflex/qt/detail/property.hpp>
#include <reflex/qt/detail/version.hpp>

#include <QtCore/qflags.h>
#include <QtCore/qobject.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace reflex::qt
{
template <typename Super, typename ParentT = QObject> class object;

struct invocable_t
{
};

/** @brief marks a member function as `Q_INVOKABLE`
 *
 * ```cpp
 * [[= reflex::qt::invocable]] int twice(int n) const { return 2 * n; }
 * ```
 */
inline constexpr invocable_t invocable{};

struct slot_t
{
};

/** @brief marks a member function as a slot
 *
 * ```cpp
 * [[= reflex::qt::slot]] void bump() { set(value, value + 1); }
 * ```
 */
inline constexpr slot_t slot{};

struct skip_t
{
};

/** @brief keeps a public nested enumeration, or a `QFlags` alias, away from Qt
 *
 * ```cpp
 * enum class [[= reflex::qt::skip]] cache_state { cold, warm };
 * ```
 */
inline constexpr skip_t skip{};

struct publish_t
{
};

/** @brief publishes what reflex.qt would otherwise leave out
 *
 * On a private or protected nested enumeration, or on a `QFlags` alias over
 * one, it adds the descriptor a public one gets unasked. On a struct that does
 * not name itself in a reflex.qt base it publishes the struct as a gadget, the
 * way `make_gadget` does for a type whose definition cannot be changed. The one
 * published class such a struct inherits publicly becomes its superclass for Qt.
 *
 * ```cpp
 * struct [[= reflex::qt::publish]] vec2 { [[= reflex::qt::prop{}]] int x = 0; };
 *
 * private:
 *   enum class [[= reflex::qt::publish]] mode { fast, slow };
 *   using modes [[= reflex::qt::publish]] = QFlags<mode>;
 * ```
 *
 * On a namespace it publishes the enumerations and the `QFlags` aliases that
 * the same file declares in it, and on one of these that one alone. `qt::qml`
 * names the namespace in QML.
 *
 * ```cpp
 * namespace [[= reflex::qt::publish, = reflex::qt::qml{.name = "Shop"}]] shop
 * {
 * enum class State { open, closed };
 * }
 * ```
 */
inline constexpr publish_t publish{};

/** @brief wraps a `signal` argument type that carries a default value
 *
 * Qt publishes one method table entry per default-argument arity, so the
 * metaobject needs the defaulted-argument count while it reflects over the
 * class, before any object exists. The defaults themselves are constructor
 * arguments and never appear in the member's type, so the count cannot be
 * inferred and the marker carries it.
 *
 * ```cpp
 * signal<int, reflex::qt::defaulted<int>> pair{this, 42};
 * ```
 */
template <typename T> struct defaulted
{
  using type = T;
};

namespace detail
{
template <typename Super> struct gadget_impl;
template <typename Super, typename ParentT> struct object_impl;
template <typename Tag, typename Super> struct meta_strings;

template <typename T> struct drop_default
{
  using type = T;
};

template <typename T> struct drop_default<defaulted<T>>
{
  using type = T;
};

template <typename T> using drop_default_t = typename drop_default<T>::type;

/** @brief the types a signal stores its defaults as, a reference as the value behind it */
consteval auto default_types_of(std::initializer_list<meta::info> args) -> std::vector<meta::info>
{
  std::vector<meta::info> types;
  for(auto a : args)
  {
    if(meta::is_template_instance_of(a, ^^defaulted))
    {
      types.push_back(dealias(meta::remove_cvref(template_arguments_of(a)[0])));
    }
  }
  return types;
}

/** @brief rejects a `defaulted<T>` signal argument that another argument follows
 *
 * The emitter fills the omitted arguments from the end, so a `defaulted<T>` that
 * is not trailing would take the value of a later argument. C++ forbids the same
 * shape on a function declaration.
 */
consteval bool check_trailing_defaults(std::initializer_list<meta::info> args)
{
  bool seen_default = false;
  for(auto a : args)
  {
    const bool is_default = meta::is_template_instance_of(a, ^^defaulted);
    REFLEX_META_CHECK(is_default or not seen_default,
                      "the signal argument " + std::string{display_string_of(a)}
                          + " follows a defaulted<> one; every defaulted<> argument of a signal "
                            "has to be trailing, the way a C++ default argument has to be",
                      a);
    seen_default = seen_default or is_default;
  }
  return true;
}

/** @brief a Qt signal, declared as a data member of @p ObjectT
 *
 * ```cpp
 * struct counter : reflex::qt::object<counter>
 * {
 *   signal<int, reflex::qt::defaulted<int>> changed{this, 0};
 * };
 * ```
 *
 * Calling the member emits: the missing trailing arguments are taken from the
 * defaults given at construction, and the whole list is handed to
 * `QMetaObject::activate` at the signal's own method index.
 */
template <typename ObjectT, typename... Args> class signal_decl
{
  consteval
  {
    check_trailing_defaults({^^Args...});
  }

public:
  using defaults_type = [:substitute(^^std::tuple, default_types_of({^^Args...})):];

  static constexpr std::size_t argument_count = sizeof...(Args);
  static constexpr std::size_t default_count  = std::tuple_size_v<defaults_type>;
  static constexpr std::size_t required_count = argument_count - default_count;

  /** @brief Deleted, since a signal emits through the object that owns it. */
  signal_decl() = delete("a signal is constructed with its owner: write signal<...> name{this}, "
                         "followed by one value per defaulted<> argument");

  template <typename... Defaults>
    requires(sizeof...(Defaults) == default_count)
  constexpr signal_decl(ObjectT* owner, Defaults... defaults) noexcept
      : owner_{owner}, defaults_{defaults...}
  {
  }

  signal_decl(signal_decl const&)            = delete("a copy of a signal would reach nobody");
  signal_decl& operator=(signal_decl const&) = delete("a copy of a signal would reach nobody");

  template <typename... CallArgs>
    requires(sizeof...(CallArgs) <= argument_count and sizeof...(CallArgs) >= required_count)
  void operator()(CallArgs&&... args)
  {
    emit_with(std::make_index_sequence<argument_count>(), std::forward<CallArgs>(args)...);
  }

private:
  template <typename Tag, typename Super> friend struct meta_strings;

  void fn(drop_default_t<Args>...)
  {
  }

  /** @brief The argument @p I, an omitted one as a copy of its default.
   *
   * A slot may delete the object holding this signal, and the default with it.
   */
  template <std::size_t I, typename... CallArgs>
  constexpr decltype(auto) argument_at(CallArgs&&... args) const
  {
    if constexpr(I < sizeof...(CallArgs))
    {
      return (args...[I]);
    }
    else
    {
      return auto(std::get<I - required_count>(defaults_));
    }
  }

  /** @brief Emits, each argument converted at the call as for a function.
   *
   * What a conversion makes for a reference parameter outlives the emission.
   */
  void emit_values(drop_default_t<Args>... values)
  {
    owner_->trigger(this, values...);
  }

  template <std::size_t... I, typename... CallArgs>
  void emit_with(std::index_sequence<I...>, CallArgs&&... args)
  {
    emit_values(argument_at<I>(std::forward<CallArgs>(args)...)...);
  }

  ObjectT*                            owner_ = nullptr;
  [[no_unique_address]] defaults_type defaults_;
};

/** @brief the function whose parameters spell @p R's published signature
 *
 * A slot or an invocable is already a function. A signal is a data member, and
 * its argument list lives in `signal_decl::fn`.
 */
consteval auto call_function_of(meta::info R) -> meta::info
{
  if(is_function(R))
  {
    return R;
  }
  return meta::member_named(meta::dealias(meta::remove_const(type_of(R))),
                            "fn",
                            meta::access_context::unchecked());
}

consteval auto call_return_type_of(meta::info R) -> meta::info
{
  return is_function(R) ? return_type_of(R) : ^^void;
}

/** @brief the enumeration whose enumerators the member type @p M publishes
 *
 * @p M itself for an enumeration, the argument for a `QFlags` alias over an
 * enumeration of the same class, `meta::null` for any other member. The
 * enumerators of a foreign enumeration belong to another metaobject.
 */
consteval auto enum_keys_of(meta::info M) -> meta::info
{
  if(not meta::is_type(M))
  {
    return meta::null;
  }
  if(not meta::is_type_alias(M))
  {
    return meta::is_enum_type(M) ? M : meta::null;
  }
  const auto target = meta::dealias(M);
  if(not meta::is_template_instance_of(target, ^^QFlags))
  {
    return meta::null;
  }
  const auto keys = meta::dealias(template_arguments_of(target)[0]);
  return meta::is_enum_type(keys) and parent_of(keys) == parent_of(M) ? keys : meta::null;
}

/** @brief whether @p M is an alias over a specialization of a template other than `QFlags`
 *
 * `annotations_of` on such an alias instantiates the specialization, which is
 * an error of its own when an argument is incomplete.
 */
consteval bool is_foreign_template_alias(meta::info M)
{
  if(not meta::is_type(M) or not meta::is_type_alias(M))
  {
    return false;
  }
  const auto target = meta::remove_cv(meta::remove_all_extents(meta::dealias(M)));
  return has_template_arguments(target) and not meta::is_template_instance_of(target, ^^QFlags);
}

/** @brief whether the member @p M of a class or of a published namespace gets a `QMetaEnum`
 *
 * One of a namespace, or a public one of a class, does unless it carries
 * `qt::skip`, a private or protected one only when it carries `qt::publish`, and
 * an unnamed one never, since Qt looks an enumeration up by name. A `QFlags`
 * alias answers for its own access and annotations rather than for those of its enumeration.
 *
 * @throws std::meta::exception when @p M carries both annotations, or carries
 *         `qt::publish` with nothing to publish. An alias over some other
 *         template is not looked at, see @ref is_foreign_template_alias.
 */
consteval bool is_published_enum(meta::info M)
{
  if(is_foreign_template_alias(M))
  {
    return false;
  }
  const auto keys    = enum_keys_of(M);
  const bool publish = meta::is_type(M) and meta::has_annotation(M, ^^qt::publish_t);
  if(keys == meta::null)
  {
    REFLEX_META_CHECK(not publish or not meta::is_type_alias(M),
                      std::string{display_string_of(parent_of(M))} + "::"
                          + std::string{identifier_of(M)}
                          + " carries qt::publish and is not a QFlags alias over an enumeration "
                            "of the same class; annotate the class that declares the enumeration "
                            "instead",
                      M);
    return false;
  }

  const bool skip = meta::has_annotation(M, ^^qt::skip_t);
  if(not has_identifier(M) or not has_identifier(keys))
  {
    REFLEX_META_CHECK(not publish,
                      "an unnamed enumeration of " + std::string{display_string_of(parent_of(M))}
                          + " carries qt::publish, and Qt looks an enumeration up by name; name "
                            "it, or drop the annotation",
                      M);
    return false;
  }
  REFLEX_META_CHECK(not publish or not skip,
                    std::string{display_string_of(parent_of(M))} + "::"
                        + std::string{identifier_of(M)}
                        + " carries both qt::skip and qt::publish; keep one",
                    M);
  return publish or (not skip and (is_public(M) or meta::is_namespace(parent_of(M))));
}

/** @brief whether @p T is a `gadget` or an `object` itself, not a class deriving one */
consteval bool is_reflex_base(meta::info T)
{
  return meta::is_template_instance_of(T, ^^qt::gadget)
      or meta::is_template_instance_of(T, ^^qt::object);
}

/** @brief the class to write where @p Base was given, `X` for a `gadget<X>` or an `object<X>` */
consteval auto extendable_class_of(meta::info Base) -> meta::info
{
  return is_reflex_base(Base) ? dealias(template_arguments_of(Base)[0]) : Base;
}

/** @brief rejects `qt::skip` and `qt::publish` on a data member or a member function */
consteval void check_enum_annotations_of(meta::info M)
{
  REFLEX_META_CHECK(not meta::has_annotation(M, ^^qt::skip_t)
                        and not meta::has_annotation(M, ^^qt::publish_t),
                    std::string{display_string_of(M)}
                        + " carries qt::skip or qt::publish, which decide on nested enumerations "
                          "and QFlags aliases; a member without a reflex.qt annotation is not "
                          "published, and prop, slot or invocable publishes it",
                    M);
}

consteval auto signal_default_count_of(meta::info R) -> std::size_t
{
  std::size_t count = 0;
  for(auto a : template_arguments_of(meta::dealias(meta::remove_const(type_of(R)))))
  {
    if(meta::is_template_instance_of(a, ^^defaulted))
    {
      ++count;
    }
  }
  return count;
}
}

/** @brief a `Q_CLASSINFO` entry, annotating the class itself */
struct classinfo
{
  constant_string key;
  constant_string value;
};

/** @brief a QML type version, the way `QML_ADDED_IN_VERSION` spells one
 *
 * moc writes the pair as the single integer `major * 256 + minor`, measured on
 * a real `QML_ADDED_IN_VERSION(2, 3)`, which lands in the document as `515`.
 * Major version `0` reads as "no version given", since a QML type registered
 * under a module major version of `0` does not exist.
 */
struct qml_version
{
  int major_version = 0;
  int minor_version = 0;

  /** @brief Whether a version was written at all. */
  constexpr bool given() const noexcept
  {
    return major_version > 0;
  }

  /** @brief The single integer moc writes for the version. */
  constexpr int encoded() const noexcept
  {
    return major_version * 256 + minor_version;
  }
};

namespace detail
{
/** @brief a flag of an annotation that knows whether it was written */
struct optional_flag
{
  bool given = false;
  bool value = false;

  constexpr optional_flag() = default;
  constexpr optional_flag(bool flag) : given{true}, value{flag}
  {}
};
}

/** @brief publishes the class to QML, as the `QML_*` macros do for a moc'ed one
 *
 * One aggregate rather than one annotation per macro, so the options compose:
 * a named uncreatable singleton is three fields, not a name nobody invented.
 *
 * ```cpp
 * struct [[= qt::qml{}]] counter : qt::object<counter> { };
 * struct [[= qt::qml{.singleton = true}]] settings : qt::object<settings> { };
 * struct [[= qt::qml{.name = "Gauge", .uncreatable = "ask Factory"}]] meter : qt::object<meter> { };
 * struct [[= qt::qml{.name = "span"}]] span : qt::gadget<span> { };
 * ```
 *
 * A gadget with a default constructor gets what `QML_STRUCTURED_VALUE` stands
 * for, unless @ref structured says no. A `qt::classinfo` with one of its keys
 * takes its place.
 *
 * Every field is a class info, which is all moc emits for a `QML_*` macro:
 * `QML.Element` carries @ref name, `QML.Singleton` carries @ref singleton, and
 * @ref uncreatable carries `QML.Creatable` = `false` plus
 * `QML.UncreatableReason`. `qt::classinfo` still reaches the same table, so a
 * macro Qt adds later needs no new field here.
 *
 * @ref singleton and @ref uncreatable also drive the `QQmlPrivate` traits
 * `qmlRegisterTypesAndRevisions` reads, which the `QML_SINGLETON` macro
 * supplies as a nested enumeration and a marker member function that a CRTP
 * base cannot inject. Include `reflex/qt/qml.hpp` in the header the QML
 * registration compiles against, or the class registers as an ordinary type.
 */
struct qml
{
  /** @brief `QML.Element`: the QML name, `auto` for the C++ one */
  constant_string name{"auto"};

  /** @brief `QML.Singleton`: one engine-owned instance instead of a type */
  bool singleton = false;

  /** @brief `QML.UncreatableReason`: why QML may not instantiate the type */
  constant_string uncreatable{""};

  /** @brief `QML.AddedInVersion`: the version introducing the type */
  qml_version added_in{};

  /** @brief `QML.RemovedInVersion`: the version retiring the type */
  qml_version removed_in{};

  /** @brief `QML.CreationMethod`: whether QML writes the gadget whole, as `{ x: 1, y: 2 }`
   *
   * On by default for a gadget with a default constructor. An object type has none of it.
   */
  detail::optional_flag structured{};
};

namespace detail
{
consteval bool is_timer_member(meta::info M);

/** @brief whether a metaobject describes @p T itself, written by reflex.qt or by moc */
consteval bool has_own_metaobject(meta::info T)
{
  return names_itself(T)
      or (not is_reflex_base(T)
          and meta::member_named(T, "staticMetaObject", meta::access_context::unchecked())
                  != meta::null);
}

/** @brief whether @p M is a signal or a timer, which only a `QObject` can carry */
consteval bool is_object_member(meta::info M)
{
  return meta::is_nonstatic_data_member(M) and (is_signal(M) or is_timer_member(M));
}

/** @brief the first thing @p T itself, bases left out, declares that only a metaobject carries
 *
 * A property, a method, a signal, a timer, an enumeration carrying
 * `qt::publish`, or @p T for an annotation on the class. A public enumeration
 * needs no annotation, so one without says nothing about Qt.
 *
 * @return `meta::null` when @p T declares no such thing
 */
consteval auto first_declaration_of(meta::info T) -> meta::info
{
  if(const auto list = properties_of(T); list.count > 0)
  {
    return *list.first;
  }
  if(meta::has_annotation(T, ^^qt::classinfo) or meta::has_annotation(T, ^^qt::qml))
  {
    return T;
  }
  for(auto m : meta::members_of(T, meta::access_context::unchecked()))
  {
    const bool is_enum = not is_foreign_template_alias(m) and enum_keys_of(m) != meta::null;
    const bool counts =
        meta::is_function(m)
            ? meta::has_annotation(m, ^^qt::slot_t) or meta::has_annotation(m, ^^qt::invocable_t)
        : is_enum ? meta::has_annotation(m, ^^qt::publish_t)
                  : is_object_member(m);
    if(counts)
    {
      return m;
    }
  }
  return meta::null;
}

/** @brief whether @p T itself, bases left out, declares something only a metaobject carries */
consteval bool declares_for_qt(meta::info T)
{
  return first_declaration_of(T) != meta::null;
}

/** @brief the nearest classes under @p T with a metaobject of their own, each once
 *
 * A `gadget<other>` that no `other` derives is one of them, and nothing can
 * extend it.
 *
 * @param ctx decides whether a private or protected base is looked at
 */
consteval auto published_bases_of(meta::info T, meta::access_context ctx)
    -> std::vector<meta::info>
{
  std::vector<meta::info> found;
  const auto collect = [&found, ctx, T = dealias(T)](this auto const& self, meta::info from) -> void
  {
    for(auto b : bases_of(from, ctx))
    {
      const auto base = dealias(type_of(b));
      const bool ends = is_reflex_base(base) ? extendable_class_of(base) != T
                                             : has_own_metaobject(base);
      if(not ends)
      {
        self(base);
      }
      else if(not std::ranges::contains(found, base))
      {
        found.push_back(base);
      }
    }
  };
  collect(T);
  return found;
}

/** @brief @p T or a public base whose declarations no metaobject carries, `meta::null` with none */
consteval auto unpublished_declarer_of(meta::info T) -> meta::info
{
  if(is_reflex_base(T) or has_own_metaobject(T))
  {
    return meta::null;
  }
  if(declares_for_qt(T))
  {
    return T;
  }
  for(auto b : bases_of(T, meta::access_context::unprivileged()))
  {
    if(const auto found = unpublished_declarer_of(dealias(type_of(b))); found != meta::null)
    {
      return found;
    }
  }
  return meta::null;
}

/** @brief the class whose metaobject stands for @p Base when a class extends it
 *
 * @p Base itself, or the one published class it inherits publicly when nothing
 * in between declares anything for Qt. moc links the same one. `meta::null` when
 * there is no such class.
 */
consteval auto metaobject_owner_of(meta::info Base) -> meta::info
{
  if(is_reflex_base(Base))
  {
    return meta::null;
  }
  if(has_own_metaobject(Base))
  {
    return Base;
  }
  const auto bases = published_bases_of(Base, meta::access_context::unprivileged());
  return bases.size() == 1 and not is_reflex_base(bases.front())
             and unpublished_declarer_of(Base) == meta::null
           ? bases.front()
           : meta::null;
}

/** @brief the class whose metaobject is the superclass of @p Super's, `meta::null` with none
 *
 * A gadget names it as its second argument. A published struct has the one
 * published class it inherits publicly, @ref check_adoptable refuses a second.
 */
consteval auto linked_base_of(meta::info Super) -> meta::info
{
  if(const auto base = gadget_base_of(Super); base != meta::null)
  {
    return metaobject_owner_of(base);
  }
  if(derives_own_gadget(Super) or not is_adopted(Super))
  {
    return meta::null;
  }
  const auto bases = published_bases_of(Super, meta::access_context::unprivileged());
  return bases.empty() ? meta::null : bases.front();
}

/** @brief the direct base @p Super reaches @ref linked_base_of through, as written */
consteval auto extended_base_of(meta::info Super) -> meta::info
{
  if(const auto base = gadget_base_of(Super); base != meta::null)
  {
    return base;
  }
  const auto owner = linked_base_of(Super);
  if(owner != meta::null)
  {
    for(auto b : bases_of(Super, meta::access_context::unprivileged()))
    {
      const auto base = dealias(type_of(b));
      if(base == owner or meta::is_base_of_type(owner, base))
      {
        return base;
      }
    }
  }
  return meta::null;
}

/** @brief the direct base of @p T that is @p Target or leads to it */
consteval auto direct_base_to(meta::info T, meta::info Target, meta::access_context ctx) -> meta::info
{
  for(auto b : bases_of(T, ctx))
  {
    const auto base = dealias(type_of(b));
    if(base == Target or (not is_reflex_base(base) and meta::is_base_of_type(Target, base)))
    {
      return base;
    }
  }
  return Target;
}

/** @brief what to write for @p T to get a metaobject, as the end of a message */
consteval auto publishing_advice(meta::info T) -> std::string
{
  constexpr auto    ctx = meta::access_context::unchecked();
  const std::string name{display_string_of(T)};
  const auto        bases = published_bases_of(T, ctx);
  if(bases.size() > 1)
  {
    return name + " inherits both " + std::string{display_string_of(extendable_class_of(bases[0]))}
         + " and " + std::string{display_string_of(extendable_class_of(bases[1]))}
         + ", and a metaobject has one superclass; keep one of them";
  }
  std::string advice;
  if(std::ranges::any_of(meta::nonstatic_data_members_of(T, ctx), is_object_member))
  {
    advice = "drop its signals and timers, which a gadget cannot hold, then ";
  }
  advice += "derive " + name + " from reflex::qt::gadget<" + name;
  if(not bases.empty())
  {
    advice += ", ";
    advice += display_string_of(extendable_class_of(direct_base_to(T, bases.front(), ctx)));
  }
  return advice + ">, annotate it with qt::publish, or mark it with make_gadget right under its "
                  "definition";
}

/** @brief what to write when @p T inherits @p lost, which no metaobject describes
 *
 * @param base the direct base @p T reaches @p lost through
 */
consteval auto lost_base_advice(meta::info T, meta::info base, meta::info lost) -> std::string
{
  const std::string name{display_string_of(T)};
  const auto        own       = own_gadget_of(T);
  const auto        published = published_bases_of(T, meta::access_context::unprivileged());
  if(own != meta::null and meta::is_base_of_type(own, lost))
  {
    return "move its declarations to " + name;
  }
  if(not published.empty() and not meta::is_base_of_type(published.front(), lost))
  {
    return name + " extends " + std::string{display_string_of(published.front())}
         + " already, so drop the declarations or inherit " + std::string{display_string_of(lost)}
         + " privately";
  }
  return publishing_advice(lost)
       + (own == meta::null or gadget_base_of(T) != meta::null
              ? std::string{}
              : "; and derive reflex::qt::gadget<" + name + ", "
                    + std::string{display_string_of(base)} + ">");
}

/** @brief @p Super's `qml` annotation, or the default one when it carries none */
consteval auto qml_spec_of(meta::info Super) -> qml
{
  for(auto a : meta::annotations_of_with(Super, ^^qt::qml))
  {
    return extract<qt::qml>(constant_of(a));
  }
  return qml{};
}

/** @brief the class @p T derives publicly, or @p T, whose declarations no metaobject carries
 *
 * Such a class inherits a metaobject without having its own, so it looks
 * published and is not. Only the path to the metaobject counts: a struct beside
 * an object stays in C++ and is no mistake.
 *
 * @return `meta::null` when nothing is lost
 */
consteval auto unnamed_declarer_of(meta::info T) -> meta::info
{
  constexpr auto unchecked = meta::access_context::unchecked();
  constexpr auto ctx       = meta::access_context::unprivileged();
  const bool     is_object = meta::is_subclass_of(T, ^^QObject, unchecked);
  const auto     loses     = [ctx](meta::info R)
  { return declares_for_qt(R) and not published_bases_of(R, ctx).empty(); };

  const auto walk = [&, T = dealias(T)](this auto const& self, meta::info from) -> meta::info
  {
    for(auto b : bases_of(from, ctx))
    {
      const auto base    = dealias(type_of(b));
      const bool carries = not is_object or meta::is_subclass_of(base, ^^QObject, unchecked);
      const bool ends    = is_reflex_base(base) ? extendable_class_of(base) != T
                                                : has_own_metaobject(base);
      if(not carries or ends)
      {
        continue;
      }
      if(not is_reflex_base(base) and loses(base))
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
  return not is_reflex_base(T) and not has_own_metaobject(T) and loses(T) ? T : walk(T);
}

/** @brief rejects what @ref unnamed_declarer_of finds in @p T, with the base to write */
consteval bool check_own_name(meta::info T)
{
  const auto lost = unnamed_declarer_of(T);
  if(lost == meta::null)
  {
    return true;
  }
  constexpr auto    ctx = meta::access_context::unprivileged();
  const std::string name{display_string_of(lost)};

  const auto  first = first_declaration_of(lost);
  std::string declared;
  if(first == lost)
  {
    declared = meta::has_annotation(lost, ^^qt::qml) ? "a qt::qml annotation" : "a qt::classinfo";
  }
  else
  {
    declared = (meta::is_type(first)       ? "the enumeration "
                : meta::has_annotation(first, ^^qt::prop) ? "the property "
                : meta::is_function(first) ? "the method "
                : is_signal(first)         ? "the signal "
                : is_timer_member(first)   ? "the timer "
                                           : "the property ")
             + std::string{identifier_of(first)};
  }

  const auto derives_qobject = [](meta::info R)
  { return R == ^^QObject or meta::is_subclass_of(R, ^^QObject, meta::access_context::unchecked()); };

  const auto bases     = published_bases_of(lost, ctx);
  const bool is_object = derives_qobject(lost);
  const auto published = is_object ? *std::ranges::find_if(bases, derives_qobject) : bases.front();
  const auto named     = extendable_class_of(published);

  std::string advice;
  if(is_reflex_base(published) and meta::is_complete_type(named)
     and meta::is_base_of_type(lost, named))
  {
    advice = "move it to " + std::string{display_string_of(named)};
  }
  else
  {
    const auto base = extendable_class_of(direct_base_to(lost, published, ctx));
    advice = std::string{"derive reflex::qt::"} + (is_object ? "object<" : "gadget<") + name + ", "
           + std::string{display_string_of(base)} + ">";
    if(not is_object and bases.size() > 1)
    {
      advice += ", and drop " + std::string{display_string_of(extendable_class_of(bases[1]))}
              + ", since a metaobject has one superclass";
    }
  }
  REFLEX_META_ERROR(name + " declares " + declared + " and Qt will not see it; " + advice, lost);
}

/** @brief whether Qt sees all @p T declares, checked once per type and an error when not */
template <typename T>
constexpr bool declarations_seen =
    not meta::is_class_type(^^T) or not meta::is_complete_type(^^T)
    or has_own_metaobject(dealias(meta::remove_cv(^^T)))
    or check_own_name(dealias(meta::remove_cv(^^T)));

/** @brief whether @p T, or the class it points to, declares something Qt will not see
 *
 * Qt asks this about every type it boxes. A class with no public base has nothing
 * to lose, and asking further would cost time and settle `adopted` for a type
 * `make_gadget` may still mark.
 */
template <typename T>
constexpr bool loses_declarations = [] consteval
{
  const auto R = dealias(meta::remove_cv(meta::remove_pointer(^^T)));
  return meta::is_class_type(R) and meta::is_complete_type(R)
     and not bases_of(R, meta::access_context::unprivileged()).empty() and not has_own_metaobject(R)
     and unnamed_declarer_of(R) != meta::null;
}();

/** @brief rejects a public base of @p T that Qt would lose without a word
 *
 * A metaobject links one superclass, so a second published class is lost, and
 * so is what an unpublished one declares for Qt. One rule serves a gadget and a
 * published struct. An `object` keeps such a base for C++ alone and is not
 * checked.
 */
consteval void check_public_bases(meta::info T)
{
  constexpr auto    ctx = meta::access_context::unprivileged();
  const std::string name{display_string_of(T)};
  const auto        published = published_bases_of(T, ctx);
  for(auto base : published)
  {
    const std::string base_name{display_string_of(extendable_class_of(base))};
    REFLEX_META_CHECK(not is_reflex_base(base),
                      name + " derives reflex::qt::gadget<" + base_name
                          + ">, which holds no member of " + base_name + "; derive " + base_name
                          + " instead",
                      T);
  }
  const auto own = own_gadget_of(T);
  for(auto base : published)
  {
    REFLEX_META_CHECK(own == meta::null
                          or (not meta::is_subclass_of(base, ^^QObject, ctx) and base != ^^QObject),
                      name + " is a gadget and derives the QObject class "
                          + std::string{display_string_of(base)} + "; derive reflex::qt::object<"
                          + name
                          + (base == ^^QObject ? std::string{}
                                               : ", " + std::string{display_string_of(base)})
                          + "> instead of both",
                      T);
  }
  if(published.size() > 1)
  {
    const auto linked = own == meta::null ? own : linked_base_of(T);
    const bool clash  = own != meta::null
                   and std::ranges::any_of(published,
                                           [linked](meta::info base)
                                           {
                                             return base != linked
                                                and meta::member_named(
                                                        base,
                                                        "staticMetaObject",
                                                        meta::access_context::unchecked(),
                                                        true)
                                                        != meta::null;
                                           });
    REFLEX_META_ERROR(name + " inherits both " + std::string{display_string_of(published[0])}
                          + " and " + std::string{display_string_of(published[1])}
                          + ", and only one published base can be linked; keep one of them, or "
                          + (clash ? "hold the other in a member" : "inherit one privately"),
                      T);
  }

  if(own != meta::null and gadget_base_of(T) == meta::null and not published.empty())
  {
    const auto direct = direct_base_to(T, published.front(), ctx);
    REFLEX_META_ERROR(name + " inherits the published class "
                          + std::string{display_string_of(published.front())}
                          + " beside its gadget, and Qt would not see it; derive "
                            "reflex::qt::gadget<"
                          + name + ", " + std::string{display_string_of(direct)} + "> instead",
                      T);
  }

  for(auto b : bases_of(T, ctx))
  {
    const auto base = dealias(type_of(b));
    const auto lost = unpublished_declarer_of(base);
    REFLEX_META_CHECK(lost == meta::null,
                      name + " inherits " + std::string{display_string_of(lost)}
                          + ", which declares something for Qt and is not published; "
                          + lost_base_advice(T, base, lost) + "; or drop its declarations",
                      T);
  }
}

/** @brief rejects publishing the class @p T as a gadget when a base rules it out
 *
 * A class naming itself in `qt::gadget` or `qt::object` is published already. A
 * published struct extends one published class it inherits publicly, and a
 * private or protected base stays out of it. The message gives what to write
 * instead.
 *
 * @param by what asks for the publication, as the message names it
 */
consteval void check_adoptable(meta::info T, std::string const& by)
{
  constexpr auto    ctx = meta::access_context::unchecked();
  const std::string name{display_string_of(T)};

  REFLEX_META_CHECK(not derives_own_gadget(T),
                    name + " derives reflex::qt::gadget or reflex::qt::object and is published "
                        + "already; drop " + by,
                    T);
  for(auto b : bases_of(T, ctx))
  {
    const auto        base = dealias(type_of(b));
    const std::string base_name{display_string_of(extendable_class_of(base))};
    REFLEX_META_CHECK(not meta::is_subclass_of(base, ^^QObject, ctx) and base != ^^QObject,
                      name + " derives the QObject class " + base_name + ", which " + by
                          + " cannot publish it over; derive reflex::qt::object<" + name + ", "
                          + base_name + "> instead",
                      T);
  }

  check_public_bases(T);
}

/** @brief rejects `qt::publish` on the class @p Super when a base rules it out */
consteval bool validate_publish(meta::info Super)
{
  if(meta::has_annotation(Super, ^^qt::publish_t))
  {
    check_adoptable(Super, "qt::publish");
  }
  return true;
}

/** @brief whether QML sees @p Super as a value type and not as an object */
consteval bool is_value_type(meta::info Super)
{
  return not meta::is_subclass_of(Super, ^^QObject, meta::access_context::unchecked())
     and Super != ^^QObject;
}

/** @brief whether QML may write the published gadget @p Super whole */
consteval bool is_structured(meta::info Super, qml const& spec)
{
  return is_value_type(Super) and not spec.singleton and (*spec.uncreatable).empty()
     and (not spec.structured.given or spec.structured.value)
     and meta::is_default_constructible_type(Super);
}

/** @brief the value @p Super gives the class info @p key by hand, which may be empty */
consteval auto class_info_by_hand(meta::info Super, std::string_view key)
    -> std::optional<std::string_view>
{
  for(auto a : meta::annotations_of_with(Super, ^^qt::classinfo))
  {
    const auto entry = extract<qt::classinfo>(constant_of(a));
    if(*entry.key == key)
    {
      return std::define_static_string(*entry.value);
    }
  }
  return std::nullopt;
}

/** @brief rejects a `qml` annotation that cannot be honoured */
consteval bool validate_qml(meta::info Super)
{
  std::size_t count = 0;
  for(auto a : meta::annotations_of_with(Super, ^^qt::qml))
  {
    ++count;
    const auto spec = extract<qt::qml>(constant_of(a));
    REFLEX_META_CHECK(not(*spec.name).empty(),
                      class_name_of(Super)
                          + " carries an empty qml{} name; drop .name to publish it as "
                            "auto",
                      Super);
    if(spec.structured.given and spec.structured.value)
    {
      const std::string named = class_name_of(Super) + " is declared .structured = true, and ";
      REFLEX_META_CHECK(is_value_type(Super),
                        named + "is an object, which QML creates as an element; drop the flag",
                        Super);
      REFLEX_META_CHECK((*spec.uncreatable).empty(),
                        named + ".uncreatable; drop one of the two",
                        Super);
      REFLEX_META_CHECK(not spec.singleton,
                        named + ".singleton, which the engine creates; drop one of the two",
                        Super);
      REFLEX_META_CHECK(meta::is_default_constructible_type(Super),
                        named + "has no default constructor to start from; add one, or drop the flag",
                        Super);
    }
  }
  REFLEX_META_CHECK(count <= 1,
                    class_name_of(Super)
                        + " carries more than one qml{} annotation; keep one",
                    Super);
  return true;
}

/** @brief the class infos moc emits for the `QML_*` macros @p Super's `qml` stands for
 *
 * Every string here was measured by running moc on a class carrying the
 * corresponding macro, not read off the macro definitions.
 */
consteval auto qml_class_infos_of(meta::info Super) -> std::vector<std::string>
{
  std::vector<std::string> list;
  if(not meta::has_annotation(Super, ^^qt::qml))
  {
    return list;
  }
  validate_qml(Super);

  const auto spec = qml_spec_of(Super);
  auto       push = [&list](std::string key, std::string value)
  {
    list.push_back(std::move(key));
    list.push_back(std::move(value));
  };

  push("QML.Element", std::string{*spec.name});
  if(spec.singleton)
  {
    push("QML.Singleton", "true");
  }
  if(not(*spec.uncreatable).empty())
  {
    push("QML.Creatable", "false");
    push("QML.UncreatableReason", std::string{*spec.uncreatable});
  }
  if(is_structured(Super, spec))
  {
    const auto creatable = class_info_by_hand(Super, "QML.Creatable");
    if(not creatable)
    {
      push("QML.Creatable", "true");
    }
    if(creatable.value_or("true") == "true"
       and not class_info_by_hand(Super, "QML.CreationMethod"))
    {
      push("QML.CreationMethod", "structured");
    }
  }
  if(spec.added_in.given())
  {
    push("QML.AddedInVersion", std::to_string(spec.added_in.encoded()));
  }
  if(spec.removed_in.given())
  {
    push("QML.RemovedInVersion", std::to_string(spec.removed_in.encoded()));
  }
  return list;
}
}
}
