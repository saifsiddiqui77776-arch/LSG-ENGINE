#include <gtest/gtest.h>

#include <new>
#include <string>

#include "Reflection/Reflection.h"

namespace {

enum class ETestMode : uint8 { Idle = 0, Walk = 1, Run = 2 };
enum class ETestFlags : uint32 { None = 0, A = 1, B = 2, C = 4 };

struct FInner {
    int32 Id = 0;
    LString Label;
    bool operator==(const FInner&) const = default;
};

struct FPlain {
    int32 Count = 0;
    LString Text;
};

struct FTestData {
    bool bFlag = false;
    int32 Count = 0;
    uint8 Small = 0;
    int64 Big = 0;
    float Speed = 0.0f;
    double Precise = 0.0;
    LString Label;
    LName Tag;
    FVector Location;
    FLinearColor Tint;
    FColor Color32;
    FInner Inner;
    TArray<int32> Numbers;
    TArray<LString> Names;
    ETestMode Mode = ETestMode::Idle;
    ETestFlags Flags = ETestFlags::None;
    LObject* Target = nullptr;
};

class LTestBase : public LObject {
public:
    int32 Value = 0;
};

class LTestDerived final : public LTestBase {
public:
    float Extra = 0.0f;
};

class LTestAbstract : public LObject {
public:
    virtual void Pure() = 0;
};

template <typename T>
int32 SizeOf() {
    return static_cast<int32>(sizeof(T));
}

template <typename T>
int32 AlignOf() {
    return static_cast<int32>(alignof(T));
}

void* AllocBlock(const LStruct& Type) {
    return ::operator new(static_cast<std::size_t>(Type.GetStructureSize()),
                          std::align_val_t{static_cast<std::size_t>(Type.GetMinAlignment())});
}

void FreeBlock(const LStruct& Type, void* Block) {
    ::operator delete(Block, std::align_val_t{static_cast<std::size_t>(Type.GetMinAlignment())});
}

class ReflectionTest : public ::testing::Test {
protected:
    void SetUp() override {
        ModeEnum = Registry.RegisterEnum(LName("ETestMode"));
        ASSERT_NE(ModeEnum, nullptr);
        ASSERT_TRUE(ModeEnum->AddEntry(LName("Idle"), 0));
        ASSERT_TRUE(ModeEnum->AddEntry(LName("Walk"), 1));
        ASSERT_TRUE(ModeEnum->AddEntry(LName("Run"), 2));

        FlagsEnum = Registry.RegisterEnum(LName("ETestFlags"), true);
        ASSERT_NE(FlagsEnum, nullptr);
        ASSERT_TRUE(FlagsEnum->AddEntry(LName("A"), 1));
        ASSERT_TRUE(FlagsEnum->AddEntry(LName("B"), 2));
        ASSERT_TRUE(FlagsEnum->AddEntry(LName("C"), 4));

        ObjectClass = Registry.RegisterClassOf<LObject>(LName("LObject"));
        ASSERT_NE(ObjectClass, nullptr);

        InnerStruct = Registry.RegisterStruct(LName("FInner"), SizeOf<FInner>(), AlignOf<FInner>(), nullptr,
                                              FStructOps::For<FInner>());
        ASSERT_NE(InnerStruct, nullptr);
        FInner InnerDummy;
        ASSERT_NE(AddValueProperty<int32>(*InnerStruct, LName("Id"), MemberOffset(InnerDummy, InnerDummy.Id)),
                  nullptr);
        ASSERT_NE(AddValueProperty<LString>(*InnerStruct, LName("Label"),
                                            MemberOffset(InnerDummy, InnerDummy.Label)),
                  nullptr);

        DataStruct = Registry.RegisterStruct(LName("FTestData"), SizeOf<FTestData>(), AlignOf<FTestData>());
        ASSERT_NE(DataStruct, nullptr);
        FTestData D;
        ASSERT_NE(AddValueProperty<bool>(*DataStruct, LName("bFlag"), MemberOffset(D, D.bFlag)), nullptr);
        ASSERT_NE(AddValueProperty<int32>(*DataStruct, LName("Count"), MemberOffset(D, D.Count)), nullptr);
        ASSERT_NE(AddValueProperty<uint8>(*DataStruct, LName("Small"), MemberOffset(D, D.Small)), nullptr);
        ASSERT_NE(AddValueProperty<int64>(*DataStruct, LName("Big"), MemberOffset(D, D.Big)), nullptr);
        ASSERT_NE(AddValueProperty<float>(*DataStruct, LName("Speed"), MemberOffset(D, D.Speed)), nullptr);
        ASSERT_NE(AddValueProperty<double>(*DataStruct, LName("Precise"), MemberOffset(D, D.Precise)), nullptr);
        ASSERT_NE(AddValueProperty<LString>(*DataStruct, LName("Label"), MemberOffset(D, D.Label)), nullptr);
        ASSERT_NE(AddValueProperty<LName>(*DataStruct, LName("Tag"), MemberOffset(D, D.Tag)), nullptr);
        ASSERT_NE(AddValueProperty<FVector>(*DataStruct, LName("Location"), MemberOffset(D, D.Location)),
                  nullptr);
        ASSERT_NE(AddValueProperty<FLinearColor>(*DataStruct, LName("Tint"), MemberOffset(D, D.Tint)), nullptr);
        ASSERT_NE(AddValueProperty<FColor>(*DataStruct, LName("Color32"), MemberOffset(D, D.Color32)), nullptr);
        ASSERT_NE(AddStructProperty(*DataStruct, LName("Inner"), MemberOffset(D, D.Inner), InnerStruct), nullptr);
        ASSERT_NE(AddValueArrayProperty<int32>(*DataStruct, LName("Numbers"), MemberOffset(D, D.Numbers)),
                  nullptr);
        ASSERT_NE(AddValueArrayProperty<LString>(*DataStruct, LName("Names"), MemberOffset(D, D.Names)),
                  nullptr);
        ASSERT_NE(AddEnumProperty<ETestMode>(*DataStruct, LName("Mode"), MemberOffset(D, D.Mode), ModeEnum),
                  nullptr);
        ASSERT_NE(AddEnumProperty<ETestFlags>(*DataStruct, LName("Flags"), MemberOffset(D, D.Flags), FlagsEnum),
                  nullptr);
        ASSERT_NE(AddObjectProperty(*DataStruct, LName("Target"), MemberOffset(D, D.Target), ObjectClass),
                  nullptr);
    }

