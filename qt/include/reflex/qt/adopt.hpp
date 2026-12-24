#pragma once

/** @file
 *
 * Publishes a struct to Qt as a gadget without deriving `qt::gadget<T>`. The
 * annotation is enough on a struct, or on a class template:
 *
 * ```cpp
 * struct [[= reflex::qt::publish]] vec2 { [[= reflex::qt::prop{}]] int x = 0; };
 * ```
 *
 * It is read from the definition, so a query of `adopted<T>` while `T` is only
 * forward-declared answers `false` and keeps answering it.
 *
 * `make_gadget` is for a type whose definition cannot be changed: a third-party
 * one, or one a generator writes.
 *
 * ```cpp
 * struct point { int x = 0; int y = 0; };
 *
 * consteval { reflex::qt::make_gadget(^^point); }
 * ```
 *
 * Its mark is a specialization of a template declared and never defined,
 * completed by `define_aggregate`, and read back through @ref adopted. Two
 * rules come with the block:
 *
 * - the consteval block sits at global scope, because a specialization has to
 *   be declared in a namespace enclosing the template it specializes, and the
 *   marker template is one of reflex.qt's own
 * - the block precedes every query of `adopted<T>` for the same type, which a
 *   published struct deriving @p T makes when it is looked at, because
 *   the variable template's value is cached from its first instantiation, so a
 *   later mark would be lost, and `make_gadget` refuses it
 *
 * An adopted struct publishes what a gadget publishes, minus what an
 * annotation carries: a property still needs `[[= qt::prop{}]]`, so a type
 * whose definition is genuinely out of reach is adopted for its metatype and
 * its class name rather than for a property table.
 *
 * `qt::object` has no counterpart here. `metaObject()`, `qt_metacast` and
 * `qt_metacall` are virtual overrides and a real `QObject` base, and nothing
 * outside a class body supplies those.
 */

#include <reflex/const_check.hpp>
#include <reflex/meta.hpp>
#include <reflex/qt/detail/annotations.hpp>
#include <reflex/qt/detail/gadget_impl.hpp>
#include <reflex/qt/detail/version.hpp>

#include <QtCore/qmetaobject.h>
#include <QtCore/qmetatype.h>

#include <string>
#include <type_traits>

namespace reflex::qt
{
namespace detail
{
template <typename T> struct adopted_marker;

consteval void mark_adopted(meta::info T)
{
  define_aggregate(substitute(^^adopted_marker, {T}), {});
}

/** @brief whether @p T is a complete, unqualified class carrying `qt::publish` */
consteval bool is_annotated_gadget(meta::info T)
{
  return meta::is_class_type(T) and meta::remove_cv(T) == T and meta::is_complete_type(T)
     and meta::has_annotation(T, ^^qt::publish_t) and validate_publish(T);
}
}

/** @brief whether `qt::publish` or `make_gadget` has published @p T to Qt */
template <typename T>
constexpr bool adopted = meta::is_complete_type(substitute(^^detail::adopted_marker, {^^T}))
                      or detail::is_annotated_gadget(^^T);

/** @brief whether `qt::publish` or `make_gadget` has published the type @p T to Qt */
consteval bool is_adopted(meta::info T)
{
  return meta::is_type(T) and not meta::is_type_alias(T) and meta::is_class_type(T)
     and meta::is_complete_type(T) and extract<bool>(substitute(^^adopted, {T}));
}

/** @brief Publishes the class @p T to Qt as a gadget.
 *
 * One published class that @p T inherits publicly becomes its superclass for Qt.
 *
 * @throws std::meta::exception when @p T is not a complete class type, names
 *         itself in a reflex.qt base, derives a `QObject`, inherits two published
 *         classes, or inherits an unpublished one that declares something for Qt,
 *         or when `adopted<T>` was asked for before.
 */
consteval void make_gadget(meta::info T)
{
  REFLEX_META_CHECK(meta::is_type(T) and not meta::is_type_alias(T) and meta::is_class_type(T)
                        and meta::is_complete_type(T),
                    std::string{meta::display_string_of(T)}
                        + " is not a complete class type and cannot be adopted as a gadget",
                    T);
  detail::check_adoptable(T, "make_gadget");
  detail::mark_adopted(T);
  REFLEX_META_CHECK(is_adopted(T),
                    std::string{meta::display_string_of(T)}
                        + " was looked at before make_gadget, which then has no effect; move the "
                          "consteval block right under the definition, before anything asks about "
                          "it or about a struct deriving it",
                    T);
}

/** @brief the `QMetaObject` of an adopted @p T, where a gadget carries its own */
template <typename T>
  requires adopted<T>
inline const QMetaObject adopted_meta_object = detail::gadget_impl<T>::metaObject();

template <typename T> constexpr QMetaObject::SuperData detail::super_data_of()
{
  if constexpr(adopted<T>)
  {
    return QMetaObject::SuperData::link<adopted_meta_object<T>>();
  }
  else
  {
    return QMetaObject::SuperData::link<T::staticMetaObject>();
  }
}

/** @brief the `QMetaObject` of @p T, adopted or deriving a reflex.qt base */
template <typename T> const QMetaObject& meta_object_of()
{
  static_assert(detail::declarations_seen<T>);
  if constexpr(adopted<T>)
  {
    return adopted_meta_object<T>;
  }
  else
  {
    return T::staticMetaObject;
  }
}

namespace detail
{
/** @brief what Qt's `MetaObjectForType` answers for an adopted @p T */
template <typename T> struct adopted_meta_object_for
{
  static constexpr const QMetaObject* value()
  {
    return &adopted_meta_object<T>;
  }

  static constexpr const QMetaObject* metaObjectFunction(const QtPrivate::QMetaTypeInterface*)
  {
    return value();
  }
};
}
}

