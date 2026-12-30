#pragma once

#include <reflex/const_check.hpp>
#include <reflex/constant.hpp>
#include <reflex/meta.hpp>
#include <reflex/qt/detail/annotations.hpp>
#include <reflex/qt/detail/metatype.hpp>

#include <QtCore/qmetaobject.h>
#include <QtCore/qmetatype.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace reflex::qt::detail
{
/** @brief whether `qt::publish` stands on @p Member of a namespace, or on its block in that file
 *
 * Only that file counts, and for a `QFlags` alias only that of its enumeration.
 * Every translation unit that sees the enumeration has read it, so all of them
 * give the same answer, whatever else they include.
 */
consteval bool in_published_namespace(meta::info Member)
{
  const auto scope = parent_of(Member);
  if(not meta::is_namespace(scope) or not has_identifier(scope))
  {
    return false;
  }
  if(const auto keys = enum_keys_of(Member);
     keys == meta::null or not declared_together(Member, keys))
  {
    return false;
  }
  return meta::has_annotation(Member, ^^qt::publish_t)
      or std::ranges::any_of(
             meta::annotations_of_with(scope, ^^qt::publish_t),
             [Member](meta::info a) { return declared_together(Member, a); });
}

/** @brief the declaration that names @p T, an enumeration itself or the alias of a `QFlags` */
consteval auto enum_declaration_of(meta::info T) -> meta::info
{
  return meta::is_enum_type(T) ? meta::dealias(T) : flags_alias_of(meta::dealias(T));
}

/** @brief rejects the published enumeration or alias @p Declared without the enumerators */
consteval bool check_defined(meta::info Declared)
{
  REFLEX_META_CHECK(
      meta::is_enumerable_type(enum_keys_of(Declared)),
      qualified_name_of(Declared)
          + " is published and only declared here; include its definition",
      Declared);
  return true;
}

/** @brief whether the namespace of the enumeration or the `QFlags` @p T publishes it
 *
 * @throws std::meta::exception when it does and only a declaration without the
 *         enumerators is in sight
 */
consteval bool is_namespace_enum(meta::info T)
{
  if(not is_enum_or_flags(T))
  {
    return false;
  }
  const auto declared = enum_declaration_of(T);
  if(declared
     == meta::null
     or not in_published_namespace(declared)
     or not is_published_enum(declared))
  {
    return false;
  }
  return check_defined(declared);
}

/** @brief whether a reflex.qt class publishes the enumeration or the `QFlags` @p T
 *
 * `make_gadget` does not count, since it may stand in a file that not every
 * translation unit sees. A class that is not complete yet publishes nothing.
 *
 * @throws std::meta::exception as @ref is_namespace_enum does
 */
consteval bool is_class_enum(meta::info T)
{
  const auto declared = is_enum_or_flags(T) ? enum_declaration_of(T) : meta::null;
  if(declared == meta::null or not meta::is_type(parent_of(declared)))
  {
    return false;
  }
  const auto holder = dealias(parent_of(declared));
  return meta::is_complete_type(holder)
     and (derives_own_gadget(holder) or meta::has_annotation(holder, ^^qt::publish_t))
     and is_published_enum(declared) and check_defined(declared);
}

/** @brief class infos as keys and values in turn */
template <constant_string... Strings> struct class_info_list
{};

/** @brief a metaobject for the enumerations @p Enums of one namespace or one class
 *
 * It names every enumeration it holds, so two translation units that see
 * different ones of the namespace use two specializations. A single metaobject
 * for the namespace would differ between them and break the one definition rule.
 */
template <typename ClassInfos, typename... Enums> struct enum_scope;

consteval bool is_enum_scope(meta::info T)
{
  return meta::is_template_instance_of(T, ^^enum_scope);
}

/** @brief the namespace or the class the @ref enum_scope @p Scope stands for */
consteval auto scope_of(meta::info Scope) -> meta::info
{
  return parent_of(enum_declaration_of(template_arguments_of(Scope)[1]));
}

/** @brief the class infos the annotations of the namespace @p Ns stand for, keys and values in turn
 *
 * @throws std::meta::exception when two blocks of @p Ns disagree, or when a
 *         `qt::qml` asks for something a namespace cannot have.
 */
consteval auto namespace_class_infos_of(meta::info Ns) -> std::vector<std::string>
{
  const std::string        name{display_string_of(Ns)};
  std::vector<std::string> list;
  auto                     push = [&](std::string const& key, std::string const& value) {
    for(std::size_t i = 0; i < list.size(); i += 2)
    {
      if(list[i] == key)
      {
        REFLEX_META_CHECK(
            list[i + 1] == value,
            "the namespace "
                + name
                + " gives "
                + key
                + " as "
                + list[i + 1]
                + " and as "
                + value
                + " in two blocks; keep one",
            Ns);
        return;
      }
    }
    list.push_back(key);
    list.push_back(value);
  };

  for(auto a : meta::annotations_of_with(Ns, ^^qt::qml))
  {
    const auto spec = extract<qt::qml>(constant_of(a));
    REFLEX_META_CHECK(
        not spec.singleton and (*spec.uncreatable).empty() and not spec.structured.given,
        "the namespace "
            + name
            + " carries .singleton, .uncreatable or .structured, and QML creates "
              "nothing from a namespace; drop it",
        Ns);
    const std::string element =
        *spec.name == "auto" ? std::string{identifier_of(Ns)} : std::string{*spec.name};
    REFLEX_META_CHECK(
        not element.empty() and element.front() >= 'A' and element.front() <= 'Z',
        "the namespace "
            + name
            + " is named \""
            + element
            + "\" in QML, where the name has to start with an uppercase letter; give "
              "it one with qml{.name = ...}",
        Ns);
    push("QML.Element", element);
    for(auto const& [key, version] : {
            std::pair{"QML.AddedInVersion",   spec.added_in  },
            std::pair{"QML.RemovedInVersion", spec.removed_in}
    })
    {
      if(version.given())
      {
        push(key, std::to_string(version.encoded()));
      }
    }
  }
  for(auto a : meta::annotations_of_with(Ns, ^^qt::classinfo))
  {
    const auto entry = extract<qt::classinfo>(constant_of(a));
    push(std::string{*entry.key}, std::string{*entry.value});
  }
  return list;
}

/** @brief the @ref enum_scope of every enumeration the namespace @p Ns publishes
 *
 * @return `meta::null` when it publishes none and is not named in QML
 * @throws std::meta::exception when an annotation of @p Ns cannot be honoured
 */
consteval auto namespace_scope_of(meta::info Ns) -> meta::info
{
  const std::string       name{display_string_of(Ns)};
  std::vector<meta::info> infos;
  for(auto const& s : namespace_class_infos_of(Ns))
  {
    infos.push_back(meta::reflect_constant(constant_string{s}));
  }

  std::vector<meta::info> arguments{substitute(^^class_info_list, infos)};
  for(auto m : meta::members_of(Ns, meta::access_context::unchecked()))
  {
    if(not meta::is_type(m) or not is_published_enum(m) or not in_published_namespace(m))
    {
      continue;
    }
    if(const auto T = meta::dealias(m); not std::ranges::contains(arguments, T))
    {
      arguments.push_back(T);
    }
  }

  if(arguments.size() == 1)
  {
    REFLEX_META_CHECK(
        infos.empty(),
        "the namespace "
            + name
            + " is named in QML and publishes no enumeration; annotate one with qt::publish, "
              "or the block that declares it, in the same file",
        Ns);
    return meta::null;
  }
  const auto moc = meta::member_named(Ns, "staticMetaObject", meta::access_context::unchecked());
  REFLEX_META_CHECK(
      moc == meta::null or not meta::is_variable(moc) or type_of(moc) != ^^const QMetaObject,
      "the namespace "
          + name
          + " has a qt::publish and is a Q_NAMESPACE, which moc publishes; keep one",
      Ns);
  return substitute(^^enum_scope, arguments);
}

/** @brief a line for each enumeration of the namespace @p Ns that Qt or QML will not find
 *
 * One that starts with no uppercase letter, when QML names the namespace, and one
 * that the rule of @ref in_published_namespace leaves out. `qt::skip` silences both.
 */
consteval auto unseen_enums_of(meta::info Ns) -> std::vector<const char*>
{
  const auto               infos     = namespace_class_infos_of(Ns);
  const auto               element   = std::ranges::find(infos, std::string{"QML.Element"});
  const bool               annotated = meta::has_annotation(Ns, ^^qt::publish_t);
  std::vector<const char*> lines;
  for(auto m : meta::members_of(Ns, meta::access_context::unchecked()))
  {
    if(not meta::is_type(m) or not is_published_enum(m))
    {
      continue;
    }
    const char  first = identifier_of(m).front();
    const auto  keys  = enum_keys_of(m);
    std::string why;
    if(in_published_namespace(m))
    {
      if(element != infos.end() and ((first >= 'a' and first <= 'z') or first == '_'))
      {
        const std::string in_qml = *(element + 1) + ".";
        why = " starts with no uppercase letter: QML does not find " + in_qml
            + std::string{identifier_of(m)} + ", only its values that start with one, as " + in_qml
            + "<value>";
      }
    }
    else if(annotated or meta::has_annotation(m, ^^qt::publish_t))
    {
      why = declared_together(m, keys)
              ? " is not published, its file does not annotate the namespace with qt::publish"
              : " is not published, " + qualified_name_of(keys) + " is declared in another file";
    }
    if(not why.empty())
    {
      lines.push_back(std::define_static_string(qualified_name_of(m) + why));
    }
  }
  return lines;
}

/** @brief an enumeration, or a `QFlags`, that reflex.qt publishes for its namespace or its class */
template <typename T>
concept published_enum = (std::is_enum_v<T> or QtPrivate::IsQFlags<T>::value)
                     and not QtPrivate::IsQEnumHelper<T>::Value
                     and (is_namespace_enum(^^T) or is_class_enum(^^T));
} // namespace reflex::qt::detail