    static FTestData MakeSample() {
        FTestData Data;
        Data.bFlag = true;
        Data.Count = -7;
        Data.Small = 250;
        Data.Big = -9000000000LL;
        Data.Speed = 0.1f;
        Data.Precise = 0.1;
        Data.Label = LString("a \"quoted\", (tricky) value\nline two\\");
        Data.Tag = LName("MyTag");
        Data.Location.X = 1.5f;
        Data.Location.Y = -2.0f;
        Data.Location.Z = 3.25f;
        Data.Tint.R = 0.25f;
        Data.Tint.G = 0.5f;
        Data.Tint.B = 0.75f;
        Data.Tint.A = 1.0f;
        Data.Color32.R = 1;
        Data.Color32.G = 2;
        Data.Color32.B = 3;
        Data.Color32.A = 4;
        Data.Inner.Id = 11;
        Data.Inner.Label = LString("inner");
        Data.Numbers.Add(1);
        Data.Numbers.Add(2);
        Data.Numbers.Add(3);
        Data.Names.Add(LString("x,y"));
        Data.Names.Add(LString("z"));
        Data.Mode = ETestMode::Walk;
        Data.Flags = static_cast<ETestFlags>(3);
        return Data;
    }

    const FProperty* Find(const char* Name) const { return DataStruct->FindProperty(LName(Name)); }

    FReflectionRegistry Registry;
    LEnum* ModeEnum = nullptr;
    LEnum* FlagsEnum = nullptr;
    LClass* ObjectClass = nullptr;
    LStruct* InnerStruct = nullptr;
    LStruct* DataStruct = nullptr;
};

}  // namespace

// ----- LEnum -----

TEST(LEnum, AddEntryAndLookup) {
    LEnum Enum(LName("EAnimal"));
    EXPECT_TRUE(Enum.AddEntry(LName("Cat"), 0));
    EXPECT_TRUE(Enum.AddEntry(LName("Dog"), 5, LString("Good Dog")));
    EXPECT_FALSE(Enum.AddEntry(LName("Cat"), 9));
    EXPECT_FALSE(Enum.AddEntry(LName(), 9));
    EXPECT_EQ(Enum.NumEntries(), 2);
    EXPECT_EQ(Enum.GetIndexByName(LName("Dog")), 1);
    EXPECT_EQ(Enum.GetIndexByName(LName("dog")), 1);
    EXPECT_EQ(Enum.GetIndexByName(LName("Bird")), INDEX_NONE);
    EXPECT_EQ(Enum.GetIndexByValue(5), 1);
    EXPECT_EQ(Enum.GetNameByValue(5), LName("Dog"));
    EXPECT_TRUE(Enum.GetNameByValue(77).IsNone());
    int64 Value = -1;
    EXPECT_TRUE(Enum.TryGetValueByName(LName("Dog"), Value));
    EXPECT_EQ(Value, 5);
    EXPECT_FALSE(Enum.TryGetValueByName(LName("Bird"), Value));
    EXPECT_EQ(Value, 5);
    EXPECT_EQ(Enum.GetDisplayNameByIndex(1), LString("Good Dog"));
    EXPECT_EQ(Enum.GetDisplayNameByIndex(0), LString("Cat"));
    EXPECT_TRUE(Enum.GetDisplayNameByIndex(9).IsEmpty());
}

TEST(LEnum, NormalEnumValueToStringAndParse) {
    LEnum Enum(LName("EGait"));
    Enum.AddEntry(LName("Idle"), 0);
    Enum.AddEntry(LName("Walk"), 1);
    Enum.AddEntry(LName("Run"), 2);
    EXPECT_EQ(Enum.ValueToString(1), LString("Walk"));
    EXPECT_EQ(Enum.ValueToString(42), LString("42"));
    EXPECT_TRUE(Enum.IsValidValue(2));
    EXPECT_FALSE(Enum.IsValidValue(3));

    int64 Value = -1;
    EXPECT_TRUE(Enum.TryParseValue(LString("  Run "), Value));
    EXPECT_EQ(Value, 2);
    EXPECT_TRUE(Enum.TryParseValue(LString("walk"), Value));
    EXPECT_EQ(Value, 1);
    EXPECT_TRUE(Enum.TryParseValue(LString("0"), Value));
    EXPECT_EQ(Value, 0);
    EXPECT_FALSE(Enum.TryParseValue(LString("7"), Value));
    EXPECT_FALSE(Enum.TryParseValue(LString("Fly"), Value));
    EXPECT_FALSE(Enum.TryParseValue(LString(""), Value));
    EXPECT_FALSE(Enum.TryParseValue(LString("Walk|Run"), Value));
    EXPECT_EQ(Value, 0);
}

