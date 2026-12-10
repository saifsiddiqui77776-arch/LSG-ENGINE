#include <gtest/gtest.h>

#include <bit>
#include <limits>
#include <string>

#include "Objects/ObjectReferences.h"
#include "Reflection/ReflectionMacros.h"
#include "Serialization/JsonObjectArchive.h"
#include "TempDir.h"

enum class EJsonMode : uint16 { Active = 513 };
template <> const LEnum* StaticEnum<EJsonMode>() {
    static const LEnum* Cached = LSG::Reflection::RegisterNativeEnum("EJsonMode", false, {
        LSG_ENUM_ENTRY(EJsonMode, Active)});
    return Cached;
}

namespace {
struct FJsonData {
    LSG_DECLARE_STRUCT(FJsonData)
    bool bEnabled = true;
    int8 I8 = std::numeric_limits<int8>::min();
    int16 I16 = std::numeric_limits<int16>::min();
    int32 I32 = std::numeric_limits<int32>::min();
    int64 I64 = std::numeric_limits<int64>::min();
    uint8 U8 = std::numeric_limits<uint8>::max();
    uint16 U16 = std::numeric_limits<uint16>::max();
    uint32 U32 = std::numeric_limits<uint32>::max();
    uint64 U64 = std::numeric_limits<uint64>::max();
    float Float = -0.0f;
    double Double = 1.2345678901234567;
    LString Text = LString("नमस्ते\0\n\t\"\\", static_cast<int32>(sizeof("नमस्ते\0\n\t\"\\") - 1));
    LName Tag = LName("नाम");
    FVector Position{1, -2, 3.5f};
    FVector2D UV{0.25f, 0.75f};
    FRotator Rotation{10, -20, 30};
    FQuat Quaternion{0.1f, 0.2f, 0.3f, 0.4f};
    FColor Color{1, 127, 255, 19};
    FLinearColor Tint{0.1f, 0.2f, 0.3f, 0.4f};
    EJsonMode Mode = EJsonMode::Active;
    TArray<TArray<int32>> Rows{TArray<int32>{1, -2}, TArray<int32>{}};
    TArray<LObject*> Links;
    int32 Cache = 42;
};
LSG_BEGIN_REFLECT_STRUCT(FJsonData)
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
LSG_ADD_PROPERTY(Rows, EPropertyFlags::None);
LSG_ADD_PROPERTY(Links, EPropertyFlags::None);
LSG_ADD_PROPERTY(Cache, EPropertyFlags::Transient);
LSG_END_REFLECT_STRUCT()
LSG_IMPLEMENT_STRUCT(FJsonData)

class LJsonBase : public LObject {
    LSG_DECLARE_CLASS(LJsonBase, LObject)
public:
    int32 Score = 17;
};
LSG_BEGIN_REFLECT(LJsonBase)
LSG_ADD_PROPERTY(Score, EPropertyFlags::None);
LSG_END_REFLECT()
LSG_IMPLEMENT_CLASS(LJsonBase)

class LJsonNode final : public LJsonBase {
    LSG_DECLARE_CLASS(LJsonNode, LJsonBase)
public:
    FJsonData Data;
    LJsonNode* Link = nullptr;
};
LSG_BEGIN_REFLECT(LJsonNode)
LSG_ADD_PROPERTY(Data, EPropertyFlags::None);
LSG_ADD_PROPERTY(Link, EPropertyFlags::None);
LSG_END_REFLECT()
LSG_IMPLEMENT_CLASS(LJsonNode)

LString File(const std::string& Properties = "[]", const std::string& Suffix = "") {
    (void)LJsonNode::StaticClass();
    return LString(("{\"format\":\"LSGJ\",\"version\":1,\"objects\":[{\"class\":\"LJsonNode\","
        "\"name\":\"Node\",\"guid\":[1,2,3,4],\"flags\":0,\"outer\":0,\"properties\":" + Properties + Suffix + "}]}").c_str());
}

std::string Field(const std::string& Name, const std::string& Type, const std::string& Value) {
    return "{\"name\":\"" + Name + "\",\"type\":\"" + Type + "\",\"value\":" + Value + "}";
}

void ExpectRejected(const LString& Json, const FArchiveLimits& Limits = {}) {
    FObjectRegistry Destination;
    auto* Existing = Destination.NewObject<LJsonNode>(nullptr, LName("Existing"), EObjectFlags::Rooted);
    Existing->Score = 987;
    TWeakObjectPtr Weak(Existing);
    LString Error;
    EXPECT_FALSE(FJsonObjectArchive::Load(Json, Destination, Error, Limits)) << *Json;
    EXPECT_FALSE(Error.IsEmpty());
    EXPECT_EQ(Destination.Num(), 1u);
    EXPECT_EQ(Destination.FindObject("Existing"), Existing);
    EXPECT_EQ(Weak.Get(), Existing);
    EXPECT_EQ(Existing->Score, 987);
}

void ExpectSameBinary(const FObjectRegistry& A, const FObjectRegistry& B) {
    TArray<uint8> First, Second;
    LString Error;
    ASSERT_TRUE(FBinaryObjectArchive::Save(A, First, Error)) << *Error;
    ASSERT_TRUE(FBinaryObjectArchive::Save(B, Second, Error)) << *Error;
    ASSERT_EQ(First.Num(), Second.Num());
    EXPECT_EQ(std::memcmp(First.GetData(), Second.GetData(), static_cast<std::size_t>(First.Num())), 0);
}
}  // namespace

