#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "Objects/Cast.h"
#include "Reflection/ReflectionMacros.h"

namespace MacroTest {
enum class EMacroMode : uint8 { Idle = 0, Walk = 1, Run = 2 };
}  // namespace MacroTest

// What HeaderTool will generate for LENUM() in 4.3b.
template <>
const LEnum* StaticEnum<MacroTest::EMacroMode>() {
    static const LEnum* Cached = LSG::Reflection::RegisterNativeEnum(
        "EMacroMode", false,
        {LSG_ENUM_ENTRY(MacroTest::EMacroMode, Idle), LSG_ENUM_ENTRY(MacroTest::EMacroMode, Walk),
         LSG_ENUM_ENTRY(MacroTest::EMacroMode, Run)});
    return Cached;
}

namespace MacroTest {

struct FMacroStats {
    LSG_DECLARE_STRUCT(FMacroStats)
    int32 Level = 1;
    float Stamina = 50.0f;
    bool operator==(const FMacroStats&) const = default;
};

LSG_BEGIN_REFLECT_STRUCT(FMacroStats)
LSG_ADD_PROPERTY(Level, EPropertyFlags::EditAnywhere);
LSG_ADD_PROPERTY(Stamina, EPropertyFlags::EditAnywhere);
LSG_END_REFLECT_STRUCT()
LSG_IMPLEMENT_STRUCT(FMacroStats)

class LMacroBase : public LObject {
    LSG_DECLARE_CLASS(LMacroBase, LObject)
public:
    float Health = 100.0f;
    int32 Count = 3;
    EMacroMode Mode = EMacroMode::Idle;
    FMacroStats Stats;
    TArray<int32> Numbers;
    LObject* Target = nullptr;
    int32 GetHidden() const { return Hidden; }

private:
    int32 Hidden = 7;
};

LSG_BEGIN_REFLECT(LMacroBase)
{
    FProperty* Property =
        LSG_ADD_PROPERTY(Health, EPropertyFlags::EditAnywhere | EPropertyFlags::BlueprintReadWrite);
    LSG::Reflection::SetMeta(Property, "Category", "Stats");
    LSG::Reflection::SetMeta(Property, "ClampMin", "0");
}
LSG_ADD_PROPERTY(Count, EPropertyFlags::EditAnywhere);
LSG_ADD_PROPERTY(Mode, EPropertyFlags::EditAnywhere);
LSG_ADD_PROPERTY(Stats, EPropertyFlags::EditAnywhere);
LSG_ADD_PROPERTY(Numbers, EPropertyFlags::None);
LSG_ADD_PROPERTY(Target, EPropertyFlags::None);
LSG_ADD_PROPERTY(Hidden, EPropertyFlags::VisibleAnywhere);
LSG_END_REFLECT()
LSG_IMPLEMENT_CLASS(LMacroBase)

class LMacroDerived final : public LMacroBase {
    LSG_DECLARE_CLASS(LMacroDerived, LMacroBase)
public:
    double Extra = 1.5;
    LMacroBase* Peer = nullptr;
};

LSG_BEGIN_REFLECT(LMacroDerived)
LSG_ADD_PROPERTY(Extra, EPropertyFlags::EditAnywhere);
LSG_ADD_PROPERTY(Peer, EPropertyFlags::None);
LSG_END_REFLECT()
LSG_IMPLEMENT_CLASS(LMacroDerived)

class LMacroAbstract : public LObject {
    LSG_DECLARE_CLASS(LMacroAbstract, LObject)
public:
    virtual void Pure() = 0;
};

LSG_BEGIN_REFLECT(LMacroAbstract)
LSG_END_REFLECT()
LSG_IMPLEMENT_CLASS(LMacroAbstract)

class LMacroLate : public LObject {
    LSG_DECLARE_CLASS(LMacroLate, LObject)
};

LSG_BEGIN_REFLECT(LMacroLate)
LSG_END_REFLECT()
LSG_IMPLEMENT_CLASS(LMacroLate)

}  // namespace MacroTest

using namespace MacroTest;