TEST(LEnum, FlagsEnumJoinsAndParsesNames) {
    LEnum Flags(LName("EFlagsOnly"), true);
    EXPECT_TRUE(Flags.IsFlags());
    EXPECT_TRUE(Flags.AddEntry(LName("NoFlags"), 0));
    EXPECT_TRUE(Flags.AddEntry(LName("A"), 1));
    EXPECT_TRUE(Flags.AddEntry(LName("B"), 2));
    EXPECT_TRUE(Flags.AddEntry(LName("C"), 4));
    EXPECT_FALSE(Flags.AddEntry(LName("Negative"), -1));

    EXPECT_EQ(Flags.ValueToString(0), LString("NoFlags"));
    EXPECT_EQ(Flags.ValueToString(5), LString("A|C"));
    EXPECT_EQ(Flags.ValueToString(7), LString("A|B|C"));
    EXPECT_EQ(Flags.ValueToString(8), LString("8"));
    EXPECT_EQ(Flags.ValueToString(9), LString("9"));
    EXPECT_TRUE(Flags.IsValidValue(7));
    EXPECT_FALSE(Flags.IsValidValue(8));
    EXPECT_FALSE(Flags.IsValidValue(-1));

    int64 Value = 0;
    EXPECT_TRUE(Flags.TryParseValue(LString("A | C"), Value));
    EXPECT_EQ(Value, 5);
    EXPECT_TRUE(Flags.TryParseValue(LString("B"), Value));
    EXPECT_EQ(Value, 2);
    EXPECT_FALSE(Flags.TryParseValue(LString("A|Zed"), Value));
    EXPECT_FALSE(Flags.TryParseValue(LString("A||B"), Value));
    EXPECT_EQ(Value, 2);
}

TEST(LEnum, FlagsWithoutZeroEntryPrintsZero) {
    LEnum Flags(LName("EFlagsNoZero"), true);
    Flags.AddEntry(LName("One"), 1);
    EXPECT_EQ(Flags.ValueToString(0), LString("0"));
}

// ----- Value properties and text -----

TEST_F(ReflectionTest, IntegerPropertiesRoundTripAndRejectOutOfRange) {
    FTestData Data;
    const FProperty* Count = Find("Count");
    const FProperty* Small = Find("Small");
    const FProperty* Big = Find("Big");
    ASSERT_NE(Count, nullptr);
    ASSERT_NE(Small, nullptr);
    ASSERT_NE(Big, nullptr);
    EXPECT_EQ(Count->GetType(), EPropertyType::Int32);
    EXPECT_EQ(Small->GetType(), EPropertyType::UInt8);
    EXPECT_EQ(Big->GetType(), EPropertyType::Int64);

    EXPECT_TRUE(Count->ImportText(&Data, LString("-42")));
    EXPECT_EQ(Data.Count, -42);
    EXPECT_EQ(Count->ExportText(&Data), LString("-42"));
    EXPECT_TRUE(Small->ImportText(&Data, LString(" 200 ")));
    EXPECT_EQ(Data.Small, 200);
    EXPECT_TRUE(Big->ImportText(&Data, LString("-9000000000")));
    EXPECT_EQ(Data.Big, -9000000000LL);

    EXPECT_FALSE(Small->ImportText(&Data, LString("300")));
    EXPECT_FALSE(Small->ImportText(&Data, LString("-1")));
    EXPECT_FALSE(Count->ImportText(&Data, LString("abc")));
    EXPECT_FALSE(Count->ImportText(&Data, LString("12x")));
    EXPECT_FALSE(Count->ImportText(&Data, LString("")));
    EXPECT_EQ(Data.Small, 200);
    EXPECT_EQ(Data.Count, -42);
}

TEST_F(ReflectionTest, BoolPropertyAcceptsCommonSpellings) {
    FTestData Data;
    const FProperty* Flag = Find("bFlag");
    ASSERT_NE(Flag, nullptr);
    EXPECT_EQ(Flag->ExportText(&Data), LString("False"));
    EXPECT_TRUE(Flag->ImportText(&Data, LString("TRUE")));
    EXPECT_TRUE(Data.bFlag);
    EXPECT_EQ(Flag->ExportText(&Data), LString("True"));
    EXPECT_TRUE(Flag->ImportText(&Data, LString("off")));
    EXPECT_FALSE(Data.bFlag);
    EXPECT_TRUE(Flag->ImportText(&Data, LString("1")));
    EXPECT_TRUE(Data.bFlag);
    EXPECT_FALSE(Flag->ImportText(&Data, LString("maybe")));
    EXPECT_TRUE(Data.bFlag);
}

TEST_F(ReflectionTest, FloatAndDoubleRoundTripExactly) {
    FTestData Source;
    Source.Speed = 0.1f;
    Source.Precise = 0.1;
    FTestData Copy;
    const FProperty* Speed = Find("Speed");
    const FProperty* Precise = Find("Precise");
    ASSERT_NE(Speed, nullptr);
    ASSERT_NE(Precise, nullptr);
    EXPECT_TRUE(Speed->ImportText(&Copy, Speed->ExportText(&Source)));
    EXPECT_TRUE(Precise->ImportText(&Copy, Precise->ExportText(&Source)));
    EXPECT_EQ(Copy.Speed, Source.Speed);
    EXPECT_EQ(Copy.Precise, Source.Precise);
    EXPECT_FALSE(Speed->ImportText(&Copy, LString("fast")));
}

