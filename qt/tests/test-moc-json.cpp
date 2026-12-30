#include "moc-mirror.hpp"
#include "moc-pair.hpp"

#include <reflex/const_check.hpp>
#include <reflex/qt/moc/export.hpp>

#include <doctest/doctest.h>

#include <QtCore/QMetaClassInfo>
#include <QtCore/QMetaEnum>
#include <QtCore/QMetaMethod>
#include <QtCore/QMetaProperty>

#include <algorithm>
#include <filesystem>
#include <format>
#include <source_location>
#include <string>
#include <string_view>
#include <vector>

namespace moc = reflex::qt::moc;
namespace qt  = reflex::qt;

struct dot : qt::gadget<dot>
{
  [[= qt::prop{}]] int x = 0;

  [[= qt::invocable]] int twice() const
  {
    return 2 * x;
  }
};

struct palette : qt::object<palette>
{
  enum class Mode
  {
    Fast,
    Slow
  };

  enum Option
  {
    NoOption = 0,
    First    = 1,
    Second   = 2
  };

  using Options = QFlags<Option>;

  [[= qt::prop{}]] Options opts;
};

REFLEX_QT_MODULE(pair_types, m)
{
  m.expose<twin>();
}

REFLEX_QT_MODULE(empty_types, m)
{
  (void)m;
}

TEST_CASE("an empty module produces a valid document with no class in it")
{
  CHECK(moc::metatypes_of<empty_types>().empty());
  CHECK_EQ(moc::format_metatypes<empty_types>(), "[]");
}

TEST_CASE("the document names the header, the schema revision and one entry per header")
{
  const auto document = moc::metatypes_of<pair_types>();

  REQUIRE_EQ(document.size(), 1u);
  CHECK_EQ(document.front().outputRevision, 69);
  CHECK_EQ(document.front().outputRevision, moc::output_revision);
  CHECK(std::string_view{document.front().inputFile}.ends_with("moc-pair.hpp"));
  REQUIRE_EQ(document.front().classes.size(), 1u);
}

TEST_CASE("include_roots shortens inputFile to what qmltyperegistrar can include")
{
  const auto here = std::filesystem::weakly_canonical(
                        std::filesystem::path{std::source_location::current().file_name()})
                        .parent_path();
  const auto full = moc::metatypes_of<pair_types>().front().inputFile;

  CHECK_EQ(full, (here / "moc-pair.hpp").generic_string());
  CHECK_EQ(moc::metatypes_of<pair_types>({{here}}).front().inputFile, "moc-pair.hpp");
  CHECK_EQ(moc::metatypes_of<pair_types>({{here.parent_path()}}).front().inputFile,
           "tests/moc-pair.hpp");
  CHECK_EQ(moc::metatypes_of<pair_types>({{here.parent_path().parent_path()}}).front().inputFile,
           "qt/tests/moc-pair.hpp");
  CHECK_EQ(moc::metatypes_of<pair_types>({{"/nowhere"}}).front().inputFile, full);
}

