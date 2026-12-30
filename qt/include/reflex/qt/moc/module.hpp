#pragma once

#include <reflex/const_check.hpp>
#include <reflex/meta.hpp>
#include <reflex/qt/access.hpp>
#include <reflex/qt/detail/annotations.hpp>
#include <reflex/qt/detail/timer.hpp>
#include <reflex/qt/gadget.hpp>

#include <algorithm>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reflex::qt::moc
{
namespace detail
{
/** @brief whether @p R names a complete class reflex.qt publishes to Qt
 *
 * `object<Super, ParentT>` derives `gadget<Super>`, so one test admits both,
 * and a struct adopted by `qt::publish` or `make_gadget` carries no base at all.
 */
consteval bool is_exposable(meta::info R)
{
  return meta::is_type(R) and not meta::is_type_alias(R) and meta::is_class_type(R)
     and meta::is_complete_type(R)
     and (meta::is_subclass_of(R, ^^qt::gadget, meta::access_context::unchecked())
          or qt::is_adopted(R));
}

/** @brief whether @p M is a member reflex.qt publishes to Qt
 *
 * The kinds `meta_strings` collects: annotated member functions, properties,
 * signal and timer data members, and the enumerations and `QFlags` aliases
 * `is_published_enum` admits. Anything here has to be spliceable, which is what
 * @ref check_exposable turns into a diagnostic.
 */
consteval bool is_published(meta::info M)
{
  if(meta::is_type(M))
  {
    return qt::detail::is_published_enum(M);
  }
  if(meta::is_function(M))
  {
    return meta::has_annotation(M, ^^qt::slot_t) or meta::has_annotation(M, ^^qt::invocable_t)
        or not meta::annotations_of_with(M, ^^qt::getter_t).empty()
        or not meta::annotations_of_with(M, ^^qt::setter_t).empty()
        or not meta::annotations_of_with(M, ^^qt::resetter_t).empty()
        or not meta::annotations_of_with(M, ^^qt::listener_t).empty();
  }
  if(meta::is_nonstatic_data_member(M))
  {
    const auto T = meta::dealias(meta::remove_const(type_of(M)));
    return meta::has_annotation(M, ^^qt::prop)
        or meta::is_template_instance_of(T, ^^qt::detail::signal_decl)
        or meta::is_template_instance_of(T, ^^qt::timer);
  }
  return false;
}

/** @brief every reflex.qt class declared directly in the namespace @p Ns
 *
 * Declaration order, and no recursion: a nested namespace is exposed by naming
 * it, since one is as often an implementation detail as a published group.
 */
consteval auto exposable_types_in(meta::info Ns) -> std::vector<meta::info>
{
  std::vector<meta::info> found;
  for(auto m : meta::members_of(Ns, meta::access_context::unchecked()))
  {
    if(is_exposable(m))
    {
      found.push_back(m);
    }
  }
  return found;
}

/** @brief the published base of @p T that is a specialization of a template, `meta::null` with none
 *
 * No namespace holds one, so `expose<^^ns>` cannot find it. Any other base has
 * a module that names it, which may be another one.
 */
consteval auto specialized_base_of(meta::info T) -> meta::info
{
  if(not is_exposable(T))
  {
    return meta::null;
  }
  const auto own  = qt::detail::own_base_of(T, ^^qt::object);
  const auto base = own == meta::null
                      ? qt::detail::linked_base_of(T)
                      : qt::detail::metaobject_owner_of(dealias(template_arguments_of(own)[1]));
  return base != meta::null and has_template_arguments(base) and is_exposable(base) ? base
                                                                                    : meta::null;
}

/** @brief Rejects a type the metatypes file cannot describe faithfully.
 *
 * @throws std::meta::exception when @p T is not a reflex.qt class, or when one
 *         of its published members cannot be spliced through
 *         `reflex::qt::access<T>`. The second case is an error rather than a
 *         silent omission: a metatypes file describing fewer members than the
 *         `QMetaObject` in the same binary is worse than no file at all.
 */
template <typename T> consteval void check_exposable()
{
  REFLEX_META_CHECK(is_exposable(^^T),
                    std::string{display_string_of(^^T)}
                        + " is not a reflex.qt class; a metatypes entry needs a type deriving "
                          "reflex::qt::gadget<T> or reflex::qt::object<T>, or one published with "
                          "reflex::qt::publish or reflex::qt::make_gadget",
                    ^^T);
  qt::detail::check_own_name(^^T);

  for(auto m : meta::members_of(^^T, meta::access_context::unchecked()))
  {
    if(is_published(m))
    {
      qt::access<T>::require_reachable(m);
    }
  }
}

/** @brief the declarations whose files hold what the exposed type @p T describes */
consteval auto declarations_of(meta::info T) -> std::vector<meta::info>
{
  if(not qt::detail::is_enum_scope(T))
  {
    return {T};
  }
  std::vector<meta::info> list;
  for(auto e : template_arguments_of(T) | std::views::drop(1))
  {
    list.push_back(qt::detail::enum_declaration_of(e));
  }
  return list;
}
} // namespace detail

/** @brief the type list being built, as the body of a REFLEX_QT_MODULE sees it */
struct module_
{
  std::vector<meta::info> types;
  std::vector<meta::info> namespaces;

  /** @brief publish the reflex.qt class @p T, after the bases of it that are specializations */
  template <typename T> consteval void expose()
  {
    detail::check_exposable<T>();
    if(not std::ranges::contains(types, ^^T))
    {
      if constexpr(constexpr auto base = detail::specialized_base_of(^^T); base != meta::null)
      {
        expose<typename[:base:]>();
      }
      types.push_back(^^T);
    }
  }

  /** @brief publish every reflex.qt class declared directly in @p Ns
   *
   * The enumerations a namespace publishes come with it. @p Ns may also be a
   * reflection of a class, which publishes that one class.
   */
  template <meta::info Ns> consteval void expose()
  {
    if constexpr(meta::is_namespace(Ns))
    {
      static constexpr auto found = std::define_static_array(detail::exposable_types_in(Ns));
      template for(constexpr auto t : found)
      {
        expose<typename[:t:]>();
      }
      constexpr auto space = meta::dealias(Ns);
      if(std::ranges::contains(namespaces, space))
      {
        return;
      }
      namespaces.push_back(space);
      if(const auto scope = qt::detail::namespace_scope_of(space); scope != meta::null)
      {
        types.push_back(scope);
      }
    }
    else
    {
      expose<typename[:Ns:]>();
    }
  }
};

namespace detail
{
struct exposure
{
  std::span<const meta::info> types;
  std::span<const meta::info> namespaces;
};

/** @brief what the body of @p Module exposes, which runs once for both lists */
template <typename Module>
constexpr exposure exposed_by = [] consteval
{
  const auto built = Module::exposed();
  return exposure{std::define_static_array(built.types), std::define_static_array(built.namespaces)};
}();
} // namespace detail

/** @brief the classes and the namespaces @p Module exposes, in the order its body named them */
template <typename Module>
constexpr auto exposed_types = detail::exposed_by<Module>.types;

/** @brief the namespaces whose content @p Module exposes */
template <typename Module>
constexpr auto exposed_namespaces = detail::exposed_by<Module>.namespaces;
} // namespace reflex::qt::moc