TEST_F(ReflectionTest, StringPropertyQuotesAndEscapes) {
    FTestData Source;
    Source.Label = LString("He said \"hi\"\nnext\\line");
    const FProperty* Label = Find("Label");
    ASSERT_NE(Label, nullptr);
    const LString Text = Label->ExportText(&Source);
    EXPECT_FALSE(Text.Contains(LString("\n")));
    FTestData Copy;
    EXPECT_TRUE(Label->ImportText(&Copy, Text));
    EXPECT_EQ(Copy.Label, Source.Label);

    EXPECT_TRUE(Label->ImportText(&Copy, LString("plain text")));
    EXPECT_EQ(Copy.Label, LString("plain text"));
    EXPECT_FALSE(Label->ImportText(&Copy, LString("\"unterminated")));
    EXPECT_EQ(Copy.Label, LString("plain text"));
}

TEST_F(ReflectionTest, NamePropertyRoundTrips) {
    FTestData Source;
    Source.Tag = LName("Some, Tag");
    const FProperty* Tag = Find("Tag");
    ASSERT_NE(Tag, nullptr);
    FTestData Copy;
    EXPECT_TRUE(Tag->ImportText(&Copy, Tag->ExportText(&Source)));
    EXPECT_EQ(Copy.Tag, Source.Tag);
    EXPECT_TRUE(Tag->ImportText(&Copy, LString("Bare")));
    EXPECT_EQ(Copy.Tag, LName("Bare"));
}

TEST_F(ReflectionTest, VectorPropertyUsesKeyedText) {
    FTestData Data;
    Data.Location.X = 1.0f;
    Data.Location.Y = 2.5f;
    Data.Location.Z = -3.0f;
    const FProperty* Location = Find("Location");
    ASSERT_NE(Location, nullptr);
    EXPECT_EQ(Location->GetType(), EPropertyType::Vector);
    EXPECT_EQ(Location->ExportText(&Data), LString("(X=1,Y=2.5,Z=-3)"));

    EXPECT_TRUE(Location->ImportText(&Data, LString("( x = 9 , Z=4 )")));
    EXPECT_FLOAT_EQ(Data.Location.X, 9.0f);
    EXPECT_FLOAT_EQ(Data.Location.Y, 2.5f);
    EXPECT_FLOAT_EQ(Data.Location.Z, 4.0f);

    EXPECT_FALSE(Location->ImportText(&Data, LString("(W=1)")));
    EXPECT_FALSE(Location->ImportText(&Data, LString("(X=1,X=2)")));
    EXPECT_FALSE(Location->ImportText(&Data, LString("(X=1,Y=oops)")));
    EXPECT_FALSE(Location->ImportText(&Data, LString("X=1")));
    EXPECT_FLOAT_EQ(Data.Location.X, 9.0f);
}

TEST_F(ReflectionTest, ColorPropertiesCheckRanges) {
    FTestData Data;
    Data.Color32.R = 255;
    Data.Color32.G = 0;
    Data.Color32.B = 0;
    Data.Color32.A = 255;
    const FProperty* Color32 = Find("Color32");
    ASSERT_NE(Color32, nullptr);
    EXPECT_EQ(Color32->ExportText(&Data), LString("(R=255,G=0,B=0,A=255)"));
    EXPECT_FALSE(Color32->ImportText(&Data, LString("(R=256)")));
    EXPECT_FALSE(Color32->ImportText(&Data, LString("(R=1.5)")));
    EXPECT_FALSE(Color32->ImportText(&Data, LString("(G=-1)")));
    EXPECT_TRUE(Color32->ImportText(&Data, LString("(G=128)")));
    EXPECT_EQ(Data.Color32.G, 128);
    EXPECT_EQ(Data.Color32.R, 255);

    const FProperty* Tint = Find("Tint");
    ASSERT_NE(Tint, nullptr);
    EXPECT_EQ(Tint->GetType(), EPropertyType::LinearColor);
    EXPECT_TRUE(Tint->ImportText(&Data, LString("(R=0.5,G=0.25,B=1,A=0)")));
    EXPECT_FLOAT_EQ(Data.Tint.G, 0.25f);
    EXPECT_FLOAT_EQ(Data.Tint.A, 0.0f);
}

TEST_F(ReflectionTest, ArrayPropertyTextRoundTrip) {
    FTestData Data;
    Data.Numbers.Add(1);
    Data.Numbers.Add(2);
    Data.Numbers.Add(3);
    const FProperty* Numbers = Find("Numbers");
    ASSERT_NE(Numbers, nullptr);
    EXPECT_EQ(Numbers->GetType(), EPropertyType::Array);
    EXPECT_EQ(Numbers->ExportText(&Data), LString("(1,2,3)"));

    EXPECT_TRUE(Numbers->ImportText(&Data, LString("( 4 , 5 )")));
    ASSERT_EQ(Data.Numbers.Num(), 2);
    EXPECT_EQ(Data.Numbers[0], 4);
    EXPECT_EQ(Data.Numbers[1], 5);

    EXPECT_FALSE(Numbers->ImportText(&Data, LString("(1,x)")));
    EXPECT_FALSE(Numbers->ImportText(&Data, LString("(1,,2)")));
    EXPECT_FALSE(Numbers->ImportText(&Data, LString("1,2")));
    ASSERT_EQ(Data.Numbers.Num(), 2);
    EXPECT_EQ(Data.Numbers[0], 4);

    EXPECT_TRUE(Numbers->ImportText(&Data, LString("()")));
    EXPECT_EQ(Data.Numbers.Num(), 0);
}

