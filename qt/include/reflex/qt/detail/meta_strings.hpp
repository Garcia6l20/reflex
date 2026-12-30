#pragma once

#include <reflex/constant.hpp>
#include <reflex/meta.hpp>
#include <reflex/qt/access.hpp>
#include <reflex/qt/detail/annotations.hpp>
#include <reflex/qt/detail/metatype.hpp>
#include <reflex/qt/detail/namespace.hpp>
#include <reflex/qt/detail/timer.hpp>

#include <QtCore/qtmochelpers.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reflex::qt::detail
{
consteval std::size_t string_table_bytes(std::span<const constant_string> strings)
{
  std::size_t total = 0;
  for(auto const& s : strings)
  {
    total += s->size() + 1;
  }
  return total;
}

/** @brief the flag of a property that moc calls @p name, 0 where this Qt has none
 *
 * `Virtual` and `Override` are younger than the oldest Qt supported here.
 */
consteval uint property_flag_named(std::string_view name)
{
  for(auto e : enumerators_of(^^QtMocConstants::PropertyFlags))
  {
    if(identifier_of(e) == name)
    {
      return uint(extract<QtMocConstants::PropertyFlags>(e));
    }
  }
  return 0;
}

/** @brief the moc string table of @p Strings, shaped as `metaObjectData` consumes it
 *
 * `QtMocHelpers::StringRefStorage` cannot take its place: it deduces every
 * length from `std::extent_v` on a `char[N]` argument, which no runtime-sized
 * constant can supply. Only `writeTo`'s two offset lines are reproduced.
 */
template <auto const& Strings> struct string_storage
{
  static constexpr int         StringCount = int(Strings.size());
  static constexpr std::size_t StringSize  = string_table_bytes(Strings);

  constexpr void writeTo(uint (&offsets)[2 * StringCount], char (&data)[StringSize]) const noexcept
  {
    uint offset = 0;
    for(int i = 0; i < StringCount; ++i)
    {
      const std::string_view s = *Strings[i];
      for(std::size_t j = 0; j < s.size(); ++j)
      {
        data[offset + j] = s[j];
      }
      data[offset + s.size()] = '\0';
      offsets[2 * i]          = offset + sizeof(offsets);
      offsets[2 * i + 1]      = uint(s.size());
      offset += uint(s.size() + 1);
    }
  }
};

/** @brief what a method table entry was built from */
enum class method_kind : unsigned
{
  signal_member,
  notifier,
  slot,
  invocable
};

/** @brief one row of the `QMetaObject` method table
 *
 * Qt allocates one row per default-argument arity, so a member with defaults
 * contributes several rows: the longest signature first, then one clone per
 * omitted trailing argument.
 */
struct method_entry
{
  meta::info  member;
  std::size_t arity;
  method_kind kind;
  bool        cloned;
};

consteval uint moc_method_flag_of(method_kind kind)
{
  switch(kind)
  {
  case method_kind::signal_member:
  case method_kind::notifier:
    return QtMocConstants::MethodSignal;
  case method_kind::slot:
    return QtMocConstants::MethodSlot;
  case method_kind::invocable:
    return QtMocConstants::MethodMethod;
  }
  return QtMocConstants::MethodMethod;
}

/** @brief one `QMetaEnum` a class publishes
 *
 * `type` names the entry: the enumeration itself, or the member alias of a
 * `QFlags` specialization. `keys` is the enumeration whose enumerators fill
 * the entry, which for a flag alias is the `QFlags` argument. The two differ
 * exactly when the entry is a flag, which is how `QtMocHelpers::EnumData`
 * decides to set `EnumIsFlag`.
 */
struct enum_entry
{
  meta::info type;
  meta::info keys;
};

/** @brief rejects a published method or signal taking an rvalue reference
 *
 * A metacall hands over the caller's storage, an lvalue. moc publishes the same
 * declaration and its output does not compile.
 */
consteval bool check_method_parameters(meta::info Member)
{
  const std::string owner = class_name_of(parent_of(Member));
  for(auto parameter : parameters_of(call_function_of(Member)))
  {
    const auto        taken = meta::dealias(type_of(parameter));
    const std::string bare{display_string_of(meta::dealias(meta::remove_cvref(taken)))};
    REFLEX_META_CHECK(not meta::is_rvalue_reference_type(taken),
                      owner + "::" + std::string{identifier_of(Member)} + " takes "
                          + std::string{display_string_of(taken)}
                          + ", and a metacall only has an lvalue to pass; take " + bare
                          + " by value or by const reference instead",
                      Member);
  }
  return true;
}

/** @brief whether `connect` finds @p Member of its class by its offset */
consteval bool matched_by_offset(meta::info Member)
{
  return is_signal(Member)
      or (meta::has_annotation(Member, ^^qt::prop) and observed_through_member(Member));
}

/** @brief rejects two members of @p Super that `connect` cannot tell apart
 *
 * A pointer to data member reaches Qt as an offset and nothing else. An empty
 * `[[no_unique_address]]` member can share the one of a signal or a property.
 * When `connect` finds both, a slot can be bound to the wrong one and read past
 * its argument.
 */
consteval bool check_offsets(meta::info Super)
{
  std::vector<meta::info> matched;
  for(auto m : meta::nonstatic_data_members_of(Super, meta::access_context::unchecked()))
  {
    if(not matched_by_offset(m))
    {
      continue;
    }
    for(auto other : matched)
    {
      REFLEX_META_CHECK(offset_of(other) != offset_of(m),
                        std::string{display_string_of(other)} + " and "
                            + std::string{display_string_of(m)}
                            + " share an address, which connect cannot tell apart; drop "
                              "[[no_unique_address]]",
                        m);
    }
    matched.push_back(m);
  }
  return true;
}

/** @brief the name Qt gives @p Super, for an @ref enum_scope that of what it stands for */
consteval std::string published_class_name_of(meta::info Super)
{
  const auto named = is_enum_scope(Super) ? scope_of(Super) : Super;
  return meta::is_type(named) ? spelled_type_name(named) : std::string{display_string_of(named)};
}

/** @brief the enumerations @p Super publishes, in declaration order
 *
 * @throws std::meta::exception when an annotation of @p Super or of one of its
 *         members cannot be honoured, or when a published enumeration cannot be
 *         spliced through `reflex::qt::access<Super>`.
 */
template <typename Super> consteval auto published_enums() -> std::vector<enum_entry>
{
  std::vector<enum_entry> list;
  if constexpr(is_enum_scope(^^Super))
  {
    for(auto T : template_arguments_of(^^Super) | std::views::drop(1))
    {
      const auto declared = enum_declaration_of(T);
      list.push_back({declared, enum_keys_of(declared)});
    }
    return list;
  }
  validate_publish(^^Super);
  for(auto m : meta::members_of(^^Super, meta::access_context::unchecked()))
  {
    if(is_function(m) or is_nonstatic_data_member(m) or is_variable(m))
    {
      check_enum_annotations_of(m);
    }
    else if(is_published_enum(m))
    {
      qt::access<Super>::require_reachable(m);
      list.push_back({m, enum_keys_of(m)});
    }
  }
  return list;
}

/** @brief rejects a data member of @p Super only a `QObject` can carry
 *
 * A gadget publishes slots, invocables, properties and enumerations the way moc
 * does for a `Q_GADGET`. What it cannot carry is a signal or a timer: it is not
 * a `QObject`, so there is no `QMetaObject::activate` to emit one and no
 * `timerEvent` to receive the other.
 */
consteval bool validate_gadget_members(meta::info Super)
{
  for(auto m : meta::nonstatic_data_members_of(Super, meta::access_context::unchecked()))
  {
    REFLEX_META_CHECK(
        not is_signal(m),
        "the signal " + std::string{identifier_of(m)} + " is declared on the gadget "
            + class_name_of(Super)
            + ", which is not a QObject and has no QMetaObject::activate to emit it; derive from "
              "reflex::qt::object instead",
        m);
    REFLEX_META_CHECK(not is_timer_member(m),
                      "the timer " + std::string{identifier_of(m)} + " is declared on the gadget "
                          + class_name_of(Super)
                          + ", which is not a QObject and has no timerEvent to dispatch it; derive "
                            "from reflex::qt::object instead",
                      m);
  }
  return true;
}

/** @brief whether @p Super starts with its non-virtual base @p Base */
consteval bool starts_with(meta::info Super, meta::info Base)
{
  for(auto b : bases_of(Super, meta::access_context::unchecked()))
  {
    if(is_virtual(b) or offset_of(b).total_bits() != 0)
    {
      continue;
    }
    const auto base = dealias(type_of(b));
    if(base == Base or starts_with(base, Base))
    {
      return true;
    }
  }
  return false;
}

/** @brief rejects the base of a gadget or a published struct that @p Super cannot extend
 *
 * Qt hands a pointer to @p Super to the metaobject of the base unchanged, so the
 * two have to share an address.
 */
consteval bool validate_gadget_base(meta::info Super)
{
  constexpr auto ctx  = meta::access_context::unchecked();
  const auto     base = extended_base_of(Super);
  if(base == meta::null)
  {
    if(derives_own_gadget(Super))
    {
      check_public_bases(Super);
    }
    return true;
  }
  const std::string super_name{display_string_of(Super)};
  const auto        named = extendable_class_of(base);
  const std::string base_name{display_string_of(named)};
  REFLEX_META_CHECK(not meta::is_subclass_of(base, ^^QObject, ctx) and base != ^^QObject,
                    "the gadget " + super_name + " extends the QObject class " + base_name
                        + "; derive reflex::qt::object<" + super_name + ", " + base_name
                        + "> instead",
                    Super);
  REFLEX_META_CHECK(not is_reflex_base(base),
                    "the gadget " + super_name + " extends reflex::qt::gadget<" + base_name
                        + ">, which holds no member of " + base_name
                        + "; derive reflex::qt::gadget<" + super_name
                        + (named == dealias(Super) ? "" : ", " + base_name) + "> instead",
                    Super);
  const auto owner = linked_base_of(Super);
  if(owner == meta::null)
  {
    const auto declarer = unpublished_declarer_of(base);
    const auto lost     = declarer == meta::null ? base : declarer;
    REFLEX_META_ERROR("the gadget " + super_name + " extends " + base_name
                          + (lost == base ? std::string{", which"}
                                          : ", whose base " + std::string{display_string_of(lost)})
                          + " is not published; "
                          + (declarer == meta::null ? publishing_advice(lost)
                                                    : lost_base_advice(Super, base, lost)),
                      Super);
  }
  if(derives_own_gadget(Super))
  {
    check_public_bases(Super);
  }
  const std::string owner_name{display_string_of(owner)};
  REFLEX_META_CHECK(starts_with(Super, owner),
                    "the gadget " + super_name + " does not start with its base " + owner_name
                        + ", and Qt would read the properties of " + owner_name
                        + " at the wrong address; drop the virtual base, put " + base_name
                        + " first, or move a virtual function of " + super_name + " to "
                        + owner_name,
                    Super);
  return true;
}

/** @brief rejects a second argument of `object` that holds nothing of the class it names
 *
 * `object<counter>` carries the metaobject of `counter` and is no `counter`.
 */
consteval bool validate_object_parent(meta::info Super)
{
  const auto own = own_base_of(Super, ^^qt::object);
  if(own == meta::null)
  {
    return true;
  }
  const auto parent = dealias(meta::remove_cv(template_arguments_of(own)[1]));
  if(is_reflex_base(parent))
  {
    const std::string super_name{display_string_of(Super)};
    const std::string parent_name{display_string_of(extendable_class_of(parent))};
    REFLEX_META_ERROR("the object " + super_name + " extends reflex::qt::object<" + parent_name
                          + ">, which holds no member of " + parent_name
                          + "; derive reflex::qt::object<" + super_name + ", " + parent_name
                          + "> instead",
                      Super);
  }
  return true;
}

/** @brief rejects a published method whose return value cannot cross a metacall
 *
 * A metacall hands the dispatcher one `void*` of caller storage and the return
 * value is written into it, which a reference has no room to be written to.
 * moc answers the same declaration by publishing the method as returning void,
 * dropping the result without a word.
 */
consteval bool check_method_return(meta::info Member)
{
  const auto returned = call_return_type_of(Member);
  REFLEX_META_CHECK(not meta::is_reference_type(returned),
                    "the method " + std::string{display_string_of(Member)} + " returns "
                        + std::string{display_string_of(returned)}
                        + "; a metacall writes the return value into storage the caller owns, so a "
                          "published method has to return by value",
                    Member);
  return true;
}

/** @brief @p members, once each of them can be spliced through `reflex::qt::access<Super>` */
template <typename Super>
consteval auto reachable(std::span<const meta::info> members) -> std::span<const meta::info>
{
  for(auto m : members)
  {
    qt::access<Super>::require_reachable(m);
  }
  return members;
}

/** @brief the signals @p Super publishes, none for a gadget
 *
 * @throws std::meta::exception when @p Super cannot extend its base, or is a
 *         gadget declaring a member only a `QObject` can carry.
 */
template <typename Super> consteval auto published_signals() -> std::span<const meta::info>
{
  constexpr auto ctx = meta::access_context::unchecked();
  if(not meta::is_subclass_of(^^Super, ^^qt::object, ctx))
  {
    validate_gadget_members(^^Super);
    validate_gadget_base(^^Super);
    return {};
  }
  validate_object_parent(^^Super);
  check_own_name(^^Super);
  return reachable<Super>(
      define_static_array(meta::nonstatic_data_members_of(^^Super, ctx)
                          | std::views::filter([](meta::info m) { return is_signal(m); })));
}

/** @brief the string table and the `QMetaObject` data blob of @p Super
 *
 * @p Tag is the per-class unique type moc calls `qt_meta_tag_*_t`; it selects
 * the metatype array the blob points at.
 */
template <typename Tag, typename Super> struct meta_strings
{
  static constexpr bool is_object =
      meta::is_subclass_of(^^Super, ^^qt::object, meta::access_context::unchecked());

  static constexpr auto signal_members = published_signals<Super>();

  static constexpr auto slot_members = reachable<Super>(
      define_static_array(meta::member_functions_annotated_with(^^Super,
                                                                ^^qt::slot_t,
                                                                meta::access_context::unchecked())));

  static constexpr auto invocables = reachable<Super>(
      define_static_array(meta::member_functions_annotated_with(^^Super,
                                                                ^^qt::invocable_t,
                                                                meta::access_context::unchecked())));

  static constexpr auto properties = [] consteval
  {
    static_assert(valid_properties<Super>);
    const auto list     = properties_of(^^Super);
    const auto declared = reachable<Super>({list.first, list.count});
    for(auto p : declared)
    {
      for(auto a : {accessor_for<^^qt::getter_t>(^^Super, p),
                    accessor_for<^^qt::setter_t>(^^Super, p),
                    accessor_for<^^qt::resetter_t>(^^Super, p),
                    accessor_for<^^qt::listener_t>(^^Super, p)})
      {
        if(a != meta::null)
        {
          qt::access<Super>::require_reachable(a);
        }
      }
    }
    return declared;
  }();

  static constexpr auto enums = define_static_array(published_enums<Super>());

  static constexpr auto invocable_count = invocables.size();
  static constexpr auto property_count  = properties.size();
  static constexpr auto enum_count      = enums.size();

  static constexpr auto methods = [] consteval
  {
    std::vector<method_entry> list;
    auto                      push = [&list](meta::info member,
                                             method_kind kind,
                                             std::size_t max_arity,
                                             std::size_t min_arity)
    {
      for(std::size_t n = max_arity + 1; n-- > min_arity;)
      {
        list.push_back({member, n, kind, n != max_arity});
      }
    };

    for(auto s : signal_members)
    {
      check_method_parameters(s);
      const auto total = parameters_of(call_function_of(s)).size();
      push(s, method_kind::signal_member, total, total - signal_default_count_of(s));
    }
    if constexpr(is_object)
    {
      check_offsets(^^Super);
      for(auto p : properties)
      {
        if(property_spec_of(p).notifying() and notifier_for(p) == meta::null)
        {
          list.push_back({p, notifier_carries_value(p) ? 1uz : 0uz, method_kind::notifier, false});
        }
      }
    }
    for(auto fn : slot_members)
    {
      check_method_return(fn);
      check_method_parameters(fn);
      push(fn, method_kind::slot, parameters_of(fn).size(), meta::min_arity_of(fn));
    }
    for(auto fn : invocables)
    {
      check_method_return(fn);
      check_method_parameters(fn);
      push(fn, method_kind::invocable, parameters_of(fn).size(), meta::min_arity_of(fn));
    }
    return std::define_static_array(list);
  }();

  static constexpr auto method_count = methods.size();

  static constexpr auto custom_types = [] consteval
  {
    std::vector<meta::info> types;
    auto                    try_push = [&types](meta::info R)
    {
      const auto T = normalized_type_of(R);
      if(static_meta_type_id_of(T) == custom_type and not std::ranges::contains(types, T))
      {
        types.push_back(T);
      }
    };

    for(auto p : properties)
    {
      try_push(declared_type_of(p));
    }
    for(auto const& e : methods)
    {
      if(e.kind == method_kind::notifier or e.cloned)
      {
        continue;
      }
      const auto fn = call_function_of(e.member);
      for(auto param : parameters_of(fn))
      {
        try_push(type_of(param));
      }
      try_push(call_return_type_of(e.member));
    }
    return define_static_array(types);
  }();

  static constexpr auto classinfo_strings = [] consteval
  {
    std::vector<constant_string> list;

    if constexpr(is_enum_scope(^^Super))
    {
      for(auto s : template_arguments_of(template_arguments_of(^^Super)[0]))
      {
        list.push_back(extract<constant_string>(s));
      }
      return define_static_array(list);
    }
    for(auto const& s : qml_class_infos_of(^^Super))
    {
      list.push_back(constant_string{s});
    }
    for(auto a : meta::annotations_of_with(^^Super, ^^qt::classinfo))
    {
      const auto entry = extract<qt::classinfo>(constant_of(a));
      list.push_back(entry.key);
      list.push_back(entry.value);
    }
    return define_static_array(list);
  }();

  static consteval std::string_view parameter_name_of(meta::info R)
  {
    return has_identifier(R) ? identifier_of(R) : std::string_view{};
  }

  /** @brief the type name moc would write in @p R's slot of the blob
   *
   * A nested enumeration is spelled unqualified there and shares its string
   * with its own descriptor, which is what lets `QMetaProperty::enumerator()`
   * find it again. One `Super` does not publish has no descriptor and keeps the
   * unqualified spelling, as moc does for an enumeration without `Q_ENUM`. A
   * `QFlags` alias `Super` does not declare keeps its own qualified name, the
   * way moc echoes what the user wrote, rather than decaying to the
   * specialization it stands for.
   */
  static consteval std::string type_name_of(meta::info R)
  {
    const auto T = normalized_type_of(R);
    for(auto const& e : enums)
    {
      if(meta::dealias(e.type) == T)
      {
        return std::string{identifier_of(e.type)};
      }
    }
    if(meta::is_enum_type(T) and has_identifier(T) and parent_of(T) == ^^Super)
    {
      return std::string{identifier_of(T)};
    }
    if(const auto alias = flags_alias_of(T); alias != meta::null)
    {
      return parent_of(alias) == ^^Super ? std::string{identifier_of(alias)}
                                         : qualified_name_of(alias);
    }
    return normalized_type_name(T);
  }

  static constexpr auto strings = [] consteval
  {
    std::vector<constant_string> list;
    auto                         push = [&list](std::string_view s)
    {
      for(auto const& known : list)
      {
        if(*known == s)
        {
          return;
        }
      }
      list.push_back(s);
    };

    push(published_class_name_of(^^Super));
    for(auto const& s : classinfo_strings)
    {
      push(*s);
    }
    push("");
    for(auto const& e : methods)
    {
      if(e.kind == method_kind::notifier)
      {
        push(notifier_name_of(e.member));
        continue;
      }
      push(identifier_of(e.member));
      for(auto param : parameters_of(call_function_of(e.member)))
      {
        push(parameter_name_of(param));
      }
    }
    for(auto p : properties)
    {
      push(published_name_of(p));
    }
    for(auto t : custom_types)
    {
      push(type_name_of(t));
    }
    for(auto const& e : enums)
    {
      push(identifier_of(e.type));
      push(identifier_of(e.keys));
      for(auto k : meta::enumerators_of(e.keys))
      {
        push(identifier_of(k));
      }
    }
    return define_static_array(list);
  }();

  static constexpr std::size_t classinfo_count = classinfo_strings.size() / 2;

  /** @brief where @p s sits in the string table
   *
   * moc emits each distinct string once and indexes it from everywhere it is
   * needed, so the table is deduplicated and every index is a lookup.
   *
   * @throws std::meta::exception when the table does not hold @p s
   */
  static consteval uint index_of(std::string_view s)
  {
    for(std::size_t i = 0; i < strings.size(); ++i)
    {
      if(*strings[i] == s)
      {
        return uint(i);
      }
    }
    REFLEX_META_ERROR("the string table of " + std::string{display_string_of(^^Super)}
                          + " does not hold \"" + std::string{s} + "\"",
                      ^^Super);
  }

  static constexpr uint empty_string_index = index_of("");

  /** @brief the method index of @p Property's notify signal, declared or generated */
  static consteval std::size_t notify_index_of(meta::info Property)
  {
    const auto declared = notifier_for(Property);
    if(declared == meta::null)
    {
      return generated_index_of(Property);
    }
    for(std::size_t i = 0; i < methods.size(); ++i)
    {
      if(methods[i].member == declared and not methods[i].cloned)
      {
        return i;
      }
    }
    return methods.size();
  }

  /** @brief the method index of @p Property's generated notify signal, or `method_count` */
  static consteval std::size_t generated_index_of(meta::info Property)
  {
    for(std::size_t i = 0; i < methods.size(); ++i)
    {
      if(methods[i].kind == method_kind::notifier and methods[i].member == Property)
      {
        return i;
      }
    }
    return methods.size();
  }

  /** @brief @p R's `QMetaType` id, or `custom_type | <string index>` when it has none */
  static consteval uint meta_type_id_of(meta::info R)
  {
    const auto T  = normalized_type_of(R);
    const auto id = uint(static_meta_type_id_of(T));
    if(id != uint(custom_type))
    {
      return id;
    }
    return id | index_of(type_name_of(T));
  }

  static consteval uint access_flags_of(meta::info R)
  {
    namespace QMC = QtMocConstants;
    if(is_public(R))
    {
      return QMC::AccessPublic;
    }
    if(is_protected(R))
    {
      return QMC::AccessProtected;
    }
    return QMC::AccessPrivate;
  }

  /** @brief the `QMetaObject` flags of one method row
   *
   * A signal is public whatever its declaration says: `Q_SIGNALS` expands to a
   * public access specifier, so moc has no spelling for a private signal and
   * the QML engine's property cache reads the flag rather than the declaration.
   * An `AccessPrivate` signal builds and connects, and QML then refuses to bind
   * its `on<Signal>` handler.
   */
  static consteval uint method_flags_of(meta::info R, method_kind kind, bool cloned)
  {
    namespace QMC = QtMocConstants;
    uint flags    = kind == method_kind::signal_member ? QMC::AccessPublic : access_flags_of(R);
    if(cloned)
    {
      flags |= QMC::MethodCloned;
    }
    if(is_function(R) and meta::is_const(R))
    {
      flags |= QMC::MethodIsConst;
    }
    return flags;
  }

  template <std::size_t I> static consteval auto method_data_of()
  {
    namespace QMC = QtMocConstants;

    if constexpr(methods[I].kind == method_kind::notifier)
    {
      constexpr auto p    = methods[I].member;
      const uint     name = index_of(notifier_name_of(p));
      if constexpr(methods[I].arity == 0)
      {
        using data_type = QtMocHelpers::FunctionData<void(), QMC::MethodSignal>;
        return data_type(name, empty_string_index, QMC::AccessPublic, QMetaType::Void);
      }
      else
      {
        using value_type = [:property_type_of(p):];
        using data_type  = QtMocHelpers::FunctionData<void(value_type), QMC::MethodSignal>;
        return data_type(name,
                         empty_string_index,
                         QMC::AccessPublic,
                         QMetaType::Void,
                         {{{meta_type_id_of(declared_type_of(p)), empty_string_index}}});
      }
    }
    else
    {
      constexpr auto fn         = call_function_of(methods[I].member);
      using signature_type      = [:meta::signature_of<fn, methods[I].arity>():];
      using data_type           = QtMocHelpers::FunctionData<signature_type,
                                                             moc_method_flag_of(methods[I].kind)>;
      constexpr auto parameters = define_static_array(parameters_of(fn));

      typename data_type::ParametersArray args{};
      for(std::size_t i = 0; i < methods[I].arity; ++i)
      {
        args[i] = {meta_type_id_of(type_of(parameters[i])),
                   index_of(parameter_name_of(parameters[i]))};
      }
      return data_type(index_of(identifier_of(methods[I].member)),
                       empty_string_index,
                       method_flags_of(methods[I].member, methods[I].kind, methods[I].cloned),
                       meta_type_id_of(call_return_type_of(methods[I].member)),
                       args);
    }
  }

  template <std::size_t I> static consteval auto property_data_of()
  {
    namespace QMC = QtMocConstants;

    constexpr auto p    = properties[I];
    using property_type = [:property_type_of(p):];
    constexpr auto spec = property_spec_of(p);

    uint flags = QMC::DefaultPropertyFlags;
    if constexpr(not spec.read)
    {
      flags &= ~uint(QMC::Readable);
    }
    if constexpr(is_writable(p))
    {
      flags |= QMC::Writable;
    }
    if constexpr(is_resettable(p))
    {
      flags |= QMC::Resettable;
    }
    if constexpr(spec.constant)
    {
      flags |= QMC::Constant;
    }
    if constexpr(spec.final)
    {
      flags |= QMC::Final;
    }
    if constexpr(spec.required)
    {
      flags |= QMC::Required;
    }
    if constexpr(constexpr auto kind = accessor_kind_of(^^Super, p); kind == accessor_kind::overridable)
    {
      flags |= property_flag_named("Virtual");
    }
    else if constexpr(kind == accessor_kind::overriding)
    {
      flags |= property_flag_named("Override");
    }
    if constexpr(is_enum_or_flags(declared_type_of(p)))
    {
      flags |= QMC::EnumOrFlag;
    }
    if constexpr(constexpr auto writer = accessor_for<^^qt::setter_t>(^^Super, p);
                 is_writable(p) and writer != meta::null
                 and identifier_of(writer)
                         == conventional_name_of<^^qt::setter_t>(published_name_of(p)))
    {
      flags |= QMC::StdCppSet;
    }
    constexpr uint notify_id =
        (is_object and spec.notifying()) ? uint(notify_index_of(p)) : uint(-1);
    return QtMocHelpers::PropertyData<property_type>(index_of(published_name_of(p)),
                                                     meta_type_id_of(declared_type_of(p)),
                                                     flags,
                                                     notify_id);
  }

  template <std::size_t I>
  static constexpr auto enumerators_of_enum = define_static_array(meta::enumerators_of(enums[I].keys));

  template <std::size_t I> static consteval auto enum_data_of()
  {
    using enum_type = [:enums[I].type:];
    using data_type = QtMocHelpers::EnumData<enum_type>;

    constexpr auto name  = index_of(identifier_of(enums[I].type));
    constexpr auto alias = index_of(identifier_of(enums[I].keys));

    if constexpr(enumerators_of_enum<I>.size() == 0)
    {
      return data_type(name, alias, 0);
    }
    else
    {
      return [&]<std::size_t... J>(std::index_sequence<J...>)
      {
        const typename data_type::EnumEntry entries[]{
            typename data_type::EnumEntry{int(index_of(identifier_of(enumerators_of_enum<I>[J]))),
                                          [:enumerators_of_enum<I>[J]:]}...
        };
        return data_type(name, alias, 0).add(entries);
      }(std::make_index_sequence<enumerators_of_enum<I>.size()>());
    }
  }

  static consteval auto create_meta_objectdata()
  {
    namespace QMC = QtMocConstants;

    constexpr string_storage<strings> qt_stringData{};

    const auto qt_methods = []<std::size_t... I>(std::index_sequence<I...>)
    {
      return QtMocHelpers::UintData{method_data_of<I>()...};
    }(std::make_index_sequence<method_count>());

    const auto qt_properties = []<std::size_t... I>(std::index_sequence<I...>)
    {
      return QtMocHelpers::UintData{property_data_of<I>()...};
    }(std::make_index_sequence<property_count>());

    const auto qt_classinfo = []<std::size_t... I>(std::index_sequence<I...>)
    {
      if constexpr(classinfo_count == 0)
      {
        return QtMocHelpers::ClassInfos<0>{};
      }
      else
      {
        return QtMocHelpers::ClassInfos<classinfo_count>({
            std::array<uint, 2>{index_of(*classinfo_strings[I * 2]),
                                index_of(*classinfo_strings[I * 2 + 1])}...
        });
      }
    }(std::make_index_sequence<classinfo_count>());

    const auto qt_enums = []<std::size_t... I>(std::index_sequence<I...>)
    {
      return QtMocHelpers::UintData{enum_data_of<I>()...};
    }(std::make_index_sequence<enum_count>());

    QtMocHelpers::UintData qt_constructors{};

    constexpr uint object_flags = is_object ? uint(QMC::MetaObjectFlag{})
                                            : uint(QMC::PropertyAccessInStaticMetaCall);

    using described_type = [:is_enum_scope(^^Super) ? ^^void : ^^Super:];
    return QtMocHelpers::metaObjectData<described_type, Tag>(object_flags,
                                                             qt_stringData,
                                                             qt_methods,
                                                             qt_properties,
                                                             qt_enums,
                                                             qt_constructors,
                                                             qt_classinfo);
  }
};
}