TEST_CASE("a class describes itself the way moc describes its Q_OBJECT mirror")
{
  const auto described = moc::describe<twin>();

  CHECK_EQ(described.className, "twin");
  CHECK_EQ(described.qualifiedClassName, "twin");
  CHECK(described.object.has_value());
  CHECK_FALSE(described.gadget.has_value());

  REQUIRE_EQ(described.superClasses.size(), 1u);
  CHECK_EQ(described.superClasses.front().access, "public");
  CHECK_EQ(described.superClasses.front().name, "QObject");

  REQUIRE_EQ(described.classInfos.size(), 2u);
  CHECK_EQ(described.classInfos[0].name, "QML.Element");
  CHECK_EQ(described.classInfos[0].value, "auto");
  CHECK_EQ(described.classInfos[1].name, "author");
  CHECK_EQ(described.classInfos[1].value, "reflex");

  REQUIRE_EQ(described.enums.size(), 2u);
  CHECK_EQ(described.enums.front().name, "Mode");
  CHECK_FALSE(described.enums.front().isFlag);
  CHECK_FALSE(described.enums.front().isClass);
  CHECK_FALSE(described.enums.front().alias.has_value());
  CHECK_FALSE(described.enums.front().type.has_value());
  CHECK_EQ(described.enums.front().values, std::vector<std::string>{"Fast", "Slow"});

  CHECK_EQ(described.enums.back().name, "Level");
  CHECK(described.enums.back().isClass);
  CHECK_EQ(described.enums.back().type, "uchar");

  REQUIRE_EQ(described.properties.size(), 6u);

  SUBCASE("an accessor pair is read and write, never member")
  {
    auto const& count = described.properties[0];
    CHECK_EQ(count.name, "count");
    CHECK_EQ(count.index, 0);
    CHECK_EQ(count.type, "int");
    CHECK_EQ(count.read, "getCount");
    CHECK_EQ(count.write, "setCount");
    CHECK_EQ(count.notify, "countChanged");
    CHECK_FALSE(count.member.has_value());
  }

  SUBCASE("a bare property is member, since a member is what Qt writes through")
  {
    auto const& extra = described.properties[1];
    CHECK_EQ(extra.name, "extra");
    CHECK_EQ(extra.member, "extra");
    CHECK_EQ(extra.notify, "extraChanged");

    const auto notifier = std::ranges::find(
        described.signal_methods, std::string{"extraChanged"}, &moc::method_meta::name);
    REQUIRE(notifier != described.signal_methods.end());
    REQUIRE_EQ(notifier->arguments.size(), 1u);
    CHECK_FALSE(notifier->arguments.front().name.has_value());
    CHECK_EQ(notifier->arguments.front().type, "int");
    CHECK_FALSE(extra.read.has_value());
    CHECK_FALSE(extra.write.has_value());
  }

  SUBCASE("a constant property neither writes nor notifies")
  {
    auto const& title = described.properties[2];
    CHECK_EQ(title.name, "title");
    CHECK_EQ(title.type, "QString");
    CHECK(title.constant);
    CHECK_EQ(title.read, "getTitle");
    CHECK_FALSE(title.member.has_value());
    CHECK_FALSE(title.write.has_value());
    CHECK_FALSE(title.notify.has_value());
  }

  SUBCASE("an enum property carries the qualified type name, and its own flags")
  {
    auto const& mode = described.properties[3];
    CHECK_EQ(mode.name, "mode");
    CHECK_EQ(mode.type, "twin::Mode");
    CHECK(mode.final);
    CHECK(mode.required);
    CHECK_FALSE(mode.constant);
    CHECK_EQ(mode.member, "mode");
  }

  SUBCASE("a constant property with no getter still names the member it reads")
  {
    auto const& fixed = described.properties[4];
    CHECK_EQ(fixed.name, "fixed");
    CHECK(fixed.constant);
    CHECK_EQ(fixed.member, "fixed");
    CHECK_FALSE(fixed.read.has_value());
    CHECK_FALSE(fixed.write.has_value());
    CHECK_FALSE(fixed.notify.has_value());
  }

  SUBCASE("a QFlags alias the class does not declare keeps its own name")
  {
    auto const& align = described.properties[5];
    CHECK_EQ(align.name, "align");
    CHECK_EQ(align.type, "Qt::Alignment");
    CHECK_EQ(align.member, "align");
    CHECK_EQ(align.notify, "alignChanged");
  }

  SUBCASE("the method indices are the metaobject's own, notifiers included")
  {
    REQUIRE_EQ(described.signal_methods.size(), 6u);
    CHECK_EQ(described.signal_methods[0].name, "bumped");
    CHECK_EQ(described.signal_methods[0].index, 0);
    CHECK_EQ(described.signal_methods[1].name, "nudged");
    CHECK_EQ(described.signal_methods[2].name, "countChanged");
    CHECK_EQ(described.signal_methods[3].name, "extraChanged");
    CHECK_EQ(described.signal_methods[4].name, "modeChanged");
    CHECK_EQ(described.signal_methods[4].index, 4);
    CHECK_EQ(described.signal_methods[5].name, "alignChanged");

    REQUIRE_EQ(described.slot_methods.size(), 2u);
    CHECK_EQ(described.slot_methods[0].name, "increment");
    CHECK_EQ(described.slot_methods[0].index, 6);
    CHECK_EQ(described.slot_methods[0].access, "public");
    CHECK_EQ(described.slot_methods[1].name, "hidden");
    CHECK_EQ(described.slot_methods[1].access, "private");

    REQUIRE_EQ(described.methods.size(), 2u);
    CHECK_EQ(described.methods[0].name, "caption");
    CHECK_EQ(described.methods[0].index, 8);
    CHECK_EQ(described.methods[0].returnType, "QString");
    CHECK_EQ(described.methods[0].isConst, true);
    CHECK_EQ(described.methods[1].name, "reset");
    CHECK_EQ(described.methods[1].returnType, "void");
    CHECK_FALSE(described.methods[1].isConst.has_value());
  }

  SUBCASE("a private signal is described public, a private slot stays private")
  {
    CHECK_EQ(described.signal_methods[1].name, "nudged");
    CHECK_EQ(described.signal_methods[1].access, "public");
    CHECK_EQ(described.slot_methods[1].name, "hidden");
    CHECK_EQ(described.slot_methods[1].access, "private");
  }

  SUBCASE("a slot parameter keeps its name, a signal argument has none to keep")
  {
    REQUIRE_EQ(described.slot_methods[0].arguments.size(), 1u);
    CHECK_EQ(described.slot_methods[0].arguments.front().name, "by");
    CHECK_EQ(described.slot_methods[0].arguments.front().type, "int");

    REQUIRE_EQ(described.signal_methods[0].arguments.size(), 1u);
    CHECK_FALSE(described.signal_methods[0].arguments.front().name.has_value());
    CHECK_EQ(described.signal_methods[0].arguments.front().type, "int");
  }
}