TEST_F(ReflectionTest, StringArrayKeepsCommasInsideQuotes) {
    FTestData Source;
    Source.Names.Add(LString("a,b"));
    Source.Names.Add(LString("say \"x\""));
    Source.Names.Add(LString("(paren)"));
    const FProperty* Names = Find("Names");
    ASSERT_NE(Names, nullptr);
    FTestData Copy;
    EXPECT_TRUE(Names->ImportText(&Copy, Names->ExportText(&Source)));
    ASSERT_EQ(Copy.Names.Num(), 3);
    EXPECT_EQ(Copy.Names[0], LString("a,b"));
    EXPECT_EQ(Copy.Names[1], LString("say \"x\""));
    EXPECT_EQ(Copy.Names[2], LString("(paren)"));
    EXPECT_TRUE(Names->IdenticalInContainers(&Source, &Copy));
    Copy.Names[2] = LString("different");
    EXPECT_FALSE(Names->IdenticalInContainers(&Source, &Copy));
}

// ----- Enum properties -----

TEST_F(ReflectionTest, EnumPropertyUsesNamesAndChecksRange) {
    FTestData Data;
    const FProperty* Mode = Find("Mode");
    ASSERT_NE(Mode, nullptr);
    ASSERT_EQ(Mode->GetType(), EPropertyType::Enum);
    const FEnumProperty* ModeProperty = static_cast<const FEnumProperty*>(Mode);
    EXPECT_EQ(ModeProperty->GetEnum(), ModeEnum);

    Data.Mode = ETestMode::Run;
    EXPECT_EQ(Mode->ExportText(&Data), LString("Run"));
    EXPECT_TRUE(Mode->ImportText(&Data, LString("Walk")));
    EXPECT_EQ(Data.Mode, ETestMode::Walk);
    EXPECT_FALSE(Mode->ImportText(&Data, LString("7")));
    EXPECT_FALSE(Mode->ImportText(&Data, LString("Bogus")));
    EXPECT_EQ(Data.Mode, ETestMode::Walk);

    EXPECT_EQ(ModeProperty->GetEnumValue(&Data), 1);
    ModeProperty->SetEnumValue(&Data, 2);
    EXPECT_EQ(Data.Mode, ETestMode::Run);
    EXPECT_TRUE(ModeProperty->IsValueRepresentable(255));
    EXPECT_FALSE(ModeProperty->IsValueRepresentable(256));
    EXPECT_FALSE(ModeProperty->IsValueRepresentable(-1));
}

TEST_F(ReflectionTest, FlagsEnumPropertyJoinsNames) {
    FTestData Data;
    const FProperty* Flags = Find("Flags");
    ASSERT_NE(Flags, nullptr);
    Data.Flags = static_cast<ETestFlags>(5);
    EXPECT_EQ(Flags->ExportText(&Data), LString("A|C"));
    EXPECT_TRUE(Flags->ImportText(&Data, LString("B|C")));
    EXPECT_EQ(static_cast<uint32>(Data.Flags), 6u);
    EXPECT_FALSE(Flags->ImportText(&Data, LString("B|Z")));
    EXPECT_EQ(static_cast<uint32>(Data.Flags), 6u);
}

// ----- Object properties -----

TEST_F(ReflectionTest, ObjectPropertyUsesPathsAndRegistry) {
    FObjectRegistry Objects;
    LPackage* Package = Objects.NewObject<LPackage>(nullptr, LName("Game"));
    LObject* Thing = Objects.NewObject<LObject>(Package, LName("Thing"));
    ASSERT_NE(Thing, nullptr);

    FTestData Data;
    const FProperty* Target = Find("Target");
    ASSERT_NE(Target, nullptr);
    EXPECT_EQ(Target->ExportText(&Data), LString("None"));
    Data.Target = Thing;
    EXPECT_EQ(Target->ExportText(&Data), LString("Game.Thing"));

    FTestData Copy;
    FPropertyTextContext Context;
    Context.Registry = &Objects;
    EXPECT_TRUE(Target->ImportText(&Copy, LString("Game.Thing"), Context));
    EXPECT_EQ(Copy.Target, Thing);
    EXPECT_FALSE(Target->ImportText(&Copy, LString("Game.Missing"), Context));
    EXPECT_EQ(Copy.Target, Thing);
    EXPECT_FALSE(Target->ImportText(&Copy, LString("Game.Thing")));
    EXPECT_TRUE(Target->ImportText(&Copy, LString("None")));
    EXPECT_TRUE(Copy.Target == nullptr);
}

// ----- LStruct -----

TEST_F(ReflectionTest, AddPropertyRejectsBadInput) {
    LStruct Local(LName("FLocal"), 8, 4, nullptr);
    EXPECT_NE(AddValueProperty<int32>(Local, LName("A"), 0), nullptr);
    EXPECT_TRUE(AddValueProperty<int32>(Local, LName("A"), 4) == nullptr);
    EXPECT_TRUE(AddValueProperty<int32>(Local, LName(), 4) == nullptr);
    EXPECT_TRUE(AddValueProperty<int32>(Local, LName("Outside"), 8) == nullptr);
    EXPECT_TRUE(AddValueProperty<int32>(Local, LName("Misaligned"), 2) == nullptr);
    EXPECT_TRUE(AddValueProperty<int32>(Local, LName("Negative"), -4) == nullptr);
    EXPECT_TRUE(Local.AddProperty(nullptr) == nullptr);
    EXPECT_NE(AddValueProperty<int32>(Local, LName("E"), 4), nullptr);
    EXPECT_EQ(Local.NumOwnProperties(), 2);
    EXPECT_TRUE(Local.GetOwnProperty(5) == nullptr);
}

