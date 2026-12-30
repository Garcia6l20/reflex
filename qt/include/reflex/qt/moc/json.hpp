#pragma once

#include <reflex/meta.hpp>
#include <reflex/qt/access.hpp>
#include <reflex/qt/detail/gadget_impl.hpp>
#include <reflex/qt/detail/meta_strings.hpp>
#include <reflex/qt/detail/metatype.hpp>
#include <reflex/qt/detail/property.hpp>
#include <reflex/qt/detail/version.hpp>
#include <reflex/qt/moc/module.hpp>
#include <reflex/serde/json.hpp>

#include <optional>
#include <ranges>
#include <string>
#include <type_traits>
#include <vector>

namespace reflex::qt::moc
{
/** @brief the schema revision moc stamps on a metatypes document
 *
 * Not `QtMocConstants::OutputRevision`, which is the `QMetaObject` data revision
 * and reads 13 on Qt 6.11.1, and not published by any Qt header. Measured from
 * `moc --output-json` on the pinned Qt; the guard in
 * `reflex/qt/detail/version.hpp` is what keeps it honest. `qmltyperegistrar`
 * 6.11.1 does not read it.
 */
inline constexpr int output_revision = 69;

namespace detail
{
/** @brief `false` where moc writes a property's `override` and `virtual`, absent where it does not
 *
 * moc gained the two keys in 6.11. Emitting them against 6.10 would describe a
 * property in a shape that Qt's own moc never writes, so they are left out
 * there. `qmltyperegistrar` reads neither: the `.qmltypes` it generates from the
 * two documents are identical.
 */
inline constexpr std::optional<bool> moc_accessor_kind =
#if QT_VERSION >= QT_VERSION_CHECK(6, 11, 0)
    false;
#else
    std::nullopt;
#endif
}

struct named_value
{
  std::string name;
  std::string value;
};

struct [[= serde::omit_if_empty{^^std::optional, ^^std::vector}]] meta_argument
{
  std::optional<std::string> name;
  std::string                type;
};

struct [[= serde::omit_if_empty{^^std::optional, ^^std::vector}]] method_meta
{
  std::string                access;
  std::vector<meta_argument> arguments;
  int                        index = 0;
  std::optional<bool>        isCloned;
  std::optional<bool>        isConst;
  int                        lineNumber = 0;
  std::string                name;
  std::string                returnType;
};

struct [[= serde::omit_if_empty{^^std::optional, ^^std::vector}]] property_meta
{
  bool                                 constant   = false;
  bool                                 designable = true;
  bool                                 final      = false;
  int                                  index      = 0;
  int                                  lineNumber = 0;
  std::optional<std::string>           member;
  std::string                          name;
  std::optional<std::string>           notify;
  [[= serde::rename{"override"}]] std::optional<bool> override_ = detail::moc_accessor_kind;
  std::optional<std::string>                          read;
  bool                                                required   = false;
  std::optional<std::string>                          reset;
  bool                                                scriptable = true;
  bool                                                stored     = true;
  std::string                                         type;
  bool                                                user     = false;
  [[= serde::rename{"virtual"}]] std::optional<bool>  virtual_ = detail::moc_accessor_kind;
  std::optional<std::string>                          write;
};

struct superclass_meta
{
  std::string access;
  std::string name;
};

struct [[= serde::omit_if_empty{^^std::optional, ^^std::vector}]] enums_meta
{
  std::optional<std::string> alias;
  bool                       isClass    = false;
  bool                       isFlag     = false;
  int                        lineNumber = 0;
  std::string                name;
  std::optional<std::string> type;
  std::vector<std::string>   values;
};

struct [[= serde::omit_if_empty{^^std::optional, ^^std::vector}]] class_meta
{
  std::vector<named_value>   classInfos;
  std::string                className;
  std::vector<enums_meta>    enums;
  std::optional<bool>        gadget;
  int                        lineNumber = 0;
  std::vector<method_meta>   methods;
  [[= serde::rename{"namespace"}]] std::optional<bool> namespace_;
  std::optional<bool>        object;
  std::vector<property_meta> properties;
  std::string                qualifiedClassName;
  [[= serde::rename{"signals"}]] std::vector<method_meta> signal_methods;
  [[= serde::rename{"slots"}]] std::vector<method_meta>   slot_methods;
  std::vector<superclass_meta>                            superClasses;
};

struct [[= serde::omit_if_empty{^^std::optional, ^^std::vector}]] filemeta_data
{
  std::vector<class_meta> classes;
  std::string             inputFile;
  int                     outputRevision = output_revision;
};

namespace detail
{
/** @brief whether @p E was written with an underlying type of its own
 *
 * moc echoes `: T` and writes nothing when the declaration carries none, and
 * reflection cannot see the spelling. Direct-list-initialization from an integer
 * is well-formed only for an enumeration with a fixed underlying type, which for
 * an unscoped enumeration is exactly the declarations moc echoes. A scoped
 * enumeration always has one, so the `int` it gets by default reads as absent -
 * the one shape where this answers `false` and moc writes `"type": "int"`.
 *
 * The name itself comes from `QMetaType`, not from `display_string_of`: moc
 * spells the type the way Qt's own table does, `uchar` rather than
 * `unsigned char` and `qlonglong` rather than `long long`.
 */
template <typename E> consteval auto declares_underlying_type() -> bool
{
  constexpr bool fixed = requires { E{0}; };
  return fixed
     and (not std::is_scoped_enum_v<E> or not std::is_same_v<std::underlying_type_t<E>, int>);
}

consteval auto access_name_of(meta::info R) -> std::string_view
{
  if(meta::is_public(R))
  {
    return "public";
  }
  return meta::is_protected(R) ? "protected" : "private";
}

/** @brief the type name to write for @p R, as read from @p T's own scope
 *
 * A property or parameter typed with a `QFlags` alias is spelled by the alias,
 * the way moc spells what the user wrote, rather than by the `QFlags`
 * specialization it stands for. Every other name is qualified, which is what
 * `qmltyperegistrar` needs to resolve an enumeration nested in a namespace.
 */
template <typename T> consteval auto type_name_of(meta::info R) -> std::string
{
  const auto normalized = qt::detail::normalized_type_of(R);
  for(auto const& e : qt::detail::gadget_impl<T>::strings::enums)
  {
    if(meta::dealias(e.type) == normalized)
    {
      return qt::detail::qualified_name_of(e.type);
    }
  }
  if(const auto flags = qt::detail::flags_alias_name_of(normalized); not flags.empty())
  {
    return flags;
  }
  return qt::detail::normalized_type_name(normalized);
}
} // namespace detail

/** @brief the metatypes description of the reflex.qt class or the `enum_scope` @p T
 *
 * Filled from the same reflections `meta_strings` builds the `QMetaObject` from,
 * so the document and the blob cannot drift apart. Nothing is read back out of a
 * built `QMetaObject`: the readback loses parameter names and accessor names,
 * which are exactly what QML tooling shows.
 */
template <typename T> auto describe() -> class_meta
{
  using strings = typename qt::detail::gadget_impl<T>::strings;

  constexpr bool is_namespace   = qt::detail::is_enum_scope(^^T);
  constexpr auto described_info = is_namespace ? qt::detail::scope_of(^^T) : ^^T;
  constexpr auto class_text     = std::define_static_string(
      is_namespace ? std::string{identifier_of(described_info)} : qt::detail::class_name_of(^^T));
  constexpr auto qualified_text =
      std::define_static_string(qt::detail::published_class_name_of(^^T));

  class_meta described;
  described.className          = std::string{class_text};
  described.qualifiedClassName = std::string{qualified_text};
  described.lineNumber         = int(source_location_of(described_info).line());

  if constexpr(is_namespace)
  {
    described.namespace_ = true;
  }
  else if constexpr(strings::is_object)
  {
    constexpr auto parent_text = std::define_static_string(
        qt::detail::spelled_type_name(^^typename T::parent_type));

    described.object = true;
    described.superClasses.push_back({"public", std::string{parent_text}});
  }
  else
  {
    described.gadget = true;
    if constexpr(constexpr auto base = qt::detail::extended_base_of(^^T); base != meta::null)
    {
      constexpr auto base_text = std::define_static_string(qt::detail::spelled_type_name(base));

      described.superClasses.push_back({"public", std::string{base_text}});
    }
  }

  for(std::size_t i = 0; i + 1 < strings::classinfo_strings.size(); i += 2)
  {
    described.classInfos.push_back({std::string{*strings::classinfo_strings[i]},
                                    std::string{*strings::classinfo_strings[i + 1]}});
  }

  int property_index = 0;
  template for(constexpr auto p : strings::properties)
  {
    constexpr auto spec      = qt::detail::property_spec_of(p);
    constexpr auto reader    = qt::detail::accessor_for<^^qt::getter_t>(^^T, p);
    constexpr auto writer    = qt::detail::accessor_for<^^qt::setter_t>(^^T, p);
    constexpr auto type_text = std::define_static_string(
        detail::type_name_of<T>(qt::detail::declared_type_of(p)));

    property_meta described_property;
    described_property.constant   = spec.constant;
    described_property.final      = spec.final;
    described_property.index      = property_index++;
    described_property.lineNumber = int(source_location_of(p).line());
    described_property.name       = std::string{qt::detail::published_name_of(p)};
    described_property.required   = spec.required;
    described_property.type       = std::string{type_text};

    if constexpr(detail::moc_accessor_kind.has_value())
    {
      constexpr auto kind          = qt::detail::accessor_kind_of(^^T, p);
      described_property.override_ = kind == qt::detail::accessor_kind::overriding;
      described_property.virtual_  = kind == qt::detail::accessor_kind::overridable;
    }

    if constexpr(spec.read and reader != meta::null)
    {
      described_property.read = std::string{identifier_of(reader)};
    }
    if constexpr(qt::detail::is_writable(p) and writer != meta::null)
    {
      described_property.write = std::string{identifier_of(writer)};
    }
    if constexpr(qt::detail::is_resettable(p))
    {
      constexpr auto function = qt::detail::accessor_for<^^qt::resetter_t>(^^T, p);
      described_property.reset = std::string{identifier_of(function)};
    }
    if constexpr((spec.read and reader == meta::null)
                 or (qt::detail::is_writable(p) and writer == meta::null))
    {
      described_property.member = std::string{identifier_of(p)};
    }
    if constexpr(strings::is_object and spec.notifying())
    {
      constexpr auto declared    = qt::detail::notifier_for(p);
      constexpr auto notify_text = std::define_static_string(
          declared == meta::null ? qt::detail::notifier_name_of(p)
                                 : std::string{identifier_of(declared)});
      described_property.notify  = std::string{notify_text};
    }
    described.properties.push_back(std::move(described_property));
  }

  template for(constexpr auto e : strings::enums)
  {
    constexpr bool scoped = meta::is_scoped_enum_type(e.keys);
    constexpr bool flag   = e.type != e.keys;

    enums_meta described_enum;
    described_enum.isClass    = scoped;
    described_enum.isFlag     = flag;
    described_enum.lineNumber = int(source_location_of(e.type).line());
    described_enum.name       = std::string{identifier_of(e.type)};
    if constexpr(flag)
    {
      described_enum.alias = std::string{identifier_of(e.keys)};
    }
    if constexpr(detail::declares_underlying_type<typename [:e.keys:]>())
    {
      constexpr auto underlying = meta::underlying_type(e.keys);
      described_enum.type       = QMetaType::fromType<typename [:underlying:]>().name();
    }
    template for(constexpr auto k : std::define_static_array(meta::enumerators_of(e.keys)))
    {
      described_enum.values.push_back(std::string{identifier_of(k)});
    }
    described.enums.push_back(std::move(described_enum));
  }

  int method_index = 0;
  template for(constexpr auto entry : strings::methods)
  {
    method_meta described_method;
    described_method.index = method_index++;

    if constexpr(entry.kind == qt::detail::method_kind::notifier)
    {
      constexpr auto notify_text =
          std::define_static_string(qt::detail::notifier_name_of(entry.member));

      described_method.access     = "public";
      described_method.lineNumber = int(source_location_of(entry.member).line());
      described_method.name       = std::string{notify_text};
      described_method.returnType = "void";
      if constexpr(entry.arity == 1)
      {
        constexpr auto value_text = std::define_static_string(
            detail::type_name_of<T>(qt::detail::declared_type_of(entry.member)));
        described_method.arguments.push_back({.name = {}, .type = std::string{value_text}});
      }
    }
    else
    {
      constexpr auto fn          = qt::detail::call_function_of(entry.member);
      constexpr auto return_text = std::define_static_string(
          detail::type_name_of<T>(qt::detail::call_return_type_of(entry.member)));

      constexpr auto access_text = entry.kind == qt::detail::method_kind::signal_member
                                       ? std::string_view{"public"}
                                       : detail::access_name_of(entry.member);

      described_method.access     = std::string{access_text};
      described_method.lineNumber = int(source_location_of(entry.member).line());
      described_method.name       = std::string{identifier_of(entry.member)};
      described_method.returnType = std::string{return_text};

      if constexpr(entry.cloned)
      {
        described_method.isCloned = true;
      }
      if constexpr(meta::is_function(entry.member) and meta::is_const(entry.member))
      {
        described_method.isConst = true;
      }

      template for(constexpr auto argument :
                   std::define_static_array(parameters_of(fn) | std::views::take(entry.arity)
                                            | std::ranges::to<std::vector<meta::info>>()))
      {
        constexpr auto argument_text =
            std::define_static_string(detail::type_name_of<T>(type_of(argument)));

        meta_argument described_argument;
        described_argument.type = std::string{argument_text};
        if constexpr(meta::has_identifier(argument))
        {
          described_argument.name = std::string{identifier_of(argument)};
        }
        described_method.arguments.push_back(std::move(described_argument));
      }
    }

    if constexpr(entry.kind == qt::detail::method_kind::slot)
    {
      described.slot_methods.push_back(std::move(described_method));
    }
    else if constexpr(entry.kind == qt::detail::method_kind::invocable)
    {
      described.methods.push_back(std::move(described_method));
    }
    else
    {
      described.signal_methods.push_back(std::move(described_method));
    }
  }

  return described;
}
} // namespace reflex::qt::moc