TEST_CASE("an absent field is left out of the JSON rather than written as null")
{
  const auto json = moc::format_metatypes<pair_types>();

  CHECK_EQ(json.find("null"), std::string::npos);
  CHECK_EQ(json.find("\"arguments\":[]"), std::string::npos);
  CHECK_EQ(json.find("\"enums\":[]"), std::string::npos);
  CHECK_EQ(json.find("\"gadget\""), std::string::npos);
  CHECK_NE(json.find("\"object\":true"), std::string::npos);
  CHECK_NE(json.find("\"outputRevision\":69"), std::string::npos);
}

TEST_CASE("the field names moc's schema reserves survive the C++ spelling")
{
  const auto json = moc::format_metatypes<pair_types>();

  CHECK_NE(json.find("\"signals\":["), std::string::npos);
  CHECK_NE(json.find("\"slots\":["), std::string::npos);
  if constexpr(moc::detail::moc_accessor_kind.has_value())
  {
    CHECK_NE(json.find("\"virtual\":false"), std::string::npos);
    CHECK_NE(json.find("\"override\":false"), std::string::npos);
  }
  else
  {
    CHECK_EQ(json.find("\"virtual\""), std::string::npos);
    CHECK_EQ(json.find("\"override\""), std::string::npos);
  }
  CHECK_EQ(json.find("signal_methods"), std::string::npos);
  CHECK_EQ(json.find("virtual_"), std::string::npos);
}

TEST_CASE("a gadget says gadget, and names no superclass")
{
  const auto described = moc::describe<dot>();

  CHECK(described.gadget.has_value());
  CHECK_FALSE(described.object.has_value());
  CHECK(described.superClasses.empty());
  CHECK(described.signal_methods.empty());
  CHECK(described.slot_methods.empty());
  REQUIRE_EQ(described.properties.size(), 1u);
  CHECK_EQ(described.properties.front().member, "x");
  CHECK_FALSE(described.properties.front().notify.has_value());
  REQUIRE_EQ(described.methods.size(), 1u);
  CHECK_EQ(described.methods.front().name, "twice");
  CHECK_EQ(described.methods.front().returnType, "int");
}

TEST_CASE("a flags alias is described by its own name and the enumeration it aliases")
{
  const auto described = moc::describe<palette>();

  REQUIRE_EQ(described.enums.size(), 3u);

  auto const& scoped = described.enums[0];
  CHECK_EQ(scoped.name, "Mode");
  CHECK(scoped.isClass);
  CHECK_FALSE(scoped.isFlag);

  auto const& plain = described.enums[1];
  CHECK_EQ(plain.name, "Option");
  CHECK_FALSE(plain.isFlag);
  CHECK_FALSE(plain.alias.has_value());

  auto const& flags = described.enums[2];
  CHECK_EQ(flags.name, "Options");
  CHECK(flags.isFlag);
  CHECK_EQ(flags.alias, "Option");
  CHECK_EQ(flags.values, std::vector<std::string>{"NoOption", "First", "Second"});

  REQUIRE_EQ(described.properties.size(), 1u);
  CHECK_EQ(described.properties.front().type, "palette::Options");
}

