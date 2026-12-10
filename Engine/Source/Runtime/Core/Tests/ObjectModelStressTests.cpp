#include <gtest/gtest.h>

#include <chrono>
#include <cstdio>
#include <vector>

#include "Objects/ObjectModification.h"
#include "Objects/ObjectReferences.h"
#include "Reflection/ReflectionMacros.h"
#include "Serialization/JsonObjectArchive.h"

namespace {
struct FStressCounters {
    std::size_t Created = 0;
    std::size_t Destroyed = 0;
};

struct FStressLinks {
    LSG_DECLARE_STRUCT(FStressLinks)
    TArray<LObject*> Targets;
};
LSG_BEGIN_REFLECT_STRUCT(FStressLinks)
LSG_ADD_PROPERTY(Targets, EPropertyFlags::None);
LSG_END_REFLECT_STRUCT()
LSG_IMPLEMENT_STRUCT(FStressLinks)

class LStressBase : public LObject {
    LSG_DECLARE_CLASS(LStressBase, LObject)
public:
    LObject* Next = nullptr;
};
LSG_BEGIN_REFLECT(LStressBase)
LSG_ADD_PROPERTY(Next, EPropertyFlags::None);
LSG_END_REFLECT()
LSG_IMPLEMENT_CLASS(LStressBase)

class LStressNode final : public LStressBase {
    LSG_DECLARE_CLASS(LStressNode, LStressBase)
public:
    ~LStressNode() override { if (Counters) { ++Counters->Destroyed; } }
    FStressLinks Links;
    TArray<int32> Values;
    // Non-owning instrumentation, never dereferenced after its enclosing test ends.
    FStressCounters* Counters = nullptr;
};
LSG_BEGIN_REFLECT(LStressNode)
LSG_ADD_PROPERTY(Links, EPropertyFlags::None);
auto* Values = LSG_ADD_PROPERTY(Values, EPropertyFlags::EditAnywhere);
LSG::Reflection::SetMeta(Values, "Category", "Stress");
LSG::Reflection::SetMeta(Values, "DisplayName", "Payload values");
LSG_END_REFLECT()
LSG_IMPLEMENT_CLASS(LStressNode)

bool FinishCollection(FObjectRegistry& Registry, std::size_t ObjectCount, std::size_t Budget,
                      std::size_t& OutSteps) {
    // A cycle scans roots, traces at most N objects and sweeps at most N objects.
    const std::size_t MaximumSteps = (3 * ObjectCount) / Budget + 4;
    OutSteps = 0;
    while (OutSteps < MaximumSteps) {
        ++OutSteps;
        if (Registry.CollectGarbageStep(Budget)) { return true; }
    }
    return false;
}

class FStressRecorder final : public IObjectModificationHandler {
public:
    TArray<int32> Before;
    bool RecordObject(LObject& Object) override {
        Before = static_cast<LStressNode&>(Object).Values;
        return true;
    }
};
}  // namespace