TEST(JsonObjectArchiveTests, ComplexGraphPreservesEveryTypeIdentityCyclesAndDeterministicOutput) {
    FObjectRegistry Source;
    auto* Package = Source.NewObject<LPackage>(nullptr, LName("Game"));
    auto* A = Source.NewObject<LJsonNode>(Package, LName("A"), EObjectFlags::Public | EObjectFlags::Rooted);
    auto* B = Source.NewObject<LJsonNode>(A, LName("B"));
    A->Link = B; B->Link = A;
    A->Data.Links = {Package, A, B, nullptr, B};
    A->Score = -815;
    A->Data.Cache = 999;
    LString Json, Error = "old error";
    ASSERT_TRUE(FJsonObjectArchive::Save(Source, Json, Error)) << *Error;
    EXPECT_TRUE(Error.IsEmpty());
    EXPECT_TRUE(Json.Contains("18446744073709551615"));
    EXPECT_TRUE(Json.Contains("-9223372036854775808"));
    EXPECT_TRUE(Json.Contains("नमस्ते"));
    EXPECT_TRUE(Json.Contains("\\u0000"));
    EXPECT_FALSE(Json.Contains("Cache"));
    FObjectRegistry Loaded;
    ASSERT_TRUE(FJsonObjectArchive::Load(Json, Loaded, Error)) << *Error;
    ExpectSameBinary(Source, Loaded);
    auto* Copy = static_cast<LJsonNode*>(Loaded.FindObject("Game.A"));
    ASSERT_NE(Copy, nullptr);
    ASSERT_NE(Copy->Link, nullptr);
    EXPECT_EQ(Copy->Link->Link, Copy);
    EXPECT_EQ(Copy->Link->GetOuter(), Copy);
    EXPECT_EQ(Copy->Data.Cache, 42);
    EXPECT_FALSE(Copy->HasAnyFlags(EObjectFlags::Rooted));
    LString Again;
    ASSERT_TRUE(FJsonObjectArchive::Save(Loaded, Again, Error));
    EXPECT_EQ(Json, Again);
    Copy->SetFlags(EObjectFlags::Rooted);
    EXPECT_TRUE(Loaded.CollectGarbageStep(100));
    EXPECT_EQ(Loaded.Num(), 3u);
}

TEST(JsonObjectArchiveTests, NonfiniteFloatBitsAndSignedZeroRoundTrip) {
    FObjectRegistry Source;
    auto* Node = Source.NewObject<LJsonNode>(nullptr, LName("Node"));
    Node->Data.Float = std::bit_cast<float>(uint32{0x7fc00123});
    Node->Data.Double = std::bit_cast<double>(uint64{0xfff0000000000000});
    Node->Data.Position = FVector(-0.0f, std::numeric_limits<float>::infinity(), 1.2345678f);
    LString Json, Error;
    ASSERT_TRUE(FJsonObjectArchive::Save(Source, Json, Error)) << *Error;
    EXPECT_TRUE(Json.Contains("bits:7fc00123"));
    FObjectRegistry Loaded;
    ASSERT_TRUE(FJsonObjectArchive::Load(Json, Loaded, Error)) << *Error;
    ExpectSameBinary(Source, Loaded);
}

TEST(JsonObjectArchiveTests, MissingFieldsRetainDefaultsAndUnknownFieldsAreSkipped) {
    FObjectRegistry Loaded;
    LString Error;
    ASSERT_TRUE(FJsonObjectArchive::Load(File("[" + Field("Removed", "String", "\"old\"") + "," + Field("Score", "Int32", "29") + "]"), Loaded, Error)) << *Error;
    auto* Node = static_cast<LJsonNode*>(Loaded.FindObject("Node"));
    ASSERT_NE(Node, nullptr);
    EXPECT_EQ(Node->Score, 29);
    EXPECT_EQ(Node->Data.U64, std::numeric_limits<uint64>::max());
}