static auto folded(char const* text) -> std::string
{
  std::string out{text};
  for(std::string_view owner : {"mirror", "twin"})
  {
    for(auto at = out.find(owner); at != std::string::npos; at = out.find(owner))
    {
      out.replace(at, owner.size(), "CLASS");
    }
  }
  return out;
}

static auto class_info_rows(QMetaObject const& meta) -> std::vector<std::string>
{
  std::vector<std::string> rows;
  for(int i = meta.classInfoOffset(); i < meta.classInfoCount(); ++i)
  {
    rows.push_back(std::format("{} = {}", meta.classInfo(i).name(), meta.classInfo(i).value()));
  }
  return rows;
}

static auto method_rows(QMetaObject const& meta) -> std::vector<std::string>
{
  std::vector<std::string> rows;
  for(int i = meta.methodOffset(); i < meta.methodCount(); ++i)
  {
    const QMetaMethod method = meta.method(i);
    rows.push_back(std::format("{} {} {} {}",
                               static_cast<int>(method.methodType()),
                               static_cast<int>(method.access()),
                               folded(method.typeName()),
                               folded(method.methodSignature().constData())));
  }
  return rows;
}

/** @brief @p rows with the class prefix off a leading argument, see `mirror_flags` */
static auto unqualified_notifiers(std::vector<std::string> rows, std::string_view qualified)
    -> std::vector<std::string>
{
  for(auto& row : rows)
  {
    if(const auto at = row.find(qualified); at != std::string::npos)
    {
      row.erase(at + 1, qualified.size() - 1);
    }
  }
  return rows;
}

/** @brief the raw flags, for those `QMetaProperty` has no question for */
static auto property_flags(QMetaObject const& meta) -> std::vector<uint>
{
  constexpr int count_at = 6;
  constexpr int data_at  = 7;
  constexpr int fields   = 5;
  constexpr int flags_at = 2;

  std::vector<uint> flags;
  for(uint i = 0; i < meta.d.data[count_at]; ++i)
  {
    flags.push_back(meta.d.data[meta.d.data[data_at] + fields * i + flags_at]);
  }
  return flags;
}

static auto property_rows(QMetaObject const& meta) -> std::vector<std::string>
{
  std::vector<std::string> rows;
  for(int i = meta.propertyOffset(); i < meta.propertyCount(); ++i)
  {
    const QMetaProperty property = meta.property(i);
    rows.push_back(std::format(
        "{} : {} r{} w{} c{} f{} q{} n{} s{} d{} u{} b{} x{}",
        property.name(),
        folded(property.typeName()),
        property.isReadable(),
        property.isWritable(),
        property.isConstant(),
        property.isFinal(),
        property.isRequired(),
        property.hasNotifySignal()
            ? folded(property.notifySignal().methodSignature().constData())
            : std::string{"-"},
        property.isStored(),
        property.isDesignable(),
        property.isUser(),
        property.isBindable(),
        property.hasStdCppSet()));
  }
  return rows;
}

static auto enum_rows(QMetaObject const& meta) -> std::vector<std::string>
{
  std::vector<std::string> rows;
  for(int i = meta.enumeratorOffset(); i < meta.enumeratorCount(); ++i)
  {
    const QMetaEnum enumerator = meta.enumerator(i);
    std::string     row        = std::format("{} flag{} scoped{} in {}",
                                  enumerator.name(),
                                  enumerator.isFlag(),
                                  enumerator.isScoped(),
                                  folded(enumerator.scope()));
    for(int k = 0; k < enumerator.keyCount(); ++k)
    {
      row += std::format(" {}={}", enumerator.key(k), enumerator.value(k));
    }
    rows.push_back(std::move(row));
  }
  return rows;
}

