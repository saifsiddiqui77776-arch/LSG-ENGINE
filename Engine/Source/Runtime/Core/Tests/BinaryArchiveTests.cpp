#include <gtest/gtest.h>

#include <bit>
#include <limits>
#include <string>
#include <vector>

#include "Objects/ObjectReferences.h"
#include "Reflection/ReflectionMacros.h"
#include "Serialization/ObjectArchive.h"
#include "TempDir.h"

enum class EArchiveMode : uint16 { Idle = 0, Active = 513 };
template <> const LEnum* StaticEnum<EArchiveMode>() {
    static const LEnum* Cached = LSG::Reflection::RegisterNativeEnum("EArchiveMode", false, {
        LSG_ENUM_ENTRY(EArchiveMode, Idle), LSG_ENUM_ENTRY(EArchiveMode, Active)});
    return Cached;
}

namespace {
struct FArchiveValues {
    LSG_DECLARE_STRUCT(FArchiveValues)
    bool bEnabled = false;
    int8 I8 = 0;
    int16 I16 = 0;
    int32 I32 = 0;
    int64 I64 = 0;
    uint8 U8 = 0;
    uint16 U16 = 0;
    uint32 U32 = 0;
    uint64 U64 = 0;
    float Float = 0;
    double Double = 0;
    LString Text;
    LName Tag;
    FVector Position;
    FVector2D UV;
    FRotator Rotation;
    FQuat Quaternion;
    FColor Color;
    FLinearColor Tint;
    EArchiveMode Mode = EArchiveMode::Idle;
};
LSG_BEGIN_REFLECT_STRUCT(FArchiveValues)
LSG_ADD_PROPERTY(bEnabled, EPropertyFlags::None);
LSG_ADD_PROPERTY(I8, EPropertyFlags::None);
LSG_ADD_PROPERTY(I16, EPropertyFlags::None);
LSG_ADD_PROPERTY(I32, EPropertyFlags::None);
LSG_ADD_PROPERTY(I64, EPropertyFlags::None);
LSG_ADD_PROPERTY(U8, EPropertyFlags::None);
LSG_ADD_PROPERTY(U16, EPropertyFlags::None);
LSG_ADD_PROPERTY(U32, EPropertyFlags::None);
LSG_ADD_PROPERTY(U64, EPropertyFlags::None);
LSG_ADD_PROPERTY(Float, EPropertyFlags::None);
LSG_ADD_PROPERTY(Double, EPropertyFlags::None);
LSG_ADD_PROPERTY(Text, EPropertyFlags::None);
LSG_ADD_PROPERTY(Tag, EPropertyFlags::None);
LSG_ADD_PROPERTY(Position, EPropertyFlags::None);
LSG_ADD_PROPERTY(UV, EPropertyFlags::None);
LSG_ADD_PROPERTY(Rotation, EPropertyFlags::None);
LSG_ADD_PROPERTY(Quaternion, EPropertyFlags::None);
LSG_ADD_PROPERTY(Color, EPropertyFlags::None);
LSG_ADD_PROPERTY(Tint, EPropertyFlags::None);
LSG_ADD_PROPERTY(Mode, EPropertyFlags::None);
LSG_END_REFLECT_STRUCT()
LSG_IMPLEMENT_STRUCT(FArchiveValues)

struct FArchiveGroup {
    LSG_DECLARE_STRUCT(FArchiveGroup)
    LString Label;
    TArray<LObject*> Targets;
    TArray<TArray<int32>> Rows;
    int32 Cache = 42;
};
LSG_BEGIN_REFLECT_STRUCT(FArchiveGroup)
LSG_ADD_PROPERTY(Label, EPropertyFlags::None);
LSG_ADD_PROPERTY(Targets, EPropertyFlags::None);
LSG_ADD_PROPERTY(Rows, EPropertyFlags::None);
LSG_ADD_PROPERTY(Cache, EPropertyFlags::Transient);
LSG_END_REFLECT_STRUCT()
LSG_IMPLEMENT_STRUCT(FArchiveGroup)

class LArchiveBase : public LObject {
    LSG_DECLARE_CLASS(LArchiveBase, LObject)
public:
    int32 Score = 17;
    LObject* Link = nullptr;
    int32 Cache = 73;
};
LSG_BEGIN_REFLECT(LArchiveBase)
LSG_ADD_PROPERTY(Score, EPropertyFlags::None);
LSG_ADD_PROPERTY(Link, EPropertyFlags::None);
LSG_ADD_PROPERTY(Cache, EPropertyFlags::Transient);
LSG_END_REFLECT()
LSG_IMPLEMENT_CLASS(LArchiveBase)

class LArchiveNode final : public LArchiveBase {
    LSG_DECLARE_CLASS(LArchiveNode, LArchiveBase)
public:
    FArchiveValues Values;
    TArray<FArchiveGroup> Groups;
    LArchiveNode* Typed = nullptr;
    TArray<LArchiveNode*> Peers;
};
LSG_BEGIN_REFLECT(LArchiveNode)
LSG_ADD_PROPERTY(Values, EPropertyFlags::None);
LSG_ADD_PROPERTY(Groups, EPropertyFlags::None);
LSG_ADD_PROPERTY(Typed, EPropertyFlags::None);
LSG_ADD_PROPERTY(Peers, EPropertyFlags::None);
LSG_END_REFLECT()
LSG_IMPLEMENT_CLASS(LArchiveNode)

template <typename T> TArray<uint8> Encode(const T& Value) {
    FBinaryArchiveContext Context;
    FBinaryWriter Writer(Context);
    EXPECT_TRUE(Writer.Write(Value));
    return Writer.TakeData();
}

struct FField {
    LString Name;
    LString Type;
    TArray<uint8> Value;
};

TArray<uint8> Fields(std::initializer_list<FField> List) {
    FBinaryArchiveContext Context;
    FBinaryWriter Writer(Context);
    EXPECT_TRUE(Writer.Write(static_cast<uint32>(List.size())));
    for (const FField& Field : List) {
        EXPECT_TRUE(Writer.Write(Field.Name));
        EXPECT_TRUE(Writer.Write(Field.Type));
        EXPECT_TRUE(Writer.Write(static_cast<uint32>(Field.Value.Num())));
        EXPECT_TRUE(Writer.WriteBytes({Field.Value.GetData(), static_cast<std::size_t>(Field.Value.Num())}));
    }
    return Writer.TakeData();
}

struct FWireObject {
    LString Class = "LArchiveNode";
    LString Name = "Node";
    FGuid Guid{1, 2, 3, 4};
    uint32 Flags = 0;
    uint32 Outer = 0;
    TArray<uint8> Properties = Fields({});
};

TArray<uint8> File(std::initializer_list<FWireObject> Objects) {
    (void)LArchiveNode::StaticClass();
    FBinaryArchiveContext Context;
    FBinaryWriter Writer(Context);
    EXPECT_TRUE(Writer.Write(FBinaryObjectArchive::Magic));
    EXPECT_TRUE(Writer.Write(FBinaryObjectArchive::Version));
    EXPECT_TRUE(Writer.Write(uint32{0}));
    EXPECT_TRUE(Writer.Write(static_cast<uint32>(Objects.size())));
    for (const FWireObject& Object : Objects) {
        EXPECT_TRUE(Writer.Write(Object.Class));
        EXPECT_TRUE(Writer.Write(Object.Name));
        EXPECT_TRUE(Writer.Write(Object.Guid));
        EXPECT_TRUE(Writer.Write(Object.Flags));
        EXPECT_TRUE(Writer.Write(Object.Outer));
        EXPECT_TRUE(Writer.Write(static_cast<uint32>(Object.Properties.Num())));
        EXPECT_TRUE(Writer.WriteBytes({Object.Properties.GetData(), static_cast<std::size_t>(Object.Properties.Num())}));
    }
    return Writer.TakeData();
}

void ExpectRejected(const TArray<uint8>& Data, const FArchiveLimits& Limits = {}) {
    FObjectRegistry Destination;
    auto* Existing = Destination.NewObject<LArchiveNode>(nullptr, LName("Existing"), EObjectFlags::Rooted);
    Existing->Score = 987;
    TWeakObjectPtr Weak(Existing);
    LString Error;
    EXPECT_FALSE(FBinaryObjectArchive::Load(Data, Destination, Error, Limits));
    EXPECT_FALSE(Error.IsEmpty());
    EXPECT_EQ(Destination.Num(), 1u);
    EXPECT_EQ(Destination.FindObject("Existing"), Existing);
    EXPECT_EQ(Weak.Get(), Existing);
    EXPECT_EQ(Existing->Score, 987);
}
}  // namespace