TEST(ObjectModelStressTests, MillionObjectsRetainReachableRingAndReclaimAllOwnedPayloads) {
    constexpr std::size_t ObjectCount = 1000000;
    constexpr std::size_t RingSize = ObjectCount / 2;
    constexpr std::size_t Budget = 4096;
    constexpr std::size_t SampleStride = 8191;
    FStressCounters Counters;
    std::vector<TWeakObjectPtr<LStressNode>> RetainedSamples, GarbageSamples;
    const auto Begin = std::chrono::steady_clock::now();
    std::size_t FirstSteps = 0, SecondSteps = 0;
    {
        FObjectRegistry Registry;
        LStressNode* Root = nullptr;
        for (std::size_t Ring = 0; Ring < 2; ++Ring) {
            LStressNode* First = nullptr;
            LStressNode* Previous = nullptr;
            for (std::size_t Index = 0; Index < RingSize; ++Index) {
                const std::size_t Id = Ring * RingSize + Index;
                auto* Node = Registry.NewObject<LStressNode>(nullptr,
                    LName(LString::Printf("Stress%06u", static_cast<unsigned>(Id))));
                Node->Counters = &Counters;
                ++Counters.Created;
                Node->Values = {static_cast<int32>(Id), -static_cast<int32>(Id)};
                if (!First) { First = Node; }
                if (Previous) {
                    // Some links exist only inside an inline struct's array. Include aliases/nulls.
                    if (Index % 1024 == 0) { Previous->Links.Targets = {Node, nullptr, Node}; }
                    else { Previous->Next = Node; }
                }
                Previous = Node;
                if (Index % SampleStride == 0 || Index == RingSize - 1) {
                    (Ring == 0 ? RetainedSamples : GarbageSamples).emplace_back(Node);
                }
            }
            ASSERT_NE(First, nullptr);
            ASSERT_NE(Previous, nullptr);
            Previous->Next = First;
            if (Ring == 0) { Root = First; Root->SetFlags(EObjectFlags::Rooted); }
        }
        ASSERT_EQ(Registry.Num(), ObjectCount);
        ASSERT_EQ(Counters.Created, ObjectCount);
        ASSERT_EQ(Counters.Destroyed, 0u);
        // Cancel a partially completed root scan, then restart against the same million objects.
        EXPECT_FALSE(Registry.CollectGarbageStep(17));
        Registry.CancelGarbageCollection();
        const auto Built = std::chrono::steady_clock::now();
        ASSERT_TRUE(FinishCollection(Registry, ObjectCount, Budget, FirstSteps));
        EXPECT_GT(FirstSteps, 1u);
        ASSERT_EQ(Registry.Num(), RingSize);
        EXPECT_EQ(Counters.Destroyed, RingSize);
        for (const auto& Weak : GarbageSamples) { EXPECT_EQ(Weak.Get(), nullptr); }
        for (const auto& Weak : RetainedSamples) {
            auto* Node = Weak.Get();
            ASSERT_NE(Node, nullptr);
            ASSERT_EQ(Node->Values.Num(), 2);
            EXPECT_EQ(Node->Values[1], -Node->Values[0]);
        }
        // Traverse the entire retained ring, checking every identity/path and payload.
        auto* Cursor = Root;
        for (std::size_t Index = 0; Index < RingSize; ++Index) {
            ASSERT_NE(Cursor, nullptr);
            ASSERT_EQ(Cursor->Values.Num(), 2);
            ASSERT_EQ(Cursor->Values[0], static_cast<int32>(Index));
            ASSERT_EQ(Registry.FindObject(LString::Printf("Stress%06u", static_cast<unsigned>(Index))), Cursor);
            if (Cursor->Next) { Cursor = static_cast<LStressNode*>(Cursor->Next); }
            else {
                ASSERT_EQ(Cursor->Links.Targets.Num(), 3);
                EXPECT_EQ(Cursor->Links.Targets[1], nullptr);
                EXPECT_EQ(Cursor->Links.Targets[0], Cursor->Links.Targets[2]);
                Cursor = static_cast<LStressNode*>(Cursor->Links.Targets[0]);
            }
        }
        EXPECT_EQ(Cursor, Root);
        const auto Marked = std::chrono::steady_clock::now();
        Registry.CancelGarbageCollection();
        Root->ClearFlags(EObjectFlags::Rooted);
        Root = nullptr;
        Cursor = nullptr;
        ASSERT_TRUE(FinishCollection(Registry, RingSize, Budget, SecondSteps));
        EXPECT_EQ(Registry.Num(), 0u);
        EXPECT_EQ(Counters.Destroyed, ObjectCount);
        for (const auto& Weak : RetainedSamples) { EXPECT_EQ(Weak.Get(), nullptr); }
        EXPECT_TRUE(Registry.CollectGarbageStep(1));
        // Registry remains reusable after both large collections.
        auto* Fresh = Registry.NewObject<LStressNode>(nullptr, LName("StressFresh"));
        TWeakObjectPtr FreshWeak(Fresh);
        Registry.Clear();
        EXPECT_EQ(FreshWeak.Get(), nullptr);
        const auto End = std::chrono::steady_clock::now();
        const auto Seconds = [](auto Duration) { return std::chrono::duration<double>(Duration).count(); };
        std::printf("[Stress] objects=%zu budget=%zu build=%.3fs retain_and_verify=%.3fs reclaim=%.3fs steps=%zu/%zu\n",
                    ObjectCount, Budget, Seconds(Built - Begin), Seconds(Marked - Built), Seconds(End - Marked),
                    FirstSteps, SecondSteps);
        RecordProperty("objects", static_cast<int>(ObjectCount));
    }
    EXPECT_EQ(Counters.Created, Counters.Destroyed);
}