TEST(JsonObjectArchiveTests, UnicodeEscapesAndSurrogatePairsDecodeToUtf8) {
    const std::string Fields = "[" + Field("Data", "Struct:FJsonData", "[" + Field("Text", "String", "\"\\u0928\\ud83d\\ude00\\u0000\"") + "]") + "]";
    FObjectRegistry Loaded;
    LString Error;
    ASSERT_TRUE(FJsonObjectArchive::Load(File(Fields), Loaded, Error)) << *Error;
    auto* Node = static_cast<LJsonNode*>(Loaded.FindObject("Node"));
    ASSERT_NE(Node, nullptr);
    EXPECT_EQ(Node->Data.Text, LString("न😀\0", static_cast<int32>(sizeof("न😀\0") - 1)));
}

TEST(JsonObjectArchiveTests, StrictGrammarRejectsMalformedOrAmbiguousInput) {
    for (const char* Json : {"", "null", "{}", "[]", "{", "{\"a\":1,}", "{\"a\":1,\"a\":2}",
         "{\"a\":01}", "{\"a\":+1}", "{\"a\":1.}", "{\"a\":1e}", "{\"a\":NaN}", "{\"a\":/*x*/1}",
         "{\"a\":\"\\ud800\"}", "{\"a\":\"\\udc00\"}", "{\"a\":\"\\u123x\"}", "{\"a\":\"\\q\"}", "{\"a\":\"\n\"}"}) {
        ExpectRejected(Json);
    }
    ExpectRejected(File() + " garbage");
    ExpectRejected(File("[]", ",\"name\":\"Duplicate\""));
    ExpectRejected(LString("{\"a\":\"\xc0\xaf\"}"));
    const LString Valid = File();
    for (int32 Length = 0; Length < Valid.Len(); ++Length) {
        ExpectRejected(LString(*Valid, Length));
    }
    for (const auto& Replacement : {
            std::pair<std::string, std::string>{"LSGJ", "OTHER"},
            {"\"version\":1", "\"version\":2"},
            {"LJsonNode", "UnknownClass"},
            {"[1,2,3,4]", "[0,0,0,0]"},
            {"\"outer\":0", "\"outer\":1"},
            {"\"flags\":0", "\"flags\":4294967295"}}) {
        std::string Changed(*Valid);
        const auto Position = Changed.find(Replacement.first);
        ASSERT_NE(Position, std::string::npos);
        Changed.replace(Position, Replacement.first.size(), Replacement.second);
        ExpectRejected(LString(Changed.c_str()));
    }
}

TEST(JsonObjectArchiveTests, RejectsInvalidNumbersTypesReferencesAndDuplicateProperties) {
    for (const std::string Value : {"2147483648", "-2147483649", "1.5", "1e2", "true", "\"12\""}) {
        ExpectRejected(File("[" + Field("Score", "Int32", Value) + "]"));
    }
    ExpectRejected(File("[" + Field("Score", "String", "\"wrong\"") + "]"));
    ExpectRejected(File("[" + Field("Score", "Int32", "1") + "," + Field("Score", "Int32", "2") + "]"));
    ExpectRejected(File("[" + Field("Link", "Object:LJsonNode", "2") + "]"));
    ExpectRejected(File("[" + Field("Link", "Object:LJsonNode", "-1") + "]"));
    ExpectRejected(File("[" + Field("Data", "Struct:FJsonData", "[" + Field("U64", "UInt64", "18446744073709551616") + "]") + "]"));
    ExpectRejected(File("[" + Field("Data", "Struct:FJsonData", "[" + Field("Float", "Float", "1e999") + "]") + "]"));
    ExpectRejected(File("[" + Field("Data", "Struct:FJsonData", "[" + Field("Position", "Vector", "[1,2]") + "]") + "]"));
}

TEST(JsonObjectArchiveTests, DestinationConflictsPreserveExistingGraph) {
    FObjectRegistry Registry;
    LString Error;
    ASSERT_TRUE(FJsonObjectArchive::Load(File(), Registry, Error));
    auto* Existing = Registry.FindObject("Node");
    TWeakObjectPtr Weak(Existing);
    EXPECT_FALSE(FJsonObjectArchive::Load(File(), Registry, Error));
    EXPECT_EQ(Registry.Num(), 1u);
    EXPECT_EQ(Weak.Get(), Existing);
}