TEST_CASE("the metaobject reflex builds is the one moc builds for the mirror")
{
  CHECK(class_info_rows(twin::staticMetaObject) == class_info_rows(mirror::staticMetaObject));
  CHECK(method_rows(twin::staticMetaObject) == method_rows(mirror::staticMetaObject));
  CHECK(property_rows(twin::staticMetaObject) == property_rows(mirror::staticMetaObject));
  CHECK(enum_rows(twin::staticMetaObject) == enum_rows(mirror::staticMetaObject));

  CHECK(std::string_view{twin::staticMetaObject.superClass()->className()}
        == mirror::staticMetaObject.superClass()->className());

  CHECK(class_info_rows(twin_qml::staticMetaObject)
        == class_info_rows(mirror_qml::staticMetaObject));
  CHECK(property_rows(twin_qml::staticMetaObject) == property_rows(mirror_qml::staticMetaObject));

  CHECK(class_info_rows(twin_gadget::staticMetaObject)
        == class_info_rows(mirror_gadget::staticMetaObject));
  CHECK(method_rows(twin_gadget::staticMetaObject) == method_rows(mirror_gadget::staticMetaObject));
  CHECK(property_rows(twin_gadget::staticMetaObject)
        == property_rows(mirror_gadget::staticMetaObject));

  CHECK(property_rows(twin_solid::staticMetaObject)
        == property_rows(mirror_solid::staticMetaObject));
  CHECK(method_rows(twin_solid::staticMetaObject) == method_rows(mirror_solid::staticMetaObject));
  CHECK_EQ(twin_solid::staticMetaObject.propertyOffset(),
           mirror_solid::staticMetaObject.propertyOffset());
  CHECK_EQ(twin_solid::staticMetaObject.methodOffset(),
           mirror_solid::staticMetaObject.methodOffset());
  CHECK(twin_solid::staticMetaObject.superClass() == &twin_gadget::staticMetaObject);
  CHECK(mirror_solid::staticMetaObject.superClass() == &mirror_gadget::staticMetaObject);
  CHECK_EQ(twin_crate::staticMetaObject.propertyOffset(),
           mirror_crate::staticMetaObject.propertyOffset());

  CHECK(property_rows(twin_base::staticMetaObject) == property_rows(mirror_base::staticMetaObject));
  CHECK(method_rows(twin_base::staticMetaObject) == method_rows(mirror_base::staticMetaObject));

  CHECK(property_rows(twin_derived::staticMetaObject)
        == property_rows(mirror_derived::staticMetaObject));
  CHECK(method_rows(twin_derived::staticMetaObject)
        == method_rows(mirror_derived::staticMetaObject));
  CHECK(folded(twin_derived::staticMetaObject.superClass()->className())
        == folded(mirror_derived::staticMetaObject.superClass()->className()));

  CHECK(enum_rows(twin_flags::staticMetaObject) == enum_rows(mirror_flags::staticMetaObject));
  CHECK(property_rows(twin_flags::staticMetaObject)
        == unqualified_notifiers(property_rows(mirror_flags::staticMetaObject), "(CLASS_flags::"));
  CHECK(method_rows(twin_flags::staticMetaObject)
        == unqualified_notifiers(method_rows(mirror_flags::staticMetaObject), "(CLASS_flags::"));

  CHECK(property_rows(twin_styled::staticMetaObject)
        == property_rows(mirror_styled::staticMetaObject));
  CHECK(method_rows(twin_styled::staticMetaObject) == method_rows(mirror_styled::staticMetaObject));

  CHECK(property_rows(twin_policy::staticMetaObject)
        == unqualified_notifiers(property_rows(mirror_policy::staticMetaObject), "(CLASS_policy::"));
  CHECK(method_rows(twin_policy::staticMetaObject)
        == unqualified_notifiers(method_rows(mirror_policy::staticMetaObject), "(CLASS_policy::"));

  CHECK(property_rows(twin_const::staticMetaObject)
        == property_rows(mirror_const::staticMetaObject));

  CHECK(property_rows(twin_reset::staticMetaObject)
        == property_rows(mirror_reset::staticMetaObject));
  CHECK(method_rows(twin_reset::staticMetaObject) == method_rows(mirror_reset::staticMetaObject));
  CHECK(property_rows(twin_named::staticMetaObject)
        == property_rows(mirror_named::staticMetaObject));
  CHECK(method_rows(twin_named::staticMetaObject) == method_rows(mirror_named::staticMetaObject));
  CHECK(property_rows(twin_computed::staticMetaObject)
        == property_rows(mirror_computed::staticMetaObject));
  CHECK(method_rows(twin_computed::staticMetaObject)
        == method_rows(mirror_computed::staticMetaObject));
  CHECK(property_rows(twin_computed_gadget::staticMetaObject)
        == property_rows(mirror_computed_gadget::staticMetaObject));
  CHECK(property_flags(twin_overridable::staticMetaObject)
        == property_flags(mirror_overridable::staticMetaObject));
  CHECK(property_flags(twin_overriding::staticMetaObject)
        == property_flags(mirror_overriding::staticMetaObject));
  CHECK(twin_reset::staticMetaObject.property(twin_reset::staticMetaObject.propertyOffset())
            .isResettable());

  CHECK(property_rows(twin_notifier::staticMetaObject)
        == property_rows(mirror_notifier::staticMetaObject));
  CHECK(method_rows(twin_notifier::staticMetaObject)
        == method_rows(mirror_notifier::staticMetaObject));

  CHECK(property_rows(twin_spelling::staticMetaObject)
        == property_rows(mirror_spelling::staticMetaObject));
  CHECK(method_rows(twin_spelling::staticMetaObject)
        == method_rows(mirror_spelling::staticMetaObject));
}

