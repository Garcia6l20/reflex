#pragma once

#include <reflex/meta.hpp>
#include <reflex/qt/detail/version.hpp>

#include <QtCore/qflags.h>
#include <QtCore/qmetatype.h>

#include <bit>
#include <ranges>
#include <string>

namespace reflex::qt::detail
{
inline constexpr auto custom_type = std::bit_cast<QMetaType::Type>(0x8000'0000u);

/** @brief @p R stripped of its alias, reference and top-level const */
consteval meta::info normalized_type_of(meta::info R)
{
  return meta::remove_const(meta::remove_reference(meta::dealias(R)));
}

/** @brief the name Qt's own static type table gives @p R, empty when it holds none
 *
 * The table is where moc reads the spelling it writes: `uint` for `unsigned
 * int`, `ushort` for `unsigned short`, `qlonglong` for `long long`. It is
 * consulted rather than `QMetaType::fromType<T>().name()`, whose interface
 * object is not constexpr and so cannot be read while the blob is built.
 */
consteval std::string builtin_type_name_of(meta::info R)
{
  const auto T = normalized_type_of(R);
  if(false)
  {
  }
#define X(__enum_mem, __id, __type)                              \
  else if(normalized_type_of(^^__type) == T)                     \
  {                                                              \
    return #__type;                                              \
  }
  QT_FOR_EACH_STATIC_TYPE(X)
#undef X
  return {};
}

/** @brief the type name moc would emit for @p R
 *
 * A type Qt's static table names is spelled as that table spells it. Anything
 * else keeps its `display_string_of` spelling with every space removed, which
 * is what moc writes for a template argument list.
 */
consteval std::string normalized_type_name(meta::info R)
{
  const auto T = normalized_type_of(R);
  if(auto builtin = builtin_type_name_of(T); not builtin.empty())
  {
    return builtin;
  }
  return meta::display_string_of(T)
       | std::views::filter([](char c) { return c != ' '; })
       | std::ranges::to<std::string>();
}

/** @brief @p R's qualified name, an alias left unexpanded
 *
 * `display_string_of` on an alias answers `Qt::Alignment {aka QFlags<...>}`, so
 * the name is rebuilt from the enclosing scope and the identifier.
 */
consteval std::string qualified_name_of(meta::info R)
{
  const auto scope = meta::parent_of(R);
  if(meta::is_namespace(scope) and not meta::has_identifier(scope))
  {
    return std::string{meta::identifier_of(R)};
  }
  return std::string{meta::display_string_of(scope)} + "::" + std::string{meta::identifier_of(R)};
}

/** @brief the unqualified name of the class @p R, template arguments included
 *
 * `identifier_of` throws on a template specialization, which has no identifier
 * of its own.
 */
consteval std::string class_name_of(meta::info R)
{
  if(meta::has_identifier(R))
  {
    return std::string{meta::identifier_of(R)};
  }
  const std::string name{meta::display_string_of(R)};
  const std::string scope = std::string{meta::display_string_of(meta::parent_of(R))} + "::";
  return name.starts_with(scope) ? name.substr(scope.size()) : name;
}

/** @brief the alias the `QFlags` specialization @p R is declared as
 *
 * moc echoes the alias the author wrote, and `type_of` on a data member answers
 * the specialization rather than the alias it was spelled with, so the spelling
 * has to be found again. It sits next to the enumeration, which is where
 * `Q_DECLARE_FLAGS` puts it. `meta::null` when that scope declares none.
 */
consteval meta::info flags_alias_of(meta::info R)
{
  if(not meta::is_template_instance_of(R, ^^QFlags))
  {
    return meta::null;
  }
  const auto scope = meta::parent_of(meta::dealias(meta::template_arguments_of(R)[0]));
  for(auto member : meta::members_of(scope, meta::access_context::unchecked()))
  {
    if(meta::is_type_alias(member) and meta::dealias(member) == R)
    {
      return member;
    }
  }
  return meta::null;
}

/** @brief the qualified name of @ref flags_alias_of, empty when there is none */
consteval std::string flags_alias_name_of(meta::info R)
{
  const auto alias = flags_alias_of(R);
  return alias == meta::null ? std::string{} : qualified_name_of(alias);
}

/** @brief whether @p R names an enumeration or a `QFlags` specialization */
consteval bool is_enum_or_flags(meta::info R)
{
  const auto T = normalized_type_of(R);
  return meta::is_enum_type(T) or meta::is_template_instance_of(T, ^^QFlags);
}

/** @brief @p R's built-in `QMetaType` id, or `custom_type` when it has none */
consteval QMetaType::Type static_meta_type_id_of(meta::info R)
{
  const auto T = normalized_type_of(R);
  if(false)
  {
  }
#define X(__enum_mem, __id, __type)                              \
  else if(normalized_type_of(^^__type) == T)                     \
  {                                                              \
    return QMetaType::__enum_mem;                                \
  }
  QT_FOR_EACH_STATIC_TYPE(X)
#undef X
  return custom_type;
}
}