TEST(ReflectionMacroTests, LObjectHasAClass) {
    const LClass* Class = LObject::StaticClass();
    ASSERT_NE(Class, nullptr);
    EXPECT_STREQ(*Class->GetNameString(), "LObject");
    EXPECT_EQ(Class->GetSuperClass(), nullptr);
    EXPECT_FALSE(Class->IsAbstract());
    LObject Plain;
    EXPECT_EQ(Plain.GetClass(), Class);
}

TEST(ReflectionMacroTests, StaticClassIsStableAndFindableByName) {
    const LClass* Class = LMacroBase::StaticClass();
    ASSERT_NE(Class, nullptr);
    EXPECT_EQ(Class, LMacroBase::StaticClass());
    EXPECT_STREQ(*Class->GetNameString(), "LMacroBase");
    EXPECT_EQ(Class->GetSuperClass(), LObject::StaticClass());
    EXPECT_EQ(Class->GetStructureSize(), static_cast<int32>(sizeof(LMacroBase)));
    EXPECT_EQ(FReflectionRegistry::Get().FindClass(LName("LMacroBase")), Class);
}

TEST(ReflectionMacroTests, DerivedClassKnowsSuperAndOwnProperties) {
    const LClass* Base = LMacroBase::StaticClass();
    const LClass* Derived = LMacroDerived::StaticClass();
    EXPECT_EQ(Derived->GetSuperClass(), Base);
    EXPECT_TRUE(Derived->IsChildOf(Base));
    EXPECT_FALSE(Base->IsChildOf(Derived));
    EXPECT_EQ(Base->NumOwnProperties(), 7);
    EXPECT_EQ(Derived->NumOwnProperties(), 2);
    EXPECT_EQ(Derived->NumProperties(), 9);
    EXPECT_EQ(Derived->GetStructureSize(), static_cast<int32>(sizeof(LMacroDerived)));
}

TEST(ReflectionMacroTests, GetClassIsVirtual) {
    FObjectRegistry Registry;
    LObject* AsObject = Registry.NewObject<LMacroDerived>(nullptr, LName("D"));
    EXPECT_EQ(AsObject->GetClass(), LMacroDerived::StaticClass());
    EXPECT_TRUE(AsObject->IsA<LMacroDerived>());
    EXPECT_TRUE(AsObject->IsA<LMacroBase>());
    EXPECT_TRUE(AsObject->IsA(LObject::StaticClass()));
    EXPECT_FALSE(AsObject->IsA<LMacroAbstract>());
    EXPECT_FALSE(AsObject->IsA(nullptr));
}

TEST(ReflectionMacroTests, PropertyTypesFlagsAndMetaData) {
    const LClass* Class = LMacroBase::StaticClass();

    const FProperty* Health = Class->FindProperty(LName("Health"));
    ASSERT_NE(Health, nullptr);
    EXPECT_EQ(Health->GetType(), EPropertyType::Float);
    EXPECT_TRUE(Health->HasAnyFlags(EPropertyFlags::EditAnywhere));
    EXPECT_TRUE(Health->HasAnyFlags(EPropertyFlags::BlueprintReadWrite));
    EXPECT_EQ(std::string(*Health->GetMetaData(LName("Category"))), "Stats");
    EXPECT_EQ(std::string(*Health->GetMetaData(LName("ClampMin"))), "0");

    const FProperty* Count = Class->FindProperty(LName("Count"));
    ASSERT_NE(Count, nullptr);
    EXPECT_EQ(Count->GetType(), EPropertyType::Int32);

    const FProperty* Mode = Class->FindProperty(LName("Mode"));
    ASSERT_NE(Mode, nullptr);
    EXPECT_EQ(Mode->GetType(), EPropertyType::Enum);
    EXPECT_EQ(static_cast<const FEnumProperty*>(Mode)->GetEnum(), StaticEnum<EMacroMode>());

    const FProperty* Stats = Class->FindProperty(LName("Stats"));
    ASSERT_NE(Stats, nullptr);
    EXPECT_EQ(Stats->GetType(), EPropertyType::Struct);
    EXPECT_EQ(static_cast<const FStructProperty*>(Stats)->GetStruct(), FMacroStats::StaticStruct());

    const FProperty* Numbers = Class->FindProperty(LName("Numbers"));
    ASSERT_NE(Numbers, nullptr);
    EXPECT_EQ(Numbers->GetType(), EPropertyType::Array);
    EXPECT_EQ(static_cast<const TArrayProperty<int32>*>(Numbers)->GetInner()->GetType(), EPropertyType::Int32);

    const FProperty* Target = Class->FindProperty(LName("Target"));
    ASSERT_NE(Target, nullptr);
    EXPECT_EQ(Target->GetType(), EPropertyType::Object);
    EXPECT_EQ(static_cast<const FObjectProperty*>(Target)->GetPropertyClass(), LObject::StaticClass());

    const FProperty* Peer = LMacroDerived::StaticClass()->FindProperty(LName("Peer"));
    ASSERT_NE(Peer, nullptr);
    EXPECT_EQ(static_cast<const FObjectProperty*>(Peer)->GetPropertyClass(), LMacroBase::StaticClass());
}