TEST_CASE("a published namespace reads back as the Q_NAMESPACE moc wrote")
{
  constexpr auto     scope = reflex::qt::detail::namespace_scope_of(^^twin_space);
  const QMetaObject& twin  = [:scope:]::staticMetaObject;

  CHECK(folded(twin.className()) == folded(mirror_space::staticMetaObject.className()));
  CHECK(enum_rows(twin) == enum_rows(mirror_space::staticMetaObject));
  CHECK(class_info_rows(twin) == class_info_rows(mirror_space::staticMetaObject));
  CHECK(property_rows(twin_spaced::staticMetaObject)
        == property_rows(mirror_spaced::staticMetaObject));
}

/** @brief a reflex class with properties over the enumerations of moc */
struct over_moc_enums : reflex::qt::object<over_moc_enums>
{
  [[= reflex::qt::prop{}]] mirror_space::Kind   kind = mirror_space::Kind::Frost;
  [[= reflex::qt::prop{}]] mirror_space::Traits traits;
  [[= reflex::qt::prop{}]] mirror::Mode         mode = mirror::Slow;
  [[= reflex::qt::prop{}]] Qt::Alignment        align;
};

TEST_CASE("a property over an enumeration moc publishes links the metaobject that holds it")
{
  const QMetaObject& mo = over_moc_enums::staticMetaObject;
  for(int i = mo.propertyOffset(); i < mo.propertyCount(); ++i)
  {
    CAPTURE(mo.property(i).name());
    CHECK(mo.property(i).isEnumType());
  }
  REQUIRE(mo.d.relatedMetaObjects != nullptr);
  CHECK(mo.d.relatedMetaObjects[0] == &mirror_space::staticMetaObject);
  CHECK(mo.d.relatedMetaObjects[1] == &mirror::staticMetaObject);
  CHECK(mo.d.relatedMetaObjects[2] == nullptr);
}

/** @brief a gadget extending one moc wrote */
struct over_moc : reflex::qt::gadget<over_moc, mirror_gadget>
{
  [[= reflex::qt::prop{}]] int height = 2;
};

/** @brief the same, with a struct in between that has no metaobject */
struct over_moc_bare : reflex::qt::gadget<over_moc_bare, mirror_bare>
{
  [[= reflex::qt::prop{}]] int height = 2;
};