TEST(JsonObjectArchiveTests, TransientObjectsAreOmittedAndExternalReferencesFailWithoutChangingOutput) {
    FObjectRegistry Source, External;
    auto* Node = Source.NewObject<LJsonNode>(nullptr, LName("Node"));
    Source.NewObject<LJsonNode>(nullptr, LName("Temporary"), EObjectFlags::Transient);
    LString Json, Error;
    ASSERT_TRUE(FJsonObjectArchive::Save(Source, Json, Error));
    EXPECT_FALSE(Json.Contains("Temporary"));
    Node->Link = External.NewObject<LJsonNode>(nullptr, LName("External"));
    Json = "unchanged";
    EXPECT_FALSE(FJsonObjectArchive::Save(Source, Json, Error));
    EXPECT_EQ(Json, LString("unchanged"));
    Node->Link = nullptr;
    Node->Data.Text = LString("\xff");
    EXPECT_FALSE(FJsonObjectArchive::Save(Source, Json, Error));
    EXPECT_EQ(Json, LString("unchanged"));
}

TEST(JsonObjectArchiveTests, LimitsBoundJsonParsingAndReflectedValues) {
    FArchiveLimits Limits;
    Limits.MaxBytes = 16;
    ExpectRejected(File(), Limits);
    Limits = {}; Limits.MaxStringBytes = 3;
    ExpectRejected(File(), Limits);
    Limits = {}; Limits.MaxObjects = 0;
    ExpectRejected(File(), Limits);
    Limits = {}; Limits.MaxAllocationBytes = 32;
    ExpectRejected(File(), Limits);
    Limits = {}; Limits.MaxProperties = 0;
    ExpectRejected(File("[" + Field("Score", "Int32", "1") + "]"), Limits);
    Limits = {}; Limits.MaxDepth = 0;
    ExpectRejected(File(), Limits);
    Limits = {}; Limits.MaxArrayElements = 2;
    ExpectRejected(File("[" + Field("Data", "Struct:FJsonData", "[" + Field("Rows", "Array<Array<Int32>>", "[[1,2,3]]") + "]") + "]"), Limits);
    std::string Deep(280, '['); Deep += "0"; Deep += std::string(280, ']');
    ExpectRejected(LString(Deep.c_str()));
}

TEST(JsonObjectArchiveTests, DiskRoundTripAndFailedSavePreservesPreviousFile) {
    FTempDir Temp;
    const LString Path = Temp.File("graph.json");
    FObjectRegistry Source;
    Source.NewObject<LJsonNode>(nullptr, LName("Node"));
    LString Error, Before, After;
    ASSERT_TRUE(FJsonObjectArchive::SaveFile(Path, Source, Error)) << *Error;
    ASSERT_TRUE(FPlatformFile::ReadFileToString(Path, Before));
    FObjectRegistry Loaded;
    ASSERT_TRUE(FJsonObjectArchive::LoadFile(Path, Loaded, Error)) << *Error;
    ExpectSameBinary(Source, Loaded);
    FArchiveLimits Limits; Limits.MaxBytes = 16;
    EXPECT_FALSE(FJsonObjectArchive::SaveFile(Path, Source, Error, Limits));
    ASSERT_TRUE(FPlatformFile::ReadFileToString(Path, After));
    EXPECT_EQ(Before, After);
    EXPECT_FALSE(FJsonObjectArchive::LoadFile(Path, Loaded, Error, Limits));
    EXPECT_FALSE(FJsonObjectArchive::LoadFile(Temp.File("missing.json"), Loaded, Error));
}

TEST(JsonObjectArchiveTests, EmptyGraphClearsErrorsAndPreservesDestinationObjects) {
    FObjectRegistry Empty, Destination;
    auto* Existing = Destination.NewObject<LObject>(nullptr, LName("Existing"));
    LString Json, Error = "old error";
    ASSERT_TRUE(FJsonObjectArchive::Save(Empty, Json, Error));
    EXPECT_TRUE(Error.IsEmpty());
    ASSERT_TRUE(FJsonObjectArchive::Load(Json, Destination, Error));
    EXPECT_TRUE(Error.IsEmpty());
    EXPECT_EQ(Destination.FindObject("Existing"), Existing);
    FArchiveLimits Limits; Limits.MaxArrayElements = 0;
    FObjectRegistry NoArrays;
    // Structural JSON arrays (object records and GUID components) are not reflected arrays.
    ASSERT_TRUE(FJsonObjectArchive::Load(File(), NoArrays, Error, Limits)) << *Error;
}