TEST(BinaryArchiveTests, PrimitiveEncodingIsLittleEndianAndPreservesFloatingPointBits) {
    FBinaryArchiveContext Context;
    FBinaryWriter Writer(Context);
    ASSERT_TRUE(Writer.Write(int16{-2}));
    ASSERT_TRUE(Writer.Write(uint32{0x12345678}));
    ASSERT_TRUE(Writer.Write(-0.0f));
    const double Nan = std::bit_cast<double>(uint64{0x7ff8000000000123});
    ASSERT_TRUE(Writer.Write(Nan));
    const auto& Data = Writer.GetData();
    ASSERT_EQ(Data.Num(), 18);
    const uint8 Expected[] = {0xfe, 0xff, 0x78, 0x56, 0x34, 0x12, 0, 0, 0, 0x80};
    for (int32 Index = 0; Index < 10; ++Index) { EXPECT_EQ(Data[Index], Expected[Index]); }
    FBinaryReader Reader(Context, {Data.GetData(), static_cast<std::size_t>(Data.Num())});
    int16 Signed = 0;
    uint32 Unsigned = 0;
    float Zero = 1;
    double LoadedNan = 0;
    ASSERT_TRUE(Reader.Read(Signed) && Reader.Read(Unsigned) && Reader.Read(Zero) && Reader.Read(LoadedNan));
    EXPECT_EQ(Signed, -2);
    EXPECT_EQ(Unsigned, 0x12345678u);
    EXPECT_EQ(std::bit_cast<uint32>(Zero), 0x80000000u);
    EXPECT_EQ(std::bit_cast<uint64>(LoadedNan), std::bit_cast<uint64>(Nan));
    EXPECT_TRUE(Reader.AtEnd());
}