TEST_F(ReflectionTest, SuperStructPropertiesAreFoundAndListedFirst) {
    LStruct Parent(LName("FParentS"), 8, 4, nullptr);
    AddValueProperty<int32>(Parent, LName("A"), 0);
    AddValueProperty<int32>(Parent, LName("B"), 4);
    LStruct Child(LName("FChildS"), 16, 4, &Parent);
    EXPECT_TRUE(AddValueProperty<int32>(Child, LName("A"), 8) == nullptr);
    EXPECT_NE(AddValueProperty<int32>(Child, LName("C"), 8), nullptr);
    EXPECT_NE(AddValueProperty<int32>(Child, LName("D"), 12), nullptr);

    EXPECT_EQ(Child.NumProperties(true), 4);
    EXPECT_EQ(Child.NumProperties(false), 2);
    EXPECT_NE(Child.FindProperty(LName("B")), nullptr);
    EXPECT_TRUE(Child.FindProperty(LName("B"), false) == nullptr);
    EXPECT_TRUE(Parent.FindProperty(LName("C")) == nullptr);

    std::string Order;
    Child.ForEachProperty([&Order](const FProperty& Property) {
        Order += *Property.GetName().ToString();
        Order += ";";
    });
    EXPECT_EQ(Order, "A;B;C;D;");

    EXPECT_TRUE(Child.IsChildOf(&Parent));
    EXPECT_TRUE(Child.IsChildOf(&Child));
    EXPECT_FALSE(Parent.IsChildOf(&Child));
    EXPECT_FALSE(Child.IsChildOf(nullptr));
}

TEST_F(ReflectionTest, PropertyKnowsOwnerFlagsAndMetaData) {
    LStruct Local(LName("FMetaHolder"), 4, 4, nullptr);
    FProperty* Property = AddValueProperty<int32>(Local, LName("Speed"), 0,
                                                  EPropertyFlags::EditAnywhere | EPropertyFlags::SaveGame);
    ASSERT_NE(Property, nullptr);
    EXPECT_EQ(Property->GetOwnerStruct(), &Local);
    EXPECT_TRUE(Property->HasAnyFlags(EPropertyFlags::EditAnywhere));
    EXPECT_FALSE(Property->HasAnyFlags(EPropertyFlags::Transient));
    Property->SetFlags(EPropertyFlags::Transient);
    EXPECT_TRUE(Property->HasAnyFlags(EPropertyFlags::Transient));
    Property->ClearFlags(EPropertyFlags::EditAnywhere);
    EXPECT_FALSE(Property->HasAnyFlags(EPropertyFlags::EditAnywhere));

    EXPECT_FALSE(Property->HasMetaData(LName("Category")));
    EXPECT_TRUE(Property->GetMetaData(LName("Category")).IsEmpty());
    Property->SetMetaData(LName("Category"), LString("Movement"));
    Property->SetMetaData(LName("ClampMin"), LString("0"));
    Property->SetMetaData(LName("Category"), LString("Locomotion"));
    EXPECT_TRUE(Property->HasMetaData(LName("Category")));
    EXPECT_EQ(Property->GetMetaData(LName("Category")), LString("Locomotion"));
    EXPECT_EQ(Property->GetAllMetaData().size(), 2u);
}

TEST_F(ReflectionTest, StructOpsDriveLifecycle) {
    void* A = AllocBlock(*InnerStruct);
    void* B = AllocBlock(*InnerStruct);
    InnerStruct->InitializeStruct(A);
    InnerStruct->InitializeStruct(B);
    FInner* InnerA = static_cast<FInner*>(A);
    FInner* InnerB = static_cast<FInner*>(B);
    EXPECT_EQ(InnerA->Id, 0);
    InnerA->Id = 5;
    InnerA->Label = LString("five");
    EXPECT_FALSE(InnerStruct->CompareStruct(A, B));
    InnerStruct->CopyStruct(B, A);
    EXPECT_EQ(InnerB->Id, 5);
    EXPECT_EQ(InnerB->Label, LString("five"));
    EXPECT_TRUE(InnerStruct->CompareStruct(A, B));
    InnerStruct->DestroyStruct(A);
    InnerStruct->DestroyStruct(B);
    FreeBlock(*InnerStruct, A);
    FreeBlock(*InnerStruct, B);
}