QT_BEGIN_NAMESPACE
namespace QtPrivate
{
/** @brief points Qt at the metaobject an adopted type keeps outside itself
 *
 * `IsGadgetHelper` is deliberately left unclaimed for an adopted type. Claiming
 * it makes Qt's own `MetaObjectForType` partial specialization match, and that
 * one hardwires `&T::staticMetaObject`, which an adopted type does not have.
 * A base with a `staticMetaObject` claims it all the same, and the next
 * specialization answers for that one.
 */
template <typename T>
  requires(reflex::qt::adopted<T> and not IsGadgetHelper<T>::IsGadgetOrDerivedFrom)
struct MetaObjectForType<T, void> : reflex::qt::detail::adopted_meta_object_for<T>
{
};

/** @brief the same for an adopted type over a reflex.qt or a moc gadget
 *
 * Qt's own specialization matches too and names the base's metaobject. This one
 * repeats its argument to the letter, so the constraint alone makes it win.
 */
template <typename T>
  requires reflex::qt::adopted<T>
struct MetaObjectForType<T, std::enable_if_t<
    std::disjunction_v<
        std::bool_constant<IsGadgetHelper<T>::IsGadgetOrDerivedFrom>,
        std::is_base_of<QObject, T>
    >
>> : reflex::qt::detail::adopted_meta_object_for<T>
{
};

/** @brief the same for a pointer to such a type */
template <typename T>
  requires reflex::qt::adopted<std::remove_cv_t<std::remove_pointer_t<T>>>
struct MetaObjectForType<T, typename std::enable_if<IsPointerToGadgetHelper<T>::IsGadgetOrDerivedFrom>::type>
    : reflex::qt::detail::adopted_meta_object_for<std::remove_cv_t<std::remove_pointer_t<T>>>
{
};

/** @brief stops at a class, or a pointer to one, whose declarations Qt would not see
 *
 * Qt would take the metaobject of its base for its own.
 */
template <typename T>
  requires reflex::qt::detail::loses_declarations<T>
struct QMetaTypeInterfaceWrapper<T>
{
  static_assert(reflex::qt::detail::declarations_seen<std::remove_pointer_t<T>>);
};

/** @brief restores the `QMetaType::IsGadget` flag `IsGadgetHelper` would carry
 *
 * The flag is what a QML value type turns on: `QQmlTypePrivate` hands back no
 * metaobject without it. Its only source is `QMetaTypeForType<T>::flags()`,
 * guarded by the one trait an adopted type must leave unclaimed, so the
 * interface object is re-listed here with the flag set. Every field but
 * `flags` and `metaObjectFn` delegates to the same helper Qt's own body
 * delegates to.
 */
template <typename T>
  requires reflex::qt::adopted<T>
struct QMetaTypeInterfaceWrapper<T>
{
  static_assert(QMetaTypeInterface::CurrentRevision == 1,
                "QMetaTypeInterface gained a field; reflex.qt re-lists the aggregate for an "
                "adopted gadget and has to follow");
  static_assert(BuiltinMetaType<T>::value == 0,
                "an adopted gadget cannot also be one of Qt's built-in types");

  static constexpr bool IsConstMetaTypeInterface = false;
  using InterfaceType                            = NonConstMetaTypeInterface;

  static inline InterfaceType metaType = {
      .revision         = QMetaTypeInterface::CurrentRevision,
      .alignment        = alignof(T),
      .size             = sizeof(T),
      .flags            = QMetaTypeForType<T>::flags() | uint(QMetaType::IsGadget),
      .typeId           = {BuiltinMetaType<T>::value},
      .metaObjectFn     = MetaObjectForType<T>::metaObjectFunction,
      .name             = QMetaTypeForType<T>::getName(),
      .defaultCtr       = QMetaTypeForType<T>::getDefaultCtr(),
      .copyCtr          = QMetaTypeForType<T>::getCopyCtr(),
      .moveCtr          = QMetaTypeForType<T>::getMoveCtr(),
      .dtor             = QMetaTypeForType<T>::getDtor(),
      .equals           = QEqualityOperatorForType<T>::equals,
      .lessThan         = QLessThanOperatorForType<T>::lessThan,
      .debugStream      = QDebugStreamOperatorForType<T>::debugStream,
      .dataStreamOut    = QDataStreamOperatorForType<T>::dataStreamOut,
      .dataStreamIn     = QDataStreamOperatorForType<T>::dataStreamIn,
      .legacyRegisterOp = QMetaTypeForType<T>::getLegacyRegister(),
  };
};
}
QT_END_NAMESPACE