TEST(BinaryArchiveTests, StringsPreserveUtf8AndEmbeddedNul) {
    const LString Text("hello\0नमस्ते", static_cast<int32>(sizeof("hello\0नमस्ते") - 1));
    auto Data = Encode(Text);
    FBinaryArchiveContext Context;
    FBinaryReader Reader(Context, {Data.GetData(), static_cast<std::size_t>(Data.Num())});
    LString Loaded;
    ASSERT_TRUE(Reader.Read(Loaded));
    EXPECT_EQ(Loaded, Text);
    EXPECT_EQ(Loaded.Len(), Text.Len());
}

TEST(BinaryArchiveTests, ComplexGraphRoundTripsClassesIdentityOutersAndEveryReflectedValueType) {
    FObjectRegistry Source;
    auto* Package = Source.NewObject<LPackage>(nullptr, LName("Game"));
    auto* First = Source.NewObject<LArchiveNode>(Package, LName("First"),
        EObjectFlags::Public | EObjectFlags::Standalone | EObjectFlags::Transactional | EObjectFlags::Rooted);
    auto* Second = Source.NewObject<LArchiveNode>(First, LName("Second"));
    First->Score = -815;
    First->Cache = 999;
    First->Link = Second;
    Second->Link = First;
    First->Typed = First;
    First->Peers = {Second, nullptr, Second, First};
    auto& Values = First->Values;
    Values.bEnabled = true;
    Values.I8 = std::numeric_limits<int8>::min();
    Values.I16 = std::numeric_limits<int16>::min();
    Values.I32 = std::numeric_limits<int32>::min();
    Values.I64 = std::numeric_limits<int64>::min();
    Values.U8 = std::numeric_limits<uint8>::max();
    Values.U16 = std::numeric_limits<uint16>::max();
    Values.U32 = std::numeric_limits<uint32>::max();
    Values.U64 = std::numeric_limits<uint64>::max();
    Values.Float = 1.2345678f;
    Values.Double = 1.2345678901234567;
    Values.Text = LString("binary\0data", 11);
    Values.Tag = LName("ArchiveTag");
    Values.Position = FVector(1, -2, 3.5f);
    Values.UV = FVector2D(0.25f, 0.75f);
    Values.Rotation = FRotator(10, -20, 30);
    Values.Quaternion = FQuat(0.1f, 0.2f, 0.3f, 0.4f);
    Values.Color = FColor(1, 127, 255, 19);
    Values.Tint = FLinearColor(0.1f, 0.2f, 0.3f, 0.4f);
    Values.Mode = EArchiveMode::Active;
    auto& Group = First->Groups.Emplace();
    Group.Label = "समूह";
    Group.Targets = {Package, First, Second, nullptr};
    Group.Rows = {TArray<int32>{1, -2, 3}, TArray<int32>{}, TArray<int32>{4}};
    Group.Cache = 999;
    TArray<uint8> Data;
    LString Error;
    ASSERT_TRUE(FBinaryObjectArchive::Save(Source, Data, Error)) << *Error;
    FObjectRegistry Loaded;
    ASSERT_TRUE(FBinaryObjectArchive::Load(Data, Loaded, Error)) << *Error;
    ASSERT_EQ(Loaded.Num(), 3u);
    auto* LoadedPackage = Loaded.FindObject("Game");
    auto* A = static_cast<LArchiveNode*>(Loaded.FindObject("Game.First"));
    auto* B = static_cast<LArchiveNode*>(Loaded.FindObject("Game.First.Second"));
    ASSERT_NE(LoadedPackage, nullptr);
    ASSERT_NE(A, nullptr);
    ASSERT_NE(B, nullptr);
    EXPECT_EQ(LoadedPackage->GetClass(), LPackage::StaticClass());
    EXPECT_EQ(A->GetClass(), LArchiveNode::StaticClass());
    EXPECT_EQ(LoadedPackage->GetObjectGuid(), Package->GetObjectGuid());
    EXPECT_EQ(A->GetObjectGuid(), First->GetObjectGuid());
    EXPECT_EQ(B->GetObjectGuid(), Second->GetObjectGuid());
    EXPECT_EQ(A->GetOuter(), LoadedPackage);
    EXPECT_EQ(B->GetOuter(), A);
    EXPECT_EQ(A->Score, -815);
    EXPECT_EQ(A->Cache, 73);
    EXPECT_EQ(A->GetFlags(), EObjectFlags::Public | EObjectFlags::Standalone | EObjectFlags::Transactional);
    EXPECT_EQ(A->Link, B);
    EXPECT_EQ(B->Link, A);
    EXPECT_EQ(A->Typed, A);
    ASSERT_EQ(A->Peers.Num(), 4);
    EXPECT_EQ(A->Peers[0], B);
    EXPECT_EQ(A->Peers[1], nullptr);
    EXPECT_EQ(A->Peers[2], B);
    EXPECT_EQ(A->Peers[3], A);
    EXPECT_TRUE(FArchiveValues::StaticStruct()->CompareStruct(&A->Values, &Values));
    ASSERT_EQ(A->Groups.Num(), 1);
    EXPECT_EQ(A->Groups[0].Label, Group.Label);
    ASSERT_EQ(A->Groups[0].Targets.Num(), 4);
    EXPECT_EQ(A->Groups[0].Targets[0], LoadedPackage);
    EXPECT_EQ(A->Groups[0].Targets[1], A);
    EXPECT_EQ(A->Groups[0].Targets[2], B);
    EXPECT_EQ(A->Groups[0].Targets[3], nullptr);
    ASSERT_EQ(A->Groups[0].Rows.Num(), 3);
    EXPECT_EQ(A->Groups[0].Rows[0][1], -2);
    EXPECT_EQ(A->Groups[0].Rows[1].Num(), 0);
    EXPECT_EQ(A->Groups[0].Rows[2][0], 4);
    EXPECT_EQ(A->Groups[0].Cache, 42);
    TArray<uint8> Again;
    ASSERT_TRUE(FBinaryObjectArchive::Save(Loaded, Again, Error)) << *Error;
    ASSERT_EQ(Data.Num(), Again.Num());
    EXPECT_EQ(std::memcmp(Data.GetData(), Again.GetData(), static_cast<std::size_t>(Data.Num())), 0);
    // Loaded links participate in the existing garbage collector.
    A->SetFlags(EObjectFlags::Rooted);
    EXPECT_TRUE(Loaded.CollectGarbageStep(100));
    EXPECT_EQ(Loaded.Num(), 3u);
}

