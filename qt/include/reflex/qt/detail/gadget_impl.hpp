#pragma once

#include <reflex/meta.hpp>
#include <reflex/qt/access.hpp>
#include <reflex/qt/detail/meta_strings.hpp>

#include <QtCore/qmetaobject.h>
#include <QtCore/qmetatype.h>
#include <QtCore/qobjectdefs.h>

#include <cstddef>
#include <cstring>
#include <ranges>
#include <utility>

namespace reflex::qt::detail
{
/** @brief matches an `IndexOfMethod` candidate against a notify signal
 *
 * `QtMocHelpers::indexOfMethod` reads `_a[1]` as an object of the type it is
 * given. A notify signal is named by its member function, twice the size of the
 * pointer to data member a signal or a property is, so reading one where the
 * caller stored the other runs off the end of the caller's object. Only the
 * leading word is compared here, which is in bounds for either. It holds an
 * address for the function and an offset for the member.
 */
template <typename Notifier> inline bool index_of_notifier(void** a, Notifier notifier, int index) noexcept
{
  const void* candidate = nullptr;
  const void* target    = nullptr;
  std::memcpy(&candidate, a[1], sizeof(candidate));
  std::memcpy(&target, &notifier, sizeof(target));
  if(candidate != target)
  {
    return false;
  }
  *static_cast<int*>(a[0]) = index;
  return true;
}

/** @brief @p index of a method, counted from the first of `QObject`, as a base is told of it
 *
 * Qt asks a class for the index of a signal, then its bases for as long as the
 * answer is negative. Only the class knows the member functions it adds for the
 * signals it inherits, and only the base may answer the index. So the class
 * leaves this number behind, below the -1 that stands for no answer.
 */
constexpr int encoded_method_index(int index)
{
  return -2 - index;
}

/** @brief answers for @p meta_object the index a derived class left behind
 *
 * This leans on a private contract of Qt. `QObject::connect`, `disconnect` and
 * `QMetaMethod::fromSignal` ask the base after the class while the index is
 * negative, and hand every class the same variable without setting it back to
 * -1. Were it set back, `connect` would warn "signal not found" at run time and
 * nothing would fail to compile.
 *
 * @return whether there was one, for this class or for a base of it
 */
inline bool take_encoded_index(void** a, QMetaObject const& meta_object, int method_count) noexcept
{
  int& index = *static_cast<int*>(a[0]);
  if(index >= -1)
  {
    return false;
  }
  const int local = encoded_method_index(index) - meta_object.methodOffset();
  if(local >= 0 and local < method_count)
  {
    index = local;
  }
  return true;
}

/** @brief links the metaobject of the published class @p T, wherever it is kept */
template <typename T> constexpr QMetaObject::SuperData super_data_of();

/** @brief the `QMetaObject` of @p Super and the dispatcher it points at */
template <typename Super> struct gadget_impl
{
  struct tag
  {
  };

  using strings = meta_strings<tag, Super>;

  template <typename MetaObjectTagType> static consteval auto qt_create_metaobjectdata()
  {
    return meta_strings<MetaObjectTagType, Super>::create_meta_objectdata();
  }

  template <typename MetaObjectTagType>
  static constexpr inline auto qt_staticMetaObjectContent =
      qt_create_metaobjectdata<MetaObjectTagType>();
  template <typename MetaObjectTagType>
  static constexpr inline auto qt_staticMetaObjectStaticContent =
      qt_staticMetaObjectContent<MetaObjectTagType>.staticData;
  template <typename MetaObjectTagType>
  static constexpr inline auto qt_staticMetaObjectRelocatingContent =
      qt_staticMetaObjectContent<MetaObjectTagType>.relocatingData;

  static constexpr const char* class_name()
  {
    return qt_staticMetaObjectStaticContent<tag>.strings;
  }

  static constexpr QMetaObject::SuperData superdata()
  {
    if constexpr(strings::is_object)
    {
      return QMetaObject::SuperData::link<Super::parent_type::staticMetaObject>();
    }
    else if constexpr(constexpr auto base = linked_base_of(^^Super); base != meta::null)
    {
      return super_data_of<typename[:base:]>();
    }
    else
    {
      return nullptr;
    }
  }

  static constexpr QMetaObject metaObject()
  {
    return {
        {superdata(),
         qt_staticMetaObjectStaticContent<tag>.stringdata,
         qt_staticMetaObjectStaticContent<tag>.data,
         qt_static_metacall,
         nullptr,
         qt_staticMetaObjectRelocatingContent<tag>.metaTypes,
         nullptr}
    };
  }

  static constexpr Super* recover(QObject* o)
  {
    if constexpr(strings::is_object)
    {
      return static_cast<Super*>(o);
    }
    else
    {
      return reinterpret_cast<Super*>(o);
    }
  }

  template <meta::info Member, std::size_t N> static void invoke(Super* self, void** args)
  {
    static constexpr auto parameters = define_static_array(parameters_of(call_function_of(Member)));

    const auto call = [&]<std::size_t... I>(std::index_sequence<I...>) -> decltype(auto)
    {
      return qt::access<Super>::template call<Member>(
          *self,
          *reinterpret_cast<typename[:meta::remove_cvref(type_of(parameters[I])):]*>(args[I + 1])...);
    };

    constexpr auto return_type = call_return_type_of(Member);
    if constexpr(return_type == ^^void)
    {
      call(std::make_index_sequence<N>());
    }
    else
    {
      using return_value_type = [:return_type:];
      return_value_type value = call(std::make_index_sequence<N>());
      if(args[0])
      {
        *reinterpret_cast<return_value_type*>(args[0]) = std::move(value);
      }
    }
  }

  [[gnu::noinline]] static void qt_static_metacall(QObject* o, QMetaObject::Call c, int id, void** a)
  {
    [[maybe_unused]] auto* self = recover(o);

    if(c == QMetaObject::InvokeMetaMethod)
    {
      template for(constexpr auto i : std::views::iota(0uz, strings::method_count))
      {
        if(int(i) == id)
        {
          if constexpr(strings::methods[i].kind == method_kind::notifier)
          {
            void* args[] = {nullptr, strings::methods[i].arity == 0 ? nullptr : a[1]};
            QMetaObject::activate(self, &Super::staticMetaObject, int(i), args);
          }
          else
          {
            invoke<strings::methods[i].member, strings::methods[i].arity>(self, a);
          }
          return;
        }
      }
    }
    else if(c == QMetaObject::IndexOfMethod)
    {
      if constexpr(strings::is_object)
      {
        if(take_encoded_index(a, Super::staticMetaObject, int(strings::method_count)))
        {
          return;
        }
        template for(constexpr auto p : define_static_array(inherited_notified_of(^^Super)))
        {
          using owner           = [:parent_of(p):];
          constexpr auto signal = gadget_impl<owner>::strings::generated_index_of(p);
          if(index_of_notifier(
                 a, &Super::template propertyChanged<constant_string{published_name_of(p)}>, -1))
          {
            *static_cast<int*>(a[0]) =
                encoded_method_index(owner::staticMetaObject.methodOffset() + int(signal));
            return;
          }
        }
        template for(constexpr auto i : std::views::iota(0uz, strings::method_count))
        {
          if constexpr(strings::methods[i].kind == method_kind::signal_member
                       and not strings::methods[i].cloned)
          {
            if(QtMocHelpers::indexOfMethod(
                   a,
                   qt::access<Super>::template pointer<strings::methods[i].member>(),
                   int(i)))
            {
              return;
            }
            template for(constexpr auto p : strings::properties)
            {
              if constexpr(notifier_for(p) == strings::methods[i].member
                           and (observed_through_member(p) or observed_through_getter(p)))
              {
                if(index_of_notifier(a, qt::access<Super>::template pointer<p>(), int(i)))
                {
                  return;
                }
              }
            }
          }
          else if constexpr(strings::methods[i].kind == method_kind::notifier)
          {
            constexpr auto notifier =
                &Super::template propertyChanged<constant_string{
                    published_name_of(strings::methods[i].member)}>;
            if(index_of_notifier(a, notifier, int(i)))
            {
              return;
            }
            if constexpr(is_backed(strings::methods[i].member)
                             ? strings::methods[i].arity == 1
                             : observed_through_getter(strings::methods[i].member))
            {
              if(index_of_notifier(
                     a, qt::access<Super>::template pointer<strings::methods[i].member>(), int(i)))
              {
                return;
              }
            }
          }
        }
      }
    }
    else if(c == QMetaObject::ReadProperty)
    {
      template for(constexpr auto i : std::views::iota(0uz, strings::property_count))
      {
        if constexpr(property_spec_of(strings::properties[i]).read)
        {
          if(int(i) == id)
          {
            using property_type = [:property_type_of(strings::properties[i]):];
            *reinterpret_cast<property_type*>(a[0]) =
                read_property<Super, strings::properties[i]>(*self);
            return;
          }
        }
      }
    }
    else if(c == QMetaObject::WriteProperty)
    {
      template for(constexpr auto i : std::views::iota(0uz, strings::property_count))
      {
        if constexpr(is_writable(strings::properties[i]))
        {
          if(int(i) == id)
          {
            using property_type = [:property_type_of(strings::properties[i]):];
            write_property<Super, strings::properties[i]>(*self,
                                                          *reinterpret_cast<property_type*>(a[0]));
            return;
          }
        }
      }
    }
    else if(c == QMetaObject::ResetProperty)
    {
      template for(constexpr auto i : std::views::iota(0uz, strings::property_count))
      {
        if constexpr(is_resettable(strings::properties[i]))
        {
          if(int(i) == id)
          {
            reset_property<Super, strings::properties[i]>(*self);
            return;
          }
        }
      }
    }

    // moc emits no arm for either on 6.10.2 and 6.11.1: a property's and a
    // method argument's metatype reach Qt through the QMetaObject's metatype
    // array, and moc never calls qRegisterMetaType. Kept for an older Qt
    // reached through REFLEX_QT_ALLOW_UNTESTED_QT, where neither was measured.

#if QT_VERSION < QT_VERSION_CHECK(6, 10, 0)

    else if(c == QMetaObject::RegisterPropertyMetaType)
    {
      *reinterpret_cast<int*>(a[0]) = -1;
      template for(constexpr auto i : std::views::iota(0uz, strings::property_count))
      {
        if(int(i) == id)
        {
          using property_type           = [:property_type_of(strings::properties[i]):];
          *reinterpret_cast<int*>(a[0]) = qRegisterMetaType<property_type>();
          return;
        }
      }
    }
    else if(c == QMetaObject::RegisterMethodArgumentMetaType)
    {
      auto* result = reinterpret_cast<QMetaType*>(a[0]);
      *result      = QMetaType();

      template for(constexpr auto i : std::views::iota(0uz, strings::method_count))
      {
        if(int(i) == id)
        {
          if constexpr(strings::methods[i].kind != method_kind::notifier)
          {
            static constexpr auto parameters =
                define_static_array(parameters_of(call_function_of(strings::methods[i].member)));
            const auto argument = *reinterpret_cast<int*>(a[1]);
            template for(constexpr auto j : std::views::iota(0uz, parameters.size()))
            {
              if(int(j) == argument)
              {
                using parameter_type = [:meta::remove_cvref(type_of(parameters[j])):];
                *result              = QMetaType::fromType<parameter_type>();
                return;
              }
            }
          }
          return;
        }
      }
    }
#endif
  }
};
}