TEST(ObjectModelStressTests, ArchivesMetadataModificationAndGarbageCollectionWorkTogether) {
    FObjectRegistry Source;
    auto* Package = Source.NewObject<LPackage>(nullptr, LName("Final"));
    auto* A = Source.NewObject<LStressNode>(Package, LName("A"), EObjectFlags::Transactional);
    auto* B = Source.NewObject<LStressNode>(A, LName("B"));
    A->Next = B;
    B->Links.Targets = {A, B, nullptr, A};
    A->Values = {1, 2, 3};
    FStressRecorder Recorder;
    {
        FScopedObjectModificationHandler Scope(&Recorder);
        ASSERT_TRUE(A->Modify());
        A->Values[0] = 99;
    }
    ASSERT_EQ(Recorder.Before.Num(), 3);
    EXPECT_EQ(Recorder.Before[0], 1);
    TArray<uint8> Binary;
    LString Json, Error;
    ASSERT_TRUE(FBinaryObjectArchive::Save(Source, Binary, Error)) << *Error;
    ASSERT_TRUE(FJsonObjectArchive::Save(Source, Json, Error)) << *Error;
    for (bool bJson : {false, true}) {
        SCOPED_TRACE(bJson);
        FObjectRegistry Loaded;
        ASSERT_TRUE(bJson ? FJsonObjectArchive::Load(Json, Loaded, Error) :
                           FBinaryObjectArchive::Load(Binary, Loaded, Error)) << *Error;
        auto* Copy = static_cast<LStressNode*>(Loaded.FindObject("Final.A"));
        auto* Child = static_cast<LStressNode*>(Loaded.FindObject("Final.A.B"));
        ASSERT_NE(Copy, nullptr);
        ASSERT_NE(Child, nullptr);
        EXPECT_EQ(Copy->Next, Child);
        EXPECT_EQ(Child->GetOuter(), Copy);
        ASSERT_EQ(Child->Links.Targets.Num(), 4);
        EXPECT_EQ(Child->Links.Targets[0], Copy);
        EXPECT_EQ(Child->Links.Targets[1], Child);
        EXPECT_EQ(Child->Links.Targets[2], nullptr);
        EXPECT_EQ(Copy->GetObjectGuid(), A->GetObjectGuid());
        ASSERT_EQ(Copy->Values.Num(), 3);
        EXPECT_EQ(Copy->Values[0], 99);
        const auto* Property = Copy->GetClass()->FindProperty(LName("Values"));
        ASSERT_NE(Property, nullptr);
        EXPECT_TRUE(Property->IsEditable());
        EXPECT_EQ(Property->GetCategory(), LString("Stress"));
        EXPECT_EQ(Property->GetDisplayName(), LString("Payload values"));
        int32 Fields = 0;
        Copy->GetClass()->ForEachProperty([&](const FProperty&) { ++Fields; });
        EXPECT_EQ(Fields, 3);  // Includes inherited Next.
        Copy->SetFlags(EObjectFlags::Rooted);
        std::size_t Steps = 0;
        ASSERT_TRUE(FinishCollection(Loaded, 3, 1, Steps));
        EXPECT_EQ(Loaded.Num(), 3u);
        TWeakObjectPtr Weak(Copy);
        Loaded.CancelGarbageCollection();
        Copy->ClearFlags(EObjectFlags::Rooted);
        ASSERT_TRUE(FinishCollection(Loaded, 3, 1, Steps));
        EXPECT_EQ(Loaded.Num(), 0u);
        EXPECT_EQ(Weak.Get(), nullptr);
    }
}