TEST(BinaryArchiveTests, EmptyGraphRoundTripsAndSuccessfulLoadPreservesExistingObjects) {
    FObjectRegistry Empty;
    TArray<uint8> Data;
    LString Error = "old error";
    ASSERT_TRUE(FBinaryObjectArchive::Save(Empty, Data, Error));
    EXPECT_TRUE(Error.IsEmpty());
    EXPECT_EQ(Data.Num(), 16);
    FObjectRegistry Destination;
    auto* Existing = Destination.NewObject<LObject>(nullptr, LName("Existing"));
    ASSERT_TRUE(FBinaryObjectArchive::Load(Data, Destination, Error));
    EXPECT_EQ(Destination.FindObject("Existing"), Existing);
    ASSERT_TRUE(FBinaryObjectArchive::Load(File({FWireObject{}}), Destination, Error)) << *Error;
    EXPECT_EQ(Destination.Num(), 2u);
    EXPECT_EQ(Destination.FindObject("Existing"), Existing);
}

TEST(BinaryArchiveTests, UnknownFieldsAreSkippedMissingFieldsUseDefaultsAndFieldOrderCanChange) {
    FWireObject Object;
    Object.Properties = Fields({{"Future", "FutureType", TArray<uint8>{1, 2, 3}},
        {"Values", "Struct:FArchiveValues", Fields({{"Mode", "Enum:EArchiveMode", Encode(int64{513})},
            {"Text", "String", Encode(LString("loaded"))}})},
        {"Score", "Int32", Encode(int32{321})}, {"Cache", "Int32", Encode(int32{999})}});
    FObjectRegistry Loaded;
    LString Error;
    ASSERT_TRUE(FBinaryObjectArchive::Load(File({Object}), Loaded, Error)) << *Error;
    auto* Node = static_cast<LArchiveNode*>(Loaded.FindObject("Node"));
    ASSERT_NE(Node, nullptr);
    EXPECT_EQ(Node->Score, 321);
    EXPECT_EQ(Node->Cache, 73);
    EXPECT_EQ(Node->Values.Mode, EArchiveMode::Active);
    EXPECT_EQ(Node->Values.Text, LString("loaded"));
    EXPECT_FALSE(Node->Values.bEnabled);
    EXPECT_EQ(Node->Link, nullptr);
    EXPECT_EQ(Node->Groups.Num(), 0);
}