/** @brief declare the set of reflex.qt classes a metatypes file describes
 *
 * @code
 * REFLEX_QT_MODULE(app_types, m)
 * {
 *   m.expose<^^app::controllers>();
 *   m.expose<app::settings>();
 * }
 * @endcode
 *
 * `name` becomes a type, and `reflex::qt::moc::write_metatypes<name>(path)`
 * writes the file `qmltyperegistrar` consumes. The body is a consteval
 * function, so the list is a compile-time one: there is no registry, nothing
 * runs before `main`, and a class is described because a module body named it.
 */
#define REFLEX_QT_MODULE(name, m) REFLEX_QT_MODULE_IMPL(name, m)

#define REFLEX_QT_MODULE_IMPL(name, m)                                                             \
  static consteval void reflex_qt_body_##name(::reflex::qt::moc::module_&);                               \
  struct name                                                                                      \
  {                                                                                                \
    static constexpr ::std::string_view module_name = #name;                                       \
    static consteval auto exposed()->::reflex::qt::moc::module_                                    \
    {                                                                                              \
      ::reflex::qt::moc::module_ builder;                                                           \
      reflex_qt_body_##name(builder);                                                              \
      return builder;                                                                              \
    }                                                                                              \
  };                                                                                               \
  static consteval void reflex_qt_body_##name(::reflex::qt::moc::module_& m)