TEST_CASE("a gadget extends a plain struct over one moc wrote, as moc does")
{
  const QMetaObject& twin   = over_moc_bare::staticMetaObject;
  const QMetaObject& mirror = mirror_over_bare::staticMetaObject;
  CHECK(twin.superClass() == mirror.superClass());
  CHECK_EQ(twin.propertyOffset(), mirror.propertyOffset());
  CHECK_EQ(twin.propertyCount(), mirror.propertyCount());
  CHECK_EQ(twin.methodOffset(), mirror.methodOffset());
  CHECK(property_rows(twin_over_bare::staticMetaObject) == property_rows(mirror));
  CHECK(twin_over_bare::staticMetaObject.superClass() == &twin_gadget::staticMetaObject);

  over_moc_bare o;
  CHECK(twin.property(twin.indexOfProperty("length")).writeOnGadget(&o, 5));
  CHECK(twin.property(twin.indexOfProperty("height")).writeOnGadget(&o, 6));
  CHECK_EQ(o.length, 5);
  CHECK_EQ(o.height, 6);
  CHECK_EQ(o.unseen, 3);

  const auto described = reflex::qt::moc::describe<over_moc_bare>();
  REQUIRE_EQ(described.superClasses.size(), 1u);
  CHECK_EQ(described.superClasses.front().name, "mirror_bare");
}

/** @brief a published struct extending one moc wrote */
struct [[= reflex::qt::publish]] published_over_moc : mirror_gadget
{
  [[= reflex::qt::prop{}]] int height = 2;
};

TEST_CASE("a published struct extends one moc wrote")
{
  const QMetaObject& mo = reflex::qt::meta_object_of<published_over_moc>();
  CHECK(mo.superClass() == &mirror_gadget::staticMetaObject);
  CHECK(QMetaType::fromType<published_over_moc>().metaObject() == &mo);
  CHECK(QMetaType::fromType<published_over_moc*>().metaObject() == &mo);

  published_over_moc o;
  CHECK(mo.property(mo.indexOfProperty("length")).writeOnGadget(&o, 5));
  CHECK(mo.property(mo.indexOfProperty("height")).writeOnGadget(&o, 6));
  CHECK_EQ(o.length, 5);
  CHECK_EQ(o.height, 6);
  CHECK_EQ(QVariant::fromValue(o).value<mirror_gadget>().length, 5);
}

TEST_CASE("a published struct and moc link the same bases")
{
  const QMetaObject& lid = reflex::qt::meta_object_of<twin_lid>();
  CHECK(lid.superClass() == &reflex::qt::meta_object_of<twin_published>());
  CHECK_EQ(lid.propertyOffset(), mirror_lid::staticMetaObject.propertyOffset());
  CHECK(property_rows(lid) == property_rows(mirror_lid::staticMetaObject));
  CHECK(method_rows(lid) == method_rows(mirror_lid::staticMetaObject));

  const QMetaObject& sheet = reflex::qt::meta_object_of<twin_sheet>();
  CHECK(sheet.superClass() == &twin_gadget::staticMetaObject);
  CHECK_EQ(sheet.propertyOffset(), mirror_sheet::staticMetaObject.propertyOffset());
  CHECK(property_rows(sheet) == property_rows(mirror_sheet::staticMetaObject));
  CHECK(method_rows(sheet) == method_rows(mirror_sheet::staticMetaObject));
}

/** @brief a moc gadget where nothing links it */
struct beside_moc : reflex::qt::gadget<beside_moc, twin_published>, mirror_gadget
{};

consteval
{
  REFLEX_CONSTEVAL_THROWS_WITH(
      "beside_moc inherits both twin_published and mirror_gadget, and only one published base can "
      "be linked; keep one of them, or hold the other in a member",
      reflex::qt::detail::published_signals<beside_moc>());
}

TEST_CASE("a gadget extends one moc wrote")
{
  const QMetaObject& mo = over_moc::staticMetaObject;
  CHECK(mo.superClass() == &mirror_gadget::staticMetaObject);
  CHECK(QMetaType::fromType<over_moc>().metaObject() == &mo);
  CHECK(QMetaType::fromType<over_moc*>().metaObject() == &mo);

  over_moc o;
  CHECK(mo.property(mo.indexOfProperty("length")).writeOnGadget(&o, 5));
  CHECK(mo.property(mo.indexOfProperty("height")).writeOnGadget(&o, 6));
  CHECK_EQ(o.length, 5);
  CHECK_EQ(o.height, 6);
  CHECK_EQ(QVariant::fromValue(o).value<mirror_gadget>().length, 5);

  const auto described = reflex::qt::moc::describe<over_moc>();
  REQUIRE_EQ(described.superClasses.size(), 1u);
  CHECK_EQ(described.superClasses.front().name, "mirror_gadget");
}