TEST(BinaryArchiveTests, IncompatibleDuplicateAndTrailingPropertyPayloadsRollBack) {
    const std::vector<TArray<uint8>> Invalid = {
        Fields({{"Score", "Float", Encode(1.0f)}}),
        Fields({{"Score", "Int32", Encode(int32{1})}, {"score", "Int32", Encode(int32{2})}}),
        Fields({{"", "Int32", Encode(int32{1})}}),
        Fields({{"Score", "Int32", TArray<uint8>{1, 2, 3}}}),
        Fields({{"Score", "Int32", TArray<uint8>{1, 2, 3, 4, 5}}}),
        Fields({{"Values", "Struct:OtherStruct", Fields({})}}),
        Fields({{"Peers", "Array<Object:LObject>", Encode(uint32{0})}})
    };
    for (const auto& Properties : Invalid) {
        FWireObject Object;
        Object.Properties = Properties;
        ExpectRejected(File({Object}));
    }
}

TEST(BinaryArchiveTests, InvalidBooleansEnumRangeAndNamesFail) {
    for (auto Properties : {
        Fields({{"Values", "Struct:FArchiveValues", Fields({{"bEnabled", "Bool", TArray<uint8>{2}}})}}),
        Fields({{"Values", "Struct:FArchiveValues", Fields({{"Mode", "Enum:EArchiveMode", Encode(int64{65536})}})}}),
        Fields({{"Values", "Struct:FArchiveValues", Fields({{"Tag", "Name", Encode(LString("bad\0name", 8))}})}})
    }) {
        FWireObject Object;
        Object.Properties = std::move(Properties);
        ExpectRejected(File({Object}));
    }
}

TEST(BinaryArchiveTests, InvalidReferenceIdAndReferenceClassFailAfterAllObjectsAreStaged) {
    FWireObject Object;
    Object.Properties = Fields({{"Link", "Object:LObject", Encode(uint32{2})}});
    ExpectRejected(File({Object}));
    Object.Properties = Fields({{"Typed", "Object:LArchiveNode", Encode(uint32{2})}});
    FWireObject Other;
    Other.Name = "Other";
    Other.Class = "LObject";
    Other.Guid = FGuid(5, 6, 7, 8);
    ExpectRejected(File({Object, Other}));
}