TEST(ReflectionMacroTests, OffsetsMatchRealMembers) {
    FObjectRegistry Registry;
    LMacroBase* Object = Registry.NewObject<LMacroBase>(nullptr, LName("Obj"));
    const LClass* Class = LMacroBase::StaticClass();
    EXPECT_EQ(Class->FindProperty(LName("Health"))->GetOffset(), MemberOffset(*Object, Object->Health));
    EXPECT_EQ(Class->FindProperty(LName("Count"))->GetOffset(), MemberOffset(*Object, Object->Count));
    EXPECT_EQ(Class->FindProperty(LName("Stats"))->GetOffset(), MemberOffset(*Object, Object->Stats));
    EXPECT_EQ(Class->FindProperty(LName("Numbers"))->GetOffset(), MemberOffset(*Object, Object->Numbers));
}

TEST(ReflectionMacroTests, PrivateMemberCanBeReflectedAndImported) {
    FObjectRegistry Registry;
    LMacroBase* Object = Registry.NewObject<LMacroBase>(nullptr, LName("Obj"));
    EXPECT_EQ(Object->GetHidden(), 7);
    ASSERT_TRUE(LMacroBase::StaticClass()->ImportText(Object, LString("(Hidden=42)")));
    EXPECT_EQ(Object->GetHidden(), 42);
}

TEST(ReflectionMacroTests, ObjectRoundTripsThroughText) {
    FObjectRegistry Registry;
    LMacroBase* Source = Registry.NewObject<LMacroBase>(nullptr, LName("Source"));
    Source->Health = 12.5f;
    Source->Count = 9;
    Source->Mode = EMacroMode::Run;
    Source->Stats.Level = 4;
    Source->Stats.Stamina = 7.25f;
    Source->Numbers.Add(1);
    Source->Numbers.Add(2);
    Source->Numbers.Add(3);

    const LClass* Class = LMacroBase::StaticClass();
    const LString Text = Class->ExportText(Source);
    EXPECT_NE(std::string(*Text).find("Run"), std::string::npos);

    LMacroBase* Copy = Registry.NewObject<LMacroBase>(nullptr, LName("Copy"));
    FPropertyTextContext Context;
    Context.Registry = &Registry;
    ASSERT_TRUE(Class->ImportText(Copy, Text, Context));
    EXPECT_FLOAT_EQ(Copy->Health, 12.5f);
    EXPECT_EQ(Copy->Count, 9);
    EXPECT_EQ(Copy->Mode, EMacroMode::Run);
    EXPECT_TRUE(Copy->Stats == Source->Stats);
    ASSERT_EQ(Copy->Numbers.Num(), 3);
    EXPECT_EQ(Copy->Numbers[2], 3);
    EXPECT_TRUE(Class->CompareStruct(Source, Copy));
}