TEST_F(ReflectionTest, StructWithoutOpsUsesPropertiesForLifecycle) {
    LStruct* Plain = Registry.RegisterStruct(LName("FPlain"), SizeOf<FPlain>(), AlignOf<FPlain>());
    ASSERT_NE(Plain, nullptr);
    FPlain Dummy;
    ASSERT_NE(AddValueProperty<int32>(*Plain, LName("Count"), MemberOffset(Dummy, Dummy.Count)), nullptr);
    ASSERT_NE(AddValueProperty<LString>(*Plain, LName("Text"), MemberOffset(Dummy, Dummy.Text)), nullptr);

    void* A = AllocBlock(*Plain);
    void* B = AllocBlock(*Plain);
    Plain->InitializeStruct(A);
    Plain->InitializeStruct(B);
    FPlain* PlainA = static_cast<FPlain*>(A);
    FPlain* PlainB = static_cast<FPlain*>(B);
    PlainA->Count = 7;
    PlainA->Text = LString("hello");
    EXPECT_FALSE(Plain->CompareStruct(A, B));
    Plain->CopyStruct(B, A);
    EXPECT_EQ(PlainB->Count, 7);
    EXPECT_EQ(PlainB->Text, LString("hello"));
    EXPECT_TRUE(Plain->CompareStruct(A, B));
    Plain->DestroyStruct(A);
    Plain->DestroyStruct(B);
    FreeBlock(*Plain, A);
    FreeBlock(*Plain, B);
}

TEST_F(ReflectionTest, StructTextRoundTripsEveryProperty) {
    FTestData Source = MakeSample();
    const LString Text = DataStruct->ExportText(&Source);
    EXPECT_TRUE(Text.StartsWith(LString("(bFlag=True,Count=-7,Small=250,")));

    FTestData Copy;
    EXPECT_TRUE(DataStruct->ImportText(&Copy, Text));
    EXPECT_TRUE(DataStruct->CompareStruct(&Source, &Copy));
    EXPECT_EQ(Copy.Label, Source.Label);
    EXPECT_EQ(Copy.Inner.Id, 11);
    EXPECT_EQ(Copy.Inner.Label, LString("inner"));
    EXPECT_EQ(Copy.Numbers.Num(), 3);
    EXPECT_EQ(Copy.Names.Num(), 2);
    EXPECT_EQ(Copy.Mode, ETestMode::Walk);
    EXPECT_EQ(static_cast<uint32>(Copy.Flags), 3u);

    Copy.Count = 100;
    EXPECT_FALSE(DataStruct->CompareStruct(&Source, &Copy));
}

TEST_F(ReflectionTest, FailedStructImportLeavesInstanceUntouched) {
    FTestData Data = MakeSample();
    EXPECT_FALSE(DataStruct->ImportText(&Data, LString("(Count=5,Speed=oops)")));
    EXPECT_EQ(Data.Count, -7);
    EXPECT_FALSE(DataStruct->ImportText(&Data, LString("(NoSuchProperty=1)")));
    EXPECT_FALSE(DataStruct->ImportText(&Data, LString("Count=5")));
    EXPECT_FALSE(DataStruct->ImportText(&Data, LString("(Count=5")));
    EXPECT_EQ(Data.Count, -7);

    EXPECT_TRUE(DataStruct->ImportText(&Data, LString("(Count=5,Inner=(Id=2,Label=\"two\"))")));
    EXPECT_EQ(Data.Count, 5);
    EXPECT_EQ(Data.Inner.Id, 2);
    EXPECT_EQ(Data.Inner.Label, LString("two"));
    EXPECT_EQ(Data.Small, 250);

    EXPECT_TRUE(DataStruct->ImportText(&Data, LString("()")));
    EXPECT_EQ(Data.Count, 5);
}

// ----- Classes -----

TEST_F(ReflectionTest, ClassHierarchyAndInstantiation) {
    LClass* Base = Registry.RegisterClassOf<LTestBase>(LName("LTestBase"), ObjectClass);
    ASSERT_NE(Base, nullptr);
    LClass* Derived = Registry.RegisterClassOf<LTestDerived>(LName("LTestDerived"), Base);
    ASSERT_NE(Derived, nullptr);
    EXPECT_TRUE(Derived->IsClass());
    EXPECT_EQ(Derived->GetSuperClass(), Base);
    EXPECT_EQ(Base->GetSuperClass(), ObjectClass);
    EXPECT_TRUE(ObjectClass->GetSuperClass() == nullptr);
    EXPECT_TRUE(Derived->IsChildOf(Base));
    EXPECT_TRUE(Derived->IsChildOf(ObjectClass));
    EXPECT_TRUE(Base->IsChildOf(Base));
    EXPECT_FALSE(Base->IsChildOf(Derived));

    LTestBase BaseDummy;
    LTestDerived DerivedDummy;
    ASSERT_NE(AddValueProperty<int32>(*Base, LName("Value"), MemberOffset(BaseDummy, BaseDummy.Value)), nullptr);
    ASSERT_NE(AddValueProperty<float>(*Derived, LName("Extra"), MemberOffset(DerivedDummy, DerivedDummy.Extra)),
              nullptr);
    EXPECT_NE(Derived->FindProperty(LName("Value")), nullptr);
    EXPECT_TRUE(Derived->FindProperty(LName("Value"), false) == nullptr);
    EXPECT_EQ(Derived->NumProperties(true), 2);

    FObjectRegistry Objects;
    EXPECT_FALSE(Derived->IsAbstract());
    LObject* Made = Derived->NewInstance(Objects, nullptr, LName("Hero"));
    ASSERT_NE(Made, nullptr);
    EXPECT_EQ(Made->GetNameString(), LString("Hero"));
    LTestDerived* Typed = static_cast<LTestDerived*>(Made);
    const FProperty* Value = Derived->FindProperty(LName("Value"));
    const FProperty* Extra = Derived->FindProperty(LName("Extra"));
    ASSERT_NE(Value, nullptr);
    ASSERT_NE(Extra, nullptr);
    EXPECT_TRUE(Value->ImportText(Typed, LString("9")));
    EXPECT_TRUE(Extra->ImportText(Typed, LString("2.5")));
    EXPECT_EQ(Typed->Value, 9);
    EXPECT_FLOAT_EQ(Typed->Extra, 2.5f);
    EXPECT_EQ(Derived->ExportText(Typed), LString("(Value=9,Extra=2.5)"));
}