TEST(BinaryArchiveTests, InvalidHeaderVersionsAndTrailingBytesFail) {
    auto Valid = File({FWireObject{}});
    for (int32 Offset : {0, 4, 8, 12}) {
        auto Bad = Valid;
        Bad[Offset] = 255;
        ExpectRejected(Bad);
    }
    Valid.Add(0);
    ExpectRejected(Valid);
}

TEST(BinaryArchiveTests, EveryTruncationOfAValidFileFailsWithoutChangingTheDestination) {
    FWireObject Object;
    Object.Properties = Fields({{"Score", "Int32", Encode(int32{12})}});
    const auto Valid = File({Object});
    for (int32 Size = 0; Size < Valid.Num(); ++Size) {
        SCOPED_TRACE(Size);
        auto Truncated = Valid;
        Truncated.SetNum(Size);
        ExpectRejected(Truncated);
    }
}

TEST(BinaryArchiveTests, InvalidObjectIdentityOuterClassAndFlagsFail) {
    FWireObject Object;
    Object.Guid = FGuid();
    ExpectRejected(File({Object}));
    Object = FWireObject{};
    Object.Name = "None";
    ExpectRejected(File({Object}));
    Object.Name = "Ambiguous.Name";
    ExpectRejected(File({Object}));
    Object = FWireObject{};
    Object.Outer = 1;
    ExpectRejected(File({Object}));
    Object = FWireObject{};
    Object.Class = "MissingArchiveClass";
    ExpectRejected(File({Object}));
    FReflectionRegistry Types;
    ASSERT_NE(Types.RegisterClass(LName("AbstractArchiveClass"), sizeof(LObject), alignof(LObject)), nullptr);
    Object.Class = "AbstractArchiveClass";
    FObjectRegistry Destination;
    LString Error;
    auto Data = File({Object});
    EXPECT_FALSE(FBinaryObjectArchive::Load({Data.GetData(), static_cast<std::size_t>(Data.Num())}, Destination, Types, Error));
    EXPECT_EQ(Destination.Num(), 0u);
    Object = FWireObject{};
    Object.Flags = static_cast<uint32>(EObjectFlags::Rooted);
    ExpectRejected(File({Object}));
}

TEST(BinaryArchiveTests, DuplicateObjectPathsAndGuidsFail) {
    FWireObject First;
    FWireObject Second = First;
    Second.Guid = FGuid(5, 6, 7, 8);
    ExpectRejected(File({First, Second}));
    Second.Name = "Second";
    Second.Guid = First.Guid;
    ExpectRejected(File({First, Second}));
}

TEST(BinaryArchiveTests, DestinationPathAndGuidConflictsPreserveExistingGraph) {
    for (bool bRename : {false, true}) {
        FObjectRegistry Destination;
        LString Error;
        auto Data = File({FWireObject{}});
        ASSERT_TRUE(FBinaryObjectArchive::Load(Data, Destination, Error));
        LObject* Existing = Destination.FindObject("Node");
        ASSERT_NE(Existing, nullptr);
        if (bRename) { ASSERT_TRUE(Destination.RenameObject(*Existing, LName("Renamed"))); }
        EXPECT_FALSE(FBinaryObjectArchive::Load(Data, Destination, Error));
        EXPECT_EQ(Destination.Num(), 1u);
        EXPECT_EQ(Destination.FindObject(bRename ? "Renamed" : "Node"), Existing);
    }
}

TEST(BinaryArchiveTests, OmitsTransientPendingKillAndDefaultObjectSubtrees) {
    FObjectRegistry Source;
    Source.NewObject<LObject>(nullptr, LName("Persistent"));
    int32 Index = 0;
    for (EObjectFlags Flags : {EObjectFlags::Transient, EObjectFlags::PendingKill, EObjectFlags::ClassDefaultObject}) {
        auto* Parent = Source.NewObject<LObject>(nullptr, LName(LString::Printf("Omitted%d", Index++)), Flags);
        Source.NewObject<LObject>(Parent, LName("Child"));
    }
    TArray<uint8> Data;
    LString Error;
    ASSERT_TRUE(FBinaryObjectArchive::Save(Source, Data, Error));
    FObjectRegistry Loaded;
    ASSERT_TRUE(FBinaryObjectArchive::Load(Data, Loaded, Error));
    EXPECT_EQ(Loaded.Num(), 1u);
    EXPECT_NE(Loaded.FindObject("Persistent"), nullptr);
    EXPECT_EQ(Source.Num(), 7u);
}