TEST(ReflectionMacroTests, StructIsRegisteredAndRoundTrips) {
    const LStruct* Struct = FMacroStats::StaticStruct();
    ASSERT_NE(Struct, nullptr);
    EXPECT_EQ(Struct, FReflectionRegistry::Get().FindStruct(LName("FMacroStats")));
    EXPECT_EQ(Struct->NumOwnProperties(), 2);
    FMacroStats Stats;
    Stats.Level = 8;
    const LString Text = Struct->ExportText(&Stats);
    FMacroStats Other;
    ASSERT_TRUE(Struct->ImportText(&Other, Text));
    EXPECT_TRUE(Stats == Other);
    EXPECT_TRUE(Struct->CompareStruct(&Stats, &Other));
}

TEST(ReflectionMacroTests, EnumIsRegistered) {
    const LEnum* Enum = StaticEnum<EMacroMode>();
    ASSERT_NE(Enum, nullptr);
    EXPECT_EQ(Enum, StaticEnum<EMacroMode>());
    EXPECT_EQ(Enum, FReflectionRegistry::Get().FindEnum(LName("EMacroMode")));
    EXPECT_EQ(Enum->NumEntries(), 3);
    int64 Value = -1;
    EXPECT_TRUE(Enum->TryGetValueByName(LName("Walk"), Value));
    EXPECT_EQ(Value, 1);
}

TEST(ReflectionMacroTests, CastAndCastChecked) {
    FObjectRegistry Registry;
    LObject* Derived = Registry.NewObject<LMacroDerived>(nullptr, LName("D"));
    LObject* Base = Registry.NewObject<LMacroBase>(nullptr, LName("B"));
    LObject* NullObject = nullptr;

    EXPECT_EQ(Cast<LMacroDerived>(Derived), static_cast<LMacroDerived*>(Derived));
    EXPECT_NE(Cast<LMacroBase>(Derived), nullptr);
    EXPECT_EQ(Cast<LMacroDerived>(Base), nullptr);
    EXPECT_EQ(Cast<LMacroBase>(NullObject), nullptr);
    const LObject* ConstDerived = Derived;
    EXPECT_NE(Cast<LMacroDerived>(ConstDerived), nullptr);
    EXPECT_EQ(CastChecked<LMacroBase>(Derived), static_cast<LMacroBase*>(static_cast<LMacroDerived*>(Derived)));
    EXPECT_EQ(CastChecked<LMacroBase>(NullObject), nullptr);
}

TEST(ReflectionMacroTests, ClassFactoryCreatesTheRightType) {
    FObjectRegistry Registry;
    const LClass* Class = LMacroDerived::StaticClass();
    EXPECT_FALSE(Class->IsAbstract());
    LObject* Made = Class->NewInstance(Registry, nullptr, LName("Made"));
    ASSERT_NE(Made, nullptr);
    EXPECT_EQ(Made->GetClass(), Class);
    EXPECT_NE(Cast<LMacroDerived>(Made), nullptr);
}

TEST(ReflectionMacroTests, AbstractClassCannotBeCreated) {
    FObjectRegistry Registry;
    const LClass* Class = LMacroAbstract::StaticClass();
    ASSERT_NE(Class, nullptr);
    EXPECT_TRUE(Class->IsAbstract());
    EXPECT_EQ(Class->NewInstance(Registry, nullptr, LName("X")), nullptr);
}

TEST(ReflectionMacroTests, DerivedClassesAreListed) {
    (void)LMacroDerived::StaticClass();
    const std::vector<const LClass*> Found =
        FReflectionRegistry::Get().GetClassesDerivedFrom(LMacroBase::StaticClass());
    bool bFound = false;
    for (const LClass* Class : Found) {
        bFound = bFound || Class == LMacroDerived::StaticClass();
    }
    EXPECT_TRUE(bFound);
}

TEST(ReflectionMacroTests, PendingRegistrationsRegisterLinkedClasses) {
    LSG::Reflection::ProcessPendingNativeRegistrations();
    LSG::Reflection::ProcessPendingNativeRegistrations();  // idempotent
    EXPECT_NE(FReflectionRegistry::Get().FindClass(LName("LMacroLate")), nullptr);
    EXPECT_NE(FReflectionRegistry::Get().FindClass(LName("LObject")), nullptr);
}