TEST_F(ReflectionTest, AbstractClassCannotBeInstantiated) {
    LClass* Abstract = Registry.RegisterClassOf<LTestAbstract>(LName("LTestAbstract"), ObjectClass);
    ASSERT_NE(Abstract, nullptr);
    EXPECT_TRUE(Abstract->IsAbstract());
    FObjectRegistry Objects;
    EXPECT_TRUE(Abstract->NewInstance(Objects, nullptr, LName("Nope")) == nullptr);
    EXPECT_EQ(Objects.Num(), 0u);
}

TEST_F(ReflectionTest, GetClassesDerivedFromListsDescendants) {
    LClass* Base = Registry.RegisterClassOf<LTestBase>(LName("LTestBase"), ObjectClass);
    LClass* Derived = Registry.RegisterClassOf<LTestDerived>(LName("LTestDerived"), Base);
    LClass* Abstract = Registry.RegisterClassOf<LTestAbstract>(LName("LTestAbstract"), ObjectClass);
    ASSERT_NE(Base, nullptr);
    ASSERT_NE(Derived, nullptr);
    ASSERT_NE(Abstract, nullptr);

    const std::vector<const LClass*> UnderObject = Registry.GetClassesDerivedFrom(ObjectClass);
    EXPECT_EQ(UnderObject.size(), 3u);
    const std::vector<const LClass*> UnderBase = Registry.GetClassesDerivedFrom(Base);
    ASSERT_EQ(UnderBase.size(), 1u);
    EXPECT_EQ(UnderBase[0], Derived);
    EXPECT_TRUE(Registry.GetClassesDerivedFrom(Derived).empty());
    EXPECT_TRUE(Registry.GetClassesDerivedFrom(nullptr).empty());
}

// ----- Registry -----

TEST_F(ReflectionTest, RegistryRejectsBadRegistrations) {
    EXPECT_TRUE(Registry.RegisterStruct(LName(), 4, 4) == nullptr);
    EXPECT_TRUE(Registry.RegisterStruct(LName("FZeroSize"), 0, 4) == nullptr);
    EXPECT_TRUE(Registry.RegisterStruct(LName("FBadAlign"), 4, 3) == nullptr);
    EXPECT_TRUE(Registry.RegisterStruct(LName("FInner"), 4, 4) == nullptr);
    EXPECT_TRUE(Registry.RegisterClass(LName("FInner"), 16, 8) == nullptr);
    EXPECT_TRUE(Registry.RegisterEnum(LName("ETestMode")) == nullptr);
    EXPECT_TRUE(Registry.RegisterEnum(LName()) == nullptr);

    LStruct* Big = Registry.RegisterStruct(LName("FBig"), 16, 4);
    ASSERT_NE(Big, nullptr);
    EXPECT_TRUE(Registry.RegisterStruct(LName("FSmallerChild"), 8, 4, Big) == nullptr);
    EXPECT_NE(Registry.RegisterStruct(LName("FBiggerChild"), 24, 4, Big), nullptr);

    LStruct Foreign(LName("FForeign"), 4, 4, nullptr);
    EXPECT_TRUE(Registry.RegisterStruct(LName("FOrphan"), 8, 4, &Foreign) == nullptr);
    EXPECT_TRUE(Registry.RegisterStruct(LName("FClassParent"), 64, 8, ObjectClass) == nullptr);
}

TEST_F(ReflectionTest, RegistryFindsByKindAndCounts) {
    EXPECT_EQ(Registry.FindEnum(LName("ETestMode")), ModeEnum);
    EXPECT_EQ(Registry.FindEnum(LName("etestflags")), FlagsEnum);
    EXPECT_EQ(Registry.FindStruct(LName("FInner")), InnerStruct);
    EXPECT_EQ(Registry.FindClass(LName("LObject")), ObjectClass);
    EXPECT_TRUE(Registry.FindClass(LName("FInner")) == nullptr);
    EXPECT_TRUE(Registry.FindStruct(LName("LObject")) == nullptr);
    EXPECT_TRUE(Registry.FindEnum(LName("FInner")) == nullptr);
    EXPECT_TRUE(Registry.FindStruct(LName("Missing")) == nullptr);
    EXPECT_EQ(Registry.NumEnums(), 2);
    EXPECT_EQ(Registry.NumStructs(), 2);
    EXPECT_EQ(Registry.NumClasses(), 1);

    Registry.Clear();
    EXPECT_EQ(Registry.NumEnums(), 0);
    EXPECT_EQ(Registry.NumStructs(), 0);
    EXPECT_EQ(Registry.NumClasses(), 0);
    EXPECT_TRUE(Registry.FindStruct(LName("FInner")) == nullptr);
}

TEST(ReflectionGlobal, GlobalRegistryIsOneInstance) {
    EXPECT_EQ(&FReflectionRegistry::Get(), &FReflectionRegistry::Get());
}

TEST(ReflectionGlobal, PropertyTypeNames) {
    EXPECT_STREQ(GetPropertyTypeName(EPropertyType::Int32), "Int32");
    EXPECT_STREQ(GetPropertyTypeName(EPropertyType::Vector), "Vector");
    EXPECT_STREQ(GetPropertyTypeName(EPropertyType::Array), "Array");
}