TEST(BinaryArchiveTests, ExternalAndOmittedStrongReferencesFailAndPreserveOutput) {
    FObjectRegistry Source, Other;
    auto* Node = Source.NewObject<LArchiveNode>(nullptr, LName("Node"));
    auto* Foreign = Other.NewObject<LObject>(nullptr, LName("Foreign"));
    auto* Transient = Source.NewObject<LObject>(nullptr, LName("Transient"), EObjectFlags::Transient);
    for (LObject* Target : {Foreign, Transient}) {
        Node->Link = Target;
        TArray<uint8> Data{9, 8, 7};
        LString Error;
        EXPECT_FALSE(FBinaryObjectArchive::Save(Source, Data, Error));
        EXPECT_FALSE(Error.IsEmpty());
        ASSERT_EQ(Data.Num(), 3);
        EXPECT_EQ(Data[0], 9);
    }
    Node->Link = nullptr;
    Source.NewObject<LObject>(Foreign, LName("ForeignChild"));
    TArray<uint8> Data;
    LString Error;
    EXPECT_FALSE(FBinaryObjectArchive::Save(Source, Data, Error));
}

TEST(BinaryArchiveTests, SavingRejectsIncompatibleTypedReferences) {
    FObjectRegistry Source;
    auto* Node = Source.NewObject<LArchiveNode>(nullptr, LName("Node"));
    auto* Plain = Source.NewObject<LObject>(nullptr, LName("Plain"));
    // Set through the existing untyped reflection API to exercise a malformed native graph.
    const auto* Property = static_cast<const FObjectProperty*>(Node->GetClass()->FindProperty(LName("Typed")));
    Property->SetObjectValue(Node, Plain);
    TArray<uint8> Data;
    LString Error;
    EXPECT_FALSE(FBinaryObjectArchive::Save(Source, Data, Error));
    Property->SetObjectValue(Node, nullptr);
}

TEST(BinaryArchiveTests, LimitsRejectOversizedCountsStringsAllocationsAndNesting) {
    FWireObject Object;
    Object.Properties = Fields({{"Score", "Int32", Encode(int32{1})}});
    const auto Data = File({Object});
    FArchiveLimits Limits;
    Limits.MaxBytes = 8;
    ExpectRejected(Data, Limits);
    Limits = {};
    Limits.MaxObjects = 0;
    ExpectRejected(Data, Limits);
    Limits = {};
    Limits.MaxStringBytes = 1;
    ExpectRejected(Data, Limits);
    Limits = {};
    Limits.MaxProperties = 0;
    ExpectRejected(Data, Limits);
    Limits = {};
    Limits.MaxAllocationBytes = 1;
    ExpectRejected(Data, Limits);
    Limits = {};
    Limits.MaxDepth = 0;
    ExpectRejected(Data, Limits);
    Object.Properties = Fields({{"Peers", "Array<Object:LArchiveNode>", Encode(uint32{0xffffffff})}});
    ExpectRejected(File({Object}));
    Object.Properties = Encode(uint32{0xffffffff});
    ExpectRejected(File({Object}));
}

TEST(BinaryArchiveTests, ArrayLimitsApplyToSavingAndLoadingAndDeepOutersAreBounded) {
    FObjectRegistry Source;
    auto* Node = Source.NewObject<LArchiveNode>(nullptr, LName("Node"));
    Node->Peers = {Node, Node};
    TArray<uint8> Data;
    LString Error;
    ASSERT_TRUE(FBinaryObjectArchive::Save(Source, Data, Error));
    FArchiveLimits Limits;
    Limits.MaxArrayElements = 1;
    ExpectRejected(Data, Limits);
    EXPECT_FALSE(FBinaryObjectArchive::Save(Source, Data, Error, Limits));
    FWireObject Parent;
    FWireObject Child;
    Child.Name = "Child";
    Child.Guid = FGuid(5, 6, 7, 8);
    Child.Outer = 1;
    FWireObject Grandchild;
    Grandchild.Name = "Grandchild";
    Grandchild.Guid = FGuid(9, 10, 11, 12);
    Grandchild.Outer = 2;
    Limits = {};
    Limits.MaxDepth = 1;
    ExpectRejected(File({Parent, Child, Grandchild}), Limits);
}

