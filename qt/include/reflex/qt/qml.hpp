#pragma once

/** @file
 *
 * The `QQmlPrivate` traits `qmlRegisterTypesAndRevisions` reads, answered from
 * a `qt::qml` annotation.
 *
 * A singleton and an uncreatable type are decided by
 * `QQmlPrivate::QmlSingleton<T>` and `QQmlPrivate::QmlUncreatable<T>`, not by
 * the class infos in the metatypes document. Both read a nested enumeration and
 * a marker member function that `QML_SINGLETON` and `QML_UNCREATABLE` declare in
 * the class itself, and Qt compares the marker's owning class against `T`, so a
 * CRTP base cannot supply either. Specializing the two traits is what reflex.qt
 * has instead.
 *
 * The header the generated QML registration includes must reach this one, or the
 * class registers as an ordinary creatable type and its `QML.Singleton` class
 * info goes unread. It stays out of `reflex/qt.hpp`, because it pulls in QtQml.
 */

#include <reflex/meta.hpp>
#include <reflex/qt.hpp>
#include <reflex/qt/detail/annotations.hpp>

#include <QtQml/qqmlprivate.h>

namespace reflex::qt::detail
{
/** @brief a reflex.qt class published to QML by a `qt::qml` annotation */
template <typename Super>
concept qml_class =
    meta::is_complete_type(^^Super) and meta::is_class_type(^^Super)
    and (meta::is_subclass_of(^^Super, ^^qt::object, meta::access_context::unchecked())
         or meta::is_subclass_of(^^Super, ^^qt::gadget, meta::access_context::unchecked())
         or qt::adopted<Super>)
    and meta::has_annotation(^^Super, ^^qt::qml);

/** @brief a `qml_class` whose annotation asks for a QML singleton */
template <typename Super>
concept qml_singleton_class = qml_class<Super> and qml_spec_of(^^Super).singleton;

/** @brief a `qml_class` whose annotation gives a reason QML may not create it */
template <typename Super>
concept qml_uncreatable_class =
    qml_class<Super> and not(*qml_spec_of(^^Super).uncreatable).empty();

/** @brief what QML's `StaticMetaObject` answers for an adopted @p Super */
template <typename Super> struct adopted_static_meta_object
{
  static const QMetaObject* staticMetaObject()
  {
    return &adopted_meta_object<Super>;
  }
};
}

QT_BEGIN_NAMESPACE
namespace QQmlPrivate
{
template <typename Super>
  requires reflex::qt::detail::qml_singleton_class<Super>
struct QmlSingleton<Super>
{
  static constexpr bool Value = true;
};

template <typename Super>
  requires reflex::qt::detail::qml_uncreatable_class<Super>
struct QmlUncreatable<Super>
{
  static constexpr bool Value = true;
};

/** @brief hands QML the metaobject an adopted type keeps outside itself
 *
 * Qt's own specialization is keyed on `decltype(T::staticMetaObject)`, which an
 * adopted type does not declare. One that inherits it from a base matches both,
 * and goes to the next specialization.
 */
template <typename Super>
  requires(reflex::qt::adopted<Super> and not requires { Super::staticMetaObject; })
struct StaticMetaObject<Super, void> : reflex::qt::detail::adopted_static_meta_object<Super>
{
};

/** @brief the same for an adopted type over a reflex.qt or a moc gadget
 *
 * It repeats the argument of Qt's own specialization, which names the base's
 * metaobject, so the constraint alone makes it win.
 */
template <typename Super>
  requires reflex::qt::adopted<Super>
struct StaticMetaObject<Super, std::void_t<decltype(Super::staticMetaObject)>>
    : reflex::qt::detail::adopted_static_meta_object<Super>
{
};
}
QT_END_NAMESPACE
