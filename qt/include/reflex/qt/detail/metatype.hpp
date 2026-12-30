#pragma once

#include <reflex/meta.hpp>
#include <reflex/qt/detail/version.hpp>

#include <QtCore/qflags.h>
#include <QtCore/qmetatype.h>

#include <bit>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace reflex::qt::detail
{
inline constexpr auto custom_type = std::bit_cast<QMetaType::Type>(0x8000'0000u);

/** @brief @p R stripped of its alias, reference and top-level const */
consteval meta::info normalized_type_of(meta::info R)
{
  return meta::remove_const(meta::remove_reference(meta::dealias(R)));
}

/** @brief the name Qt's own static type table gives exactly @p R, empty when it holds none
 *
 * The table is where moc reads the spelling it writes: `uint` for `unsigned
 * int`, `ushort` for `unsigned short`, `qlonglong` for `long long`. It is
 * consulted rather than `QMetaType::fromType<T>().name()`, whose interface
 * object is not constexpr and so cannot be read while the blob is built.
 */
consteval std::string builtin_type_name_of(meta::info R)
{
  const auto T = meta::dealias(R);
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

consteval std::string spelled_type_name(meta::info R);

/** @brief what precedes @p R's own name, `app::box<uint>::` for a member of that class */
consteval std::string scope_prefix_of(meta::info R)
{
  const auto scope = meta::parent_of(R);
  if(meta::is_type(scope))
  {
    return spelled_type_name(scope) + "::";
  }
  return meta::has_identifier(scope) ? std::string{meta::display_string_of(scope)} + "::"
                                     : std::string{};
}

/** @brief @p R's qualified name, an alias left unexpanded
 *
 * `display_string_of` on an alias answers `Qt::Alignment {aka QFlags<...>}`, so
 * the name is rebuilt from the enclosing scope and the identifier.
 */
consteval std::string qualified_name_of(meta::info R)
{
  return scope_prefix_of(R) + std::string{meta::identifier_of(R)};
}

/** @brief whether one file declares both @p A and @p B */
consteval bool declared_together(meta::info A, meta::info B)
{
  return std::string_view{source_location_of(A).file_name()} == source_location_of(B).file_name();
}

/** @brief the alias the `QFlags` specialization @p R is declared as
 *
 * moc echoes the alias the author wrote, and `type_of` on a data member answers
 * the specialization rather than the alias it was spelled with, so the spelling
 * has to be found again. It sits next to the enumeration, which is where
 * `Q_DECLARE_FLAGS` puts it. `meta::null` when that scope declares none.
 *
 * One of a namespace in another file does not count: a translation unit may see
 * the enumeration without it, and has to give the same answer.
 */
consteval meta::info flags_alias_of(meta::info R)
{
  if(not meta::is_template_instance_of(R, ^^QFlags))
  {
    return meta::null;
  }
  const auto keys  = meta::dealias(meta::template_arguments_of(R)[0]);
  const auto scope = meta::parent_of(keys);
  for(auto member : meta::members_of(scope, meta::access_context::unchecked()))
  {
    if(meta::is_type_alias(member) and meta::dealias(member) == R
       and (meta::is_type(scope) or declared_together(member, keys)))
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

/** @brief @p name with every space gone that does not separate two words
 *
 * A character literal is copied as it is, ` ` included.
 */
consteval std::string without_padding(std::string_view name)
{
  const auto word = [](char c)
  {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9')
        or c == '_';
  };

  std::string kept;
  bool        quoted = false;
  for(std::size_t i = 0; i < name.size(); ++i)
  {
    if(quoted and name[i] == '\\' and i + 1 < name.size())
    {
      kept += name[i++];
      kept += name[i];
      continue;
    }
    quoted = quoted != (name[i] == '\'');
    if(quoted or name[i] != ' '
       or (not kept.empty() and word(kept.back()) and i + 1 < name.size() and word(name[i + 1])))
    {
      kept += name[i];
    }
  }
  return kept;
}

/** @brief the arguments of the specialization @p R, trailing defaults left out */
consteval auto written_arguments_of(meta::info R) -> std::vector<meta::info>
{
  const auto from      = meta::template_of(R);
  auto       arguments = meta::template_arguments_of(R);
  while(not arguments.empty())
  {
    const std::vector<meta::info> shorter(arguments.begin(), arguments.end() - 1);
    if(not meta::can_substitute(from, shorter)
       or meta::dealias(meta::substitute(from, shorter)) != R)
    {
      break;
    }
    arguments = shorter;
  }
  return arguments;
}

/** @brief the template @p arguments spelled the way moc does, comma-separated */
consteval std::string spelled_list(std::vector<meta::info> const& arguments)
{
  std::string list;
  for(auto a : arguments)
  {
    list += list.empty() ? "" : ",";
    list += meta::is_type(a)       ? spelled_type_name(a)
            : meta::is_template(a) ? qualified_name_of(a)
                                   : without_padding(std::string{meta::display_string_of(a)});
  }
  return list;
}

/** @brief the specialization @p R as `box<uint,4>`, its scope left out */
consteval std::string specialization_name_of(meta::info R)
{
  return std::string{meta::identifier_of(meta::template_of(R))} + "<"
       + spelled_list(written_arguments_of(R)) + ">";
}

/** @brief the type @p R spelled with moc's normalization, qualifiers kept
 *
 * Rebuilt from the reflection, because `display_string_of` answers
 * `long long unsigned int` where moc writes `qulonglong`. An alias is gone by
 * then, so `qint64` reads `qlonglong`. The `QFlags` aliases are the exception,
 * found again by @ref flags_alias_name_of.
 */
consteval std::string spelled_type_name(meta::info R)
{
  const auto T = meta::dealias(R);
  if(auto builtin = builtin_type_name_of(T); not builtin.empty())
  {
    return builtin;
  }
  if(meta::is_lvalue_reference_type(T))
  {
    return spelled_type_name(meta::remove_reference(T)) + "&";
  }
  if(meta::is_rvalue_reference_type(T))
  {
    return spelled_type_name(meta::remove_reference(T)) + "&&";
  }
  if(meta::is_const_type(T) and not meta::is_array_type(T))
  {
    const auto bare = meta::remove_const(T);
    return meta::is_pointer_type(bare) ? spelled_type_name(bare) + "const"
                                       : "const " + spelled_type_name(bare);
  }
  if(meta::is_volatile_type(T) and not meta::is_array_type(T))
  {
    const auto bare = meta::remove_volatile(T);
    return meta::is_pointer_type(bare) ? spelled_type_name(bare) + "volatile"
                                       : "volatile " + spelled_type_name(bare);
  }
  if(meta::is_pointer_type(T) and not meta::is_function_type(meta::remove_pointer(T))
     and not meta::is_array_type(meta::remove_pointer(T)))
  {
    return spelled_type_name(meta::remove_pointer(T)) + "*";
  }

  const std::string displayed{meta::display_string_of(T)};
  if(meta::is_function_type(T) and displayed.ends_with(')') and not displayed.contains("..."))
  {
    return spelled_type_name(meta::return_type_of(T)) + "("
         + spelled_list(meta::parameters_of(T)) + ")";
  }
  if(auto flags = flags_alias_name_of(T); not flags.empty())
  {
    return flags;
  }
  if(meta::has_template_arguments(T))
  {
    return scope_prefix_of(T) + specialization_name_of(T);
  }
  if((meta::is_class_type(T) or meta::is_union_type(T) or meta::is_enum_type(T))
     and meta::has_identifier(T) and meta::is_type(meta::parent_of(T)))
  {
    return qualified_name_of(T);
  }
  return without_padding(displayed);
}

/** @brief the type name moc would emit for a value, a parameter or a property of type @p R
 *
 * A reference and a top-level `const` are dropped, since the metacall stores
 * the value. moc keeps the reference of a `T&` parameter.
 */
consteval std::string normalized_type_name(meta::info R)
{
  return spelled_type_name(normalized_type_of(R));
}

/** @brief the unqualified name of the class @p R, spelled as @ref spelled_type_name does
 *
 * `identifier_of` throws on a template specialization, which has no identifier
 * of its own.
 */
consteval std::string class_name_of(meta::info R)
{
  return meta::has_identifier(R) ? std::string{meta::identifier_of(R)}
                                 : specialization_name_of(meta::dealias(R));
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