TEST(BinaryArchiveTests, NestedArraysShareDepthAndAllocationBudgetsAndPreserveValuesOnFailure) {
    const FProperty* Rows = FArchiveGroup::StaticStruct()->FindProperty(LName("Rows"));
    ASSERT_NE(Rows, nullptr);
    TArray<TArray<int32>> Original{TArray<int32>{1, 2}, TArray<int32>{3, 4}};
    FBinaryArchiveContext Saving;
    FBinaryWriter Writer(Saving);
    ASSERT_TRUE(Rows->WriteBinary(Writer, &Original));
    const auto& Data = Writer.GetData();
    for (bool bDepthLimit : {false, true}) {
        FArchiveLimits Limits;
        if (bDepthLimit) {
            Limits.MaxDepth = 1;
        } else {
            Limits.MaxAllocationBytes = 2 * sizeof(TArray<int32>) + 2 * sizeof(int32);
        }
        FBinaryArchiveContext Loading(Limits);
        FBinaryReader Reader(Loading, {Data.GetData(), static_cast<std::size_t>(Data.Num())});
        TArray<TArray<int32>> Loaded{TArray<int32>{99}};
        EXPECT_FALSE(Rows->ReadBinary(Reader, &Loaded));
        EXPECT_FALSE(Loading.Error.IsEmpty());
        ASSERT_EQ(Loaded.Num(), 1);
        ASSERT_EQ(Loaded[0].Num(), 1);
        EXPECT_EQ(Loaded[0][0], 99);
    }
}

TEST(BinaryArchiveTests, FileRoundTripAndFailedSavePreservePreviousFile) {
    FTempDir Temp;
    const LString Path = Temp.File("snapshot.lasset");
    FObjectRegistry Source, Loaded;
    auto* Node = Source.NewObject<LArchiveNode>(nullptr, LName("Node"));
    Node->Score = 400;
    LString Error;
    ASSERT_TRUE(FBinaryObjectArchive::SaveFile(Path, Source, Error));
    ASSERT_TRUE(FBinaryObjectArchive::LoadFile(Path, Loaded, Error)) << *Error;
    ASSERT_NE(Loaded.FindObject("Node"), nullptr);
    EXPECT_EQ(static_cast<LArchiveNode*>(Loaded.FindObject("Node"))->Score, 400);
    TArray<uint8> Before, After;
    ASSERT_TRUE(FPlatformFile::ReadFile(Path, Before));
    FArchiveLimits Limits;
    Limits.MaxBytes = 8;
    EXPECT_FALSE(FBinaryObjectArchive::SaveFile(Path, Source, Error, Limits));
    ASSERT_TRUE(FPlatformFile::ReadFile(Path, After));
    ASSERT_EQ(Before.Num(), After.Num());
    EXPECT_EQ(std::memcmp(Before.GetData(), After.GetData(), static_cast<std::size_t>(Before.Num())), 0);
    EXPECT_FALSE(FBinaryObjectArchive::LoadFile(Path, Loaded, Error, Limits));
    EXPECT_FALSE(FBinaryObjectArchive::LoadFile(Temp.File("missing.lasset"), Loaded, Error));
}

TEST(BinaryArchiveTests, SuccessfulLoadCancelsPendingGarbageCollection) {
    FObjectRegistry Registry;
    Registry.NewObject<LObject>(nullptr, LName("Garbage"));
    EXPECT_FALSE(Registry.CollectGarbageStep(1));
    LString Error;
    ASSERT_TRUE(FBinaryObjectArchive::Load(File({FWireObject{}}), Registry, Error));
    auto* Loaded = Registry.FindObject("Node");
    ASSERT_NE(Loaded, nullptr);
    Loaded->SetFlags(EObjectFlags::Rooted);
    EXPECT_TRUE(Registry.CollectGarbageStep(100));
    EXPECT_EQ(Registry.Num(), 1u);
    EXPECT_EQ(Registry.FindObject("Node"), Loaded);
}
